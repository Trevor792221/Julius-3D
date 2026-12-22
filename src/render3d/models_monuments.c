// The medium and the large statue with their squares, the well and the four fountains, from the game's pictures

#include "models_yards.h"
#include "models_person.h"
#include "models_sacred.h"

#define PI ((float) M_PI)
#define MARBLED(c) PATTERN_COLOR(PATTERN_MARBLE, c)
#define PAVED(c) PATTERN_COLOR(PATTERN_PAVING, c)
#define PALE(c) color_scale(c, 1.06f)
#define SHADED(c) color_scale(c, 0.84f)

/** Courses round a square of half width `half` at (x, z), out[i] beyond it from y[i] to y[i + 1] */
static void courses(mesh *m, float x, float z, float half, const float *out, const float *y, int count, color_t c)
{
    for (int i = 0; i < count; i++) {
        mesh_box_c(m, x, z, half + out[i], half + out[i], y[i], y[i + 1], i & 1 ? c : SHADED(c), PALE(c));
    }
}

/** Flat shape with n corners fanned from (x, z) */
static void fan(mesh *m, float x, float y, float z, const float (*pt)[2], int n, color_t c)
{
    for (int i = 0; i < n; i++) {
        const float *a = pt[i], *b = pt[(i + 1) % n];
        mesh_tri_out(m, v3(x, y, z), v3(a[0], y, a[1]), v3(b[0], y, b[1]), v3(x, y - 1, z), c);
    }
}

/** Rectangle of bricks laid in courses, single ones burnt darker or lighter; `along` 1: the courses run along z */
static void bricks(mesh *m, float x0, float z0, float x1, float z1, float y, int along, color_t c, unsigned int seed)
{
    mesh_flat(m, x0, z0, x1, z1, y, PAVED(color_scale(c, 0.72f)));
    int old = mesh_set_detail(m, 1);
    const float len = along ? z1 - z0 : x1 - x0, wide = along ? x1 - x0 : z1 - z0;
    const int rows = (int) (wide / 0.062f + 0.5f), per = (int) (len / 0.13f + 0.5f);
    for (int r = 0; r < rows; r++) {
        for (int i = 0; i <= per; i++) {
            float u0 = (i - (r & 1 ? 0.5f : 0)) / per, u1 = u0 + 1.0f / per, v0 = (float) r / rows, v1 = (r + 1.0f) / rows;
            u0 = fmaxf(u0, 0) * len + 0.004f, u1 = fminf(u1, 1) * len - 0.004f;
            if (u1 <= u0) {
                continue;
            }
            color_t b = PATTERN_COLOR(PATTERN_PLASTER, color_vary(c, seed + (unsigned int) (r * 40 + i), 0.11f));
            v0 = v0 * wide + 0.004f, v1 = v1 * wide - 0.004f;
            if (along) mesh_flat(m, x0 + v0, z0 + u0, x0 + v1, z0 + u1, y + 0.002f, b);
            else mesh_flat(m, x0 + u0, z0 + v0, x0 + u1, z0 + v1, y + 0.002f, b);
        }
    }
    mesh_set_detail(m, old);
}

/** Bed of earth and grass in a kerb of dressed stone along its corners (the last joins the first) */
static void bed(mesh *m, const float (*pt)[2], int n, float x, float z, color_t c, unsigned int seed)
{
    float ring[9][2];
    for (int i = 0; i <= n; i++) {
        ring[i][0] = pt[i % n][0], ring[i][1] = pt[i % n][1];
    }
    fan(m, x, 0.034f, z, pt, n, c);
    kerb(m, (const float (*)[2]) ring, n + 1, 0.045f, 0.055f, 0xd8ccb0, seed);
}

/** Low bush of leaves */
static void bush(mesh *m, float x, float z, float r, unsigned int seed)
{
    mesh_blob(m, x, 0.03f + r * 0.6f, z, r * 0.82f, r * 0.72f, r * 0.82f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x1c5a26));
    leaves(m, x, 0.03f + r * 0.62f, z, r, r * 0.85f, 46, seed);
}

/** Bed full of flowers in clumps of one colour, on dark leaves */
static void flower_bed(mesh *m, float x0, float z0, float x1, float z1, unsigned int seed)
{
    static const color_t PETAL[7] = { 0xf03c34, 0xf8dc2c, 0x7a3cf0, 0xe03ccc, 0xf8f8f4, 0xff6c9c, 0x4c48e8 };
    const float pt[4][2] = { { x0, z0 }, { x1, z0 }, { x1, z1 }, { x0, z1 } };
    bed(m, pt, 4, (x0 + x1) / 2, (z0 + z1) / 2, TURFED(0x2c5c20), seed);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 90; i++) {
        unsigned int own = seed + 10 + (unsigned int) i;
        float x = x0 + 0.05f + (x1 - x0 - 0.1f) * rnd(own, 1), z = z0 + 0.05f + (z1 - z0 - 0.1f) * rnd(own, 2), a = 6 * rnd(own, 3), s = 0.028f;
        vec3 q = v3(s * 0.5f * sinf(a), 0, -s * 0.5f * cosf(a)), p = v3(x, 0.036f, z), tip = v3(x + s * cosf(a), 0.07f + 0.02f * rnd(own, 4), z + s * sinf(a));
        color_t c = color_vary(0x2c7c28, own, 0.18f);
        mesh_tri_out(m, v3_sub(p, q), v3_add(p, q), tip, v3(x + cosf(a), 0, z + sinf(a)), c);
        mesh_tri_out(m, v3_sub(p, q), v3_add(p, q), tip, v3(x - cosf(a), 0, z - sinf(a)), color_scale(c, 0.8f));
    }
    mesh_set_detail(m, 0);
    for (int i = 0; i < 64; i++) {
        unsigned int own = seed + 200 + (unsigned int) i;
        int row = i / 8, col = i % 8;
        float x = x0 + 0.06f + (x1 - x0 - 0.12f) * (col + 0.5f + 0.6f * (rnd(own, 1) - 0.5f)) / 8, z = z0 + 0.06f + (z1 - z0 - 0.12f) * (row + 0.5f + 0.6f * (rnd(own, 2) - 0.5f)) / 8, y = 0.075f + 0.03f * rnd(own, 3);
        color_t c = PETAL[(int) (rnd(own, 4) * 6.99f)];
        mesh_set_detail(m, i & 1);
        for (int k = 0; k < 4; k++) {
            // four petals round a yellow eye
            float a = PI / 2 * k + 3 * rnd(own, 5), b = a + 0.75f, r = 0.021f;
            mesh_tri_out(m, v3(x, y, z), v3(x + r * cosf(a), y + 0.008f, z + r * sinf(a)), v3(x + r * cosf(b), y + 0.008f, z + r * sinf(b)), v3(x, 0, z), c);
        }
        mesh_set_detail(m, 1);
        mesh_flat(m, x - 0.005f, z - 0.005f, x + 0.005f, z + 0.005f, y + 0.009f, c == 0xf8dc2c ? 0xb85c1c : 0xf8dc4c);
        decor_beam(m, v3(x, 0.036f, z), v3(x, y, z), 0.005f, 0x3c7c2c);
    }
    mesh_set_detail(m, old);
}

/** Speckled pale gravel path, like the picture's */
static void gravel(mesh *m, float x0, float z0, float x1, float z1, float y, color_t c, int count, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        unsigned int own = seed + (unsigned int) i;
        float x = x0 + (x1 - x0 - 0.05f) * rnd(own, 1), z = z0 + (z1 - z0 - 0.05f) * rnd(own, 2), s = 0.014f + 0.022f * rnd(own, 3);
        mesh_flat(m, x, z, x + s, z + s * (0.6f + 0.6f * rnd(own, 4)), y + 0.00006f * i, PATTERN_COLOR(PATTERN_PLASTER, color_vary(i & 1 ? PALE(c) : color_scale(c, 0.8f), own, 0.06f)));
    }
    mesh_set_detail(m, old);
}

