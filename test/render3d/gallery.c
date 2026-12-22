/**
 * Model gallery: renders every 3D model on its own, as contact sheets, to look at them.
 *
 *   modelgallery <output dir> [sheet] [cell width] [cell height]
 *     sheet: all (default), houses, buildings, nature, figures
 *   modelgallery <output dir> building <type number> [size] [house level]
 *     one building large, from four sides
 *   modelgallery <output dir> figure <index in the figures sheet>
 *     one figure large, from four sides
 *
 * Writes <sheet>.ppm and <sheet>.txt (one line per cell: x y width height label).
 */
#include "building/building.h"
#include "building/properties.h"
#include "figure/figure.h"
#include "game/resource.h"
#include "render3d/mesh.h"
#include "render3d/models.h"
#include "render3d/models_ruins.h"
#include "render3d/raster.h"
#include "render3d/scene.h"
#include "scenario/property.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SKY_TOP 0x8fb4dc
#define SKY_BOTTOM 0xdfe7ee

typedef struct {
    color_t *pixels;
    int width;
    int height;
    FILE *labels;
} sheet;

static mesh model;
static mesh ground;

static int sheet_open(sheet *s, const char *dir, const char *name, int width, int height)
{
    s->width = width;
    s->height = height;
    s->pixels = calloc((size_t) width * height, sizeof(color_t));
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.txt", dir, name);
    s->labels = fopen(path, "w");
    return s->pixels && s->labels;
}

static void sheet_close(sheet *s, const char *dir, const char *name)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.ppm", dir, name);
    FILE *fp = fopen(path, "wb");
    if (fp) {
        fprintf(fp, "P6\n%d %d\n255\n", s->width, s->height);
        for (int i = 0; i < s->width * s->height; i++) {
            unsigned char rgb[3] = { (unsigned char) (s->pixels[i] >> 16), (unsigned char) (s->pixels[i] >> 8),
                (unsigned char) s->pixels[i] };
            fwrite(rgb, 1, 3, fp);
        }
        fclose(fp);
        printf("wrote %s\n", path);
    }
    fclose(s->labels);
    free(s->pixels);
}

static void fill_sky(sheet *s, int x, int y, int w, int h)
{
    for (int row = 0; row < h; row++) {
        color_t c = ALPHA_OPAQUE | color_mix(SKY_TOP, SKY_BOTTOM, (float) row / h);
        for (int col = 0; col < w; col++) {
            s->pixels[(y + row) * s->width + x + col] = c;
        }
    }
}

/**
 * Renders `m` (footprint size x size) into a cell, looking from `view` eighths of a turn around
 * (0 = the 2D map's view, looking towards -x -z). Returns the triangle count.
 */
static int tight_frame; // close-ups: frame the model alone, not its tile

static int render_cell(sheet *s, int x, int y, int w, int h, const mesh *m, float size, float height, int view,
    int turns, const char *label)
{
    fill_sky(s, x, y, w, h);
    r3d_begin(s->pixels, s->width, x, y, w, h);
    float yaw = (float) (-M_PI * 3 / 4 + view * M_PI / 4);
    float pitch = 0.55f;
    // frame the model itself: small things (figures, props) fill the cell too
    float min_x = 0, max_x = size, min_z = 0, max_z = size;
    if (m->count > 0) {
        min_x = max_x = m->v[0].x;
        min_z = max_z = m->v[0].z;
        for (int i = 1; i < m->count; i++) {
            min_x = fminf(min_x, m->v[i].x);
            max_x = fmaxf(max_x, m->v[i].x);
            min_z = fminf(min_z, m->v[i].z);
            max_z = fmaxf(max_z, m->v[i].z);
        }
    }
    float span = fmaxf(max_x - min_x, max_z - min_z);
    if (span > size * 0.6f && !tight_frame) {
        min_x = min_z = 0;
        max_x = max_z = span = size;
    }
    float extent = fmaxf(span, height * 1.3f);
    float distance = extent * 1.55f + extent * 0.6f / fmaxf(size, 1);
    vec3 target = v3((min_x + max_x) / 2, height * 0.38f, (min_z + max_z) / 2);
    if (tight_frame) {
        pitch = 0.2f;
        distance = height * 1.35f;
        target.y = height * 0.5f;
    }
    vec3 eye = v3(target.x - cosf(yaw) * cosf(pitch) * distance, target.y + sinf(pitch) * distance,
        target.z - sinf(yaw) * cosf(pitch) * distance);
    mat4 view_matrix = m4_look_at(eye, target, v3(0, 1, 0));
    mat4 projection = m4_perspective(0.75f, (float) w / h, 0.05f, 200);
    r3d_set_camera(&view_matrix, &projection, eye);
    r3d_set_fog(SKY_BOTTOM, 0, 0);
    // ground: grass around a sandy footprint
    mesh_clear(&ground);
    mesh_flat(&ground, -0.6f, -0.6f, size + 0.6f, size + 0.6f, -0.002f, 0x739c46);
    mesh_flat(&ground, 0, 0, size, size, 0, 0xb8a98a);
    scene3d_draw_mesh(&ground, 0, 0, 0, 0, 0, 0);
    scene3d_draw_mesh(m, 0, 0, 0, turns, size / 2, size / 2);
    fprintf(s->labels, "%d %d %d %d %s (%d tris)\n", x, y, w, h, label, m->count / 3);
    return m->count / 3;
}

