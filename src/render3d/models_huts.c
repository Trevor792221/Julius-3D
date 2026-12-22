// The small houses: tents, shacks, hovels and casae
//
// One model for each of the game's pictures: every level has two on one tile and one of four homes together on a merged
// 2x2 house, each with its own layout. Tents are hides sewn from patches over crossed poles, shacks have a shaggy
// roof down to the ground, hovels a loaf of thatch on walls of dark fieldstone, casae plastered walls and tiles.
//
// The homes are built round the origin with their front towards +z, then turned and moved into place (settle).
// A city has hundreds of these: whatever is small is marked as detail, which is left out from afar.

#include "models_internal.h"

#define DARK 0x1c1510
#define PEBBLE 0xf8efd0
#define POT_RED 0xb8432c
#define POLE 0xe2bca4
#define CREAM 0xf6e6a6
#define HILL_STONE 0xd6d69c
#define TURF 0x6b8230

#define THATCHED(c) PATTERN_COLOR(PATTERN_THATCH, c)
#define ROCKY(c) PATTERN_COLOR(PATTERN_ROCK, c)
#define PLASTERED(c) PATTERN_COLOR(PATTERN_PLASTER, c)
#define TILED(c) PATTERN_COLOR(PATTERN_ROOF_TILES, c)
#define SANDY(c) PATTERN_COLOR(PATTERN_SAND, c)
#define CLOTH(c) PATTERN_COLOR(PATTERN_CLOTH, c)

// ---------------------------------------------------------------------------------------------
// Helpers

/** Turns what was added since `first` so that its front (+z) looks along (sin yaw, cos yaw), and moves it to (x, y, z) */
static void settle(mesh *m, int first, float yaw, float x, float y, float z)
{
    mesh_rotate(m, first, yaw, 0, 0);
    for (int i = first; i < m->count; i++) {
        m->v[i].x += x;
        m->v[i].y += y;
        m->v[i].z += z;
    }
}

static void disc(mesh *m, float x, float y, float z, float rx, float rz, int n, color_t c, unsigned int seed)
{
    for (int i = 0; i < n; i++) {
        float a0 = 2 * (float) M_PI * i / n, a1 = 2 * (float) M_PI * (i + 1) / n;
        float f0 = 0.78f + 0.22f * rnd(seed, i), f1 = 0.78f + 0.22f * rnd(seed, (i + 1) % n);
        mesh_tri_out(m, v3(x, y, z), v3(x + cosf(a0) * rx * f0, y, z + sinf(a0) * rz * f0),
            v3(x + cosf(a1) * rx * f1, y, z + sinf(a1) * rz * f1), v3(x, y - 1, z), c);
    }
}

/** Rough stone with a flat foot */
static void rock(mesh *m, float x, float y, float z, float r, float h, color_t c, unsigned int seed)
{
    vec3 lo[5], hi[5], in = v3(x, y + h * 0.3f, z);
    float turn = 6.28f * rnd(seed, 0);
    for (int i = 0; i < 5; i++) {
        float a = turn + 1.2566f * i, f = r * (0.8f + 0.35f * rnd(seed, i + 1));
        lo[i] = v3(x + cosf(a) * f, y, z + sinf(a) * f);
        hi[i] = v3(x + cosf(a) * f * 0.66f, y + h * (0.8f + 0.3f * rnd(seed, i + 7)), z + sinf(a) * f * 0.66f);
    }
    vec3 top = v3(x, y + h * 1.05f, z);
    for (int i = 0; i < 5; i++) {
        int j = (i + 1) % 5;
        mesh_quad_out(m, lo[i], lo[j], hi[j], hi[i], in, c);
        mesh_tri_out(m, hi[i], hi[j], top, in, c);
    }
}

/** Boulders at the (x, z) pairs, pale as in the game's pictures */
static void boulders(mesh *m, const float *xz, int count, float y, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float r = 0.032f + 0.022f * rnd(seed, i);
        rock(m, xz[2 * i], y, xz[2 * i + 1], r, r * 0.95f, PLASTERED(color_vary(0xecdfba, seed + (unsigned int) i, 0.09f)), seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

/** Red clay jars at the (x, z) pairs, every other one with a wide mouth */
static void jars(mesh *m, const float *xz, int count, float y, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float h = 0.085f + 0.03f * rnd(seed, i);
        float r[] = { h * 0.2f, h * 0.36f, h * 0.3f, h * 0.15f, h * 0.24f };
        float hh[] = { 0, h * 0.4f, h * 0.65f, h * 0.84f, h };
        shape_lathe(m, xz[2 * i], y, xz[2 * i + 1], r, hh, 5, 7, color_vary(POT_RED, seed + (unsigned int) i, 0.08f), 0);
        disc(m, xz[2 * i], y + h * 0.97f, xz[2 * i + 1], h * 0.24f, h * 0.24f, 6, DARK, seed);
    }
    mesh_set_detail(m, old);
}

/** Wide red bowls stacked on each other */
static void bowls(mesh *m, float x, float y, float z, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 2; i++) {
        float r[] = { 0.03f, 0.062f, 0.055f }, h[] = { 0, 0.03f, 0.042f };
        shape_lathe(m, x, y + 0.036f * i, z, r, h, 3, 8, color_vary(0xc8543c, seed + (unsigned int) i, 0.06f), 2);
    }
    mesh_set_detail(m, old);
}

/** Low line of pale stones along the points (x, z): a strip that shows from afar, the stones on it from close by */
static void pebble_line(mesh *m, const float (*pt)[2], int count, float width, unsigned int seed)
{
    color_t pale = PLASTERED(PEBBLE), side = PLASTERED(color_scale(PEBBLE, 0.72f));
    int n = 0;
    for (int k = 0; k + 1 < count; k++) {
        float dx = pt[k + 1][0] - pt[k][0], dz = pt[k + 1][1] - pt[k][1], len = sqrtf(dx * dx + dz * dz);
        if (len < 0.001f) {
            continue;
        }
        float nx = -dz / len * width / 2, nz = dx / len * width / 2, h = width * 0.55f;
        vec3 a = v3(pt[k][0], 0, pt[k][1]), b = v3(pt[k + 1][0], 0, pt[k + 1][1]), in = v3((a.x + b.x) / 2, 0, (a.z + b.z) / 2);
        vec3 al = v3(a.x + nx, 0, a.z + nz), bl = v3(b.x + nx, 0, b.z + nz), ar = v3(a.x - nx, 0, a.z - nz), br = v3(b.x - nx, 0, b.z - nz);
        vec3 at = v3(a.x, h, a.z), bt = v3(b.x, h, b.z);
        mesh_quad_out(m, al, bl, bt, at, in, side);
        mesh_quad_out(m, ar, br, bt, at, in, side);
        int old = mesh_set_detail(m, 1), stones = (int) (len / (width * 1.25f)) + 1;
        for (int i = 0; i < stones; i++, n++) {
            float t = (i + 0.5f) / stones, off = 0.3f * (rnd(seed, n) - 0.5f);
            float r = width * (0.52f + 0.26f * rnd(seed + 1, n));
            rock(m, a.x + dx * t + nx * off, 0, a.z + dz * t + nz * off, r, r * (0.95f + 0.4f * rnd(seed + 2, n)), color_vary(PEBBLE, seed + (unsigned int) n, 0.09f) | (pale & 0xff000000),
                seed + (unsigned int) n);
        }
        mesh_set_detail(m, old);
    }
}

/**
 * Knoll: `steps` rough courses of stone (or slopes of earth, if stepped is 0) up to a flat top at height h. The top is
 * `top` times as wide as the foot. Tufts of grass grow on it.
 */
