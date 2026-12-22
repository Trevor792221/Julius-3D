// Houses: palaces and vacant lots (the others are in models_huts.c, models_insulae.c and models_villas.c)

#include "core/image_group.h"
#include "graphics/image.h"
#include "map/image.h"

#include "models_internal.h"

#define ROPE 0xc9b88c

// ---------------------------------------------------------------------------------------------
// Small helpers

static const float FNX[4] = { 0, 1, 0, -1 };
static const float FNZ[4] = { -1, 0, 1, 0 };

/** Point on a wall: (x, z) on the wall surface, s along the wall, y up, d out of the wall */
static vec3 fp(int f, float x, float z, float s, float y, float d)
{
    float nx = FNX[f & 3], nz = FNZ[f & 3];
    return v3(x - nz * s + nx * d, y, z + nx * s + nz * d);
}

/** Quad on a wall, d out from its surface */
static void fquad(mesh *m, int f, float x, float z, float s0, float s1, float y0, float y1, float d, color_t c)
{
    mesh_quad_out(m, fp(f, x, z, s0, y0, d), fp(f, x, z, s1, y0, d), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        fp(f, x, z, (s0 + s1) / 2, (y0 + y1) / 2, d - 1), c);
}

/** Thin rope strip from a to b, facing up */
static void rope(mesh *m, vec3 a, vec3 b)
{
    vec3 d = v3_sub(b, a);
    vec3 side = v3_cross(d, v3(0, 1, 0));
    if (v3_dot(side, side) < 1e-8f) {
        return;
    }
    side = v3_scale(v3_normalize(side), 0.0035f);
    vec3 below = v3((a.x + b.x) / 2, (a.y + b.y) / 2 - 1, (a.z + b.z) / 2);
    mesh_quad_out(m, v3_sub(a, side), v3_add(a, side), v3_add(b, side), v3_sub(b, side), below, ROPE);
}

/** Irregular patch of ground (dirt, gravel, grass) slightly above the terrain */
static void ground_patch(mesh *m, float cx, float cz, float rx, float rz, float y, color_t color, unsigned int seed)
{
    const int n = 8;
    vec3 c = v3(cx, y, cz);
    vec3 below = v3(cx, y - 1, cz);
    for (int i = 0; i < n; i++) {
        float a0 = (float) (2 * M_PI * i / n), a1 = (float) (2 * M_PI * (i + 1) / n);
        float f0 = 0.85f + 0.15f * rnd(seed, i), f1 = 0.85f + 0.15f * rnd(seed, (i + 1) % n);
        mesh_tri_out(m, c, v3(cx + cosf(a0) * rx * f0, y, cz + sinf(a0) * rz * f0),
            v3(cx + cosf(a1) * rx * f1, y, cz + sinf(a1) * rz * f1), below, color);
    }
}

/** Upright post */
static void post(mesh *m, float x, float z, float y0, float y1, float r, color_t c)
{
    if (r >= 0.01f) {
        mesh_box_c(m, x, z, r, r, y0, y1, color_scale(c, 0.9f), c);
        return;
    }
    vec3 in = v3(x, (y0 + y1) / 2, z);
    color_t side = color_scale(c, 0.9f);
    static const float CX[4] = { -1, 1, 1, -1 };
    static const float CZ[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        vec3 a0 = v3(x + CX[i] * r, y0, z + CZ[i] * r), b0 = v3(x + CX[j] * r, y0, z + CZ[j] * r);
        mesh_quad_out(m, a0, b0, v3(b0.x, y1, b0.z), v3(a0.x, y1, a0.z), in, side);
    }
}

// ---------------------------------------------------------------------------------------------
// Vacant lot: stakes with a rope, a sign and a few building materials