static float mesh_top(const mesh *m)
{
    float top = 0.2f;
    for (int i = 0; i < m->count; i++) {
        if (m->v[i].y > top) {
            top = m->v[i].y;
        }
    }
    return top;
}

static void make_building(building *b, int type, int size, int house_level)
{
    memset(b, 0, sizeof(building));
    b->id = 7 + type * 13 + size;
    b->type = (building_type) type;
    b->size = (unsigned char) size;
    b->state = BUILDING_STATE_IN_USE;
    b->house_population = 20;
    b->loads_stored = 4;
    b->data.industry.progress = 160;
    // house_level and warehouse_resource_id share a union
    if (type >= BUILDING_HOUSE_SMALL_TENT && type <= BUILDING_HOUSE_LUXURY_PALACE) {
        b->subtype.house_level = (short) house_level;
    } else {
        b->subtype.warehouse_resource_id = RESOURCE_WINE;
    }
}

static int building_size(int type)
{
    const building_properties *p = building_properties_for_type((building_type) type);
    return p && p->size > 0 ? p->size : 1;
}

typedef struct {
    int type;
    const char *name;
} named_type;

static const named_type BUILDINGS[] = {
    { BUILDING_AMPHITHEATER, "amphitheater" }, { BUILDING_THEATER, "theater" },
    { BUILDING_HIPPODROME, "hippodrome part" }, { BUILDING_COLOSSEUM, "colosseum" },
    { BUILDING_GLADIATOR_SCHOOL, "gladiator school" }, { BUILDING_LION_HOUSE, "lion house" },
    { BUILDING_ACTOR_COLONY, "actor colony" }, { BUILDING_CHARIOT_MAKER, "chariot maker" },
    { BUILDING_SMALL_STATUE, "small statue" }, { BUILDING_MEDIUM_STATUE, "medium statue" },
    { BUILDING_LARGE_STATUE, "large statue" }, { BUILDING_FORT_LEGIONARIES, "fort" },
    { BUILDING_FORT_GROUND, "fort ground" }, { BUILDING_DOCTOR, "doctor" }, { BUILDING_HOSPITAL, "hospital" },
    { BUILDING_BATHHOUSE, "bathhouse" }, { BUILDING_BARBER, "barber" }, { BUILDING_SCHOOL, "school" },
    { BUILDING_ACADEMY, "academy" }, { BUILDING_LIBRARY, "library" }, { BUILDING_PREFECTURE, "prefecture" },
    { BUILDING_TRIUMPHAL_ARCH, "triumphal arch" }, { BUILDING_GATEHOUSE, "gatehouse" },
    { BUILDING_TOWER, "tower" }, { BUILDING_SMALL_TEMPLE_CERES, "temple ceres" },
    { BUILDING_SMALL_TEMPLE_NEPTUNE, "temple neptune" }, { BUILDING_SMALL_TEMPLE_MERCURY, "temple mercury" },
    { BUILDING_SMALL_TEMPLE_MARS, "temple mars" }, { BUILDING_SMALL_TEMPLE_VENUS, "temple venus" },
    { BUILDING_LARGE_TEMPLE_CERES, "large temple ceres" }, { BUILDING_LARGE_TEMPLE_NEPTUNE, "large temple neptune" },
    { BUILDING_LARGE_TEMPLE_MERCURY, "large temple mercury" }, { BUILDING_LARGE_TEMPLE_MARS, "large temple mars" },
    { BUILDING_LARGE_TEMPLE_VENUS, "large temple venus" }, { BUILDING_ORACLE, "oracle" },
    { BUILDING_MARKET, "market" }, { BUILDING_GRANARY, "granary" }, { BUILDING_WAREHOUSE, "warehouse" },
    { BUILDING_WAREHOUSE_SPACE, "warehouse space" }, { BUILDING_SHIPYARD, "shipyard" }, { BUILDING_DOCK, "dock" },
    { BUILDING_WHARF, "wharf" }, { BUILDING_GOVERNORS_HOUSE, "governor house" },
    { BUILDING_GOVERNORS_VILLA, "governor villa" }, { BUILDING_GOVERNORS_PALACE, "governor palace" },
    { BUILDING_MISSION_POST, "mission post" }, { BUILDING_ENGINEERS_POST, "engineers post" },
    { BUILDING_SENATE, "senate" }, { BUILDING_FORUM, "forum" }, { BUILDING_NATIVE_HUT, "native hut" },
    { BUILDING_NATIVE_MEETING, "native meeting" }, { BUILDING_NATIVE_CROPS, "native crops" },
    { BUILDING_RESERVOIR, "reservoir" }, { BUILDING_FOUNTAIN, "fountain" }, { BUILDING_WELL, "well" },
    { BUILDING_MILITARY_ACADEMY, "military academy" }, { BUILDING_BARRACKS, "barracks" },
    { BUILDING_BURNING_RUIN, "burning ruin" }, { BUILDING_WHEAT_FARM, "wheat farm" },
    { BUILDING_VEGETABLE_FARM, "vegetable farm" }, { BUILDING_FRUIT_FARM, "fruit farm" },
    { BUILDING_OLIVE_FARM, "olive farm" }, { BUILDING_VINES_FARM, "vines farm" }, { BUILDING_PIG_FARM, "pig farm" },
    { BUILDING_MARBLE_QUARRY, "marble quarry" }, { BUILDING_IRON_MINE, "iron mine" },
    { BUILDING_TIMBER_YARD, "timber yard" }, { BUILDING_CLAY_PIT, "clay pit" },
    { BUILDING_WINE_WORKSHOP, "wine workshop" }, { BUILDING_OIL_WORKSHOP, "oil workshop" },
    { BUILDING_WEAPONS_WORKSHOP, "weapons workshop" }, { BUILDING_FURNITURE_WORKSHOP, "furniture workshop" },
    { BUILDING_POTTERY_WORKSHOP, "pottery workshop" },
};

