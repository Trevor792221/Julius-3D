#include "models.h"

#include "building/building.h"
#include "figure/formation.h"
#include "game/resource.h"
#include "map/grid.h"
#include "map/terrain.h"
#include "scenario/property.h"

#include <math.h>

// Palette
#define PLASTER 0xe6d9bc
#define PLASTER_WARM 0xdcc59c
#define MARBLE 0xf0ede4
#define MARBLE_SHADE 0xd6d0c2
#define TERRACOTTA 0xb4553a
#define TERRACOTTA_DARK 0x8e3f2c
#define WOOD 0x7a5634
#define WOOD_DARK 0x553a22
#define THATCH 0xbfa064
#define CANVAS 0xd9cca6
#define MUDBRICK 0xb89a70
#define STONE 0xa9a397
#define STONE_DARK 0x7f7a70
#define SANDSTONE 0xcdb487
#define PAVING 0xa39b8b
#define DIRT 0x8f7452
#define SOIL 0x6f5436
#define SAND 0xd8c38e
#define WATER 0x3f78a8
#define GRASS 0x6e9443
#define LEAF 0x4f7a32
#define LEAF_DARK 0x3b5e26
#define GOLD 0xd9b23c
#define BRONZE 0xa97b45
#define RED_CLOTH 0xa83232
#define ROCK 0x8d877c
#define SKIN 0xd7a27a
#define IRON 0x5b5b60
#define CLAY 0xa8573a
#define WINDOW 0x3a3028
#define SLATE 0x6e6a6a
#define FLOWER_RED 0xc8414b
#define FLOWER_YELLOW 0xe3c443

#define INSET 0.06f

static unsigned int hash(unsigned int x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

static float rnd(unsigned int seed, int n)
{
    return (hash(seed * 31u + (unsigned int) n * 7919u) & 0xffff) / 65535.0f;
}

static color_t resource_color(int resource)
{
    switch (resource) {
        case RESOURCE_WHEAT: return 0xd8b64a;
        case RESOURCE_VEGETABLES: return 0x6fa03c;
        case RESOURCE_FRUIT: return 0xd0702e;
        case RESOURCE_OLIVES: return 0x6b7a3a;
        case RESOURCE_VINES: return 0x6e3a6e;
        case RESOURCE_MEAT: return 0xb0504a;
        case RESOURCE_WINE: return 0x7a2a4a;
        case RESOURCE_OIL: return 0xc8a040;
        case RESOURCE_IRON: return 0x6a6a72;
        case RESOURCE_TIMBER: return 0x8a6238;
        case RESOURCE_CLAY: return 0xb0603e;
        case RESOURCE_MARBLE: return 0xe8e6e0;
        case RESOURCE_WEAPONS: return 0x8a8c94;
        case RESOURCE_FURNITURE: return 0x9a6a3a;
        case RESOURCE_POTTERY: return 0xc0703a;
        default: return WOOD;
    }
}

static color_t god_color(int type)
{
    switch (type) {
        case BUILDING_SMALL_TEMPLE_CERES:
        case BUILDING_LARGE_TEMPLE_CERES:
            return GOLD;
        case BUILDING_SMALL_TEMPLE_NEPTUNE:
        case BUILDING_LARGE_TEMPLE_NEPTUNE:
            return 0x3e7fbf;
        case BUILDING_SMALL_TEMPLE_MERCURY:
        case BUILDING_LARGE_TEMPLE_MERCURY:
            return 0x6fa7a0;
        case BUILDING_SMALL_TEMPLE_MARS:
            case BUILDING_LARGE_TEMPLE_MARS:
            return 0xb03a2e;
        case BUILDING_SMALL_TEMPLE_VENUS:
        case BUILDING_LARGE_TEMPLE_VENUS:
            return 0xd98ca8;
        default:
            return TERRACOTTA;
    }
}

// ---------------------------------------------------------------------------------------------
// Building helpers

enum {
    ROOF_FLAT = 0,
    ROOF_GABLE_X = 1,
    ROOF_GABLE_Z = 2,
    ROOF_HIP = 3
};

static void add_windows(mesh *m, float x0, float z0, float x1, float z1, float y0, int floors,
    float floor_height, float spacing)
{
    vec3 inside = v3((x0 + x1) / 2, y0, (z0 + z1) / 2);
    const float w = 0.045f;
    const float h = 0.07f;
    const float e = 0.006f;
    for (int f = 0; f < floors; f++) {
        float yc = y0 + floor_height * (f + 0.55f);
        // along x (north and south walls)
        int count_x = (int) ((x1 - x0) / spacing);
        for (int i = 0; i < count_x; i++) {
            float x = x0 + (x1 - x0) * (i + 0.5f) / count_x;
            for (int side = 0; side < 2; side++) {
                float z = side ? z1 + e : z0 - e;
                mesh_quad_out(m, v3(x - w, yc - h, z), v3(x + w, yc - h, z),
                    v3(x + w, yc + h, z), v3(x - w, yc + h, z), inside, WINDOW);
            }
        }
        int count_z = (int) ((z1 - z0) / spacing);
        for (int i = 0; i < count_z; i++) {
            float z = z0 + (z1 - z0) * (i + 0.5f) / count_z;
            for (int side = 0; side < 2; side++) {
                float x = side ? x1 + e : x0 - e;
                mesh_quad_out(m, v3(x, yc - h, z - w), v3(x, yc - h, z + w),
                    v3(x, yc + h, z + w), v3(x, yc + h, z - w), inside, WINDOW);
            }
        }
    }
}

static void add_door(mesh *m, float x, float z, float y, int facing_z)
{
    const float w = 0.06f;
    const float h = 0.16f;
    if (facing_z) {
        mesh_quad(m, v3(x - w, y, z), v3(x + w, y, z), v3(x + w, y + h, z), v3(x - w, y + h, z), WOOD_DARK);
    } else {
        mesh_quad(m, v3(x, y, z + w), v3(x, y, z - w), v3(x, y + h, z - w), v3(x, y + h, z + w), WOOD_DARK);
    }
}

/** Walls plus roof. Returns the height of the top. */
static float house_block(mesh *m, float x0, float z0, float x1, float z1, float y, float wall_height,
    color_t wall, color_t roof, int roof_type, float roof_height)
{
    mesh_box(m, x0, y, z0, x1, y + wall_height, z1, wall, roof_type == ROOF_FLAT ? roof : wall);
    float top = y + wall_height;
    const float o = 0.03f; // overhang
    switch (roof_type) {
        case ROOF_GABLE_X:
            mesh_gable_roof(m, x0 - o, z0 - o, x1 + o, z1 + o, top, roof_height, 0, roof, wall);
            return top + roof_height;
        case ROOF_GABLE_Z:
            mesh_gable_roof(m, x0 - o, z0 - o, x1 + o, z1 + o, top, roof_height, 1, roof, wall);
            return top + roof_height;
        case ROOF_HIP:
            mesh_pyramid(m, x0 - o, z0 - o, x1 + o, z1 + o, top, roof_height, roof);
            return top + roof_height;
        default:
            return top;
    }
}

static void crates(mesh *m, float x0, float z0, float x1, float z1, int count, color_t color, unsigned int seed)
{
    const float s = 0.11f;
    int per_row = 3;
    for (int i = 0; i < count && i < 9; i++) {
        int row = i / per_row;
        int col = i % per_row;
        float x = x0 + (x1 - x0) * (col + 0.5f) / per_row;
        float z = z0 + (z1 - z0) * (row + 0.5f) / per_row;
        float h = s * (1 + (int) (rnd(seed, i) * 2));
        mesh_box_c(m, x, z, s * 0.9f, s * 0.9f, 0, h, color_scale(color, 0.85f), color);
    }
}

static void banner(mesh *m, float x, float z, float y, float height, color_t color)
{
    mesh_box_c(m, x, z, 0.012f, 0.012f, y, y + height, WOOD_DARK, WOOD_DARK);
    mesh_box(m, x + 0.012f, y + height * 0.55f, z - 0.005f, x + 0.13f, y + height * 0.95f, z + 0.005f, color, color);
}

static void chimney_smoke_stack(mesh *m, float x, float z, float y, float height)
{
    mesh_box_c(m, x, z, 0.04f, 0.04f, y, y + height, STONE_DARK, 0x3a3a3a);
}

static void small_tree(mesh *m, float x, float z, float y, float scale, color_t leaf)
{
    mesh_box_c(m, x, z, 0.02f * scale, 0.02f * scale, y, y + 0.15f * scale, WOOD_DARK, WOOD_DARK);
    mesh_blob(m, x, y + 0.2f * scale, z, 0.1f * scale, 0.09f * scale, 0.1f * scale, leaf);
}

static void statue_figure(mesh *m, float x, float z, float y, float scale, color_t color)
{
    mesh_box_c(m, x, z, 0.04f * scale, 0.03f * scale, y, y + 0.14f * scale, color, color);
    mesh_box_c(m, x, z, 0.05f * scale, 0.035f * scale, y + 0.14f * scale, y + 0.27f * scale, color, color);
    mesh_blob(m, x, y + 0.31f * scale, z, 0.035f * scale, 0.04f * scale, 0.035f * scale, color);
    mesh_box(m, x + 0.03f * scale, y + 0.24f * scale, z - 0.012f * scale,
        x + 0.1f * scale, y + 0.27f * scale, z + 0.012f * scale, color, color);
}

// ---------------------------------------------------------------------------------------------
// Houses

static void tent(mesh *m, float x0, float z0, float x1, float z1, unsigned int seed)
{
    color_t c = color_vary(CANVAS, seed, 0.06f);
    int axis = (seed & 1);
    mesh_gable_roof(m, x0, z0, x1, z1, 0, 0.26f, axis, c, color_scale(c, 0.85f));
    mesh_box_c(m, (x0 + x1) / 2, (z0 + z1) / 2, 0.01f, 0.01f, 0.26f, 0.32f, WOOD_DARK, WOOD_DARK);
}

static void small_house(mesh *m, float x0, float z0, float x1, float z1, int level, unsigned int seed)
{
    int axis = (seed & 1) ? ROOF_GABLE_X : ROOF_GABLE_Z;
    if (level <= 1) {
        float d = level ? 0.08f : 0.18f;
        tent(m, x0 + d, z0 + d, x1 - d, z1 - d, seed);
        if (level) {
            mesh_box(m, x0 + 0.05f, 0, z1 - 0.2f, x0 + 0.2f, 0.08f, z1 - 0.05f, WOOD, WOOD);
        }
    } else if (level <= 3) {
        float d = level == 2 ? 0.16f : 0.1f;
        house_block(m, x0 + d, z0 + d, x1 - d, z1 - d, 0, 0.26f, color_vary(WOOD, seed, 0.08f),
            color_vary(THATCH, seed + 1, 0.08f), axis, 0.2f);
        add_door(m, (x0 + x1) / 2, z1 - d + 0.005f, 0, 1);
    } else if (level <= 5) {
        float d = level == 4 ? 0.12f : 0.08f;
        house_block(m, x0 + d, z0 + d, x1 - d, z1 - d, 0, 0.32f, color_vary(MUDBRICK, seed, 0.06f),
            color_vary(THATCH, seed + 1, 0.08f), axis, 0.22f);
        add_door(m, (x0 + x1) / 2, z1 - d + 0.005f, 0, 1);
    } else {
        float d = level == 6 ? 0.1f : 0.07f;
        house_block(m, x0 + d, z0 + d, x1 - d, z1 - d, 0, 0.38f, color_vary(PLASTER, seed, 0.05f),
            color_vary(TERRACOTTA, seed + 1, 0.07f), level == 7 ? ROOF_HIP : axis, 0.2f);
        add_door(m, (x0 + x1) / 2, z1 - d + 0.005f, 0, 1);
        add_windows(m, x0 + d, z0 + d, x1 - d, z1 - d, 0, 1, 0.38f, 0.35f);
        if (level == 7) {
            chimney_smoke_stack(m, x0 + 0.3f, z0 + 0.3f, 0.38f, 0.22f);
        }
    }
}

static void insula(mesh *m, int size, int level, unsigned int seed)
{
    int floors = level == HOUSE_SMALL_INSULA ? 2 : (level == HOUSE_GRAND_INSULA ? 4 : 3);
    float floor_h = 0.3f;
    float x0 = INSET + 0.04f, z0 = INSET + 0.04f, x1 = size - INSET - 0.04f, z1 = size - INSET - 0.04f;
    color_t wall = color_vary(level >= HOUSE_LARGE_INSULA ? PLASTER : PLASTER_WARM, seed, 0.05f);
    float top = house_block(m, x0, z0, x1, z1, 0, floors * floor_h, wall,
        color_vary(TERRACOTTA, seed + 3, 0.06f), ROOF_HIP, 0.15f + 0.05f * size);
    (void) top;
    // floor bands
    for (int f = 1; f < floors; f++) {
        float y = f * floor_h;
        mesh_box(m, x0 - 0.01f, y - 0.015f, z0 - 0.01f, x1 + 0.01f, y + 0.015f, z1 + 0.01f,
            color_scale(wall, 0.8f), color_scale(wall, 0.8f));
    }
    add_windows(m, x0, z0, x1, z1, 0, floors, floor_h, 0.26f);
    // shops on the ground floor
    mesh_box(m, x0 - 0.06f, 0.22f, z1, x1 + 0.0f, 0.25f, z1 + 0.12f, TERRACOTTA_DARK, TERRACOTTA_DARK);
}

static void villa(mesh *m, int size, int level, unsigned int seed)
{
    float x0 = INSET, z0 = INSET, x1 = size - INSET, z1 = size - INSET;
    color_t wall = color_vary(level >= HOUSE_LARGE_VILLA ? MARBLE : PLASTER, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    float wing = size * 0.36f;
    float h = 0.42f + 0.06f * (level - HOUSE_SMALL_VILLA);
    // garden ground
    mesh_flat(m, x0, z0, x1, z1, 0.01f, color_vary(GRASS, seed, 0.05f));
    // U-shaped house around a courtyard
    house_block(m, x0, z0, x1, z0 + wing, 0, h, wall, roof, ROOF_GABLE_X, 0.2f);
    house_block(m, x0, z0 + wing, x0 + wing, z1, 0, h, wall, roof, ROOF_GABLE_Z, 0.2f);
    house_block(m, x1 - wing, z0 + wing, x1, z1, 0, h * 0.85f, wall, roof, ROOF_GABLE_Z, 0.18f);
    add_windows(m, x0, z0, x1, z0 + wing, 0, 1, h, 0.3f);
    // impluvium pool
    float cx = (x0 + x1) / 2, cz = (z0 + wing + z1) / 2;
    mesh_box_c(m, cx, cz, 0.16f, 0.16f, 0, 0.05f, MARBLE, WATER);
    mesh_columns(m, x0 + wing + 0.06f, z0 + wing + 0.05f, x1 - wing - 0.06f, z0 + wing + 0.05f,
        size + 1, 0.025f, 0, h, MARBLE);
    small_tree(m, x0 + wing + 0.15f, z1 - 0.2f, 0, 1.2f, LEAF);
    small_tree(m, x1 - wing - 0.15f, z1 - 0.2f, 0, 1.0f, LEAF_DARK);
}

static void palace(mesh *m, int size, int level, unsigned int seed)
{
    float x0 = INSET, z0 = INSET, x1 = size - INSET, z1 = size - INSET;
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.04f);
    float h = 0.55f + 0.08f * (level - HOUSE_SMALL_PALACE);
    mesh_box(m, x0, 0, z0, x1, 0.08f, z1, MARBLE_SHADE, MARBLE_SHADE);
    float d = size * 0.22f;
    // outer ring of buildings
    house_block(m, x0, z0, x1, z0 + d, 0.08f, h, MARBLE, roof, ROOF_GABLE_X, 0.22f);
    house_block(m, x0, z1 - d, x1, z1, 0.08f, h * 0.9f, MARBLE, roof, ROOF_GABLE_X, 0.2f);
    house_block(m, x0, z0 + d, x0 + d, z1 - d, 0.08f, h * 0.9f, MARBLE, roof, ROOF_GABLE_Z, 0.2f);
    house_block(m, x1 - d, z0 + d, x1, z1 - d, 0.08f, h * 0.9f, MARBLE, roof, ROOF_GABLE_Z, 0.2f);
    add_windows(m, x0, z0, x1, z1, 0.08f, 1, h, 0.3f);
    // peristyle garden with fountain
    mesh_flat(m, x0 + d, z0 + d, x1 - d, z1 - d, 0.09f, color_vary(GRASS, seed, 0.04f));
    float cx = size / 2.0f, cz = size / 2.0f;
    mesh_cylinder(m, cx, cz, 0.18f, 0.08f, 0.14f, 8, MARBLE, WATER);
    mesh_cylinder(m, cx, cz, 0.03f, 0.14f, 0.3f, 6, MARBLE, MARBLE);
    mesh_columns(m, x0 + d + 0.05f, z0 + d + 0.05f, x1 - d - 0.05f, z0 + d + 0.05f, size + 1, 0.025f,
        0.08f, 0.08f + h * 0.8f, MARBLE);
    mesh_columns(m, x0 + d + 0.05f, z1 - d - 0.05f, x1 - d - 0.05f, z1 - d - 0.05f, size + 1, 0.025f,
        0.08f, 0.08f + h * 0.8f, MARBLE);
    small_tree(m, x0 + d + 0.2f, z0 + d + 0.25f, 0.09f, 1.3f, LEAF_DARK);
    small_tree(m, x1 - d - 0.2f, z1 - d - 0.25f, 0.09f, 1.3f, LEAF);
    if (level >= HOUSE_LARGE_PALACE) {
        mesh_dome(m, cx, z0 + d / 2, d * 0.4f, 0.08f + h + 0.05f, d * 0.35f, 8, GOLD);
    }
}

static void house(mesh *m, const building *b)
{
    int size = b->size > 0 ? b->size : 1;
    int level = b->subtype.house_level;
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    if (b->house_population <= 0 && level == 0) {
        // vacant lot: a few stakes and a sign
        for (int i = 0; i < 4; i++) {
            float x = (i & 1) ? size - 0.2f : 0.2f;
            float z = (i & 2) ? size - 0.2f : 0.2f;
            mesh_box_c(m, x, z, 0.015f, 0.015f, 0, 0.12f, WOOD, WOOD);
        }
        mesh_box_c(m, size / 2.0f, size / 2.0f, 0.015f, 0.015f, 0, 0.25f, WOOD_DARK, WOOD_DARK);
        mesh_box(m, size / 2.0f - 0.1f, 0.18f, size / 2.0f - 0.01f, size / 2.0f + 0.1f, 0.28f,
            size / 2.0f + 0.01f, PLASTER, PLASTER);
        return;
    }
    if (level >= HOUSE_SMALL_PALACE) {
        palace(m, size, level, seed);
    } else if (level >= HOUSE_SMALL_VILLA) {
        villa(m, size, level, seed);
    } else if (level >= HOUSE_SMALL_INSULA) {
        insula(m, size, level, seed);
    } else if (size == 1 || level <= HOUSE_LARGE_HOVEL) {
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                small_house(m, x + INSET, y + INSET, x + 1 - INSET, y + 1 - INSET, level,
                    seed + (unsigned int) (y * 4 + x) * 97u);
            }
        }
    } else {
        // big casa
        small_house(m, INSET, INSET, size - INSET, size - INSET, level, seed);
    }
}