/** Sunk panel with a frame on a face of the square pedestal of half width `half` round the origin */
static void sunk_panel(mesh *m, int face, float half, float w, float y0, float y1, color_t c)
{
    on_wall(m, face, half, half, 0, w, y0, y1, 0.002f, color_scale(c, 0.6f));
    int old = mesh_set_detail(m, 1);
    on_wall(m, face, half, half, 0, w - 0.022f, y0 + 0.022f, y1 - 0.03f, 0.004f, color_scale(c, 0.78f));
    for (int s = -1; s <= 1; s += 2) {
        on_wall(m, face, half, half, s * w, 0.012f, y0 - 0.012f, y1 + 0.012f, 0.014f, PALE(c));
    }
    on_wall(m, face, half, half, 0, w, y0 - 0.012f, y0 + 0.01f, 0.014f, PALE(c));
    on_wall(m, face, half, half, 0, w, y1 - 0.01f, y1 + 0.012f, 0.014f, c);
    mesh_set_detail(m, old);
}

/** Bearded head in high relief under a wreath, on the front of the origin's plane z = 0; r: half its height */
static void relief_head(mesh *m, float y, float z, float r, color_t c)
{
    person_ball(m, v3(0, y, z), 0.62f * r, 0.8f * r, 0.42f * r, 12, 8, PALE(c), c);
    person_ball(m, v3(0, y - 0.55f * r, z + 0.05f * r), 0.46f * r, 0.5f * r, 0.4f * r, 10, 6, SHADED(c), SHADED(c));
    int old = mesh_set_detail(m, 1);
    person_ball(m, v3(0, y - 0.08f * r, z + 0.42f * r), 0.09f * r, 0.2f * r, 0.12f * r, 6, 4, PALE(c), c);
    for (int s = -1; s <= 1; s += 2) {
        person_ball(m, v3(s * 0.22f * r, y + 0.06f * r, z + 0.36f * r), 0.09f * r, 0.055f * r, 0.05f * r, 6, 4, color_scale(c, 0.5f), color_scale(c, 0.5f));
        decor_beam(m, v3(s * 0.08f * r, y + 0.17f * r, z + 0.4f * r), v3(s * 0.38f * r, y + 0.19f * r, z + 0.3f * r), 0.08f * r, SHADED(c));
    }
    decor_beam(m, v3(-0.16f * r, y - 0.38f * r, z + 0.44f * r), v3(0.16f * r, y - 0.38f * r, z + 0.44f * r), 0.06f * r, color_scale(c, 0.55f));
    for (int i = 0; i < 15; i++) {
        float a = -0.35f + (PI + 0.7f) * i / 14;
        person_ball(m, v3(0.68f * r * cosf(a), y + 0.1f * r + 0.72f * r * sinf(a), z + 0.1f * r), 0.16f * r, 0.16f * r, 0.16f * r, 6, 4, i & 1 ? c : PALE(c), SHADED(c));
    }
    for (int i = 0; i < 9; i++) {
        // locks of the beard
        float s = (i % 3 - 1) * 0.24f * r;
        person_ball(m, v3(s, y - (0.52f + 0.18f * (i / 3)) * r, z + 0.36f * r), 0.13f * r, 0.15f * r, 0.1f * r, 6, 4, i & 1 ? c : SHADED(c), SHADED(c));
    }
    mesh_set_detail(m, old);
}

void models_medium_statue(mesh *m, unsigned int seed)
{
    const color_t marble = MARBLED(color_vary(0xf0e6cc, seed, 0.015f)), sand = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xf0dcb8, seed + 1, 0.015f));
    // the square: pale stones along the plot, a band of bricks inside them, then gravel
    mesh_flat(m, 0, 0, 2, 2, 0.004f, COBBLES(0xb0a684));
    static const float EDGE[5][2] = { { 0.05f, 0.05f }, { 1.95f, 0.05f }, { 1.95f, 1.95f }, { 0.05f, 1.95f }, { 0.05f, 0.05f } };
    for (int i = 0; i < 2; i++) {
        bricks(m, 0.075f, i ? 1.8f : 0.075f, 1.925f, i ? 1.925f : 0.2f, 0.01f, 0, 0xf0b078, seed + 2 + 100u * (unsigned int) i);
        bricks(m, i ? 1.8f : 0.075f, 0.2f, i ? 1.925f : 0.2f, 1.8f, 0.01f, 1, 0xf0b078, seed + 300 + 100u * (unsigned int) i);
    }
    kerb(m, EDGE, 5, 0.05f, 0.026f, 0xf4eccc, seed + 5);
    mesh_flat(m, 0.2f, 0.2f, 1.8f, 1.8f, 0.0125f, sand);
    gravel(m, 0.2f, 0.2f, 1.8f, 1.8f, 0.0135f, sand, 420, seed + 700);
    // beds: two with cypresses and bushes beside the statue, two with flowers before it
    static const float NORTH[6][2] = { { 0.2f, 0.09f }, { 1.2f, 0.09f }, { 1.2f, 0.72f }, { 0.64f, 0.72f }, { 0.64f, 0.5f }, { 0.2f, 0.5f } };
    static const float WEST[4][2] = { { 0.09f, 1.24f }, { 1.0f, 1.24f }, { 1.0f, 1.82f }, { 0.09f, 1.82f } };
    bed(m, NORTH, 6, 0.7f, 0.45f, TURFED(0x4c6428), seed + 6);
    bed(m, WEST, 4, 0.5f, 1.5f, TURFED(0x4c6428), seed + 7);
    static const float TREE[][3] = { { 0.55f, 0.3f, 0.74f }, { 0.8f, 0.34f, 0.76f }, { 0.24f, 1.55f, 0.66f }, { 0.5f, 1.57f, 0.66f } };
    static const float BUSH[][3] = { { 0.8f, 0.6f, 0.1f }, { 0.98f, 0.55f, 0.12f }, { 1.09f, 0.3f, 0.1f }, { 1.08f, 0.62f, 0.08f }, { 0.68f, 1.66f, 0.12f }, { 0.86f, 1.5f, 0.12f }, { 0.76f, 1.38f, 0.09f }, { 0.9f, 1.72f, 0.08f }, { 0.34f, 0.2f, 0.1f } };
    for (int i = 0; i < COUNT(TREE); i++) {
        models_cypress(m, TREE[i][0], TREE[i][1], TREE[i][2], 0.085f, seed + 20 + (unsigned int) i * 80);
    }
    for (int i = 0; i < COUNT(BUSH); i++) {
        bush(m, BUSH[i][0], BUSH[i][1], BUSH[i][2], seed + 400 + (unsigned int) i * 50);
    }
    flower_bed(m, 1.2f, 1.33f, 1.74f, 1.86f, seed + 900);
    flower_bed(m, 1.35f, 0.33f, 1.88f, 0.87f, seed + 1300);
    // the pedestal: mouldings, a panel on each side, a broad cap
    int first = m->count;
    static const float OUT[] = { 0.075f, 0.055f, 0.03f, 0.012f, 0, 0.02f, 0.045f, 0.07f, 0.05f };
    static const float Y[] = { 0.012f, 0.06f, 0.085f, 0.11f, 0.13f, 0.405f, 0.425f, 0.45f, 0.505f, 0.525f };
    courses(m, 0, 0, 0.145f, OUT, Y, 9, marble);
    for (int face = 0; face < 4; face++) {
        sunk_panel(m, face, 0.145f, 0.09f, 0.18f, 0.37f, marble);
        int part = m->count, old = mesh_set_detail(m, 1);
        // figures of the panel: a wreath over crossed palms
        for (int i = 0; i < 10; i++) {
            float a = 2 * PI * i / 10;
            mesh_blob(m, 0.034f * cosf(a), 0.29f + 0.034f * sinf(a), 0.15f, 0.013f, 0.013f, 0.008f, PALE(marble));
        }
        for (int s = -1; s <= 1; s += 2) {
            decor_beam(m, v3(s * 0.05f, 0.21f, 0.151f), v3(-s * 0.028f, 0.262f, 0.151f), 0.011f, PALE(marble));
        }
        mesh_set_detail(m, old);
        settle(m, part, PI / 2 * face, 0, 0, 0);
    }
    mesh_cylinder(m, 0, 0, 0.105f, 0.525f, 0.55f, 18, SHADED(marble), marble);
    person p = person_statue(PERSON_TOGA, HEAD_CURLS, MARBLED(color_vary(0xe0dccc, seed + 3, 0.02f)));
    p.hand_r = v3(0.24f, 0.78f, 0.16f), p.hand_l = v3(0.12f, 0.58f, -0.08f), p.foot_r = v3(0.06f, 0, 0.05f), p.look = 0.25f, p.wreath = 1;
    person_build(m, 0, 0.55f, 0, 0.5f, person_heading(FACE_SOUTH) + 0.35f, &p);
    settle(m, first, 0, 0.3f, 0, 0.85f);
}