static const char *HOUSE_NAMES[] = {
    "small tent", "large tent", "small shack", "large shack", "small hovel", "large hovel", "small casa",
    "large casa", "small insula", "medium insula", "large insula", "grand insula", "small villa", "medium villa",
    "large villa", "grand villa", "small palace", "medium palace", "large palace", "luxury palace"
};

static const named_type FIGURES[] = {
    { FIGURE_IMMIGRANT, "immigrant" }, { FIGURE_CART_PUSHER, "cart pusher" }, { FIGURE_LABOR_SEEKER, "labor seeker" },
    { FIGURE_TAX_COLLECTOR, "tax collector" }, { FIGURE_ENGINEER, "engineer" }, { FIGURE_PREFECT, "prefect" },
    { FIGURE_FORT_LEGIONARY, "legionary" }, { FIGURE_FORT_JAVELIN, "javelin" }, { FIGURE_FORT_MOUNTED, "mounted" },
    { FIGURE_ACTOR, "actor" }, { FIGURE_GLADIATOR, "gladiator" }, { FIGURE_LION_TAMER, "lion tamer" },
    { FIGURE_CHARIOTEER, "charioteer" }, { FIGURE_TRADE_CARAVAN, "caravan" }, { FIGURE_MARKET_BUYER, "market buyer" },
    { FIGURE_PRIEST, "priest" }, { FIGURE_SCHOOL_CHILD, "school child" }, { FIGURE_TEACHER, "teacher" },
    { FIGURE_DOCTOR, "doctor" }, { FIGURE_PATRICIAN, "patrician" }, { FIGURE_INDIGENOUS_NATIVE, "native" },
    { FIGURE_ENEMY43_SPEAR, "enemy spear" }, { FIGURE_ENEMY44_SWORD, "enemy sword" },
    { FIGURE_ENEMY_CAESAR_LEGIONARY, "caesar legionary" }, { FIGURE_SHEEP, "sheep" }, { FIGURE_WOLF, "wolf" },
    { FIGURE_ZEBRA, "zebra" }, { FIGURE_FISHING_BOAT, "fishing boat" }, { FIGURE_TRADE_SHIP, "trade ship" },
    { FIGURE_FLOTSAM, "flotsam" }, { FIGURE_DOCKER, "docker" }, { FIGURE_DELIVERY_BOY, "delivery boy" },
};