// ---------------------------------------------------------------------------------------------
// Religion

static void temple(mesh *m, int size, color_t accent, int large)
{
    float x0 = INSET + 0.05f, z0 = INSET + 0.05f, x1 = size - INSET - 0.05f, z1 = size - INSET - 0.05f;
    float podium = large ? 0.18f : 0.12f;
    mesh_steps(m, x0, z0, x1, z1, 0, 3, podium / 3, 0.04f, MARBLE_SHADE);
    float px0 = x0 + 0.12f, pz0 = z0 + 0.12f, px1 = x1 - 0.12f, pz1 = z1 - 0.12f;
    float col_h = large ? 0.75f : 0.55f;
    // cella at the back, portico of columns at the front (+z)
    float front = pz0 + (pz1 - pz0) * (large ? 0.3f : 0.45f);
    mesh_box(m, px0 + 0.1f, podium, pz0 + 0.05f, px1 - 0.1f, podium + col_h, front, MARBLE, MARBLE);
    int columns = large ? 6 : 4;
    mesh_columns(m, px0 + 0.03f, pz1 - 0.03f, px1 - 0.03f, pz1 - 0.03f, columns, 0.035f, podium, podium + col_h, MARBLE);
    mesh_columns(m, px0 + 0.03f, (front + pz1) / 2, px1 - 0.03f, (front + pz1) / 2, columns, 0.035f,
        podium, podium + col_h, MARBLE);
    if (large) {
        int side = 5;
        mesh_columns(m, px0 + 0.03f, pz0 + 0.03f, px0 + 0.03f, pz1 - 0.03f, side, 0.035f, podium, podium + col_h, MARBLE);
        mesh_columns(m, px1 - 0.03f, pz0 + 0.03f, px1 - 0.03f, pz1 - 0.03f, side, 0.035f, podium, podium + col_h, MARBLE);
    }
    // entablature and roof
    float top = podium + col_h;
    mesh_box(m, px0 - 0.02f, top, pz0 - 0.02f, px1 + 0.02f, top + 0.07f, pz1 + 0.02f, MARBLE_SHADE, MARBLE);
    mesh_box(m, px0 - 0.02f, top + 0.05f, pz1 - 0.01f, px1 + 0.02f, top + 0.07f, pz1 + 0.03f, accent, accent);
    mesh_gable_roof(m, px0 - 0.04f, pz0 - 0.04f, px1 + 0.04f, pz1 + 0.04f, top + 0.07f, large ? 0.28f : 0.2f, 1,
        color_mix(TERRACOTTA, accent, 0.35f), MARBLE);
    // altar in front
    mesh_box_c(m, size / 2.0f, z1 - 0.02f, 0.06f, 0.04f, 0, 0.08f, MARBLE_SHADE, accent);
    (void) x0;
}

static void oracle(mesh *m)
{
    float c = 1.0f;
    mesh_cylinder(m, c, c, 0.75f, 0, 0.08f, 12, MARBLE_SHADE, MARBLE_SHADE);
    mesh_cylinder(m, c, c, 0.65f, 0.08f, 0.14f, 12, MARBLE_SHADE, MARBLE);
    for (int i = 0; i < 10; i++) {
        float a = (float) (2 * M_PI * i / 10);
        mesh_box_c(m, c + 0.55f * cosf(a), c + 0.55f * sinf(a), 0.03f, 0.03f, 0.14f, 0.7f, MARBLE, MARBLE);
    }
    mesh_cylinder(m, c, c, 0.3f, 0.14f, 0.7f, 8, MARBLE, MARBLE);
    mesh_cylinder(m, c, c, 0.62f, 0.7f, 0.78f, 12, MARBLE_SHADE, MARBLE_SHADE);
    mesh_dome(m, c, c, 0.6f, 0.78f, 0.35f, 12, 0x9a8a6a);
    mesh_cone(m, c, c, 0.05f, 1.12f, 1.25f, 6, GOLD);
}

// ---------------------------------------------------------------------------------------------
// Entertainment

static void ring_segment(mesh *m, float cx, float cz, float rx_in, float rz_in, float rx_out, float rz_out,
    float a0, float a1, float y_in, float y_out, color_t color)
{
    vec3 p0 = v3(cx + rx_in * cosf(a0), y_in, cz + rz_in * sinf(a0));
    vec3 p1 = v3(cx + rx_in * cosf(a1), y_in, cz + rz_in * sinf(a1));
    vec3 p2 = v3(cx + rx_out * cosf(a1), y_out, cz + rz_out * sinf(a1));
    vec3 p3 = v3(cx + rx_out * cosf(a0), y_out, cz + rz_out * sinf(a0));
    // seating slopes face up and towards the middle
    vec3 n = v3_cross(v3_sub(p1, p0), v3_sub(p2, p0));
    if (n.y < 0) {
        mesh_quad(m, p0, p3, p2, p1, color);
    } else {
        mesh_quad(m, p0, p1, p2, p3, color);
    }
}

static void arena(mesh *m, float cx, float cz, float rx, float rz, float height, float a_start, float a_end,
    int segments, color_t outer, color_t seats, int arches)
{
    float inner_x = rx * 0.55f, inner_z = rz * 0.55f;
    vec3 inside = v3(cx, 0, cz);
    for (int i = 0; i < segments; i++) {
        float a0 = a_start + (a_end - a_start) * i / segments;
        float a1 = a_start + (a_end - a_start) * (i + 1) / segments;
        // seats: three tiers
        for (int t = 0; t < 3; t++) {
            float f0 = t / 3.0f, f1 = (t + 1) / 3.0f;
            ring_segment(m, cx, cz,
                inner_x + (rx - inner_x) * f0, inner_z + (rz - inner_z) * f0,
                inner_x + (rx - inner_x) * f1, inner_z + (rz - inner_z) * f1,
                a0, a1, 0.08f + height * 0.85f * f0, 0.08f + height * 0.85f * f1,
                color_scale(seats, 0.9f + 0.1f * t));
        }
        // outer wall
        vec3 p0 = v3(cx + rx * cosf(a0), 0, cz + rz * sinf(a0));
        vec3 p1 = v3(cx + rx * cosf(a1), 0, cz + rz * sinf(a1));
        vec3 p2 = v3(p1.x, height, p1.z);
        vec3 p3 = v3(p0.x, height, p0.z);
        mesh_quad_out(m, p0, p1, p2, p3, inside, outer);
        if (arches) {
            float am = (a0 + a1) / 2;
            float ax = cx + (rx + 0.005f) * cosf(am), az = cz + (rz + 0.005f) * sinf(am);
            float tx = -sinf(am) * 0.06f, tz = cosf(am) * 0.06f;
            for (int level = 0; level < arches; level++) {
                float y0 = 0.05f + level * height / arches;
                float y1 = y0 + height / arches * 0.6f;
                mesh_quad_out(m, v3(ax - tx, y0, az - tz), v3(ax + tx, y0, az + tz),
                    v3(ax + tx, y1, az + tz), v3(ax - tx, y1, az - tz), inside, WINDOW);
            }
        }
    }
    // inner wall around the arena floor
    for (int i = 0; i < segments; i++) {
        float a0 = a_start + (a_end - a_start) * i / segments;
        float a1 = a_start + (a_end - a_start) * (i + 1) / segments;
        vec3 p0 = v3(cx + inner_x * cosf(a0), 0, cz + inner_z * sinf(a0));
        vec3 p1 = v3(cx + inner_x * cosf(a1), 0, cz + inner_z * sinf(a1));
        vec3 outside = v3(cx + rx * 2 * cosf((a0 + a1) / 2), 0.04f, cz + rz * 2 * sinf((a0 + a1) / 2));
        mesh_quad_out(m, p0, p1, v3(p1.x, 0.08f, p1.z), v3(p0.x, 0.08f, p0.z), outside, outer);
    }
}