/** Domed round shield of radius r with rings and bolts, its face to +z */
static void great_shield(mesh *m, vec3 c, float r, float yaw, color_t k)
{
    enum { N = 20 };
    static const float AT[] = { 0, 0.22f, 0.3f, 0.78f, 0.84f, 1 }, UP[] = { 0.3f, 0.24f, 0.15f, 0.07f, 0.1f, 0.02f };
    int first = m->count;
    for (int i = 0; i < N; i++) {
        float a = 2 * PI * i / N, b = 2 * PI * (i + 1) / N;
        for (int j = 0; j < 5; j++) {
            vec3 p = v3(r * AT[j] * cosf(a), r * AT[j] * sinf(a), r * UP[j]), q = v3(r * AT[j] * cosf(b), r * AT[j] * sinf(b), r * UP[j]), s = v3(r * AT[j + 1] * cosf(b), r * AT[j + 1] * sinf(b), r * UP[j + 1]), t = v3(r * AT[j + 1] * cosf(a), r * AT[j + 1] * sinf(a), r * UP[j + 1]);
            mesh_quad_out(m, p, q, s, t, v3(0, 0, -r), j == 2 ? SHADED(k) : (j & 1 ? k : PALE(k)));
        }
        mesh_tri_out(m, v3(0, 0, 0), v3(r * cosf(a), r * sinf(a), 0), v3(r * cosf(b), r * sinf(b), 0), v3(0, 0, r), color_scale(k, 0.6f));
        mesh_quad_out(m, v3(r * cosf(a), r * sinf(a), 0), v3(r * cosf(b), r * sinf(b), 0), v3(r * cosf(b), r * sinf(b), 0.02f * r), v3(r * cosf(a), r * sinf(a), 0.02f * r), v3(0, 0, 0), k);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 8; i++) {
        float a = 2 * PI * i / 8;
        decor_beam(m, v3(0.32f * r * cosf(a), 0.32f * r * sinf(a), 0.15f * r), v3(0.72f * r * cosf(a), 0.72f * r * sinf(a), 0.09f * r), 0.05f * r, PALE(k));
    }
    mesh_set_detail(m, old);
    settle(m, first, yaw, c.x, c.y, c.z);
}

