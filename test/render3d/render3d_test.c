#define _POSIX_C_SOURCE 200809L // clock_gettime
// Automated checks for the 3D view (src/render3d).
// Loads real saved games, builds the 3D scene and renders it from several cameras.
// Usage: render3dtest [save file] [output directory for .ppm pictures] [width] [height]
//        render3dart <Caesar III data directory> [save file] [output directory] [width] [height]
//        RENDER3D_COMPARE=<building type>[,...] or all: writes each building's 2D picture beside its 3D model
// render3dart is built with the real image code and draws the 3D view with the game's own art.

#include "building/building.h"
#include "building/industry.h"
#include "building/properties.h"
#include "core/image_group.h"
#include "core/time.h"
#include "figure/figure.h"
#include "figure/image.h"
#include "game/file.h"
#include "game/game.h"
#include "game/resource.h"
#include "game/settings.h"
#include "game/tick.h"
#include "map/aqueduct.h"
#include "map/bridge.h"
#include "map/elevation.h"
#include "map/figure.h"
#include "map/grid.h"
#include "render3d/camera.h"
#include "render3d/models.h"
#include "render3d/models_ruins.h"
#include "render3d/photo.h"
#include "render3d/raster.h"
#include "render3d/remaster.h"
#include "render3d/scene.h"
#include "render3d/texture.h"
#include "render3d/view3d.h"
#include "core/image.h"
#include "map/image.h"
#include "map/image_context.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "map/property.h"
#include "map/building_tiles.h"
#include "map/tiles.h"
#include "map/sprite.h"
#include "platform/file_manager.h"
#include "stub/task.h"
#include "scenario/property.h"
#include "scenario/editor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int failures;
static int checks;

#define CHECK(cond, ...) do { \
    checks++; \
    if (cond) { printf("  ok   "); } else { printf("  FAIL "); failures++; } \
    printf(__VA_ARGS__); printf("\n"); \
} while (0)

static void write_ppm(const char *dir, const char *name, const color_t *pixels, int width, int height)
{
    if (!dir) {
        return;
    }
    char path[1200];
    snprintf(path, sizeof(path), "%s/%.100s.ppm", dir, name);
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        return;
    }
    fprintf(fp, "P6\n%d %d\n255\n", width, height);
    for (int i = 0; i < width * height; i++) {
        unsigned char rgb[3] = {
            (unsigned char) ((pixels[i] >> 16) & 0xff),
            (unsigned char) ((pixels[i] >> 8) & 0xff),
            (unsigned char) (pixels[i] & 0xff)
        };
        fwrite(rgb, 1, 3, fp);
    }
    fclose(fp);
    printf("  wrote %s\n", path);
}

static double now_ms(void)
{
#if defined(__unix__) || defined(__APPLE__)
    // clock() counts the time of all threads together
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double) t.tv_sec * 1000.0 + (double) t.tv_nsec / 1000000.0;
#else
    return (double) clock() * 1000.0 / CLOCKS_PER_SEC;
#endif
}

/** Fraction of pixels that are not sky (sky is a smooth blue-white gradient) */
static double city_fraction(const color_t *pixels, int count)
{
    int city = 0;
    for (int i = 0; i < count; i++) {
        int r = (pixels[i] >> 16) & 0xff, g = (pixels[i] >> 8) & 0xff, b = pixels[i] & 0xff;
        int is_sky = b > r + 8 && b >= g && b > 150;
        if (!is_sky) {
            city++;
        }
    }
    return (double) city / count;
}

static void render(const char *dir, const char *name, const camera3d *camera, color_t *pixels,
    int width, int height, double *fraction)
{
    memset(pixels, 0, (size_t) width * height * sizeof(color_t));
    // the first frame from a new place also builds simpler far chunks and their shadows
    double start = now_ms();
    view3d_render(pixels, width, 0, 0, width, height, camera, 0);
    double first = now_ms() - start;
    // the HD pictures the game makes in the background after the first frame
    start = now_ms();
    texture3d_finish_hd();
    double hd = now_ms() - start;
    start = now_ms();
    view3d_render(pixels, width, 0, 0, width, height, camera, 0);
    double elapsed = now_ms() - start;
    const r3d_stats *stats = r3d_get_stats();
    printf("  %s: %.1f ms (first frame %.1f ms, HD art %.1f ms), %d triangles submitted, %d drawn\n", name, elapsed,
        first, hd, stats->triangles_submitted, stats->triangles_drawn);
    *fraction = city_fraction(pixels, width * height);
    write_ppm(dir, name, pixels, width, height);
}


/** Someone at the edge of the map sees ground everywhere below the horizon, whichever way they look */
static void check_map_edge(int map_width, int map_height)
{
    enum { W = 160, H = 200, PLACES = 8, DIRECTIONS = 12 };
    static color_t pixels[W * H];
    const float w = (float) map_width, h = (float) map_height;
    const float at[PLACES][2] = { { 0.2f, h / 3 }, { w - 0.2f, h / 2 }, { w / 2, 0.2f }, { w / 3, h - 0.2f },
        { 0.2f, 0.2f }, { w - 0.2f, h - 0.2f }, { w - 0.2f, 0.2f }, { 0.2f, h - 0.2f } };
    int holes = 0;
    for (int i = 0; i < PLACES * DIRECTIONS; i++) {
        camera3d camera;
        const float *place = at[i / DIRECTIONS];
        camera3d_init(&camera, place[0], place[1], (float) (2 * M_PI * (i % DIRECTIONS) / DIRECTIONS + 0.1));
        camera.mode = CAMERA3D_STREET;
        camera.street_pitch = -0.3f;
        view3d_render(pixels, W, 0, 0, W, H, &camera, 0);
        const float *depth = r3d_depth_buffer();
        for (int k = W * H / 2; k < W * H; k++) {
            holes += depth[k] <= 0;
        }
    }
    CHECK(!holes, "the land goes on at the edge of the map (%d holes)", holes);
}

#ifdef RENDER3D_ART
/** Checks that the game's pictures became textures, and writes the generated patterns */
static void check_art(const char *dir)
{
    int map_width, map_height, made = 0, tried = 0;
    scene3d_map_size(&map_width, &map_height);
    for (int y = 0; y < map_height; y += 7) {
        for (int x = 0; x < map_width; x += 7) {
            int id = map_image_at(map_grid_offset(x, y));
            texture3d_info info;
            if (id > 0) {
                tried++;
                made += texture3d_info_get(id, &info) && texture3d_get(id) != 0;
            }
        }
    }
    CHECK(tried > 0 && made == tried, "map pictures became textures (%d of %d)", made, tried);
    static const int PAINTED[] = { PATTERN_MEADOW, PATTERN_GRASS, PATTERN_DESERT, PATTERN_SEA };
    int kept = 0;
    for (int i = 0; i < 4; i++) {
        const r3d_texture *t = texture3d_get(TEXTURE3D_PATTERN | PAINTED[i]);
        const color_t *pixels = t ? t->pixels : 0;
        int size = t ? t->width : 0, good = t && t->smaller > 0;
        for (int k = 0; good && k <= t->smaller; k++, size /= 2) {
            double sum[3] = { 0, 0, 0 };
            for (int n = 0; n < size * size; n++, pixels++) {
                for (int c = 0; c < 3; c++) {
                    sum[c] += (*pixels >> (c * 8)) & 0xff;
                }
            }
            for (int c = 0; c < 3; c++) {
                good = good && fabs(sum[c] / (size * size) - 128) < 5;
            }
        }
        kept += good;
    }
    CHECK(kept == 4, "grass, sand and water keep the colour of the land, near and far (%d of 4)", kept);
    printf("  textures use %d pixels, HD versions %d\n", texture3d_pixels_in_use(), texture3d_hd_pixels_in_use());
    if (!dir) {
        return;
    }
    // all patterns side by side
    const int size = 64;
    color_t *sheet = calloc((size_t) size * PATTERN_COUNT * size, sizeof(color_t));
    if (!sheet) {
        return;
    }
    for (int p = 0; p < PATTERN_COUNT; p++) {
        const r3d_texture *t = texture3d_get(TEXTURE3D_PATTERN | p);
        for (int y = 0; t && y < size && y < t->height; y++) {
            for (int x = 0; x < size && x < t->width; x++) {
                int level = (int) (t->pixels[y * t->width + x] & 0xff);
                sheet[y * size * PATTERN_COUNT + p * size + x] = t->tint == 2 ? t->pixels[y * t->width + x] & 0xffffff : (color_t) (level * 0x10101);
            }
        }
    }
    write_ppm(dir, "patterns", sheet, size * PATTERN_COUNT, size);
    free(sheet);
    static const int WHOLE[] = { PATTERN_MEADOW, PATTERN_GRASS, PATTERN_DESERT, PATTERN_SEA };
    for (int i = 0; i < 4; i++) {
        const r3d_texture *t = texture3d_get(TEXTURE3D_PATTERN | WHOLE[i]);
        char name[32];
        snprintf(name, sizeof(name), "pattern-%d", WHOLE[i]);
        if (t) {
            write_ppm(dir, name, t->pixels, t->width, t->height);
        }
    }
}
#endif

// RENDER3D_COMPARE also takes <type>=<host type> for a type the save lacks.
// RENDER3D_IMAGES=<group>[:<count>][,...]: writes the pictures of these image groups (for looking at)
static void dump_images(const char *dir)
{
    const char *list = getenv("RENDER3D_IMAGES");
    if (!list || !dir) {
        return;
    }
    if (getenv("RENDER3D_CLIMATE")) {
        image_load_climate(atoi(getenv("RENDER3D_CLIMATE")), 0, 1); // 0 central, 1 northern, 2 desert
        texture3d_flush();
    }
    char copy[256];
    snprintf(copy, sizeof(copy), "%s", list);
    for (char *tok = strtok(copy, ","); tok; tok = strtok(0, ",")) {
        int group = atoi(tok[0] == 'i' ? tok + 1 : tok);
        int first = tok[0] == 'i' ? group : image_group(group);
        int enemy = 0;
        if (tok[0] == 'e') { // e<enemy>+<image>:<count>
            sscanf(tok + 1, "%d+%d", &group, &first);
            image_load_enemy(group);
            enemy = TEXTURE3D_ENEMY;
        }
        int count = tok[0] == 'i' ? 1 : (group + 1 < 400 ? image_group(group + 1) - first : 1);
        if (count <= 0 || count > 64) {
            count = 12;
        }
        if (strchr(tok, ':')) {
            count = atoi(strchr(tok, ':') + 1); // <group>:<count>
        }
        for (int i = 0; i < count; i++) {
            const r3d_texture *t = texture3d_get(enemy | (first + i));
            if (!t || !t->pixels) {
                continue;
            }
            color_t *copy_pixels = malloc((size_t) t->width * t->height * sizeof(color_t));
            for (int k = 0; k < t->width * t->height; k++) {
                color_t c = t->pixels[k];
                copy_pixels[k] = (c & ALPHA_OPAQUE) ? c : 0xff00ff;
            }
            char name[64];
            snprintf(name, sizeof(name), "image-%d-%02d", group, i);
            write_ppm(dir, name, copy_pixels, t->width, t->height);
            free(copy_pixels);
        }
    }
}

static int test_show_building(const building *b)
{
    return b->type == BUILDING_PREFECTURE || b->type == BUILDING_BURNING_RUIN;
}

static int test_column_height(const building *b)
{
    return b->house_size || b->type == BUILDING_WAREHOUSE ? b->id % 11 : -1; // every height
}

static int test_show_figure(const figure *f)
{
    return f->type == FIGURE_PREFECT;
}

static color_t test_tile_color(int grid_offset)
{
    return map_terrain_is(grid_offset, TERRAIN_RESERVOIR_RANGE) &&
        !map_terrain_is(grid_offset, TERRAIN_ROAD | TERRAIN_TREE | TERRAIN_WATER | TERRAIN_SHRUB) ?
        0x6a8ed8 : 0;
}

static const scene3d_overlay TEST_OVERLAY = {
    1000, 0, test_show_building, test_column_height, 1, test_show_figure, test_tile_color
};

static int luminance(color_t c)
{
    return (int) (((c >> 16) & 0xff) * 3 + ((c >> 8) & 0xff) * 6 + (c & 0xff)) / 10;
}

// the HD versions of pictures: flat colour stays flat, dithering is smoothed, transparency kept
static void check_remaster(void)
{
    enum { W = 16, H = 12 };
    const color_t flat = ALPHA_OPAQUE | 0x808040;
    color_t source[W * H];
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            color_t c = flat;
            if (x >= W / 2) {
                c = ALPHA_OPAQUE | (((x + y) & 1) ? 0xc0a060 : 0x806040); // a checkerboard dither
            }
            if (x >= W - 4 && y < 4) {
                c = 0; // a transparent corner
            }
            source[y * W + x] = c;
        }
    }
    CHECK(remaster_scale(W, H) == 4 && remaster_scale(600, 600) == 2 && remaster_scale(2048, 2048) == 0,
        "HD pictures are enlarged less as pictures get bigger");
    remaster_prepare();
    color_t *hd = malloc(W * H * 16 * sizeof(color_t));
    color_t *half = malloc(W * H * 4 * sizeof(color_t));
    if (!hd || !half) {
        free(hd);
        free(half);
        return;
    }
    int made = remaster_picture(source, W, H, 4, hd);
    CHECK(made, "an HD picture was made");
    if (made) {
        color_t middle = hd[(H * 2) * W * 4 + W];  // inside the flat part
        int difference = abs((int) ((middle >> 16) & 0xff) - 0x80) + abs((int) ((middle >> 8) & 0xff) - 0x80) +
            abs((int) (middle & 0xff) - 0x40);
        CHECK((middle & 0xff000000) && difference <= 3, "flat colour stays the same in HD (off by %d)", difference);
        int lo = 255, hi = 0;
        // away from the edges of the picture, where the pattern cannot be seen whole
        for (int y = H * 4 - 24; y < H * 4 - 12; y++) {
            for (int x = W * 2 + 8; x < W * 4 - 16; x++) {
                int l = luminance(hd[y * W * 4 + x]);
                lo = l < lo ? l : lo;
                hi = l > hi ? l : hi;
            }
        }
        int dither = luminance(0xc0a060) - luminance(0x806040);
        CHECK(hi - lo < dither / 3, "dithering is smoothed in HD (%d left of %d)", hi - lo, dither);
        CHECK(hd[8 * W * 4 + W * 4 - 8] == 0 && (hd[(H * 4 - 8) * W * 4 + W * 4 - 8] & 0xff000000),
            "transparent parts stay transparent in HD");
        remaster_halve(hd, W * 4, H * 4, half);
        color_t m = half[H * W * 2 + W / 2];
        CHECK((m & 0xff000000) && abs(luminance(m) - luminance(flat)) <= 3, "the half-size HD picture keeps its colours");
    }
    free(hd);
    free(half);
}