static void theater(mesh *m)
{
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.01f, SANDSTONE);
    arena(m, 1.0f, 1.25f, 0.9f, 1.15f, 0.5f, (float) M_PI, (float) (2 * M_PI), 8, SANDSTONE, MARBLE_SHADE, 0);
    // stage building
    mesh_box(m, 0.15f, 0, 1.25f, 1.85f, 0.55f, 1.55f, PLASTER, TERRACOTTA);
    mesh_columns(m, 0.25f, 1.2f, 1.75f, 1.2f, 6, 0.025f, 0, 0.45f, MARBLE);
}

static void amphitheater(mesh *m)
{
    mesh_flat(m, 0.6f, 0.75f, 2.4f, 2.25f, 0.01f, SAND);
    arena(m, 1.5f, 1.5f, 1.42f, 1.42f, 0.6f, 0, (float) (2 * M_PI), 14, SANDSTONE, MARBLE_SHADE, 1);
}

static void colosseum(mesh *m)
{
    mesh_flat(m, 1.2f, 1.6f, 3.8f, 3.4f, 0.01f, SAND);
    arena(m, 2.5f, 2.5f, 2.42f, 2.2f, 1.35f, 0, (float) (2 * M_PI), 20, 0xd6c8a8, MARBLE_SHADE, 3);
    for (int i = 0; i < 4; i++) {
        float a = (float) (M_PI / 4 + M_PI / 2 * i);
        banner(m, 2.5f + 2.3f * cosf(a), 2.5f + 2.1f * sinf(a), 1.35f, 0.3f, RED_CLOTH);
    }
}

static void hippodrome(mesh *m, const building *b)
{
    int first = b->prev_part_building_id == 0;
    int last = b->next_part_building_id == 0;
    // track along x
    mesh_flat(m, 0, 0.9f, 5, 4.1f, 0.01f, SAND);
    // stands on both long sides
    for (int side = 0; side < 2; side++) {
        float z0 = side ? 4.1f : 0.05f;
        float z1 = side ? 4.95f : 0.9f;
        int seats_toward_plus_z = side == 0;
        for (int t = 0; t < 3; t++) {
            float y = 0.1f + 0.15f * t;
            float zi = seats_toward_plus_z ? z1 - 0.28f * t : z0 + 0.28f * t;
            float zo = seats_toward_plus_z ? z0 : z1;
            mesh_box(m, 0, 0, seats_toward_plus_z ? zo : zi, 5, y, seats_toward_plus_z ? zi : zo,
                STONE, color_scale(MARBLE_SHADE, 0.92f + 0.04f * t));
        }
        mesh_box(m, 0, 0, side ? 4.85f : 0.05f, 5, 0.65f, side ? 4.95f : 0.15f, SANDSTONE, SANDSTONE);
    }
    // spina in the middle
    float sx0 = first ? 1.2f : 0, sx1 = last ? 3.8f : 5;
    mesh_box(m, sx0, 0, 2.35f, sx1, 0.12f, 2.65f, MARBLE_SHADE, MARBLE);
    if (!first && !last) {
        // obelisk
        mesh_box_c(m, 2.5f, 2.5f, 0.08f, 0.08f, 0.12f, 1.2f, 0xc8b48a, 0xc8b48a);
        mesh_pyramid(m, 2.42f, 2.42f, 2.58f, 2.58f, 1.2f, 0.12f, GOLD);
    } else {
        // turning posts
        float x = first ? 1.2f : 3.8f;
        mesh_cone(m, x, 2.5f, 0.12f, 0.12f, 0.6f, 6, BRONZE);
        // curved end stands
        float xe0 = first ? 0.05f : 4.6f, xe1 = first ? 0.4f : 4.95f;
        mesh_box(m, xe0, 0, 0.9f, xe1, 0.45f, 4.1f, STONE, MARBLE_SHADE);
    }
}

static void workshop_building(mesh *m, int size, color_t wall, color_t roof, unsigned int seed)
{
    float x1 = size * 0.62f;
    house_block(m, INSET, INSET, x1, size - INSET, 0, 0.4f, wall, roof, (seed & 1) ? ROOF_GABLE_X : ROOF_GABLE_Z, 0.22f);
    add_windows(m, INSET, INSET, x1, size - INSET, 0, 1, 0.4f, 0.4f);
    // yard with a fence
    mesh_flat(m, x1, INSET, size - INSET, size - INSET, 0.01f, DIRT);
    mesh_box(m, size - INSET - 0.03f, 0, INSET, size - INSET, 0.15f, size - INSET, WOOD, WOOD);
}

// ---------------------------------------------------------------------------------------------
// Industry

static void farm(mesh *m, const building *b)
{
    float growth = b->data.industry.progress / 200.0f;
    if (growth > 1) {
        growth = 1;
    }
    if (growth < 0) {
        growth = 0;
    }
    unsigned int seed = (unsigned int) b->id;
    // the farmstead fills the 2x2 corner, as in the game: house, barn, yard and fence
    mesh_flat(m, 0.06f, 0.06f, 1.94f, 1.94f, 0.01f, DIRT);
    house_block(m, 0.15f, 0.15f, 1.25f, 0.95f, 0, 0.36f, MUDBRICK, THATCH, ROOF_GABLE_X, 0.26f);
    add_windows(m, 0.15f, 0.15f, 1.25f, 0.95f, 0, 1, 0.36f, 0.35f);
    house_block(m, 1.3f, 0.2f, 1.85f, 1.15f, 0, 0.3f, WOOD, THATCH, ROOF_GABLE_Z, 0.2f);
    mesh_box(m, 0.1f, 0, 1.88f, 1.9f, 0.12f, 1.92f, WOOD, WOOD);
    mesh_box(m, 1.88f, 0, 1.25f, 1.92f, 0.12f, 1.9f, WOOD, WOOD);
    mesh_cylinder(m, 0.45f, 1.45f, 0.14f, 0, 0.12f, 8, 0x9a948a, 0x3f6f9a);  // well
    mesh_box_c(m, 1.2f, 1.5f, 0.12f, 0.08f, 0, 0.1f, WOOD_DARK, THATCH); // hay
    // fields on the other five tiles
    for (int ty = 0; ty < 3; ty++) {
        for (int tx = 0; tx < 3; tx++) {
            if (tx < 2 && ty < 2) {
                continue;
            }
            float x0 = tx + 0.04f, z0 = ty + 0.04f, x1 = tx + 0.96f, z1 = ty + 0.96f;
            mesh_flat(m, x0, z0, x1, z1, 0.012f, SOIL);
            switch (b->type) {
                case BUILDING_WHEAT_FARM:
                    mesh_box(m, x0 + 0.04f, 0, z0 + 0.04f, x1 - 0.04f, 0.02f + 0.18f * growth, z1 - 0.04f,
                        color_mix(0x7ea04a, 0xd9b84a, growth), color_mix(0x8bb050, 0xe6c75a, growth));
                    break;
                case BUILDING_VEGETABLE_FARM:
                    for (int r = 0; r < 4; r++) {
                        float z = z0 + (z1 - z0) * (r + 0.5f) / 4;
                        mesh_box(m, x0 + 0.05f, 0, z - 0.05f, x1 - 0.05f, 0.02f + 0.1f * growth, z + 0.05f,
                            0x4f8a32, color_mix(0x5f9a3a, 0x8cbc4a, growth));
                    }
                    break;
                case BUILDING_FRUIT_FARM:
                case BUILDING_OLIVE_FARM:
                    for (int i = 0; i < 4; i++) {
                        float x = x0 + (x1 - x0) * (0.25f + 0.5f * (i & 1));
                        float z = z0 + (z1 - z0) * (0.25f + 0.5f * (i >> 1));
                        color_t leaf = b->type == BUILDING_OLIVE_FARM ? 0x7a8a5a : 0x4f8a36;
                        small_tree(m, x, z, 0, 0.8f + 0.5f * growth, leaf);
                        if (growth > 0.6f && b->type == BUILDING_FRUIT_FARM) {
                            mesh_blob(m, x + 0.05f, 0.18f, z + 0.05f, 0.03f, 0.03f, 0.03f, 0xd0702e);
                        }
                    }
                    break;
                case BUILDING_VINES_FARM:
                    for (int r = 0; r < 3; r++) {
                        float z = z0 + (z1 - z0) * (r + 0.5f) / 3;
                        mesh_box(m, x0 + 0.05f, 0, z - 0.02f, x1 - 0.05f, 0.22f, z + 0.02f, WOOD, WOOD);
                        mesh_box(m, x0 + 0.05f, 0.08f, z - 0.06f, x1 - 0.05f, 0.08f + 0.14f * growth, z + 0.06f,
                            0x4f7a32, color_mix(0x5a8a3a, 0x6e3a6e, growth));
                    }
                    break;
                case BUILDING_PIG_FARM:
                default:
                    mesh_flat(m, x0, z0, x1, z1, 0.014f, 0x7a5a3a);
                    mesh_box(m, x0, 0, z0, x1, 0.1f, z0 + 0.02f, WOOD, WOOD);
                    if ((hash(seed + tx * 3 + ty) & 3) != 0 && growth > 0.2f) {
                        mesh_blob(m, (x0 + x1) / 2, 0.07f, (z0 + z1) / 2, 0.1f, 0.06f, 0.06f, 0xe0a0a0);
                    }
                    break;
            }
        }
    }
}

static void raw_material(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    switch (b->type) {
        case BUILDING_MARBLE_QUARRY:
            mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.01f, 0xc8c4bc);
            for (int i = 0; i < 6; i++) {
                float x = 0.3f + 1.4f * rnd(seed, i), z = 0.3f + 1.4f * rnd(seed, i + 10);
                mesh_box_c(m, x, z, 0.1f, 0.08f, 0, 0.08f + 0.1f * rnd(seed, i + 20), MARBLE_SHADE, MARBLE);
            }
            mesh_box(m, 1.4f, 0, 0.1f, 1.9f, 0.5f, 0.6f, WOOD, WOOD);
            mesh_box(m, 1.6f, 0.5f, 0.3f, 1.65f, 0.75f, 0.35f, WOOD_DARK, WOOD_DARK);
            break;
        case BUILDING_IRON_MINE:
            mesh_pyramid(m, 0.1f, 0.1f, 1.9f, 1.6f, 0, 0.55f, 0x6a645c);
            mesh_box(m, 0.75f, 0, 1.4f, 1.25f, 0.35f, 1.65f, WOOD_DARK, WOOD_DARK);
            mesh_box(m, 0.85f, 0, 1.64f, 1.15f, 0.26f, 1.66f, 0x1e1a18, 0x1e1a18);
            crates(m, 1.3f, 1.5f, 1.9f, 1.9f, 3, resource_color(RESOURCE_IRON), seed);
            break;
        case BUILDING_TIMBER_YARD:
            house_block(m, INSET, INSET, 0.9f, 0.9f, 0, 0.32f, WOOD, THATCH, ROOF_GABLE_X, 0.18f);
            for (int r = 0; r < 4; r++) {
                for (int i = 0; i < 3 - (r & 1); i++) {
                    float z = 1.05f + 0.1f * i + 0.05f * (r & 1);
                    mesh_box(m, 0.2f, 0.06f * r, z, 1.8f, 0.06f * (r + 1), z + 0.08f, 0x8a6238, 0xb08a58);
                }
            }
            break;
        case BUILDING_CLAY_PIT:
        default:
            mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.01f, 0x9a5a3a);
            mesh_box(m, 0.4f, 0, 0.4f, 1.3f, 0.02f, 1.3f, CLAY, 0x5a7a9a);
            house_block(m, 1.3f, 1.3f, 1.9f, 1.9f, 0, 0.28f, MUDBRICK, THATCH, ROOF_GABLE_Z, 0.15f);
            break;
    }
}

static void workshop(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    workshop_building(m, 2, PLASTER_WARM, TERRACOTTA, seed);
    switch (b->type) {
        case BUILDING_WINE_WORKSHOP:
            for (int i = 0; i < 3; i++) {
                mesh_cylinder(m, 1.5f, 0.4f + 0.45f * i, 0.13f, 0, 0.28f, 8, resource_color(RESOURCE_WINE), WOOD_DARK);
            }
            break;
        case BUILDING_OIL_WORKSHOP:
            for (int i = 0; i < 4; i++) {
                mesh_cone(m, 1.45f + 0.18f * (i & 1), 0.5f + 0.35f * i, 0.08f, 0.22f, 0, 6, CLAY);
                mesh_cylinder(m, 1.45f + 0.18f * (i & 1), 0.5f + 0.35f * i, 0.08f, 0.22f, 0.32f, 6, CLAY, CLAY);
            }
            break;
        case BUILDING_WEAPONS_WORKSHOP:
            chimney_smoke_stack(m, 0.3f, 0.3f, 0.4f, 0.35f);
            mesh_box_c(m, 1.5f, 1.0f, 0.12f, 0.08f, 0, 0.18f, IRON, IRON);
            crates(m, 1.3f, 1.3f, 1.9f, 1.9f, 3, resource_color(RESOURCE_WEAPONS), seed);
            break;
        case BUILDING_FURNITURE_WORKSHOP:
            for (int r = 0; r < 3; r++) {
                mesh_box(m, 1.3f, 0.04f * r, 0.3f, 1.85f, 0.04f * (r + 1), 1.0f, 0x9a6a3a, 0xb8875a);
            }
            crates(m, 1.3f, 1.2f, 1.9f, 1.9f, 3, resource_color(RESOURCE_FURNITURE), seed);
            break;
        case BUILDING_POTTERY_WORKSHOP:
        default:
            mesh_dome(m, 1.55f, 0.6f, 0.28f, 0, 0.35f, 8, CLAY);
            chimney_smoke_stack(m, 1.55f, 0.6f, 0.3f, 0.15f);
            crates(m, 1.3f, 1.2f, 1.9f, 1.9f, 4, resource_color(RESOURCE_POTTERY), seed);
            break;
    }
}

