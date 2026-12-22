#include "photo.h"

#include "core/time.h"
#include "game/system.h"
#include "map/grid.h"
#include "render3d/camera.h"
#include "render3d/raster.h"
#include "render3d/scene.h"
#include "render3d/view3d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PITCH ((float) (M_PI / 6)) // the 2D game's: a tile is twice as wide as it is high
#define SMOOTH 2                   // drawn this many times finer both ways, then averaged: smooth edges
// pixels to a tile. The game's pictures have 60, their HD versions 120, and those of small things 240
#define VIEW_SCALE 240.0f
#define MAP_SCALE 120.0f
#define MIN_LONG_SIDE 3840.0f      // of a view from close by, which has less than that at this scale
#define MAX_PIXELS 200e6f          // more than this many, and galleries and web sites will not take it
#define SCREEN_SCALE 133.0f        // pixels to a tile for which the glow of the lamps was made
#define MARGIN_TILES_X 4.0f        // around the map
#define MARGIN_TILES_Y 4.5f
#define NIGHT_PHASE 0.75f
#define OVERVIEW_SIDE 2400         // long side of the picture in which the lit windows are found

static struct {
    photo3d_state state;
    photo3d_request request;
    photo3d_writer writer;
    void *user;
    camera3d camera;
    float fov;
    int width, height;
    int bytes;           // to a pixel
    int margin;          // drawn around each part and thrown away, for the glow from outside it
    int part_width, part_height;
    int finer;
    int x, y;            // the next part
    int needs_overview;
    time_millis time;    // stands still for the whole photo
    color_t *part;
    uint8_t *strips[2];  // one is being drawn while the other is saved
    int strip;
    struct {
        system_task *task;
        const uint8_t *rows;
        int count;
        int ok;
    } save;
} photo;

static int test_part_width, test_part_height;

void photo3d_set_part_size(int width, int height)
{
    test_part_width = width;
    test_part_height = height;
}

static float quarter_yaw(float yaw)
{
    float quarter = (float) (M_PI / 2);
    return (float) (-3 * M_PI / 4) + quarter * roundf((yaw - (float) (-3 * M_PI / 4)) / quarter);
}

/** Pixels to a tile, and the size in tiles */
static float layout(const photo3d_request *r, float *across, float *down)
{
    float scale;
    if (r->map_only) {
        int width, height;
        map_grid_size(&width, &height);
        *across = (width + height) / 2.0f + MARGIN_TILES_X;
        *down = (width + height) / 4.0f + MARGIN_TILES_Y;
        scale = VIEW_SCALE;
        if (scale * scale * *across * *down > MAX_PIXELS) {
            scale = MAP_SCALE;
        }
    } else {
        *across = r->tiles_across;
        *down = r->tiles_across / r->aspect;
        float longest = *across > *down ? *across : *down;
        scale = longest * VIEW_SCALE < MIN_LONG_SIDE ? MIN_LONG_SIDE / longest : VIEW_SCALE;
    }
    scale = r->scale > 0 ? r->scale : scale;
    float most = sqrtf(MAX_PIXELS / (*across * *down));
    return scale < most ? scale : most;
}

void photo3d_size(const photo3d_request *request, int *width, int *height)
{
    float across, down;
    float scale = layout(request, &across, &down);
    *width = (int) (across * scale + 0.5f);
    *height = (int) (down * scale + 0.5f);
}

