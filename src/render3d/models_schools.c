// Barracks, gladiator school, actor colony and chariot maker, from the game's pictures

#include "models_yards.h"
#include "models_person.h"
#include "models_sacred.h"

static float smooth(float t)
{
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return t * t * (3 - 2 * t);
}

/** Floor from a to b along x and z in the colour c with a rim of pale stones, `rim` wide */
static void rimmed(mesh *m, float a, float b, float rim, float h, color_t floor, color_t stone, unsigned int seed)
{
    box(m, a + 0.02f, 0, a + 0.02f, b - 0.02f, h * 0.7f, b - 0.02f, floor);
    const int n = (int) ((b - a) / 0.2f);
    for (int side = 0; side < 4; side++) {
        for (int i = 0; i < n; i++) {
            float s0 = a + (b - a - rim) * i / n, s1 = s0 + (b - a - rim) / n - 0.005f;
            color_t c = ROCKY(color_vary(stone, seed + (unsigned int) (side * n + i), 0.06f));
            if (side == 0) box(m, s0, 0, a, s1, h, a + rim, c);
            else if (side == 1) box(m, b - rim, 0, s0, b, h, s1, c);
            else if (side == 2) box(m, s0 + rim, 0, b - rim, s1 + rim, h, b, c);
            else box(m, a, 0, s0 + rim, a + rim, h, s1 + rim, c);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Barracks

/** Height of the barracks' ground: a hill at the back that carries the long hall and the block */
static float hill(float x, float z)
{
    float e = x < 3 - x ? x : 3 - x;
    e = z < e ? z : e;
    float high = 0.3f * smooth((1.95f - z) / 0.42f) * smooth((1.3f - x) / 0.42f), low = 0.12f * smooth((1.75f - z) / 0.7f) * smooth((2.75f - x) / 0.3f);
    return (high > low ? high : low) * smooth(e / 0.16f);
}

/** Palisade of pointed stakes along the points (x, z) */
static void palisade(mesh *m, const float (*pt)[2], int count, float h, unsigned int seed)
{
    for (int i = 0; i + 1 < count; i++) {
        float dx = pt[i + 1][0] - pt[i][0], dz = pt[i + 1][1] - pt[i][1], len = sqrtf(dx * dx + dz * dz);
        int n = (int) (len / 0.062f + 0.5f), first = m->count;
        for (int k = 0; k < n; k++) {
            float s = len * (k + 0.5f) / n, x = pt[i][0] + dx * s / len, z = pt[i][1] + dz * s / len, y = hill(x, z);
            unsigned int own = seed + (unsigned int) (i * 64 + k);
            float top = y + h * (0.95f + 0.1f * rnd(own, 1)), r = len / n * 0.46f;
            color_t c = TIMBER(color_vary(0x6c4a34, own, 0.14f));
            mesh_box(m, s - r, y - 0.05f, -0.026f, s + r, top, 0.026f, c, TIMBER(0xe8d8a4));
            vec3 tip = v3(s, top + 0.03f, 0), a = v3(s - r, top, -0.026f), b = v3(s + r, top, -0.026f), d = v3(s + r, top, 0.026f), e = v3(s - r, top, 0.026f), in = v3(s, y, 0);
            mesh_tri_out(m, a, b, tip, in, TIMBER(0xf0e2b0));
            mesh_tri_out(m, b, d, tip, in, TIMBER(0xe0d098));
            mesh_tri_out(m, d, e, tip, in, TIMBER(0xf0e2b0));
            mesh_tri_out(m, e, a, tip, in, TIMBER(0xe0d098));
        }
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 2; k++) {
            box(m, 0, h * (0.3f + 0.4f * k), 0.026f, len, h * (0.3f + 0.4f * k) + 0.022f, 0.036f, TIMBER(0x4c3424));
        }
        mesh_set_detail(m, old);
        settle(m, first, atan2f(-dz, dx), pt[i][0], 0, pt[i][1]);
    }
}

/** Walls grey-white above and dark red below */
static void army_walls(mesh *m, float x0, float z0, float x1, float z1, float foot, float mid, float top, unsigned int seed)
{
    int first = m->count;
    walls(m, x1 - x0, z1 - z0, mid, top, color_vary(0xe6e6e4, seed, 0.02f), 0, 0, seed);
    settle(m, first, 0, (x0 + x1) / 2, 0, (z0 + z1) / 2);
    box(m, x0 - 0.006f, foot, z0 - 0.006f, x1 + 0.006f, mid, z1 + 0.006f, PLASTERED(color_vary(0xb01c30, seed + 1, 0.03f)));
    box(m, x0 - 0.01f, mid - 0.006f, z0 - 0.01f, x1 + 0.01f, mid + 0.006f, z1 + 0.01f, 0x7c1420);
}

void models_barracks(mesh *m, unsigned int seed)
{
    const color_t reed = THATCHED(color_vary(0xb8ac64, seed, 0.03f)), white = PLASTERED(0xe6e6e4);
    enum { N = 36 };
    for (int j = 0; j < N; j++) {
        for (int i = 0; i < N; i++) {
            float x0 = 3.0f * i / N, x1 = 3.0f * (i + 1) / N, z0 = 3.0f * j / N, z1 = 3.0f * (j + 1) / N, x = (x0 + x1) / 2, z = (z0 + z1) / 2, y = 0.004f;
            unsigned int s = seed + 300 + (unsigned int) (j * N + i);
            // sand in the yard and on the slopes, grass round it
            float dx = (x - 1.35f) / 1.05f, dz = (z - 1.55f) / 0.95f, sand = 1.25f - sqrtf(dx * dx + dz * dz) + 0.2f * (rnd(s, 1) - 0.5f) + 0.12f * sinf(x * 7 + 2 * sinf(z * 5)) * sinf(z * 6 + 1);
            sand = hill(x, z) > 0.05f && x < 1.3f && x > 0.2f && z > 1.3f ? 1 : sand;
            color_t c = sand > 0.32f ? SANDY(color_vary(0xdcc07c, s, 0.035f)) : TURFED(color_vary(color_mix(0x5c7230, 0xd2ba76, sand > 0.02f ? (sand - 0.02f) / 0.3f : 0), s, 0.04f));
            mesh_quad(m, v3(x0, y + hill(x0, z0), z0), v3(x0, y + hill(x0, z1), z1), v3(x1, y + hill(x1, z1), z1), v3(x1, y + hill(x1, z0), z0), c);
        }
    }
    // the long hall on the hill
    const float hx0 = 0.25f, hx1 = 0.87f, hz0 = 0.12f, hz1 = 1.6f, hf = 0.28f, he = 0.9f;
    army_walls(m, hx0, hz0, hx1, hz1, 0, hf + 0.27f, he, seed + 1);
    int first = m->count;
    bowed_roof(m, hx1 - hx0, hz1 - hz0, he, 0.25f, 0.055f, reed, white, 20, seed + 2);
    boarded(m, 0, (hx1 - hx0) / 2, (hz1 - hz0) / 2, -0.02f, hf + 0.012f, 0.06f, 0.27f, 0x9a7a50, TIMBER(0x5c4430));
    static const float HALL[][2] = { { 1, -0.45f }, { 1, 0 }, { 1, 0.45f }, { 3, -0.45f }, { 3, 0 }, { 3, 0.45f }, { 2, 0 } };
    openings(m, (hx1 - hx0) / 2, (hz1 - hz0) / 2, HALL, COUNT(HALL), hf + 0.42f, 0xc8c8c4);
    on_wall(m, 0, (hx1 - hx0) / 2, (hz1 - hz0) / 2, -0.02f, 0.025f, he - 0.03f, he + 0.06f, 0.006f, WINDOW);
    settle(m, first, 0, (hx0 + hx1) / 2, 0, (hz0 + hz1) / 2);
    // the lower block with a wing towards the yard
    const float bx0 = 1.24f, bx1 = 2.36f, bz0 = 0.14f, bz1 = 0.78f, be = 0.5f, wx1 = 1.68f, wz1 = 1.22f, we = 0.53f;
    army_walls(m, bx0, bz0, bx1, bz1, 0, 0.3f, be, seed + 3);
    army_walls(m, bx0 + 0.002f, bz1 - 0.1f, wx1, wz1, 0, 0.3f, we, seed + 4);
    first = m->count;
    bowed_roof(m, bz1 - bz0, bx1 - bx0, be, 0.25f, 0.05f, reed, white, 16, seed + 5);
    settle(m, first, EAST, (bx0 + bx1) / 2, 0, (bz0 + bz1) / 2);
    {
        // the roof runs on over the wing, less steep
        const float x0 = bx0 - 0.052f, x1 = wx1 + 0.05f, z0 = (bz0 + bz1) / 2, z1 = wz1 + 0.05f, y0 = be + 0.274f, y1 = we - 0.005f;
        vec3 a = v3(x0, y0, z0), b = v3(x1, y0, z0), c = v3(x1, y1, z1), d = v3(x0, y1, z1), low = v3((x0 + x1) / 2, 0, 0.9f);
        mesh_quad_out(m, a, b, c, d, low, reed);
        mesh_quad_out(m, v3(x0, y0 - 0.02f, z0), v3(x1, y0 - 0.02f, z0), v3(x1, y1 - 0.02f, z1), v3(x0, y1 - 0.02f, z1), v3(low.x, 3, 0.9f), 0x5c4a30);
        mesh_quad_out(m, v3(x0, y1 - 0.02f, z1), v3(x1, y1 - 0.02f, z1), c, d, v3(low.x, y1, 0), color_scale(reed, 0.72f));
        for (int k = 0; k < 2; k++) {
            float x = k ? x1 : x0, w = k ? wx1 : bx0;
            mesh_quad_out(m, v3(x, y0 - 0.02f, z0), v3(x, y0, z0), v3(x, y1, z1), v3(x, y1 - 0.02f, z1), low, color_scale(reed, 0.72f));
            mesh_tri_out(m, v3(w, we - 0.02f, z0), v3(w, y0 - 0.01f, z0), v3(w, we - 0.02f, wz1), v3(k ? 0 : 3, we, 0.9f), white);
        }
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 8; i++) {
            float x = x0 + (x1 - x0) * (i + 0.5f) / 8;
            decor_beam(m, v3(x, y0, z0), v3(x, y1, z1), 0.0075f, color_vary(color_scale(reed, 1.12f), seed + 6 + (unsigned int) i, 0.1f));
        }
        for (int i = 0; i < 6; i++) {
            // the ends of the rafters under the eaves of the block
            box(m, 1.76f + 0.1f * i, be - 0.05f, bz1, 1.79f + 0.1f * i, be - 0.02f, bz1 + 0.03f, TIMBER(0x4c3828));
        }
        mesh_set_detail(m, old);
    }
    first = m->count;
    static const float WING[][2] = { { 0, 0 } };
    openings(m, (wx1 - bx0) / 2, 0.2f, WING, 1, 0.36f, 0xc8c8c4);
    settle(m, first, 0, (bx0 + wx1) / 2, 0, wz1 - 0.2f);
    first = m->count;
    static const float BLOCK[][2] = { { 1, 0 }, { 2, -0.3f }, { 2, 0.3f } };
    openings(m, (bx1 - bx0) / 2, (bz1 - bz0) / 2, BLOCK, COUNT(BLOCK), 0.35f, 0xc8c8c4);
    boarded(m, 0, (bx1 - bx0) / 2, (bz1 - bz0) / 2, 0.42f, 0.12f, 0.06f, 0.25f, 0x8a6a44, TIMBER(0x5c4430));
    settle(m, first, 0, (bx0 + bx1) / 2, 0, (bz0 + bz1) / 2);
    // arms by the wall: a red shield, spears, stakes
    box(m, 1.72f, hill(1.75f, 0.9f), 0.8f, 1.745f, 0.36f, 0.86f, TIMBER(0x6a4a30));
    first = m->count;
    for (int i = 0; i < 2; i++) {
        int one = m->count;
        box(m, -0.055f, 0, -0.012f, 0.055f, 0.23f, 0.012f, i ? 0xf04818 : 0xd83010);
        mesh_blob(m, 0, 0.115f, 0.014f, 0.022f, 0.022f, 0.018f, 0xe8c048);
        box(m, -0.045f, 0.105f, 0.012f, 0.045f, 0.125f, 0.016f, 0xe8c048);
        settle(m, one, 0, 0.13f * i, 0, 0.03f * i);
    }
    settle(m, first, 0.1f, 1.79f, hill(1.8f, 0.95f) + 0.002f, 0.92f);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 7; i++) {
        float x = 1.98f + 0.05f * i, y = hill(x, 0.98f);
        int spear = i & 1;
        decor_beam(m, v3(x, y, 1.0f), v3(x + 0.03f, y + (spear ? 0.52f : 0.32f), 0.8f), spear ? 0.006f : 0.013f, spear ? TIMBER(0x8a3a28) : TIMBER(0xe8d4a0));
        if (spear) {
            decor_beam(m, v3(x + 0.03f, y + 0.52f, 0.8f), v3(x + 0.034f, y + 0.58f, 0.78f), 0.009f, 0xc0c8d0);
        }
    }
    mesh_set_detail(m, old);
    // loose stones where the hill was cut
    for (int i = 0; i < 34; i++) {
        float u = rnd(seed + 7, i), v = rnd(seed + 8, i), x = 0.62f + 0.62f * u, z = 1.66f + 0.34f * v - 0.28f * u, r = 0.03f + 0.03f * rnd(seed + 9, i);
        rock(m, x, hill(x, z) - 0.008f, z, r, r * 1.5f, color_vary(0xdcd8c4, seed + 10 + (unsigned int) i, 0.09f), seed + 11 + (unsigned int) i);
    }
    // the watch tower in the corner of the palisade, a gangway to it from the hill
    const float tx0 = 0.42f, tx1 = 0.92f, tz0 = 2.36f, tz1 = 2.86f, th = 0.84f;
    const color_t oak = TIMBER(0x5e3e2c), pale = TIMBER(0x7c543c);
    for (int k = 0; k < 4; k++) {
        float x = k & 1 ? tx1 : tx0, z = k & 2 ? tz1 : tz0;
        box(m, x - 0.032f, 0, z - 0.032f, x + 0.032f, th, z + 0.032f, oak);
        box(m, x - 0.042f, th, z - 0.042f, x + 0.042f, th + 0.025f, z + 0.042f, 0xf4ead0);
        mesh_blob(m, x, th + 0.035f, z, 0.025f, 0.022f, 0.025f, 0xf4ead0);
    }
    for (int side = 0; side < 4; side++) {
        float s0 = -0.25f, s1 = 0.25f;
        first = m->count;
        for (int k = 0; k < 2; k++) {
            box(m, s0, 0.56f + 0.2f * k, 0.236f, s1, 0.6f + 0.2f * k, 0.264f, pale);
        }
        box(m, s0, 0.3f, 0.236f, s1, 0.34f, 0.264f, pale);
        decor_board(m, v3(s0, 0.36f, 0.252f), v3(s1, 0.56f, 0.252f), 0.03f, 0.02f, oak);
        decor_board(m, v3(s1, 0.36f, 0.246f), v3(s0, 0.56f, 0.246f), 0.03f, 0.02f, oak);
        if (side != 2) {
            decor_board(m, v3(s0, 0.02f, 0.252f), v3(s1, 0.3f, 0.252f), 0.03f, 0.02f, oak);
        }
        settle(m, first, EAST * side, (tx0 + tx1) / 2, 0, (tz0 + tz1) / 2);
    }
    planks(m, v3((tx0 + tx1) / 2, 0.35f, tz0), v3((tx0 + tx1) / 2, 0.35f, tz1), v3(0.083f, 0, 0), 6, 0.078f, 0x7a5638, seed + 50);
    planks(m, v3(0.74f, 0.37f, tz0 + 0.02f), v3(0.74f, 0.32f, 1.72f), v3(0.083f, 0, 0), 4, 0.078f, 0x6e4c34, seed + 51);
    for (int k = 0; k < 4; k++) {
        float x = k & 1 ? 0.88f : 0.6f, z = k & 2 ? 2.2f : 1.94f;
        box(m, x - 0.02f, 0, z - 0.02f, x + 0.02f, 0.34f, z + 0.02f, oak);
        if (k < 2) {
            box(m, x - 0.012f, 0, 1.94f, x + 0.012f, 0.3f, 2.32f, TIMBER(0x4c3426));
        }
    }
    static const float SOUTH[][2] = { { 0.38f, 2.3f }, { 0.38f, 2.91f }, { 1.7f, 2.91f }, { 1.7f, 2.36f } };
    static const float EASTERN[][2] = { { 2.12f, 1.47f }, { 2.7f, 1.47f }, { 2.7f, 0.2f } };
    palisade(m, SOUTH, COUNT(SOUTH), 0.27f, seed + 60);
    palisade(m, EASTERN, COUNT(EASTERN), 0.28f, seed + 61);
}