// ---------------------------------------------------------------------------------------------
// Water & docks

static void water_building(mesh *m, const building *b)
{
    int size = b->size;
    // modelled with the water on the north side (z = 0); the caller turns it
    float deck = 0.12f;
    mesh_box(m, INSET, -0.25f, INSET, size - INSET, deck, size - INSET, WOOD_DARK, WOOD);
    for (int i = 0; i <= size * 2; i++) {
        float x = INSET + (size - 2 * INSET) * i / (size * 2);
        mesh_box_c(m, x, INSET, 0.03f, 0.03f, -0.3f, deck + 0.05f, WOOD_DARK, WOOD_DARK);
    }
    switch (b->type) {
        case BUILDING_DOCK:
            house_block(m, 0.3f, size - 1.1f, size - 0.3f, size - 0.2f, deck, 0.4f, PLASTER_WARM, TERRACOTTA, ROOF_GABLE_X, 0.22f);
            // crane
            mesh_box_c(m, size / 2.0f, 0.5f, 0.05f, 0.05f, deck, deck + 0.9f, WOOD, WOOD);
            mesh_box(m, size / 2.0f - 0.03f, deck + 0.85f, 0.1f, size / 2.0f + 0.03f, deck + 0.9f, 0.9f, WOOD, WOOD);
            crates(m, 0.3f, 0.9f, 1.2f, 1.6f, 4, resource_color((b->id % 15) + 1), (unsigned int) b->id);
            break;
        case BUILDING_WHARF:
            house_block(m, 0.9f, 1.0f, 1.9f, 1.9f, deck, 0.32f, WOOD, THATCH, ROOF_GABLE_X, 0.18f);
            mesh_box(m, 0.15f, deck, 1.2f, 0.7f, deck + 0.05f, 1.8f, 0x8a8070, 0x8a8070); // nets
            break;
        case BUILDING_SHIPYARD:
        default:
            // hull on the slipway
            mesh_box(m, 0.5f, deck, 0.2f, 1.5f, deck + 0.25f, 1.6f, WOOD, WOOD_DARK);
            for (int i = 0; i < 5; i++) {
                float z = 0.3f + 0.28f * i;
                mesh_box(m, 0.45f, deck, z, 1.55f, deck + 0.4f, z + 0.04f, WOOD_DARK, WOOD_DARK);
            }
            break;
    }
}

// ---------------------------------------------------------------------------------------------
// Military & walls

static void crenellations(mesh *m, float x0, float z0, float x1, float z1, float y, color_t color)
{
    const float s = 0.07f;
    int nx = (int) ((x1 - x0) / (s * 2));
    int nz = (int) ((z1 - z0) / (s * 2));
    for (int i = 0; i < nx; i++) {
        float x = x0 + (x1 - x0) * (i + 0.5f) / nx;
        mesh_box_c(m, x, z0 + s / 2, s / 2, s / 2, y, y + s, color, color);
        mesh_box_c(m, x, z1 - s / 2, s / 2, s / 2, y, y + s, color, color);
    }
    for (int i = 1; i < nz - 1; i++) {
        float z = z0 + (z1 - z0) * (i + 0.5f) / nz;
        mesh_box_c(m, x0 + s / 2, z, s / 2, s / 2, y, y + s, color, color);
        mesh_box_c(m, x1 - s / 2, z, s / 2, s / 2, y, y + s, color, color);
    }
}

static void tower(mesh *m, float x0, float z0, float x1, float z1, float height)
{
    mesh_box(m, x0, 0, z0, x1, height, z1, STONE, STONE_DARK);
    crenellations(m, x0, z0, x1, z1, height, STONE);
    add_windows(m, x0, z0, x1, z1, height * 0.4f, 1, height * 0.4f, 0.5f);
}

static void gatehouse(mesh *m)
{
    // two towers with the passage between them, running along z
    tower(m, 0.05f, 0.05f, 0.65f, 1.95f, 1.15f);
    tower(m, 1.35f, 0.05f, 1.95f, 1.95f, 1.15f);
    mesh_box(m, 0.65f, 0.75f, 0.05f, 1.35f, 1.05f, 1.95f, STONE, STONE_DARK);
    banner(m, 1.0f, 1.0f, 1.05f, 0.4f, RED_CLOTH);
}

/** Quarter turns for a gate or arch so that its passage runs along the road through it */
static int passage_turns(const building *b)
{
    int size = b->size;
    for (int i = 0; i < size; i++) {
        if (map_terrain_is(map_grid_offset(b->x - 1, b->y + i), TERRAIN_ROAD) ||
            map_terrain_is(map_grid_offset(b->x + size, b->y + i), TERRAIN_ROAD)) {
            return 1;
        }
    }
    return 0;
}

static void fort_main(mesh *m)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.01f, DIRT);
    // palisade
    mesh_box(m, INSET, 0, INSET, 3 - INSET, 0.35f, 0.15f, WOOD, WOOD_DARK);
    mesh_box(m, INSET, 0, 2.85f, 1.2f, 0.35f, 3 - INSET, WOOD, WOOD_DARK);
    mesh_box(m, 1.8f, 0, 2.85f, 3 - INSET, 0.35f, 3 - INSET, WOOD, WOOD_DARK);
    mesh_box(m, INSET, 0, INSET, 0.15f, 0.35f, 3 - INSET, WOOD, WOOD_DARK);
    mesh_box(m, 2.85f, 0, INSET, 3 - INSET, 0.35f, 3 - INSET, WOOD, WOOD_DARK);
    house_block(m, 0.6f, 0.4f, 2.4f, 1.6f, 0, 0.45f, PLASTER, TERRACOTTA, ROOF_GABLE_X, 0.25f);
    banner(m, 1.5f, 2.1f, 0, 0.9f, RED_CLOTH);
    mesh_box_c(m, 0.4f, 2.6f, 0.15f, 0.15f, 0, 0.5f, WOOD, WOOD);
    mesh_box_c(m, 2.6f, 2.6f, 0.15f, 0.15f, 0, 0.5f, WOOD, WOOD);
}

static void fort_ground(mesh *m, const building *b)
{
    int size = b->size > 0 ? b->size : 4;
    mesh_flat(m, INSET, INSET, size - INSET, size - INSET, 0.012f, 0x9a8460);
    for (int i = 0; i < size; i++) {
        mesh_gable_roof(m, i + 0.15f, 0.1f, i + 0.85f, 0.6f, 0, 0.25f, 1, 0xc8b890, 0xb0a078);
    }
}

// ---------------------------------------------------------------------------------------------
// Storage

static void granary(mesh *m)
{
    mesh_box(m, INSET, 0, INSET, 3 - INSET, 0.15f, 3 - INSET, STONE, PAVING);
    house_block(m, 0.15f, 0.15f, 2.85f, 1.25f, 0.15f, 0.55f, PLASTER_WARM, TERRACOTTA, ROOF_GABLE_X, 0.3f);
    house_block(m, 0.15f, 1.75f, 2.85f, 2.85f, 0.15f, 0.55f, PLASTER_WARM, TERRACOTTA, ROOF_GABLE_X, 0.3f);
    mesh_box(m, 1.2f, 0.15f, 1.25f, 1.8f, 0.6f, 1.75f, PLASTER, TERRACOTTA);
    add_windows(m, 0.15f, 0.15f, 2.85f, 1.25f, 0.15f, 1, 0.55f, 0.45f);
    add_windows(m, 0.15f, 1.75f, 2.85f, 2.85f, 0.15f, 1, 0.55f, 0.45f);
}

static void warehouse_space(mesh *m, const building *b)
{
    mesh_flat(m, 0.02f, 0.02f, 0.98f, 0.98f, 0.012f, PAVING);
    int loads = b->loads_stored;
    if (loads > 0 && b->subtype.warehouse_resource_id > 0) {
        int count = (loads + 3) / 4;
        crates(m, 0.12f, 0.12f, 0.88f, 0.88f, count, resource_color(b->subtype.warehouse_resource_id),
            (unsigned int) b->id);
    }
}

static void warehouse(mesh *m)
{
    house_block(m, 0.05f, 0.05f, 0.95f, 0.95f, 0, 0.55f, PLASTER_WARM, TERRACOTTA, ROOF_HIP, 0.25f);
    add_door(m, 0.5f, 0.955f, 0, 1);
}

static void market(mesh *m, unsigned int seed)
{
    static const color_t awnings[] = {0xb03a2e, 0x3b5ba8, 0xd9b23c, 0x4f8a36, 0xd0702e, 0x8a3a8a};
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.012f, PAVING);
    for (int i = 0; i < 4; i++) {
        float x = 0.15f + (i & 1) * 0.95f;
        float z = 0.15f + (i >> 1) * 0.95f;
        mesh_box(m, x, 0, z, x + 0.7f, 0.12f, z + 0.5f, WOOD, WOOD);
        crates(m, x + 0.05f, z + 0.05f, x + 0.65f, z + 0.45f, 3, resource_color(1 + (hash(seed + i) % 15)), seed + i);
        mesh_columns(m, x + 0.02f, z + 0.02f, x + 0.68f, z + 0.02f, 2, 0.015f, 0, 0.35f, WOOD_DARK);
        mesh_gable_roof(m, x - 0.05f, z - 0.05f, x + 0.75f, z + 0.55f, 0.35f, 0.12f, 0,
            awnings[hash(seed * 3 + i) % 6], CANVAS);
    }
    mesh_cylinder(m, 1.0f, 1.0f, 0.12f, 0, 0.12f, 8, MARBLE, WATER);
}

// ---------------------------------------------------------------------------------------------
// Generic buildings

static void colonnade_building(mesh *m, int size, float height, color_t wall, color_t roof)
{
    float x0 = INSET + 0.1f, z0 = INSET + 0.1f, x1 = size - INSET - 0.1f, z1 = size - INSET - 0.1f;
    mesh_steps(m, INSET, INSET, size - INSET, size - INSET, 0, 2, 0.05f, 0.05f, MARBLE_SHADE);
    float front = z1 - 0.25f;
    mesh_box(m, x0 + 0.05f, 0.1f, z0, x1 - 0.05f, 0.1f + height, front, wall, wall);
    add_windows(m, x0 + 0.05f, z0, x1 - 0.05f, front, 0.1f, 1, height, 0.35f);
    mesh_columns(m, x0, z1 - 0.04f, x1, z1 - 0.04f, size * 2 + 1, 0.03f, 0.1f, 0.1f + height, MARBLE);
    mesh_box(m, x0 - 0.02f, 0.1f + height, z0 - 0.02f, x1 + 0.02f, 0.16f + height, z1 + 0.02f, MARBLE_SHADE, MARBLE);
    mesh_gable_roof(m, x0 - 0.04f, z0 - 0.04f, x1 + 0.04f, z1 + 0.04f, 0.16f + height, 0.22f, 0, roof, MARBLE);
}

static void senate(mesh *m)
{
    mesh_steps(m, INSET, INSET, 5 - INSET, 5 - INSET, 0, 3, 0.06f, 0.08f, MARBLE_SHADE);
    float y = 0.18f;
    // main hall
    mesh_box(m, 0.6f, y, 0.5f, 4.4f, y + 0.9f, 3.6f, MARBLE, MARBLE);
    add_windows(m, 0.6f, 0.5f, 4.4f, 3.6f, y, 2, 0.45f, 0.4f);
    // portico
    mesh_columns(m, 0.7f, 4.4f, 4.3f, 4.4f, 10, 0.05f, y, y + 0.9f, MARBLE);
    mesh_columns(m, 0.7f, 4.0f, 4.3f, 4.0f, 10, 0.05f, y, y + 0.9f, MARBLE);
    mesh_box(m, 0.55f, y + 0.9f, 3.6f, 4.45f, y + 1.0f, 4.55f, MARBLE_SHADE, MARBLE);
    mesh_gable_roof(m, 0.55f, 3.6f, 4.45f, 4.55f, y + 1.0f, 0.4f, 0, TERRACOTTA, MARBLE);
    mesh_box(m, 0.55f, y + 0.9f, 0.45f, 4.45f, y + 1.0f, 3.65f, MARBLE_SHADE, MARBLE);
    // dome
    mesh_cylinder(m, 2.5f, 2.0f, 1.0f, y + 1.0f, y + 1.25f, 14, MARBLE, MARBLE);
    mesh_dome(m, 2.5f, 2.0f, 1.0f, y + 1.25f, 0.8f, 14, 0x9aa8a0);
    mesh_cone(m, 2.5f, 2.0f, 0.08f, y + 2.05f, y + 2.3f, 6, GOLD);
    banner(m, 0.3f, 4.6f, 0, 1.1f, RED_CLOTH);
    banner(m, 4.7f, 4.6f, 0, 1.1f, RED_CLOTH);
}