static void vacant_lot(mesh *m, int size, unsigned int seed)
{
    float a = 0.14f, b = size - 0.14f;
    vec3 corners[4] = { v3(a, 0.1f, a), v3(b, 0.1f, a), v3(b, 0.1f, b), v3(a, 0.1f, b) };
    for (int i = 0; i < 4; i++) {
        post(m, corners[i].x, corners[i].z, 0, 0.12f, 0.012f, WOOD);
        int old = mesh_set_detail(m, 1);
        rope(m, corners[i], corners[(i + 1) & 3]);
        mesh_set_detail(m, old);
    }
    float c = size / 2.0f;
    post(m, c - 0.15f, c + 0.1f, 0, 0.26f, 0.012f, WOOD_DARK);
    mesh_box(m, c - 0.26f, 0.17f, c + 0.09f, c - 0.04f, 0.28f, c + 0.112f, PLASTER, PLASTER);
    int old = mesh_set_detail(m, 1);
    fquad(m, FACE_SOUTH, c - 0.15f, c + 0.112f, -0.08f, 0.08f, 0.21f, 0.24f, 0.002f, RED_CLOTH);
    // stones and planks
    for (int i = 0; i < 3; i++) {
        float x = c + 0.08f + i * 0.08f, z = c - 0.15f + rnd(seed, i) * 0.05f;
        mesh_box_c(m, x, z, 0.035f, 0.025f, 0, 0.04f, STONE, color_scale(STONE, 1.05f));
    }
    mesh_box_c(m, c + 0.16f, c - 0.13f, 0.035f, 0.025f, 0.04f, 0.08f, STONE, color_scale(STONE, 1.05f));
    for (int i = 0; i < 3; i++) {
        float z = c + 0.15f + i * 0.035f;
        mesh_box(m, c + 0.02f, i * 0.004f, z, c + 0.3f, 0.014f + i * 0.004f, z + 0.03f, WOOD, color_scale(WOOD, 1.1f));
    }
    mesh_set_detail(m, old);
    ground_patch(m, c, c, size * 0.42f, size * 0.42f, 0.004f, 0x9a8a6a, seed);
}

// ---------------------------------------------------------------------------------------------
// Shared pieces of the large houses

// ---------------------------------------------------------------------------------------------
// The houses as the game draws them, one model for each of the game's pictures


/** The picture of the game's house group the house shows (0..5), as the map has it */
static int house_picture(const building *b, int level)
{
    static const int GROUP[20] = {
        GROUP_BUILDING_HOUSE_TENT, GROUP_BUILDING_HOUSE_TENT, GROUP_BUILDING_HOUSE_SHACK, GROUP_BUILDING_HOUSE_SHACK,
        GROUP_BUILDING_HOUSE_HOVEL, GROUP_BUILDING_HOUSE_HOVEL, GROUP_BUILDING_HOUSE_CASA, GROUP_BUILDING_HOUSE_CASA,
        GROUP_BUILDING_HOUSE_INSULA_1, GROUP_BUILDING_HOUSE_INSULA_1, GROUP_BUILDING_HOUSE_INSULA_2,
        GROUP_BUILDING_HOUSE_INSULA_2, GROUP_BUILDING_HOUSE_VILLA_1, GROUP_BUILDING_HOUSE_VILLA_1,
        GROUP_BUILDING_HOUSE_VILLA_2, GROUP_BUILDING_HOUSE_VILLA_2, GROUP_BUILDING_HOUSE_PALACE_1,
        GROUP_BUILDING_HOUSE_PALACE_1, GROUP_BUILDING_HOUSE_PALACE_2, GROUP_BUILDING_HOUSE_PALACE_2
    };
    int pic = b->grid_offset > 0 ? map_image_at(b->grid_offset) - image_group(GROUP[level]) : -1;
    if (pic >= 0 && pic <= 5) {
        return pic;
    }
    // no picture on the map (a building being placed): the first of the level's own
    if (level >= HOUSE_LARGE_VILLA) {
        return level & 1;
    }
    if (level >= HOUSE_LARGE_INSULA) {
        return (level & 1) * 2;
    }
    return b->size >= 2 ? 4 + (level & 1) : (level & 1) * 2;
}

// ---------------------------------------------------------------------------------------------
// Insulae as the game draws them: tall ochre houses with red string courses, crowded together





static void house(mesh *m, const building *b)
{
    int size = b->size > 0 ? b->size : 1;
    int level = b->subtype.house_level;
    unsigned int seed = hash((unsigned int) b->id * 7919u + 17u);
    if (b->house_population <= 0 && level == 0) {
        vacant_lot(m, size, seed);
        return;
    }
    if (level >= HOUSE_SMALL_PALACE) {
        models_palace(m, level, house_picture(b, level), seed);
    } else if (level >= HOUSE_SMALL_VILLA) {
        models_villa(m, level, house_picture(b, level), seed);
    } else if (level >= HOUSE_SMALL_INSULA) {
        models_insula(m, level, house_picture(b, level), seed);
    } else {
        models_small_house(m, level, house_picture(b, level), seed);
    }
    (void) size;
}

int models_houses(mesh *out, const building *b)
{
    if (b->type >= BUILDING_HOUSE_SMALL_TENT && b->type <= BUILDING_HOUSE_LUXURY_PALACE) {
        house(out, b);
        return MODEL_FIXED;
    }
    return -1;
}