/** Gives a building all it needs to be at work: workers, water, raw material, a ship */
static void put_to_work(building *b)
{
    b->num_workers = 200;
    b->has_water_access = 1;
    if (b->type == BUILDING_GRANARY) {
        b->data.granary.resource_stored[RESOURCE_NONE] = 1000; // three quarters full
    } else if (b->type == BUILDING_FOUNTAIN && getenv("RENDER3D_FOUNTAIN")) {
        // one of the four designs
        static const int GROUPS[4] = { GROUP_BUILDING_FOUNTAIN_1, GROUP_BUILDING_FOUNTAIN_2, GROUP_BUILDING_FOUNTAIN_3,
            GROUP_BUILDING_FOUNTAIN_4 };
        map_image_set(b->grid_offset, image_group(GROUPS[atoi(getenv("RENDER3D_FOUNTAIN")) & 3]));
    } else if (b->type == BUILDING_DOCK) {
        b->data.dock.num_ships = 1;
    } else if (building_is_workshop(b->type)) {
        b->loads_stored = 3;
        b->data.industry.has_raw_materials = 1;
        b->data.industry.progress = 200;
    }
}

/** RENDER3D_BATHS=<0..3>: all bath houses plain or fancy (+2), with water or dry (+1), for looking at */
static void choose_baths(void)
{
    const char *choice = getenv("RENDER3D_BATHS");
    static const int GROUPS[4] = { GROUP_BUILDING_BATHHOUSE_WATER, GROUP_BUILDING_BATHHOUSE_NO_WATER,
        GROUP_BUILDING_BATHHOUSE_FANCY_WATER, GROUP_BUILDING_BATHHOUSE_FANCY_NO_WATER };
    for (int i = 1; choice && i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->type == BUILDING_BATHHOUSE) {
            map_image_set(b->grid_offset, image_group(GROUPS[atoi(choice) & 3]));
            b->has_water_access = !(atoi(choice) & 1);
            b->num_workers = 10;
        }
    }
}

/** RENDER3D_GRAND=<0|1>: all markets and senates plain or grand, for looking at */
static void choose_grandeur(void)
{
    const char *choice = getenv("RENDER3D_GRAND");
    for (int i = 1; choice && i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->type == BUILDING_MARKET) {
            map_image_set(b->grid_offset, image_group(atoi(choice) ? GROUP_BUILDING_MARKET_FANCY : GROUP_BUILDING_MARKET));
        } else if (b->state == BUILDING_STATE_IN_USE && b->type == BUILDING_SENATE) {
            map_image_set(b->grid_offset, image_group(atoi(choice) ? GROUP_BUILDING_SENATE_FANCY : GROUP_BUILDING_SENATE));
        }
    }
}

/** RENDER3D_DRY=1: all reservoirs without water, for looking at */
static void dry_out(void)
{
    for (int i = 1; getenv("RENDER3D_DRY") && i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->type == BUILDING_RESERVOIR) {
            b->has_water_access = 0;
        }
    }
}

/** RENDER3D_GOODS=<first resource>[,<loads>]: the platforms of the warehouses hold one kind of goods after the other */
static void choose_goods(void)
{
    const char *choice = getenv("RENDER3D_GOODS");
    int resource = 1, loads = 4;
    if (!choice || sscanf(choice, "%d,%d", &resource, &loads) < 1) {
        return;
    }
    for (int i = 1; i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->type == BUILDING_WAREHOUSE_SPACE) {
            b->subtype.warehouse_resource_id = (short) ((resource - 1) % RESOURCE_POTTERY + 1);
            b->loads_stored = (short) loads;
            resource++;
        }
    }
}

/** Every kind of building, idle and at work: its moving parts stay near it, repeat, and are not too many */
static void check_moving_parts(void)
{
    mesh m;
    mesh_init(&m);
    int kinds = 0, moving = 0, outside = 0, broken = 0, uneven = 0, most = 0, most_type = 0;
    for (int type = 1; type < BUILDING_TYPE_MAX; type++) {
        for (int work = 0; work < 2; work++) {
            building b;
            memset(&b, 0, sizeof(b));
            b.id = 1;
            b.type = (building_type) type;
            b.state = BUILDING_STATE_IN_USE;
            b.size = building_properties_for_type(b.type)->size;
            if (work) {
                put_to_work(&b);
            }
            model_motion motion;
            if (!model_building_motion(&b, &motion)) {
                continue;
            }
            kinds += work;
            moving += work && motion.frames > 1;
            float first = 0;
            int show = getenv("RENDER3D_TRIANGLES") && work;
            for (int k = 0; k <= 12; k++) {
                mesh_clear(&m);
                model_building_moving(&m, &b, motion.state, k / 12.0f);
                float sum = 0;
                for (int i = 0; i < m.count; i++) {
                    float x = m.v[i].x, y = m.v[i].y, z = m.v[i].z;
                    if (!(isfinite(x) && isfinite(y) && isfinite(z))) {
                        broken++;
                    } else if (x < -0.5f || z < -0.5f || x > b.size + 0.5f || z > b.size + 0.5f || y < -1 || y > 5) {
                        outside++;
                    }
                    sum += x + 2 * y + 3 * z;
                }
                if (show && k == 0) {
                    int detail = 0;
                    for (int i = 0; i < m.count / 3; i++) {
                        detail += m.flags[i] != 0;
                    }
                    printf("    type %3d moves %6d triangles, %6d detail\n", type, m.count / 3, detail);
                }
                if (m.count > most) {
                    most = m.count;
                    most_type = type;
                }
                if (k == 0) {
                    first = m.count ? sum / m.count : 0;
                } else if (k == 12 && m.count && fabsf(sum / m.count - first) > 0.02f) {
                    printf("    building type %d jumps when its movement starts again (%.3f, %.3f)\n", type, (double) first, (double) (sum / m.count));
                    uneven++;
                }
            }
        }
    }
    mesh_free(&m);
    CHECK(kinds > 25 && moving > 25, "%d kinds of buildings have moving parts, %d of them move at work", kinds, moving);
    CHECK(!broken && !outside, "moving parts stay at their building (%d broken, %d outside)", broken, outside);
    CHECK(!uneven, "movements end where they start (%d do not)", uneven);
    CHECK(most < 90000, "at most %d triangles move (building type %d)", most / 3, most_type);
}

/** RENDER3D_TRIANGLES=1: the triangles of the still models by type of building, the most first */
static void list_triangles(void)
{
    int count[BUILDING_TYPE_MAX] = {0}, total[BUILDING_TYPE_MAX] = {0}, detail[BUILDING_TYPE_MAX] = {0};
    mesh m;
    mesh_init(&m);
    for (int i = 1; i <= building_get_highest_id(); i++) {
        const building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE || b->type >= BUILDING_TYPE_MAX) {
            continue;
        }
        mesh_clear(&m);
        model_building(&m, b);
        count[b->type]++;
        total[b->type] += m.count / 3;
        for (int k = 0; k < m.count / 3; k++) {
            detail[b->type] += m.flags[k] != 0;
        }
    }
    mesh_free(&m);
    for (int n = 0; n < 24; n++) {
        int best = 0;
        for (int t = 1; t < BUILDING_TYPE_MAX; t++) {
            best = total[t] > total[best] ? t : best;
        }
        if (total[best]) {
            printf("    type %3d: %4d buildings, %7d triangles, %6d each (%d%% detail)\n", best, count[best], total[best],
                total[best] / count[best], (int) (100.0 * detail[best] / total[best]));
        }
        total[best] = 0;
    }
}

/** Looks down on an aqueduct of each shape: water and stone cover its whole channel, no ground shows through */
static void check_aqueducts(void)
{
    mesh m;
    mesh_init(&m);
    int holes = 0;
    // looking down on the top of every shape: there is stone or water all along its channel
    for (int connections = 0; connections < 16; connections++) {
        mesh_clear(&m);
        model_aqueduct(&m, connections, 1, 1.0f);
        int alone = !(connections & 5) || !(connections & 10);
        for (int i = 0; i < 80 * 80; i++) {
            float x = ((i % 80) + 0.5f) / 80, z = ((i / 80) + 0.5f) / 80;
            int on_x = fabsf(z - 0.5f) < 0.14f, on_z = fabsf(x - 0.5f) < 0.14f;
            int wanted = on_x && on_z;
            if (alone) {
                wanted = connections & 5 ? on_z : on_x; // a run goes across the whole tile
            } else {
                wanted |= on_z && ((z < 0.5f && connections & MODEL_CONNECT_NORTH) || (z > 0.5f && connections & MODEL_CONNECT_SOUTH));
                wanted |= on_x && ((x < 0.5f && connections & MODEL_CONNECT_WEST) || (x > 0.5f && connections & MODEL_CONNECT_EAST));
            }
            int covered = 0;
            for (int k = 0; k + 2 < m.count && !covered && wanted; k += 3) {
                const r3d_vertex *v = &m.v[k];
                if (v[0].y < 0.9f || v[1].y < 0.9f || v[2].y < 0.9f) {
                    continue;
                }
                float a = (v[1].x - v[0].x) * (z - v[0].z) - (v[1].z - v[0].z) * (x - v[0].x);
                float b = (v[2].x - v[1].x) * (z - v[1].z) - (v[2].z - v[1].z) * (x - v[1].x);
                float c = (v[0].x - v[2].x) * (z - v[2].z) - (v[0].z - v[2].z) * (x - v[2].x);
                covered = (a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0);
            }
            holes += wanted && !covered;
        }
    }
    mesh_free(&m);
    CHECK(!holes, "aqueducts of every shape have no holes in their channel (%d)", holes);
    // where it arrives at a reservoir, it reaches over the rim to the pool; a road below is left free
    int bad = 0;
    for (int d = 0; d < 4; d++) {
        for (int over_road = 0; over_road < 2; over_road++) {
            mesh_clear(&m);
            model_aqueduct(&m, 1 << d | 1 << ((d + 2) & 3) | 1 << (d + MODEL_RESERVOIR_SHIFT) | (over_road ? MODEL_OVER_ROAD : 0),
                1, 1.0f);
            float reach = 0;
            int in_the_way = 0;
            for (int i = 0; i < m.count; i++) {
                const r3d_vertex *v = &m.v[i];
                float along = d & 1 ? v->x : v->z;
                float past = d == 1 || d == 2 ? along - 1 : -along;
                reach = v->y > 0.9f && past > reach ? past : reach;
                in_the_way += v->y < 0.35f && along > 0.1f && along < 0.9f;
            }
            bad += reach < MODEL_RESERVOIR_INLET || (in_the_way > 0) == over_road;
        }
    }
    mesh_free(&m);
    CHECK(!bad, "aqueducts reach into reservoirs and leave the road below free (%d wrong)", bad);
}

/** The share of water blue in a picture of the land around a spot */
static float blue_around(float x, float y, float distance)
{
    static color_t pixels[320 * 200];
    camera3d camera;
    int width, height, blue = 0;
    map_grid_size(&width, &height);
    camera3d_init(&camera, x, y, (float) (-3 * M_PI / 4));
    camera.distance = distance;
    camera.orbit_pitch = 1.2f;
    camera3d_clamp(&camera, width, height);
    view3d_render(pixels, 320, 0, 0, 320, 200, &camera, 0);
    for (int i = 0; i < 320 * 200; i++) {
        int red = pixels[i] >> 16 & 255, b = pixels[i] & 255;
        blue += b > red + 40;
    }
    return blue / (320.0f * 200);
}

/**
 * Builds a dry reservoir and aqueducts as a player does while the game is paused: they are there at once,
 * and stay without water until the game fills them
 */
static void check_dry_water_supply(void)
{
    int width, height, px = -1, py = -1;
    map_grid_size(&width, &height);
    for (int y = 2; y < height - 9 && px < 0; y++) {
        for (int x = 2; x < width - 13 && px < 0; x++) {
            int free_land = 1;
            for (int i = 0; i < 12 * 8 && free_land; i++) {
                int offset = map_grid_offset(x + i % 12, y + i / 12);
                free_land = !map_terrain_is(offset, TERRAIN_WATER | TERRAIN_BUILDING | TERRAIN_ROAD | TERRAIN_WALL | TERRAIN_AQUEDUCT |
                    TERRAIN_ROCK | TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP | TERRAIN_GARDEN) && !map_elevation_at(offset);
            }
            px = free_land ? x : -1;
            py = free_land ? y : -1;
        }
    }
    if (px < 0) {
        printf("  no free land for the dry reservoir\n");
        return;
    }
    scene3d_invalidate();
    scene3d_update();
    int before = scene3d_static_triangle_count();
    // the last building of the city: the game counts it only once a day
    int x = px + 2, y = py + 2;
    building *b = building_create(BUILDING_RESERVOIR, x, y);
    map_building_tiles_add(b->id, x, y, 3, image_group(GROUP_BUILDING_RESERVOIR), TERRAIN_BUILDING);
    scene3d_invalidate();
    scene3d_update();
    int more = scene3d_static_triangle_count() - before;
    CHECK(more > 300, "a new reservoir is there at once, without water (%d triangles)", more);
    float dry = blue_around(x + 1.5f, y + 1.5f, 5);
    CHECK(dry < 0.002f, "it is empty (%.1f%% blue)", (double) dry * 100);
    for (int i = 0; i < 5; i++) {
        map_terrain_add(map_grid_offset(x + 3 + i, y + 1), TERRAIN_AQUEDUCT);
    }
    map_tiles_update_region_aqueducts(x + 2, y, x + 8, y + 2);
    scene3d_invalidate();
    scene3d_update();
    dry = blue_around(x + 5.5f, y + 1.5f, 5);
    CHECK(dry < 0.002f, "new aqueducts have no water yet (%.1f%% blue)", (double) dry * 100);
    for (int i = 0; i < 5; i++) {
        int offset = map_grid_offset(x + 3 + i, y + 1);
        map_image_set(offset, map_image_at(offset) - 15); // as the game does when water arrives
    }
    b->has_water_access = 1;
    scene3d_invalidate();
    scene3d_update();
    float wet = blue_around(x + 3.5f, y + 1.5f, 5);
    CHECK(wet > 0.02f, "with water, both are blue (%.1f%% blue)", (double) wet * 100);
    // the land as it was
    for (int i = 0; i < 5; i++) {
        int offset = map_grid_offset(x + 3 + i, y + 1);
        map_terrain_remove(offset, TERRAIN_AQUEDUCT);
        map_aqueduct_set(offset, 0);
    }
    b->state = BUILDING_STATE_DELETED_BY_PLAYER;
    map_tiles_update_all_empty_land();
    scene3d_invalidate();
    scene3d_update();
    float gone = blue_around(x + 1.5f, y + 1.5f, 5);
    CHECK(gone < 0.002f, "a demolished reservoir takes its water with it (%.1f%% blue)", (double) gone * 100);
    building_update_state();
    map_tiles_update_all_empty_land();
    scene3d_invalidate();
    scene3d_update();
}