int photo3d_start(const photo3d_request *request, photo3d_writer writer, void *user)
{
    photo3d_stop();
    photo.request = *request;
    photo.writer = writer;
    photo.user = user;
    float across, down;
    float scale = layout(request, &across, &down);
    photo3d_size(request, &photo.width, &photo.height);
    photo.bytes = request->map_only && request->transparent ? 4 : 3;

    camera3d_init(&photo.camera, request->x, request->z, quarter_yaw(request->yaw));
    if (request->map_only) {
        // the near half is a little larger than the far half; buildings and hills stand up from the far side
        int width, height;
        map_grid_size(&width, &height);
        photo.camera.target_x = width / 2.0f;
        photo.camera.target_z = height / 2.0f;
        camera3d_pan(&photo.camera, 0, -0.6f * 1.41421356f);
    }
    // from so far away that things far off are as big as things nearby, as in the 2D game
    float distance = across * 60;
    photo.camera.distance = distance < 400 ? 400 : (distance > 3000 ? 3000 : distance);
    photo.camera.orbit_pitch = PITCH;
    photo.fov = 2 * atanf(down * 1.41421356f / 2 / photo.camera.distance);

    photo.finer = (int) ceilf(scale * SMOOTH / SCREEN_SCALE * 0.75f);
    if (request->night) {
        int glow = 1; // as the view rounds it
        while (glow < photo.finer && glow < 8) {
            glow *= 2;
        }
        photo.margin = 48 * glow;
        photo.part_width = 1024;
        photo.part_height = 512;
    } else {
        photo.margin = 0;
        photo.part_width = 2048;
        photo.part_height = 512;
    }
    if (test_part_width && test_part_height) {
        photo.part_width = test_part_width;
        photo.part_height = test_part_height;
    }
    photo.needs_overview = request->night;
    photo.time = time_get_millis();
    size_t part_pixels = (size_t) (photo.part_width * SMOOTH + 2 * photo.margin) *
        (photo.part_height * SMOOTH + 2 * photo.margin);
    size_t overview_pixels = photo.needs_overview ? OVERVIEW_SIDE * OVERVIEW_SIDE : 0;
    photo.part = malloc(sizeof(color_t) * (part_pixels > overview_pixels ? part_pixels : overview_pixels));
    for (int i = 0; i < 2; i++) {
        photo.strips[i] = malloc((size_t) photo.width * photo.part_height * photo.bytes);
    }
    photo.save.ok = 1;
    photo.state = PHOTO3D_RUNNING;
    if (!photo.part || !photo.strips[0] || !photo.strips[1]) {
        photo3d_stop();
        photo.state = PHOTO3D_FAILED;
        return 0;
    }
    return 1;
}

static void save_strip(void *unused)
{
    photo.save.ok = photo.writer(photo.user, photo.save.rows, photo.save.count);
}

static int wait_for_save(void)
{
    if (photo.save.task) {
        system_task_wait(photo.save.task);
        photo.save.task = 0;
    }
    return photo.save.ok;
}

/** Draws a part of the whole picture into photo.part */
static void draw(int width, int height, float x, float y, float w, float h)
{
    // the city as it was when the photo was started: everything that moves by the clock stands still
    time_millis now = time_get_millis();
    time_set_millis(photo.time);
    scene3d_set_photo(SCENE3D_PHOTO_DETAIL | (photo.request.map_only ? SCENE3D_PHOTO_MAP_ONLY : 0));
    view3d_set_photo(photo.request.background, photo.finer);
    view3d_set_cycle(photo.request.night ? NIGHT_PHASE : -1, photo.request.festive);
    camera3d_set_orbit_fov(photo.fov);
    camera3d_set_part(x, y, w, h);
    view3d_render(photo.part, width, 0, 0, width, height, &photo.camera, 0);
    camera3d_set_part(0, 0, 1, 1);
    camera3d_set_orbit_fov(0);
    scene3d_set_photo(0);
    time_set_millis(now);
}