static void forum(mesh *m)
{
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.012f, MARBLE_SHADE);
    mesh_box(m, INSET, 0, INSET, 2 - INSET, 0.5f, 0.55f, PLASTER, PLASTER);
    mesh_gable_roof(m, INSET - 0.03f, INSET - 0.03f, 2 - INSET + 0.03f, 0.58f, 0.5f, 0.2f, 0, TERRACOTTA, PLASTER);
    mesh_columns(m, 0.15f, 1.85f, 1.85f, 1.85f, 6, 0.03f, 0, 0.5f, MARBLE);
    mesh_columns(m, 0.15f, 0.7f, 0.15f, 1.75f, 4, 0.03f, 0, 0.5f, MARBLE);
    mesh_columns(m, 1.85f, 0.7f, 1.85f, 1.75f, 4, 0.03f, 0, 0.5f, MARBLE);
    mesh_box(m, 0.08f, 0.5f, 0.6f, 1.92f, 0.56f, 1.92f, MARBLE_SHADE, MARBLE);
    statue_figure(m, 1.0f, 1.25f, 0.01f, 1.2f, BRONZE);
}

static void governor(mesh *m, int size, int level)
{
    float h = 0.5f + 0.1f * level;
    float x0 = INSET, z0 = INSET, x1 = size - INSET, z1 = size - INSET;
    mesh_flat(m, x0, z0, x1, z1, 0.012f, GRASS);
    float bx1 = x0 + size * 0.7f, bz1 = z0 + size * 0.6f;
    house_block(m, x0 + 0.1f, z0 + 0.1f, bx1, bz1, 0, h, MARBLE, TERRACOTTA, ROOF_HIP, 0.3f);
    add_windows(m, x0 + 0.1f, z0 + 0.1f, bx1, bz1, 0, level + 1, h / (level + 1), 0.3f);
    mesh_columns(m, x0 + 0.15f, bz1 + 0.06f, bx1 - 0.05f, bz1 + 0.06f, size * 2, 0.03f, 0, h, MARBLE);
    mesh_box(m, x0 + 0.08f, h, bz1 - 0.02f, bx1 + 0.02f, h + 0.05f, bz1 + 0.12f, MARBLE_SHADE, GOLD);
    for (int i = 0; i < size; i++) {
        small_tree(m, bx1 + 0.25f, z0 + 0.4f + i * (size - 0.8f) / size, 0, 1.4f, i & 1 ? LEAF : LEAF_DARK);
    }
    mesh_cylinder(m, (x0 + bx1) / 2, (bz1 + z1) / 2 + 0.1f, 0.2f, 0, 0.08f, 8, MARBLE, WATER);
    banner(m, x1 - 0.2f, z1 - 0.2f, 0, 0.8f, 0x6a2a8a);
}

static void small_service(mesh *m, color_t wall, color_t roof, color_t accent, unsigned int seed)
{
    house_block(m, 0.1f, 0.1f, 0.9f, 0.9f, 0, 0.4f, wall, roof, (seed & 1) ? ROOF_GABLE_X : ROOF_GABLE_Z, 0.2f);
    add_door(m, 0.5f, 0.905f, 0, 1);
    add_windows(m, 0.1f, 0.1f, 0.9f, 0.9f, 0, 1, 0.4f, 0.3f);
    mesh_box(m, 0.25f, 0.28f, 0.9f, 0.75f, 0.31f, 1.0f, accent, accent);
}

static void well(mesh *m)
{
    mesh_cylinder(m, 0.5f, 0.5f, 0.2f, 0, 0.15f, 8, STONE, 0x1e2a3a);
    mesh_box_c(m, 0.33f, 0.5f, 0.02f, 0.02f, 0.15f, 0.4f, WOOD, WOOD);
    mesh_box_c(m, 0.67f, 0.5f, 0.02f, 0.02f, 0.15f, 0.4f, WOOD, WOOD);
    mesh_gable_roof(m, 0.25f, 0.3f, 0.75f, 0.7f, 0.4f, 0.12f, 0, THATCH, WOOD);
}

static void fountain(mesh *m)
{
    mesh_cylinder(m, 0.5f, 0.5f, 0.38f, 0, 0.1f, 10, MARBLE, WATER);
    mesh_cylinder(m, 0.5f, 0.5f, 0.06f, 0.1f, 0.35f, 6, MARBLE, MARBLE);
    mesh_cylinder(m, 0.5f, 0.5f, 0.14f, 0.3f, 0.34f, 8, MARBLE, WATER);
    mesh_blob(m, 0.5f, 0.42f, 0.5f, 0.04f, 0.06f, 0.04f, 0x9ac8e8);
}

static void reservoir(mesh *m)
{
    mesh_box(m, INSET, 0, INSET, 3 - INSET, 0.6f, 3 - INSET, STONE, STONE);
    mesh_flat(m, 0.3f, 0.3f, 2.7f, 2.7f, 0.58f, WATER);
    // water on top must cover the box top: draw slightly above
    mesh_flat(m, 0.3f, 0.3f, 2.7f, 2.7f, 0.605f, WATER);
    crenellations(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.6f, STONE_DARK);
}

static void statue(mesh *m, int size)
{
    float c = size / 2.0f;
    float pedestal = 0.12f * size;
    mesh_steps(m, c - 0.3f * size, c - 0.3f * size, c + 0.3f * size, c + 0.3f * size, 0, 2, pedestal / 2, 0.05f * size, MARBLE_SHADE);
    statue_figure(m, c, c, pedestal, 0.9f * size + 0.4f, size == 3 ? BRONZE : MARBLE);
    if (size >= 2) {
        for (int i = 0; i < 4; i++) {
            small_tree(m, (i & 1) ? size - 0.25f : 0.25f, (i & 2) ? size - 0.25f : 0.25f, 0, 1.0f, LEAF_DARK);
        }
    }
}

static void triumphal_arch(mesh *m)
{
    mesh_box(m, 0.2f, 0, 0.9f, 0.95f, 1.0f, 2.1f, MARBLE, MARBLE);
    mesh_box(m, 2.05f, 0, 0.9f, 2.8f, 1.0f, 2.1f, MARBLE, MARBLE);
    mesh_box(m, 0.2f, 1.0f, 0.9f, 2.8f, 1.45f, 2.1f, MARBLE_SHADE, MARBLE);
    mesh_box(m, 0.95f, 0.75f, 0.9f, 2.05f, 1.0f, 2.1f, MARBLE, MARBLE);
    mesh_box(m, 0.9f, 1.45f, 1.3f, 2.1f, 1.6f, 1.7f, BRONZE, BRONZE);
    statue_figure(m, 1.5f, 1.5f, 1.6f, 1.6f, BRONZE);
}

static void native_hut(mesh *m, float cx, float cz, float r)
{
    mesh_cylinder(m, cx, cz, r, 0, r * 0.9f, 8, MUDBRICK, 0);
    mesh_cone(m, cx, cz, r * 1.15f, r * 0.9f, r * 2.0f, 8, THATCH);
}

static void bathhouse(mesh *m)
{
    mesh_box(m, INSET, 0, INSET, 2 - INSET, 0.08f, 2 - INSET, MARBLE_SHADE, MARBLE_SHADE);
    house_block(m, 0.1f, 0.1f, 1.9f, 1.0f, 0.08f, 0.5f, PLASTER, TERRACOTTA, ROOF_FLAT, 0);
    mesh_dome(m, 1.0f, 0.55f, 0.4f, 0.58f, 0.3f, 10, 0x9aa8a0);
    add_windows(m, 0.1f, 0.1f, 1.9f, 1.0f, 0.08f, 1, 0.5f, 0.35f);
    mesh_box(m, 0.25f, 0.0f, 1.15f, 1.75f, 0.1f, 1.8f, MARBLE, 0x5aa0c8);
    mesh_columns(m, 0.2f, 1.88f, 1.8f, 1.88f, 5, 0.025f, 0.08f, 0.45f, MARBLE);
}

static void lion_house(mesh *m)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.012f, SAND);
    house_block(m, 0.1f, 0.1f, 1.4f, 1.4f, 0, 0.4f, SANDSTONE, TERRACOTTA, ROOF_GABLE_X, 0.2f);
    // cages
    for (int c = 0; c < 2; c++) {
        float x0 = 1.6f, z0 = 0.2f + c * 1.3f;
        mesh_box(m, x0, 0, z0, x0 + 1.2f, 0.05f, z0 + 1.1f, STONE, STONE);
        for (int i = 0; i <= 6; i++) {
            float x = x0 + 1.2f * i / 6;
            mesh_box_c(m, x, z0 + 1.1f, 0.015f, 0.015f, 0.05f, 0.45f, IRON, IRON);
        }
        mesh_box(m, x0, 0.45f, z0, x0 + 1.2f, 0.5f, z0 + 1.1f, WOOD, WOOD);
        mesh_blob(m, x0 + 0.6f, 0.15f, z0 + 0.55f, 0.18f, 0.1f, 0.08f, 0xc89a50);
    }
}

static void gladiator_school(mesh *m)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.012f, DIRT);
    house_block(m, 0.1f, 0.1f, 2.9f, 1.0f, 0, 0.45f, SANDSTONE, TERRACOTTA, ROOF_GABLE_X, 0.22f);
    add_windows(m, 0.1f, 0.1f, 2.9f, 1.0f, 0, 1, 0.45f, 0.4f);
    mesh_cylinder(m, 1.5f, 2.0f, 0.75f, 0, 0.1f, 12, WOOD, SAND);
    for (int i = 0; i < 3; i++) {
        mesh_box_c(m, 0.8f + 0.7f * i, 2.0f, 0.03f, 0.03f, 0.1f, 0.35f, WOOD_DARK, WOOD_DARK);
    }
}

static void actor_colony(mesh *m)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.012f, PAVING);
    house_block(m, 0.1f, 0.1f, 1.8f, 2.9f, 0, 0.5f, PLASTER, TERRACOTTA, ROOF_GABLE_Z, 0.25f);
    add_windows(m, 0.1f, 0.1f, 1.8f, 2.9f, 0, 1, 0.5f, 0.4f);
    mesh_box(m, 2.0f, 0, 0.4f, 2.9f, 0.2f, 2.6f, WOOD, WOOD);
    mesh_gable_roof(m, 1.95f, 0.35f, 2.95f, 2.65f, 0.55f, 0.15f, 1, 0xb03a2e, CANVAS);
    mesh_columns(m, 2.0f, 0.4f, 2.0f, 2.6f, 4, 0.02f, 0.2f, 0.55f, WOOD_DARK);
}

static void chariot_maker(mesh *m)
{
    workshop_building(m, 3, PLASTER_WARM, TERRACOTTA, 1);
    // a chariot in the yard
    mesh_box(m, 2.05f, 0.08f, 1.2f, 2.5f, 0.25f, 1.6f, 0xa83232, WOOD);
    mesh_cylinder(m, 2.25f, 1.15f, 0.12f, 0.0f, 0.02f, 8, WOOD_DARK, WOOD_DARK);
    mesh_cylinder(m, 2.25f, 1.65f, 0.12f, 0.0f, 0.02f, 8, WOOD_DARK, WOOD_DARK);
}

static void burning_ruin(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    mesh_flat(m, 0.02f, 0.02f, 0.98f, 0.98f, 0.012f, 0x3a3430);
    for (int i = 0; i < 4; i++) {
        float x = 0.2f + 0.6f * rnd(seed, i), z = 0.2f + 0.6f * rnd(seed, i + 5);
        mesh_box_c(m, x, z, 0.12f, 0.025f, 0, 0.05f + 0.1f * rnd(seed, i + 9), 0x2a2420, 0x2a2420);
    }
}

static void rubble_building(mesh *m, const building *b)
{
    model_rubble(m, 0.5f, 0.5f, (unsigned int) b->id);
}

// ---------------------------------------------------------------------------------------------