typedef struct {
    uint8_t *pixels;
    size_t size, used;
    FILE *file;
} photo_buffer;

static int keep_rows(void *user, const uint8_t *rows, int count)
{
    photo_buffer *b = user;
    size_t bytes = b->size * count; // size = bytes in a row
    if (b->file) {
        return fwrite(rows, 1, bytes, b->file) == bytes;
    }
    memcpy(b->pixels + b->used, rows, bytes);
    b->used += bytes;
    return 1;
}

static int take_photo(const photo3d_request *request, photo_buffer *b)
{
    int ok = photo3d_start(request, keep_rows, b);
    while (ok && photo3d_step() == PHOTO3D_RUNNING) {
        ok = photo3d_progress() < 100;
    }
    ok = ok && photo3d_step() == PHOTO3D_DONE && photo3d_progress() == 100;
    photo3d_stop();
    return ok;
}

static void take_photo_file(const photo3d_request *request, const char *filename)
{
    int width, height;
    photo3d_size(request, &width, &height);
    photo_buffer b = { .size = (size_t) width * 3, .file = fopen(filename, "wb") };
    if (b.file) {
        fprintf(b.file, "P6\n%d %d\n255\n", width, height);
        CHECK(take_photo(request, &b), "photo of %d x %d", width, height);
        fclose(b.file);
    }
}

/** Photos drawn in small parts are the same as those drawn in one go: no seams, by day or by night */
static void check_photo(float x, float z)
{
    for (int kind = 0; kind < 4; kind++) {
        photo3d_request request = { .x = x, .z = z, .yaw = 0.3f, .tiles_across = 14, .aspect = 1.5f, .scale = 60,
            .night = kind == 1, .festive = kind == 1, .map_only = kind >= 2, .background = 0x123456, .transparent = kind == 3 };
        if (kind >= 2) {
            request.scale = 6;
        }
        int width, height, bytes = kind == 3 ? 4 : 3;
        photo3d_size(&request, &width, &height);
        photo_buffer whole = { .size = (size_t) width * bytes }, parts = { .size = (size_t) width * bytes };
        whole.pixels = malloc(whole.size * height);
        parts.pixels = malloc(parts.size * height);
        photo3d_set_part_size(width, height);
        int ok = take_photo(&request, &whole);
        photo3d_set_part_size(256, 128);
        ok = take_photo(&request, &parts) && ok;
        photo3d_set_part_size(0, 0);
        int different = 0;
        for (size_t i = 0; ok && i < whole.size * height; i++) {
            different += abs(whole.pixels[i] - parts.pixels[i]) > 10;
        }
        float share = 100.0f * different / (whole.size * height);
        CHECK(ok && share < 0.2f, "photo %d of %d x %d in parts is the same as in one (%.3f%% differs)", kind, width, height, (double) share);
        if (kind >= 2) {
            const uint8_t *corner = whole.pixels;
            // the map fits: there is background along all four edges
            int cut = 0;
            for (int i = 0; i < width * height; i++) {
                int at_edge = i < width || i >= width * (height - 1) || i % width == 0 || i % width == width - 1;
                cut += at_edge && memcmp(&corner[i * bytes], corner, bytes);
            }
            CHECK(!cut, "the whole map is on the photo (%d pixels at the edge)", cut);
            CHECK(kind == 3 ? corner[3] == 0 : corner[0] == 0x12 && corner[1] == 0x34 && corner[2] == 0x56,
                "the map alone has its own background");
        }
        free(whole.pixels);
        free(parts.pixels);
    }
}

/** Every picture of rubble has a model that stands up from the ground and stays on its tile */
static void check_rubble(void)
{
    mesh m;
    mesh_init(&m);
    int bad = 0, most = 0;
    for (int kind = 0; kind < 8; kind++) {
        for (unsigned int seed = 1; seed < 20; seed++) {
            mesh_clear(&m);
            model_rubble(&m, kind, seed * 7919u);
            float top = 0;
            for (int i = 0; i < m.count; i++) {
                const r3d_vertex *v = &m.v[i];
                top = fmaxf(top, v->y);
                bad += !(v->x > -0.1f && v->x < 1.1f && v->z > -0.1f && v->z < 1.1f && v->y > -0.1f && v->y < 0.8f);
            }
            bad += top < 0.12f;
            most = m.count > most ? m.count : most;
        }
    }
    mesh_free(&m);
    CHECK(!bad, "rubble stands on its tile (%d wrong, at most %d triangles)", bad, most / 3);
}

/** RENDER3D_CLIMATE=<0 to 2>: the city in another climate (central, north, desert) */
static void change_climate(void)
{
    if (getenv("RENDER3D_CLIMATE")) {
        for (int i = 0; i < 3 && (int) scenario_property_climate() != atoi(getenv("RENDER3D_CLIMATE")); i++) {
            scenario_editor_cycle_climate();
        }
        image_load_climate(scenario_property_climate(), 0, 1);
        scene3d_update();
    }
}

/** The picture must be the same however many threads share the drawing */
static void check_threads(float x, float z)
{
    enum { W = 400, H = 260 };
    static color_t one[W * H], many[W * H];
    int differ = 0;
    for (int i = 0; i < 4; i++) {
        camera3d camera;
        camera3d_frame frame;
        camera3d_init(&camera, x, z, 0.6f + 1.4f * i);
        camera.distance *= i == 1 ? 0.4f : (i == 2 ? 2.0f : 1.0f);
        view3d_set_time(i == 3 ? VIEW3D_TIME_NIGHT : VIEW3D_TIME_DAY);
        for (int warm = 0; warm < 3; warm++) { // the pictures it needs are made in the first ones
            view3d_render(one, W, 0, 0, W, H, &camera, &frame);
        }
        stub_set_threads(1);
        view3d_render(one, W, 0, 0, W, H, &camera, &frame);
        stub_set_threads(4);
        view3d_render(many, W, 0, 0, W, H, &camera, &frame);
        differ += memcmp(one, many, sizeof(one)) != 0;
    }
    view3d_set_time(0);
    stub_set_threads(0);
    CHECK(!differ, "one thread and four draw the same (%d of 4 pictures differ)", differ);
}

/** A city that is made bit by bit while it is played must end up like one that is made anew */
static void check_gradual(float x, float z)
{
    enum { W = 120, H = 80 };
    static color_t picture[W * H];
    static unsigned int millis = 1000000;
    camera3d camera;
    camera3d_init(&camera, x, z, 0.6f);
    scene3d_set_gradual(1);
    scene3d_invalidate();
    int late = 0, demolished = 0;
    for (int i = 0; i < 500; i++) {
        time_set_millis(millis += 1100);
        if (i < 200) {
            for (int t = 0; t < 5; t++) {
                game_tick_run();
            }
            if (i % 20 == 10) {
                // something goes, near or far
                building *b = building_get(1 + (i * 37) % (building_get_highest_id() + 1));
                if (b->state == BUILDING_STATE_IN_USE && !b->prev_part_building_id && !b->next_part_building_id) {
                    b->state = BUILDING_STATE_DELETED_BY_PLAYER;
                    demolished++;
                }
                scene3d_city_changed();
            }
        }
        camera.yaw += 0.05f;
        view3d_render(picture, W, 0, 0, W, H, &camera, 0);
    }
    unsigned int gradual = scene3d_fingerprint(0), shaded = scene3d_fingerprint(1);
    int triangles = scene3d_static_triangle_count();
    scene3d_set_gradual(0);
    scene3d_invalidate();
    scene3d_update();
    late = triangles - scene3d_static_triangle_count();
    CHECK(gradual == scene3d_fingerprint(0) && shaded == scene3d_fingerprint(1), "the city made bit by bit is like one made anew (%d demolished, %d triangles more, models %s)",
        demolished, late, gradual == scene3d_fingerprint(0) ? "same" : "differ");
}