static void knoll(mesh *m, float cx, float cz, float rx, float rz, float h, float top, int steps, int stepped, color_t stone,
    color_t cap, unsigned int seed)
{
    enum { N = 26 };
    float wobble[N];
    for (int i = 0; i < N; i++) {
        wobble[i] = 0.88f + 0.16f * rnd(seed, i);
    }
    vec3 in = v3(cx, -1, cz);
    for (int k = 0; k < steps; k++) {
        float f0 = 1 - (1 - top) * k / steps, f1 = 1 - (1 - top) * (k + 1) / steps, y0 = h * k / steps, y1 = h * (k + 1) / steps;
        for (int i = 0; i < N; i++) {
            int j = (i + 1) % N;
            float a0 = 2 * (float) M_PI * i / N, a1 = 2 * (float) M_PI * j / N;
            // the riser leans in a little, then a ledge
            float mid = stepped ? f0 - (f0 - f1) * 0.45f : f1;
            if (stepped) {
                // every course has its own outline and thickness
                y0 = h * (k + (k ? 0.5f * (rnd(seed + 8, k * N + i) - 0.5f) : 0)) / steps;
                y1 = h * (k + 1 + (k + 1 < steps ? 0.5f * (rnd(seed + 8, (k + 1) * N + i) - 0.5f) : 0)) / steps;
            }
            vec3 a = v3(cx + cosf(a0) * rx * wobble[i] * f0, y0, cz + sinf(a0) * rz * wobble[i] * f0);
            vec3 b = v3(cx + cosf(a1) * rx * wobble[j] * f0, y0, cz + sinf(a1) * rz * wobble[j] * f0);
            vec3 c = v3(cx + cosf(a1) * rx * wobble[j] * mid, y1, cz + sinf(a1) * rz * wobble[j] * mid);
            vec3 d = v3(cx + cosf(a0) * rx * wobble[i] * mid, y1, cz + sinf(a0) * rz * wobble[i] * mid);
            color_t tone = color_vary(stone, seed + (unsigned int) (k * N + i), stepped ? 0.09f : 0.05f);
            mesh_quad_out(m, a, b, c, d, in, stepped ? COBBLES(tone & 0xffffff) : (tone & 0xffffff) | (stone & 0xff000000));
            if (stepped) {
                vec3 e = v3(cx + cosf(a1) * rx * wobble[j] * f1, y1, cz + sinf(a1) * rz * wobble[j] * f1);
                vec3 f = v3(cx + cosf(a0) * rx * wobble[i] * f1, y1, cz + sinf(a0) * rz * wobble[i] * f1);
                int green = rnd(seed + 5, k * N + i) < 0.3f;
                mesh_quad_out(m, d, c, e, f, in, green ? PATTERN_COLOR(PATTERN_GRASS, TURF) : (color_scale(tone & 0xffffff, 1.06f) & 0xffffff) | (stone & 0xff000000));
            }
        }
    }
    for (int i = 0; i < N; i++) {
        int j = (i + 1) % N;
        float a0 = 2 * (float) M_PI * i / N, a1 = 2 * (float) M_PI * j / N;
        mesh_tri_out(m, v3(cx, h, cz), v3(cx + cosf(a0) * rx * wobble[i] * top, h, cz + sinf(a0) * rz * wobble[i] * top),
            v3(cx + cosf(a1) * rx * wobble[j] * top, h, cz + sinf(a1) * rz * wobble[j] * top), in, cap);
    }
    if (stepped) {
        // loose stones along the courses
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 64; i++) {
            int k = i % steps;
            float a = 6.283f * rnd(seed + 6, i), f = (1 - (1 - top) * (k + 0.6f) / steps) * 0.96f, r = 0.026f + 0.032f * rnd(seed + 7, i);
            rock(m, cx + cosf(a) * rx * 0.94f * f, h * k / steps, cz + sinf(a) * rz * 0.94f * f, r, h / steps * 1.1f,
                (color_vary(stone, seed + (unsigned int) i + 90, 0.14f) & 0xffffff) | (stone & 0xff000000), seed + (unsigned int) i);
        }
        mesh_set_detail(m, old);
    }
}

/** Worn ground in two tones */
static void worn(mesh *m, float x, float z, float rx, float rz, color_t c, unsigned int seed)
{
    disc(m, x, 0.004f, z, rx, rz, 11, SANDY(color_vary(c, seed, 0.04f)), seed);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float a = 6.283f * rnd(seed + 1, i), f = 0.6f * rnd(seed + 2, i);
        disc(m, x + cosf(a) * rx * f, 0.0055f + 0.0004f * i, z + sinf(a) * rz * f, rx * 0.34f, rz * 0.3f, 8,
            SANDY(color_scale(c, i & 1 ? 0.86f : 1.1f)), seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Tents

typedef struct {
    float front, back;   // half widths at both ends
    float half;          // half length
    float height;
    color_t hide, patch; // the hide and the pieces sewn on
    int patches;         // which of the 4 x 3 pieces of each side (from the back, from the ground up) are sewn on
    int shut;            // no opening: the front is hung with hide too
} tent_type;

/** Point of a tent's side (-1, 1): u from the back to the front, v from the ground to the ridge */
static vec3 tent_point(const tent_type *t, int side, float u, float v, unsigned int seed)
{
    float w = t->back + (t->front - t->back) * u;
    int joint = (int) (u * 4 + 0.5f) * 7 + (int) (v * 3 + 0.5f) + (side > 0 ? 60 : 0);
    if (u > 0.01f && u < 0.99f && v > 0.01f && v < 0.99f) {
        // the seams between the pieces run crooked
        u += 0.17f * (rnd(seed + 3, joint) - 0.5f);
        v += 0.2f * (rnd(seed + 4, joint) - 0.5f);
        w = t->back + (t->front - t->back) * u;
    }
    float lean = 0.24f * t->half, z = -t->half + 2 * t->half * u;
    float ridge = t->height * (1.06f - 0.12f * u - 0.09f * sinf((float) M_PI * u));
    int k = (int) (u * 4 + 0.5f) * 5 + (int) (v * 3 + 0.5f) + (side > 0 ? 40 : 0);
    // the hide sags between the poles
    float sag = 0.02f * sinf((float) M_PI * u) * sinf((float) M_PI * v) + (v > 0 && v < 1 ? 0.007f * (rnd(seed, k) - 0.5f) : 0);
    return v3(side * (w * (1 - v) - sag * 0.9f), ridge * v - sag * 0.5f, z - lean * v * (2 * u - 1));
}

static void tent(mesh *m, const tent_type *t, float x, float y, float z, float yaw, unsigned int seed)
{
    int first = m->count;
    vec3 in = v3(0, t->height * 0.3f, 0);
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 4; i++) {
            for (int k = 0; k < 3; k++) {
                vec3 p[4] = { tent_point(t, side, i / 4.0f, k / 3.0f, seed), tent_point(t, side, (i + 1) / 4.0f, k / 3.0f, seed),
                    tent_point(t, side, (i + 1) / 4.0f, (k + 1) / 3.0f, seed), tent_point(t, side, i / 4.0f, (k + 1) / 3.0f, seed) };
                color_t c = (t->patches >> (i + 4 * k)) & 1 ? t->patch : t->hide;
                c = color_vary(c, seed + (unsigned int) (i + 4 * k + 20 * side), 0.05f);
                mesh_quad_out(m, p[0], p[1], p[2], p[3], in, CLOTH(c));
                if (i == 3) {
                    // seen from inside, through the opening
                    mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(side * 5.0f, 5, 0), CLOTH(color_scale(t->hide, 0.45f)));
                }
            }
        }
        // the ends: the back is hung with hide, the front has a flap to each side of the opening
        for (int end = 0; end < 2; end++) {
            float u = (float) end;
            vec3 foot = tent_point(t, side, u, 0, seed), top = tent_point(t, side, u, 1, seed);
            vec3 mid = end && !t->shut ? v3_lerp(foot, v3(0, 0, foot.z), 0.42f) : v3(0, 0, foot.z);
            vec3 upper = end && !t->shut ? v3_lerp(mid, top, 0.86f) : top;
            color_t c = CLOTH(color_scale(t->hide, 0.82f));
            mesh_tri_out(m, foot, mid, upper, in, c);
            mesh_tri_out(m, foot, upper, top, in, c);
        }
    }
    if (!t->shut) {
        // the dark inside
        vec3 a = tent_point(t, -1, 0.7f, 0, seed), b = tent_point(t, 1, 0.7f, 0, seed), c = tent_point(t, 1, 0.7f, 1, seed);
        mesh_tri_out(m, v3(a.x * 0.86f, 0.001f, a.z), v3(b.x * 0.86f, 0.001f, b.z), v3(0, c.y * 0.84f, c.z), v3(0, 0.1f, -1), DARK);
    }
    // crossed poles at both ends, bare and pale, the ridge pole between them
    for (int end = 0; end < 2; end++) {
        for (int side = -1; side <= 1; side += 2) {
            vec3 foot = tent_point(t, side, (float) end, 0, seed), top = tent_point(t, side, (float) end, 1, seed);
            vec3 d = v3_sub(top, foot);
            foot.z += end ? 0.008f : -0.008f;
            top.z += end ? 0.008f : -0.008f;
            decor_beam(m, foot, v3_add(top, v3_scale(d, end ? 0.12f : 0.2f)), end ? 0.0095f : 0.007f, end ? POLE : 0x8a6a4c);
        }
    }
    int old = mesh_set_detail(m, 1);
    decor_beam(m, v3_add(tent_point(t, 1, 0, 1, seed), v3(0, 0.006f, -0.03f)), v3_add(tent_point(t, 1, 1, 1, seed), v3(0, 0.006f, 0.03f)), 0.006f, 0x6a4a32);
    // stones that hold the hide down
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 3; i++) {
            vec3 p = tent_point(t, side, 0.12f + 0.32f * i, 0, seed);
            rock(m, p.x + side * 0.012f, 0, p.z, 0.021f, 0.024f, ROCKY(color_vary(0xd8ceb0, seed + (unsigned int) i, 0.1f)), seed + (unsigned int) (i + 9));
        }
    }
    mesh_set_detail(m, old);
    settle(m, first, yaw, x, y, z);
}

#define EAST ((float) M_PI / 2)
#define DIAGONAL ((float) M_PI / 4)