static void grid_layout(int count, int columns, int cell_w, int cell_h, int *width, int *height)
{
    int rows = (count + columns - 1) / columns;
    *width = columns * cell_w;
    *height = rows * cell_h;
}

static int sheet_houses(const char *dir, int cw, int ch)
{
    // each level at two sizes, seen from the front and the back
    sheet s;
    int w, h;
    grid_layout(20 * 4, 8, cw, ch, &w, &h);
    if (!sheet_open(&s, dir, "houses", w, h)) {
        return 0;
    }
    int cell = 0, total = 0;
    for (int level = 0; level < 20; level++) {
        int small = level < 8 ? 1 : (level < 12 ? 2 : (level < 16 ? 3 : 4));
        for (int k = 0; k < 2; k++) {
            int size = small + k;
            if (level < 8 && k == 1) {
                size = 2;
            }
            building b;
            make_building(&b, BUILDING_HOUSE_SMALL_TENT + level, size, level);
            mesh_clear(&model);
            model_building(&model, &b);
            float top = mesh_top(&model);
            for (int view = 0; view < 2; view++) {
                char label[96];
                snprintf(label, sizeof(label), "%s %dx%d %s", HOUSE_NAMES[level], size, size, view ? "back" : "front");
                total += render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, (float) size, top,
                    view ? 4 : 0, 0, label);
                cell++;
            }
        }
    }
    sheet_close(&s, dir, "houses");
    printf("houses: %d triangles\n", total);
    return 1;
}

static int sheet_buildings(const char *dir, int cw, int ch)
{
    int count = (int) (sizeof(BUILDINGS) / sizeof(BUILDINGS[0]));
    sheet s;
    int w, h;
    grid_layout(count * 2, 8, cw, ch, &w, &h);
    if (!sheet_open(&s, dir, "buildings", w, h)) {
        return 0;
    }
    int total = 0;
    for (int i = 0; i < count; i++) {
        int size = building_size(BUILDINGS[i].type);
        if (BUILDINGS[i].type == BUILDING_HIPPODROME) {
            size = 5;
        }
        building b;
        make_building(&b, BUILDINGS[i].type, size, 0);
        mesh_clear(&model);
        int result = model_building(&model, &b);
        int turns = result >= MODEL_FIXED_TURNS ? result - MODEL_FIXED_TURNS : 0;
        float top = mesh_top(&model);
        for (int view = 0; view < 2; view++) {
            char label[96];
            snprintf(label, sizeof(label), "%s (%d) %s", BUILDINGS[i].name, BUILDINGS[i].type, view ? "back" : "front");
            int cell = i * 2 + view;
            total += render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, (float) size, top,
                view ? 4 : 0, turns, label);
        }
    }
    sheet_close(&s, dir, "buildings");
    printf("buildings: %d triangles\n", total);
    return 1;
}