static void test_save(const char *file, const char *dir, int width, int height)
{
    time_set_millis(0);
    if (!game_file_load_saved_game(file)) {
        printf("Unable to load %s\n", file);
        failures++;
        return;
    }
    printf("Loaded %s\n", file);
    scene3d_invalidate();
    double start = now_ms();
    scene3d_update();
    printf("  scene built in %.1f ms\n", now_ms() - start);

    int map_width, map_height;
    scene3d_map_size(&map_width, &map_height);
    CHECK(map_width > 0 && map_height > 0, "map size %d x %d", map_width, map_height);
    int elevated = 0, max_elevation = 0;
    double ex = 0, ey = 0;
    for (int y = 0; y < map_height; y++) {
        for (int x = 0; x < map_width; x++) {
            int e = map_elevation_at(map_grid_offset(x, y));
            if (e > 0) {
                elevated++;
                ex += x;
                ey += y;
            }
            if (e > max_elevation) {
                max_elevation = e;
            }
        }
    }
    printf("  %d elevated tiles, highest level %d\n", elevated, max_elevation);
#ifdef RENDER3D_ART
    if (1) {
        check_art(dir);
    }
#endif
    int triangles = scene3d_static_triangle_count();
    CHECK(triangles > map_width * map_height, "static scene has %d triangles", triangles);
    if (!getenv("RENDER3D_LOOK") && !getenv("RENDER3D_COMPARE")) {
        check_map_edge(map_width, map_height);
    }

    // camera on the most built-up place: the average position of the buildings
    double sx = 0, sy = 0;
    int count = 0;
    for (int i = 1; i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE) {
            sx += b->x;
            sy += b->y;
            count++;
        }
    }
    float cx = count ? (float) (sx / count) : map_width / 2.0f;
    float cz = count ? (float) (sy / count) : map_height / 2.0f;

    color_t *pixels = malloc((size_t) width * height * sizeof(color_t));
    if (!pixels) {
        failures++;
        return;
    }
    char name[128];
    const char *base = strrchr(file, '/');
    base = base ? base + 1 : file;
    char stem[64];
    snprintf(stem, sizeof(stem), "%s", base);
    char *dot = strrchr(stem, '.');
    if (dot) {
        *dot = 0;
    }

    camera3d camera;
    double fraction;
    dump_images(dir);
    {
        // an overlay like the fire risk one, with the ground coloured like the water one
        scene3d_set_overlay(&TEST_OVERLAY);
        scene3d_update();
        int flat = scene3d_static_triangle_count();
        // a map without buildings has nothing to lay flat
        CHECK(count ? flat < triangles : flat == triangles,
            "overlay lays the other buildings flat (%d buildings, %d triangles, %d without)", count, flat, triangles);
        camera3d_init(&camera, cx, cz, 0.6f);
        camera.distance = 22;
        camera.orbit_pitch = 0.8f;
        camera3d_clamp(&camera, map_width, map_height);
        snprintf(name, sizeof(name), "%s-overlay", stem);
        render(dir, name, &camera, pixels, width, height, &fraction);
        CHECK(fraction > 0.3, "overlay view shows the city (%.0f%%)", fraction * 100);
        scene3d_set_overlay(0);
        scene3d_update();
        CHECK(scene3d_static_triangle_count() == triangles, "the city is back after the overlay");
    }
    if (getenv("RENDER3D_ANGLES")) {
        // close-ups of the smallest house from every side: for looking at, no checks
        int best = 0;
        for (int i = 1; i <= building_get_highest_id(); i++) {
            building *b = building_get(i);
            if (b->state == BUILDING_STATE_IN_USE && b->house_size && b->house_population > 0 &&
                (!best || b->subtype.house_level < building_get(best)->subtype.house_level)) {
                best = i;
            }
        }
        float hx = best ? building_get(best)->x + 1.0f : cx, hz = best ? building_get(best)->y + 1.0f : cz;
        for (int i = 0; i < 16; i++) {
            camera3d_init(&camera, hx, hz, (float) (i % 8) * (float) M_PI / 4);
            camera.distance = 7;
            camera.orbit_pitch = i < 8 ? 0.95f : 0.45f;
            camera3d_clamp(&camera, map_width, map_height);
            snprintf(name, sizeof(name), "%s-angle%02d", stem, i);
            render(dir, name, &camera, pixels, width, height, &fraction);
        }
    }
    if (getenv("RENDER3D_GROUND")) {
        // one garden of each picture, a plaza, the bridges, a wall and an aqueduct, from the side the game draws them
        // from and from the opposite one: for looking at, no checks
        int done[12] = { 0 };
        for (int y = 0; y < map_height; y++) {
            for (int x = 0; x < map_width; x++) {
                int offset = map_grid_offset(x, y);
                int what = -1;
                if (map_is_bridge(offset)) {
                    int sprite = map_sprite_bridge_at(offset);
                    what = sprite > 6 ? (sprite >= 14 ? 9 : -1) : (sprite >= 5 ? 8 : -1);
                } else if (map_terrain_is(offset, TERRAIN_GARDEN)) {
                    what = map_image_at(offset) - image_group(GROUP_TERRAIN_GARDEN);
                } else if (map_terrain_is(offset, TERRAIN_ROAD) && map_property_is_plaza_or_earthquake(offset)) {
                    what = 7;
                } else if (map_terrain_is(offset, TERRAIN_WALL)) {
                    what = 10;
                } else if (map_terrain_is(offset, TERRAIN_AQUEDUCT)) {
                    what = 11;
                }
                if (what < 0 || what > 11 || done[what]) {
                    continue;
                }
                done[what] = 1;
                for (int side = 0; side < 2; side++) {
                    camera3d_init(&camera, x + 0.5f, y + 0.5f, (float) (-3 * M_PI / 4 + side * M_PI));
                    camera.distance = what < 8 ? 3.5f : 7;
                    camera.orbit_pitch = side ? 0.4f : 0.6f;
                    camera3d_clamp(&camera, map_width, map_height);
                    snprintf(name, sizeof(name), "%s-ground%d-%d", stem, what, side);
                    render(dir, name, &camera, pixels, width, height, &fraction);
                }
            }
        }
    }
    if (getenv("RENDER3D_RUINS")) {
        // the eight kinds of rubble, and an aqueduct that turns, branches and crosses, on free land: for looking at
        static const char PLAN[8][13] = { "............", ".0123..+++++", ".4567..+.+.+", ".......+.+.+", ".0123..+++++", ".4567....+..",
            ".1625....+..", "............" };
        int px = -1, py = -1;
        for (int y = 1; y < map_height - 9 && px < 0; y++) {
            for (int x = 1; x < map_width - 13 && px < 0; x++) {
                int free_land = 1;
                for (int i = 0; i < 96 && free_land; i++) {
                    int offset = map_grid_offset(x + i % 12, y + i / 12);
                    free_land = !map_terrain_is(offset, TERRAIN_WATER | TERRAIN_BUILDING | TERRAIN_ROAD | TERRAIN_WALL | TERRAIN_AQUEDUCT |
                        TERRAIN_ROCK | TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP | TERRAIN_GARDEN) && !map_elevation_at(offset);
                }
                px = free_land ? x : -1;
                py = free_land ? y : -1;
            }
        }
        for (int i = 0; i < 96 && px >= 0; i++) {
            int offset = map_grid_offset(px + i % 12, py + i / 12);
            char what = PLAN[i / 12][i % 12];
            if (what >= '0' && what <= '7') {
                map_terrain_set(offset, TERRAIN_RUBBLE);
                map_image_set(offset, image_group(GROUP_TERRAIN_RUBBLE) + what - '0');
            } else if (what == '+') {
                map_terrain_set(offset, TERRAIN_AQUEDUCT);
                map_aqueduct_set(offset, 1);
                map_image_set(offset, image_group(GROUP_BUILDING_AQUEDUCT) + 2);
            }
        }
        scene3d_invalidate();
        scene3d_update();
        for (int i = 0; i < 6 && px >= 0; i++) {
            static const float AT[3][3] = { { 3, 2, 2.6f }, { 9.5f, 3, 7 }, { 3, 5, 3.2f } };
            camera3d_init(&camera, px + AT[i % 3][0], py + AT[i % 3][1], (float) (-3 * M_PI / 4 + i / 3 * M_PI));
            camera.distance = AT[i % 3][2];
            camera.orbit_pitch = i % 3 == 1 ? 0.8f : 0.6f;
            camera3d_clamp(&camera, map_width, map_height);
            snprintf(name, sizeof(name), "%s-ruins%d", stem, i);
            render(dir, name, &camera, pixels, width, height, &fraction);
        }
        printf("  ruins at %d,%d\n", px, py);
    }
    if (getenv("RENDER3D_LOOK")) {
        choose_baths();
        choose_grandeur();
        choose_goods();
        dry_out();
        change_climate();
        scene3d_invalidate();
        scene3d_update();
        // one picture from <x>,<y>,<yaw in degrees>,<distance, 0 to stand there>,<pitch in degrees>: for looking at
        float at[5] = { cx, cz, -135, 8, 35 };
        sscanf(getenv("RENDER3D_LOOK"), "%f,%f,%f,%f,%f", &at[0], &at[1], &at[2], &at[3], &at[4]);
        camera3d_init(&camera, at[0], at[1], at[2] * (float) M_PI / 180);
        camera.distance = at[3];
        camera.orbit_pitch = at[4] * (float) M_PI / 180;
        if (at[3] <= 0) {
            camera.mode = CAMERA3D_STREET;
            camera.street_pitch = -camera.orbit_pitch;
        }
        camera3d_clamp(&camera, map_width, map_height);
        snprintf(name, sizeof(name), "%s-look", stem);
        render(dir, name, &camera, pixels, width, height, &fraction);
        texture3d_finish_hd();
        render(dir, name, &camera, pixels, width, height, &fraction);
        free(pixels);
        return;
    }
    if (getenv("RENDER3D_PHOTO")) {
        // photos as the game saves them: <x>,<y>,<tiles across>[,1 for the map alone[,pixels to a tile]]. For looking at
        photo3d_request request = { .x = cx, .z = cz, .yaw = (float) (-3 * M_PI / 4), .tiles_across = 24, .aspect = 1.6f,
            .background = 0xe9dfc6, .night = getenv("RENDER3D_PHASE") != 0 };
        sscanf(getenv("RENDER3D_PHOTO"), "%f,%f,%f,%d,%f", &request.x, &request.z, &request.tiles_across, &request.map_only,
            &request.scale);
        if (request.map_only) {
            photo3d_size(&request, &width, &height);
        }
        snprintf(name, sizeof(name), "%s/%s-photo.ppm", dir, stem);
        take_photo_file(&request, name);
        free(pixels);
        return;
    }
    if (getenv("RENDER3D_CITY")) {
        // where most people live close together, from above and from three sides: for looking at, no checks
        float hx = 0, hz = 0;
        double best_people = 0;
        for (int i = 1; i <= building_get_highest_id(); i++) {
            building *b = building_get(i);
            if (b->state != BUILDING_STATE_IN_USE || !b->house_size || b->house_population <= 0) {
                continue;
            }
            double people = 0;
            for (int j = 1; j <= building_get_highest_id(); j++) {
                building *o = building_get(j);
                if (o->state == BUILDING_STATE_IN_USE && o->house_size && abs(o->x - b->x) <= 6 &&
                    abs(o->y - b->y) <= 6) {
                    people += o->house_population;
                }
            }
            if (people > best_people) {
                best_people = people;
                hx = b->x + b->house_size * 0.5f;
                hz = b->y + b->house_size * 0.5f;
            }
        }
        if (best_people > 0) {
            static const float YAWS[4] = { 0.6f, 2.2f, 3.9f, 5.3f };
            static const float DISTANCES[4] = { 26, 16, 11, 40 };
            static const float PITCHES[4] = { 0.75f, 0.55f, 0.32f, 0.9f };
            for (int i = 0; i < 4; i++) {
                camera3d_init(&camera, hx, hz, YAWS[i]);
                camera.distance = DISTANCES[i];
                camera.orbit_pitch = PITCHES[i];
                camera3d_clamp(&camera, map_width, map_height);
                snprintf(name, sizeof(name), "%s-city%d", stem, i);
                render(dir, name, &camera, pixels, width, height, &fraction);
            }
        }
    }
    if (getenv("RENDER3D_STREETS")) {
        // street views next to the best house and the biggest building: for looking at, no checks
        int picks[2] = { 0, 0 };
        for (int i = 1; i <= building_get_highest_id(); i++) {
            building *b = building_get(i);
            if (b->state != BUILDING_STATE_IN_USE) {
                continue;
            }
            if (b->house_size && (!picks[0] || b->subtype.house_level > building_get(picks[0])->subtype.house_level)) {
                picks[0] = i;
            }
            if (!b->house_size && (!picks[1] || b->size > building_get(picks[1])->size)) {
                picks[1] = i;
            }
        }
        for (int p = 0; p < 2; p++) {
            if (!picks[p]) {
                continue;
            }
            building *b = building_get(picks[p]);
            int found_road = 0;
            for (int r = 1; r < 6 && !found_road; r++) {
                for (int dy = -r; dy <= b->size + r - 1 && !found_road; dy++) {
                    for (int dx = -r; dx <= b->size + r - 1 && !found_road; dx++) {
                        if (scene3d_is_walkable(b->x + dx, b->y + dy)) {
                            camera3d_init(&camera, b->x + dx + 0.5f, b->y + dy + 0.5f, 0);
                            found_road = 1;
                        }
                    }
                }
            }
            if (!found_road) {
                continue;
            }
            camera3d_set_mode(&camera, CAMERA3D_STREET);
            for (int i = 0; i < 4; i++) {
                camera.yaw = (float) (i * M_PI / 2 + 0.35);
                snprintf(name, sizeof(name), "%s-walk%d%d", stem, p, i);
                render(dir, name, &camera, pixels, width, height, &fraction);
            }
        }
    }
    // four orbit angles
    for (int i = 0; i < 4; i++) {
        camera3d_init(&camera, cx, cz, (float) (-M_PI * 3 / 4 + i * M_PI / 2 + 0.3));
        camera3d_clamp(&camera, map_width, map_height);
        snprintf(name, sizeof(name), "%s-orbit%d", stem, i);
        render(dir, name, &camera, pixels, width, height, &fraction);
        CHECK(fraction > 0.3, "orbit view %d shows the city (%.0f%% of the picture)", i, fraction * 100);
    }
    // close-up, steep
    camera3d_init(&camera, cx, cz, 0.7f);
    camera.distance = 8;
    camera.orbit_pitch = 0.9f;
    snprintf(name, sizeof(name), "%s-close", stem);
    render(dir, name, &camera, pixels, width, height, &fraction);
    CHECK(fraction > 0.9, "close-up fills the picture (%.0f%%)", fraction * 100);
    // overview of the whole map
    camera3d_init(&camera, map_width / 2.0f, map_height / 2.0f, (float) (-M_PI * 3 / 4));
    camera.distance = 150;
    camera.orbit_pitch = 1.0f;
    snprintf(name, sizeof(name), "%s-overview", stem);
    render(dir, name, &camera, pixels, width, height, &fraction);
    CHECK(fraction > 0.2, "overview shows the map (%.0f%%)", fraction * 100);
    // top-down
    camera3d_init(&camera, cx, cz, (float) (-M_PI / 2));
    camera.distance = 30;
    camera.orbit_pitch = 1.5f;
    snprintf(name, sizeof(name), "%s-top", stem);
    render(dir, name, &camera, pixels, width, height, &fraction);
    // hills
    if (elevated) {
        camera3d_init(&camera, (float) (ex / elevated), (float) (ey / elevated), 0.9f);
        camera.distance = 18;
        camera.orbit_pitch = 0.5f;
        snprintf(name, sizeof(name), "%s-hills", stem);
        render(dir, name, &camera, pixels, width, height, &fraction);
    }
    // street view: find a walkable road tile near the centre
    camera3d_init(&camera, cx, cz, 0.4f);
    int found = 0;
    for (int r = 0; r < 30 && !found; r++) {
        for (int dy = -r; dy <= r && !found; dy++) {
            for (int dx = -r; dx <= r && !found; dx++) {
                int x = (int) cx + dx, y = (int) cz + dy;
                if (scene3d_is_walkable(x, y)) {
                    camera.target_x = x + 0.5f;
                    camera.target_z = y + 0.5f;
                    found = 1;
                }
            }
        }
    }
    CHECK(found, "found a walkable tile for street view");
    camera3d_set_mode(&camera, CAMERA3D_STREET);
    for (int i = 0; i < 2; i++) {
        camera.yaw = (float) (0.4 + i * M_PI);
        snprintf(name, sizeof(name), "%s-street%d", stem, i);
        render(dir, name, &camera, pixels, width, height, &fraction);
        CHECK(fraction > 0.25, "street view %d shows the city (%.0f%%)", i, fraction * 100);
    }
    // walking never ends inside a blocked tile
    float before_x = camera.street_x, before_z = camera.street_z;
    for (int i = 0; i < 200; i++) {
        camera.yaw += 0.05f;
        camera3d_walk(&camera, 0, 0.1f, scene3d_is_walkable);
    }
    CHECK(scene3d_is_walkable((int) camera.street_x, (int) camera.street_z),
        "street walking stays on walkable tiles (moved %.1f tiles)",
        (double) sqrtf((camera.street_x - before_x) * (camera.street_x - before_x) +
            (camera.street_z - before_z) * (camera.street_z - before_z)));

    check_moving_parts();
    check_aqueducts();
    check_dry_water_supply();
    check_rubble();
    check_photo(cx, cz);
    if (getenv("RENDER3D_TRIANGLES")) {
        list_triangles();
    }

    // picking: a ray straight down hits the tile below
    int tx, ty;
    vec3 hit;
    int ok = scene3d_raycast(v3(cx + 0.5f, 20, cz + 0.5f), v3(0, -1, 0), 100, &tx, &ty, &hit);
    CHECK(ok && tx == (int) (cx + 0.5f) && ty == (int) (cz + 0.5f), "ray straight down hits tile %d,%d", tx, ty);

    // the scene follows changes on the map: run the game a little and rebuild
    setting_reset_speeds(500, setting_scroll_speed());
    unsigned int millis = 0;
    for (int i = 0; i < 200; i++) {
        millis += 2;
        time_set_millis(millis);
        game_run();
    }
    time_set_millis(millis + 1000);
    scene3d_update();
    CHECK(scene3d_static_triangle_count() > 0, "scene still valid after the game ran (%d triangles)",
        scene3d_static_triangle_count());
    check_threads(cx + 0.5f, cz + 0.5f);
    check_gradual(cx + 0.5f, cz + 0.5f);
    free(pixels);
}

#ifdef RENDER3D_ART
#ifdef RENDER3D_ART
#include "graphics/graphics.h"
#include "graphics/image.h"
#include "map/building.h"
#include "city/view.h"
#include "map/orientation.h"

// the picture group of each house level (as building/house.c has it)
static const int HOUSE_GROUP[20] = {
    GROUP_BUILDING_HOUSE_TENT, GROUP_BUILDING_HOUSE_TENT, GROUP_BUILDING_HOUSE_SHACK, GROUP_BUILDING_HOUSE_SHACK,
    GROUP_BUILDING_HOUSE_HOVEL, GROUP_BUILDING_HOUSE_HOVEL, GROUP_BUILDING_HOUSE_CASA, GROUP_BUILDING_HOUSE_CASA,
    GROUP_BUILDING_HOUSE_INSULA_1, GROUP_BUILDING_HOUSE_INSULA_1, GROUP_BUILDING_HOUSE_INSULA_2,
    GROUP_BUILDING_HOUSE_INSULA_2, GROUP_BUILDING_HOUSE_VILLA_1, GROUP_BUILDING_HOUSE_VILLA_1,
    GROUP_BUILDING_HOUSE_VILLA_2, GROUP_BUILDING_HOUSE_VILLA_2, GROUP_BUILDING_HOUSE_PALACE_1,
    GROUP_BUILDING_HOUSE_PALACE_1, GROUP_BUILDING_HOUSE_PALACE_2, GROUP_BUILDING_HOUSE_PALACE_2
};