void models_large_statue(mesh *m, unsigned int seed)
{
    const color_t marble = MARBLED(color_vary(0xe8d8c0, seed, 0.015f)), grey = ROCKY(color_vary(0xb4ac94, seed + 1, 0.02f)), brick = color_vary(0xf0a07c, seed + 2, 0.02f), joint = PATTERN_COLOR(PATTERN_PAVING, color_scale(0xf0a07c, 0.72f));
    const float c = 1.5f, ring = 0.93f, half = 0.37f;
    // rough stones all over the plot, a cross of bricks that opens into a ring round the pool
    mesh_flat(m, 0, 0, 3, 3, 0.004f, COBBLES(grey));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 260; i++) {
        unsigned int own = seed + 1000 + (unsigned int) i;
        float x = 0.05f + 2.9f * rnd(own, 1), z = 0.05f + 2.9f * rnd(own, 2);
        if ((fabsf(x - c) < half + 0.06f) || (fabsf(z - c) < half + 0.06f) || hypotf(x - c, z - c) < ring + 0.06f) {
            continue;
        }
        rock(m, x, 0.004f, z, 0.03f + 0.03f * rnd(own, 3), 0.012f + 0.01f * rnd(own, 4), color_vary(i & 1 ? 0xc4bca0 : 0x989078, own, 0.08f), own);
    }
    mesh_set_detail(m, old);
    float pt[4][8][2];
    for (int q = 0; q < 4; q++) {
        // the edge of the brickwork in each quarter: in along an arm, round the ring, out along the next arm
        const float a0 = asinf(half / ring), a1 = PI / 2 - a0, base = PI / 2 * q;
        for (int i = 0; i < 8; i++) {
            float a = i == 0 ? 0 : (i == 7 ? PI / 2 : a0 + (a1 - a0) * (i - 1) / 5), dx = i == 0 ? 1.48f : (i == 7 ? half : ring * cosf(a)), dz = i == 0 ? half : (i == 7 ? 1.48f : ring * sinf(a));
            pt[q][i][0] = c + dx * cosf(base) - dz * sinf(base), pt[q][i][1] = c + dx * sinf(base) + dz * cosf(base);
        }
        for (int i = 1; i < 6; i++) {
            mesh_tri_out(m, v3(c, 0.011f, c), v3(pt[q][i][0], 0.011f, pt[q][i][1]), v3(pt[q][i + 1][0], 0.011f, pt[q][i + 1][1]), v3(c, -1, c), joint);
        }
        kerb(m, (const float (*)[2]) pt[q], 8, 0.055f, 0.03f, 0xdcd4bc, seed + 3 + (unsigned int) q);
    }
    bricks(m, c - half, 0.02f, c + half, c - 0.6f, 0.012f, 1, brick, seed + 10);
    bricks(m, c - half, c + 0.6f, c + half, 2.98f, 0.012f, 1, brick, seed + 2010);
    bricks(m, 0.02f, c - half, c - 0.6f, c + half, 0.0122f, 0, brick, seed + 4010);
    bricks(m, c + 0.6f, c - half, 2.98f, c + half, 0.0122f, 0, brick, seed + 6010);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        // bricks on edge round the pool
        const float r0 = 0.735f + 0.062f * i, r1 = r0 + 0.056f;
        for (int k = 0; k < 40; k++) {
            float a = 2 * PI * (k + 0.5f * (i & 1)) / 40, b = a + 2 * PI / 40 - 0.012f;
            mesh_quad_out(m, v3(c + r0 * cosf(a), 0.0155f, c + r0 * sinf(a)), v3(c + r0 * cosf(b), 0.0155f, c + r0 * sinf(b)), v3(c + r1 * cosf(b), 0.0155f, c + r1 * sinf(b)), v3(c + r1 * cosf(a), 0.0155f, c + r1 * sinf(a)), v3(c, -1, c),
                PATTERN_COLOR(PATTERN_PLASTER, color_vary(brick, seed + 8000 + (unsigned int) (i * 40 + k), 0.11f)));
        }
    }
    mesh_set_detail(m, old);
    // the pool: a wall of upright slabs under a round coping, clear green water
    static const float PR[] = { 0.745f, 0.745f, 0.72f, 0.72f, 0.745f, 0.755f, 0.745f, 0.7f, 0.655f, 0.65f, 0.66f, 0.66f }, PH[] = { 0, 0.035f, 0.045f, 0.165f, 0.17f, 0.195f, 0.222f, 0.232f, 0.222f, 0.195f, 0.17f, 0.02f };
    shape_lathe(m, c, 0, c, PR, PH, 12, 40, marble, 0);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 48; i++) {
        float a = 2 * PI * i / 48;
        shape_sector_block(m, c, c, 0.71f, 0.727f, a - 0.042f, a + 0.042f, 0.052f, 0.158f, i % 3 ? SHADED(marble) : color_scale(marble, 0.72f), marble);
    }
    mesh_set_detail(m, old);
    mesh_cylinder(m, c, c, 0.66f, 0.02f, 0.125f, 32, PATTERN_COLOR(PATTERN_WATER, 0x2c8c84), PATTERN_COLOR(PATTERN_WATER, color_vary(0x2c9088, seed + 4, 0.03f)));
    // the pedestal: a broad foot in two steps, the die with a head on one side and panels on the others, a roof of stone
    int first = m->count;
    static const float OUT[] = { 0.085f, 0.07f, 0.05f, 0.03f, 0.015f, 0, 0.014f, 0.034f, 0.054f, 0.075f };
    static const float Y[] = { 0.02f, 0.24f, 0.265f, 0.34f, 0.37f, 0.41f, 0.89f, 0.925f, 0.955f, 1.0f, 1.055f };
    courses(m, 0, 0, 0.225f, OUT, Y, 10, marble);
    mesh_pyramid(m, -0.295f, -0.295f, 0.295f, 0.295f, 1.055f, 0.15f, PALE(marble));
    old = mesh_set_detail(m, 1);
    for (int face = 0; face < 4; face++) {
        for (int i = 0; i < 3; i++) {
            on_wall(m, face, 0.31f, 0.31f, 0, 0.305f, 0.08f + 0.055f * i, 0.083f + 0.055f * i, 0.001f, SHADED(marble));
            on_wall(m, face, 0.31f, 0.31f, -0.16f + 0.16f * i, 0.0025f, 0.135f, 0.19f, 0.001f, SHADED(marble));
        }
        for (int s = -1; s <= 1; s += 2) {
            on_wall(m, face, 0.225f, 0.225f, s * 0.205f, 0.02f, 0.43f, 0.88f, 0.008f, PALE(marble));
        }
    }
    mesh_set_detail(m, old);
    for (int face = 0; face < 4; face++) {
        int part = m->count;
        if (face & 1) {
            sunk_panel(m, 0, 0.225f, 0.14f, 0.47f, 0.84f, marble);
            old = mesh_set_detail(m, 1);
            for (int i = 0; i < 5; i++) {
                // lines of letters
                for (int k = 0; k < 7; k++) {
                    float x = -0.1f + 0.031f * k, w = (k * 5 + i * 3) % 4 ? 0.02f : 0.01f;
                    mesh_box(m, x, 0.755f - 0.055f * i, 0.228f, x + w, 0.782f - 0.055f * i, 0.232f, color_scale(marble, 0.5f), marble);
                }
            }
            mesh_set_detail(m, old);
        } else {
            // a shield with a relief of the emperor's head
            on_wall(m, 0, 0.225f, 0.225f, 0, 0.13f, 0.6f, 0.83f, 0.012f, SHADED(marble));
            for (int i = 0; i < 6; i++) {
                float a = PI * i / 6, b = PI * (i + 1) / 6;
                mesh_quad_out(m, v3(-0.13f * cosf(a), 0.6f - 0.13f * sinf(a), 0.237f), v3(-0.13f * cosf(b), 0.6f - 0.13f * sinf(b), 0.237f), v3(-0.13f * cosf(b), 0.6f, 0.237f), v3(-0.13f * cosf(a), 0.6f, 0.237f), v3(0, 0.6f, 0), SHADED(marble));
                decor_beam(m, v3(-0.13f * cosf(a), 0.6f - 0.13f * sinf(a), 0.236f), v3(-0.13f * cosf(b), 0.6f - 0.13f * sinf(b), 0.236f), 0.022f, PALE(marble));
            }
            for (int s = -1; s <= 1; s += 2) {
                decor_beam(m, v3(s * 0.13f, 0.6f, 0.236f), v3(s * 0.13f, 0.83f, 0.236f), 0.022f, PALE(marble));
                decor_beam(m, v3(s * 0.13f, 0.83f, 0.236f), v3(0, 0.845f, 0.236f), 0.022f, PALE(marble));
            }
            relief_head(m, 0.68f, 0.24f, 0.115f, marble);
        }
        settle(m, part, PI / 2 * face, 0, 0, 0);
    }
    settle(m, first, 0, c, 0, c);
    // two guards on low plinths: one in a cloak with his spear, one with a great round shield
    static const float FOOT[] = { 0.02f, 0, 0.022f }, FY[] = { 0.004f, 0.04f, 0.205f, 0.245f };
    const float ax = 0.76f, az = 2.63f, bx = 2.2f, bz = 2.66f;
    courses(m, ax, az, 0.19f, FOOT, FY, 3, marble);
    courses(m, bx, bz, 0.19f, FOOT, FY, 3, marble);
    const color_t bronze = MARBLED(color_vary(0xd8d4c8, seed + 6, 0.02f));
    person p = person_statue(PERSON_ROBE, HEAD_CREST, bronze);
    p.cape = 1, p.mantle = SHADED(bronze), p.bulk = 1.1f;
    p.hand_r = v3(0.14f, 0.62f, 0.24f), p.hand_l = v3(0.1f, 0.5f, -0.12f), p.look = 0.3f;
    person_joints j = person_build(m, ax, 0.245f, az, 0.74f, person_heading(FACE_SOUTH), &p);
    decor_beam(m, v3(j.hand_r.x, 0.25f, j.hand_r.z), v3(j.hand_r.x, 1.12f, j.hand_r.z), 0.018f, bronze);
    mesh_cone(m, j.hand_r.x, j.hand_r.z, 0.03f, 1.1f, 1.22f, 6, PALE(bronze));
    person_ball(m, v3(j.hand_r.x, 0.98f, j.hand_r.z), 0.024f, 0.03f, 0.024f, 8, 5, bronze, SHADED(bronze));
    p = person_statue(PERSON_ARMOUR, HEAD_CREST, bronze);
    p.hand_r = v3(0.16f, 0.58f, 0.24f), p.hand_l = v3(0.16f, 0.62f, -0.1f), p.foot_r = v3(-0.06f, 0, 0.07f), p.look = -0.2f;
    j = person_build(m, bx, 0.245f, bz, 0.74f, person_heading(FACE_SOUTH), &p);
    great_shield(m, v3(j.hand_r.x - 0.02f, 0.6f, j.hand_r.z + 0.03f), 0.2f, -0.35f, bronze);
    person_sword(m, j.hand_l, v3(0.1f, -0.9f, 0.2f), 0.3f, PALE(bronze), bronze);
    // cypresses in beds with a stone edge
    static const float BED[2][6][2] = { { { 0.2f, 0.56f }, { 0.56f, 0.2f }, { 1.0f, 0.12f }, { 1.02f, 0.36f }, { 0.44f, 0.94f }, { 0.16f, 0.96f } }, { { 2.34f, 0.44f }, { 2.6f, 0.36f }, { 2.84f, 0.54f }, { 2.84f, 0.84f }, { 2.62f, 0.96f }, { 2.36f, 0.82f } } };
    bed(m, BED[0], 6, 0.55f, 0.5f, TURFED(0x54782c), seed + 7);
    bed(m, BED[1], 6, 2.6f, 0.66f, TURFED(0x54782c), seed + 8);
    static const float TREE[][3] = { { 0.33f, 0.73f, 0.84f }, { 0.52f, 0.42f, 0.88f }, { 0.84f, 0.25f, 0.84f }, { 2.6f, 0.76f, 1.1f }, { 2.6f, 0.58f, 0.94f } };
    for (int i = 0; i < COUNT(TREE); i++) {
        models_cypress(m, TREE[i][0], TREE[i][1], TREE[i][2], 0.12f, seed + 500 + (unsigned int) i * 80);
    }
    bush(m, 0.42f, 0.58f, 0.08f, seed + 960);
    bush(m, 0.7f, 0.35f, 0.08f, seed + 1010);
}