static void tents(mesh *m, int pic, unsigned int seed)
{
    switch (pic) {
        case 0: {
            static const tent_type T = { 0.18f, 0.12f, 0.24f, 0.34f, 0x5c5648, 0xc4683e, 0xc40, 0 };
            static const float STONES[] = { 0.18f, 0.68f, 0.12f, 0.56f, 0.3f, 0.82f, 0.44f, 0.86f, 0.9f, 0.4f, 0.96f, 0.32f, 0.1f, 0.42f };
            static const float POTS[] = { 0.72f, 0.22f, 0.8f, 0.14f, 0.85f, 0.2f };
            worn(m, 0.55f, 0.58f, 0.42f, 0.38f, 0xd8b874, seed);
            tent(m, &T, 0.54f, 0, 0.56f, EAST, seed);
            boulders(m, STONES, 7, 0, seed);
            jars(m, POTS, 3, 0, seed);
            break;
        }
        case 1: {
            static const tent_type T = { 0.2f, 0.14f, 0.22f, 0.36f, 0x7a3c2a, 0x4c281c, 0x9a1, 0 };
            static const float STONES[] = { 0.1f, 0.82f, 0.2f, 0.88f, 0.28f, 0.76f, 0.16f, 0.66f, 0.8f, 0.24f };
            static const float POTS[] = { 0.24f, 0.6f, 0.32f, 0.54f, 0.86f, 0.2f };
            worn(m, 0.66f, 0.78f, 0.3f, 0.2f, 0xa8a070, seed);
            tent(m, &T, 0.52f, 0, 0.57f, 0.64f, seed);
            boulders(m, STONES, 5, 0, seed);
            jars(m, POTS, 3, 0, seed);
            break;
        }
        case 2: {
            static const tent_type T = { 0.21f, 0.2f, 0.25f, 0.4f, 0x74422e, 0x8c8a4c, 0xef6, 0 };
            static const float STONES[] = { 0.78f, 0.86f, 0.88f, 0.76f, 0.93f, 0.34f, 0.97f, 0.24f, 0.38f, 0.88f };
            static const float POTS[] = { 0.12f, 0.56f, 0.88f, 0.55f, 0.84f, 0.62f };
            worn(m, 0.46f, 0.8f, 0.3f, 0.16f, 0xe0b868, seed);
            tent(m, &T, 0.54f, 0, 0.48f, 0, seed);
            boulders(m, STONES, 5, 0, seed);
            jars(m, POTS, 3, 0, seed);
            break;
        }
        case 3: {
            static const tent_type T = { 0.21f, 0.18f, 0.27f, 0.38f, 0x9a9650, 0xc48262, 0xe60, 0 };
            static const float STONES[] = { 0.12f, 0.8f, 0.22f, 0.86f, 0.7f, 0.88f, 0.82f, 0.84f, 0.95f, 0.28f, 0.9f, 0.14f };
            static const float POTS[] = { 0.2f, 0.74f, 0.34f, 0.84f, 0.84f, 0.16f };
            worn(m, 0.62f, 0.76f, 0.34f, 0.2f, 0xd0b478, seed);
            tent(m, &T, 0.5f, 0, 0.53f, EAST, seed);
            boulders(m, STONES, 6, 0, seed);
            jars(m, POTS, 3, 0, seed);
            break;
        }
        case 4: {
            static const tent_type WHITE = { 0.2f, 0.18f, 0.19f, 0.34f, 0xeee4c6, 0xdc7c6c, 0xf00, 1 };
            static const tent_type ORANGE = { 0.2f, 0.16f, 0.24f, 0.4f, 0xb45a18, 0xb2a868, 0xf40, 0 };
            static const tent_type BLACK = { 0.2f, 0.13f, 0.22f, 0.4f, 0x33302c, 0x4a443a, 0x250, 0 };
            static const tent_type BROWN = { 0.21f, 0.19f, 0.21f, 0.38f, 0x5e4a30, 0xb8622e, 0xc80, 0 };
            static const float STONES[] = { 1.02f, 1.94f, 1.12f, 1.86f, 1.2f, 1.8f, 0.92f, 1.9f, 1.9f, 0.62f, 1.96f, 0.72f, 1.5f, 1.2f, 1.42f, 1.3f };
            static const float POTS[] = { 0.24f, 1.86f, 0.3f, 1.76f, 1.34f, 1.72f, 1.38f, 0.5f, 1.44f, 0.6f, 1.94f, 0.36f };
            knoll(m, 0.9f, 1.06f, 0.78f, 0.6f, 0.14f, 0.78f, 2, 1, ROCKY(0xd2cfae), SANDY(0xcbc89c), seed);
            tent(m, &WHITE, 0.86f, 0.14f, 1.0f, DIAGONAL + EAST, seed);
            tent(m, &ORANGE, 0.98f, 0, 0.34f, EAST, seed + 1);
            tent(m, &BLACK, 1.72f, 0, 0.44f, 0.64f, seed + 2);
            tent(m, &BROWN, 1.74f, 0, 1.72f, 0, seed + 3);
            boulders(m, STONES, 8, 0, seed);
            jars(m, POTS, 6, 0, seed);
            break;
        }
        default: {
            static const tent_type GREY = { 0.22f, 0.17f, 0.26f, 0.46f, 0x8a8460, 0xb0aa80, 0x6b2, 0 };
            static const tent_type ROSE = { 0.18f, 0.18f, 0.26f, 0.36f, 0x54483c, 0xd2604e, 0xff0, 0 };
            static const tent_type LIGHT = { 0.24f, 0.2f, 0.29f, 0.44f, 0xd8c898, 0x8a5236, 0x6e0, 0 };
            static const tent_type BROWN = { 0.24f, 0.23f, 0.32f, 0.38f, 0x5c5046, 0xa86c4c, 0xec0, 0 };
            static const float STONES[] = { 0.4f, 1.84f, 0.5f, 1.92f, 0.58f, 1.86f, 0.22f, 1.08f, 1.94f, 0.42f, 1.88f, 0.52f, 1.0f, 0.86f, 1.1f, 0.92f, 1.94f, 1.9f };
            static const float POTS[] = { 0.13f, 1.18f, 0.2f, 1.2f, 0.8f, 0.76f, 0.9f, 0.62f, 1.56f, 0.06f, 1.84f, 0.6f, 1.6f, 1.93f, 1.9f, 1.34f, 1.7f, 1.95f };
            worn(m, 1.0f, 0.9f, 0.5f, 0.34f, 0xb0a474, seed);
            // hay
            disc(m, 0.6f, 0.012f, 1.52f, 0.16f, 0.15f, 9, THATCHED(0xd8cc5c), seed + 6);
            disc(m, 1.58f, 0.012f, 0.8f, 0.14f, 0.13f, 9, THATCHED(0xe0d88c), seed + 7);
            tent(m, &GREY, 0.42f, 0, 0.52f, 0.5f, seed);
            tent(m, &ROSE, 0.88f, 0, 1.22f, EAST + 0.45f, seed + 1);
            tent(m, &LIGHT, 1.22f, 0, 0.44f, EAST - 0.1f, seed + 2);
            tent(m, &BROWN, 1.58f, 0, 1.6f, EAST, seed + 3);
            boulders(m, STONES, 9, 0, seed);
            jars(m, POTS, 9, 0, seed);
            break;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Shacks

/**
 * Shack: a shaggy thatch in strips over a low wall of sticks, the gable daubed with clay and a dark door in it.
 * w wide, `len` long, `wall` high at the eaves and h at the ridge.
 */
static void shack(mesh *m, float x, float y, float z, float yaw, float w, float len, float wall, float h, color_t straw, unsigned int seed)
{
    int first = m->count;
    float hw = w / 2, hl = len / 2, over = 0.035f;
    color_t daub = PLASTERED(0x9a8468), stick = 0xcdb698;
    mesh_box(m, -hw + 0.02f, 0, -hl, hw - 0.02f, wall + 0.02f, hl, PATTERN_COLOR(PATTERN_BOARDS, 0x4e3826), DARK);
    // the gables
    for (int end = -1; end <= 1; end += 2) {
        mesh_tri_out(m, v3(-hw + 0.02f, wall, end * hl), v3(hw - 0.02f, wall, end * hl), v3(0, h - 0.015f, end * hl), v3(0, 0, 0), daub);
    }
    mesh_quad_out(m, v3(-hw + 0.02f, 0, hl + 0.002f), v3(hw - 0.02f, 0, hl + 0.002f), v3(hw - 0.02f, wall + 0.02f, hl + 0.002f),
        v3(-hw + 0.02f, wall + 0.02f, hl + 0.002f), v3(0, 0, 0), daub);
    float dw = fminf(0.055f, w * 0.15f), dh = (wall + (h - wall) * 0.42f);
    mesh_quad_out(m, v3(-dw, 0, hl + 0.005f), v3(dw, 0, hl + 0.005f), v3(dw * 0.8f, dh, hl + 0.005f), v3(-dw * 0.8f, dh, hl + 0.005f), v3(0, 0, 0), DARK);
    // thatch, strip by strip, each a little longer or shorter and darker or lighter than the next
    int strips = (int) (len / 0.027f);
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < strips; i++) {
            int n = i + (side > 0 ? 100 : 0);
            float z0 = -hl - over + (len + 2 * over) * i / strips, z1 = -hl - over + (len + 2 * over) * (i + 1) / strips;
            float lift = 0.01f * rnd(seed, n), drop = 0.055f * rnd(seed + 1, n), mid = (h + wall) / 2 - 0.012f + lift;
            float t = 1 + (over + drop * 0.6f) / hw, ye = wall - (h - wall) * (t - 1);
            ye = ye < 0.012f ? 0.012f : ye;
            color_t c = THATCHED(color_scale(straw, 0.78f + 0.34f * rnd(seed + 2, n)));
            vec3 in = v3(0, 0, (z0 + z1) / 2);
            vec3 a = v3(side * hw * t, ye, z0), b = v3(side * hw * t, ye, z1);
            vec3 e = v3(side * hw * 0.52f, mid, z0), f = v3(side * hw * 0.52f, mid, z1);
            vec3 g = v3(0, h + lift, z0), k = v3(0, h + lift, z1);
            mesh_quad_out(m, a, b, f, e, in, c);
            mesh_quad_out(m, e, f, k, g, in, color_scale(c & 0xffffff, 1.07f) | (c & 0xff000000));
            // the ragged edge and the dark under it
            int old = mesh_set_detail(m, 1);
            mesh_quad_out(m, a, b, v3(b.x - side * 0.02f, ye - 0.018f, z1), v3(a.x - side * 0.02f, ye - 0.018f, z0), in, color_scale(straw, 0.5f));
            mesh_set_detail(m, old);
            if (i == 0 || i == strips - 1) {
                float ze = i ? z1 : z0;
                vec3 dn = v3(0, -0.03f, 0);
                mesh_quad_out(m, i ? b : a, i ? f : e, v3_add(i ? f : e, dn), v3_add(i ? b : a, dn), v3(0, 0, ze + (i ? -1 : 1)), color_scale(straw, 0.62f));
                mesh_quad_out(m, i ? f : e, i ? k : g, v3_add(i ? k : g, dn), v3_add(i ? f : e, dn), v3(0, 0, ze + (i ? -1 : 1)), color_scale(straw, 0.62f));
            }
        }
    }
    int old = mesh_set_detail(m, 1);
    // sticks that hold the eaves, bark off, and the crossed ones on the ridge
    int posts = (int) (len / 0.11f) + 1;
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i <= posts; i++) {
            float pz = -hl + len * i / posts;
            decor_beam(m, v3(side * (hw + 0.012f), 0, pz), v3(side * (hw - 0.004f), wall + 0.01f, pz + 0.01f * (rnd(seed + 3, i) - 0.5f)), 0.0065f, stick);
        }
    }
    int ties = (int) (len / 0.17f) + 1;
    for (int i = 0; i <= ties; i++) {
        float pz = -hl + len * i / ties;
        decor_beam(m, v3(-0.045f, h - 0.03f, pz), v3(0.028f, h + 0.045f, pz + 0.008f), 0.006f, 0xdccdb0);
        decor_beam(m, v3(0.045f, h - 0.03f, pz + 0.014f), v3(-0.028f, h + 0.045f, pz + 0.008f), 0.006f, 0x8a6a48);
    }
    // door posts, a bundle and a jar at the door
    decor_beam(m, v3(-dw - 0.01f, 0, hl + 0.01f), v3(-dw * 0.8f - 0.008f, dh, hl + 0.01f), 0.008f, 0x6e5238);
    decor_beam(m, v3(dw + 0.01f, 0, hl + 0.01f), v3(dw * 0.8f + 0.008f, dh, hl + 0.01f), 0.008f, 0x6e5238);
    decor_beam(m, v3(-dw - 0.01f, dh, hl + 0.01f), v3(dw + 0.01f, dh, hl + 0.01f), 0.009f, 0x8a6a48);
    shape_sack(m, dw + 0.055f, hl + 0.055f, 0, 0.05f, 0xf0e4d4);
    mesh_set_detail(m, old);
    float jar[2] = { dw + 0.02f, hl + 0.08f };
    jars(m, jar, 1, 0, seed + 4);
    settle(m, first, yaw, x, y, z);
}