// a picture to show in place of the map's, for a stand-in building (see compare_buildings)
static int stand_in_image;
// the name of the picture to write, if not the building's type
static const char *compare_name;

// RENDER3D_COMPARE=<type>[,<type>...] or "all": for each building type found in the save writes
// compare-<type>.ppm: the game's 2D picture | the 3D model from the 2D angle | from the opposite side |
// the first two over each other
/** Draws a building's picture: pass 0 its footprint, pass 1 its top and animation (as the game does) */
static void compose_2d(const building *b, color_t *pixels, int w, int h, int xd, int yd, int pass)
{
    int image_id = stand_in_image ? stand_in_image : map_image_at(b->grid_offset);
    const image *img = image_get(image_id);
    graphics_push_canvas(pixels, w, h);
    if (pass == 0) {
        image_draw_isometric_footprint_from_draw_tile(image_id, xd, yd, 0);
        graphics_pop_canvas();
        return;
    }
    image_draw_isometric_top_from_draw_tile(image_id, xd, yd, 0);
    if (b->type == BUILDING_GRANARY) {
        int stored = b->data.granary.resource_stored[RESOURCE_NONE];
        int base = image_group(GROUP_BUILDING_GRANARY);
        image_draw(base + 1, xd + img->sprite_offset_x, yd + 60 + img->sprite_offset_y - img->height);
        if (stored < 2400) image_draw(base + 2, xd + 33, yd - 60);
        if (stored < 1800) image_draw(base + 3, xd + 56, yd - 50);
        if (stored < 1200) image_draw(base + 4, xd + 91, yd - 50);
        if (stored < 600) image_draw(base + 5, xd + 117, yd - 62);
        image_draw(image_id + 1 + 5, xd + 77, yd - 49);
    } else if (b->type == BUILDING_WAREHOUSE) {
        image_draw(image_group(GROUP_BUILDING_WAREHOUSE) + 17, xd - 4, yd - 42);
    } else if (img->num_animation_sprites && b->type != BUILDING_HIPPODROME) {
        static const int ydiff[6] = {0, 30, 45, 60, 75, 90};
        int size = b->size > 5 ? 5 : b->size;
        image_draw(image_id + 1, xd + img->sprite_offset_x, yd + ydiff[size] + img->sprite_offset_y - img->height);
    }
    graphics_pop_canvas();
}

/** A plain picture (a farm's crop tile) at its draw tile */
static void compose_plain(int image_id, color_t *pixels, int w, int h, int xd, int yd, int pass)
{
    graphics_push_canvas(pixels, w, h);
    if (pass == 0) {
        image_draw_isometric_footprint_from_draw_tile(image_id, xd, yd, 0);
    } else {
        image_draw_isometric_top_from_draw_tile(image_id, xd, yd, 0);
    }
    graphics_pop_canvas();
}

/**
 * Writes a 2D picture of w by h, the 3D view with (mx, mz) at the picture's (cx, cy), the view from behind,
 * and the first two over each other
 */
static void write_comparison(const char *dir, const char *name, const color_t *flat, int w, int h, float cx, float cy, float mx, float mz)
{
    // everything at twice the size
    int W = w * 2, H = h * 2;
    int panels = 4;
    color_t *sheet = malloc((size_t) W * panels * H * sizeof(color_t));
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            color_t c = flat[(y / 2) * w + x / 2];
            sheet[y * W * panels + x] = c & 0xffffff;
        }
    }
    // 3D: nearly orthographic, the target in the middle of a frame twice as big, then cropped
    int RW = W * 2, RH = H * 2;
    color_t *render3d = malloc((size_t) RW * RH * sizeof(color_t));
    const float distance = 120.0f; // far, for a nearly flat projection (no simpler far models when solo)
    const float pixels_per_unit = 2.0f * 30.0f * 1.41421356f; // a tile's diagonal is 60 pixels wide
    camera3d_set_orbit_fov(2.0f * atanf(RH / (2.0f * distance * pixels_per_unit)));
    for (int p = 1; p < 3; p++) {
        camera3d cam;
        camera3d_init(&cam, mx, mz, (float) (-3 * M_PI / 4 + (p - 1) * M_PI));
        cam.distance = distance;
        cam.orbit_pitch = (float) (M_PI / 6);
        memset(render3d, 0, (size_t) RW * RH * sizeof(color_t));
        view3d_render(render3d, RW, 0, 0, RW, RH, &cam, 0);
        texture3d_finish_hd();
        view3d_render(render3d, RW, 0, 0, RW, RH, &cam, 0);
        int ox = RW / 2 - (int) (cx * 2), oy = RH / 2 - (int) (cy * 2);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                sheet[y * W * panels + p * W + x] = render3d[(y + oy) * RW + x + ox] & 0xffffff;
            }
        }
    }
    camera3d_set_orbit_fov(0);
    // the 2D picture over the 3D one, half and half, for checking the outline
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            color_t a = sheet[y * W * panels + x], c = sheet[y * W * panels + W + x];
            sheet[y * W * panels + 3 * W + x] = ((a >> 1) & 0x7f7f7f) + ((c >> 1) & 0x7f7f7f);
        }
    }
    write_ppm(dir, name, sheet, W * panels, H);
    free(render3d);
    free(sheet);
}

static void compare_building(const building *b, const char *dir)
{
    // a building in several parts (the hippodrome) is shown whole: every part's picture at its place
    const building *parts[4] = { b };
    int count = 1;
    while (count < 4 && parts[count - 1]->next_part_building_id > 0) {
        parts[count] = building_get(parts[count - 1]->next_part_building_id);
        count++;
    }
    // each picture's own footprint (a warehouse's picture covers one of its nine tiles); its draw
    // tile is the left corner tile (x, y + size - 1), at screen (30 * (x - y), 15 * (x + y))
    int u_min = 1 << 20, u_max = -(1 << 20), v_min = 1 << 20, v_max = -(1 << 20), top = 0;
    int sizes[4], us[4], vs[4];
    float wx0 = 1e9f, wz0 = 1e9f, wx1 = -1e9f, wz1 = -1e9f;
    for (int i = 0; i < count; i++) {
        const building *p = parts[i];
        sizes[i] = map_property_multi_tile_size(p->grid_offset);
        int image_id = stand_in_image ? stand_in_image : map_image_at(p->grid_offset);
        const image *img = image_get(image_id);
        if (!img || img->width <= 0) {
            return;
        }
        if (count > 1) {
            printf("    part %d: building %d at %d,%d size %d picture size %d image %d (%dx%d)\n", i, p->id, p->x, p->y,
                p->size, sizes[i], image_id, img->width, img->height);
        }
        us[i] = p->x - (p->y + sizes[i] - 1);
        vs[i] = p->x + (p->y + sizes[i] - 1);
        u_min = us[i] < u_min ? us[i] : u_min;
        u_max = us[i] + 2 * sizes[i] > u_max ? us[i] + 2 * sizes[i] : u_max;
        v_min = vs[i] < v_min ? vs[i] : v_min;
        v_max = vs[i] > v_max ? vs[i] : v_max;
        int rise = img->height - 15 * sizes[i] - 15;
        top = rise > top ? rise : top;
        int bs = p->size > 0 ? p->size : 1;
        wx0 = fminf(wx0, (float) p->x);
        wz0 = fminf(wz0, (float) p->y);
        wx1 = fmaxf(wx1, (float) (p->x + bs));
        wz1 = fmaxf(wz1, (float) (p->y + bs));
    }
    // a farm's crops are tiles of their own south and east of the farmhouse
    int crops = 0, crop_image[5], crop_u[5], crop_v[5];
    if (building_is_farm(b->type)) {
        static const int CX[5] = { 0, 1, 2, 2, 2 }, CY[5] = { 2, 2, 2, 1, 0 };
        for (int i = 0; i < 5; i++) {
            int tx = b->x + CX[i], ty = b->y + CY[i];
            // the crop picture by the farm's own type and growth (a stand-in farm shows its own crop)
            int growth = b->data.industry.progress / 10 - 4 * i;
            growth = growth < 0 ? 0 : (growth > 4 ? 4 : growth);
            crop_image[crops] = image_group(GROUP_BUILDING_FARM_CROPS) + 5 * (b->type - BUILDING_WHEAT_FARM) + growth;
            crop_u[crops] = tx - ty;
            crop_v[crops] = tx + ty;
            u_min = crop_u[crops] < u_min ? crop_u[crops] : u_min;
            u_max = crop_u[crops] + 2 > u_max ? crop_u[crops] + 2 : u_max;
            v_min = crop_v[crops] < v_min ? crop_v[crops] : v_min;
            v_max = crop_v[crops] > v_max ? crop_v[crops] : v_max;
            crops++;
        }
        wx0 = (float) b->x;
        wz0 = (float) b->y;
        wx1 = (float) (b->x + 3);
        wz1 = (float) (b->y + 3);
    }
    const int pad = 12;
    int w = (u_max - u_min) * 30 + 2 * pad;
    int h = (v_max - v_min) * 15 + top + 2 * pad + 60 + 15 * sizes[0];
    color_t *flat = malloc((size_t) w * h * sizeof(color_t));
    for (int i = 0; i < w * h; i++) {
        flat[i] = 0xff000000 | 0x7f8f6f;
    }
    int x_origin = pad - u_min * 30, y_origin = pad + top + 40 - v_min * 15;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < crops; i++) {
            compose_plain(crop_image[i], flat, w, h, x_origin + crop_u[i] * 30, y_origin + crop_v[i] * 15, pass);
        }
        for (int i = 0; i < count; i++) {
            compose_2d(parts[i], flat, w, h, x_origin + us[i] * 30, y_origin + vs[i] * 15, pass);
        }
    }
    // the middle of the whole footprint in the 2D picture (for one building of size s with its draw
    // tile at (xd, yd) this is (xd + 30 s, yd + 15))
    float mx = (wx0 + wx1) / 2, mz = (wz0 + wz1) / 2;
    float cx = x_origin + 30.0f * (mx - mz) + 30.0f, cy = y_origin + 15.0f * (mx + mz);

    char name[64];
    if (compare_name) {
        snprintf(name, sizeof(name), "%.60s", compare_name);
    } else {
        snprintf(name, sizeof(name), "compare-%03d", b->type);
    }
    write_comparison(dir, name, flat, w, h, cx, cy, mx, mz);
    free(flat);
}

/**
 * RENDER3D_ANIMATIONS=1: every picture with an animation in the building groups: the picture with each
 * frame over it, side by side (anim-<group>-<picture>.ppm), and its number of frames, speed and place
 */
static void dump_animations(const char *dir)
{
    static const int ydiff[6] = {0, 30, 45, 60, 75, 90};
    for (int group = 1; group < 250; group++) {
        int first = image_group(group), end = image_group(group + 1);
        if (group == GROUP_BUILDING_FARM_HOUSE + 1 || end <= first || end - first > 160) {
            end = first + 40;
        }
        for (int id = first; id < end; id++) {
            const image *img = image_get(id);
            if (!img || img->num_animation_sprites <= 0 || img->num_animation_sprites > 60 || img->draw.type != 30) {
                continue;
            }
            int size = (img->width + 2) / 60;
            if (size < 1 || size > 5) {
                continue;
            }
            int n = img->num_animation_sprites, w = img->width + 60, h = img->height + 70;
            int xd = 30, yd = h - 40 - 15 * (size - 1);
            printf("  group %d picture %d size %d: %d frames%s speed %d at %d,%d frame %dx%d\n", group, id - first, size,
                n, img->animation_can_reverse ? " (back and forth)" : "", img->animation_speed_id, img->sprite_offset_x,
                img->sprite_offset_y, image_get(id + 1)->width, image_get(id + 1)->height);
            int shown = n > 12 ? 12 : n;
            color_t *sheet = calloc((size_t) w * (shown + 1) * h, sizeof(color_t));
            color_t *one = malloc((size_t) w * h * sizeof(color_t));
            for (int f = 0; f <= shown; f++) {
                for (int i = 0; i < w * h; i++) {
                    one[i] = 0x5a7a3a;
                }
                graphics_push_canvas(one, w, h);
                image_draw_isometric_footprint_from_draw_tile(id, xd, yd, 0);
                image_draw_isometric_top_from_draw_tile(id, xd, yd, 0);
                if (f) {
                    int frame = 1 + (f - 1) * n / shown;
                    image_draw(id + frame, xd + img->sprite_offset_x,
                        yd + ydiff[size] + img->sprite_offset_y - img->height);
                }
                graphics_pop_canvas();
                for (int y = 0; y < h; y++) {
                    memcpy(&sheet[y * w * (shown + 1) + f * w], &one[y * w], (size_t) w * sizeof(color_t));
                }
            }
            char name[64];
            snprintf(name, sizeof(name), "anim-%03d-%02d", group, id - first);
            write_ppm(dir, name, sheet, w * (shown + 1), h);
            free(sheet);
            free(one);
        }
    }
}

/**
 * RENDER3D_MOVING=<yaw in degrees>[,<zoom>]: with RENDER3D_COMPARE, the building at work at eight
 * moments of its movement (moving-<type>.ppm)
 */