// ---------------------------------------------------------------------------------------------
// Water

/** Wooden bucket with two hoops and a rope handle, full of water */
static void pail(mesh *m, float x, float z, float r, float h, unsigned int seed)
{
    tub(m, x, 0.006f, z, r * 0.85f, r, h, h * 0.8f, 11, 0x74482c, seed);
    disc(m, x, 0.006f + h * 0.84f, z, r * 0.88f, 11, 0x3c8c98);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        float a = PI * i / 6, b = PI * (i + 1) / 6;
        decor_beam(m, v3(x + r * cosf(a), h + 0.7f * r * sinf(a), z), v3(x + r * cosf(b), h + 0.7f * r * sinf(b), z), 0.007f, 0xb09868);
    }
    mesh_set_detail(m, old);
}

void models_well(mesh *m, unsigned int seed)
{
    const color_t lime = PLASTERED(color_vary(0xf0e8d0, seed, 0.015f)), wood = TIMBER(0x7c5438);
    // trodden ground with flat stones, grass by the front
    mesh_flat(m, 0.01f, 0.01f, 0.99f, 0.99f, 0.004f, SANDY(color_vary(0xb8b090, seed + 1, 0.02f)));
    patch(m, 0.36f, 0.0055f, 0.66f, 0.33f, 0.3f, 14, SANDY(0xd4c4a8), seed + 2);
    patch(m, 0.7f, 0.006f, 0.8f, 0.24f, 0.15f, 13, TURFED(0x7c9848), seed + 3);
    patch(m, 0.85f, 0.0065f, 0.56f, 0.11f, 0.2f, 12, TURFED(0x7a9c40), seed + 4);
    patch(m, 0.24f, 0.0065f, 0.4f, 0.1f, 0.08f, 10, TURFED(0x809848), seed + 5);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 90; i++) {
        unsigned int own = seed + 20 + (unsigned int) i;
        if (i < 26) {
            float x = 0.06f + 0.88f * rnd(own, 1), z = 0.06f + 0.88f * rnd(own, 2);
            rock(m, x, 0.004f, z, 0.016f + 0.026f * rnd(own, 3), 0.012f, color_vary(0xc4baa0, own, 0.08f), own);
            continue;
        }
        float a = 6.28f * rnd(own, 1), r = sqrtf(rnd(own, 2)), x = i & 1 ? 0.7f + 0.22f * r * cosf(a) : 0.85f + 0.1f * r * cosf(a), z = i & 1 ? 0.81f + 0.13f * r * sinf(a) : 0.56f + 0.18f * r * sinf(a), b = 6.28f * rnd(own, 3);
        vec3 p = v3(x, 0.006f, z), q = v3(0.008f * sinf(b), 0, -0.008f * cosf(b)), tip = v3(x + 0.02f * cosf(b), 0.035f + 0.025f * rnd(own, 4), z + 0.02f * sinf(b));
        color_t c = color_vary(0x74983c, own, 0.16f);
        mesh_tri_out(m, v3_sub(p, q), v3_add(p, q), tip, v3(x + cosf(b), 0, z + sinf(b)), c);
        mesh_tri_out(m, v3_sub(p, q), v3_add(p, q), tip, v3(x - cosf(b), 0, z - sinf(b)), color_scale(c, 0.8f));
    }
    mesh_set_detail(m, old);
    // the shaft: four plastered walls with stained feet round dark water
    int first = m->count;
    const float hw = 0.2f, rim = 0.29f, t = 0.055f, post = 0.026f, eave = 0.635f;
    for (int face = 0; face < 4; face++) {
        int part = m->count;
        box(m, -hw, 0, hw - t, hw, rim, hw, lime);
        mesh_quad_out(m, v3(-hw + t, 0.1f, hw - t - 0.001f), v3(hw - t, 0.1f, hw - t - 0.001f), v3(hw - t, rim, hw - t - 0.001f), v3(-hw + t, rim, hw - t - 0.001f), v3(0, 0.2f, hw), SHADED(ROCKY(0x8c8878)));
        box(m, -hw - 0.012f, rim, hw - t - 0.012f, hw + 0.012f, rim + 0.018f, hw + 0.01f, wood);
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 9; i++) {
            unsigned int own = seed + 200 + (unsigned int) (face * 20 + i);
            float s = 0.3f * (rnd(own, 1) - 0.5f), h = 0.03f + 0.07f * rnd(own, 2);
            on_wall(m, 0, hw, hw, s, 0.02f + 0.02f * rnd(own, 3), 0.006f, h + 0.02f, 0.001f + 0.0002f * i, PLASTERED(color_vary(i & 1 ? 0xe0cc94 : 0xccb888, own, 0.05f)));
            if (i < 4) {
                on_wall(m, 0, hw, hw, s, 0.026f, 0.05f + 0.14f * rnd(own, 4), 0.075f + 0.14f * rnd(own, 4), 0.0035f, ROCKY(color_vary(0xb8a47c, own, 0.08f)));
            }
        }
        mesh_set_detail(m, old);
        // post with a bracket to both sides
        box(m, hw - post * 2, rim, hw - post * 2, hw, eave - 0.01f, hw, lime);
        for (int k = 0; k < 2; k++) {
            vec3 a = v3(k ? hw - post : hw - 2 * post, eave - 0.1f, k ? hw - 2 * post : hw - post), b = v3(k ? hw - post : hw - 0.13f, eave - 0.015f, k ? hw - 0.13f : hw - post);
            decor_beam(m, a, b, 0.034f, lime);
        }
        box(m, -hw, eave - 0.035f, hw - 2 * post, hw, eave, hw + 0.004f, TIMBER(0x7c5030));
        settle(m, part, PI / 2 * face, 0, 0, 0);
    }
    mesh_flat(m, -hw + t, -hw + t, hw - t, hw - t, 0.21f, PATTERN_COLOR(PATTERN_WATER, 0x1c3c54));
    // the windlass with rope and bucket
    const vec3 drum[2] = { v3(-hw + 0.03f, 0.47f, 0), v3(hw + 0.02f, 0.47f, 0) };
    const float dr[2] = { 0.02f, 0.02f };
    for (int s = -1; s <= 1; s += 2) {
        decor_beam(m, v3(s * (hw - 0.03f), rim, 0), v3(s * (hw - 0.03f), 0.49f, 0), 0.026f, wood);
    }
    person_tube(m, drum, dr, 2, 8, TIMBER(0x7c4c2c));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        const float rr[] = { 0.02f, 0.027f, 0.02f };
        const vec3 q[3] = { v3(-0.036f + 0.012f * i, 0.47f, 0), v3(-0.03f + 0.012f * i, 0.47f, 0), v3(-0.024f + 0.012f * i, 0.47f, 0) };
        person_tube(m, q, rr, 3, 8, 0xc8b078);
    }
    decor_beam(m, v3(hw + 0.02f, 0.47f, 0), v3(hw + 0.02f, 0.4f, 0.03f), 0.012f, 0x5c4434);
    decor_beam(m, v3(hw + 0.02f, 0.4f, 0.03f), v3(hw + 0.075f, 0.4f, 0.03f), 0.012f, wood);
    decor_beam(m, v3(0, 0.45f, 0.02f), v3(0, 0.38f, 0.02f), 0.007f, 0xc8b078);
    mesh_set_detail(m, old);
    int bucket = m->count;
    pail(m, 0, 0, 0.04f, 0.07f, seed + 9);
    settle(m, bucket, 0, 0, 0.29f, 0.02f);
    // a low roof of tiles that sheds to one side, rafters under it
    const float over = 0.255f, high = 0.7f, low = 0.645f;
    const vec3 a = v3(over, low, -over), b = v3(over, low, over), c = v3(-over, high, over), d = v3(-over, high, -over);
    models_old_tiles(m, a, b, c, d, TILED(color_vary(0xd06038, seed + 6, 0.03f)), seed + 40);
    for (int s = -1; s <= 1; s += 2) {
        decor_beam(m, v3(over, low - 0.012f, s * (over - 0.01f)), v3(-over, high - 0.012f, s * (over - 0.03f)), 0.018f, wood);
        mesh_tri_out(m, v3(hw, eave - 0.005f, s * hw), v3(-hw, eave - 0.005f, s * hw), v3(-hw, high - 0.012f, s * hw), v3(0, eave, 0), lime);
    }
    mesh_quad_out(m, v3(-hw, eave - 0.005f, -hw), v3(-hw, eave - 0.005f, hw), v3(-hw, high - 0.012f, hw), v3(-hw, high - 0.012f, -hw), v3(0, eave, 0), lime);
    settle(m, first, 0.19f, 0.53f, 0.004f, 0.51f);
    // buckets, stones at the corners
    pail(m, 0.17f, 0.79f, 0.066f, 0.13f, seed + 10);
    pail(m, 0.33f, 0.89f, 0.052f, 0.1f, seed + 11);
    static const float AT[][3] = { { 0.35f, 0.76f, 0.05f }, { 0.76f, 0.7f, 0.045f }, { 0.28f, 0.34f, 0.04f }, { 0.74f, 0.25f, 0.035f } };
    for (int i = 0; i < COUNT(AT); i++) {
        rock(m, AT[i][0], 0.004f, AT[i][1], AT[i][2], AT[i][2] * 1.9f, 0xf0e8d4, seed + 12 + (unsigned int) i);
    }
}