int model_building(mesh *out, const building *b)
{
    int size = b->size > 0 ? b->size : 1;
    unsigned int seed = (unsigned int) b->id * 747796405u;
    switch (b->type) {
        case BUILDING_HOUSE_SMALL_TENT: case BUILDING_HOUSE_LARGE_TENT:
        case BUILDING_HOUSE_SMALL_SHACK: case BUILDING_HOUSE_LARGE_SHACK:
        case BUILDING_HOUSE_SMALL_HOVEL: case BUILDING_HOUSE_LARGE_HOVEL:
        case BUILDING_HOUSE_SMALL_CASA: case BUILDING_HOUSE_LARGE_CASA:
        case BUILDING_HOUSE_SMALL_INSULA: case BUILDING_HOUSE_MEDIUM_INSULA:
        case BUILDING_HOUSE_LARGE_INSULA: case BUILDING_HOUSE_GRAND_INSULA:
        case BUILDING_HOUSE_SMALL_VILLA: case BUILDING_HOUSE_MEDIUM_VILLA:
        case BUILDING_HOUSE_LARGE_VILLA: case BUILDING_HOUSE_GRAND_VILLA:
        case BUILDING_HOUSE_SMALL_PALACE: case BUILDING_HOUSE_MEDIUM_PALACE:
        case BUILDING_HOUSE_LARGE_PALACE: case BUILDING_HOUSE_LUXURY_PALACE:
            house(out, b);
            return 2;
        case BUILDING_AMPHITHEATER: amphitheater(out); return 2;
        case BUILDING_THEATER: theater(out); return 2;
        case BUILDING_HIPPODROME: hippodrome(out, b); return 1;
        case BUILDING_COLOSSEUM: colosseum(out); return 2;
        case BUILDING_GLADIATOR_SCHOOL: gladiator_school(out); return 2;
        case BUILDING_LION_HOUSE: lion_house(out); return 2;
        case BUILDING_ACTOR_COLONY: actor_colony(out); return 2;
        case BUILDING_CHARIOT_MAKER: chariot_maker(out); return 2;
        case BUILDING_SMALL_STATUE: statue(out, 1); return 2;
        case BUILDING_MEDIUM_STATUE: statue(out, 2); return 2;
        case BUILDING_LARGE_STATUE: statue(out, 3); return 2;
        case BUILDING_FORT_LEGIONARIES:
        case BUILDING_FORT_JAVELIN:
        case BUILDING_FORT_MOUNTED:
        case BUILDING_FORT:
            fort_main(out); return 1;
        case BUILDING_FORT_GROUND: fort_ground(out, b); return 1;
        case BUILDING_DOCTOR: small_service(out, MARBLE, TERRACOTTA, 0x4f8a36, seed); return 2;
        case BUILDING_HOSPITAL:
            colonnade_building(out, 3, 0.55f, MARBLE, TERRACOTTA);
            banner(out, 0.2f, 2.8f, 0, 0.7f, 0x4f8a36);
            return 2;
        case BUILDING_BATHHOUSE: bathhouse(out); return 2;
        case BUILDING_BARBER: small_service(out, PLASTER, TERRACOTTA, 0x3b5ba8, seed); return 2;
        case BUILDING_SCHOOL:
            workshop_building(out, 2, PLASTER, TERRACOTTA, seed);
            mesh_box(out, 1.35f, 0, 0.3f, 1.8f, 0.03f, 1.7f, SAND, SAND);
            return 2;
        case BUILDING_ACADEMY: colonnade_building(out, 3, 0.6f, MARBLE, 0x8e3f2c); return 2;
        case BUILDING_LIBRARY: colonnade_building(out, 2, 0.5f, MARBLE, TERRACOTTA); return 2;
        case BUILDING_PREFECTURE:
            small_service(out, PLASTER, TERRACOTTA, RED_CLOTH, seed);
            banner(out, 0.15f, 0.85f, 0, 0.6f, RED_CLOTH);
            return 2;
        case BUILDING_ENGINEERS_POST:
            small_service(out, PLASTER_WARM, SLATE, 0xd9b23c, seed);
            mesh_box(out, 0.75f, 0, 0.1f, 0.8f, 0.75f, 0.15f, WOOD, WOOD);
            mesh_box(out, 0.45f, 0.7f, 0.1f, 0.8f, 0.75f, 0.15f, WOOD, WOOD);
            return 2;
        case BUILDING_TRIUMPHAL_ARCH: triumphal_arch(out); return MODEL_FIXED_TURNS + passage_turns(b);
        case BUILDING_GATEHOUSE: gatehouse(out); return MODEL_FIXED_TURNS + passage_turns(b);
        case BUILDING_TOWER: tower(out, 0.05f, 0.05f, 1.95f, 1.95f, 1.3f); return 1;
        case BUILDING_SMALL_TEMPLE_CERES: case BUILDING_SMALL_TEMPLE_NEPTUNE:
        case BUILDING_SMALL_TEMPLE_MERCURY: case BUILDING_SMALL_TEMPLE_MARS:
        case BUILDING_SMALL_TEMPLE_VENUS:
            temple(out, size, god_color(b->type), 0);
            return 2;
        case BUILDING_LARGE_TEMPLE_CERES: case BUILDING_LARGE_TEMPLE_NEPTUNE:
        case BUILDING_LARGE_TEMPLE_MERCURY: case BUILDING_LARGE_TEMPLE_MARS:
        case BUILDING_LARGE_TEMPLE_VENUS:
            temple(out, size, god_color(b->type), 1);
            return 2;
        case BUILDING_ORACLE: oracle(out); return 2;
        case BUILDING_MARKET: market(out, seed); return 2;
        case BUILDING_GRANARY: granary(out); return 2;
        case BUILDING_WAREHOUSE: warehouse(out); return 2;
        case BUILDING_WAREHOUSE_SPACE: warehouse_space(out, b); return 1;
        case BUILDING_SHIPYARD:
        case BUILDING_DOCK:
        case BUILDING_WHARF:
            water_building(out, b);
            {
                int water_side = b->type == BUILDING_DOCK ? b->data.dock.orientation : b->data.industry.orientation;
                return MODEL_FIXED_TURNS + (4 - (water_side & 3)) % 4;
            }
        case BUILDING_GOVERNORS_HOUSE: governor(out, size, 0); return 2;
        case BUILDING_GOVERNORS_VILLA: governor(out, size, 1); return 2;
        case BUILDING_GOVERNORS_PALACE: governor(out, size, 2); return 2;
        case BUILDING_MISSION_POST:
            house_block(out, 0.2f, 0.2f, 1.8f, 1.3f, 0, 0.4f, MUDBRICK, TERRACOTTA, ROOF_GABLE_X, 0.2f);
            banner(out, 1.5f, 1.6f, 0, 0.7f, RED_CLOTH);
            return 2;
        case BUILDING_SENATE_1_UNUSED:
        case BUILDING_SENATE:
            senate(out); return 2;
        case BUILDING_FORUM:
        case BUILDING_FORUM_2_UNUSED:
            forum(out); return 2;
        case BUILDING_NATIVE_HUT: native_hut(out, 0.5f, 0.5f, 0.32f); return 2;
        case BUILDING_NATIVE_MEETING:
            native_hut(out, 1.0f, 1.0f, 0.6f);
            mesh_box_c(out, 1.6f, 1.6f, 0.02f, 0.02f, 0, 0.7f, WOOD, 0xb03a2e);
            return 2;
        case BUILDING_NATIVE_CROPS:
            mesh_flat(out, 0.04f, 0.04f, 0.96f, 0.96f, 0.012f, SOIL);
            for (int r = 0; r < 3; r++) {
                mesh_box(out, 0.1f, 0, 0.15f + 0.28f * r, 0.9f, 0.14f, 0.27f + 0.28f * r, 0x7a9a3a, 0xc8b04a);
            }
            return 2;
        case BUILDING_RESERVOIR: reservoir(out); return 2;
        case BUILDING_FOUNTAIN: fountain(out); return 2;
        case BUILDING_WELL: well(out); return 2;
        case BUILDING_MILITARY_ACADEMY:
            colonnade_building(out, 3, 0.5f, PLASTER, TERRACOTTA);
            banner(out, 0.2f, 2.8f, 0, 0.8f, RED_CLOTH);
            banner(out, 2.8f, 2.8f, 0, 0.8f, RED_CLOTH);
            return 2;
        case BUILDING_BARRACKS:
            mesh_flat(out, INSET, INSET, 3 - INSET, 3 - INSET, 0.012f, DIRT);
            house_block(out, 0.1f, 0.1f, 2.9f, 1.3f, 0, 0.45f, PLASTER, TERRACOTTA, ROOF_GABLE_X, 0.25f);
            house_block(out, 0.1f, 1.3f, 1.1f, 2.9f, 0, 0.45f, PLASTER, TERRACOTTA, ROOF_GABLE_Z, 0.25f);
            add_windows(out, 0.1f, 0.1f, 2.9f, 1.3f, 0, 1, 0.45f, 0.4f);
            banner(out, 2.6f, 2.6f, 0, 0.8f, RED_CLOTH);
            return 2;
        case BUILDING_BURNING_RUIN: burning_ruin(out, b); return 2;
        case BUILDING_WHEAT_FARM: case BUILDING_VEGETABLE_FARM: case BUILDING_FRUIT_FARM:
        case BUILDING_OLIVE_FARM: case BUILDING_VINES_FARM: case BUILDING_PIG_FARM:
            farm(out, b);
            return 1;
        case BUILDING_MARBLE_QUARRY: case BUILDING_IRON_MINE:
        case BUILDING_TIMBER_YARD: case BUILDING_CLAY_PIT:
            raw_material(out, b);
            return 2;
        case BUILDING_WINE_WORKSHOP: case BUILDING_OIL_WORKSHOP: case BUILDING_WEAPONS_WORKSHOP:
        case BUILDING_FURNITURE_WORKSHOP: case BUILDING_POTTERY_WORKSHOP:
            workshop(out, b);
            return 2;
        case BUILDING_ROAD:
        case BUILDING_WALL:
        case BUILDING_AQUEDUCT:
        case BUILDING_PLAZA:
        case BUILDING_GARDENS:
        case BUILDING_LOW_BRIDGE:
        case BUILDING_SHIP_BRIDGE:
            return 0; // drawn with the terrain
        default:
            if (b->state == BUILDING_STATE_RUBBLE) {
                rubble_building(out, b);
                return 2;
            }
            // unknown: plain building
            house_block(out, INSET, INSET, size - INSET, size - INSET, 0, 0.4f, PLASTER, TERRACOTTA, ROOF_HIP, 0.2f);
            return 2;
    }
}

float model_building_height(const building *b)
{
    switch (b->type) {
        case BUILDING_SENATE: return 2.5f;
        case BUILDING_COLOSSEUM: return 1.4f;
        case BUILDING_TOWER: case BUILDING_GATEHOUSE: return 1.3f;
        case BUILDING_ORACLE: return 1.2f;
        case BUILDING_TRIUMPHAL_ARCH: return 1.8f;
        case BUILDING_LARGE_TEMPLE_CERES: case BUILDING_LARGE_TEMPLE_NEPTUNE:
        case BUILDING_LARGE_TEMPLE_MERCURY: case BUILDING_LARGE_TEMPLE_MARS:
        case BUILDING_LARGE_TEMPLE_VENUS:
            return 1.3f;
        case BUILDING_WAREHOUSE_SPACE: return 0.3f;
        default:
            if (b->type >= BUILDING_HOUSE_SMALL_INSULA && b->type <= BUILDING_HOUSE_GRAND_INSULA) {
                return 1.4f;
            }
            return 0.8f;
    }
}

// ---------------------------------------------------------------------------------------------
// Terrain features

void model_tree(mesh *out, float cx, float cz, int climate, unsigned int seed)
{
    float s = 0.8f + 0.5f * rnd(seed, 1);
    float ox = (rnd(seed, 2) - 0.5f) * 0.3f, oz = (rnd(seed, 3) - 0.5f) * 0.3f;
    cx += ox;
    cz += oz;
    if (climate == CLIMATE_NORTHERN) {
        color_t c = color_vary(0x2f5a32, seed, 0.12f);
        mesh_box_c(out, cx, cz, 0.03f, 0.03f, 0, 0.15f * s, WOOD_DARK, WOOD_DARK);
        mesh_cone(out, cx, cz, 0.26f * s, 0.1f * s, 0.55f * s, 6, c);
        mesh_cone(out, cx, cz, 0.19f * s, 0.38f * s, 0.8f * s, 6, color_scale(c, 1.08f));
    } else if (climate == CLIMATE_DESERT) {
        // palm
        color_t c = color_vary(0x5a8a3a, seed, 0.12f);
        mesh_box_c(out, cx, cz, 0.035f, 0.035f, 0, 0.65f * s, 0x8a7050, 0x8a7050);
        for (int i = 0; i < 5; i++) {
            float a = (float) (2 * M_PI * i / 5) + rnd(seed, 4);
            float tx = cx + 0.28f * s * cosf(a), tz = cz + 0.28f * s * sinf(a);
            vec3 top = v3(cx, 0.68f * s, cz);
            vec3 tip = v3(tx, 0.5f * s, tz);
            vec3 side = v3(-sinf(a) * 0.07f * s, 0, cosf(a) * 0.07f * s);
            mesh_tri(out, top, v3_add(tip, side), v3_sub(tip, side), c);
            mesh_tri(out, top, v3_sub(tip, side), v3_add(tip, side), color_scale(c, 0.8f));
        }
    } else {
        color_t c = color_vary(LEAF, seed, 0.15f);
        mesh_box_c(out, cx, cz, 0.035f, 0.035f, 0, 0.25f * s, WOOD_DARK, WOOD_DARK);
        mesh_blob(out, cx, 0.38f * s, cz, 0.24f * s, 0.2f * s, 0.24f * s, c);
        if (rnd(seed, 5) > 0.5f) {
            mesh_blob(out, cx + 0.12f * s, 0.5f * s, cz - 0.05f * s, 0.14f * s, 0.12f * s, 0.14f * s, color_scale(c, 1.1f));
        }
    }
}

void model_shrub(mesh *out, float cx, float cz, unsigned int seed)
{
    for (int i = 0; i < 3; i++) {
        float x = cx + (rnd(seed, i) - 0.5f) * 0.6f;
        float z = cz + (rnd(seed, i + 3) - 0.5f) * 0.6f;
        float r = 0.08f + 0.06f * rnd(seed, i + 6);
        mesh_blob(out, x, r * 0.6f, z, r, r * 0.8f, r, color_vary(0x5a7a32, seed + i, 0.12f));
    }
}

void model_rock(mesh *out, float cx, float cz, unsigned int seed, int large)
{
    int count = large ? 3 : 2;
    for (int i = 0; i < count; i++) {
        float x = cx + (rnd(seed, i) - 0.5f) * 0.5f;
        float z = cz + (rnd(seed, i + 4) - 0.5f) * 0.5f;
        float w = 0.12f + 0.12f * rnd(seed, i + 8) + (large ? 0.08f : 0);
        float h = 0.1f + 0.25f * rnd(seed, i + 12) + (large ? 0.15f : 0);
        color_t c = color_vary(ROCK, seed + i, 0.1f);
        mesh_pyramid(out, x - w, z - w * 0.8f, x + w, z + w * 0.8f, 0, h, c);
        mesh_box_c(out, x, z, w * 0.9f, w * 0.7f, 0, h * 0.35f, color_scale(c, 0.9f), c);
    }
}