static void show_moving(const building *b, const char *dir, const char *view)
{
    model_motion motion;
    if (!model_building_motion(b, &motion)) {
        return;
    }
    printf("    moves: state %x, %d poses in %d ms\n", (unsigned int) motion.state, motion.frames, motion.millis);
    enum { W = 440, H = 400, COLUMNS = 4, ROWS = 2 };
    float yaw = (float) atof(view) * (float) M_PI / 180;
    const char *comma = strchr(view, ',');
    float zoom = comma ? (float) atof(comma + 1) : 1;
    color_t *sheet = calloc((size_t) W * COLUMNS * H * ROWS, sizeof(color_t));
    const float distance = 120.0f;
    camera3d_set_orbit_fov(2.0f * atanf(H / (2.0f * distance * W * zoom / (1.5f * b->size))));
    for (int k = 0; k < COLUMNS * ROWS; k++) {
        camera3d cam;
        camera3d_init(&cam, b->x + b->size / 2.0f, b->y + b->size / 2.0f, (float) (-3 * M_PI / 4) + yaw);
        cam.distance = distance;
        cam.orbit_pitch = (float) (M_PI / 6);
        time_set_millis((time_millis) (100000 + motion.millis * k / (COLUMNS * ROWS)));
        for (int pass = 0; pass < 2; pass++) {
            view3d_render(&sheet[(k / COLUMNS) * H * W * COLUMNS + (k % COLUMNS) * W], W * COLUMNS, 0, 0, W, H, &cam, 0);
            texture3d_finish_hd();
        }
    }
    camera3d_set_orbit_fov(0);
    char name[64];
    snprintf(name, sizeof(name), "moving-%03d", b->type);
    write_ppm(dir, name, sheet, W * COLUMNS, H * ROWS);
    free(sheet);
}

/** RENDER3D_FARM_GROWTH=<progress 0..200>: a farm at a chosen growth, in both pictures */
static void farm_growth(building *b)
{
    if (building_is_farm(b->type) && getenv("RENDER3D_FARM_GROWTH")) {
        b->data.industry.progress = (short) atoi(getenv("RENDER3D_FARM_GROWTH"));
    }
}

static void look_at_plot(const char *dir, const char *name, int px, int py, int size);

/** RENDER3D_BRIDGE=1 with RENDER3D_LOOK_HOUSE: a shore, a middle piece of each bridge and a pier, as bridge-<0 to 3>.ppm */
static void look_at_bridges(const char *dir)
{
    int done[4] = { 0 };
    for (int y = 0; y < map_grid_height(); y++) {
        for (int x = 0; x < map_grid_width(); x++) {
            if (!map_is_bridge(map_grid_offset(x, y))) {
                continue;
            }
            int sprite = map_sprite_bridge_at(map_grid_offset(x, y));
            int what = sprite < 1 ? -1 : sprite <= 4 ? 0 : (sprite <= 6 ? 1 : (sprite <= 10 ? 2 : (sprite >= 14 ? 3 : -1)));
            if (what >= 0 && !done[what]) {
                done[what] = 1;
                char name[32];
                snprintf(name, sizeof(name), "bridge-%d", what);
                look_at_plot(dir, name, x, y, 1);
            }
        }
    }
}

/** The plot at (px, py) as seen from RENDER3D_LOOK_HOUSE=<yaw in degrees>,<distance>,<pitch in degrees>[,<tiles east>,<tiles south>[,<height>]] */
static void look_at_plot(const char *dir, const char *name, int px, int py, int size)
{
    float at[6] = { -135, 4, 35 };
    int given = sscanf(getenv("RENDER3D_LOOK_HOUSE"), "%f,%f,%f,%f,%f,%f", &at[0], &at[1], &at[2], &at[3], &at[4], &at[5]);
    camera3d cam;
    camera3d_init(&cam, px + size / 2.0f + at[3], py + size / 2.0f + at[4], at[0] * (float) M_PI / 180);
    cam.distance = at[1] * size;
    cam.orbit_pitch = at[2] * (float) M_PI / 180;
    if (given == 6) {
        // by someone in the street who looks at what is that high up
        cam.mode = CAMERA3D_STREET;
        cam.street_x -= cam.distance * cosf(cam.yaw);
        cam.street_z -= cam.distance * sinf(cam.yaw);
        cam.street_pitch = atan2f(at[5] - CAMERA3D_EYE_HEIGHT, cam.distance);
    }
    const int w = 700, h = 520;
    color_t *pixels = calloc((size_t) w * h, sizeof(color_t));
    view3d_render(pixels, w, 0, 0, w, h, &cam, 0);
    texture3d_finish_hd();
    view3d_render(pixels, w, 0, 0, w, h, &cam, 0);
    write_ppm(dir, name, pixels, w, h);
    free(pixels);
}

/**
 * RENDER3D_FIGURES="<type>,<resource>,<loads>,<action>,<image group>,<image>[,<cart's group>,<cart's image>,<behind>][;...]":
 * walkers, animals and boats in the eight directions, the game's pictures over the models, as figure-<n>.ppm.
 * Group -<n> is the pictures of enemy n. With RENDER3D_LOOK_HOUSE, from nearby instead.
 */