/** Low round basin of worn stone, a carved stand in its middle with a tiled top */
static void round_basin(mesh *m, unsigned int seed)
{
    const color_t stone = ROCKY(color_vary(0xb0a68c, seed, 0.02f));
    static const float R[] = { 0.485f, 0.485f, 0.47f, 0.475f, 0.465f, 0.44f, 0.4f, 0.385f, 0.38f }, H[] = { 0.006f, 0.03f, 0.04f, 0.075f, 0.098f, 0.108f, 0.1f, 0.085f, 0.03f };
    mesh_flat(m, 0.01f, 0.01f, 0.99f, 0.99f, 0.006f, PAVED(color_vary(0xc4a88c, seed + 1, 0.02f)));
    shape_lathe(m, 0.5f, 0, 0.5f, R, H, 9, 32, stone, 0);
    disc(m, 0.5f, 0.03f, 0.5f, 0.385f, 28, PAVED(0xa8a080));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 18; i++) {
        float a = 2 * PI * i / 18;
        const float jr[] = { 0.385f, 0.4f, 0.44f, 0.465f, 0.475f, 0.471f, 0.485f, 0.485f }, jh[] = { 0.085f, 0.1f, 0.108f, 0.098f, 0.075f, 0.04f, 0.03f, 0.006f };
        for (int k = 0; k < 7; k++) {
            float u = cosf(a), w = sinf(a), g = 0.003f, up = 0.0012f;
            mesh_quad_out(m, v3(0.5f + jr[k] * u - g * w, jh[k] + up, 0.5f + jr[k] * w + g * u), v3(0.5f + jr[k] * u + g * w, jh[k] + up, 0.5f + jr[k] * w - g * u), v3(0.5f + (jr[k + 1] + (k > 2 ? up : 0)) * u + g * w, jh[k + 1] + up, 0.5f + (jr[k + 1] + (k > 2 ? up : 0)) * w - g * u), v3(0.5f + (jr[k + 1] + (k > 2 ? up : 0)) * u - g * w, jh[k + 1] + up, 0.5f + (jr[k + 1] + (k > 2 ? up : 0)) * w + g * u), v3(0.5f + 0.43f * u, 0, 0.5f + 0.43f * w), 0x807a64);
        }
    }
    mesh_set_detail(m, old);
    static const float FR[] = { 0.13f, 0.13f, 0.105f, 0.095f, 0.1f, 0.12f, 0.125f, 0.1f, 0.05f }, FH[] = { 0.03f, 0.055f, 0.07f, 0.11f, 0.155f, 0.175f, 0.195f, 0.21f, 0.212f };
    shape_lathe(m, 0.5f, 0, 0.5f, FR, FH, 9, 18, ROCKY(0x9c9684), 2);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 12; i++) {
        float a = 2 * PI * i / 12;
        decor_beam(m, v3(0.5f + 0.104f * cosf(a), 0.075f, 0.5f + 0.104f * sinf(a)), v3(0.5f + 0.104f * cosf(a), 0.165f, 0.5f + 0.104f * sinf(a)), 0.014f, ROCKY(0xb8b29c));
        for (int k = 0; k < 2; k++) {
            float r = 0.05f + 0.034f * k, b = a + 0.26f * k;
            mesh_blob(m, 0.5f + r * cosf(b), 0.213f, 0.5f + r * sinf(b), 0.013f, 0.005f, 0.013f, (i + k) % 3 ? 0xf0c8cc : ((i + k) % 2 ? 0xf8f4ec : 0xc87c8c));
        }
    }
    for (int i = 0; i < 5; i++) {
        // the spouts
        float a = 2 * PI * i / 5 + 0.5f;
        decor_beam(m, v3(0.5f + 0.02f * cosf(a), 0.205f, 0.5f + 0.02f * sinf(a)), v3(0.5f + 0.045f * cosf(a), 0.232f, 0.5f + 0.045f * sinf(a)), 0.014f, 0x8c6c3c);
    }
    mesh_set_detail(m, old);
}