static int sheet_nature(const char *dir, int cw, int ch)
{
    sheet s;
    int w, h;
    grid_layout(40, 8, cw, ch, &w, &h);
    if (!sheet_open(&s, dir, "nature", w, h)) {
        return 0;
    }
    int cell = 0;
    static const char *CLIMATES[] = { "central", "northern", "desert" };
    for (int climate = 0; climate < 3; climate++) {
        for (int seed = 0; seed < 4; seed++) {
            mesh_clear(&model);
            model_tree(&model, climate, seed * 9 + 3, (unsigned int) (seed * 977 + 13));
            char label[64];
            snprintf(label, sizeof(label), "tree %s %d", CLIMATES[climate], seed);
            render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0, label);
            cell++;
        }
    }
    for (int seed = 0; seed < 4; seed++) {
        mesh_clear(&model);
        model_shrub(&model, seed % 3, seed, (unsigned int) (seed * 31 + 5));
        render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0, "shrub");
        cell++;
    }
    for (int seed = 0; seed < 4; seed++) {
        mesh_clear(&model);
        model_rock(&model, 0, seed & 1, seed, (unsigned int) (seed * 57 + 3));
        render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0,
            seed & 1 ? "rock on a hill" : "rock");
        cell++;
    }
    mesh_clear(&model);
    model_garden(&model, 0, 11);
    render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0, "garden");
    cell++;
    mesh_clear(&model);
    model_plaza(&model, 1, 11);
    render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0, "plaza");
    cell++;
    mesh_clear(&model);
    model_rubble(&model, 3, 11);
    render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0, "rubble");
    cell++;
    static const int WALLS[] = { 0, MODEL_CONNECT_EAST | MODEL_CONNECT_WEST,
        MODEL_CONNECT_NORTH | MODEL_CONNECT_EAST, MODEL_CONNECT_NORTH | MODEL_CONNECT_EAST | MODEL_CONNECT_SOUTH, 15 };
    for (int i = 0; i < 5; i++) {
        mesh_clear(&model);
        int joined = 0;
        for (int d = 0; d < 4; d++) {
            joined |= WALLS[i] >> d & 1 ? 1 << 2 * d : 0;
        }
        model_wall(&model, joined, 0, 7);
        render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0, "wall");
        cell++;
    }
    for (int i = 0; i < 4; i++) {
        mesh_clear(&model);
        model_aqueduct(&model, WALLS[1 + (i & 1) * 1 + (i >> 1)], i & 1, 0.7f);
        render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0,
            i & 1 ? "aqueduct water" : "aqueduct dry");
        cell++;
    }
    for (int i = 0; i < 2; i++) {
        mesh_clear(&model);
        bridge_shape shape = { 1, i, i, 0, 0, i ? 0.98f : 0.54f, i ? 0.98f : 0.54f };
        model_bridge(&model, &shape);
        render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0,
            i ? "ship bridge" : "low bridge");
        cell++;
    }
    for (int i = 0; i < 2; i++) {
        mesh_clear(&model);
        model_ruin_fire(&model, i % 5, 7, i * 5, 0);
        render_cell(&s, (cell % 8) * cw, (cell / 8) * ch, cw, ch, &model, 1, mesh_top(&model), 0, 0, "fire");
        cell++;
    }
    sheet_close(&s, dir, "nature");
    return 1;
}

static int sheet_figures(const char *dir, int cw, int ch, int detailed)
{
    int count = (int) (sizeof(FIGURES) / sizeof(FIGURES[0]));
    sheet s;
    int w, h;
    const char *name = detailed ? "figures-detailed" : "figures";
    grid_layout(count, 8, cw, ch, &w, &h);
    if (!sheet_open(&s, dir, name, w, h)) {
        return 0;
    }
    model_figure_set_detail(detailed);
    for (int i = 0; i < count; i++) {
        figure f;
        memset(&f, 0, sizeof(f));
        f.type = (figure_type) FIGURES[i].type;
        f.resource_id = RESOURCE_WINE;
        f.loads_sold_or_carrying = 1;
        mesh_clear(&model);
        model.double_sided = 0;
        model_figure(&model, &f, 1);
        // figures stand at the origin, facing +x: put them in the middle of a small cell
        mesh moved;
        mesh_init(&moved);
        mesh_append(&moved, &model, 0.5f, 0, 0.5f);
        moved.double_sided = model.double_sided;
        render_cell(&s, (i % 8) * cw, (i / 8) * ch, cw, ch, &moved, 1, mesh_top(&moved) * 1.2f, 1, 0,
            FIGURES[i].name);
        mesh_free(&moved);
    }
    model_figure_set_detail(0);
    sheet_close(&s, dir, name);
    return 1;
}

