// Automated checks for the 3D view (src/render3d).
// Loads real saved games, builds the 3D scene and renders it from several cameras.
// Usage: render3dtest [save file] [output directory for .ppm pictures] [width] [height]

#include "building/building.h"
#include "core/time.h"
#include "figure/figure.h"
#include "game/file.h"
#include "game/game.h"
#include "game/settings.h"
#include "map/elevation.h"
#include "map/grid.h"
#include "render3d/camera.h"
#include "render3d/raster.h"
#include "render3d/scene.h"
#include "render3d/view3d.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.ppm", dir, name);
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
    return (double) clock() * 1000.0 / CLOCKS_PER_SEC;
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
    double start = now_ms();
    view3d_render(pixels, width, 0, 0, width, height, camera, 0);
    double elapsed = now_ms() - start;
    const r3d_stats *stats = r3d_get_stats();
    printf("  %s: %.1f ms, %d triangles submitted, %d drawn\n", name, elapsed,
        stats->triangles_submitted, stats->triangles_drawn);
    *fraction = city_fraction(pixels, width * height);
    write_ppm(dir, name, pixels, width, height);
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
    int triangles = scene3d_static_triangle_count();
    CHECK(triangles > map_width * map_height, "static scene has %d triangles", triangles);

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
        sqrtf((camera.street_x - before_x) * (camera.street_x - before_x) +
            (camera.street_z - before_z) * (camera.street_z - before_z)));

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
    free(pixels);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 2 ? argv[2] : 0;
    int width = argc > 3 ? atoi(argv[3]) : 480;
    int height = argc > 4 ? atoi(argv[4]) : 320;
    if (argc > 1) {
        test_save(argv[1], dir, width, height);
    } else {
        test_save("brugle-massilia-start.sav", dir, width, height);
        test_save("edge-start.sav", dir, width, height);
    }
    scene3d_free();
    r3d_free();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
