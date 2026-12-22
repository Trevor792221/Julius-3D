// Houses: insulae, villas and palaces (the tents, shacks, hovels and casae are in models_huts.c)
//
// Every level should look clearly richer than the one below it: apartment blocks with shops and
// balconies, villas around an atrium and a peristyle, and palaces with porticoes, pools, statues
// and a domed hall.

#include "core/image_group.h"
#include "graphics/image.h"
#include "map/image.h"

#include "models_internal.h"

#define OPENING 0x231c16
#define ROPE 0xc9b88c

// ---------------------------------------------------------------------------------------------
// Small helpers

static const float FNX[4] = { 0, 1, 0, -1 };
static const float FNZ[4] = { -1, 0, 1, 0 };

static int pick(unsigned int seed, int n, int count)
{
    int i = (int) (rnd(seed, n) * count);
    return i >= count ? count - 1 : i;
}

static color_t cloth_color(unsigned int seed, int n)
{
    static const color_t COLORS[] = { 0xa83232, 0x3e6a9a, 0xc99a2e, 0x2f7a5a, 0x8a3f7a, 0xd06a2a };
    return COLORS[pick(seed, n, 6)];
}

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

/** Block sticking out of a wall by d: front, top and ends (and the bottom if asked) */
static void fslab(mesh *m, int f, float x, float z, float s0, float s1, float y0, float y1, float d, color_t side,
    color_t top, int bottom)
{
    vec3 in = fp(f, x, z, (s0 + s1) / 2, (y0 + y1) / 2, d * 0.5f);
    mesh_quad_out(m, fp(f, x, z, s0, y0, d), fp(f, x, z, s1, y0, d), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        in, side);
    mesh_quad_out(m, fp(f, x, z, s0, y1, 0), fp(f, x, z, s1, y1, 0), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        in, top);
    mesh_quad_out(m, fp(f, x, z, s0, y0, 0), fp(f, x, z, s0, y0, d), fp(f, x, z, s0, y1, d), fp(f, x, z, s0, y1, 0),
        in, side);
    mesh_quad_out(m, fp(f, x, z, s1, y0, 0), fp(f, x, z, s1, y0, d), fp(f, x, z, s1, y1, d), fp(f, x, z, s1, y1, 0),
        in, side);
    if (bottom) {
        mesh_quad_out(m, fp(f, x, z, s0, y0, 0), fp(f, x, z, s1, y0, 0), fp(f, x, z, s1, y0, d),
            fp(f, x, z, s0, y0, d), in, color_scale(side, 0.8f));
    }
}

/** Thin ledge on a wall: front and top only */
static void fledge(mesh *m, int f, float x, float z, float s0, float s1, float y0, float y1, float d, color_t c)
{
    vec3 in = fp(f, x, z, (s0 + s1) / 2, (y0 + y1) / 2 - 0.5f, d * 0.5f - 0.5f);
    mesh_quad_out(m, fp(f, x, z, s0, y0, d), fp(f, x, z, s1, y0, d), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        fp(f, x, z, (s0 + s1) / 2, (y0 + y1) / 2, d - 1), color_scale(c, 0.9f));
    mesh_quad_out(m, fp(f, x, z, s0, y1, 0), fp(f, x, z, s1, y1, 0), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        in, c);
}

/** Small window: an opening with a frame only */
static void small_window(mesh *m, int f, float x, float z, float y, float w, float h, color_t frame)
{
    fquad(m, f, x, z, -w / 2, w / 2, y, y + h, 0.008f, OPENING);
    int old = mesh_set_detail(m, 1);
    fquad(m, f, x, z, -w / 2 - 0.01f, w / 2 + 0.01f, y - 0.008f, y + h + 0.01f, 0.004f, frame);
    mesh_set_detail(m, old);
}

/** Door with a frame, a lintel and (if step) a stone step */
static void door_at(mesh *m, int f, float x, float z, float y, float w, float h, color_t frame, color_t door,
    int step)
{
    float hw = w / 2, fw = 0.013f;
    fquad(m, f, x, z, -hw, hw, y, y + h, 0.008f, door);
    int old = mesh_set_detail(m, 1);
    fquad(m, f, x, z, -hw - fw, hw + fw, y, y + h + fw, 0.004f, frame);
    fledge(m, f, x, z, -hw - fw * 1.5f, hw + fw * 1.5f, y + h + fw * 0.4f, y + h + fw * 1.5f, 0.018f, frame);
    // planks
    color_t dark = color_scale(door, 0.75f);
    fquad(m, f, x, z, -0.003f, 0.003f, y + 0.01f, y + h - 0.01f, 0.01f, dark);
    mesh_set_detail(m, old);
    if (step) {
        old = mesh_set_detail(m, 1);
        fslab(m, f, x, z, -hw - fw * 2, hw + fw * 2, 0, y + 0.02f, 0.05f, color_scale(STONE, 0.95f), STONE, 0);
        mesh_set_detail(m, old);
    }
}