// ---------------------------------------------------------------------------------------------
// Gladiator school

#define RING_X 1.5f
#define RING_Z 1.52f
#define RING_R 0.82f
#define RING_DEPTH 0.42f

/** Stone gladiator of height h: helmet with a crest, shield on his left arm, sword raised or held low */
static void stone_gladiator(mesh *m, float x, float z, float y, float h, color_t c, int raised, float angle)
{
    person p = person_statue(PERSON_LOIN, HEAD_BRIM, c);
    p.bulk = 1.25f;
    p.hand_r = raised ? v3(0.08f, 1.0f, 0.24f) : v3(0.2f, 0.56f, 0.17f);
    p.hand_l = v3(0.17f, 0.56f, -0.14f);
    p.foot_r = v3(-0.07f, 0, 0.09f);
    p.foot_l = v3(0.1f, 0, -0.07f);
    p.twist = raised ? 0.25f : -0.1f;
    person_joints j = person_build(m, x, y, z, h, angle, &p);
    vec3 zero = person_point(0, 0, 0, 1, angle, v3(0, 0, 0));
    vec3 blade = v3_sub(person_point(0, 0, 0, 1, angle, raised ? v3(-0.15f, 1, 0.45f) : v3(1, 0.25f, 0)), zero);
    person_sword(m, j.hand_r, blade, h * 0.36f, color_scale(c, 1.06f), c);
    vec3 out = v3_sub(person_point(0, 0, 0, 1, angle, v3(1, 0.05f, -0.35f)), zero);
    person_shield(m, v3_add(j.hand_l, v3_scale(out, h * 0.03f)), out, h * 0.16f, h * 0.17f, 0, c, color_scale(c, 0.92f), color_scale(c, 1.05f));
}