/** A line with washing between two posts */
static void washing(mesh *m, float x0, float z0, float x1, float z1, float h, unsigned int seed)
{
    static const color_t CLOTHS[5] = { 0xf0cc20, 0xf4ecb0, 0xf0c81c, 0x2c62dc, 0xe8e2d0 };
    decor_beam(m, v3(x0, 0, z0), v3(x0, h + 0.03f, z0), 0.011f, 0xc49c80);
    decor_beam(m, v3(x1, 0, z1), v3(x1, h + 0.03f, z1), 0.011f, 0xc49c80);
    int old = mesh_set_detail(m, 1);
    decor_beam(m, v3(x0, h, z0), v3(x1, h, z1), 0.003f, 0xd8c8a0);
    mesh_set_detail(m, old);
    for (int i = 0; i < 4; i++) {
        float t0 = 0.1f + 0.22f * i, t1 = t0 + 0.17f, d = 0.09f + 0.04f * rnd(seed, i), wave = 0.012f * (rnd(seed + 1, i) - 0.5f);
        vec3 a = v3(x0 + (x1 - x0) * t0, h, z0 + (z1 - z0) * t0), b = v3(x0 + (x1 - x0) * t1, h, z0 + (z1 - z0) * t1);
        vec3 c = v3(b.x + wave, h - d, b.z + wave), e = v3(a.x - wave, h - d * 0.94f, a.z - wave);
        mesh_quad(m, a, b, c, e, CLOTH(CLOTHS[i]));
        mesh_quad(m, e, c, b, a, CLOTH(CLOTHS[i]));
    }
}