/** Smooth low-poly lump (24 triangles) for bushes, sacks, foliage */
static void lump(mesh *m, float cx, float cy, float cz, float rx, float ry, float rz, color_t color)
{
    const int segments = 6, rings = 3;
    for (int r = 0; r < rings; r++) {
        float b0 = (float) (-M_PI / 2 + M_PI * r / rings);
        float b1 = (float) (-M_PI / 2 + M_PI * (r + 1) / rings);
        for (int i = 0; i < segments; i++) {
            float a0 = (float) (2 * M_PI * (i + 0.5 * r) / segments);
            float a1 = (float) (2 * M_PI * (i + 1 + 0.5 * r) / segments);
            float ua[4] = { a0, a1, a1, a0 };
            float ub[4] = { b0, b0, b1, b1 };
            vec3 p[4], n[4];
            for (int k = 0; k < 4; k++) {
                float ex = cosf(ub[k]) * cosf(ua[k]), ey = sinf(ub[k]), ez = cosf(ub[k]) * sinf(ua[k]);
                p[k] = v3(cx + rx * ex, cy + ry * ey, cz + rz * ez);
                n[k] = v3(ex / rx, ey / ry, ez / rz);
            }
            color_t c = r == 0 ? color_scale(color, 0.8f) : color;
            if (r == 0) {
                mesh_tri_smooth(m, p[0], p[2], p[3], n[0], n[2], n[3], c);
            } else if (r == rings - 1) {
                mesh_tri_smooth(m, p[0], p[1], p[2], n[0], n[1], n[2], c);
            } else {
                mesh_quad_smooth(m, p[0], p[1], p[2], p[3], n[0], n[1], n[2], n[3], c);
            }
        }
    }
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

/** Small tree: a tapering trunk and a leafy crown of one or two lumps */
static void little_tree(mesh *m, float x, float z, float y, float h, float r, color_t leaf, unsigned int seed)
{
    float tr[] = { r * 0.16f, r * 0.1f };
    float th[] = { 0, h * 0.6f };
    shape_lathe(m, x, y, z, tr, th, 2, 5, WOOD_DARK, 0);
    lump(m, x, y + h * 0.66f, z, r, h * 0.36f, r, color_vary(leaf, seed, 0.08f));
    int old = mesh_set_detail(m, 1);
    float a = rnd(seed, 1) * 6.28f;
    lump(m, x + cosf(a) * r * 0.45f, y + h * 0.82f, z + sinf(a) * r * 0.45f, r * 0.6f, h * 0.22f, r * 0.6f,
        color_vary(color_scale(leaf, 1.1f), seed + 1, 0.06f));
    mesh_set_detail(m, old);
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

/** Storage jar or amphora standing on the ground */
static void jar(mesh *m, float x, float z, float y, float h, color_t c)
{
    float r[] = { h * 0.17f, h * 0.31f, h * 0.12f, h * 0.15f };
    float hh[] = { 0, h * 0.5f, h * 0.88f, h };
    shape_lathe(m, x, y, z, r, hh, 4, 6, c, 0);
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

/** Leafy potted shrub */
static void potted_plant(mesh *m, float x, float z, float y, float s, color_t leaf, unsigned int seed)
{
    float r[] = { s * 0.3f, s * 0.42f };
    float h[] = { 0, s * 0.45f };
    shape_lathe(m, x, y, z, r, h, 2, 6, CLAY, 0);
    lump(m, x, y + s * 0.75f, z, s * 0.5f, s * 0.4f, s * 0.5f, color_vary(leaf, seed, 0.1f));
}

/** Laundry hanging on a line between two points */
static void laundry(mesh *m, vec3 a, vec3 b, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    rope(m, a, b);
    for (int i = 0; i < 3; i++) {
        float t = 0.22f + i * 0.28f;
        vec3 p = v3_lerp(a, b, t), q = v3_lerp(a, b, t + 0.14f);
        float h = 0.05f + 0.025f * rnd(seed, i);
        color_t c = i == 1 ? 0xe8e2d4 : cloth_color(seed, i + 3);
        vec3 d = v3_sub(q, p);
        vec3 n = v3(-d.z, 0, d.x);
        vec3 mid = v3((p.x + q.x) / 2, p.y - h / 2, (p.z + q.z) / 2);
        mesh_quad_out(m, p, q, v3(q.x, q.y - h, q.z), v3(p.x, p.y - h, p.z), v3_add(mid, n), c);
        mesh_quad_out(m, p, q, v3(q.x, q.y - h, q.z), v3(p.x, p.y - h, p.z), v3_sub(mid, n), color_scale(c, 0.85f));
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// The houses as the game draws them, one model for each of the game's pictures

#define HOUSE_GRASS 0x5f7a2c
#define RUBBLE 0xd2c9b0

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

/** Ring of pale stones round a yard */
static void stone_ring(mesh *m, float cx, float cz, float rx, float rz, int count, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float a = 2 * (float) M_PI * i / count;
        float s = 0.025f + 0.012f * rnd(seed, i);
        lump(m, cx + cosf(a) * rx, s * 0.5f, cz + sinf(a) * rz, s, s * 0.7f, s, color_vary(RUBBLE, seed + i, 0.06f));
    }
    mesh_set_detail(m, old);
}

static void scattered_stones(mesh *m, const float *xz, int count, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float s = 0.03f + 0.02f * rnd(seed, i);
        lump(m, xz[2 * i], s * 0.5f, xz[2 * i + 1], s * 1.2f, s * 0.8f, s, color_vary(RUBBLE, seed + i, 0.08f));
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Insulae as the game draws them: tall ochre houses with red string courses, crowded together

#define INSULA_PLASTER 0xecd08a
#define INSULA_BAND 0xa8503a
#define INSULA_PINK 0xd89a90

/** Ochre plastered block of `storeys` storeys, windows with red arches on the south and east, a tiled roof */
static void ochre_block(mesh *m, float x0, float z0, float x1, float z1, float h, shape_roof_type roof, float rise,
    int storeys, int door_face, unsigned int seed)
{
    color_t wall = color_vary(INSULA_PLASTER, seed, 0.04f);
    color_t band = color_vary(INSULA_BAND, seed + 1, 0.05f);
    mesh_box(m, x0, 0, z0, x1, h, z1, color_scale(wall, 0.96f), wall);
    float sh = h / storeys;
    int old = mesh_set_detail(m, 1);
    for (int k = 1; k < storeys; k++) {
        float y = sh * k;
        mesh_box(m, x0 - 0.007f, y - 0.012f, z0 - 0.007f, x1 + 0.007f, y + 0.008f, z1 + 0.007f, band, band);
    }
    // stains low down
    fquad(m, FACE_SOUTH, (x0 + x1) / 2, z1, -(x1 - x0) / 2, (x1 - x0) / 2, 0, 0.05f, 0.002f, color_scale(wall, 0.82f));
    fquad(m, FACE_EAST, x1, (z0 + z1) / 2, -(z1 - z0) / 2, (z1 - z0) / 2, 0, 0.05f, 0.002f, color_scale(wall, 0.78f));
    mesh_set_detail(m, old);
    for (int face = 1; face <= 2; face++) {
        int f = face == 1 ? FACE_EAST : FACE_SOUTH;
        float len = f == FACE_EAST ? z1 - z0 : x1 - x0;
        int n = (int) (len / 0.2f);
        n = n < 1 ? 1 : n;
        for (int k = 0; k < storeys; k++) {
            for (int i = 0; i < n; i++) {
                if (k == 0 && f == door_face && i == n / 2) {
                    continue;
                }
                if (rnd(seed, k * 13 + i + face * 50) < 0.2f) {
                    continue;
                }
                float t = (i + 0.5f) / n;
                float wx = f == FACE_EAST ? x1 : x0 + len * t, wz = f == FACE_EAST ? z0 + len * t : z1;
                float y = sh * k + sh * 0.38f;
                small_window(m, f, wx, wz, y, 0.04f, 0.075f, wall);
                old = mesh_set_detail(m, 1);
                fquad(m, f, wx, wz, -0.035f, 0.035f, y + 0.09f, y + 0.11f, 0.006f, band);
                mesh_set_detail(m, old);
            }
        }
    }
    if (door_face == FACE_SOUTH) {
        door_at(m, FACE_SOUTH, (x0 + x1) / 2, z1, 0, 0.08f, sh * 0.62f, wall, WOOD_DARK, 0);
    } else if (door_face == FACE_EAST) {
        door_at(m, FACE_EAST, x1, (z0 + z1) / 2, 0, 0.08f, sh * 0.62f, wall, WOOD_DARK, 0);
    }
    if (rise > 0) {
        shape_roof(m, x0, z0, x1, z1, h, rise, roof, 0.04f, color_vary(0xc8643a, seed + 2, 0.04f), wall);
    } else {
        // a flat roof terrace with a parapet
        mesh_flat(m, x0 + 0.02f, z0 + 0.02f, x1 - 0.02f, z1 - 0.02f, h + 0.002f, color_vary(0xd8ccb0, seed + 3, 0.03f));
        shape_low_wall(m, x0, z0, x1, z1, h, 0.06f, 0.025f, wall);
    }
}

/** Row of dark arches with piers along a face, f at (x, z) and centred there */
static void arcade_face(mesh *m, int f, float x, float z, float len, float h, int count, color_t pier)
{
    fquad(m, f, x, z, -len / 2, len / 2, 0, h * 0.86f, 0.004f, OPENING);
    for (int i = 0; i <= count; i++) {
        float s = -len / 2 + len * i / count;
        fslab(m, f, x, z, s - 0.025f, s + 0.025f, 0, h * 0.86f, 0.04f, color_scale(pier, 0.9f), pier, 0);
    }
    fslab(m, f, x, z, -len / 2 - 0.02f, len / 2 + 0.02f, h * 0.8f, h, 0.04f, color_scale(pier, 0.9f), pier, 0);
}

static void pink_paving(mesh *m, float size, unsigned int seed)
{
    color_t pink = color_vary(INSULA_PINK, seed, 0.03f);
    mesh_flat(m, 0.03f, size - 0.18f, size - 0.03f, size - 0.03f, 0.008f, pink);
    mesh_flat(m, size - 0.18f, 0.03f, size - 0.03f, size - 0.18f, 0.008f, pink);
}

// a narrow two-storey house: a low tiled eave all round and a long tiled attic on top
static void rowhouse(mesh *m, float x0, float z0, float x1, float z1, float h, unsigned int seed)
{
    ochre_block(m, x0, z0, x1, z1, h, SHAPE_ROOF_HIP, 0.1f, 3, FACE_SOUTH, seed);
    color_t tile = color_vary(0xc8643a, seed + 3, 0.05f);
    color_t wall = color_vary(INSULA_PLASTER, seed, 0.04f);
    float ax0 = x0 + 0.07f, ax1 = x1 - 0.07f, az0 = z0 + 0.04f, az1 = z1 - 0.22f;
    mesh_box(m, ax0, h, az0, ax1, h + 0.2f, az1, color_scale(wall, 0.95f), wall);
    shape_roof(m, ax0, az0, ax1, az1, h + 0.2f, 0.07f, SHAPE_ROOF_HIP, 0.03f, tile, wall);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, (x0 + x1) / 2 - 0.04f, h + 0.25f, (az0 + az1) / 2 - 0.05f, (x0 + x1) / 2 + 0.04f, h + 0.29f,
        (az0 + az1) / 2 + 0.05f, 0x4a3a2a, 0x4a3a2a);
    mesh_set_detail(m, old);
}

static void insula_house(mesh *m, int level, int pic, unsigned int seed)
{
    color_t paving = color_vary(0xd8cca4, seed + 9, 0.03f);
    if (level <= HOUSE_MEDIUM_INSULA && pic <= 3) {
        mesh_flat(m, 0.02f, 0.02f, 0.98f, 0.98f, 0.004f, color_vary(HOUSE_GRASS, seed, 0.04f));
        mesh_flat(m, 0.08f, 0.08f, 0.92f, 0.92f, 0.006f, paving);
        stone_ring(m, 0.5f, 0.5f, 0.44f, 0.44f, 20, seed);
        switch (pic) {
            case 0: ochre_block(m, 0.2f, 0.2f, 0.75f, 0.72f, 0.62f, SHAPE_ROOF_HIP, 0.22f, 2, FACE_SOUTH, seed); break;
            case 1: ochre_block(m, 0.22f, 0.2f, 0.8f, 0.75f, 0.6f, SHAPE_ROOF_HIP, 0.22f, 2, FACE_EAST, seed); break;
            case 2: ochre_block(m, 0.22f, 0.22f, 0.75f, 0.75f, 0.8f, SHAPE_ROOF_HIP, 0.24f, 2, FACE_SOUTH, seed); break;
            default:
                ochre_block(m, 0.18f, 0.2f, 0.82f, 0.8f, 0.75f, SHAPE_ROOF_GABLE_Z, 0.24f, 2, FACE_SOUTH, seed);
                // the wooden gallery on the upper floor
                mesh_box(m, 0.82f, 0.36f, 0.24f, 0.88f, 0.39f, 0.76f, WOOD, WOOD);
                shape_low_wall(m, 0.82f, 0.24f, 0.88f, 0.76f, 0.39f, 0.06f, 0.012f, WOOD_DARK);
                jar(m, 0.3f, 0.88f, 0, 0.1f, CLAY);
                break;
        }
        return;
    }
    if (level <= HOUSE_MEDIUM_INSULA) {
        mesh_flat(m, 0.02f, 0.02f, 1.98f, 1.98f, 0.004f, color_vary(HOUSE_GRASS, seed, 0.04f));
        mesh_flat(m, 0.06f, 0.06f, 1.94f, 1.94f, 0.006f, paving);
        shape_low_wall(m, 0.05f, 0.05f, 1.95f, 1.95f, 0, 0.04f, 0.03f, 0xe8e0c8);
        if (pic == 4) {
            ochre_block(m, 0.3f, 0.25f, 0.85f, 0.8f, 1.0f, SHAPE_ROOF_HIP, 0.24f, 3, FACE_EAST, seed);
            ochre_block(m, 0.2f, 1.1f, 0.75f, 1.7f, 0.6f, SHAPE_ROOF_HIP, 0.22f, 2, FACE_SOUTH, seed + 1);
            ochre_block(m, 1.1f, 1.15f, 1.7f, 1.75f, 0.72f, SHAPE_ROOF_HIP, 0.22f, 2, FACE_SOUTH, seed + 2);
            ochre_block(m, 1.3f, 0.3f, 1.85f, 0.95f, 0.78f, SHAPE_ROOF_HIP, 0.22f, 2, FACE_EAST, seed + 3);
            laundry(m, v3(0.85f, 0.55f, 0.6f), v3(1.3f, 0.5f, 0.6f), seed);
        } else {
            mesh_box(m, 0.1f, 0, 1.05f, 0.9f, 0.32f, 1.9f, color_vary(0xa8a080, seed + 4, 0.04f), color_vary(0xb8b090, seed + 4, 0.04f));
            fquad(m, FACE_SOUTH, 0.5f, 1.9f, -0.08f, 0.08f, 0, 0.22f, 0.004f, OPENING);
            ochre_block(m, 0.2f, 0.3f, 0.8f, 0.95f, 0.95f, SHAPE_ROOF_GABLE_Z, 0.26f, 3, FACE_EAST, seed);
            ochre_block(m, 0.85f, 0.15f, 1.45f, 0.8f, 0.9f, SHAPE_ROOF_HIP, 0.24f, 3, FACE_SOUTH, seed + 1);
            ochre_block(m, 1.4f, 0.85f, 1.9f, 1.45f, 0.75f, SHAPE_ROOF_HIP, 0.22f, 2, FACE_EAST, seed + 2);
            ochre_block(m, 0.95f, 1.15f, 1.6f, 1.8f, 0.72f, SHAPE_ROOF_HIP, 0.22f, 2, FACE_SOUTH, seed + 3);
        }
        return;
    }
    // large and grand insulae: 2x2
    mesh_flat(m, 0.02f, 0.02f, 1.98f, 1.98f, 0.004f, paving);
    pink_paving(m, 2, seed);
    if (level == HOUSE_LARGE_INSULA && pic == 0) {
        ochre_block(m, 0.75f, 0.25f, 1.3f, 0.9f, 1.1f, SHAPE_ROOF_HIP, 0.28f, 3, 0, seed + 1);
        ochre_block(m, 0.3f, 1.1f, 0.8f, 1.75f, 0.85f, SHAPE_ROOF_HIP, 0.26f, 2, FACE_SOUTH, seed);
        ochre_block(m, 1.2f, 0.08f, 1.85f, 1.5f, 0.88f, SHAPE_ROOF_GABLE_Z, 0.26f, 3, FACE_SOUTH, seed + 2);
        // the balcony with its pink railing on the east side
        mesh_box(m, 1.85f, 0.56f, 0.4f, 1.95f, 0.59f, 0.95f, INSULA_PINK, INSULA_PINK);
        shape_low_wall(m, 1.85f, 0.4f, 1.95f, 0.95f, 0.59f, 0.08f, 0.015f, color_vary(INSULA_PINK, seed, 0.05f));
        potted_plant(m, 1.9f, 0.6f, 0.59f, 0.08f, LEAF, seed);
        shape_stairs(m, 0.85f, 1.45f, 1.2f, 1.9f, 0, 0.3f, FACE_SOUTH, 5, color_vary(0xe0d8c0, seed + 5, 0.03f));
        potted_plant(m, 1.0f, 1.05f, 0, 0.14f, LEAF, seed + 1);
    } else if (level == HOUSE_LARGE_INSULA) {
        // three narrow row houses with alleys and steps between them
        rowhouse(m, 0.12f, 0.25f, 0.66f, 1.3f, 1.06f, seed);
        rowhouse(m, 0.76f, 0.2f, 1.2f, 1.45f, 1.02f, seed + 1);
        rowhouse(m, 1.3f, 0.12f, 1.9f, 1.72f, 1.0f, seed + 2);
        shape_stairs(m, 0.66f, 1.3f, 0.76f, 1.62f, 0, 0.16f, FACE_SOUTH, 3, color_vary(0xe0d8c0, seed + 5, 0.03f));
        shape_stairs(m, 1.18f, 1.42f, 1.3f, 1.75f, 0, 0.16f, FACE_SOUTH, 3, color_vary(0xe0d8c0, seed + 6, 0.03f));
        static const float RUBBLE_XZ[] = { 0.3f, 1.45f, 0.55f, 1.5f, 0.95f, 1.6f, 1.15f, 1.55f, 1.55f, 1.72f, 1.75f, 1.7f };
        scattered_stones(m, RUBBLE_XZ, 6, seed + 7);
        potted_plant(m, 1.25f, 1.7f, 0, 0.12f, LEAF, seed);
        potted_plant(m, 0.6f, 1.6f, 0, 0.1f, LEAF, seed + 1);
    } else if (pic == 2) {
        ochre_block(m, 0.25f, 0.45f, 0.85f, 1.45f, 1.05f, SHAPE_ROOF_HIP, 0.28f, 3, 0, seed);
        ochre_block(m, 0.95f, 0.15f, 1.65f, 0.75f, 1.08f, SHAPE_ROOF_HIP, 0.28f, 3, 0, seed + 1);
        ochre_block(m, 0.85f, 0.75f, 1.7f, 1.45f, 0.74f, SHAPE_ROOF_HIP, 0.14f, 2, 0, seed + 2);
        // roof terrace with a tree between the tall houses
        mesh_box(m, 0.85f, 0, 0.3f, 0.98f, 0.86f, 0.75f, color_vary(INSULA_PLASTER, seed, 0.04f), color_vary(0xd8ccb0, seed, 0.03f));
        shape_low_wall(m, 0.6f, 0.75f, 0.98f, 0.85f, 0.86f, 0.07f, 0.015f, INSULA_PINK);
        little_tree(m, 0.92f, 0.5f, 0.86f, 0.3f, 0.12f, LEAF, seed);
        // the loggia along the front and the outside stair
        mesh_box(m, 0.85f, 0, 1.45f, 1.85f, 0.42f, 1.88f, color_vary(INSULA_PLASTER, seed + 3, 0.04f), color_vary(INSULA_PLASTER, seed + 3, 0.04f));
        arcade_face(m, FACE_SOUTH, 1.35f, 1.88f, 0.96f, 0.42f, 5, color_vary(INSULA_PLASTER, seed + 3, 0.04f));
        shape_roof(m, 0.85f, 1.45f, 1.85f, 1.92f, 0.42f, 0.12f, SHAPE_ROOF_HIP, 0.03f, color_vary(0xc8643a, seed + 4, 0.04f), INSULA_PLASTER);
        shape_stairs(m, 0.3f, 1.45f, 0.6f, 1.92f, 0, 0.5f, FACE_SOUTH, 7, color_vary(0xe0d8c0, seed + 5, 0.03f));
    } else {
        color_t tile = color_vary(0xc8643a, seed + 3, 0.04f);
        // the L-shaped hall round the back and east, with a small roof over the atrium inside it
        ochre_block(m, 0.5f, 0.05f, 1.75f, 0.55f, 1.2f, SHAPE_ROOF_HIP, 0.22f, 3, 0, seed);
        ochre_block(m, 1.15f, 0.05f, 1.75f, 1.62f, 1.0f, SHAPE_ROOF_FLAT, 0, 3, FACE_EAST, seed + 1);
        mesh_box(m, 1.15f, 1.0f, 0.55f, 1.75f, 1.2f, 1.05f, color_vary(INSULA_PLASTER, seed + 1, 0.04f), INSULA_PLASTER);
        shape_roof(m, 1.15f, 0.05f, 1.75f, 1.05f, 1.2f, 0.22f, SHAPE_ROOF_HIP, 0.04f, tile, INSULA_PLASTER);
        mesh_box(m, 0.62f, 0.9f, 0.55f, 1.15f, 1.02f, 1.02f, INSULA_PLASTER, INSULA_PLASTER);
        shape_roof(m, 0.62f, 0.55f, 1.15f, 1.02f, 1.02f, 0.2f, SHAPE_ROOF_HIP, 0.03f, tile, INSULA_PLASTER);
        mesh_flat(m, 0.82f, 0.96f, 0.95f, 1.06f, 1.08f, OPENING);
        // the arcaded wing: a pink-arched portico below, a loggia above and a roof garden on top
        color_t wall = color_vary(INSULA_PLASTER, seed + 4, 0.04f);
        color_t pier = color_vary(0xe8d8b0, seed + 4, 0.03f);
        color_t pink = color_vary(0xb8706a, seed + 4, 0.05f);
        mesh_box(m, 0.05f, 0, 0.55f, 1.15f, 1.0f, 1.42f, wall, color_vary(0xd8ccb0, seed + 4, 0.03f));
        mesh_box(m, 0.05f, 0, 1.42f, 1.15f, 0.004f, 1.75f, pink, pink);
        fquad(m, FACE_SOUTH, 0.6f, 1.42f, -0.55f, 0.55f, 0, 0.92f, 0.004f, OPENING);
        for (int i = 0; i < 4; i++) {
            float x = 0.09f + 0.32f * i;
            mesh_box(m, x - 0.035f, 0, 1.66f, x + 0.035f, 0.5f, 1.73f, color_scale(pier, 0.85f), pier);
        }
        mesh_box(m, 0.05f, 0.5f, 1.42f, 1.15f, 0.6f, 1.75f, color_scale(pink, 0.9f), pink);
        for (int i = 0; i < 8; i++) {
            float x = 0.08f + 0.14f * i;
            mesh_cylinder(m, x, 1.68f, 0.022f, 0.6f, 0.94f, 6, pier, pier);
        }
        mesh_box(m, 0.05f, 0.94f, 1.42f, 1.15f, 1.0f, 1.75f, color_scale(wall, 0.92f), wall);
        shape_low_wall(m, 0.05f, 0.55f, 1.15f, 1.75f, 1.0f, 0.07f, 0.025f, wall);
        mesh_flat(m, 0.1f, 0.6f, 0.6f, 1.7f, 1.003f, color_vary(0xe8e0cc, seed + 6, 0.03f));
        little_tree(m, 0.3f, 0.8f, 1.0f, 0.3f, 0.14f, LEAF, seed);
        little_tree(m, 0.55f, 1.15f, 1.0f, 0.26f, 0.13f, LEAF, seed + 1);
        potted_plant(m, 0.25f, 1.5f, 1.0f, 0.1f, LEAF, seed + 2);
        // rocks heaped against the east wall
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 14; i++) {
            float z = 0.62f + 0.09f * i, r = 0.06f + 0.035f * rnd(seed, i);
            float tall = 1.6f - 0.06f * i;
            lump(m, 1.8f + 0.1f * rnd(seed, i + 20), r * 0.5f, z, r * 1.2f, r * tall, r, color_vary(0xb8a888, seed + i, 0.1f));
        }
        mesh_set_detail(m, old);
    }
}

#define VILLA_WALL 0xf0e8d8
#define VILLA_RED 0xb04a3a
#define VILLA_TILE 0xc8643a
#define VILLA_PINK 0xd89a90
#define VILLA_BLUE 0x3c5a9a

/** White villa wing with a red skirting and a tiled roof */
static void vwing(mesh *m, float x0, float z0, float x1, float z1, float h, shape_roof_type roof, float rise,
    unsigned int seed)
{
    color_t wall = color_vary(VILLA_WALL, seed, 0.025f);
    mesh_box(m, x0, 0, z0, x1, h, z1, color_scale(wall, 0.95f), wall);
    int old = mesh_set_detail(m, 1);
    color_t red = color_vary(VILLA_RED, seed + 1, 0.04f);
    fquad(m, FACE_SOUTH, (x0 + x1) / 2, z1, -(x1 - x0) / 2, (x1 - x0) / 2, 0, 0.06f, 0.003f, red);
    fquad(m, FACE_EAST, x1, (z0 + z1) / 2, -(z1 - z0) / 2, (z1 - z0) / 2, 0, 0.06f, 0.003f, red);
    mesh_set_detail(m, old);
    if (rise > 0) {
        shape_roof(m, x0, z0, x1, z1, h, rise, roof, 0.04f, color_vary(VILLA_TILE, seed + 2, 0.04f), wall);
    } else {
        mesh_flat(m, x0 + 0.02f, z0 + 0.02f, x1 - 0.02f, z1 - 0.02f, h + 0.002f, color_vary(0xe0d6c0, seed, 0.03f));
        shape_low_wall(m, x0, z0, x1, z1, h, 0.05f, 0.025f, wall);
    }
}

/** Columns along a line, white with red feet */
static void vcolumns(mesh *m, float x0, float z0, float x1, float z1, int count, float h, unsigned int seed)
{
    color_t white = color_vary(0xf4eee2, seed, 0.02f);
    color_t red = color_vary(VILLA_RED, seed + 1, 0.04f);
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0.5f;
        float x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t;
        mesh_box(m, x - 0.035f, 0, z - 0.035f, x + 0.035f, 0.09f, z + 0.035f, color_scale(red, 0.9f), red);
        mesh_cylinder(m, x, z, 0.026f, 0.09f, h, 6, white, white);
    }
}

/** Garden bed with clipped shrubs and a few flowers */
static void vgarden(mesh *m, float x0, float z0, float x1, float z1, int shrubs, unsigned int seed)
{
    mesh_flat(m, x0, z0, x1, z1, 0.01f, color_vary(0x4e6e30, seed, 0.05f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < shrubs; i++) {
        float x = x0 + 0.06f + (x1 - x0 - 0.12f) * rnd(seed, i * 2);
        float z = z0 + 0.06f + (z1 - z0 - 0.12f) * rnd(seed, i * 2 + 1);
        float r = 0.05f + 0.04f * rnd(seed, i + 40);
        lump(m, x, r * 0.8f, z, r, r * 0.9f, r, color_vary(i & 1 ? LEAF : LEAF_DARK, seed + i, 0.08f));
        if (rnd(seed, i + 60) < 0.4f) {
            lump(m, x + r * 0.5f, r * 1.5f, z + r * 0.4f, 0.018f, 0.018f, 0.018f, i & 2 ? FLOWER_RED : FLOWER_YELLOW);
        }
    }
    mesh_set_detail(m, old);
}

/** Walled garden: white walls with a pink coping, pilasters outside and greenery within */
static void walled_garden(mesh *m, float x0, float z0, float x1, float z1, float h, int pilasters, unsigned int seed)
{
    color_t wall = color_vary(VILLA_WALL, seed, 0.025f);
    shape_low_wall(m, x0, z0, x1, z1, 0, h, 0.05f, wall);
    shape_low_wall(m, x0 - 0.01f, z0 - 0.01f, x1 + 0.01f, z1 + 0.01f, h, 0.025f, 0.07f, color_vary(VILLA_PINK, seed, 0.04f));
    vgarden(m, x0 + 0.05f, z0 + 0.05f, x1 - 0.05f, z1 - 0.05f, 9, seed + 3);
    if (pilasters) {
        int old = mesh_set_detail(m, 1);
        color_t p = color_scale(wall, 0.9f);
        for (float s = x0 + 0.08f; s < x1 - 0.04f; s += 0.12f) {
            fslab(m, FACE_SOUTH, s, z1, -0.015f, 0.015f, 0, h, 0.015f, p, wall, 0);
        }
        for (float s = z0 + 0.08f; s < z1 - 0.04f; s += 0.12f) {
            fslab(m, FACE_EAST, x1, s, -0.015f, 0.015f, 0, h, 0.015f, p, wall, 0);
        }
        mesh_set_detail(m, old);
    }
}

/** Blue key pattern painted along a wall face */
static void meander(mesh *m, int f, float x, float z, float len, float y, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    color_t blue = color_vary(VILLA_BLUE, seed, 0.05f);
    fquad(m, f, x, z, -len / 2, len / 2, y, y + 0.012f, 0.004f, blue);
    for (float s = -len / 2 + 0.03f; s < len / 2 - 0.02f; s += 0.07f) {
        fquad(m, f, x, z, s, s + 0.012f, y - 0.05f, y, 0.004f, blue);
        fquad(m, f, x, z, s, s + 0.035f, y - 0.05f, y - 0.038f, 0.004f, blue);
    }
    mesh_set_detail(m, old);
}

static void villa_house(mesh *m, int level, int pic, unsigned int seed)
{
    color_t sand = color_vary(0xdcd0a8, seed + 9, 0.03f);
    color_t pink = color_vary(VILLA_PINK, seed + 8, 0.03f);
    color_t wall = color_vary(VILLA_WALL, seed, 0.025f);
    mesh_flat(m, 0.02f, 0.02f, 1.98f, 1.98f, 0.004f, sand);
    if (level == HOUSE_SMALL_VILLA && pic == 0) {
        mesh_flat(m, 0.05f, 1.4f, 1.25f, 1.9f, 0.008f, pink);
        mesh_flat(m, 1.2f, 1.1f, 1.95f, 1.35f, 0.008f, pink);
        // two parallel wings with their gable ends to the street
        vwing(m, 0.05f, 0.1f, 0.6f, 1.75f, 0.42f, SHAPE_ROOF_GABLE_Z, 0.28f, seed);
        vwing(m, 0.6f, 0.05f, 1.2f, 1.25f, 0.45f, SHAPE_ROOF_GABLE_Z, 0.3f, seed + 1);
        small_window(m, FACE_SOUTH, 0.33f, 1.75f, 0.18f, 0.08f, 0.08f, VILLA_RED);
        // the red-arched niche with a shrub, and the front door
        fquad(m, FACE_SOUTH, 0.82f, 1.25f, -0.13f, 0.13f, 0.02f, 0.34f, 0.004f, color_vary(VILLA_RED, seed, 0.04f));
        fquad(m, FACE_SOUTH, 0.82f, 1.25f, -0.1f, 0.1f, 0.02f, 0.3f, 0.007f, OPENING);
        potted_plant(m, 0.82f, 1.34f, 0, 0.12f, LEAF, seed);
        door_at(m, FACE_SOUTH, 1.06f, 1.25f, 0, 0.12f, 0.28f, wall, WOOD_DARK, 1);
        walled_garden(m, 1.2f, 0.15f, 1.8f, 1.1f, 0.42f, 1, seed + 2);
    } else if (level == HOUSE_SMALL_VILLA) {
        mesh_flat(m, 0.05f, 1.6f, 1.1f, 1.95f, 0.008f, pink);
        mesh_flat(m, 1.45f, 1.3f, 1.95f, 1.55f, 0.008f, pink);
        // the long colonnaded wing along the street and the hall behind it
        vwing(m, 0.05f, 0.15f, 0.95f, 1.15f, 0.45f, SHAPE_ROOF_GABLE_X, 0.28f, seed);
        vwing(m, 0.05f, 1.15f, 1.05f, 1.55f, 0.45f, SHAPE_ROOF_FLAT, 0, seed + 1);
        shape_roof(m, 0.05f, 1.15f, 1.05f, 1.85f, 0.45f, 0.22f, SHAPE_ROOF_GABLE_X, 0.04f,
            color_vary(VILLA_TILE, seed + 3, 0.04f), wall);
        fquad(m, FACE_SOUTH, 0.55f, 1.55f, -0.48f, 0.48f, 0.08f, 0.38f, 0.004f, color_scale(wall, 0.8f));
        for (int i = 0; i < 5; i++) {
            door_at(m, FACE_SOUTH, 0.17f + 0.19f * i, 1.55f, 0.05f, 0.08f, 0.26f, wall, OPENING, 0);
        }
        vcolumns(m, 0.08f, 1.82f, 1.02f, 1.82f, 6, 0.45f, seed);
        door_at(m, FACE_EAST, 1.05f, 1.35f, 0, 0.12f, 0.28f, wall, WOOD_DARK, 1);
        // back wing round the garden court, and the low east wing with its blue-trimmed porch
        vwing(m, 0.95f, 0.05f, 1.5f, 0.45f, 0.45f, SHAPE_ROOF_GABLE_X, 0.22f, seed + 4);
        for (int i = 0; i < 3; i++) {
            door_at(m, FACE_SOUTH, 1.05f + 0.17f * i, 0.45f, 0, 0.07f, 0.25f, wall, OPENING, 0);
        }
        vwing(m, 1.5f, 0.3f, 1.95f, 1.25f, 0.32f, SHAPE_ROOF_HIP, 0.12f, seed + 5);
        int old = mesh_set_detail(m, 1);
        fquad(m, FACE_WEST, 1.5f, 0.78f, -0.47f, 0.47f, 0.27f, 0.3f, 0.004f, color_vary(VILLA_BLUE, seed, 0.05f));
        fquad(m, FACE_SOUTH, 1.72f, 1.25f, -0.22f, 0.22f, 0.27f, 0.3f, 0.004f, color_vary(VILLA_BLUE, seed, 0.05f));
        mesh_set_detail(m, old);
        vgarden(m, 1.0f, 0.5f, 1.45f, 1.3f, 8, seed + 6);
        little_tree(m, 1.22f, 1.05f, 0, 0.42f, 0.16f, LEAF, seed);
        little_tree(m, 1.25f, 0.65f, 0, 0.3f, 0.12f, LEAF, seed + 1);
        shape_pool(m, 1.5f, 1.55f, 1.75f, 1.8f, 0, 0.04f, wall, WATER);
        potted_plant(m, 1.3f, 1.7f, 0, 0.12f, LEAF, seed + 2);
    } else if (pic == 2) {
        // pink paving round the plot
        mesh_flat(m, 0.03f, 1.75f, 1.97f, 1.97f, 0.008f, pink);
        mesh_flat(m, 1.75f, 0.03f, 1.97f, 1.75f, 0.008f, pink);
        // main hall with a raised atrium behind and a wing to the east
        vwing(m, 0.6f, 0.05f, 1.3f, 0.55f, 0.62f, SHAPE_ROOF_HIP, 0.14f, seed + 3);
        mesh_flat(m, 0.85f, 0.22f, 1.05f, 0.38f, 0.75f, OPENING);
        vwing(m, 0.3f, 0.45f, 1.05f, 0.95f, 0.48f, SHAPE_ROOF_GABLE_X, 0.26f, seed);
        vwing(m, 1.05f, 0.1f, 1.65f, 1.6f, 0.44f, SHAPE_ROOF_HIP, 0.22f, seed + 1);
        door_at(m, FACE_SOUTH, 1.35f, 1.6f, 0, 0.13f, 0.3f, wall, WOOD_DARK, 1);
        small_window(m, FACE_EAST, 1.65f, 0.6f, 0.22f, 0.06f, 0.09f, VILLA_RED);
        small_window(m, FACE_EAST, 1.65f, 1.15f, 0.22f, 0.06f, 0.09f, VILLA_RED);
        // the walled front garden with a blue key pattern and a red niche
        shape_low_wall(m, 0.15f, 0.95f, 1.05f, 1.72f, 0, 0.36f, 0.05f, wall);
        meander(m, FACE_SOUTH, 0.6f, 1.745f, 0.86f, 0.27f, seed);
        meander(m, FACE_WEST, 0.125f, 1.33f, 0.72f, 0.27f, seed);
        mesh_box(m, 0.22f, 0, 1.0f, 0.98f, 0.18f, 1.12f, color_vary(LEAF_DARK, seed, 0.05f), color_vary(LEAF, seed, 0.05f));
        mesh_flat(m, 0.2f, 1.12f, 1.0f, 1.67f, 0.01f, color_vary(0xe8e0cc, seed + 4, 0.03f));
        fquad(m, FACE_SOUTH, 0.75f, 0.95f, -0.1f, 0.1f, 0.18f, 0.42f, 0.004f, color_vary(VILLA_PINK, seed, 0.05f));
        potted_plant(m, 0.4f, 1.5f, 0, 0.1f, LEAF, seed + 1);
        potted_plant(m, 0.85f, 1.55f, 0, 0.1f, LEAF, seed + 2);
    } else {
        mesh_flat(m, 0.95f, 1.45f, 1.5f, 1.97f, 0.008f, pink);
        mesh_flat(m, 0.03f, 1.85f, 1.0f, 1.97f, 0.008f, pink);
        // the two-storey hall at the back, with a long portico along the street
        vwing(m, 0.15f, 0.1f, 1.0f, 1.05f, 0.72f, SHAPE_ROOF_HIP, 0.16f, seed);
        mesh_flat(m, 0.35f, 0.3f, 0.8f, 0.8f, 0.885f, color_vary(VILLA_TILE, seed + 7, 0.05f));
        shape_low_wall(m, 0.33f, 0.28f, 0.82f, 0.82f, 0.86f, 0.03f, 0.025f, wall);
        for (int i = 0; i < 3; i++) {
            small_window(m, FACE_SOUTH, 0.35f + 0.25f * i, 1.05f, 0.5f, 0.06f, 0.1f, VILLA_RED);
        }
        vwing(m, 0.05f, 1.05f, 1.05f, 1.5f, 0.38f, SHAPE_ROOF_FLAT, 0, seed + 1);
        shape_roof(m, 0.0f, 1.05f, 1.1f, 1.85f, 0.4f, 0.2f, SHAPE_ROOF_GABLE_X, 0.04f, color_vary(VILLA_TILE, seed + 2, 0.04f), wall);
        vcolumns(m, 0.06f, 1.8f, 1.04f, 1.8f, 5, 0.4f, seed);
        vcolumns(m, 0.06f, 1.5f, 0.06f, 1.65f, 2, 0.4f, seed + 1);
        door_at(m, FACE_SOUTH, 0.55f, 1.5f, 0, 0.12f, 0.27f, wall, WOOD_DARK, 0);
        // east wing round the entrance court
        vwing(m, 1.15f, 0.9f, 1.92f, 1.6f, 0.4f, SHAPE_ROOF_GABLE_X, 0.16f, seed + 3);
        door_at(m, FACE_WEST, 1.15f, 1.35f, 0, 0.12f, 0.28f, wall, WOOD_DARK, 0);
        small_window(m, FACE_EAST, 1.92f, 1.25f, 0.2f, 0.06f, 0.09f, VILLA_RED);
        potted_plant(m, 1.05f, 1.6f, 0, 0.13f, LEAF, seed + 2);
        // the walled garden behind, with pots on the corners
        shape_low_wall(m, 1.0f, 0.05f, 1.92f, 0.9f, 0, 0.6f, 0.05f, wall);
        shape_low_wall(m, 0.99f, 0.04f, 1.93f, 0.91f, 0.6f, 0.02f, 0.07f, color_vary(0xf8f4ea, seed, 0.02f));
        vgarden(m, 1.05f, 0.1f, 1.87f, 0.85f, 10, seed + 4);
        little_tree(m, 1.3f, 0.35f, 0, 0.55f, 0.2f, LEAF, seed + 5);
        potted_plant(m, 1.02f, 0.07f, 0.62f, 0.12f, LEAF, seed + 6);
        potted_plant(m, 1.9f, 0.5f, 0.62f, 0.12f, LEAF, seed + 7);
    }
}


static void large_villa_house(mesh *m, int pic, unsigned int seed)
{
    color_t sand = color_vary(0xdcd0a8, seed + 9, 0.03f);
    color_t pink = color_vary(VILLA_PINK, seed + 8, 0.03f);
    color_t wall = color_vary(VILLA_WALL, seed, 0.025f);
    mesh_flat(m, 0.02f, 0.02f, 2.98f, 2.98f, 0.004f, sand);
    if (pic == 0) {
        mesh_flat(m, 0.2f, 2.65f, 2.45f, 2.95f, 0.008f, pink);
        // wings round a garden court, a colonnade along the street
        vwing(m, 0.1f, 0.1f, 0.6f, 1.95f, 0.42f, SHAPE_ROOF_GABLE_Z, 0.20f, seed);
        vwing(m, 0.6f, 0.05f, 2.6f, 0.5f, 0.42f, SHAPE_ROOF_GABLE_X, 0.20f, seed + 1);
        vwing(m, 0.1f, 1.95f, 2.2f, 2.35f, 0.42f, SHAPE_ROOF_FLAT, 0, seed + 2);
        shape_roof(m, 0.1f, 1.95f, 2.2f, 2.65f, 0.42f, 0.22f, SHAPE_ROOF_HIP, 0.03f, color_vary(VILLA_TILE, seed + 3, 0.04f), wall);
        fquad(m, FACE_SOUTH, 1.15f, 2.35f, -1.0f, 1.0f, 0.07f, 0.36f, 0.004f, color_scale(wall, 0.82f));
        for (int i = 0; i < 6; i++) {
            door_at(m, FACE_SOUTH, 0.35f + 0.3f * i, 2.35f, 0.05f, 0.1f, 0.26f, wall, OPENING, 0);
        }
        vcolumns(m, 0.15f, 2.62f, 2.15f, 2.62f, 8, 0.42f, seed);
        vwing(m, 1.15f, 0.5f, 1.55f, 1.95f, 0.42f, SHAPE_ROOF_GABLE_Z, 0.17f, seed + 4);
        vwing(m, 1.55f, 0.5f, 2.6f, 1.6f, 0.44f, SHAPE_ROOF_HIP, 0.11f, seed + 5);
        vwing(m, 2.2f, 1.6f, 2.7f, 2.45f, 0.4f, SHAPE_ROOF_HIP, 0.15f, seed + 6);
        arcade_face(m, FACE_EAST, 2.7f, 2.0f, 0.5f, 0.34f, 2, wall);
        // the court: garden beds, a pool and an arched niche
        vgarden(m, 0.65f, 0.95f, 1.1f, 1.9f, 8, seed + 7);
        shape_pool(m, 0.68f, 0.55f, 1.08f, 0.85f, 0, 0.04f, wall, WATER);
        fquad(m, FACE_SOUTH, 0.88f, 0.5f, -0.11f, 0.11f, 0.03f, 0.36f, 0.004f, color_vary(VILLA_RED, seed, 0.04f));
        fquad(m, FACE_SOUTH, 0.88f, 0.5f, -0.08f, 0.08f, 0.03f, 0.32f, 0.007f, OPENING);
        little_tree(m, 0.85f, 1.3f, 0, 0.36f, 0.15f, LEAF, seed);
        little_tree(m, 2.8f, 0.75f, 0, 0.45f, 0.18f, LEAF, seed + 1);
        little_tree(m, 2.5f, 2.6f, 0, 0.42f, 0.17f, LEAF, seed + 2);
        shape_low_wall(m, 2.2f, 2.75f, 2.45f, 2.95f, 0, 0.06f, 0.03f, wall);
    } else {
        mesh_flat(m, 0.45f, 2.55f, 2.45f, 2.97f, 0.008f, pink);
        // the portico of red columns along the street
        vwing(m, 0.15f, 1.9f, 2.3f, 2.3f, 0.44f, SHAPE_ROOF_FLAT, 0, seed);
        shape_roof(m, 0.15f, 1.9f, 2.3f, 2.58f, 0.44f, 0.22f, SHAPE_ROOF_HIP, 0.03f, color_vary(VILLA_TILE, seed + 3, 0.04f), wall);
        fquad(m, FACE_SOUTH, 1.45f, 2.3f, -0.75f, 0.75f, 0.05f, 0.38f, 0.004f, OPENING);
        for (int i = 0; i < 6; i++) {
            float x = 0.75f + 0.28f * i;
            color_t red = color_vary(0x9a3a2a, seed + i, 0.04f);
            mesh_box(m, x - 0.04f, 0, 2.5f, x + 0.04f, 0.44f, 2.58f, color_scale(red, 0.85f), red);
        }
        meander(m, FACE_SOUTH, 1.3f, 2.97f, 1.6f, 0.06f, seed);
        // wings and gables round the central garden
        vwing(m, 0.1f, 0.3f, 0.7f, 1.9f, 0.44f, SHAPE_ROOF_GABLE_Z, 0.21f, seed + 1);
        vwing(m, 0.7f, 0.05f, 1.9f, 0.6f, 0.46f, SHAPE_ROOF_GABLE_X, 0.18f, seed + 2);
        vwing(m, 0.95f, 0.6f, 1.45f, 1.0f, 0.5f, SHAPE_ROOF_GABLE_Z, 0.15f, seed + 4);
        vgarden(m, 0.75f, 1.05f, 1.85f, 1.85f, 12, seed + 5);
        little_tree(m, 0.95f, 1.2f, 0, 0.4f, 0.16f, LEAF, seed);
        little_tree(m, 1.6f, 1.55f, 0, 0.34f, 0.14f, LEAF, seed + 1);
        shape_pool(m, 1.2f, 1.3f, 1.5f, 1.6f, 0, 0.04f, wall, WATER);
        vcolumns(m, 0.78f, 1.85f, 1.85f, 1.85f, 6, 0.4f, seed + 2);
        // the long east hall and its walled garden
        vwing(m, 1.9f, 0.4f, 2.5f, 2.3f, 0.46f, SHAPE_ROOF_HIP, 0.21f, seed + 6);
        walled_garden(m, 2.5f, 0.3f, 2.95f, 2.05f, 0.32f, 0, seed + 7);
        little_tree(m, 2.72f, 0.7f, 0, 0.42f, 0.17f, LEAF, seed + 3);
        little_tree(m, 2.7f, 1.5f, 0, 0.36f, 0.15f, LEAF, seed + 4);
    }
}


/** Round pavilion with columns and a conical tiled roof */
static void tholos(mesh *m, float cx, float cz, float r, float h, int cols, unsigned int seed)
{
    color_t white = color_vary(0xf4eee2, seed, 0.02f);
    mesh_cylinder(m, cx, cz, r + 0.03f, 0, 0.05f, 12, color_scale(white, 0.9f), white);
    mesh_cylinder(m, cx, cz, r * 0.6f, 0.05f, h, 10, color_scale(white, 0.85f), white);
    for (int i = 0; i < cols; i++) {
        float a = 6.2831853f * i / cols;
        mesh_cylinder(m, cx + r * cosf(a), cz + r * sinf(a), 0.022f, 0.05f, h, 6, white, white);
    }
    mesh_cylinder(m, cx, cz, r + 0.03f, h, h + 0.04f, 12, white, white);
    mesh_cone(m, cx, cz, r + 0.06f, h + 0.04f, h + 0.04f + r * 0.7f, 12, color_vary(VILLA_TILE, seed + 1, 0.04f));
}

/** Two-storey palace wing: red skirting, an arched upper storey and windows below */
static void pwing(mesh *m, float x0, float z0, float x1, float z1, float h, shape_roof_type roof, float rise,
    int arcade_faces, unsigned int seed)
{
    vwing(m, x0, z0, x1, z1, h, roof, rise, seed);
    color_t wall = color_vary(VILLA_WALL, seed, 0.025f);
    int old = mesh_set_detail(m, 1);
    color_t red = color_vary(VILLA_RED, seed + 1, 0.04f);
    fquad(m, FACE_SOUTH, (x0 + x1) / 2, z1, -(x1 - x0) / 2, (x1 - x0) / 2, h * 0.08f, h * 0.2f, 0.003f, red);
    fquad(m, FACE_EAST, x1, (z0 + z1) / 2, -(z1 - z0) / 2, (z1 - z0) / 2, h * 0.08f, h * 0.2f, 0.003f, red);
    fledge(m, FACE_SOUTH, (x0 + x1) / 2, z1, -(x1 - x0) / 2, (x1 - x0) / 2, h * 0.5f, h * 0.53f, 0.02f, wall);
    fledge(m, FACE_EAST, x1, (z0 + z1) / 2, -(z1 - z0) / 2, (z1 - z0) / 2, h * 0.5f, h * 0.53f, 0.02f, wall);
    mesh_set_detail(m, old);
    for (int face = 0; face < 2; face++) {
        if (!(arcade_faces & (1 << face))) {
            continue;
        }
        int f = face ? FACE_EAST : FACE_SOUTH;
        float len = face ? z1 - z0 : x1 - x0;
        float cx = face ? x1 : (x0 + x1) / 2, cz = face ? (z0 + z1) / 2 : z1;
        int n = (int) (len / 0.18f);
        for (int i = 0; i < n; i++) {
            float s = -len / 2 + len * (i + 0.5f) / n;
            fquad(m, f, cx, cz, s - 0.04f, s + 0.04f, h * 0.58f, h * 0.88f, 0.006f, OPENING);
            small_window(m, f, cx, cz, h * 0.26f, 0.05f, 0.1f, wall);
            (void) s;
        }
    }
}

static void palace_house(mesh *m, int level, int pic, unsigned int seed)
{
    color_t sand = color_vary(0xdcd0a8, seed + 9, 0.03f);
    color_t pink = color_vary(VILLA_PINK, seed + 8, 0.03f);
    color_t wall = color_vary(VILLA_WALL, seed, 0.025f);
    float size = level >= HOUSE_LARGE_PALACE ? 4.0f : 3.0f;
    mesh_flat(m, 0.02f, 0.02f, size - 0.02f, size - 0.02f, 0.004f, sand);
    mesh_flat(m, 0.04f, size - 0.3f, size - 0.04f, size - 0.04f, 0.008f, pink);
    mesh_flat(m, size - 0.3f, 0.04f, size - 0.04f, size - 0.3f, 0.008f, pink);
    if (level == HOUSE_SMALL_PALACE) {
        // the colonnaded hall along the street
        vwing(m, 0.25f, 1.6f, 2.0f, 2.35f, 0.66f, SHAPE_ROOF_FLAT, 0, seed);
        shape_roof(m, 0.12f, 1.6f, 2.0f, 2.62f, 0.68f, 0.26f, SHAPE_ROOF_GABLE_X, 0.04f, color_vary(VILLA_TILE, seed + 3, 0.04f), wall);
        fquad(m, FACE_SOUTH, 1.12f, 2.35f, -0.85f, 0.85f, 0.04f, 0.58f, 0.004f, color_scale(wall, 0.78f));
        for (int i = 0; i < 4; i++) {
            door_at(m, FACE_SOUTH, 0.5f + 0.42f * i, 2.35f, 0.04f, 0.1f, 0.3f, wall, OPENING, 0);
        }
        vcolumns(m, 0.17f, 2.58f, 1.95f, 2.58f, 9, 0.68f, seed);
        vcolumns(m, 0.17f, 1.68f, 0.17f, 2.4f, 4, 0.68f, seed + 1);
        // the east wing with its small porch, and the long hall at the back
        vwing(m, 2.0f, 1.55f, 2.75f, 2.5f, 0.46f, SHAPE_ROOF_FLAT, 0, seed + 1);
        shape_roof(m, 2.3f, 2.5f, 2.7f, 2.7f, 0.32f, 0.08f, SHAPE_ROOF_GABLE_X, 0.02f, color_vary(VILLA_TILE, seed + 4, 0.04f), wall);
        door_at(m, FACE_SOUTH, 2.5f, 2.5f, 0, 0.12f, 0.27f, wall, WOOD_DARK, 1);
        small_window(m, FACE_EAST, 2.75f, 1.8f, 0.24f, 0.06f, 0.1f, VILLA_RED);
        vwing(m, 1.0f, 0.15f, 2.85f, 0.65f, 0.5f, SHAPE_ROOF_GABLE_X, 0.24f, seed + 2);
        vcolumns(m, 1.1f, 0.72f, 2.75f, 0.72f, 8, 0.5f, seed + 2);
        // the tower room and the terrace garden at the back corner
        vwing(m, 0.4f, 0.05f, 1.0f, 0.55f, 0.82f, SHAPE_ROOF_HIP, 0.2f, seed + 5);
        small_window(m, FACE_SOUTH, 0.7f, 0.55f, 0.5f, 0.07f, 0.12f, VILLA_RED);
        shape_low_wall(m, 0.15f, 0.55f, 1.0f, 1.55f, 0, 0.32f, 0.04f, wall);
        shape_low_wall(m, 0.14f, 0.54f, 1.01f, 1.56f, 0.32f, 0.02f, 0.06f, color_vary(VILLA_PINK, seed, 0.04f));
        vgarden(m, 0.2f, 0.6f, 0.95f, 1.5f, 8, seed + 6);
        shape_pool(m, 0.4f, 0.85f, 0.7f, 1.15f, 0, 0.04f, color_vary(0xd88a50, seed, 0.05f), WATER);
        // the peristyle garden with its pool
        vgarden(m, 1.05f, 0.75f, 2.0f, 1.55f, 10, seed + 7);
        shape_pool(m, 1.25f, 1.15f, 1.55f, 1.45f, 0, 0.04f, wall, WATER);
        little_tree(m, 1.7f, 0.95f, 0, 0.42f, 0.17f, LEAF, seed);
        little_tree(m, 1.15f, 0.9f, 0, 0.36f, 0.14f, LEAF, seed + 1);
    } else if (level == HOUSE_MEDIUM_PALACE) {
        // the L-shaped hall round the back and west, a colonnade along the street
        vwing(m, 0.1f, 0.1f, 0.85f, 1.95f, 0.5f, SHAPE_ROOF_GABLE_Z, 0.26f, seed);
        vwing(m, 0.85f, 0.05f, 2.4f, 0.7f, 0.5f, SHAPE_ROOF_GABLE_X, 0.26f, seed + 1);
        vwing(m, 0.1f, 1.95f, 2.0f, 2.4f, 0.48f, SHAPE_ROOF_FLAT, 0, seed + 2);
        shape_roof(m, 0.1f, 1.95f, 2.0f, 2.68f, 0.48f, 0.24f, SHAPE_ROOF_GABLE_X, 0.04f, color_vary(VILLA_TILE, seed + 3, 0.04f), wall);
        fquad(m, FACE_SOUTH, 1.05f, 2.4f, -0.9f, 0.9f, 0.05f, 0.42f, 0.004f, color_scale(wall, 0.8f));
        for (int i = 0; i < 8; i++) {
            door_at(m, FACE_SOUTH, 0.22f + 0.24f * i, 2.4f, 0.04f, 0.08f, 0.26f, wall, OPENING, 0);
        }
        vcolumns(m, 0.13f, 2.65f, 1.97f, 2.65f, 11, 0.48f, seed);
        // the court with a great tree and a colonnade
        vgarden(m, 0.9f, 0.75f, 1.5f, 1.9f, 10, seed + 4);
        little_tree(m, 1.15f, 1.05f, 0, 0.62f, 0.26f, LEAF_DARK, seed);
        vcolumns(m, 0.9f, 0.8f, 0.9f, 1.88f, 6, 0.46f, seed + 1);
        mesh_flat(m, 0.95f, 1.5f, 1.45f, 1.88f, 0.012f, color_vary(0xa8c860, seed, 0.05f));
        // the cross wing with its mosaic room, the open bath court and the porch to the east
        vwing(m, 1.5f, 0.7f, 2.05f, 2.3f, 0.48f, SHAPE_ROOF_GABLE_Z, 0.24f, seed + 5);
        shape_low_wall(m, 1.25f, 1.6f, 1.5f, 1.95f, 0, 0.36f, 0.03f, wall);
        mesh_flat(m, 1.28f, 1.63f, 1.47f, 1.92f, 0.015f, color_vary(0x8a3a30, seed + 1, 0.05f));
        pwing(m, 2.05f, 0.8f, 2.85f, 1.25f, 0.5f, SHAPE_ROOF_FLAT, 0, 0, seed + 6);
        shape_low_wall(m, 2.05f, 0.1f, 2.75f, 0.8f, 0, 0.34f, 0.04f, wall);
        mesh_flat(m, 2.1f, 0.15f, 2.7f, 0.75f, 0.012f, color_vary(0xe8dcc0, seed + 2, 0.03f));
        mesh_cylinder(m, 2.4f, 0.45f, 0.18f, 0.012f, 0.016f, 12, color_vary(0x9a3a30, seed, 0.05f), color_vary(0x9a3a30, seed, 0.05f));
        mesh_cylinder(m, 2.4f, 0.45f, 0.1f, 0.016f, 0.02f, 12, color_vary(0x304a6a, seed, 0.05f), color_vary(0x304a6a, seed, 0.05f));
        vwing(m, 2.05f, 1.25f, 2.85f, 2.25f, 0.5f, SHAPE_ROOF_GABLE_X, 0.2f, seed + 7);
        vcolumns(m, 2.1f, 2.4f, 2.6f, 2.4f, 4, 0.42f, seed + 3);
        shape_roof(m, 2.05f, 2.25f, 2.65f, 2.45f, 0.42f, 0.06f, SHAPE_ROOF_GABLE_X, 0.02f, color_vary(VILLA_TILE, seed + 8, 0.04f), wall);
        door_at(m, FACE_SOUTH, 2.35f, 2.25f, 0, 0.13f, 0.3f, wall, WOOD_DARK, 0);
    } else if (level == HOUSE_LARGE_PALACE) {
        // two-storey arcaded wing along the street, the arched east front with its gables
        pwing(m, 0.05f, 2.6f, 3.1f, 3.75f, 0.85f, SHAPE_ROOF_HIP, 0.3f, 1, seed);
        pwing(m, 0.05f, 0.3f, 0.9f, 2.6f, 0.85f, SHAPE_ROOF_GABLE_Z, 0.3f, 0, seed + 1);
        pwing(m, 0.9f, 0.05f, 3.3f, 0.65f, 0.95f, SHAPE_ROOF_GABLE_X, 0.3f, 0, seed + 2);
        meander(m, FACE_SOUTH, 2.1f, 0.65f, 2.3f, 0.72f, seed);
        pwing(m, 3.1f, 0.65f, 3.85f, 3.55f, 0.92f, SHAPE_ROOF_FLAT, 0, 0, seed + 3);
        for (int i = 0; i < 3; i++) {
            float z0 = 0.75f + 0.95f * i;
            shape_roof(m, 3.1f, z0, 3.9f, z0 + 0.85f, 0.92f, 0.26f, SHAPE_ROOF_GABLE_X, 0.04f, color_vary(VILLA_TILE, seed + 10 + i, 0.04f), wall);
        }
        arcade_face(m, FACE_EAST, 3.85f, 2.4f, 2.0f, 0.62f, 4, wall);
        // the court with a fountain and garden, and the cross hall with its atrium
        pwing(m, 1.2f, 1.5f, 2.6f, 2.6f, 0.6f, SHAPE_ROOF_HIP, 0.24f, 0, seed + 4);
        mesh_flat(m, 1.75f, 1.9f, 2.0f, 2.15f, 0.85f, OPENING);
        vgarden(m, 1.55f, 0.75f, 3.0f, 1.45f, 14, seed + 5);
        little_tree(m, 2.35f, 1.05f, 0, 0.45f, 0.18f, LEAF, seed);
        shape_pool(m, 0.95f, 0.9f, 1.4f, 1.35f, 0, 0.05f, wall, WATER);
        mesh_cylinder(m, 1.18f, 1.12f, 0.05f, 0.05f, 0.22f, 6, wall, wall);
        // the flower bed and tree before the east front
        shape_pool(m, 3.1f, 3.6f, 3.55f, 3.92f, 0, 0.05f, wall, color_vary(0xd86a3a, seed, 0.05f));
        little_tree(m, 3.25f, 3.75f, 0.05f, 0.4f, 0.17f, LEAF, seed + 1);
    } else {
        // the great hall at the back with its pedimented porch
        pwing(m, 1.3f, 0.05f, 4.0f, 0.9f, 1.0f, SHAPE_ROOF_GABLE_X, 0.32f, 1, seed);
        vwing(m, 2.25f, 0.9f, 2.95f, 1.3f, 0.7f, SHAPE_ROOF_GABLE_Z, 0.28f, seed + 1);
        vcolumns(m, 2.3f, 1.27f, 2.9f, 1.27f, 5, 0.7f, seed);
        // the colonnaded west wing and garden rows in the great court
        vwing(m, 0.1f, 0.2f, 0.85f, 2.6f, 0.5f, SHAPE_ROOF_HIP, 0.24f, seed + 2);
        vcolumns(m, 0.9f, 0.3f, 0.9f, 2.5f, 10, 0.48f, seed + 1);
        for (int i = 0; i < 4; i++) {
            mesh_box(m, 1.05f + 0.22f * i, 0, 1.0f, 1.17f + 0.22f * i, 0.16f, 2.2f, color_vary(LEAF_DARK, seed + i, 0.05f), color_vary(LEAF, seed + i, 0.05f));
            for (int k = 0; k < 4; k++) {
                little_tree(m, 1.11f + 0.22f * i, 1.15f + 0.3f * k, 0.12f, 0.3f, 0.1f, LEAF_DARK, seed + i * 7 + k);
            }
        }
        mesh_flat(m, 0.9f, 0.95f, 3.2f, 2.75f, 0.006f, color_vary(0xe8e0cc, seed + 5, 0.03f));
        tholos(m, 1.75f, 2.2f, 0.26f, 0.42f, 8, seed + 3);
        shape_pool(m, 2.35f, 1.6f, 2.75f, 2.0f, 0, 0.05f, wall, WATER);
        mesh_cylinder(m, 2.55f, 1.8f, 0.04f, 0.05f, 0.25f, 6, wall, wall);
        vgarden(m, 2.2f, 2.1f, 3.1f, 2.6f, 8, seed + 6);
        // the east wing with its arched door
        vwing(m, 3.2f, 0.9f, 3.95f, 3.05f, 0.62f, SHAPE_ROOF_HIP, 0.24f, seed + 4);
        fquad(m, FACE_EAST, 3.95f, 2.3f, -0.12f, 0.12f, 0, 0.36f, 0.004f, color_vary(VILLA_RED, seed, 0.04f));
        fquad(m, FACE_EAST, 3.95f, 2.3f, -0.09f, 0.09f, 0, 0.32f, 0.007f, OPENING);
        vwing(m, 3.2f, 3.05f, 3.95f, 3.85f, 0.55f, SHAPE_ROOF_FLAT, 0, seed + 5);
        small_window(m, FACE_EAST, 3.95f, 3.45f, 0.3f, 0.07f, 0.1f, VILLA_RED);
        // the atrium house at the front, the round hall and the colonnade along the street
        vwing(m, 2.0f, 2.75f, 3.2f, 3.85f, 0.55f, SHAPE_ROOF_FLAT, 0, seed + 6);
        {
            color_t t = color_vary(VILLA_TILE, seed + 7, 0.04f);
            shape_roof(m, 2.0f, 2.75f, 3.2f, 3.1f, 0.55f, 0.16f, SHAPE_ROOF_GABLE_X, 0.03f, t, wall);
            shape_roof(m, 2.0f, 3.5f, 3.2f, 3.85f, 0.55f, 0.16f, SHAPE_ROOF_GABLE_X, 0.03f, t, wall);
            shape_roof(m, 2.0f, 2.75f, 2.4f, 3.85f, 0.55f, 0.16f, SHAPE_ROOF_GABLE_Z, 0.03f, t, wall);
            shape_roof(m, 2.8f, 2.75f, 3.2f, 3.85f, 0.55f, 0.16f, SHAPE_ROOF_GABLE_Z, 0.03f, t, wall);
            mesh_flat(m, 2.4f, 3.1f, 2.8f, 3.5f, 0.555f, OPENING);
        }
        tholos(m, 1.1f, 3.3f, 0.36f, 0.48f, 10, seed + 7);
        vcolumns(m, 0.15f, 3.75f, 1.95f, 3.75f, 9, 0.5f, seed + 2);
        vcolumns(m, 0.15f, 2.75f, 0.15f, 3.6f, 4, 0.5f, seed + 3);
        mesh_flat(m, 0.1f, 2.7f, 2.0f, 3.85f, 0.009f, pink);
    }
    (void) pic;
}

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
        palace_house(m, level, house_picture(b, level), seed);
    } else if (level >= HOUSE_LARGE_VILLA) {
        large_villa_house(m, house_picture(b, level) & 1, seed);
    } else if (level >= HOUSE_SMALL_VILLA) {
        villa_house(m, level, house_picture(b, level), seed);
    } else if (level >= HOUSE_SMALL_INSULA) {
        insula_house(m, level, house_picture(b, level), seed);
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