static int single_figure(const char *dir, int index)
{
    int count = (int) (sizeof(FIGURES) / sizeof(FIGURES[0]));
    if (index < 0 || index >= count) {
        return 0;
    }
    figure f;
    memset(&f, 0, sizeof(f));
    f.type = (figure_type) FIGURES[index].type;
    f.resource_id = RESOURCE_WINE;
    f.loads_sold_or_carrying = 1;
    mesh_clear(&model);
    model_figure_set_detail(1); // a close-up: the model walkers near the camera have
    model_figure(&model, &f, 1);
    model_figure_set_detail(0);
    mesh moved;
    mesh_init(&moved);
    mesh_append(&moved, &model, 0.5f, 0, 0.5f);
    moved.double_sided = model.double_sided;
    const int cw = 640, ch = 480;
    sheet s;
    char name[64];
    snprintf(name, sizeof(name), "figure-%d", index);
    if (!sheet_open(&s, dir, name, cw * 2, ch * 2)) {
        mesh_free(&moved);
        return 0;
    }
    static const int VIEWS[4] = { 1, 3, 5, 7 };
    int tris = 0;
    tight_frame = 1;
    for (int i = 0; i < 4; i++) {
        char label[64];
        snprintf(label, sizeof(label), "%s view %d", FIGURES[index].name, VIEWS[i]);
        tris = render_cell(&s, (i % 2) * cw, (i / 2) * ch, cw, ch, &moved, 1, mesh_top(&moved) * 1.1f, VIEWS[i], 0,
            label);
    }
    tight_frame = 0;
    sheet_close(&s, dir, name);
    printf("figure %d (%s): %d triangles\n", index, FIGURES[index].name, tris);
    mesh_free(&moved);
    return 1;
}

/**
 * Houses as they stand in a city block: four of one size in a square, turned the way the city
 * turns them, next to the house they merge into
 */
static int sheet_blocks(const char *dir, int cw, int ch)
{
    static const int LEVELS[] = { 0, 2, 4, 6, 7, 8, 9, 10, 12, 14 };
    const int count = (int) (sizeof(LEVELS) / sizeof(LEVELS[0]));
    sheet s;
    int w, h;
    grid_layout(count * 4, 4, cw, ch, &w, &h);
    if (!sheet_open(&s, dir, "blocks", w, h)) {
        return 0;
    }
    static mesh parts[4];
    int cell = 0;
    for (int i = 0; i < count; i++) {
        int level = LEVELS[i];
        int small = level < 10 ? 1 : (level < 14 ? 2 : 3);
        for (int merged = 0; merged < 2; merged++) {
            int n = merged ? 1 : 4;
            int size = merged ? small * 2 : small;
            float top = 0.2f;
            int turns[4];
            for (int k = 0; k < n; k++) {
                building b;
                make_building(&b, BUILDING_HOUSE_SMALL_TENT + level, size, level);
                b.id = 100 + level * 7 + k * 31;
                mesh_init(&parts[k]);
                mesh_clear(&parts[k]);
                int result = model_building(&parts[k], &b);
                turns[k] = result == MODEL_ROTATABLE ? (int) ((unsigned int) b.id * 2654435761u >> 28) & 3 :
                    (result >= MODEL_FIXED_TURNS ? result - MODEL_FIXED_TURNS : 0);
                top = fmaxf(top, mesh_top(&parts[k]));
            }
            float footprint = (float) small * 2;
            for (int view = 0; view < 2; view++) {
                int x = (cell % 4) * cw, y = (cell / 4) * ch;
                fill_sky(&s, x, y, cw, ch);
                r3d_begin(s.pixels, s.width, x, y, cw, ch);
                float yaw = (float) (-M_PI * 3 / 4 + (view ? 4 : 0) * M_PI / 4);
                float pitch = view ? 0.35f : 0.6f;
                float distance = footprint * 1.9f + 0.6f;
                vec3 target = v3(footprint / 2, top * 0.3f, footprint / 2);
                vec3 eye = v3(target.x - cosf(yaw) * cosf(pitch) * distance, target.y + sinf(pitch) * distance,
                    target.z - sinf(yaw) * cosf(pitch) * distance);
                mat4 view_matrix = m4_look_at(eye, target, v3(0, 1, 0));
                mat4 projection = m4_perspective(0.75f, (float) cw / ch, 0.05f, 200);
                r3d_set_camera(&view_matrix, &projection, eye);
                r3d_set_fog(SKY_BOTTOM, 0, 0);
                mesh_clear(&ground);
                mesh_flat(&ground, -1, -1, footprint + 1, footprint + 1, -0.002f, 0x739c46);
                scene3d_draw_mesh(&ground, 0, 0, 0, 0, 0, 0);
                for (int k = 0; k < n; k++) {
                    float dx = (float) ((k & 1) * size), dz = (float) ((k >> 1) * size);
                    scene3d_draw_mesh(&parts[k], dx, 0, dz, turns[k], size / 2.0f, size / 2.0f);
                }
                fprintf(s.labels, "%d %d %d %d %s %s\n", x, y, cw, ch, HOUSE_NAMES[level],
                    merged ? "merged" : "four");
                cell++;
            }
            for (int k = 0; k < n; k++) {
                mesh_free(&parts[k]);
            }
        }
    }
    sheet_close(&s, dir, "blocks");
    return 1;
}