/** Wall of long courses of stone from (x0, z0) to (x1, z1), a broad pale coping on it */
static void coursed(mesh *m, float x0, float z0, float x1, float z1, float h, unsigned int seed)
{
    const int rows = 3;
    box(m, x0 + 0.012f, 0, z0 + 0.012f, x1 - 0.012f, h, z1 - 0.012f, ROCKY(0x8a806a));
    for (int i = 0; i < rows; i++) {
        float y0 = h * i / rows, y1 = h * (i + 1) / rows - 0.012f, d = 0.006f * (i & 1);
        box(m, x0 + d, y0, z0 + d, x1 - d, y1, z1 - d, PATTERN_COLOR(PATTERN_STONE, color_vary(0xdcd0a4, seed + (unsigned int) i, 0.05f)));
    }
    box(m, x0 - 0.022f, h, z0 - 0.022f, x1 + 0.022f, h + 0.05f, z1 + 0.022f, ROCKY(0xfcf0c4));
}

void models_gladiator_school(mesh *m, unsigned int seed)
{
    const color_t gravel = SANDY(color_vary(0xdca888, seed, 0.03f)), pale = 0xf0e6bc;
    const float cx = RING_X, cz = RING_Z, r = RING_R, down = -RING_DEPTH, y = 0.012f;
    enum { SEGS = 32 };
    // the yard round the hole of the ring
    for (int i = 0; i < SEGS; i++) {
        float a0 = 2 * (float) M_PI * i / SEGS, a1 = 2 * (float) M_PI * (i + 1) / SEGS;
        vec3 p[2], q[2];
        for (int k = 0; k < 2; k++) {
            float a = k ? a1 : a0, c = cosf(a), s = sinf(a), big = fabsf(c) > fabsf(s) ? fabsf(c) : fabsf(s);
            p[k] = v3(cx + (r + 0.03f) * c, y, cz + (r + 0.03f) * s);
            q[k] = v3(1.5f + 1.5f * c / big, y, 1.5f + 1.5f * s / big);
        }
        mesh_quad_out(m, p[0], p[1], q[1], q[0], v3(cx, -3, cz), gravel);
        // the kerb of the ring, its wall of rough blocks, its floor
        shape_sector_block(m, cx, cz, r, r + 0.075f, a0, a1 - 0.012f, y - 0.03f, y + 0.02f + 0.018f * rnd(seed + 1, i), ROCKY(color_vary(0xb4b4b0, seed + 2 + (unsigned int) i, 0.09f)),
            ROCKY(color_vary(0xd4d2c4, seed + 2 + (unsigned int) i, 0.09f)));
        vec3 f0 = v3(cx + r * cosf(a0), 0, cz + r * sinf(a0)), f1 = v3(cx + r * cosf(a1), 0, cz + r * sinf(a1)), out = v3(cx + 3 * cosf((a0 + a1) / 2), -0.2f, cz + 3 * sinf((a0 + a1) / 2));
        for (int row = 0; row < 4; row++) {
            float y0 = down * row / 4 + (row ? 0 : y), y1 = down * (row + 1) / 4 + 0.008f;
            unsigned int own = seed + 60 + (unsigned int) (((i + (row & 1)) / 2) * 5 + row);
            color_t c = ROCKY(color_vary(0x9c9ca0, own, 0.13f));
            float in = 1 - 0.02f * rnd(own, 3), end = ((i + (row & 1)) & 1) ? 0.93f : 1;
            vec3 g0 = v3(cx + (f0.x - cx) * in, y0, cz + (f0.z - cz) * in), g1 = v3(cx + (f0.x + (f1.x - f0.x) * end - cx) * in, y0, cz + (f0.z + (f1.z - f0.z) * end - cz) * in);
            mesh_quad_out(m, g0, g1, v3(g1.x, y1, g1.z), v3(g0.x, y1, g0.z), out, c);
            mesh_quad_out(m, v3(f0.x, y1 - 0.01f, f0.z), v3(f1.x, y1 - 0.01f, f1.z), v3(g1.x, y1, g1.z), v3(g0.x, y1, g0.z), v3(cx, 1, cz), color_scale(c, 0.6f));
        }
        mesh_quad_out(m, v3(f0.x, y, f0.z), v3(f1.x, y, f1.z), v3(f1.x, down, f1.z), v3(f0.x, down, f0.z), v3_add(out, v3(0.1f, 0, 0.1f)), 0x3a3a3c);
        mesh_tri_out(m, v3(cx, down, cz), v3(f0.x, down, f0.z), v3(f1.x, down, f1.z), v3(cx, -3, cz), SANDY(color_vary(0x9c5830, seed + 100 + (unsigned int) (i / 3), 0.07f)));
    }
    static const float STAINS[][4] = { { 0.2f, 0.15f, 0.3f, 0.2f }, { -0.3f, -0.1f, 0.22f, 0.26f }, { 0.1f, -0.42f, 0.28f, 0.14f }, { -0.15f, 0.42f, 0.25f, 0.15f } };
    for (int i = 0; i < COUNT(STAINS); i++) {
        patch(m, cx + STAINS[i][0], down + 0.004f + 0.0005f * i, cz + STAINS[i][1], STAINS[i][2], STAINS[i][3], 9, SANDY(i & 1 ? 0x7c4426 : 0xb06c3c), seed + 3 + (unsigned int) i);
    }
    {
        // the gate of the beasts in the north-east of the ring wall
        int first = m->count;
        const float gy = down, w = 0.15f;
        for (int i = 0; i < 8; i++) {
            float a = (float) M_PI * i / 8, b = (float) M_PI * (i + 1) / 8;
            vec3 p = v3(-cosf(a) * w, gy + 0.17f + sinf(a) * 0.14f, 0), q = v3(-cosf(b) * w, gy + 0.17f + sinf(b) * 0.14f, 0);
            mesh_quad(m, v3(p.x, gy, 0), v3(q.x, gy, 0), q, p, DARK);
            vec3 pp = v3(p.x * 1.3f, gy + 0.17f + sinf(a) * 0.19f, 0.012f), qq = v3(q.x * 1.3f, gy + 0.17f + sinf(b) * 0.19f, 0.012f);
            mesh_quad_out(m, v3(p.x, p.y, 0.012f), v3(q.x, q.y, 0.012f), qq, pp, v3(0, gy, -1), ROCKY(color_vary(0xc8c6bc, seed + 8 + (unsigned int) i, 0.1f)));
        }
        settle(m, first, -0.62f, cx + 0.44f, 0, cz - 0.61f);
    }
    // the outer walls, open in the south between the two stone gladiators
    const float a = 0.03f, b = 2.97f, t = 0.19f, h = 0.36f, gap0 = 0.52f, gap1 = 2.2f;
    coursed(m, a, a, b, a + t, h, seed + 4);
    coursed(m, a, a + t, a + t, b - t, h, seed + 5);
    coursed(m, b - t, a + t, b, b - t, h, seed + 6);
    coursed(m, a, b - t, gap0, b, h, seed + 7);
    coursed(m, gap1, b - t, b, b, h, seed + 8);
    box(m, gap0, 0, b - 0.26f, gap1, 0.04f, b, PATTERN_COLOR(PATTERN_STONE, 0xf4eac0));
    stone_gladiator(m, 0.72f, 2.74f, 0.04f, 1.12f, ROCKY(0xe4dab4), 1, -0.1f);
    stone_gladiator(m, 1.98f, 2.76f, 0.04f, 1.06f, ROCKY(0xe8deb8), 0, 0.5f);
    // the shelter on the west: a store with a lean-to roof of tiles on posts
    {
        const float x0 = a + t, x1 = 0.44f, z0 = 0.62f, z1 = 1.98f;
        box(m, x0 - 0.04f, 0, z0, x1, 0.55f, z1, PLASTERED(0xb8b4a8));
        box(m, 0.07f, 0.4f, z0, x0, 0.68f, z1, PLASTERED(0xb8b4a8));
        box(m, x1, 0.36f, z0, x1 + 0.03f, 0.4f, z1, TIMBER(0xa8703c));
        for (int i = 0; i < 9; i++) {
            float z = z0 + 0.04f + (z1 - z0 - 0.08f) * i / 8;
            box(m, x1, 0.4f, z - 0.012f, x1 + 0.02f, 0.56f, z + 0.012f, TIMBER(0x7a4c28));
        }
        mesh_quad_out(m, v3(x1 + 0.004f, 0.4f, z0), v3(x1 + 0.004f, 0.4f, z1), v3(x1 + 0.004f, 0.55f, z1), v3(x1 + 0.004f, 0.55f, z0), v3(0, 0.4f, 1), WINDOW);
        for (int i = 0; i < 2; i++) {
            box(m, x1 - 0.01f, 0, (i ? 1.44f : 1.74f), x1 + 0.006f, 0.33f, (i ? 1.64f : 1.94f), DARK);
            box(m, x1, 0.33f, (i ? 1.42f : 1.72f), x1 + 0.02f, 0.36f, (i ? 1.66f : 1.96f), TIMBER(0x6a4224));
        }
        const float rz0 = 0.5f, rz1 = 2.14f, y0 = 0.76f, y1 = 0.53f, rx1 = 0.7f;
        int first = m->count;
        pent(m, -(rz1 - rz0) / 2, (rz1 - rz0) / 2, 0, rx1 - 0.02f, y0, y1, TILE);
        settle(m, first, EAST, 0.02f, 0, (rz0 + rz1) / 2);
        for (int i = 0; i < 5; i++) {
            float z = rz0 + 0.06f + (rz1 - rz0 - 0.12f) * i / 4;
            decor_beam(m, v3(0.66f, 0, z), v3(0.66f, y1 + 0.005f, z), 0.016f, TIMBER(0xa06c3c));
            decor_beam(m, v3(0.06f, y0 - 0.06f, z), v3(0.68f, y1 - 0.02f, z), 0.013f, TIMBER(0x7a4c28));
        }
        decor_beam(m, v3(0.66f, y1 - 0.005f, rz0), v3(0.66f, y1 - 0.005f, rz1), 0.017f, TIMBER(0xa06c3c));
    }
    // the stand on the north: a low curved wall, two banks of seats full of coloured cloaks, round steps at its end
    {
        const color_t stone = PATTERN_COLOR(PATTERN_STONE, pale);
        box(m, 0.82f, 0, a + t, 2.02f, 0.2f, 0.56f, stone);
        box(m, 0.86f, 0.2f, a + t, 1.98f, 0.34f, 0.4f, stone);
        for (int i = 0; i < 9; i++) {
            // the curved wall before it follows the ring
            float a0 = -2.28f + 0.17f * i;
            shape_sector_block(m, cx, cz, r + 0.13f, r + 0.21f, a0, a0 + 0.165f, 0, 0.17f, ROCKY(color_vary(0xe8deb4, seed + 20 + (unsigned int) i, 0.05f)), ROCKY(0xfcf4d0));
        }
        for (int i = 0; i < 4; i++) {
            shape_sector_block(m, 2.1f, 0.62f, 0.05f, 0.3f, -0.6f + 0.5f * i, -0.1f + 0.5f * i, 0, 0.2f - 0.045f * i, ROCKY(0xf4eac4), ROCKY(0xfff8d8));
        }
        box(m, 1.36f, 0.2f, a + t, 1.42f, 0.36f, 0.56f, stone);
        for (int k = 0; k < 3; k++) {
            float x = k == 1 ? 1.39f : (k ? 2.02f : 0.82f);
            box(m, x - 0.045f, 0, a + t, x + 0.045f, 0.4f, a + t + 0.1f, ROCKY(0xf4eac4));
            mesh_blob(m, x, 0.44f, a + t + 0.05f, 0.045f, 0.05f, 0.045f, ROCKY(0xfcf4d4));
        }
        static const color_t CLOAKS[] = { 0x4a6ac8, 0xb84a5c, 0xe8e0ec, 0x6a98c8, 0x7a5a9c, 0xd8c8b8, 0x3c4c8c, 0xc88a94 };
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 60; i++) {
            float x = 0.9f + 1.06f * rnd(seed + 30, i), upper = i & 1, z = upper ? 0.28f + 0.08f * rnd(seed + 31, i) : 0.44f + 0.08f * rnd(seed + 31, i), s = 0.045f + 0.03f * rnd(seed + 32, i);
            if (fabsf(x - 1.39f) < 0.07f) {
                continue;
            }
            color_t c = CLOTH(color_vary(CLOAKS[i % COUNT(CLOAKS)], seed + 33 + (unsigned int) i, 0.08f));
            float ys = upper ? 0.34f : 0.2f;
            mesh_blob(m, x, ys + 0.02f, z, s, 0.03f + 0.02f * rnd(seed + 34, i), s * 0.8f, c);
            // over the edge
            mesh_quad(m, v3(x - s * 0.7f, ys + 0.02f, upper ? 0.403f : 0.563f), v3(x - s * 0.6f, ys - 0.07f, upper ? 0.408f : 0.568f), v3(x + s * 0.6f, ys - 0.06f, upper ? 0.408f : 0.568f),
                v3(x + s * 0.7f, ys + 0.02f, upper ? 0.403f : 0.563f), c);
        }
        mesh_set_detail(m, old);
        // the frame over the stand
        const color_t wood = TIMBER(0xa8743c), dark = TIMBER(0x5c3c20);
        for (int k = 0; k < 4; k++) {
            float x = k & 1 ? 2.02f : 0.7f, z = k & 2 ? 0.44f : 0.14f;
            decor_beam(m, v3(x, 0.02f, z), v3(x, 0.96f, z), 0.02f, dark);
        }
        for (int k = 0; k < 2; k++) {
            float z = k ? 0.44f : 0.14f;
            decor_beam(m, v3(0.6f, 0.9f, z), v3(2.12f, 0.9f, z), 0.018f, wood);
            decor_beam(m, v3(0.7f, 0.74f, z), v3(2.02f, 0.74f, z), 0.009f, wood);
        }
    }
}