static void shacks(mesh *m, int pic, unsigned int seed)
{
    const color_t straw = color_vary(0xc48a54, seed, 0.05f), brown = color_vary(0x96663e, seed, 0.05f);
    switch (pic) {
        case 0: {
            static const float NORTH[][2] = { { 0.2f, 0.06f }, { 0.6f, 0.05f }, { 0.97f, 0.06f } };
            static const float SOUTH[][2] = { { 0.03f, 0.86f }, { 0.4f, 0.95f }, { 0.95f, 0.95f } };
            worn(m, 0.5f, 0.84f, 0.44f, 0.12f, 0xb4a878, seed);
            pebble_line(m, NORTH, 3, 0.045f, seed);
            pebble_line(m, SOUTH, 3, 0.022f, seed + 1);
            shack(m, 0.54f, 0, 0.5f, EAST, 0.44f, 0.52f, 0.075f, 0.36f, straw, seed);
            break;
        }
        case 1: {
            static const float RING[][2] = { { 0.6f, 0.05f }, { 0.06f, 0.08f }, { 0.05f, 0.88f }, { 0.12f, 0.95f }, { 0.6f, 0.95f } };
            static const float REST[][2] = { { 0.6f, 0.05f }, { 0.94f, 0.08f }, { 0.95f, 0.6f } };
            worn(m, 0.74f, 0.74f, 0.22f, 0.2f, 0xb8a87c, seed);
            pebble_line(m, RING, 5, 0.04f, seed);
            pebble_line(m, REST, 3, 0.022f, seed + 1);
            shack(m, 0.51f, 0, 0.5f, DIAGONAL, 0.42f, 0.46f, 0.08f, 0.38f, straw, seed);
            break;
        }
        case 2: {
            static const float RING[][2] = { { 0.7f, 0.06f }, { 0.3f, 0.05f }, { 0.07f, 0.12f }, { 0.05f, 0.8f }, { 0.12f, 0.92f }, { 0.62f, 0.95f } };
            static const float REST[][2] = { { 0.84f, 0.05f }, { 0.97f, 0.12f } };
            worn(m, 0.5f, 0.86f, 0.3f, 0.09f, 0xc0a878, seed);
            pebble_line(m, RING, 6, 0.046f, seed);
            pebble_line(m, REST, 2, 0.04f, seed + 1);
            shack(m, 0.6f, 0, 0.46f, 0, 0.42f, 0.72f, 0.1f, 0.37f, brown, seed);
            break;
        }
        case 3: {
            static const float RING[][2] = { { 0.55f, 0.05f }, { 0.12f, 0.06f }, { 0.05f, 0.4f }, { 0.06f, 0.82f }, { 0.2f, 0.94f }, { 0.9f, 0.95f } };
            pebble_line(m, RING, 6, 0.042f, seed);
            worn(m, 0.66f, 0.84f, 0.26f, 0.1f, 0xc0b084, seed);
            // two lengths of roof, the front one a little lower
            shack(m, 0.66f, 0, 0.4f, EAST + 0.42f, 0.4f, 0.42f, 0.1f, 0.38f, brown, seed);
            shack(m, 0.4f, 0, 0.52f, EAST + 0.42f - (float) M_PI, 0.4f, 0.3f, 0.07f, 0.345f, brown, seed + 1);
            break;
        }
        case 4: {
            static const float RING[][2] = { { 0.06f, 1.4f }, { 0.12f, 1.68f }, { 0.36f, 1.86f }, { 0.8f, 1.88f }, { 1.3f, 1.86f }, { 1.62f, 1.8f },
                { 1.82f, 1.62f }, { 1.88f, 1.2f }, { 1.93f, 0.78f } };
            static const float STONES[] = { 1.2f, 1.56f, 1.28f, 1.52f, 1.36f, 1.5f, 1.44f, 1.42f, 0.52f, 1.56f, 0.46f, 1.5f, 0.56f, 1.64f, 0.5f, 1.44f };
            knoll(m, 0.84f, 0.98f, 0.74f, 0.74f, 0.13f, 0.66f, 2, 0, SANDY(0xc8a880), SANDY(0xd2b08a), seed);
            pebble_line(m, RING, 9, 0.055f, seed);
            shack(m, 0.58f, 0.08f, 0.44f, 0.12f, 0.44f, 0.58f, 0.13f, 0.44f, brown, seed);
            shack(m, 0.56f, 0.09f, 1.1f, EAST + DIAGONAL, 0.4f, 0.46f, 0.12f, 0.36f, straw, seed + 1);
            shack(m, 1.2f, 0.1f, 0.84f, DIAGONAL, 0.46f, 0.4f, 0.12f, 0.46f, brown, seed + 2);
            shack(m, 1.64f, 0, 0.42f, EAST, 0.42f, 0.56f, 0.08f, 0.38f, straw, seed + 3);
            washing(m, 0.6f, 1.5f, 0.98f, 1.12f, 0.25f, seed);
            boulders(m, STONES, 8, 0, seed);
            bowls(m, 0.46f, 0.02f, 1.62f, seed);
            bowls(m, 1.14f, 0, 0.12f, seed + 1);
            break;
        }
        default: {
            static const float RING[][2] = { { 0.1f, 1.3f }, { 0.09f, 1.6f }, { 0.24f, 1.8f }, { 0.6f, 1.89f }, { 1.3f, 1.9f } };
            static const float REST[][2] = { { 1.4f, 1.93f }, { 1.93f, 1.94f }, { 1.95f, 1.2f } };
            static const float STONES[] = { 1.6f, 0.94f, 1.74f, 0.98f, 1.5f, 0.98f, 1.88f, 1.02f, 1.9f, 1.84f };
            static const float POTS[] = { 1.84f, 0.74f };
            knoll(m, 0.8f, 1.12f, 0.7f, 0.72f, 0.16f, 0.6f, 2, 0, SANDY(0xcaa884), SANDY(0xd6b48c), seed);
            pebble_line(m, RING, 5, 0.05f, seed);
            pebble_line(m, REST, 3, 0.024f, seed + 1);
            shack(m, 0.72f, 0, 0.38f, EAST, 0.46f, 0.68f, 0.13f, 0.46f, straw, seed);
            shack(m, 0.92f, 0.15f, 1.12f, -0.1f, 0.46f, 0.54f, 0.13f, 0.42f, brown, seed + 1);
            shack(m, 1.6f, 0, 0.5f, EAST - 0.24f, 0.46f, 0.6f, 0.13f, 0.46f, straw, seed + 2);
            shack(m, 1.7f, 0, 1.52f, 0, 0.42f, 0.66f, 0.09f, 0.36f, brown, seed + 3);
            bowls(m, 0.28f, 0.02f, 0.96f, seed);
            bowls(m, 0.36f, 0.04f, 1.2f, seed + 1);
            boulders(m, STONES, 5, 0, seed);
            jars(m, POTS, 1, 0, seed);
            washing(m, 1.18f, 0.98f, 1.42f, 0.86f, 0.16f, seed);
            break;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Hovels

/**
 * Hovel: walls of dark blue-grey fieldstone under a thick loaf of thatch with a smoke hole in the side.
 * w wide, len long (the ridge runs along it), the door in the front if `door`; hole: 0 = none, 1 = in the
 * right side (+x), 2 = in the left side (-x), 3 = in the front.
 */
static void hovel(mesh *m, float x, float y, float z, float yaw, float w, float len, int door, int hole, unsigned int seed)
{
    int first = m->count;
    float hw = w / 2, hl = len / 2, wall = 0.18f, roof = 0.29f;
    color_t stone = color_vary(0x5e606e, seed, 0.05f);
    mesh_box(m, -hw, 0, -hl, hw, wall, hl, ROCKY(stone), ROCKY(stone));
    int old = mesh_set_detail(m, 1);
    // the stones of the walls in two courses, standing out unevenly
    for (int f = 0; f < 4; f++) {
        float half = f & 1 ? hl : hw, at = f & 1 ? hw : hl;
        int n = (int) (half * 2 / 0.085f);
        for (int k = 0; k < 2; k++) {
            for (int i = 0; i < n; i++) {
                int q = f * 40 + k * 20 + i;
                float s = -half + 2 * half * (i + (k ? 0.5f : 0.35f) + 0.2f * rnd(seed, q)) / n, out = 0.008f + 0.016f * rnd(seed + 1, q);
                if (f == 0 && door && fabsf(s) < 0.085f) {
                    continue;
                }
                float hs = half / n * 0.86f, y0 = 0.005f + k * 0.085f, y1 = y0 + 0.07f + 0.012f * rnd(seed + 2, q);
                color_t c = ROCKY(color_scale(stone, 0.8f + 0.65f * rnd(seed + 3, q)));
                vec3 p[8];
                for (int v = 0; v < 8; v++) {
                    float ss = s + (v & 1 ? hs : -hs) * (v & 4 ? 0.8f : 1), yy = v & 2 ? y1 - (v & 4 ? 0.01f : 0) : y0 + (v & 4 ? 0.01f : 0);
                    float d = at + (v & 4 ? out : 0);
                    p[v] = f == 0 ? v3(ss, yy, d) : f == 1 ? v3(d, yy, ss) : f == 2 ? v3(ss, yy, -d) : v3(-d, yy, ss);
                }
                vec3 in = v3_scale(v3_add(p[0], p[3]), 0.5f);
                mesh_quad_out(m, p[4], p[5], p[7], p[6], in, c);
                mesh_quad_out(m, p[2], p[3], p[7], p[6], in, c);
                mesh_quad_out(m, p[0], p[2], p[6], p[4], in, c);
                mesh_quad_out(m, p[1], p[3], p[7], p[5], in, c);
            }
        }
    }
    mesh_set_detail(m, old);
    if (door) {
        mesh_quad_out(m, v3(-0.07f, 0, hl + 0.006f), v3(0.07f, 0, hl + 0.006f), v3(0.07f, wall, hl + 0.006f), v3(-0.07f, wall, hl + 0.006f), v3(0, 0, 0), DARK);
        disc(m, 0, 0.005f, hl + 0.09f, 0.12f, 0.08f, 8, SANDY(0xe8c89c), seed);
    }
    // the loaf
    enum { SIDES = 30, RINGS = 7 };
    static const float SX[RINGS] = { 0.84f, 0.98f, 1.0f, 0.93f, 0.8f, 0.52f, 0.0f };
    static const float SZ[RINGS] = { 0.84f, 0.98f, 1.0f, 0.94f, 0.85f, 0.74f, 0.6f };
    static const float SY[RINGS] = { 0.04f, -0.04f, 0.16f, 0.5f, 0.82f, 0.99f, 1.02f };
    static const float TONE[RINGS] = { 0.5f, 1.14f, 1.12f, 0.98f, 0.84f, 0.76f, 0.76f };
    color_t straw = color_vary(0xdaa25e, seed + 4, 0.04f);
    vec3 p[RINGS][SIDES], n[RINGS][SIDES];
    float ox = hw + 0.04f, oz = hl + 0.04f;
    for (int k = 0; k < RINGS; k++) {
        for (int i = 0; i < SIDES; i++) {
            float a = 2 * (float) M_PI * i / SIDES, c = cosf(a), s = sinf(a);
            float px = (c < 0 ? -1 : 1) * powf(fabsf(c), 0.5f), pz = (s < 0 ? -1 : 1) * powf(fabsf(s), 0.5f);
            float shag = k == 1 ? 0.036f * (rnd(seed + 5, i) - 0.5f) : 0, puff = 1 + 0.05f * (rnd(seed + 6, k * SIDES + i) - 0.5f);
            p[k][i] = v3(px * ox * SX[k] * puff, wall + roof * SY[k] + shag, pz * oz * SZ[k] * puff);
            float up = k <= 1 ? 0.05f : k == 2 ? 0.25f : k == 3 ? 0.6f : k == 4 ? 1.1f : 2.6f;
            n[k][i] = v3_normalize(v3(c * fabsf(c) * 1.1f + c * 0.3f, up, s * fabsf(s) * 1.1f + s * 0.3f));
        }
    }
    for (int k = 0; k < RINGS - 1; k++) {
        for (int i = 0; i < SIDES; i++) {
            int j = (i + 1) % SIDES;
            color_t c = THATCHED(color_scale(straw, TONE[k] * (0.78f + 0.4f * rnd(seed + 7, i + (k > 3 ? 30 : 0)))));
            mesh_quad_smooth(m, p[k][i], p[k + 1][i], p[k + 1][j], p[k][j], n[k][i], n[k + 1][i], n[k + 1][j], n[k][j], c);
        }
    }
    if (hole) {
        // a dark hole with the straw pressed back round it
        float hy = wall + roof * 0.48f, r = 0.034f;
        for (int i = 0; i < 8; i++) {
            float a0 = 6.2832f * i / 8, a1 = 6.2832f * (i + 1) / 8;
            for (int k = 0; k < 2; k++) {
                float rr = k ? r * 1.45f : r, d = k ? 0.004f : 0.012f;
                vec3 q[3] = { v3(0, hy, 0), v3(cosf(a0) * rr, hy + sinf(a0) * rr, 0), v3(cosf(a1) * rr, hy + sinf(a1) * rr, 0) };
                for (int v = 0; v < 3; v++) {
                    float at = (hole == 3 ? oz : ox) * 0.985f + d - (q[v].y - hy) * 0.25f, along = q[v].x;
                    q[v] = hole == 3 ? v3(along, q[v].y, at) : v3(hole == 1 ? at : -at, q[v].y, along);
                }
                mesh_tri_out(m, q[0], q[1], q[2], v3(0, hy, 0), k ? color_scale(straw, 0.7f) : DARK);
            }
        }
    }
    settle(m, first, yaw, x, y, z);
}

/** Steps of pale slabs, `count` of them from (x, z) at the foot up to height h, climbing towards -(sin yaw, cos yaw) */
static void slab_steps(mesh *m, float x, float z, float yaw, float w, float run, float y0, float h, int count, unsigned int seed)
{
    int first = m->count;
    for (int i = 0; i < count; i++) {
        float zf = -run * i / count, top = (h - y0) * (i + 1) / count;
        color_t c = ROCKY(color_vary(0xdcd8b2, seed + (unsigned int) i, 0.06f));
        mesh_box(m, -w / 2, 0, -run - 0.02f, w / 2, top, zf, color_scale(c & 0xffffff, 0.66f) | (c & 0xff000000), c);
    }
    settle(m, first, yaw, x, y0, z);
}

/** Thin stakes along a line */
static void stakes(mesh *m, float x0, float z0, float x1, float z1, float y, int count, float h)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0, x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t;
        decor_beam(m, v3(x, y, z), v3(x + 0.004f, y + h, z), 0.011f, 0x5e3022);
    }
    mesh_set_detail(m, old);
}

static void hovels(mesh *m, int pic, unsigned int seed)
{
    switch (pic) {
        case 0: {
            static const float A[][2] = { { 0.3f, 0.05f }, { 0.96f, 0.05f } };
            static const float B[][2] = { { 0.05f, 0.5f }, { 0.05f, 0.95f }, { 0.5f, 0.95f } };
            static const float C[][2] = { { 0.95f, 0.5f }, { 0.95f, 0.95f } };
            pebble_line(m, A, 2, 0.05f, seed);
            pebble_line(m, B, 3, 0.036f, seed + 1);
            pebble_line(m, C, 2, 0.036f, seed + 2);
            hovel(m, 0.47f, 0, 0.5f, 0.62f, 0.44f, 0.44f, 1, 0, seed);
            break;
        }
        case 1: {
            static const float A[][2] = { { 0.08f, 0.68f }, { 0.12f, 0.92f }, { 0.94f, 0.95f }, { 0.95f, 0.14f } };
            pebble_line(m, A, 4, 0.036f, seed);
            worn(m, 0.62f, 0.84f, 0.32f, 0.1f, 0xc8b888, seed);
            hovel(m, 0.54f, 0, 0.44f, EAST - 0.2f, 0.52f, 0.44f, 0, 3, seed);
            bowls(m, 0.2f, 0, 0.64f, seed);
            break;
        }
        case 2: {
            static const float A[][2] = { { 0.12f, 0.9f }, { 0.22f, 0.95f } };
            static const float B[][2] = { { 0.95f, 0.94f }, { 0.95f, 0.1f } };
            pebble_line(m, A, 2, 0.04f, seed);
            pebble_line(m, B, 2, 0.05f, seed + 1);
            hovel(m, 0.55f, 0, 0.5f, 0, 0.45f, 0.62f, 1, 1, seed);
            bowls(m, 0.88f, 0, 0.36f, seed);
            break;
        }
        default: {
            static const float A[][2] = { { 0.95f, 0.98f }, { 0.94f, 0.8f }, { 0.86f, 0.66f } };
            static const float B[][2] = { { 0.95f, 0.42f }, { 0.95f, 0.26f } };
            static const float POTS[] = { 0.46f, 0.88f };
            pebble_line(m, A, 3, 0.042f, seed);
            pebble_line(m, B, 2, 0.05f, seed + 1);
            hovel(m, 0.52f, 0, 0.5f, EAST, 0.46f, 0.58f, 0, 2, seed);
            jars(m, POTS, 1, 0, seed);
            break;
        }
        case 4: {
            static const float STONES[] = { 1.82f, 0.56f, 1.88f, 0.44f, 1.92f, 0.36f, 1.3f, 1.86f, 1.36f, 1.92f, 0.5f, 1.94f };
            static const float POTS[] = { 1.72f, 0.12f, 1.78f, 0.62f }, POT[] = { 0.98f, 1.24f };
            knoll(m, 1.0f, 1.02f, 0.72f, 0.74f, 0.2f, 0.74f, 3, 1, ROCKY(HILL_STONE), ROCKY(0xc6c69a), seed);
            knoll(m, 0.72f, 0.66f, 0.52f, 0.54f, 0.36f, 0.76f, 4, 1, ROCKY(HILL_STONE), ROCKY(0xc6c69a), seed + 1);
            slab_steps(m, 0.88f, 1.16f, DIAGONAL, 0.34f, 0.22f, 0.2f, 0.36f, 4, seed);
            stakes(m, 1.24f, 1.36f, 1.46f, 1.18f, 0.18f, 3, 0.13f);
            hovel(m, 0.36f, 0, 1.64f, DIAGONAL - 0.12f, 0.4f, 0.36f, 1, 0, seed);
            hovel(m, 0.68f, 0.34f, 0.5f, DIAGONAL - 0.1f, 0.44f, 0.4f, 1, 0, seed + 1);
            hovel(m, 1.32f, 0.2f, 0.78f, EAST - 0.28f, 0.44f, 0.38f, 0, 3, seed + 2);
            hovel(m, 1.66f, 0, 1.62f, 0.1f, 0.4f, 0.44f, 1, 1, seed + 3);
            jars(m, POT, 1, 0.2f, seed);
            jars(m, POTS, 2, 0, seed + 1);
            boulders(m, STONES, 6, 0, seed);
            break;
        }
        case 5: {
            static const float STONES[] = { 1.34f, 1.7f, 1.42f, 1.74f, 1.5f, 1.8f, 1.56f, 1.86f };
            static const float POTS[] = { 1.22f, 1.68f, 1.72f, 1.36f }, POT[] = { 1.2f, 0.86f };
            knoll(m, 1.0f, 1.0f, 0.74f, 0.74f, 0.34f, 0.66f, 5, 1, ROCKY(HILL_STONE), ROCKY(0xbfc48c), seed);
            slab_steps(m, 1.55f, 1.55f, DIAGONAL, 0.26f, 0.36f, 0, 0.35f, 7, seed);
            hovel(m, 0.52f, 0, 1.68f, DIAGONAL, 0.42f, 0.4f, 0, 0, seed);
            hovel(m, 0.66f, 0.3f, 1.06f, DIAGONAL - 0.2f, 0.5f, 0.4f, 0, 3, seed + 1);
            hovel(m, 0.74f, 0.3f, 0.46f, DIAGONAL, 0.42f, 0.4f, 0, 0, seed + 2);
            hovel(m, 1.68f, 0, 0.42f, 0.1f, 0.42f, 0.54f, 1, 1, seed + 3);
            stakes(m, 0.98f, 0.72f, 1.3f, 0.66f, 0.33f, 5, 0.1f);
            jars(m, POT, 1, 0.34f, seed);
            jars(m, POTS, 2, 0, seed + 1);
            boulders(m, STONES, 4, 0, seed);
            break;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Casae

/** Something in a wall of a cottage: face 0 = front (+z), 1 = right (+x), 2 = back, 3 = left; at from -1 to 1 along it */
typedef struct {
    int face;
    float at;
    char kind; // d = door, w = window, a = tall arched window
} opening;

static void on_wall(mesh *m, int face, float hw, float hl, float s, float half, float y0, float y1, float d, color_t c)
{
    vec3 p[4];
    for (int i = 0; i < 4; i++) {
        float ss = s + (i == 1 || i == 2 ? half : -half), y = i >= 2 ? y1 : y0;
        p[i] = face == 0 ? v3(ss, y, hl + d) : face == 1 ? v3(hw + d, y, ss) : face == 2 ? v3(ss, y, -hl - d) : v3(-hw - d, y, ss);
    }
    mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(face == 0 || face == 2 ? s : 0, y0, face == 0 || face == 2 ? 0 : s), c);
}

/** Cottage: stained plaster over rubble, w (x) by len (z), h high to the eaves, a tiled roof that rises by `rise` */
static void cottage(mesh *m, float x, float y, float z, float yaw, float w, float len, float h, shape_roof_type roof_type, float rise,
    color_t tiles, const opening *in, int count, unsigned int seed)
{
    int first = m->count;
    float hw = w / 2, hl = len / 2;
    color_t wall = PLASTERED(color_vary(CREAM, seed, 0.03f)), sill = 0xf6f2e4;
    mesh_box(m, -hw, y > 0 ? -0.1f : 0, -hl, hw, h, hl, wall, wall);
    int old = mesh_set_detail(m, 1);
    for (int face = 0; face < 4; face++) {
        float half = face & 1 ? hl : hw;
        // damp at the foot, patches where the plaster is off or new
        for (int i = 0; i < 9; i++) {
            static const color_t STAIN[4] = { 0xc6b874, 0xfff6cc, 0xb09a62, 0xdccb88 };
            int q = face * 20 + i;
            float hs = half * (0.08f + 0.12f * rnd(seed + 1, q)), s = (half - hs) * (2 * rnd(seed + 2, q) - 1);
            float y0 = i < 4 ? 0 : (h - 0.09f) * rnd(seed + 3, q), y1 = y0 + 0.03f + 0.05f * rnd(seed + 4, q);
            on_wall(m, face, hw, hl, s, hs, y0, y1, 0.0015f + 0.0002f * i, PLASTERED(STAIN[(q + i) & 3]));
        }
        // the shade under the eaves
        if (roof_type == SHAPE_ROOF_GABLE_Z ? !(face & 1) : roof_type == SHAPE_ROOF_GABLE_X && (face & 1)) {
            continue;
        }
        on_wall(m, face, hw, hl, 0, half, h - 0.022f, h, 0.004f, color_scale(CREAM, 0.62f));
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < count; i++) {
        float half = in[i].face & 1 ? hl : hw, s = in[i].at * half;
        if (in[i].kind == 'd') {
            float top = fminf(h * 0.74f, 0.24f);
            on_wall(m, in[i].face, hw, hl, s, 0.046f, 0, top, 0.006f, PATTERN_COLOR(PATTERN_WOOD, 0x4a3226));
            old = mesh_set_detail(m, 1);
            on_wall(m, in[i].face, hw, hl, s, 0.058f, 0, top + 0.014f, 0.0045f, 0x8c7454);
            on_wall(m, in[i].face, hw, hl, s, 0.004f, 0.01f, top - 0.01f, 0.008f, DARK);
            on_wall(m, in[i].face, hw, hl, s, 0.07f, 0, 0.022f, 0.03f, ROCKY(0xe0d8bc));
            mesh_set_detail(m, old);
        } else {
            float hs = in[i].kind == 'a' ? 0.034f : 0.032f, y0 = h * (in[i].kind == 'a' ? 0.3f : 0.42f), y1 = h * (in[i].kind == 'a' ? 0.72f : 0.74f);
            on_wall(m, in[i].face, hw, hl, s, hs, y0, y1, 0.006f, WINDOW);
            if (in[i].kind == 'a') {
                on_wall(m, in[i].face, hw, hl, s, hs * 0.7f, y1, y1 + 0.016f, 0.006f, WINDOW);
            }
            old = mesh_set_detail(m, 1);
            on_wall(m, in[i].face, hw, hl, s, hs + 0.009f, y0 - 0.008f, y1 + 0.008f, 0.0045f, 0xc8b88a);
            // a worn white sill
            on_wall(m, in[i].face, hw, hl, s, hs + 0.014f, y0 - 0.022f, y0 - 0.002f, 0.012f, sill);
            on_wall(m, in[i].face, hw, hl, s - hs - 0.006f, 0.006f, y0, y1, 0.009f, sill);
            mesh_set_detail(m, old);
        }
    }
    shape_roof(m, -hw, -hl, hw, hl, h, rise, roof_type, 0.05f, TILED(color_vary(tiles, seed + 5, 0.03f)), wall);
    settle(m, first, yaw, x, y, z);
}

/** Low kerb of dressed white stone along the points */
static void kerb(mesh *m, const float (*pt)[2], int count, float width, float h, color_t c, unsigned int seed)
{
    for (int k = 0; k + 1 < count; k++) {
        float dx = pt[k + 1][0] - pt[k][0], dz = pt[k + 1][1] - pt[k][1], len = sqrtf(dx * dx + dz * dz);
        int first = m->count, blocks = (int) (len / 0.13f) + 1;
        mesh_box(m, -width / 2, 0, -len / 2 - width / 2, width / 2, h, len / 2 + width / 2, ROCKY(color_scale(c, 0.8f)), ROCKY(c));
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < blocks; i++) {
            float z0 = -len / 2 + len * i / blocks;
            mesh_box(m, -width / 2 - 0.004f, 0, z0 + 0.006f, width / 2 + 0.004f, h + 0.006f + 0.006f * rnd(seed, i + k * 30), z0 + len / blocks - 0.006f,
                ROCKY(color_vary(color_scale(c, 0.88f), seed + (unsigned int) (i + k * 30), 0.07f)), ROCKY(color_vary(c, seed + (unsigned int) (i + k * 30), 0.05f)));
        }
        mesh_set_detail(m, old);
        settle(m, first, atan2f(dx, dz), (pt[k][0] + pt[k + 1][0]) / 2, 0, (pt[k][1] + pt[k + 1][1]) / 2);
    }
}

static void casae(mesh *m, int pic, unsigned int seed)
{
    static const color_t ORANGE = 0xd4683c, BROWN = 0xa8583a, LIGHT = 0xd27c50;
    switch (pic) {
        case 0: {
            static const opening IN[] = { { 0, 0.2f, 'd' }, { 1, 0.05f, 'w' }, { 2, 0, 'w' }, { 3, 0.2f, 'w' } };
            static const float STONES[] = { 0.08f, 0.94f, 0.14f, 0.9f, 0.1f, 0.78f, 0.22f, 0.94f, 0.92f, 0.86f, 0.95f, 0.76f, 0.88f, 0.94f, 0.95f, 0.6f, 0.94f, 0.5f,
                0.95f, 0.32f, 0.96f, 0.1f, 0.94f, 0.2f };
            static const float SLABS[] = { 0.42f, 0.86f, 0.52f, 0.9f, 0.6f, 0.84f, 0.7f, 0.92f, 0.5f, 0.8f, 0.66f, 0.8f };
            worn(m, 0.52f, 0.86f, 0.4f, 0.12f, 0xdccca0, seed);
            cottage(m, 0.5f, 0, 0.5f, 0, 0.46f, 0.46f, 0.32f, SHAPE_ROOF_HIP, 0.22f, ORANGE, IN, 4, seed);
            boulders(m, STONES, 12, 0, seed);
            boulders(m, SLABS, 6, -0.02f, seed + 1);
            break;
        }
        case 1: {
            static const opening IN[] = { { 1, -0.35f, 'd' }, { 0, -0.2f, 'w' }, { 2, 0, 'w' }, { 3, 0.3f, 'w' } };
            static const float STONES[] = { 0.06f, 0.88f, 0.12f, 0.93f, 0.9f, 0.9f, 0.94f, 0.8f, 0.93f, 0.7f, 0.95f, 0.6f, 0.94f, 0.5f, 0.95f, 0.38f, 0.93f, 0.28f, 0.95f, 0.18f,
                0.8f, 0.95f, 0.88f, 0.96f };
            worn(m, 0.44f, 0.86f, 0.38f, 0.1f, 0xb8a474, seed);
            worn(m, 0.9f, 0.6f, 0.09f, 0.34f, 0xdcd0ac, seed + 1);
            cottage(m, 0.53f, 0, 0.47f, 0.12f, 0.42f, 0.54f, 0.31f, SHAPE_ROOF_HIP, 0.2f, BROWN, IN, 4, seed);
            boulders(m, STONES, 12, 0, seed);
            break;
        }
        case 2: {
            static const opening IN[] = { { 1, -0.72f, 'w' }, { 1, -0.12f, 'd' }, { 1, 0.58f, 'w' }, { 0, 0, 'w' }, { 3, 0.4f, 'w' }, { 3, -0.4f, 'w' }, { 2, 0, 'w' } };
            static const float WALL[][2] = { { 0.1f, 0.56f }, { 0.14f, 0.9f }, { 0.86f, 0.95f }, { 0.95f, 0.1f } };
            static const float STONES[] = { 0.06f, 0.72f, 0.07f, 0.86f, 0.2f, 0.97f, 0.36f, 0.97f };
            kerb(m, WALL, 4, 0.045f, 0.045f, 0xf4f0e2, seed);
            worn(m, 0.84f, 0.5f, 0.08f, 0.34f, 0xc8b888, seed);
            cottage(m, 0.52f, 0, 0.47f, 0.1f, 0.42f, 0.66f, 0.31f, SHAPE_ROOF_GABLE_Z, 0.2f, LIGHT, IN, 7, seed);
            boulders(m, STONES, 4, 0, seed);
            break;
        }
        case 3: {
            static const opening IN[] = { { 0, -0.68f, 'a' }, { 0, -0.1f, 'w' }, { 0, 0.42f, 'a' }, { 0, 0.82f, 'w' }, { 1, 0.35f, 'd' }, { 1, -0.4f, 'a' },
                { 2, -0.5f, 'w' }, { 2, 0.4f, 'w' }, { 3, 0, 'w' } };
            static const float WALL[][2] = { { 0.05f, 0.95f }, { 0.95f, 0.95f }, { 0.95f, 0.3f } };
            static const float REST[][2] = { { 0.95f, 0.06f }, { 0.7f, 0.05f } };
            kerb(m, WALL, 3, 0.045f, 0.045f, 0xf4f0e2, seed);
            kerb(m, REST, 2, 0.04f, 0.04f, 0xf4f0e2, seed + 1);
            cottage(m, 0.45f, 0, 0.55f, 0, 0.76f, 0.46f, 0.35f, SHAPE_ROOF_HIP, 0.19f, LIGHT, IN, 9, seed);
            // the whitewashed chimney
            mesh_box(m, 0.245f, 0.45f, 0.465f, 0.315f, 0.62f, 0.535f, PLASTERED(0xc4ccb4), PLASTERED(0xd8dcc8));
            mesh_box(m, 0.235f, 0.6f, 0.455f, 0.325f, 0.63f, 0.545f, PLASTERED(0xe8e8d8), PLASTERED(0xf0f0e4));
            mesh_flat(m, 0.255f, 0.475f, 0.305f, 0.525f, 0.632f, DARK);
            break;
        }
        case 4: {
            static const opening A[] = { { 0, -0.1f, 'w' }, { 1, -0.2f, 'd' }, { 3, 0.3f, 'w' }, { 2, 0, 'w' } };
            static const opening B[] = { { 1, 0.3f, 'w' }, { 0, 0.3f, 'd' }, { 1, -0.45f, 'w' }, { 2, 0, 'w' }, { 3, 0, 'w' } };
            static const opening C[] = { { 0, 0.1f, 'w' }, { 0, -0.6f, 'w' }, { 1, 0, 'd' }, { 2, 0, 'w' }, { 3, 0, 'w' } };
            static const opening D[] = { { 0, 0.2f, 'd' }, { 1, 0, 'w' }, { 2, 0, 'w' }, { 3, 0, 'w' } };
            static const float FOOT[] = { 0.26f, 1.86f, 0.36f, 1.88f, 0.48f, 1.87f, 0.6f, 1.88f, 0.7f, 1.86f, 0.2f, 1.8f, 1.94f, 0.56f, 1.92f, 0.7f };
            knoll(m, 1.08f, 1.04f, 0.8f, 0.76f, 0.26f, 0.5f, 5, 1, ROCKY(HILL_STONE), ROCKY(0xc4c49c), seed);
            // the paved ramp over the hill
            int first = m->count;
            for (int i = 0; i < 9; i++) {
                float t = i / 9.0f, yy = fminf(0.285f, 0.29f * (1 - t) / 0.42f + 0.02f);
                color_t c = ROCKY(color_vary(0xe6e4cc, seed + (unsigned int) i, 0.05f));
                mesh_box(m, -0.075f, -0.05f, 1.22f * t, 0.075f, yy, 1.22f * t + 0.125f, c, c);
                mesh_box(m, -0.1f, -0.05f, 1.22f * t + 0.01f, -0.07f, yy + 0.03f, 1.22f * t + 0.12f, c, c);
            }
            settle(m, first, atan2f(1.14f, -0.42f), 0.8f, 0, 1.12f);
            // a wall with an arch between the two houses
            first = m->count;
            shape_arcade(m, 0, -0.24f, 0, 0.24f, 0, 0.44f, 0.08f, 1, 0.5f, PLASTERED(0xeee6b8));
            mesh_box(m, -0.05f, 0.44f, -0.26f, 0.05f, 0.47f, 0.26f, PLASTERED(0xf6f0cc), PLASTERED(0xfaf6d8));
            settle(m, first, -0.75f, 0.66f, 0.02f, 1.1f);
            cottage(m, 0.45f, 0, 1.5f, 0, 0.46f, 0.52f, 0.31f, SHAPE_ROOF_HIP, 0.17f, ORANGE, A, 4, seed);
            cottage(m, 0.72f, 0.12f, 0.72f, 0.1f, 0.42f, 0.46f, 0.48f, SHAPE_ROOF_HIP, 0.18f, ORANGE, B, 5, seed + 1);
            cottage(m, 1.42f, 0.02f, 0.4f, DIAGONAL + 0.1f, 0.48f, 0.4f, 0.32f, SHAPE_ROOF_HIP, 0.2f, ORANGE, C, 5, seed + 2);
            cottage(m, 1.6f, 0, 1.58f, 0.1f, 0.44f, 0.42f, 0.28f, SHAPE_ROOF_HIP, 0.18f, ORANGE, D, 4, seed + 3);
            boulders(m, FOOT, 8, 0, seed);
            break;
        }
        default: {
            static const opening A[] = { { 0, -0.5f, 'w' }, { 0, 0.05f, 'd' }, { 0, 0.62f, 'w' }, { 1, 0, 'w' }, { 2, -0.4f, 'w' }, { 2, 0.4f, 'w' }, { 3, 0, 'w' } };
            static const opening B[] = { { 0, 0, 'a' }, { 1, 0.6f, 'w' }, { 1, -0.15f, 'd' }, { 1, -0.7f, 'w' }, { 3, 0.4f, 'w' }, { 3, -0.4f, 'w' }, { 2, 0, 'w' } };
            static const opening C[] = { { 0, -0.8f, 'w' }, { 0, -0.4f, 'w' }, { 0, 0.02f, 'w' }, { 0, 0.44f, 'w' }, { 1, 0, 'w' }, { 2, -0.3f, 'd' }, { 2, 0.4f, 'w' }, { 3, 0, 'w' } };
            static const opening D[] = { { 0, 0.05f, 'd' }, { 0, -0.6f, 'w' }, { 1, 0, 'w' }, { 2, 0, 'w' }, { 3, 0, 'w' } };
            static const float WALL[][2] = { { 0.04f, 0.98f }, { 0.04f, 1.95f }, { 1.95f, 1.95f } };
            static const float POTS[] = { 1.86f, 0.24f, 1.8f, 0.3f };
            kerb(m, WALL, 3, 0.07f, 0.13f, 0xa8a688, seed);
            mesh_flat(m, 0.07f, 0.95f, 1.95f, 1.92f, 0.006f, SANDY(0xc2b68c));
            worn(m, 1.72f, 0.86f, 0.16f, 0.12f, 0xd8d0a8, seed);
            // rubble in the yard between the houses
            int old = mesh_set_detail(m, 1);
            for (int i = 0; i < 46; i++) {
                float t = rnd(seed + 8, i), u = rnd(seed + 9, i), r = 0.03f + 0.05f * rnd(seed + 10, i);
                rock(m, 0.66f + 0.72f * t, 0, 0.88f + 0.42f * u, r, r * (0.7f + 0.8f * (1 - fabsf(2 * t - 1))), ROCKY(color_vary(i % 4 ? 0xb8b898 : 0xf0eedc, seed + (unsigned int) i, 0.12f)),
                    seed + (unsigned int) i);
            }
            mesh_set_detail(m, old);
            disc(m, 1.0f, 0.007f, 1.08f, 0.44f, 0.26f, 12, ROCKY(0x9a987c), seed);
            // the red base of the back house
            mesh_box(m, 0.1f, 0, 0.28f, 0.92f, 0.11f, 0.8f, PLASTERED(0x9c5a48), PLASTERED(0xb87c64));
            cottage(m, 0.51f, 0.11f, 0.53f, 0, 0.78f, 0.46f, 0.35f, SHAPE_ROOF_GABLE_X, 0.2f, LIGHT, A, 7, seed);
            cottage(m, 0.33f, 0, 1.38f, 0, 0.44f, 0.82f, 0.32f, SHAPE_ROOF_GABLE_Z, 0.18f, LIGHT, B, 7, seed + 1);
            cottage(m, 1.4f, 0, 1.67f, 0, 0.98f, 0.42f, 0.32f, SHAPE_ROOF_HIP, 0.19f, LIGHT, C, 8, seed + 2);
            cottage(m, 1.46f, 0, 0.48f, EAST - 0.38f, 0.5f, 0.52f, 0.32f, SHAPE_ROOF_HIP, 0.24f, ORANGE, D, 5, seed + 3);
            jars(m, POTS, 2, 0, seed);
            break;
        }
    }
}

void models_small_house(mesh *m, int level, int picture, unsigned int seed)
{
    switch (level / 2) {
        case 0: tents(m, picture, seed); break;
        case 1: shacks(m, picture, seed); break;
        case 2: hovels(m, picture, seed); break;
        default: casae(m, picture, seed); break;
    }
}