/** Square basin of rough yellow blocks under a broad pale coping, a lion's head at the back pouring the water */
static void lion_basin(mesh *m, unsigned int seed)
{
    const color_t stone = color_vary(0xb4ac78, seed, 0.02f), top = ROCKY(color_vary(0xc4a898, seed + 1, 0.02f)), cream = PLASTERED(color_vary(0xf0cc94, seed + 2, 0.02f)), mane = PLASTERED(0xc89c60);
    mesh_flat(m, 0.01f, 0.01f, 0.99f, 0.99f, 0.006f, PAVED(color_vary(0xa8a08c, seed + 3, 0.02f)));
    int first = m->count;
    const float h = 0.385f, y = 0.225f, t = 0.085f;
    for (int face = 0; face < 4; face++) {
        int part = m->count;
        box(m, -h, 0, h - t, h, y, h, ROCKY(0x5c5838));
        models_block_face(m, -h, h, h, h, v3(0, 0, 1), 0.006f, y, 5, ROCKY(stone), seed + 10 + 50u * (unsigned int) face);
        models_block_face(m, h - t, h - t, -h + t, h - t, v3(0, 0, -1), 0.05f, y, 4, ROCKY(SHADED(stone)), seed + 300 + 50u * (unsigned int) face);
        for (int i = 0; i < 4; i++) {
            // slabs of the coping
            float a = -h - 0.02f + (2 * h - t + 0.02f) * i / 4, b = -h - 0.02f + (2 * h - t + 0.02f) * (i + 1) / 4 - 0.005f;
            box(m, a, y, h - t - 0.015f, b, y + 0.042f, h + 0.024f, color_vary(top, seed + 500 + (unsigned int) (face * 4 + i), 0.05f));
        }
        settle(m, part, PI / 2 * face, 0, 0, 0);
    }
    mesh_flat(m, -h + t, -h + t, h - t, h - t, 0.05f, PAVED(0xe8b478));
    // the lion
    const float lz = -h + 0.03f, ly = y + 0.042f;
    box(m, -0.1f, ly, lz - 0.05f, 0.1f, ly + 0.03f, lz + 0.05f, mane);
    box(m, -0.075f, ly + 0.03f, lz - 0.04f, 0.075f, ly + 0.09f, lz + 0.03f, cream);
    person_ball(m, v3(0, ly + 0.165f, lz - 0.02f), 0.088f, 0.105f, 0.06f, 14, 9, mane, SHADED(mane));
    person_ball(m, v3(0, ly + 0.175f, lz + 0.03f), 0.058f, 0.07f, 0.052f, 12, 8, cream, cream);
    // muzzle: a long nose between two cheeks over the open mouth
    person_ball(m, v3(0, ly + 0.17f, lz + 0.075f), 0.02f, 0.03f, 0.04f, 10, 6, PALE(cream), cream);
    int old = mesh_set_detail(m, 1);
    for (int ring = 0; ring < 4; ring++) {
        // the mane: locks that lie back over one another
        for (int k = 0; k < 15; k++) {
            float a = 2 * PI * (k + 0.5f * (ring & 1)) / 15, r = 0.056f + (ring < 3 ? 0.014f * ring : 0.022f), z = lz + 0.03f - 0.022f * ring;
            color_t c = (k + ring) % 3 ? mane : color_scale(mane, 1.14f);
            person_ball(m, v3(r * cosf(a), ly + 0.166f + 1.17f * r * sinf(a), z), 0.0165f, 0.021f, 0.021f, 6, 4, c, SHADED(c));
        }
    }
    for (int k = -1; k <= 1; k += 2) {
        person_ball(m, v3(k * 0.019f, ly + 0.147f, lz + 0.082f), 0.021f, 0.019f, 0.026f, 8, 5, PALE(cream), cream);
        person_ball(m, v3(k * 0.026f, ly + 0.193f, lz + 0.074f), 0.009f, 0.006f, 0.007f, 6, 4, 0x3a2a1c, 0x3a2a1c);
        decor_beam(m, v3(k * 0.01f, ly + 0.202f, lz + 0.082f), v3(k * 0.044f, ly + 0.214f, lz + 0.066f), 0.011f, cream);
        person_ball(m, v3(k * 0.052f, ly + 0.235f, lz + 0.024f), 0.018f, 0.02f, 0.012f, 6, 4, cream, mane);
    }
    person_ball(m, v3(0, ly + 0.168f, lz + 0.112f), 0.012f, 0.008f, 0.007f, 6, 4, SHADED(mane), SHADED(mane));
    person_ball(m, v3(0, ly + 0.127f, lz + 0.088f), 0.017f, 0.012f, 0.018f, 8, 4, 0x3c2018, 0x3c2018);
    person_ball(m, v3(0, ly + 0.112f, lz + 0.075f), 0.02f, 0.01f, 0.022f, 8, 4, cream, mane);
    mesh_set_detail(m, old);
    settle(m, first, MODELS_LION_YAW, MODELS_LION_X, 0, MODELS_LION_Z);
}

/** Wall of upright fluted blocks along a horseshoe: straight at the back (z = back), round in front */
static void horseshoe(mesh *m, float cx, float back, float cz, float r, float w, float y0, float y1, int n, color_t c, unsigned int seed)
{
    const float cap = 0.03f;
    vec3 po = v3(cx + r, 0, back), pi = v3(cx + r - w, 0, back);
    for (int i = 1; i <= n + 2; i++) {
        // the sides run straight to the round part
        float a = PI * (i - 2) / (n - 1);
        vec3 o = i == n + 2 ? v3(cx - r, 0, back) : v3(cx + r * cosf(a), 0, cz + r * sinf(a)), q = i == n + 2 ? v3(cx - r + w, 0, back) : v3(cx + (r - w) * cosf(a), 0, cz + (r - w) * sinf(a));
        if (i == 1) {
            o = v3(cx + r, 0, cz), q = v3(cx + r - w, 0, cz);
        }
        const float dx = o.x - po.x, dz = o.z - po.z, len = sqrtf(dx * dx + dz * dz), nx = dz / len, nz = -dx / len, sign = (nx * (po.x - cx) + nz * (po.z - cz)) < 0 ? -1.0f : 1.0f;
        const int parts = (int) (len / 0.06f) + 1;
        const vec3 in = v3(cx, (y0 + y1) / 2, cz * 0.7f + back * 0.3f);
        for (int k = 0; k < parts; k++) {
            // blocks with a groove between them
            float t0 = (k + 0.06f) / parts, t1 = (k + 0.94f) / parts;
            color_t b = color_vary(c, seed + (unsigned int) (i * 9 + k), 0.06f);
            vec3 e[4];
            for (int j = 0; j < 4; j++) {
                float t = j == 1 || j == 2 ? t1 : t0;
                e[j] = v3(po.x + dx * t + sign * nx * 0.007f, j > 1 ? y1 : y0, po.z + dz * t + sign * nz * 0.007f);
            }
            mesh_quad_out(m, e[0], e[1], e[2], e[3], in, b);
        }
        mesh_quad_out(m, v3(po.x, y0, po.z), v3(o.x, y0, o.z), v3(o.x, y1, o.z), v3(po.x, y1, po.z), in, color_scale(c, 0.5f));
        const vec3 far_in = v3(2 * po.x - in.x, in.y, 2 * po.z - in.z);
        mesh_quad_out(m, v3(pi.x, y0, pi.z), v3(q.x, y0, q.z), v3(q.x, y1, q.z), v3(pi.x, y1, pi.z), far_in, color_scale(c, 0.74f));
        // foot and coping
        for (int k = 0; k < 2; k++) {
            float ya = k ? y1 : y0, yb = k ? y1 + cap : y0 + 0.03f, g = k ? 0.018f : 0.014f;
            vec3 a0 = v3(cx + (po.x - cx) * (1 + g / r), ya, back + (po.z - back) * (1 + g / r)), a1 = v3(cx + (o.x - cx) * (1 + g / r), ya, back + (o.z - back) * (1 + g / r));
            mesh_quad_out(m, a0, a1, v3(a1.x, yb, a1.z), v3(a0.x, yb, a0.z), in, k ? PALE(c) : SHADED(c));
            mesh_quad_out(m, v3(a0.x, yb, a0.z), v3(a1.x, yb, a1.z), v3(k ? q.x : o.x, yb, k ? q.z : o.z), v3(k ? pi.x : po.x, yb, k ? pi.z : po.z), v3(a0.x, -1, a0.z), color_scale(c, k ? 1.12f : 1.0f));
            if (k) {
                mesh_quad_out(m, v3(pi.x, ya, pi.z), v3(q.x, ya, q.z), v3(q.x, yb, q.z), v3(pi.x, yb, pi.z), far_in, SHADED(c));
            }
        }
        po = o, pi = q;
    }
    box(m, cx - r, y0, back, cx + r, y1, back + w, c);
    box(m, cx - r - 0.016f, y1, back - 0.014f, cx + r + 0.016f, y1 + cap, back + w, PALE(c));
}