/** The post in the ring with its two arms, which whirl round */
void models_gladiator_school_moving(mesh *m, float t)
{
    const float y = -RING_DEPTH;
    int first = m->count;
    for (int k = 0; k < 2; k++) {
        float h = y + (k ? 0.56f : 0.24f), s = k ? -1 : 1, z = s * 0.05f;
        decor_beam(m, v3(s * 0.02f, h, z), v3(s * 0.4f, h - 0.03f, z), 0.021f, 0xf4ecd0);
        decor_beam(m, v3(0, h, z), v3(-s * 0.13f, h + 0.01f, z), 0.019f, 0xdccca4);
        person_ball(m, v3(s * 0.4f, h - 0.03f, z), 0.042f, 0.042f, 0.042f, 8, 5, 0xc89a6a, 0x9a6a40);
    }
    const float r[] = { 0.13f, 0.12f, 0.055f, 0.05f, 0.048f, 0.055f, 0.055f, 0.03f }, h[] = { 0, 0.03f, 0.05f, 0.3f, 0.7f, 0.71f, 0.76f, 0.78f };
    shape_lathe(m, 0, y, 0, r, h, 8, 10, TIMBER(0x8a4a30), 0);
    disc(m, 0, y + 0.781f, 0, 0.045f, 10, 0xf0e0c0);
    settle(m, first, 2 * (float) M_PI * t, RING_X, 0, RING_Z);
}

// ---------------------------------------------------------------------------------------------
// Actor colony

#define COURT_X 1.47f
#define COURT_Z 1.55f
#define COURT_R 1.1f
#define COURT_W 0.165f
#define COURT_H 0.54f
#define BAY_ANGLE 0.352f

/** First angle and number of bays of the two parts of the arcade: from the house to the entrance, and on to the house */
static const float COURT_PART[2][2] = { { -0.54f, 5 }, { 1.8f, 7 } };

/** A theatre mask as high as 2s that looks along the heading, laughing or weeping */
static void mask(mesh *m, vec3 at, float s, float heading, color_t c, int sad)
{
    int first = m->count;
    person_ball(m, v3(0, 0, 0), 0.3f, 1.0f, 0.78f, 10, 6, c, color_scale(c, 0.9f));
    // hair in a raised roll, brows, nose, cheeks
    person_ball(m, v3(0.02f, 0.72f, 0), 0.32f, 0.36f, 0.8f, 10, 4, color_scale(c, 0.62f), color_scale(c, 0.55f));
    person_ball(m, v3(0.3f, 0.06f, 0), 0.14f, 0.26f, 0.12f, 6, 4, color_scale(c, 1.1f), c);
    for (int k = -1; k <= 1; k += 2) {
        person_ball(m, v3(0.24f, 0.2f, k * 0.32f), 0.08f, 0.13f, 0.2f, 7, 4, 0x1a1412, 0x1a1412);
        const vec3 brow[3] = { v3(0.27f, sad ? 0.5f : 0.4f, k * 0.12f), v3(0.29f, 0.47f, k * 0.32f), v3(0.22f, sad ? 0.32f : 0.4f, k * 0.54f) };
        const float br[3] = { 0.04f, 0.06f, 0.03f };
        person_tube(m, brow, br, 3, 5, color_scale(c, 0.6f));
        person_ball(m, v3(0.2f, -0.16f, k * 0.42f), 0.12f, 0.16f, 0.18f, 6, 4, color_scale(c, 1.08f), c);
    }
    // the open mouth: corners up or down
    const float curve = sad ? 0.16f : -0.16f;
    const vec3 mouth[5] = { v3(0.17f, -0.45f - curve, -0.38f), v3(0.27f, -0.45f + curve * 0.3f, -0.2f), v3(0.3f, -0.45f + curve, 0),
        v3(0.27f, -0.45f + curve * 0.3f, 0.2f), v3(0.17f, -0.45f - curve, 0.38f) };
    const float mr[5] = { 0.03f, 0.09f, 0.11f, 0.09f, 0.03f };
    person_tube(m, mouth, mr, 5, 6, 0x1a1412);
    vec3 zero = person_point(0, 0, 0, 1, heading, v3(0, 0, 0));
    for (int i = first; i < m->count; i++) {
        vec3 q = person_point(at.x, at.y, at.z, s, heading, v3(m->v[i].x, m->v[i].y, m->v[i].z));
        m->v[i].x = q.x;
        m->v[i].y = q.y;
        m->v[i].z = q.z;
        m->vertex_normals[i] = v3_sub(person_point(0, 0, 0, 1, heading, m->vertex_normals[i]), zero);
        if (i % 3 == 2) {
            m->normals[i / 3] = m->vertex_normals[i];
        }
    }
}

/** Point of a round building: radius, angle, height */
static vec3 round_at(float cx, float cz, float r, float a, float y)
{
    return v3(cx + r * cosf(a), y, cz + r * sinf(a));
}