/** Averages the part that was drawn into its place in the strip */
static void copy_part(int width, int height)
{
    int stride = width * SMOOTH + 2 * photo.margin;
    const float *depth = photo.bytes == 4 ? r3d_depth_buffer() : 0;
    for (int row = 0; row < height; row++) {
        const color_t *above = &photo.part[(size_t) (photo.margin + row * SMOOTH) * stride + photo.margin];
        const color_t *below = above + stride;
        uint8_t *out = &photo.strips[photo.strip][((size_t) row * photo.width + photo.x) * photo.bytes];
        if (depth) {
            // only what there is something in: the edge of the map must not take on the colour of the background
            const float *da = &depth[(size_t) (photo.margin + row * SMOOTH) * stride + photo.margin];
            const float *db = da + stride;
            for (int col = 0; col < width; col++, out += 4) {
                const color_t c[4] = { above[col * 2], above[col * 2 + 1], below[col * 2], below[col * 2 + 1] };
                const float d[4] = { da[col * 2], da[col * 2 + 1], db[col * 2], db[col * 2 + 1] };
                int r = 0, g = 0, b = 0, n = 0;
                for (int i = 0; i < 4; i++) {
                    if (d[i] > 0) {
                        r += (c[i] >> 16) & 0xff;
                        g += (c[i] >> 8) & 0xff;
                        b += c[i] & 0xff;
                        n++;
                    }
                }
                int half = n / 2, by = n ? n : 1;
                out[0] = (uint8_t) ((r + half) / by);
                out[1] = (uint8_t) ((g + half) / by);
                out[2] = (uint8_t) ((b + half) / by);
                out[3] = (uint8_t) (n * 255 / 4);
            }
            continue;
        }
        for (int col = 0; col < width; col++, out += 3) {
            color_t c0 = above[col * 2], c1 = above[col * 2 + 1], c2 = below[col * 2], c3 = below[col * 2 + 1];
            unsigned int rb = (c0 & 0xff00ff) + (c1 & 0xff00ff) + (c2 & 0xff00ff) + (c3 & 0xff00ff) + 0x20002;
            unsigned int g = (c0 & 0xff00) + (c1 & 0xff00) + (c2 & 0xff00) + (c3 & 0xff00) + 0x200;
            out[0] = (uint8_t) (rb >> 18);
            out[1] = (uint8_t) (g >> 10);
            out[2] = (uint8_t) (rb >> 2);
        }
    }
}

photo3d_state photo3d_step(void)
{
    if (photo.state != PHOTO3D_RUNNING) {
        return photo.state;
    }
    if (photo.needs_overview) {
        // the light from windows falls on things in other parts: find them all beforehand
        photo.needs_overview = 0;
        int longest = photo.width > photo.height ? photo.width : photo.height;
        int width = (int) ((float) photo.width * OVERVIEW_SIDE / longest);
        int height = (int) ((float) photo.height * OVERVIEW_SIDE / longest);
        view3d_photo_windows(1);
        draw(width, height, 0, 0, 1, 1);
        view3d_photo_windows(0);
        return photo.state;
    }
    int width = photo.width - photo.x < photo.part_width ? photo.width - photo.x : photo.part_width;
    int height = photo.height - photo.y < photo.part_height ? photo.height - photo.y : photo.part_height;
    float margin = (float) photo.margin / SMOOTH;
    draw(width * SMOOTH + 2 * photo.margin, height * SMOOTH + 2 * photo.margin,
        (photo.x - margin) / photo.width, (photo.y - margin) / photo.height,
        (width + 2 * margin) / photo.width, (height + 2 * margin) / photo.height);
    copy_part(width, height);
    photo.x += width;
    if (photo.x < photo.width) {
        return photo.state;
    }
    // a strip is complete: save it while the next one is drawn
    photo.x = 0;
    photo.y += height;
    if (!wait_for_save()) {
        photo.state = PHOTO3D_FAILED;
        return photo.state;
    }
    photo.save.rows = photo.strips[photo.strip];
    photo.save.count = height;
    photo.strip = !photo.strip;
    photo.save.task = system_task_start(save_strip, 0);
    if (!photo.save.task) {
        save_strip(0);
    }
    if (photo.y >= photo.height) {
        photo.state = wait_for_save() ? PHOTO3D_DONE : PHOTO3D_FAILED;
    }
    return photo.state;
}

int photo3d_progress(void)
{
    if (photo.state == PHOTO3D_DONE) {
        return 100;
    }
    if (photo.state != PHOTO3D_RUNNING || !photo.height) {
        return 0;
    }
    float row_share = (float) photo.x / photo.width * photo.part_height;
    int done = (int) (100 * (photo.y + row_share) / photo.height);
    return done < 99 ? done : 99;
}

int photo3d_written(void)
{
    return photo.height ? (int) (100.0f * photo.y / photo.height) : 0;
}

void photo3d_stop(void)
{
    wait_for_save();
    free(photo.part);
    free(photo.strips[0]);
    free(photo.strips[1]);
    memset(&photo, 0, sizeof(photo));
    view3d_photo_end();
}