/** Floor of such a basin: straight from z = back to cz, then round */
static void half_disc(mesh *m, float cx, float y, float back, float cz, float r, color_t c)
{
    float pt[15][2] = { { cx - r, back }, { cx + r, back } };
    for (int i = 0; i < 13; i++) {
        pt[i + 2][0] = cx + r * cosf(PI * i / 12), pt[i + 2][1] = cz + r * sinf(PI * i / 12);
    }
    fan(m, cx, y, cz, (const float (*)[2]) pt, 15, c);
}

/** Half-round basin of warm stone, a smaller one over it against the back, and a pillar with the spout */
static void apse_basin(mesh *m, unsigned int seed)
{
    const color_t cream = ROCKY(color_vary(0xe4b484, seed, 0.02f));
    const float cx = 0.5f;
    mesh_flat(m, 0.01f, 0.01f, 0.99f, 0.99f, 0.006f, PAVED(color_vary(0xa8a08c, seed + 3, 0.02f)));
    horseshoe(m, cx, 0.12f, 0.46f, 0.425f, 0.075f, 0.006f, 0.245f, 16, cream, seed + 10);
    half_disc(m, cx, 0.09f, 0.18f, 0.46f, 0.36f, PAVED(0xf0c08c));
    // the upper basin stands on a solid foot
    horseshoe(m, cx, 0.12f, 0.2f, 0.2f, 0.04f, 0.006f, 0.395f, 9, cream, seed + 400);
    half_disc(m, cx, 0.3f, 0.14f, 0.2f, 0.17f, SHADED(cream));
    // its lip, worn by the water
    box(m, cx - 0.045f, 0.396f, 0.355f, cx + 0.045f, 0.412f, 0.425f, SHADED(cream));
    // the pillar: a carved mask on it, a cap like a little roof
    box(m, cx - 0.095f, 0.42f, 0.09f, cx + 0.095f, 0.455f, 0.215f, PALE(cream));
    box(m, cx - 0.075f, 0.455f, 0.1f, cx + 0.075f, 0.64f, 0.2f, cream);
    box(m, cx - 0.092f, 0.64f, 0.088f, cx + 0.092f, 0.668f, 0.215f, PALE(cream));
    for (int s = -1; s <= 1; s += 2) {
        mesh_quad_out(m, v3(cx + s * 0.092f, 0.668f, 0.088f), v3(cx + s * 0.092f, 0.668f, 0.215f), v3(cx, 0.735f, 0.215f), v3(cx, 0.735f, 0.088f), v3(cx, 0.6f, 0.15f), PALE(cream));
        mesh_tri_out(m, v3(cx - 0.092f, 0.668f, s > 0 ? 0.215f : 0.088f), v3(cx + 0.092f, 0.668f, s > 0 ? 0.215f : 0.088f), v3(cx, 0.735f, s > 0 ? 0.215f : 0.088f), v3(cx, 0.6f, 0.15f), cream);
    }
    int old = mesh_set_detail(m, 1);
    person_ball(m, v3(cx, 0.572f, 0.205f), 0.042f, 0.052f, 0.028f, 10, 7, PALE(cream), cream);
    for (int i = 0; i < 11; i++) {
        float a = -0.5f + (PI + 1) * i / 10;
        person_ball(m, v3(cx + 0.046f * cosf(a), 0.578f + 0.054f * sinf(a), 0.205f), 0.013f, 0.014f, 0.014f, 5, 4, SHADED(cream), SHADED(cream));
    }
    for (int s = -1; s <= 1; s += 2) {
        person_ball(m, v3(cx + s * 0.016f, 0.584f, 0.231f), 0.007f, 0.006f, 0.005f, 5, 3, 0x4c3018, 0x4c3018);
    }
    person_ball(m, v3(cx, 0.572f, 0.234f), 0.007f, 0.012f, 0.008f, 5, 3, cream, cream);
    decor_beam(m, v3(cx, 0.55f, 0.215f), v3(cx, 0.545f, 0.256f), 0.022f, 0x8c5c30);
    mesh_set_detail(m, old);
}

/** Great bowl of dark polished stone on a tiled foot */
static void great_bowl(mesh *m, unsigned int seed)
{
    const color_t bowl = MARBLED(color_vary(0x94887c, seed, 0.02f)), white = PLASTERED(0xf0eee4);
    mesh_flat(m, 0.01f, 0.01f, 0.99f, 0.99f, 0.006f, PAVED(color_vary(0xc4c0a8, seed + 1, 0.02f)));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 40; i++) {
        // little coloured tiles set in rows along the edges
        int side = i / 10, k = i % 10;
        float u = 0.08f + 0.093f * k, w = k & 1 ? 0.05f : 0.095f, x = side == 0 ? u : (side == 1 ? 1 - w : (side == 2 ? u : w)), z = side == 0 ? w : (side == 1 ? u : (side == 2 ? 1 - w : u)), s = 0.017f;
        const float q[4][2] = { { x - s, z }, { x, z - s }, { x + s, z }, { x, z + s } };
        fan(m, x, 0.009f, z, q, 4, k % 3 == 0 ? 0x6c74c0 : (k % 3 == 1 ? 0xd08848 : 0xf4f0e0));
    }
    mesh_set_detail(m, old);
    static const float FR[] = { 0.36f, 0.36f, 0.34f, 0.335f, 0.35f, 0.35f }, FH[] = { 0.006f, 0.03f, 0.04f, 0.125f, 0.135f, 0.16f };
    shape_lathe(m, 0.5f, 0, 0.5f, FR, FH, 6, 32, white, 0);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 24; i++) {
        float a = 2 * PI * i / 24;
        if (i % 3 == 0) {
            shape_sector_block(m, 0.5f, 0.5f, 0.33f, 0.341f, a - 0.09f, a + 0.09f, 0.048f, 0.118f, 0x7c84cc, 0x7c84cc);
            shape_sector_block(m, 0.5f, 0.5f, 0.33f, 0.3425f, a - 0.045f, a + 0.045f, 0.066f, 0.1f, 0xe8e8f4, 0xe8e8f4);
        } else {
            shape_sector_block(m, 0.5f, 0.5f, 0.33f, 0.3395f, a - 0.006f, a + 0.006f, 0.045f, 0.121f, 0xb8b4a4, 0xb8b4a4);
        }
    }
    mesh_set_detail(m, old);
    static const float PR[] = { 0.3f, 0.37f, 0.43f, 0.475f, 0.497f, 0.5f, 0.485f, 0.455f, 0.42f, 0.395f, 0.385f, 0.36f, 0.24f, 0.13f, 0.095f }, PH[] = { 0.145f, 0.16f, 0.19f, 0.235f, 0.285f, 0.325f, 0.36f, 0.378f, 0.378f, 0.36f, 0.33f, 0.27f, 0.21f, 0.2f, 0.22f };
    shape_lathe(m, 0.5f, 0, 0.5f, PR, PH, 15, 36, bowl, 0);
    static const float NR[] = { 0.1f, 0.075f, 0.062f, 0.058f, 0.068f, 0.06f, 0.04f, 0.03f }, NH[] = { 0.2f, 0.25f, 0.33f, 0.43f, 0.445f, 0.465f, 0.47f, 0.45f };
    shape_lathe(m, 0.5f, 0, 0.5f, NR, NH, 8, 16, bowl, 0);
    disc(m, 0.5f, 0.455f, 0.5f, 0.033f, 10, 0x2c2824);
}

void models_fountain(mesh *m, int kind, unsigned int seed)
{
    switch (kind) {
        case 0: round_basin(m, seed); break;
        case 1: lion_basin(m, seed); break;
        case 2: apse_basin(m, seed); break;
        default: great_bowl(m, seed); break;
    }
}