/** Wall of one arch between the angles a0 and a1 on a circle, r0 to r1 thick: open below the arch, `top` high */
static void round_arch(mesh *m, float cx, float cz, float r0, float r1, float a0, float a1, float spring, float rise, float top, color_t c)
{
    enum { N = 8 };
    const float pier = 0.13f * (a1 - a0);
    vec3 middle = round_at(cx, cz, (r0 + r1) / 2, (a0 + a1) / 2, top);
    for (int i = -1; i <= N; i++) {
        float u0 = i < 0 ? 0 : i / (float) N, u1 = i == N ? 1 : (i + 1) / (float) N;
        float b0 = i < 0 ? a0 : a0 + pier + (a1 - a0 - 2 * pier) * u0, b1 = i == N ? a1 : a0 + pier + (a1 - a0 - 2 * pier) * u1;
        float y0 = i < 0 || i == N ? spring : spring + rise * sinf((float) M_PI * u0), y1 = i < 0 || i == N ? spring : spring + rise * sinf((float) M_PI * u1);
        for (int k = 0; k < 2; k++) {
            float r = k ? r1 : r0;
            vec3 in = round_at(cx, cz, k ? 0 : r1 * 2, (b0 + b1) / 2, 0.4f);
            mesh_quad_out(m, round_at(cx, cz, r, b0, y0), round_at(cx, cz, r, b1, y1), round_at(cx, cz, r, b1, top), round_at(cx, cz, r, b0, top), in, c);
        }
        mesh_quad_out(m, round_at(cx, cz, r0, b0, y0), round_at(cx, cz, r0, b1, y1), round_at(cx, cz, r1, b1, y1), round_at(cx, cz, r1, b0, y0), v3(middle.x, top + 1, middle.z), color_scale(c, 0.85f));
    }
}

void models_actor_colony(mesh *m, unsigned int seed)
{
    const color_t white = PLASTERED(color_vary(0xf4f0e8, seed, 0.02f)), marble = PATTERN_COLOR(PATTERN_MARBLE, 0xf4f2ec);
    const color_t walk = PLASTERED(color_vary(0xeab484, seed + 1, 0.03f)), pink = PATTERN_COLOR(PATTERN_PAVING, color_vary(0xe89c98, seed + 2, 0.03f)), rib = 0x8c3428;
    const float cx = COURT_X, cz = COURT_Z, r = COURT_R, w = COURT_W, h = COURT_H;
    rimmed(m, 0, 3, 0.07f, 0.03f, pink, 0xfcf4dc, seed + 3);
    // lawns in three corners, each with its white border
    static const float LAWN[3][3][2] = { { { 0.14f, 2.86f }, { 0.14f, 2.1f }, { 0.9f, 2.86f } }, { { 2.86f, 2.86f }, { 2.12f, 2.86f }, { 2.86f, 2.12f } }, { { 2.86f, 0.14f }, { 2.86f, 0.94f }, { 2.44f, 0.14f } } };
    for (int i = 0; i < 3; i++) {
        vec3 p[3];
        for (int k = 0; k < 3; k++) {
            p[k] = v3(LAWN[i][k][0], 0.0275f, LAWN[i][k][1]);
        }
        mesh_tri_out(m, p[0], p[1], p[2], v3(1.5f, -5, 1.5f), TURFED(color_vary(0x5c8434, seed + 4 + (unsigned int) i, 0.05f)));
        for (int k = 0; k < 3; k++) {
            vec3 a = p[k], b = p[(k + 1) % 3];
            decor_board(m, v3(a.x, 0.03f, a.z), v3(b.x, 0.03f, b.z), 0.045f, 0.03f, ROCKY(0xfcf4dc));
        }
    }
    // the floor of the court and the white mosaic before the entrance
    disc(m, cx, 0.024f, cz, r + w + 0.04f, 36, ROCKY(0xfaf2d8));
    disc(m, cx, 0.0265f, cz, r - w, 36, pink);
    // the arcade
    for (int part = 0; part < 2; part++) {
        for (int i = 0; i <= (int) COURT_PART[part][1]; i++) {
            float a0 = COURT_PART[part][0] + BAY_ANGLE * i, a1 = a0 + BAY_ANGLE;
            for (int k = 0; k < 2; k++) {
                vec3 p = round_at(cx, cz, k ? r + w - 0.04f : r - w + 0.04f, a0, 0);
                column(m, p.x, p.z, 0.02f, 0.3f, 0.034f, COL_TUSCAN, white);
            }
            if (i == (int) COURT_PART[part][1]) {
                break;
            }
            round_arch(m, cx, cz, r - w, r + w, a0, a1, 0.29f, 0.12f, h - 0.03f, white);
            for (int k = 0; k < 4; k++) {
                // the walk: a panel of terracotta between white rims
                float b0 = a0 + (a1 - a0) * k / 4, b1 = a0 + (a1 - a0) * (k + 1) / 4;
                shape_sector_block(m, cx, cz, r - w - 0.02f, r - w + 0.035f, b0, b1, h - 0.05f, h, white, white);
                shape_sector_block(m, cx, cz, r + w - 0.035f, r + w + 0.02f, b0, b1, h - 0.05f, h, white, white);
                shape_sector_block(m, cx, cz, r - w + 0.03f, r + w - 0.03f, b0, b1, h - 0.05f, h - 0.012f, k == 0 ? white : walk, k == 0 ? white : walk);
            }
            shape_sector_block(m, cx, cz, r - w - 0.03f, r + w + 0.03f, a0 - 0.014f, a0 + 0.014f, h - 0.06f, h + 0.012f, rib, rib);
        }
    }
    // the entrance: a small shrine for a niche on its left, a curved white rail that bridges it
    {
        int first = m->count;
        box(m, -0.13f, 0.02f, -0.1f, 0.13f, 0.1f, 0.12f, marble);
        for (int k = -1; k <= 1; k += 2) {
            column(m, k * 0.095f, 0.085f, 0.1f, 0.4f, 0.024f, COL_TUSCAN, white);
        }
        box(m, -0.1f, 0.1f, -0.1f, 0.1f, 0.4f, -0.02f, white);
        on_wall(m, 0, 0.1f, -0.02f, 0, 0.05f, 0.14f, 0.34f, 0.004f, WINDOW);
        box(m, -0.14f, 0.4f, -0.11f, 0.14f, 0.45f, 0.13f, white);
        shape_roof(m, -0.13f, -0.1f, 0.13f, 0.12f, 0.45f, 0.09f, SHAPE_ROOF_GABLE_Z, 0.015f, walk, white);
        vec3 p = round_at(cx, cz, r + w - 0.05f, 1.93f, 0);
        settle(m, first, 0.36f - 0.72f, p.x, 0, p.z);
        vec3 prev[2] = { v3(0, 0, 0), v3(0, 0, 0) };
        for (int i = 0; i <= 10; i++) {
            float t = i / 10.0f, a = 1.18f + 0.75f * t, y = h - 0.05f + 0.13f * sinf((float) M_PI * t);
            for (int k = 0; k < 2; k++) {
                vec3 q = round_at(cx, cz, r - w + 0.01f, a, y - 0.11f * k);
                if (i) {
                    decor_beam(m, prev[k], q, k ? 0.02f : 0.015f, white);
                }
                prev[k] = q;
            }
            if (i % 2 == 0) {
                decor_beam(m, prev[1], prev[0], 0.009f, white);
            }
        }
    }
    // the players' house, like a small temple
    const float x0 = 1.1f, x1 = 2.4f, z0 = 0.2f, z1 = 0.98f, hh = 0.86f, hw = (x1 - x0) / 2, hl = (z1 - z0) / 2, xm = (x0 + x1) / 2, zm = (z0 + z1) / 2;
    int first = m->count;
    box(m, -hw - 0.045f, 0, -hl - 0.045f, hw + 0.045f, 0.13f, hl + 0.045f, marble);
    walls(m, 2 * hw, 2 * hl, 0.13f, hh, 0xd4d0c8, 0, 0, seed + 5);
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 4; i++) {
            float z = -hl + 0.03f + (2 * hl - 0.06f) * i / 3;
            box(m, side > 0 ? hw : -hw - 0.018f, 0.13f, z - 0.03f, side > 0 ? hw + 0.018f : -hw, hh, z + 0.03f, white);
        }
        for (int i = 0; i < 6; i++) {
            float x = -hw + 0.03f + (2 * hw - 0.06f) * i / 5;
            box(m, x - 0.03f, 0.13f, side > 0 ? hl : -hl - 0.018f, x + 0.03f, hh, side > 0 ? hl + 0.018f : -hl, white);
        }
    }
    static const float LIT[][2] = { { 1, -0.12f }, { 1, 0.12f }, { 2, -0.38f }, { 2, 0 }, { 2, 0.38f }, { 3, -0.12f }, { 3, 0.12f } };
    openings(m, hw, hl, LIT, COUNT(LIT), 0.45f, 0xfcfaf4);
    for (int k = -1; k <= 1; k++) {
        on_wall(m, 0, hw, hl, 0.25f * k, 0.075f, 0.13f, 0.44f, 0.006f, k ? DARK : WINDOW);
        on_wall(m, 0, hw, hl, 0.25f * k, 0.09f, 0.44f, 0.47f, 0.02f, white);
    }
    band(m, 2 * hw, 2 * hl, hh - 0.09f, 0.03f, 0.025f, white);
    settle(m, first, 0, xm, 0, zm);
    box(m, x0 - 0.045f, hh, z0 - 0.045f, x1 + 0.045f, hh + 0.05f, z1 + 0.045f, marble);
    const float ry = hh + 0.05f, rise = 0.27f, o = 0.035f;
    first = m->count;
    shape_roof(m, -hw, -hl, hw, hl, ry, rise, SHAPE_ROOF_GABLE_Z, o, TILED(color_vary(TILE, seed + 6, 0.03f)), PLASTERED(0xbccadc));
    for (int e = -1; e <= 1; e += 2) {
        for (int k = -1; k <= 1; k += 2) {
            decor_board(m, v3(k * (hw + o), ry + 0.01f, e * (hl + o)), v3(0, ry + rise + 0.03f, e * (hl + o)), 0.05f, 0.045f, marble);
        }
        mesh_blob(m, 0, ry + rise + 0.06f, e * (hl + o), 0.035f, 0.045f, 0.035f, white);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = -4; i <= 4; i++) {
        // the relief in the pediment: a row of players, taller in the middle
        float x = 0.105f * i, t = 0.17f * (1 - fabsf(x) / hw) + 0.01f, z = hl + 0.008f;
        mesh_blob(m, x, ry + t * 0.42f, z, 0.026f, t * 0.42f, 0.02f, 0xf4f6fa);
        mesh_blob(m, x + 0.004f, ry + t * 0.95f, z + 0.004f, 0.018f, 0.021f, 0.018f, 0xf4f6fa);
        decor_beam(m, v3(x, ry + t * 0.66f, z), v3(x + (i & 1 ? 0.055f : -0.05f), ry + t * 0.8f, z + 0.01f), 0.008f, 0xe8ecf4);
    }
    mesh_set_detail(m, old);
    settle(m, first, 0, xm, 0, zm);
    // the terrace before the house: terracotta on white columns, joined to the walk
    const float ty = h, tz = 1.24f;
    box(m, x0 - 0.02f, ty - 0.07f, z1, 2.12f, ty - 0.012f, tz, white);
    mesh_flat(m, x0 + 0.01f, z1, 2.09f, tz - 0.03f, ty - 0.01f, walk);
    box(m, x0 - 0.02f, ty - 0.012f, tz - 0.03f, 2.12f, ty + 0.012f, tz, white);
    for (int i = 0; i < 5; i++) {
        column(m, x0 + 0.03f + 0.24f * i, tz - 0.045f, 0.02f, ty - 0.07f, 0.03f, COL_TUSCAN, white);
    }
    // the round stage under a half ring on columns, steps down to the court
    const float sx = 1.55f, sz = 1.56f;
    const float sr[] = { 0.33f, 0.33f, 0.3f, 0.3f }, sh[] = { 0.02f, 0.07f, 0.07f, 0.12f };
    shape_lathe(m, sx, 0, sz, sr, sh, 4, 24, marble, 0);
    disc(m, sx, 0.1205f, sz, 0.3f, 24, marble);
    for (int i = 0; i < 6; i++) {
        float a0 = (float) M_PI * (1 + i / 6.0f), a1 = (float) M_PI * (1 + (i + 1) / 6.0f);
        shape_sector_block(m, sx, sz, 0.2f, 0.36f, a0, a1, ty - 0.09f, ty - 0.012f, white, i & 1 ? walk : white);
        vec3 p = round_at(sx, sz, 0.27f, a0, 0);
        column(m, p.x, p.z, 0.12f, ty - 0.09f, 0.026f, COL_TUSCAN, white);
    }
    vec3 last = round_at(sx, sz, 0.27f, 0, 0);
    column(m, last.x, last.z, 0.12f, ty - 0.09f, 0.026f, COL_TUSCAN, white);
    steps(m, sx, sz + 0.3f, 0, 0.3f, 0.2f, 0.025f, 0.12f, 4, seed + 7);
    statue_fig(m, sx, sz - 0.08f, 0.12f, 0.32f, 0xf4f4f0, 1, 0, 0xf4f4f0);
    // urns on the terrace, a bench by the wall of the court
    for (int k = 0; k < 2; k++) {
        const float ur[] = { 0.02f, 0.012f, 0.032f, 0.036f, 0.022f, 0.03f }, uh[] = { 0, 0.03f, 0.06f, 0.09f, 0.11f, 0.12f };
        shape_lathe(m, k ? 1.95f : 1.2f, ty + 0.01f, tz - 0.015f, ur, uh, 6, 10, white, 0);
    }
    shape_cypress(m, 0.36f, 2.62f, 0.02f, 0.78f, 0.11f, color_vary(0x24602a, seed + 8, 0.06f));
    shrub(m, 2.66f, 0.03f, 0.3f, 0.07f, 0, seed + 9);
    shrub(m, 2.68f, 0.03f, 2.7f, 0.06f, 0, seed + 10);
}