void model_rubble(mesh *out, float cx, float cz, unsigned int seed)
{
    for (int i = 0; i < 5; i++) {
        float x = cx + (rnd(seed, i) - 0.5f) * 0.7f;
        float z = cz + (rnd(seed, i + 5) - 0.5f) * 0.7f;
        float s = 0.04f + 0.05f * rnd(seed, i + 10);
        mesh_box_c(out, x, z, s, s * 0.8f, 0, s, color_vary(0x8a8278, seed + i, 0.1f), color_vary(0x9a9288, seed + i, 0.1f));
    }
}

void model_garden(mesh *out, unsigned int seed)
{
    mesh_flat(out, 0.0f, 0.0f, 1.0f, 1.0f, 0.012f, 0x5f8f3a);
    mesh_box(out, 0.05f, 0, 0.05f, 0.95f, 0.08f, 0.12f, LEAF_DARK, LEAF);
    mesh_box(out, 0.05f, 0, 0.88f, 0.95f, 0.08f, 0.95f, LEAF_DARK, LEAF);
    for (int i = 0; i < 3; i++) {
        float x = 0.2f + 0.6f * rnd(seed, i), z = 0.3f + 0.4f * rnd(seed, i + 3);
        mesh_blob(out, x, 0.04f, z, 0.05f, 0.04f, 0.05f, (hash(seed + i) & 1) ? FLOWER_RED : FLOWER_YELLOW);
    }
    if (rnd(seed, 9) > 0.4f) {
        small_tree(out, 0.5f, 0.5f, 0, 1.4f, LEAF);
    }
}

void model_plaza(mesh *out, unsigned int seed)
{
    color_t a = 0xc8c0b0, b = 0xb0a898;
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) * 0.5f, z = (i >> 1) * 0.5f;
        mesh_flat(out, x + 0.01f, z + 0.01f, x + 0.49f, z + 0.49f, 0.014f, ((i ^ (i >> 1)) & 1) ? a : b);
    }
    (void) seed;
}

void model_wall(mesh *out, int connections)
{
    const float h = 0.75f;
    const float t = 0.28f;
    float c0 = 0.5f - t, c1 = 0.5f + t;
    mesh_box(out, c0, 0, c0, c1, h, c1, STONE, STONE_DARK);
    if (connections & MODEL_CONNECT_NORTH) {
        mesh_box(out, c0, 0, 0, c1, h, c0, STONE, STONE_DARK);
    }
    if (connections & MODEL_CONNECT_SOUTH) {
        mesh_box(out, c0, 0, c1, c1, h, 1, STONE, STONE_DARK);
    }
    if (connections & MODEL_CONNECT_WEST) {
        mesh_box(out, 0, 0, c0, c0, h, c1, STONE, STONE_DARK);
    }
    if (connections & MODEL_CONNECT_EAST) {
        mesh_box(out, c1, 0, c0, 1, h, c1, STONE, STONE_DARK);
    }
    // battlements
    mesh_box_c(out, 0.5f - t + 0.04f, 0.5f - t + 0.04f, 0.04f, 0.04f, h, h + 0.08f, STONE, STONE);
    mesh_box_c(out, 0.5f + t - 0.04f, 0.5f + t - 0.04f, 0.04f, 0.04f, h, h + 0.08f, STONE, STONE);
}

void model_aqueduct(mesh *out, int connections, int has_water, float height)
{
    const float t = 0.16f;
    float c0 = 0.5f - t, c1 = 0.5f + t;
    float top = height;
    color_t water = has_water ? WATER : 0x7a6e5e;
    // central pier
    mesh_box(out, c0 + 0.04f, 0, c0 + 0.04f, c1 - 0.04f, top - 0.1f, c1 - 0.04f, SANDSTONE, SANDSTONE);
    // channel
    int along_x = (connections & (MODEL_CONNECT_EAST | MODEL_CONNECT_WEST)) != 0;
    int along_z = (connections & (MODEL_CONNECT_NORTH | MODEL_CONNECT_SOUTH)) != 0;
    if (!along_x && !along_z) {
        along_x = 1;
    }
    float x0 = (connections & MODEL_CONNECT_WEST) ? 0 : c0;
    float x1 = (connections & MODEL_CONNECT_EAST) ? 1 : c1;
    float z0 = (connections & MODEL_CONNECT_NORTH) ? 0 : c0;
    float z1 = (connections & MODEL_CONNECT_SOUTH) ? 1 : c1;
    if (along_x) {
        mesh_box(out, x0, top - 0.12f, c0, x1, top, c1, SANDSTONE, SANDSTONE);
        mesh_flat(out, x0, c0 + 0.05f, x1, c1 - 0.05f, top + 0.005f, water);
    }
    if (along_z) {
        mesh_box(out, c0, top - 0.12f, z0, c1, top, z1, SANDSTONE, SANDSTONE);
        mesh_flat(out, c0 + 0.05f, z0, c1 - 0.05f, z1, top + 0.006f, water);
    }
}

void model_bridge(mesh *out, int along_x, int high, float deck_height)
{
    float y = deck_height;
    if (along_x) {
        mesh_box(out, 0, y - 0.08f, 0.1f, 1, y, 0.9f, WOOD_DARK, WOOD);
        mesh_box(out, 0, y, 0.1f, 1, y + 0.1f, 0.14f, WOOD_DARK, WOOD_DARK);
        mesh_box(out, 0, y, 0.86f, 1, y + 0.1f, 0.9f, WOOD_DARK, WOOD_DARK);
        if (high) {
            mesh_box_c(out, 0.5f, 0.5f, 0.06f, 0.35f, -0.3f, y - 0.08f, STONE, STONE);
        }
    } else {
        mesh_box(out, 0.1f, y - 0.08f, 0, 0.9f, y, 1, WOOD_DARK, WOOD);
        mesh_box(out, 0.1f, y, 0, 0.14f, y + 0.1f, 1, WOOD_DARK, WOOD_DARK);
        mesh_box(out, 0.86f, y, 0, 0.9f, y + 0.1f, 1, WOOD_DARK, WOOD_DARK);
        if (high) {
            mesh_box_c(out, 0.5f, 0.5f, 0.35f, 0.06f, -0.3f, y - 0.08f, STONE, STONE);
        }
    }
}

void model_fire(mesh *out, float cx, float cz, float size, unsigned int seed, int phase)
{
    for (int i = 0; i < 4; i++) {
        float x = cx + (rnd(seed, i) - 0.5f) * size * 0.6f;
        float z = cz + (rnd(seed, i + 4) - 0.5f) * size * 0.6f;
        float flicker = 0.7f + 0.3f * sinf(phase * 0.7f + i * 1.7f + rnd(seed, i + 8) * 6);
        float h = (0.25f + 0.3f * rnd(seed, i + 12)) * flicker * size;
        float r = 0.08f * size + 0.04f;
        mesh_cone(out, x, z, r, 0.02f, h, 5, i & 1 ? 0xff8a1e : 0xffc83c);
        mesh_cone(out, x, z, r * 0.5f, 0.02f, h * 1.3f, 4, 0xffe68a);
    }
}

// ---------------------------------------------------------------------------------------------
// Figures

typedef struct {
    color_t tunic;
    color_t legs;
    color_t head;      // skin
    color_t hat;       // 0 = none
    color_t shield;    // 0 = none
    int weapon;        // 0 none, 1 spear, 2 sword, 3 staff/tool
    float scale;
    int robe;          // long robe instead of legs
    int bundle;        // carries a bundle on the back
} humanoid_look;

static void humanoid(mesh *m, const humanoid_look *look, int pose)
{
    float s = look->scale;
    float step = 0;
    if (pose == 1) {
        step = 0.035f;
    } else if (pose == 3) {
        step = -0.035f;
    }
    float leg_top = 0.15f * s;
    if (look->robe) {
        mesh_box(m, -0.05f * s, 0, -0.05f * s, 0.05f * s, 0.26f * s, 0.05f * s, look->tunic, look->tunic);
    } else {
        // legs, swinging along x (the walking direction)
        mesh_box(m, -0.018f * s + step * s, 0, -0.04f * s, 0.018f * s + step * s, leg_top, -0.006f * s,
            look->legs, look->legs);
        mesh_box(m, -0.018f * s - step * s, 0, 0.006f * s, 0.018f * s - step * s, leg_top, 0.04f * s,
            look->legs, look->legs);
        mesh_box(m, -0.035f * s, leg_top - 0.03f * s, -0.048f * s, 0.035f * s, leg_top + 0.11f * s, 0.048f * s,
            look->tunic, look->tunic);
    }
    float torso_top = 0.28f * s;
    mesh_box(m, -0.032f * s, 0.2f * s, -0.05f * s, 0.032f * s, torso_top, 0.05f * s, look->tunic, look->tunic);
    // arms
    mesh_box(m, -0.015f * s - step * s, 0.15f * s, -0.072f * s, 0.015f * s - step * s, 0.27f * s, -0.05f * s,
        look->head, look->head);
    mesh_box(m, -0.015f * s + step * s, 0.15f * s, 0.05f * s, 0.015f * s + step * s, 0.27f * s, 0.072f * s,
        look->head, look->head);
    // head
    mesh_blob(m, 0, torso_top + 0.04f * s, 0, 0.032f * s, 0.04f * s, 0.032f * s, look->head);
    if (look->hat) {
        mesh_dome(m, 0, 0, 0.036f * s, torso_top + 0.05f * s, 0.035f * s, 6, look->hat);
    }
    if (look->shield) {
        mesh_box(m, -0.03f * s, 0.12f * s, -0.1f * s, 0.03f * s, 0.27f * s, -0.08f * s, look->shield, look->shield);
    }
    if (look->weapon == 1) {
        mesh_box(m, 0.0f, 0.05f * s, 0.075f * s, 0.012f * s, 0.45f * s, 0.087f * s, WOOD, WOOD);
        mesh_pyramid(m, -0.006f * s, 0.075f * s, 0.018f * s, 0.087f * s, 0.45f * s, 0.05f * s, IRON);
    } else if (look->weapon == 2) {
        mesh_box(m, 0.02f * s, 0.15f * s, 0.07f * s, 0.11f * s, 0.165f * s, 0.08f * s, 0xc8c8d0, 0xc8c8d0);
    } else if (look->weapon == 3) {
        mesh_box(m, 0.04f * s, 0, 0.075f * s, 0.052f * s, 0.32f * s, 0.087f * s, WOOD, WOOD);
    }
    if (look->bundle) {
        mesh_box(m, -0.09f * s, 0.18f * s, -0.04f * s, -0.03f * s, 0.3f * s, 0.04f * s, 0x9a7a4a, 0xa8885a);
    }
}

static void quadruped(mesh *m, color_t body, color_t legs, float length, float height, int pose, int long_neck)
{
    float step = pose == 1 ? 0.02f : (pose == 3 ? -0.02f : 0);
    float l = length, h = height;
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? l * 0.35f : -l * 0.35f;
        float z = (i & 2) ? h * 0.15f : -h * 0.15f;
        float sx = ((i == 0 || i == 3) ? step : -step);
        mesh_box_c(m, x + sx, z, 0.015f + l * 0.03f, 0.015f + l * 0.03f, 0, h * 0.5f, legs, legs);
    }
    mesh_blob(m, 0, h * 0.65f, 0, l * 0.5f, h * 0.25f, h * 0.22f, body);
    float neck_y = long_neck ? h * 1.1f : h * 0.85f;
    mesh_blob(m, l * 0.55f, neck_y, 0, l * 0.16f, h * 0.13f, h * 0.12f, body);
}

static void cart(mesh *m, color_t load, float scale)
{
    float s = scale;
    mesh_box(m, 0.08f * s, 0.07f * s, -0.07f * s, 0.26f * s, 0.15f * s, 0.07f * s, WOOD, WOOD);
    mesh_cylinder(m, 0.17f * s, -0.08f * s, 0.06f * s, 0, 0.01f, 6, WOOD_DARK, 0);
    mesh_box(m, 0.11f * s, 0.01f, -0.085f * s, 0.23f * s, 0.12f * s, -0.075f * s, WOOD_DARK, WOOD_DARK);
    mesh_box(m, 0.11f * s, 0.01f, 0.075f * s, 0.23f * s, 0.12f * s, 0.085f * s, WOOD_DARK, WOOD_DARK);
    if (load) {
        mesh_box(m, 0.1f * s, 0.15f * s, -0.055f * s, 0.24f * s, 0.23f * s, 0.055f * s, color_scale(load, 0.85f), load);
    }
}

static void boat(mesh *m, color_t hull, color_t sail, float length, int has_sail)
{
    float l = length;
    float w = l * 0.28f;
    vec3 inside = v3(0, 0.05f, 0);
    // hull: box with pointed bow
    mesh_box(m, -l * 0.5f, -0.04f, -w, l * 0.3f, 0.1f, w, hull, color_scale(hull, 1.2f));
    mesh_tri_out(m, v3(l * 0.3f, 0.1f, -w), v3(l * 0.3f, 0.1f, w), v3(l * 0.55f, 0.1f, 0), v3(0, -1, 0), color_scale(hull, 1.2f));
    mesh_quad_out(m, v3(l * 0.3f, -0.04f, -w), v3(l * 0.55f, -0.04f, 0), v3(l * 0.55f, 0.1f, 0), v3(l * 0.3f, 0.1f, -w), inside, hull);
    mesh_quad_out(m, v3(l * 0.3f, -0.04f, w), v3(l * 0.55f, -0.04f, 0), v3(l * 0.55f, 0.1f, 0), v3(l * 0.3f, 0.1f, w), inside, hull);
    if (has_sail) {
        mesh_box_c(m, 0, 0, 0.015f, 0.015f, 0.1f, 0.1f + l * 0.9f, WOOD_DARK, WOOD_DARK);
        mesh_box(m, -0.01f, 0.2f + l * 0.1f, -w * 1.3f, 0.01f, 0.1f + l * 0.85f, w * 1.3f, sail, sail);
    }
}