static void compare_figures(const char *dir, const char *list)
{
    enum { ZOOM = 5, W = 100 * ZOOM, H = 96 * ZOOM };
    char copy[1024];
    snprintf(copy, sizeof(copy), "%s", list);
    int n = 0, land = 0, sea = 0;
    // a clear place on land and one on the water
    for (int y = 6; y < map_grid_height() - 6; y++) {
        for (int x = 6; x < map_grid_width() - 6; x++) {
            int clear = 1, wet = 1;
            for (int i = 0; i < 49; i++) {
                int offset = map_grid_offset(x - 3 + i % 7, y - 3 + i / 7);
                clear &= !(map_terrain_get(offset) & TERRAIN_NOT_CLEAR) && !map_elevation_at(offset);
                wet &= map_terrain_get(offset) == TERRAIN_WATER;
            }
            land = clear && !land ? map_grid_offset(x, y) : land;
            sea = wet && !sea ? map_grid_offset(x, y) : sea;
        }
    }
    for (char *token = strtok(copy, ";"); token; token = strtok(0, ";"), n++) {
        int v[9] = { 0, 0, 0, 0, 0, 0, -1, 0, 0 };
        sscanf(token, "%d,%d,%d,%d,%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8]);
        int boat = v[0] == FIGURE_TRADE_SHIP || v[0] == FIGURE_FISHING_BOAT || v[0] == FIGURE_SHIPWRECK || v[0] == FIGURE_FLOTSAM ||
            v[0] == FIGURE_FISH_GULLS, offset = boat ? sea : land, x = map_grid_offset_to_x(offset), y = map_grid_offset_to_y(offset);
        figure *f = figure_create((figure_type) v[0], x, y, DIR_0_TOP);
        f->resource_id = (unsigned char) v[1];
        f->loads_sold_or_carrying = (unsigned char) v[2];
        f->action_state = (unsigned char) v[3];
        f->is_boat = (unsigned char) boat;
        f->is_ghost = 0;
        f->cart_image_id = v[6] >= 0;
        f->cross_country_x = (unsigned short) (x * 15);
        f->cross_country_y = (unsigned short) (y * 15);
        char name[32];
        snprintf(name, sizeof(name), "figure-%d", n);
        if (getenv("RENDER3D_LOOK_HOUSE")) {
            f->direction = 2; // towards +x
            look_at_plot(dir, name, x, y, 1);
            map_figure_delete(f);
            f->state = FIGURE_STATE_DEAD;
            continue;
        }
        if (v[4] < 0) {
            image_load_enemy(-v[4] - 1);
        }
        color_t *sheet = calloc((size_t) W * 8 * H * 2, sizeof(color_t));
        const float distance = 60.0f;
        camera3d_set_orbit_fov(2.0f * atanf(H / (2.0f * distance * ZOOM * 30.0f * 1.41421356f)));
        for (int d = 0; d < 8; d++) {
            const image *body = v[4] < 0 ? image_get_enemy(v[5] + d) : image_get(image_group(v[4]) + v[5] + d);
            color_t flat[100 * 96];
            for (int i = 0; i < 100 * 96; i++) {
                flat[i] = boat ? 0xff40508c : 0xff7f8f6f;
            }
            graphics_push_canvas(flat, 100, 96);
            f->direction = d;
            int px = 50 - body->sprite_offset_x, py = 60 - body->sprite_offset_y;
            int cart_first = v[8] ? d > 1 && d < 7 : !(d > 1 && d < 7);
            if (v[6] >= 0) {
                figure_image_set_cart_offset(f, v[8] ? (d + 4) % 8 : d);
                if (cart_first) {
                    image_draw(image_group(v[6]) + v[7] + d, px + f->x_offset_cart, py + f->y_offset_cart);
                }
            }
            if (v[4] < 0) {
                image_draw_enemy(v[5] + d, px, py);
            } else {
                image_draw(image_group(v[4]) + v[5] + d, px, py);
            }
            if (v[6] >= 0 && !cart_first) {
                image_draw(image_group(v[6]) + v[7] + d, px + f->x_offset_cart, py + f->y_offset_cart);
            }
            graphics_pop_canvas();
            for (int i = 0; i < W * H; i++) {
                sheet[(i / W) * W * 8 + d * W + i % W] = flat[(i / W / ZOOM) * 100 + i % W / ZOOM] & 0xffffff;
            }
            camera3d cam;
            camera3d_init(&cam, x + 0.5f, y + 0.5f, (float) (-3 * M_PI / 4));
            cam.distance = distance;
            cam.orbit_pitch = (float) (M_PI / 6);
            view3d_render(&sheet[W * 8 * H + d * W], W * 8, 0, 0, W, H, &cam, 0);
        }
        camera3d_set_orbit_fov(0);
        write_ppm(dir, name, sheet, W * 8, H * 2);
        free(sheet);
        map_figure_delete(f);
        f->state = FIGURE_STATE_DEAD;
    }
}

/** RENDER3D_FIRES=1: the five pictures of a burning ruin, compared as fire-<0 to 4>.ppm, or seen from RENDER3D_LOOK_HOUSE */
static void compare_fires(const char *dir)
{
    int px = -1, py = -1;
    for (int y = 4; y < map_grid_height() - 10 && px < 0; y++) {
        for (int x = 4; x < map_grid_width() - 10 && px < 0; x++) {
            int clear = 1;
            for (int i = 0; i < 25 && clear; i++) {
                clear = !(map_terrain_get(map_grid_offset(x + i % 5, y + i / 5)) & TERRAIN_NOT_CLEAR);
            }
            if (clear) {
                px = x + 2;
                py = y + 2;
            }
        }
    }
    for (int k = 0; k < 5 && px >= 0; k++) {
        building *b = building_create(BUILDING_BURNING_RUIN, px, py);
        b->state = BUILDING_STATE_IN_USE;
        b->size = 1;
        b->fire_duration = 8;
        int image_id = k ? image_group(GROUP_TERRAIN_RUBBLE_GENERAL) + 9 * (k - 1) : image_group(GROUP_TERRAIN_RUBBLE_TENT);
        map_building_tiles_add(b->id, px, py, 1, image_id, TERRAIN_BUILDING);
        mesh model;
        mesh_init(&model);
        models_burning_ruin(&model, k, 7);
        int stones = model.count / 3, detail = 0;
        for (int i = 0; i < stones; i++) {
            detail += model.flags[i] & MESH_DETAIL;
        }
        mesh_clear(&model);
        model_ruin_fire(&model, k, 7, 3, 0);
        int flames = model.count / 3;
        mesh_clear(&model);
        model_ruin_fire(&model, k, 7, 3, 1);
        printf("  triangles of fire %d: ruin %d, without detail %d, flames %d, from afar %d\n", k, stones, stones - detail, flames, model.count / 3);
        mesh_free(&model);
        char name[32];
        snprintf(name, sizeof(name), "fire-%d", k);
        scene3d_set_solo_building(b->id);
        scene3d_invalidate();
        scene3d_update();
        if (getenv("RENDER3D_LOOK_HOUSE")) {
            look_at_plot(dir, name, px, py, 1);
        } else {
            compare_name = name;
            compare_building(b, dir);
            compare_name = 0;
        }
        map_building_tiles_remove(b->id, px, py);
        b->state = BUILDING_STATE_UNUSED;
    }
}

/**
 * RENDER3D_NATURE=<letter>[:<first>:<count>:<columns>]: pictures of the land on cleared ground, a tile apart, compared
 * as nature.ppm, or the one in the middle seen from RENDER3D_LOOK_HOUSE. T trees, S scrub, R rocks, E rocks on hills, W water, H hills, C cracks, M meadows, G grass
 */
static void compare_nature(const char *dir, const char *what)
{
    static const struct {
        char letter;
        int group, count, columns, gap, terrain;
    } KINDS[] = {
        { 'T', GROUP_TERRAIN_TREE, 32, 8, 1, TERRAIN_TREE }, { 'S', GROUP_TERRAIN_SHRUB, 8, 4, 1, TERRAIN_SHRUB },
        { 'M', GROUP_TERRAIN_MEADOW, 12, 4, 0, TERRAIN_MEADOW }, { 'G', GROUP_TERRAIN_GRASS_2, 8, 4, 0, 0 },
        // H: hills with two ramps; C: the cracks of an earthquake
        { 'H', GROUP_TERRAIN_ELEVATION, 0, 1, 1, 0 }, { 'C', GROUP_TERRAIN_EARTHQUAKE, 0, 1, 1, 0 },
        // N: gardens, Z: plazas; P: roads, paved and trodden; A: aqueducts with and without water, some over roads
        { 'N', GROUP_TERRAIN_GARDEN, 7, 4, 0, TERRAIN_GARDEN }, { 'Z', GROUP_TERRAIN_PLAZA, 8, 3, 0, TERRAIN_ROAD },
        { 'P', GROUP_TERRAIN_ROAD, 0, 1, 1, 0 }, { 'A', GROUP_BUILDING_AQUEDUCT, 0, 1, 1, 0 },
        // W: a lake with an island, a bay, ponds and a stream (`first` = 1: with a wall along the shore)
        { 'W', GROUP_TERRAIN_WATER, 0, 1, 1, TERRAIN_WATER },
        { 'R', GROUP_TERRAIN_ROCK, 14, 4, 1, TERRAIN_ROCK }, { 'E', GROUP_TERRAIN_ELEVATION_ROCK, 14, 4, 1, TERRAIN_ROCK },
    };
    const int kinds = (int) (sizeof(KINDS) / sizeof(KINDS[0]));
    int k = 0;
    while (k < kinds - 1 && KINDS[k].letter != what[0]) k++;
    int first = 0, count = KINDS[k].count, columns = KINDS[k].columns;
    sscanf(what + 1, ":%d:%d:%d", &first, &count, &columns);
    // as many tiles as the pictures need
    int ACROSS = 1, DOWN = 1;
    for (int i = first, right = 1, tall = 0; i < first + count; i++) {
        int size = (image_get(image_group(KINDS[k].group) + i)->width + 2) / 60;
        right += (size < 1 ? 1 : size) + KINDS[k].gap;
        tall = size > tall ? size : tall;
        ACROSS = right > ACROSS ? right : ACROSS;
        if ((i - first) % columns == columns - 1 || i == first + count - 1) {
            DOWN += (tall < 1 ? 1 : tall) + KINDS[k].gap;
            right = 1;
            tall = 0;
        }
    }
    static const char *const LAKE[12] = {
        "..............", ".~~~~~....~...", ".~~~~~~..~~~..", ".~~~~~~~..~...", ".~~..~~~~.....", ".~~..~~~~~~~~~",
        ".~~~~~~~~~....", "..~~~~~~~..~~.", "...~~~~....~~.", "....~~..~..~..", ".~...~.....~~.", ".....~........"
    };
    // height of the land; r and s are the low and the high tiles of a ramp to the south, e and f to the east
    static const char *const HILLS[12] = {
        "..............", "..........11..", ".....rr..1111.", "..111ss1111111", "..111111111111", "..111122221111", "..ef11222211..", "..ef1122221...",
        "..11111111....", "..111111.11...", "...1111..11...", ".............."
    };
    static const char *const CRACKS[12] = {
        "..............", "..xxxx........", ".....x..x.....", ".....xxxxxxx..", "....x...x..x..", "....x......x..", "..xxxxx....x..", "....x...xxxx..",
        "....x......x..", ".x..xx....xx..", ".............x", ".............."
    };
    // p: paved, d: trodden
    static const char *const ROADS[12] = {
        "..............", ".ppppppp......", ".p..p..p.d.dd.", ".p..p..p.d..d.", ".pppppppdddd..", "...p...p..d...", "...p...pp.d.d.",
        ".p.ppppp..ddd.", ".........d....", ".pp.pp...ddd..", ".pp.p.....d.d.", ".............."
    };
    // a: with water, e: empty; b, c: the same over a paved road; x, y: over a trodden one
    static const char *const CHANNELS[12] = {
        "..............", ".aaaaa....e...", ".a...a....e...", ".a...a.eeeeee.", "pbp..a....e.e.", ".a.aaaa...e.e.", ".aaa.a...pcpe.",
        "...a.a....e.e.", "...abaa...eee.", "....p..d......", ".aaaaaaxa.eye.", ".......d...d.."
    };
    const char kind = what[0];
    if (kind == 'P' || kind == 'A' || kind == 'W' || kind == 'H' || kind == 'C') {
        ACROSS = 14;
        DOWN = 12;
    }
    int px = 1, py = 1, best = 1 << 30;
    for (int y = 1; y < map_grid_height() - DOWN - 1; y++) {
        for (int x = 1; x < map_grid_width() - ACROSS - 1; x++) {
            int in_the_way = 0;
            for (int i = 0; i < ACROSS * DOWN; i++) {
                int offset = map_grid_offset(x + i % ACROSS, y + i / ACROSS);
                in_the_way += map_elevation_at(offset) || map_terrain_is(offset, TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP) ? 50 :
                    map_terrain_is(offset, TERRAIN_BUILDING | TERRAIN_WATER);
            }
            if (in_the_way < best) {
                best = in_the_way;
                px = x;
                py = y;
            }
        }
    }
    printf("  nature at %d,%d, %d in the way\n", px, py, best);
    for (int i = 0; i < ACROSS * DOWN; i++) {
        int offset = map_grid_offset(px + i % ACROSS, py + i / ACROSS);
        map_terrain_set(offset, 0);
        map_building_set(offset, 0);
        map_elevation_set(offset, 0);
        map_image_set(offset, image_group(GROUP_TERRAIN_GRASS_1) + (i * 7 & 7));
        map_property_set_multi_tile_size(offset, 1);
        map_property_set_multi_tile_xy(offset, 0, 0, 1);
    }
    int x = px + 1, y = py + 1, row = 0, column = 0, mx = x, my = y;
    const int start = map_grid_offset(px, py);
    for (int i = 0; i < ACROSS * DOWN && what[0] == 'W'; i++) {
        if (LAKE[i / ACROSS][i % ACROSS] == '~') {
            map_terrain_set(map_grid_offset(px + i % ACROSS, py + i / ACROSS), TERRAIN_WATER);
        } else if (first && LAKE[i / ACROSS][i % ACROSS] == '.' && (i % ACROSS == 0 || i % ACROSS == 8 || i / ACROSS == 0)) {
            map_terrain_set(map_grid_offset(px + i % ACROSS, py + i / ACROSS), TERRAIN_BUILDING);
        }
        mx = px + 5;
        my = py + 4;
    }
    for (int i = 0; i < ACROSS * DOWN && kind == 'H'; i++) {
        char h = HILLS[i / ACROSS][i % ACROSS];
        int offset = map_grid_offset(px + i % ACROSS, py + i / ACROSS);
        map_elevation_set(offset, h == '2' ? 2 : (h == '1' || h == 's' || h == 'f'));
        map_terrain_set(offset, h == 'r' || h == 'e' ? TERRAIN_ACCESS_RAMP : (h == 's' || h == 'f' ? TERRAIN_ELEVATION : 0));
    }
    if (kind == 'H') {
        map_image_context_reset_elevation();
        map_tiles_update_all_elevation();
        mx = px + 6;
        my = py + 5;
    }
    for (int i = 0; i < ACROSS * DOWN && kind == 'C'; i++) {
        if (CRACKS[i / ACROSS][i % ACROSS] == 'x') {
            map_tiles_set_earthquake(px + i % ACROSS, py + i / ACROSS);
        }
        mx = px + 6;
        my = py + 5;
    }
    if (kind == 'P' || kind == 'A') {
        const char *const *plan = kind == 'P' ? ROADS : CHANNELS;
        for (int i = 0; i < ACROSS * DOWN; i++) {
            char c = plan[i / ACROSS][i % ACROSS];
            map_terrain_set(map_grid_offset(px + i % ACROSS, py + i / ACROSS), (strchr("pdbcxy", c) ? TERRAIN_ROAD : 0) |
                (strchr("aebcxy", c) ? TERRAIN_AQUEDUCT : 0));
        }
        map_image_context_reset_water();
        for (int i = 0; i < ACROSS * DOWN; i++) {
            char c = plan[i / ACROSS][i % ACROSS];
            int offset = map_grid_offset(px + i % ACROSS, py + i / ACROSS);
            if (c == 'p' || c == 'd') {
                const terrain_image *img = c == 'p' ? map_image_context_get_paved_road(offset) : map_image_context_get_dirt_road(offset);
                map_image_set(offset, image_group(GROUP_TERRAIN_ROAD) + img->group_offset + img->item_offset + (c == 'p' ? 0 : 49));
            } else if (c != '.') {
                const terrain_image *img = map_image_context_get_aqueduct(offset, 0);
                int picture = img->group_offset + img->item_offset;
                if (strchr("bcxy", c)) {
                    int across = strchr("aebcxy", plan[i / ACROSS][i % ACROSS - 1]) != 0;
                    picture = (strchr("xy", c) ? 8 : 0) + across;
                }
                map_image_set(offset, image_group(strchr("ecy", c) ? GROUP_BUILDING_AQUEDUCT_NO_WATER : GROUP_BUILDING_AQUEDUCT) + picture);
            }
        }
        mx = px + 5;
        my = py + 4;
    }
    if (what[0] == 'W') {
        map_image_context_reset_water();
        map_tiles_update_region_water(px, py, px + ACROSS - 1, py + DOWN - 1);
        for (int i = 0; i < ACROSS * DOWN; i++) {
            map_terrain_remove(map_grid_offset(px + i % ACROSS, py + i / ACROSS), TERRAIN_BUILDING);
        }
    }
    for (int i = first; i < first + count; i++) {
        int image_id = image_group(KINDS[k].group) + i, size = (image_get(image_id)->width + 2) / 60;
        size = size < 1 ? 1 : size;
        if (column == columns || x + size > px + ACROSS) {
            column = 0;
            x = px + 1;
            y += row + KINDS[k].gap;
            row = 0;
        }
        if (y + size > py + DOWN) {
            break;
        }
        for (int t = 0; t < size * size; t++) {
            int offset = map_grid_offset(x + t % size, y + t / size);
            map_terrain_set(offset, KINDS[k].terrain);
            map_image_set(offset, image_id);
            if (kind == 'Z') {
                map_property_mark_plaza_or_earthquake(offset);
            }
            map_property_set_multi_tile_size(offset, size);
            map_property_set_multi_tile_xy(offset, t % size, t / size, t == (size - 1) * size);
        }
        if (i == first + count / 2) {
            mx = x;
            my = y;
        }
        x += size + KINDS[k].gap;
        row = size > row ? size : row;
        column++;
    }
    scene3d_set_photo(getenv("RENDER3D_ALL_DETAIL") ? SCENE3D_PHOTO_DETAIL : 0);
    scene3d_invalidate();
    scene3d_update();
    if (getenv("RENDER3D_LOOK_HOUSE")) {
        look_at_plot(dir, "look-nature", mx, my, 1);
        return;
    }
    const int pad = 12, top = 60;
    const int w = (ACROSS + DOWN) * 30 + 2 * pad, h = (ACROSS + DOWN) * 15 + 2 * pad + top + 30;
    color_t *flat = malloc((size_t) w * h * sizeof(color_t));
    for (int i = 0; i < w * h; i++) {
        flat[i] = 0xff7f8f6f;
    }
    for (int pass = 0; pass < 2; pass++) {
        for (int sum = 0; sum < ACROSS + DOWN; sum++) {
            for (int a = 0; a < ACROSS; a++) {
                int b = sum - a, offset = start + a + b * GRID_SIZE;
                if (b < 0 || b >= DOWN || !map_property_is_draw_tile(offset)) {
                    continue;
                }
                compose_plain(map_image_at(offset), flat, w, h, pad + (a - b + DOWN - 1) * 30, pad + top + sum * 15, pass);
            }
        }
    }
    write_comparison(dir, "nature", flat, w, h, pad + (float) DOWN * 30, pad + top, (float) px, (float) py);
    free(flat);
}

/**
 * RENDER3D_HOUSES=<first level>-<last level>: every picture of these house levels, each on a house put
 * on clear ground for it, as house-<level>-<picture>.ppm like compare_building does; with RENDER3D_LOOK_HOUSE=
 * <yaw in degrees>,<distance>,<pitch in degrees> a view from there instead
 */
static void compare_houses(const char *dir, const char *levels)
{
    static const int PICTURES[20][3] = { { 0, 1, 4 }, { 2, 3, 5 }, { 0, 1, 4 }, { 2, 3, 5 }, { 0, 1, 4 }, { 2, 3, 5 },
        { 0, 1, 4 }, { 2, 3, 5 }, { 0, 1, 4 }, { 2, 3, 5 }, { 0, 1, -1 }, { 2, 3, -1 }, { 0, 1, -1 }, { 2, 3, -1 },
        { 0, -1, -1 }, { 1, -1, -1 }, { 0, -1, -1 }, { 1, -1, -1 }, { 0, -1, -1 }, { 1, -1, -1 } };
    int first = 0, last = 19, px = -1, py = -1;
    sscanf(levels, "%d-%d", &first, &last);
    for (int y = 4; y < map_grid_height() - 10 && px < 0; y++) {
        for (int x = 4; x < map_grid_width() - 10 && px < 0; x++) {
            int clear = 1;
            for (int i = 0; i < 64 && clear; i++) {
                clear = !(map_terrain_get(map_grid_offset(x + i % 8, y + i / 8)) & TERRAIN_NOT_CLEAR) &&
                    map_elevation_at(map_grid_offset(x + i % 8, y + i / 8)) == map_elevation_at(map_grid_offset(x, y));
            }
            if (clear) {
                px = x + 2;
                py = y + 2;
            }
        }
    }
    if (px < 0) {
        printf("no clear ground for the houses\n");
        return;
    }
    for (int level = first; level <= last && level < 20; level++) {
        for (int k = 0; k < 3 && PICTURES[level][k] >= 0; k++) {
            int image_id = image_group(HOUSE_GROUP[level]) + PICTURES[level][k];
            int size = (image_get(image_id)->width + 2) / 60;
            building *b = building_create(BUILDING_HOUSE_SMALL_TENT + level, px, py);
            b->state = BUILDING_STATE_IN_USE;
            b->size = b->house_size = (unsigned char) size;
            b->subtype.house_level = (short) level;
            b->house_population = 10;
            map_building_tiles_add(b->id, px, py, size, image_id, TERRAIN_BUILDING);
            mesh model;
            mesh_init(&model);
            model_building(&model, b);
            int detail = 0;
            for (int i = 0; i < model.count / 3; i++) {
                detail += model.flags[i] & MESH_DETAIL;
            }
            printf("  triangles of house %02d-%d: %d, without detail %d\n", level, PICTURES[level][k], model.count / 3, model.count / 3 - detail);
            mesh_free(&model);
            char name[64];
            snprintf(name, sizeof(name), "house-%02d-%d", level, PICTURES[level][k]);
            scene3d_set_solo_building(b->id);
            scene3d_invalidate();
            scene3d_update();
            if (getenv("RENDER3D_LOOK_HOUSE")) {
                look_at_plot(dir, name, px, py, size);
            } else {
                compare_name = name;
                compare_building(b, dir);
                compare_name = 0;
            }
            map_building_tiles_remove(b->id, px, py);
            b->state = BUILDING_STATE_UNUSED;
        }
    }
}

/**
 * RENDER3D_WALLS=1: walls of every shape with towers and gatehouses on clear ground, as compare-walls.ppm;
 * with RENDER3D_LOOK_HOUSE a view from there instead (look-walls.ppm), RENDER3D_WALLS=<x>,<y> being its middle
 */
static void compare_walls(const char *dir)
{
    enum { N = 16 };
    // T and G: the top corner of a tower or a gatehouse (G: road along y, H: road along x)
    static const char *PLAN[N] = {
        "                ",
        " T.####G.##T.   ",
        " ..####..##..   ",
        " ##        ##   ",
        " ##  #     ##   ",
        " H.  #  #  ##   ",
        " ..  #  #  ##   ",
        " ##  #######    ",
        " ##  #  #       ",
        " ##  #    ###   ",
        " #####    ###   ",
        "    ##    ###   ",
        " #  ##          ",
        "    ##T.###G.## ",
        "    ##..   ..   ",
        "                ",
    };
    int px = -1, py = -1;
    for (int y = 2; y < map_grid_height() - N - 2 && px < 0; y++) {
        for (int x = 2; x < map_grid_width() - N - 2 && px < 0; x++) {
            int clear = 1;
            for (int i = 0; i < N * N && clear; i++) {
                int offset = map_grid_offset(x + i % N, y + i / N);
                clear = !(map_terrain_get(offset) & TERRAIN_NOT_CLEAR & ~TERRAIN_SHRUB & ~TERRAIN_TREE) && map_elevation_at(offset) == map_elevation_at(map_grid_offset(x, y));
            }
            if (clear) {
                px = x, py = y;
            }
        }
    }
    if (px < 0) {
        printf("no clear ground for the walls\n");
        return;
    }
    for (int i = 0; i < N * N; i++) {
        int offset = map_grid_offset(px + i % N, py + i / N);
        map_terrain_remove(offset, TERRAIN_TREE | TERRAIN_SHRUB);
        if (PLAN[i / N][i % N] == '#') {
            map_terrain_add(offset, TERRAIN_WALL);
        }
    }
    map_tiles_update_all_empty_land();
    building *towers[8];
    int count = 0;
    for (int i = 0; i < N * N && count < 8; i++) {
        char c = PLAN[i / N][i % N];
        if (c != 'T' && c != 'G' && c != 'H') {
            continue;
        }
        int x = px + i % N, y = py + i / N, way = c == 'H' ? 2 : 1;
        building *b = building_create(c == 'T' ? BUILDING_TOWER : BUILDING_GATEHOUSE, x, y);
        b->state = BUILDING_STATE_IN_USE;
        b->size = 2;
        map_building_tiles_add(b->id, x, y, 2, image_group(GROUP_BUILDING_TOWER) + (c == 'T' ? 0 : way), TERRAIN_BUILDING | TERRAIN_GATEHOUSE);
        if (c != 'T') {
            b->subtype.orientation = (short) way;
            map_terrain_add_gatehouse_roads(x, y, way);
        }
        towers[count++] = b;
    }
    map_orientation_update_buildings();
    map_tiles_update_all_walls();
    map_tiles_update_all_roads();
    scene3d_set_solo_building(0);
    scene3d_invalidate();
    scene3d_update();
    if (getenv("RENDER3D_LOOK_HOUSE")) {
        int at[2] = { N / 2, N / 2 };
        sscanf(getenv("RENDER3D_WALLS"), "%d,%d", &at[0], &at[1]);
        look_at_plot(dir, "look-walls", px + at[0] - 1, py + at[1] - 1, 2);
        return;
    }
    const int pad = 12, top = 70, w = N * 60 + 2 * pad, h = N * 30 + 2 * pad + top;
    color_t *flat = malloc((size_t) w * h * sizeof(color_t));
    for (int i = 0; i < w * h; i++) {
        flat[i] = 0xff7f8f6f;
    }
    for (int pass = 0; pass < 2; pass++) {
        for (int sum = 0; sum < 2 * N - 1; sum++) {
            for (int x = 0; x < N; x++) {
                int y = sum - x, offset = y >= 0 && y < N ? map_grid_offset(px + x, py + y) : 0;
                if (y < 0 || y >= N) {
                    continue;
                }
                int xd = pad + (x - y + N - 1) * 30, yd = pad + top + (x + y) * 15;
                if (map_property_is_draw_tile(offset)) {
                    compose_plain(map_image_at(offset), flat, w, h, xd, yd, pass);
                }
                for (int i = 0; pass && i < count; i++) {
                    if (towers[i]->type == BUILDING_GATEHOUSE && towers[i]->x + 1 == px + x && towers[i]->y + 1 == py + y) {
                        int along_x = towers[i]->subtype.orientation == 2;
                        graphics_push_canvas(flat, w, h);
                        image_draw(image_group(GROUP_BUILDING_GATEHOUSE) + along_x, xd - (along_x ? 18 : 22), yd - (along_x ? 81 : 80));
                        graphics_pop_canvas();
                    }
                }
            }
        }
    }
    write_comparison(dir, "compare-walls", flat, w, h, pad + N * 30.0f, pad + top + N * 15.0f, px + N / 2.0f, py + N / 2.0f);
    free(flat);
}

static int compare_buildings(const char *file, const char *dir, const char *list)
{
    time_set_millis(0);
    if (!game_file_load_saved_game(file)) {
        printf("Unable to load %s\n", file);
        return 0;
    }
    // the pictures as the game shows them with north up (a save can be in another view)
    printf("  view orientation %d\n", city_view_orientation());
    if (city_view_orientation() != 0) {
        city_view_reset_orientation();
        map_orientation_update_buildings();
    }
    choose_baths();
    choose_grandeur();
    choose_goods();
    scene3d_invalidate();
    scene3d_update();
    if (getenv("RENDER3D_WALLS")) {
        compare_walls(dir);
        return 1;
    }
    if (getenv("RENDER3D_BRIDGE")) {
        look_at_bridges(dir);
        return 1;
    }
    change_climate();
    if (getenv("RENDER3D_NATURE")) {
        compare_nature(dir, getenv("RENDER3D_NATURE"));
        return 1;
    }
    if (getenv("RENDER3D_FIGURES")) {
        scene3d_set_photo(getenv("RENDER3D_ALL_DETAIL") ? SCENE3D_PHOTO_DETAIL : 0);
        compare_figures(dir, getenv("RENDER3D_FIGURES"));
        return 0;
    }
    if (getenv("RENDER3D_FIRES")) {
        compare_fires(dir);
        return 1;
    }
    if (getenv("RENDER3D_HOUSES")) {
        compare_houses(dir, getenv("RENDER3D_HOUSES"));
        return 1;
    }
    dump_images(dir);
    if (getenv("RENDER3D_ANIMATIONS")) {
        dump_animations(dir);
    }
    int wanted[BUILDING_TYPE_MAX + 1] = {0};
    int all = strcmp(list, "all") == 0;
    if (!all) {
        char copy[512];
        snprintf(copy, sizeof(copy), "%s", list);
        for (char *tok = strtok(copy, ","); tok; tok = strtok(0, ",")) {
            int t = atoi(tok);
            if (t > 0 && t <= BUILDING_TYPE_MAX) {
                wanted[t] = 1;
            }
            // <type>=<host type>[@<picture>]: a type the save lacks, shown on the first building of the host
            // type (same size), with the type's first picture; a house takes picture <picture> of its group
            const char *eq = strchr(tok, '=');
            const char *at = strchr(tok, '@');
            int host = eq ? atoi(eq + 1) : 0;
            building *b = 0;
            for (int i = 1; host > 0 && i <= building_get_highest_id() && !b; i++) {
                building *c = building_get(i);
                if (c->state == BUILDING_STATE_IN_USE && c->type == (building_type) host) {
                    b = c;
                }
            }
            if (b && t > 0 && t <= BUILDING_TYPE_MAX) {
                const building_properties *props = building_properties_for_type(t);
                building_type old = b->type;
                b->type = t;
                stand_in_image = image_group(props->image_group) + props->image_offset;
                if (building_is_farm(t) && building_is_farm(old)) {
                    stand_in_image = 0; // the same farmhouse; the crops follow the type
                }
                int is_house = t >= BUILDING_HOUSE_SMALL_TENT && t <= BUILDING_HOUSE_LUXURY_PALACE;
                int old_level = b->subtype.house_level, old_population = b->house_population;
                int old_image = map_image_at(b->grid_offset);
                if (is_house) {
                    // the map's own picture, so that the model picks the same variant as the 2D
                    b->subtype.house_level = t - BUILDING_HOUSE_SMALL_TENT;
                    b->house_population = 10;
                    map_image_set(b->grid_offset, image_group(HOUSE_GROUP[t - BUILDING_HOUSE_SMALL_TENT]) +
                        (at ? atoi(at + 1) : 0));
                    stand_in_image = 0;
                }
                farm_growth(b);
                building kept = *b;
                if (getenv("RENDER3D_MOVING") || (b->type == BUILDING_FOUNTAIN && getenv("RENDER3D_FOUNTAIN"))) {
                    put_to_work(b);
                }
                printf("  type %d: on building %d (type %d) at %d,%d size %d\n", t, b->id, host, b->x, b->y, b->size);
                scene3d_set_solo_building(b->id);
                scene3d_invalidate();
                scene3d_update();
                if (getenv("RENDER3D_MOVING")) {
                    show_moving(b, dir, getenv("RENDER3D_MOVING"));
                    *b = kept;
                } else if (getenv("RENDER3D_LOOK_HOUSE")) {
                    char name[32];
                    snprintf(name, sizeof(name), "look-%03d.ppm", t);
                    look_at_plot(dir, name, b->x, b->y, b->size);
                } else {
                    compare_building(b, dir);
                }
                stand_in_image = 0;
                if (is_house) {
                    map_image_set(b->grid_offset, old_image);
                    b->subtype.house_level = old_level;
                    b->house_population = old_population;
                }
                b->type = old;
                wanted[t] = 0;
            }
        }
    }
    int done[BUILDING_TYPE_MAX + 1] = {0};
    for (int i = 1; i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE || b->type <= 0 || b->type > BUILDING_TYPE_MAX ||
            done[b->type] || !(all || wanted[b->type])) {
            continue;
        }
        done[b->type] = 1;
        printf("  type %d: building %d at %d,%d size %d image %d\n", b->type, b->id, b->x, b->y, b->size,
            map_image_at(b->grid_offset) - image_group(building_properties_for_type(b->type)->image_group));
        farm_growth(b);
        const char *side = getenv("RENDER3D_WATER_SIDE");
        if (side && (b->type == BUILDING_DOCK || b->type == BUILDING_WHARF || b->type == BUILDING_SHIPYARD)) {
            // a harbour building with its water on another side (0 to 3), on the same ground
            if (b->type == BUILDING_DOCK) {
                b->data.dock.orientation = (signed char) (atoi(side) & 3);
            } else {
                b->data.industry.orientation = (unsigned char) (atoi(side) & 3);
            }
            const building_properties *props = building_properties_for_type(b->type);
            stand_in_image = image_group(props->image_group) + props->image_offset + (atoi(side) & 3) * (b->type == BUILDING_DOCK ? 12 : 1);
        }
        if (getenv("RENDER3D_MOVING")) {
            put_to_work(b);
        }
        scene3d_set_solo_building(getenv("RENDER3D_CROWD") ? 0 : b->id);
        scene3d_invalidate();
        scene3d_update();
        if (getenv("RENDER3D_MOVING")) {
            show_moving(b, dir, getenv("RENDER3D_MOVING"));
        } else {
            compare_building(b, dir);
        }
        stand_in_image = 0;
    }
    return 1;
}
#endif