/** Masks on blue ribbons go up and down in the arches that face the visitor */
void models_actor_colony_moving(mesh *m, float t)
{
    static const color_t MASKS[5] = { 0xf0ece0, 0x4a9aa0, 0xa8a8b0, 0xb0a840, 0xe0a070 };
    for (int i = 0; i < 5; i++) {
        float a = COURT_PART[0][0] + BAY_ANGLE * (i + 0.5f), down = models_swing(t + (i % 3) / 3.0f), y = 0.3f - 0.12f * down;
        vec3 p = round_at(COURT_X, COURT_Z, COURT_R + 0.1f, a, y);
        int old = mesh_set_detail(m, 1);
        for (int k = -1; k <= 1; k += 2) {
            float ox = -sinf(a) * 0.035f * k, oz = cosf(a) * 0.035f * k;
            decor_beam(m, v3(p.x + ox, 0.42f, p.z + oz), v3(p.x + ox, y + 0.06f, p.z + oz), 0.007f, 0x3a5ac8);
        }
        mesh_set_detail(m, old);
        // it sways a little on the way
        mask(m, p, 0.085f, atan2f(cosf(a), sinf(a)) + 0.18f * sinf(2 * (float) M_PI * (t + i * 0.2f)), MASKS[i], i & 1);
    }
}

// ---------------------------------------------------------------------------------------------
// Chariot maker

#define RED_X 1.52f
#define RED_Z 1.72f

/** Wheel with eight spokes that stands across the x axis, turned by `turn` */
static void spoked(mesh *m, float x, float y, float z, float r, float turn, color_t c)
{
    enum { N = 16 };
    vec3 p[N + 1];
    float w[N + 1];
    for (int i = 0; i <= N; i++) {
        float a = 2 * (float) M_PI * i / N + turn;
        p[i] = v3(x, y + 0.92f * r * sinf(a), z + 0.92f * r * cosf(a));
        w[i] = 0.085f * r;
    }
    person_tube(m, p, w, N + 1, 5, c);
    for (int i = 0; i < 4; i++) {
        decor_beam(m, p[i * 2], p[i * 2 + 8], 0.045f * r, color_scale(c, 0.94f));
    }
    vec3 hub[2] = { v3(x - 0.22f * r, y, z), v3(x + 0.22f * r, y, z) };
    const float hr[2] = { 0.14f * r, 0.14f * r };
    person_tube(m, hub, hr, 2, 8, color_scale(c, 0.85f));
}

/** Racing chariot that heads for +z, its middle on the origin; wheels = 0: without them */
static void racing_chariot(mesh *m, float s, color_t body, color_t trim, color_t wheels)
{
    enum { N = 12 };
    const float wr = 0.21f * s, fy = wr + 0.02f * s;
    box(m, -0.13f * s, fy - 0.02f * s, -0.14f * s, 0.13f * s, fy + 0.012f * s, 0.12f * s, TIMBER(0xb88c50));
    vec3 low[N + 1], mid[N + 1], top[N + 1];
    float tube[N + 1];
    for (int i = 0; i <= N; i++) {
        // round the front, high there and falling to the open back
        float u = 2.0f * i / N - 1, a = u * 1.95f, front = 0.5f + 0.5f * cosf(a), x = 0.145f * s * sinf(a), z = (0.02f + 0.15f * cosf(a)) * s, h = (0.075f + 0.2f * powf(front, 1.6f)) * s;
        low[i] = v3(x * 0.92f, fy, z * 0.92f);
        mid[i] = v3(x * 1.02f, fy + h * 0.55f, z * 1.03f);
        top[i] = v3(x * 1.2f, fy + h, z + 0.045f * s * front);
        tube[i] = 0.016f * s;
    }
    for (int i = 0; i < N; i++) {
        vec3 in = v3(0, mid[i].y, 0.01f * s), out = v3_scale(v3_add(mid[i], mid[i + 1]), 1.0f);
        out.y = mid[i].y;
        mesh_quad_out(m, low[i], low[i + 1], mid[i + 1], mid[i], in, body);
        mesh_quad_out(m, mid[i], mid[i + 1], top[i + 1], top[i], in, body);
        mesh_quad_out(m, low[i], low[i + 1], mid[i + 1], mid[i], out, color_scale(body, 0.6f));
        mesh_quad_out(m, mid[i], mid[i + 1], top[i + 1], top[i], out, color_scale(body, 0.66f));
    }
    person_tube(m, top, tube, N + 1, 5, trim);
    for (int i = 1; i < N; i += 2) {
        decor_beam(m, v3_scale(low[i], 1.02f), v3(mid[i].x * 1.03f, mid[i].y, mid[i].z * 1.03f), 0.007f * s, trim);
    }
    decor_beam(m, v3(-0.22f * s, wr, -0.01f * s), v3(0.22f * s, wr, -0.01f * s), 0.013f * s, 0x6a5a48);
    if (wheels) {
        for (int k = -1; k <= 1; k += 2) {
            spoked(m, k * 0.2f * s, wr, -0.01f * s, wr, 0.2f * k, wheels);
        }
    }
    decor_beam(m, v3(0, fy - 0.02f * s, 0.1f * s), v3(0, fy + 0.03f * s, 0.34f * s), 0.012f * s, TIMBER(0xd0b080));
}