static color_t enemy_tunic(int type)
{
    switch (type) {
        case FIGURE_ENEMY43_SPEAR: return 0x5a6a3a;
        case FIGURE_ENEMY44_SWORD: return 0x3a5a7a;
        case FIGURE_ENEMY45_SWORD: return 0x6a4a2a;
        case FIGURE_ENEMY49_FAST_SWORD: return 0x7a3a5a;
        case FIGURE_ENEMY50_SWORD: return 0x4a6a6a;
        case FIGURE_ENEMY51_SPEAR: return 0x8a7a3a;
        case FIGURE_ENEMY53_AXE: return 0x5a3a2a;
        case FIGURE_ENEMY54_GLADIATOR: return 0x8a5a3a;
        default: return 0x6a5a4a;
    }
}

unsigned int model_figure_key(const figure *f, int pose)
{
    unsigned int key = (unsigned int) f->type;
    key = key * 64 + (unsigned int) (f->resource_id & 31);
    key = key * 4 + (unsigned int) (pose & 3);
    key = key * 4 + (unsigned int) (f->loads_sold_or_carrying ? 1 : 0);
    return key + 1;
}

int model_figure(mesh *out, const figure *f, int pose)
{
    humanoid_look look = {0x9a7a5a, SKIN, SKIN, 0, 0, 0, 1.0f, 0, 0};
    switch (f->type) {
        case FIGURE_NONE:
        case FIGURE_MAP_FLAG:
            if (f->type == FIGURE_MAP_FLAG) {
                mesh_box_c(out, 0, 0, 0.012f, 0.012f, 0, 0.6f, WOOD_DARK, WOOD_DARK);
                mesh_box(out, 0.012f, 0.42f, -0.005f, 0.2f, 0.58f, 0.005f, RED_CLOTH, RED_CLOTH);
                out->double_sided = 1;
                return 1;
            }
            return 0;
        case FIGURE_IMMIGRANT:
            look.tunic = 0x8a6a4a;
            look.bundle = 1;
            break;
        case FIGURE_EMIGRANT:
            look.tunic = 0x6a5a4a;
            look.bundle = 1;
            break;
        case FIGURE_HOMELESS:
            look.tunic = 0x6a6a6a;
            look.legs = 0x9a8070;
            break;
        case FIGURE_CART_PUSHER:
        case FIGURE_WAREHOUSEMAN:
        case FIGURE_DOCKER:
        case FIGURE_NATIVE_TRADER:
            look.tunic = 0x9a8a6a;
            humanoid(out, &look, pose);
            cart(out, f->resource_id ? resource_color(f->resource_id) : 0, 1.0f);
            return 1;
        case FIGURE_LABOR_SEEKER: look.tunic = 0x5a8ac8; break;
        case FIGURE_TAX_COLLECTOR: look.tunic = 0x7a4a8a; look.weapon = 3; break;
        case FIGURE_ENGINEER: look.tunic = 0x8a6a3a; look.hat = 0xd9b23c; look.weapon = 3; break;
        case FIGURE_PREFECT: look.tunic = 0xa83232; look.hat = BRONZE; break;
        case FIGURE_FORT_LEGIONARY:
        case FIGURE_TOWER_SENTRY:
            look.tunic = 0xa83232; look.hat = BRONZE; look.shield = 0xb03a2e; look.weapon = 2;
            break;
        case FIGURE_FORT_JAVELIN:
            look.tunic = 0xb05a3a; look.hat = BRONZE; look.weapon = 1;
            break;
        case FIGURE_ENEMY_CAESAR_LEGIONARY:
            look.tunic = 0x8a2a2a; look.hat = 0xc8c8d0; look.shield = 0x3a3a8a; look.weapon = 2;
            break;
        case FIGURE_ENEMY_CAESAR_JAVELIN:
            look.tunic = 0x8a2a2a; look.hat = 0xc8c8d0; look.weapon = 1;
            break;
        case FIGURE_FORT_MOUNTED:
        case FIGURE_ENEMY_CAESAR_MOUNTED:
        case FIGURE_ENEMY52_MOUNTED_ARCHER:
            quadruped(out, 0x7a5030, 0x5a3a20, 0.36f, 0.3f, pose, 1);
            look.tunic = f->type == FIGURE_ENEMY52_MOUNTED_ARCHER ? enemy_tunic(f->type) : 0xa83232;
            look.hat = BRONZE;
            look.scale = 0.8f;
            {
                mesh rider;
                mesh_init(&rider);
                humanoid(&rider, &look, 0);
                mesh_append(out, &rider, 0, 0.2f, 0);
                mesh_free(&rider);
            }
            return 1;
        case FIGURE_FORT_STANDARD:
            mesh_box_c(out, 0, 0, 0.015f, 0.015f, 0, 0.9f, WOOD_DARK, WOOD_DARK);
            mesh_box(out, -0.08f, 0.75f, -0.01f, 0.08f, 0.78f, 0.01f, GOLD, GOLD);
            mesh_blob(out, 0, 0.85f, 0, 0.05f, 0.04f, 0.03f, GOLD);
            mesh_box(out, -0.07f, 0.5f, -0.005f, 0.07f, 0.74f, 0.005f, RED_CLOTH, RED_CLOTH);
            return 1;
        case FIGURE_ACTOR: look.tunic = 0xd9b23c; break;
        case FIGURE_GLADIATOR:
        case FIGURE_ENEMY54_GLADIATOR:
            look.tunic = 0x8a5a3a; look.hat = BRONZE; look.shield = BRONZE; look.weapon = 2;
            break;
        case FIGURE_LION_TAMER:
            humanoid(out, &look, pose);
            {
                mesh lion;
                mesh_init(&lion);
                quadruped(&lion, 0xc89a50, 0xb08a40, 0.32f, 0.22f, pose, 0);
                mesh_append(out, &lion, 0.25f, 0, 0.12f);
                mesh_free(&lion);
            }
            return 1;
        case FIGURE_CHARIOTEER:
        case FIGURE_HIPPODROME_HORSES:
        case FIGURE_ENEMY48_CHARIOT:
            quadruped(out, 0x6a4028, 0x4a2a18, 0.34f, 0.3f, pose, 1);
            mesh_box(out, -0.42f, 0.06f, -0.1f, -0.2f, 0.2f, 0.1f, f->type == FIGURE_ENEMY48_CHARIOT ? 0x5a5a3a : RED_CLOTH, WOOD);
            mesh_cylinder(out, -0.32f, -0.12f, 0.08f, 0, 0.01f, 6, WOOD_DARK, 0);
            return 1;
        case FIGURE_TRADE_CARAVAN:
        case FIGURE_TRADE_CARAVAN_DONKEY:
            quadruped(out, 0x8a7a6a, 0x6a5a4a, 0.3f, 0.25f, pose, 0);
            mesh_box(out, -0.1f, 0.2f, -0.1f, 0.1f, 0.3f, 0.1f, 0xa8885a, 0xb8986a);
            return 1;
        case FIGURE_PROTESTER: look.tunic = 0x7a7a6a; break;
        case FIGURE_CRIMINAL: look.tunic = 0x3a3a3a; look.legs = 0x5a4a3a; break;
        case FIGURE_RIOTER: look.tunic = 0x4a3a3a; look.weapon = 3; break;
        case FIGURE_MARKET_TRADER:
        case FIGURE_MARKET_BUYER:
            look.tunic = 0x4f8a36; look.bundle = f->type == FIGURE_MARKET_BUYER;
            break;
        case FIGURE_PRIEST: look.tunic = 0xeae6dc; look.robe = 1; break;
        case FIGURE_SCHOOL_CHILD: look.tunic = 0xc8b48a; look.scale = 0.7f; break;
        case FIGURE_TEACHER: look.tunic = 0x3b5ba8; look.robe = 1; break;
        case FIGURE_LIBRARIAN: look.tunic = 0x2a3a6a; look.robe = 1; break;
        case FIGURE_BARBER: look.tunic = 0xe0e0e0; break;
        case FIGURE_BATHHOUSE_WORKER: look.tunic = 0x8ac0e0; break;
        case FIGURE_DOCTOR:
        case FIGURE_SURGEON:
            look.tunic = 0xe8e8e0; look.robe = 1;
            break;
        case FIGURE_WORKER: look.tunic = 0x8a7050; look.weapon = 3; break;
        case FIGURE_PATRICIAN: look.tunic = 0xf0ece0; look.robe = 1; look.hat = 0; break;
        case FIGURE_INDIGENOUS_NATIVE: look.tunic = 0xa8804a; look.legs = 0xb07a50; look.head = 0xb07a50; look.weapon = 1; break;
        case FIGURE_MISSIONARY: look.tunic = 0x6a4a2a; look.robe = 1; break;
        case FIGURE_DELIVERY_BOY: look.tunic = 0xa89070; look.scale = 0.75f; look.bundle = 1; break;
        case FIGURE_ENEMY43_SPEAR: case FIGURE_ENEMY51_SPEAR:
            look.tunic = enemy_tunic(f->type); look.weapon = 1; look.shield = 0x8a6a3a;
            break;
        case FIGURE_ENEMY44_SWORD: case FIGURE_ENEMY45_SWORD: case FIGURE_ENEMY49_FAST_SWORD:
        case FIGURE_ENEMY50_SWORD:
            look.tunic = enemy_tunic(f->type); look.weapon = 2; look.shield = 0x6a5a3a; look.hat = 0x7a7a7a;
            break;
        case FIGURE_ENEMY53_AXE:
            look.tunic = enemy_tunic(f->type); look.weapon = 3; look.hat = 0x7a6a5a;
            break;
        case FIGURE_ENEMY46_CAMEL:
            quadruped(out, 0xc8a870, 0xa88850, 0.42f, 0.42f, pose, 1);
            mesh_blob(out, 0, 0.42f * 0.95f, 0, 0.08f, 0.06f, 0.07f, 0xc8a870);
            return 1;
        case FIGURE_ENEMY47_ELEPHANT:
            quadruped(out, 0x8a8a8a, 0x7a7a7a, 0.6f, 0.55f, pose, 0);
            mesh_box(out, 0.38f, 0.1f, -0.03f, 0.44f, 0.4f, 0.03f, 0x8a8a8a, 0x8a8a8a);
            return 1;
        case FIGURE_SHEEP:
            quadruped(out, 0xe8e4d8, 0x5a5048, 0.26f, 0.2f, pose, 0);
            return 1;
        case FIGURE_WOLF:
            quadruped(out, 0x6a6a6a, 0x5a5a5a, 0.3f, 0.2f, pose, 0);
            return 1;
        case FIGURE_ZEBRA:
            quadruped(out, 0xe0e0e0, 0x2a2a2a, 0.34f, 0.28f, pose, 1);
            return 1;
        case FIGURE_TRADE_SHIP:
            boat(out, 0x6a4a2a, 0xe8dcc0, 1.1f, 1);
            return 1;
        case FIGURE_FISHING_BOAT:
            boat(out, 0x7a5a3a, 0xd8ccb0, 0.6f, 1);
            return 1;
        case FIGURE_SHIPWRECK:
            mesh_box(out, -0.3f, -0.05f, -0.1f, 0.2f, 0.06f, 0.1f, 0x4a3a2a, 0x5a4a3a);
            mesh_box(out, -0.05f, 0, -0.01f, -0.02f, 0.35f, 0.01f, WOOD_DARK, WOOD_DARK);
            return 1;
        case FIGURE_FLOTSAM:
            mesh_box(out, -0.08f, -0.02f, -0.05f, 0.08f, 0.03f, 0.05f, WOOD, WOOD);
            return 1;
        case FIGURE_FISH_GULLS:
            for (int i = 0; i < 3; i++) {
                float a = (float) (i * 2.1f + pose);
                mesh_blob(out, 0.15f * cosf(a), 0.4f + 0.05f * i, 0.15f * sinf(a), 0.04f, 0.015f, 0.025f, 0xf0f0f0);
            }
            return 1;
        case FIGURE_CREATURE:
            mesh_blob(out, 0, 0.05f, 0, 0.25f, 0.12f, 0.15f, 0x3a6a5a);
            return 1;
        case FIGURE_EXPLOSION:
            mesh_blob(out, 0, 0.15f, 0, 0.18f, 0.15f, 0.18f, 0xff9a2e);
            return 1;
        case FIGURE_ARROW:
        case FIGURE_JAVELIN:
        case FIGURE_BOLT:
        case FIGURE_SPEAR:
            mesh_box(out, -0.12f, 0.2f, -0.008f, 0.12f, 0.216f, 0.008f, WOOD, WOOD);
            mesh_pyramid(out, 0.12f, -0.012f, 0.14f, 0.012f, 0.2f, 0.016f, IRON);
            return 1;
        case FIGURE_BALLISTA:
            mesh_box(out, -0.15f, 0, -0.12f, 0.15f, 0.12f, 0.12f, WOOD_DARK, WOOD);
            mesh_box(out, -0.05f, 0.12f, -0.2f, 0.05f, 0.18f, 0.2f, WOOD, WOOD);
            return 1;
        default:
            break;
    }
    humanoid(out, &look, pose);
    return 1;
}