static void absolute_path(const char *file, char *out, size_t size)
{
    if (file[0] == '/') {
        snprintf(out, size, "%s", file);
        return;
    }
    char cwd[1024];
    if (!getcwd(cwd, sizeof(cwd))) {
        cwd[0] = 0;
    }
    snprintf(out, size, "%s/%s", cwd, file);
}
#endif

int main(int argc, char **argv)
{
    if (getenv("RENDER3D_TIME")) {
        view3d_set_time(atoi(getenv("RENDER3D_TIME"))); // a look for the time of day, for looking at
    }
    if (getenv("RENDER3D_PHASE")) {
        // a moment of the day and night cycle (0 dawn .. 1), a festival night if RENDER3D_FESTIVE is set
        view3d_set_cycle((float) atof(getenv("RENDER3D_PHASE")), getenv("RENDER3D_FESTIVE") && *getenv("RENDER3D_FESTIVE"));
    }
    if (getenv("RENDER3D_SECONDS")) {
        view3d_add_seconds((float) atof(getenv("RENDER3D_SECONDS"))); // a moment of the flickering flames
    }
    check_remaster();
#ifdef RENDER3D_ART
    // first argument: the Caesar III folder; the game's images are loaded from there
    if (argc < 2) {
        printf("Usage: %s <Caesar III data directory> [save] [output dir] [width] [height]\n", argv[0]);
        return 1;
    }
    char saves[2][1024];
    absolute_path(argc > 2 ? argv[2] : "brugle-massilia-start.sav", saves[0], sizeof(saves[0]));
    absolute_path("edge-start.sav", saves[1], sizeof(saves[1]));
    char out_dir[1024];
    const char *dir = 0;
    if (argc > 3) {
        absolute_path(argv[3], out_dir, sizeof(out_dir));
        dir = out_dir;
    }
    // as the game does at startup: buildings whose picture depends on the map orientation
    // get their image ids when a save is loaded, before its own climate is loaded
    if (!platform_file_manager_set_base_path(argv[1]) || !image_init() ||
        !image_load_climate(CLIMATE_CENTRAL, 0, 1)) {
        printf("Unable to use the game files in %s\n", argv[1]);
        return 1;
    }
    texture3d_set_art_enabled(1);
    texture3d_set_hd_enabled(!getenv("RENDER3D_NO_HD")); // HD versions from near, unless asked not to
    // the game's pictures on the ground: the "Art" look. RENDER3D_PLAIN=1: the generated patterns, as at first in the game
    scene3d_set_use_art(!getenv("RENDER3D_PLAIN"));
    argc -= 1;
    argv += 1;
    int width = argc > 3 ? atoi(argv[3]) : 480;
    int height = argc > 4 ? atoi(argv[4]) : 320;
    if (getenv("RENDER3D_COMPARE")) {
        compare_buildings(saves[0], dir, getenv("RENDER3D_COMPARE"));
    } else if (argc > 1) {
        test_save(saves[0], dir, width, height);
    } else {
        test_save(saves[0], dir, width, height);
        test_save(saves[1], dir, width, height);
    }
#else
    const char *dir = argc > 2 ? argv[2] : 0;
    int width = argc > 3 ? atoi(argv[3]) : 480;
    int height = argc > 4 ? atoi(argv[4]) : 320;
    if (argc > 1) {
        test_save(argv[1], dir, width, height);
    } else {
        test_save("brugle-massilia-start.sav", dir, width, height);
        test_save("edge-start.sav", dir, width, height);
    }
#endif
    scene3d_free();
    r3d_free();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