/** Storey of big squared blocks on the line from (x0, z0) to (x1, z1), facing `out`, from y0 to y1 */
void models_block_face(mesh *m, float x0, float z0, float x1, float z1, vec3 out, float y0, float y1, int rows, color_t c, unsigned int seed)
{
    float dx = x1 - x0, dz = z1 - z0, len = sqrtf(dx * dx + dz * dz), h = (y1 - y0) / rows;
    dx /= len;
    dz /= len;
    vec3 in = v3((x0 + x1) / 2 - out.x, (y0 + y1) / 2, (z0 + z1) / 2 - out.z);
    mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z0), in, color_scale(c, 0.45f));
    for (int row = 0; row < rows; row++) {
        float s = 0;
        for (int i = 0; s < len - 0.02f; i++) {
            unsigned int own = seed + (unsigned int) (row * 40 + i);
            float w = 0.13f + 0.09f * rnd(own, 1), d = 0.008f + 0.012f * rnd(own, 2), e = 0.006f;
            w = s + w > len - 0.07f ? len - s : w;
            float a = s + e, b = s + w - e, ya = y0 + h * row + e, yb = y0 + h * (row + 1) - e;
#define AT(q, y, k) v3(x0 + dx * (q) + out.x * (k), (y), z0 + dz * (q) + out.z * (k))
            color_t k = ROCKY(color_vary(c, own, 0.09f));
            mesh_quad_out(m, AT(a, ya, d), AT(b, ya, d), AT(b, yb, d), AT(a, yb, d), in, k);
            mesh_quad_out(m, AT(a, yb, d), AT(b, yb, d), AT(b, yb, 0), AT(a, yb, 0), AT(a, ya, 0), color_scale(k, 1.1f));
            mesh_quad_out(m, AT(a, ya, d), AT(a, yb, d), AT(a, yb, 0), AT(a, ya, 0), AT(b, ya, 0), color_scale(k, 0.85f));
            mesh_quad_out(m, AT(b, ya, d), AT(b, yb, d), AT(b, yb, 0), AT(b, ya, 0), AT(a, ya, 0), color_scale(k, 0.85f));
#undef AT
            s += w;
        }
    }
}