static int single_building(const char *dir, int type, int size, int level)
{
    if (size <= 0) {
        size = building_size(type);
    }
    building b;
    make_building(&b, type, size, level);
    mesh_clear(&model);
    int result = model_building(&model, &b);
    int turns = result >= MODEL_FIXED_TURNS ? result - MODEL_FIXED_TURNS : 0;
    float top = mesh_top(&model);
    const int cw = 640, ch = 480;
    sheet s;
    char name[64];
    snprintf(name, sizeof(name), "building-%d-%d", type, size);
    if (!sheet_open(&s, dir, name, cw * 2, ch * 2)) {
        return 0;
    }
    static const int VIEWS[4] = { 0, 2, 4, 6 };
    int count = 0;
    for (int i = 0; i < 4; i++) {
        char label[64];
        snprintf(label, sizeof(label), "type %d view %d", type, VIEWS[i]);
        count = render_cell(&s, (i % 2) * cw, (i / 2) * ch, cw, ch, &model, (float) size, top, VIEWS[i], turns, label);
    }
    sheet_close(&s, dir, name);
    printf("type %d size %d: %d triangles, height %.2f\n", type, size, count, (double) top);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("Usage: %s <output dir> [all|houses|blocks|buildings|nature|figures] [cell width] [cell height]\n"
            "       %s <output dir> building <type> [size] [house level]\n"
            "       %s <output dir> figure <index>\n", argv[0], argv[0], argv[0]);
        return 1;
    }
    const char *dir = argv[1];
    const char *what = argc > 2 ? argv[2] : "all";
    mesh_init(&model);
    mesh_init(&ground);
    int ok = 1;
    if (strcmp(what, "building") == 0) {
        if (argc < 4) {
            return 1;
        }
        ok = single_building(dir, atoi(argv[3]), argc > 4 ? atoi(argv[4]) : 0, argc > 5 ? atoi(argv[5]) : 0);
    } else if (strcmp(what, "figure") == 0) {
        ok = argc > 3 && single_figure(dir, atoi(argv[3]));
    } else {
        int cw = argc > 3 ? atoi(argv[3]) : 240;
        int ch = argc > 4 ? atoi(argv[4]) : 180;
        int all = strcmp(what, "all") == 0;
        if (all || strcmp(what, "houses") == 0) {
            ok &= sheet_houses(dir, cw, ch);
        }
        if (all || strcmp(what, "blocks") == 0) {
            ok &= sheet_blocks(dir, cw, ch);
        }
        if (all || strcmp(what, "buildings") == 0) {
            ok &= sheet_buildings(dir, cw, ch);
        }
        if (all || strcmp(what, "nature") == 0) {
            ok &= sheet_nature(dir, cw, ch);
        }
        if (all || strcmp(what, "figures") == 0) {
            ok &= sheet_figures(dir, cw, ch, 0);
            ok &= sheet_figures(dir, cw, ch, 1);
        }
    }
    mesh_free(&model);
    mesh_free(&ground);
    scene3d_free();
    r3d_free();
    return ok ? 0 : 1;
}