void models_chariot_maker(mesh *m, unsigned int seed)
{
    const color_t white = color_vary(0xece6d8, seed, 0.02f), stone = 0xd4ccb0, grey = 0x9c968a, boards = 0xb06c3c;
    const color_t tiles = TILED(color_vary(TILE, seed + 1, 0.03f));
    const float gy = 0.47f, up = 0.92f;
    rimmed(m, 0, 3, 0.08f, 0.035f, PATTERN_COLOR(PATTERN_PAVING, color_vary(0xe8bca4, seed + 2, 0.03f)), 0xf8f0dc, seed + 3);
    // the stone storey: along the back, a corner cut off under the gallery, the west and the east wing
    const float bx0 = 0.24f, bx1 = 2.8f, bz0 = 0.16f, wx = 0.84f, wz = 1.72f, nz = 0.96f, ex = 2.34f, ez = 1.24f;
    static const float EDGE[][2] = { { 0.24f, 1.72f }, { 0.94f, 1.72f }, { 0.98f, 1.24f }, { 1.26f, 0.96f }, { 2.34f, 0.96f }, { 2.34f, 1.24f }, { 2.8f, 1.24f }, { 2.8f, 0.16f }, { 0.24f, 0.16f }, { 0.24f, 1.72f } };
    for (int i = 0; i + 1 < COUNT(EDGE); i++) {
        float dx = EDGE[i + 1][0] - EDGE[i][0], dz = EDGE[i + 1][1] - EDGE[i][1], len = sqrtf(dx * dx + dz * dz);
        int outside = i >= 6;
        models_block_face(m, EDGE[i][0], EDGE[i][1], EDGE[i + 1][0], EDGE[i + 1][1], v3(-dz / len, 0, dx / len), 0, outside ? 0.62f : gy - 0.03f, outside ? 5 : 3, outside ? grey : stone,
            seed + 100 + 200 * (unsigned int) i);
    }
    // the plastered storey
    const float part[3][4] = { { bx0, bz0, bx1, 0.76f }, { bx0, bz0, wx, wz }, { ex, bz0, bx1, ez } };
    for (int i = 0; i < 3; i++) {
        const float *p = part[i], top = i == 2 ? up - 0.06f : up;
        int first = m->count;
        walls(m, p[2] - p[0] - 0.004f * (i == 0), p[3] - p[1], i == 2 ? 0.38f : gy - 0.05f, top, white, 0, 0, seed + 4 + (unsigned int) i);
        settle(m, first, 0, (p[0] + p[2]) / 2, 0, (p[1] + p[3]) / 2);
        shape_roof(m, p[0], i ? (bz0 + 0.76f) / 2 : p[1], p[2], p[3], top, i == 0 ? 0.24f : 0.23f, i ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.055f, tiles, PLASTERED(white));
    }
    // the gallery: boards along the upper storey, a rail of pale wood
    static const float DECK[][2] = { { 0.36f, 1.92f }, { 1.04f, 1.92f }, { 1.08f, 1.28f }, { 1.3f, 1.06f }, { 2.34f, 1.06f } };
    static const float WALL[][2] = { { 0.36f, 1.7f }, { 0.84f, 1.7f }, { 0.84f, 0.96f }, { 0.96f, 0.76f }, { 2.34f, 0.76f } };
    for (int i = 0; i + 1 < COUNT(DECK); i++) {
        vec3 a = v3(DECK[i][0], gy, DECK[i][1]), b = v3(DECK[i + 1][0], gy, DECK[i + 1][1]), c = v3(WALL[i + 1][0], gy, WALL[i + 1][1]), d = v3(WALL[i][0], gy, WALL[i][1]), e = v3(0, -0.05f, 0);
        int n = (int) (v3_length(v3_sub(b, a)) / 0.08f) + 1;
        for (int k = 0; k < n; k++) {
            float u = k / (float) n, v = (k + 0.92f) / n;
            mesh_quad_out(m, v3_lerp(a, b, u), v3_lerp(a, b, v), v3_lerp(d, c, v), v3_lerp(d, c, u), v3(a.x, -5, a.z), TIMBER(color_vary(boards, seed + 10 + (unsigned int) (i * 20 + k), 0.09f)));
        }
        mesh_quad_out(m, v3_add(a, v3(0, -0.006f, 0)), v3_add(b, v3(0, -0.006f, 0)), v3_add(c, v3(0, -0.006f, 0)), v3_add(d, v3(0, -0.006f, 0)), v3(a.x, -5, a.z), 0x5c3418);
        mesh_quad_out(m, v3_add(a, e), v3_add(b, e), v3_add(c, e), v3_add(d, e), v3(a.x, 5, a.z), 0x5c3418);
        decor_board(m, v3(a.x, gy - 0.028f, a.z), v3(b.x, gy - 0.028f, b.z), 0.02f, 0.06f, TIMBER(0x9c5c30));
        int posts = (int) (v3_length(v3_sub(b, a)) / 0.2f) + 1, open = i == 0;
        for (int k = 0; k <= posts; k++) {
            vec3 p = v3_lerp(a, b, k / (float) posts);
            if (open && k < 2) {
                continue; // the head of the stairs
            }
            decor_beam(m, p, v3(p.x, gy + 0.15f, p.z), 0.011f, TIMBER(0xc89c5c));
        }
        vec3 from = open ? v3_lerp(a, b, 2.0f / posts) : a;
        decor_beam(m, v3(from.x, gy + 0.15f, from.z), v3(b.x, gy + 0.15f, b.z), 0.013f, TIMBER(0xdcb878));
        decor_beam(m, v3(from.x, gy + 0.075f, from.z), v3(b.x, gy + 0.075f, b.z), 0.008f, TIMBER(0xc89c5c));
    }
    {
        // its end on the west stands on a pillar of rough stones
        for (int i = 0; i < 4; i++) {
            float r = 0.065f - 0.004f * i;
            rock(m, 0.98f, 0.03f + 0.1f * i, 1.86f, r, 0.11f, color_vary(0xd8d0b8, seed + 20 + (unsigned int) i, 0.07f), seed + 21 + (unsigned int) i);
        }
        box(m, 0.38f, 0, 1.87f, 0.42f, gy - 0.05f, 1.91f, TIMBER(0x7a4c28));
        // two flights of stairs
        for (int f = 0; f < 2; f++) {
            const float top = f ? 0.36f : gy, run = f ? 0.36f : 0.46f, half = 0.095f;
            int first = m->count, n = f ? 5 : 7;
            for (int i = 0; i < n; i++) {
                float y = top * (n - i - 0.5f) / n, z = run * (i + 0.5f) / n;
                box(m, -half, y - 0.02f, z - 0.034f, half, y, z + 0.034f, TIMBER(color_vary(boards, seed + 30 + (unsigned int) i, 0.1f)));
            }
            for (int k = -1; k <= 1; k += 2) {
                decor_board(m, v3(k * half, top - 0.03f, 0), v3(k * half, 0.02f, run), 0.018f, 0.05f, TIMBER(0x8a5028));
            }
            if (f) {
                box(m, -half - 0.02f, top - 0.03f, -0.2f, half + 0.02f, top, 0, TIMBER(boards));
                decor_beam(m, v3(half, top + 0.16f, -0.18f), v3(half, 0.18f, run), 0.011f, TIMBER(0xdcb878));
                decor_beam(m, v3(half, 0.02f, run), v3(half, 0.2f, run), 0.011f, TIMBER(0xc89c5c));
            } else {
                decor_beam(m, v3(half, top + 0.15f, 0), v3(half, 0.17f, run), 0.011f, TIMBER(0xdcb878));
                decor_beam(m, v3(half, 0.02f, run), v3(half, 0.18f, run), 0.011f, TIMBER(0xc89c5c));
            }
            settle(m, first, f ? -0.35f : 0, f ? 2.4f : 0.47f, 0, f ? 1.42f : 1.92f);
        }
    }
    // doors and windows
    int first = m->count;
    const float wh = (wx - bx0) / 2, wl = (wz - bz0) / 2;
    on_wall(m, 0, wh, wl, 0.08f, 0.055f, gy, gy + 0.27f, 0.005f, WINDOW);
    on_wall(m, 0, wh, wl, 0.08f, 0.07f, gy + 0.27f, gy + 0.3f, 0.015f, PLASTERED(0xfffaf0));
    on_wall(m, 0, wh, wl, -0.16f, 0.022f, gy + 0.2f, gy + 0.26f, 0.004f, DARK);
    static const float WEST[][2] = { { 3, -0.4f }, { 3, 0.1f }, { 3, 0.55f }, { 1, 0.4f } };
    openings(m, wh, wl, WEST, COUNT(WEST), gy + 0.13f, 0xf4eede);
    settle(m, first, 0, (bx0 + wx) / 2, 0, (bz0 + wz) / 2);
    first = m->count;
    const float nh = (bx1 - bx0) / 2, nl = (0.76f - bz0) / 2;
    static const float DOORS[] = { -0.42f, 0.02f, 0.46f };
    for (int i = 0; i < 3; i++) {
        on_wall(m, 0, nh, nl, DOORS[i], 0.085f, gy, gy + 0.32f, 0.004f, PLASTERED(0xfcf8ee));
        on_wall(m, 0, nh, nl, DOORS[i], 0.062f, gy, gy + 0.29f, 0.007f, i == 1 ? DARK : WINDOW);
        on_wall(m, 0, nh, nl, DOORS[i] + 0.2f, 0.045f, gy + 0.14f, gy + 0.28f, 0.005f, WINDOW);
        box(m, DOORS[i] - 0.02f, gy + 0.32f, nl, DOORS[i] + 0.02f, up - 0.02f, nl + 0.02f, TIMBER(0x8a5a34));
    }
    static const float NORTH[][2] = { { 2, -0.9f }, { 2, -0.3f }, { 2, 0.3f }, { 2, 0.9f } };
    openings(m, nh, nl, NORTH, COUNT(NORTH), 0.68f, 0xf4eede);
    settle(m, first, 0, (bx0 + bx1) / 2, 0, (bz0 + 0.76f) / 2);
    first = m->count;
    const float eh = (bx1 - ex) / 2, el = (ez - bz0) / 2;
    on_wall(m, 0, eh, el, -0.02f, 0.12f, 0.42f, 0.7f, 0.004f, PLASTERED(0xfffcf4));
    on_wall(m, 0, eh, el, -0.075f, 0.045f, 0.44f, 0.68f, 0.007f, WINDOW);
    on_wall(m, 0, eh, el, 0.035f, 0.045f, 0.44f, 0.68f, 0.007f, WINDOW);
    static const float EASTERN[][2] = { { 1, -0.2f }, { 1, 0.25f } };
    openings(m, eh, el, EASTERN, 2, 0.66f, 0xf4eede);
    settle(m, first, 0, (ex + bx1) / 2, 0, (bz0 + ez) / 2);
    // the broad arch into the vaults, timber sliding out of it
    first = m->count;
    arched(m, 0, 0, 0, 0, 0.03f, 0.13f, 0.2f, 0.024f, DARK);
    hood(m, 0, 0, 0, 0, 0.13f, 0.205f, 0.04f, ROCKY(0xf0e8cc));
    settle(m, first, 0, 1.72f, 0, nz);
    for (int i = 0; i < 2; i++) {
        vec3 p[2] = { v3(1.6f + 0.26f * i, 0.13f, 0.92f), v3(1.42f + 0.42f * i, 0.07f, 1.4f - 0.04f * i) };
        const float w[2] = { 0.032f, 0.034f };
        person_tube(m, p, w, 2, 8, TIMBER(0xdccca0));
        mesh_blob(m, p[1].x, p[1].y, p[1].z, 0.033f, 0.033f, 0.012f, 0xf4e8c4);
    }
    // the walls of the yard with their rough ends
    const float yard_wall[2][4] = { { 0.2f, 1.74f, 0.36f, 2.52f }, { 2.64f, 1.26f, 2.8f, 2.3f } };
    for (int i = 0; i < 2; i++) {
        const float *p = yard_wall[i], h = i ? 0.4f : 0.42f;
        models_block_face(m, p[2], p[3], p[2], p[1], v3(1, 0, 0), 0, h, 3, i ? grey : stone, seed + 40 + 100 * (unsigned int) i);
        models_block_face(m, p[0], p[1], p[0], p[3], v3(-1, 0, 0), 0, h, 3, i ? stone : grey, seed + 41 + 100 * (unsigned int) i);
        box(m, p[0] - 0.02f, h, p[1], p[2] + 0.02f, h + 0.05f, p[3] + 0.02f, ROCKY(0xf4e8c0));
        box(m, p[0] - 0.03f, 0, p[3] - 0.02f, p[2] + 0.03f, h + 0.02f, p[3] + 0.17f, ROCKY(color_vary(0xd0c49c, seed + 43 + (unsigned int) i, 0.03f)));
        box(m, p[0] - 0.045f, h + 0.02f, p[3] - 0.035f, p[2] + 0.045f, h + 0.07f, p[3] + 0.185f, ROCKY(0xfcf0c8));
    }
    // chariots: two of bare pale wood at the sides, a red one on blocks in the middle (its wheels are a moving part)
    const color_t bare = 0xf4ecd0;
    first = m->count;
    racing_chariot(m, 1.22f, bare, 0xfffaf0, 0xf0e8cc);
    settle(m, first, EAST + 0.15f, 0.8f, 0.03f, 2.46f);
    first = m->count;
    racing_chariot(m, 1.22f, bare, 0xfffaf0, 0xf0e8cc);
    settle(m, first, -EAST + 0.2f, 2.3f, 0.03f, 2.42f);
    first = m->count;
    racing_chariot(m, 1.08f, 0xc42430, 0xd8a83c, 0);
    settle(m, first, -EAST, RED_X, 0.04f, RED_Z);
    for (int k = 0; k < 2; k++) {
        box(m, RED_X - 0.09f + 0.12f * k, 0.02f, RED_Z - 0.1f, RED_X - 0.03f + 0.12f * k, 0.23f, RED_Z + 0.1f, TIMBER(color_vary(0x8a6034, seed + 50 + (unsigned int) k, 0.08f)));
    }
    int old = mesh_set_detail(m, 1);
    // spare wheels against the vault, a bench with tools, shavings
    spoked(m, 1.2f, 0.19f, 1.14f, 0.16f, 0.3f, 0xe4d8b4);
    for (int i = 0; i < 10; i++) {
        float x = 1.1f + 1.0f * rnd(seed + 51, i), z = 1.4f + 0.9f * rnd(seed + 52, i);
        patch(m, x, 0.0255f + 0.0002f * i, z, 0.03f, 0.02f, 5, 0xf4dcaa, seed + 53 + (unsigned int) i);
    }
    planks(m, v3(1.86f, 0.17f, 1.6f), v3(2.1f, 0.17f, 1.6f), v3(0, 0, 0.055f), 3, 0.05f, 0xc89c60, seed + 54);
    for (int k = 0; k < 4; k++) {
        float x = k & 1 ? 2.07f : 1.89f, z = k & 2 ? 1.65f : 1.55f;
        box(m, x - 0.01f, 0.02f, z - 0.01f, x + 0.01f, 0.165f, z + 0.01f, TIMBER(0x8a6034));
    }
    decor_beam(m, v3(1.92f, 0.185f, 1.58f), v3(2.02f, 0.185f, 1.62f), 0.008f, 0xa8b0b8);
    mesh_set_detail(m, old);
}

/** The wheels of the red chariot are tried out */
void models_chariot_maker_moving(mesh *m, float t)
{
    const float r = 0.227f;
    int first = m->count;
    for (int k = -1; k <= 1; k += 2) {
        spoked(m, k * 0.216f, r + 0.01f, 0, r, -2 * (float) M_PI * t, 0xe8dcb0);
    }
    settle(m, first, -EAST, RED_X + 0.011f, 0.04f, RED_Z);
}
