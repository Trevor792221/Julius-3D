// The burning ruin in its five kinds and the fire in it, from the game's pictures

#include "models_ruins.h"

#include "core/image_group.h"
#include "core/image.h"
#include "map/image.h"
#include "models_person.h"
#include "models_yards.h"

#define PI ((float) M_PI)
#define STONE_PALE 0xe8e0c8
#define STONE_GRAY 0xb8b09c
#define STONE_PINK 0xd8c0b8
#define SOOT_DARK 0x4a4238
#define COAL 0x241e1a

int model_ruin_kind(const building *b)
{
    const int offset = b->grid_offset > 0 ? map_image_at(b->grid_offset) - image_group(GROUP_TERRAIN_RUBBLE_GENERAL) : -1;
    return offset >= 0 && offset < 36 ? 1 + offset / 9 : 0;
}

/** Block of stone with uneven corners, w by l round (x, z), turned by yaw; tilt lifts one end */
static void chunk(mesh *m, float x, float y, float z, float w, float h, float l, float yaw, float tilt, color_t c, unsigned int seed)
{
    static const float X[4] = { -1, 1, 1, -1 }, Z[4] = { 1, 1, -1, -1 };
    vec3 p[8], mid = v3(x, y + h / 2, z);
    for (int i = 0; i < 8; i++) {
        const int k = i & 3;
        const float worn = i < 4 ? 1 : 0.82f + 0.16f * rnd(seed, i + 20);
        const float a = X[k] * w / 2 * worn * (0.94f + 0.1f * rnd(seed, i)), b = Z[k] * l / 2 * worn * (0.94f + 0.1f * rnd(seed, i + 8));
        const float up = i < 4 ? 0 : h * (0.84f + 0.2f * rnd(seed, i + 30));
        p[i] = v3(x + a * cosf(yaw) + b * sinf(yaw), y + up + tilt * a, z - a * sinf(yaw) + b * cosf(yaw));
    }
    for (int k = 0; k < 4; k++) {
        const int n = (k + 1) & 3;
        mesh_quad_out(m, p[k], p[n], p[n + 4], p[k + 4], mid, color_scale(c, 0.94f + 0.08f * rnd(seed, k + 40)));
    }
    // the broken top: four faces up to a point a little above or below
    const vec3 top = v3(x, y + h * (0.88f + 0.2f * rnd(seed, 50)), z);
    for (int k = 0; k < 4; k++) mesh_tri_out(m, p[k + 4], p[((k + 1) & 3) + 4], top, v3(x, y - 1, z), color_scale(c, 1.08f + 0.08f * rnd(seed, k + 60)));
}

/** What still stands of a wall: courses of stone, its height falling from h0 to h1 in broken steps, black with soot on one side */
static void remains(mesh *m, float x0, float z0, float x1, float z1, float thick, float h0, float h1, color_t c, unsigned int seed)
{
    const float dx = x1 - x0, dz = z1 - z0, length = sqrtf(dx * dx + dz * dz), yaw = atan2f(-dz, dx), course = 0.058f;
    const int n = (int) (length / 0.095f + 0.6f) < 1 ? 1 : (int) (length / 0.095f + 0.6f);
    const float w = length / n;
    for (int i = 0; i < n; i++) {
        const float t = (i + 0.5f) / n, h = h0 + (h1 - h0) * t + 0.05f * (rnd(seed, i) - 0.5f);
        const int courses = (int) (h / course + 0.5f) < 1 ? 1 : (int) (h / course + 0.5f);
        for (int k = 0; k < courses; k++) {
            const unsigned int own = seed + 37u * (unsigned int) (i * 9 + k);
            const float shift = k & 1 ? 0.5f : 0, along = fminf(fmaxf(t + (shift - 0.25f) * w / length, 0.5f / n * 0.9f), 1 - 0.5f / n * 0.9f);
            const float sooty = rnd(own, 7) * (1.0f - 0.45f * k / courses);
            const color_t tone = color_vary(sooty > 0.55f ? color_scale(c, 0.52f) : (sooty > 0.35f ? color_scale(c, 0.78f) : c), own, 0.07f);
            chunk(m, x0 + dx * along, course * k, z0 + dz * along, w * 1.04f, course * 1.06f, thick * (0.9f + 0.16f * rnd(own, 3)), yaw + 0.06f * (rnd(own, 4) - 0.5f), 0,
                PATTERN_COLOR(PATTERN_ROCK, tone), own);
        }
    }
}

/** Single upright block, soot running down it */
static void upright(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c, unsigned int seed)
{
    const float x = (x0 + x1) / 2, z = (z0 + z1) / 2, w = x1 - x0, l = z1 - z0;
    chunk(m, x, 0, z, w, h, l, 0, 0, PATTERN_COLOR(PATTERN_ROCK, c), seed);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 10; i++) {
        // tongues of soot that licked up its sides
        const float t = rnd(seed, i + 70) - 0.5f, top = h * (0.35f + 0.45f * rnd(seed, i + 80)), r = 0.16f + 0.12f * rnd(seed, i + 90), lean = 0.12f * (rnd(seed, i + 100) - 0.5f);
        const float out = i & 2 ? 0.503f : -0.503f, in = i & 2 ? 0.46f : -0.46f, a = fmaxf(t - r, -0.47f), e = fminf(t + r, 0.47f), tip = fminf(fmaxf(t + lean, -0.38f), 0.38f);
        const color_t soot = PATTERN_COLOR(PATTERN_ROCK, i % 3 ? color_scale(c, 0.62f) : SOOT_DARK);
        if (i & 1) {
            mesh_tri_out(m, v3(x + a * w, 0.01f, z + out * l * 1.03f), v3(x + e * w, 0.01f, z + out * l * 1.03f), v3(x + tip * w, top, z + in * l * 1.08f), v3(x, h / 2, z), soot);
        } else {
            mesh_tri_out(m, v3(x + out * w * 1.03f, 0.01f, z + a * l), v3(x + out * w * 1.03f, 0.01f, z + e * l), v3(x + in * w * 1.08f, top, z + tip * l), v3(x, h / 2, z), soot);
        }
    }
    mesh_set_detail(m, old);
}

/** Heap of small stones */
static void gravel(mesh *m, float x, float z, float rx, float rz, float y, int count, color_t a, color_t b, unsigned int seed)
{
    patch(m, x, y, z, rx * 1.05f, rz * 1.05f, 12, PATTERN_COLOR(PATTERN_COBBLES, color_scale(b, 0.9f)), seed);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        const unsigned int own = seed + 11u * (unsigned int) i;
        const float t = 2 * PI * rnd(own, 1), d = sqrtf(rnd(own, 2)), s = 0.026f + 0.026f * rnd(own, 3);
        chunk(m, x + rx * d * cosf(t), y - 0.004f, z + rz * d * sinf(t), s * 1.25f, s * 0.7f, s, 6 * rnd(own, 4), 0, color_vary(rnd(own, 5) < 0.55f ? a : b, own, 0.08f), own);
    }
    mesh_set_detail(m, old);
}

/** Charred beam from a to b, glowing where it still burns */
static void charred(mesh *m, vec3 a, vec3 b, float w, unsigned int seed)
{
    decor_beam(m, a, b, w, TIMBER(0x3c2c22));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        const float t = 0.12f + 0.76f * rnd(seed, i + 1), u = t + 0.05f;
        const vec3 p = v3_add(v3_scale(a, 1 - t), v3_scale(b, t)), q = v3_add(v3_scale(a, 1 - u), v3_scale(b, u));
        decor_beam(m, p, q, w * 1.09f, i & 1 ? 0xe0782a : COAL);
    }
    mesh_set_detail(m, old);
}

void models_burning_ruin(mesh *m, int kind, unsigned int seed)
{
    static const color_t FLOOR[5] = { 0x9c7c58, 0xac7848, 0x9c7450, 0x9c805c, 0xb47c48 };
    // dusty edge of trodden earth, inside it the floor, burnt brown and black
    mesh_flat(m, 0.01f, 0.01f, 0.99f, 0.99f, 0.006f, SANDY(0xb8a47c));
    patch(m, 0.5f, 0.0095f, 0.5f, 0.5f, 0.5f, 14, SANDY(FLOOR[kind]), seed + 1);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 30; i++) {
        const unsigned int own = seed + 7u * (unsigned int) i;
        const float t = 2 * PI * rnd(own, 1), d = 0.42f * sqrtf(rnd(own, 2));
        static const color_t TONE[4] = { 0x40342c, 0x8c5830, 0x5c4a3c, 0xc88848 };
        patch(m, 0.5f + d * cosf(t), 0.0125f + 0.0004f * i, 0.5f + d * sinf(t), 0.05f + 0.07f * rnd(own, 3), 0.035f + 0.05f * rnd(own, 4), 8,
            SANDY(TONE[(i * 3 + (kind == 4 ? 0 : i / 4)) & 3]), own);
    }
    for (int i = 0; i < 26; i++) {
        // stones along the edge
        const unsigned int own = seed + 400u + 13u * (unsigned int) i;
        const float t = 0.04f + 0.92f * rnd(own, 1), e = 0.035f + 0.02f * rnd(own, 2), s = 0.02f + 0.022f * rnd(own, 3);
        const float x = (i & 3) == 0 ? t : ((i & 3) == 1 ? 1 - e : ((i & 3) == 2 ? t : e)), z = (i & 3) == 0 ? e : ((i & 3) == 1 ? t : ((i & 3) == 2 ? 1 - e : t));
        chunk(m, x, 0.004f, z, s * 1.4f, s * 0.6f, s, 6 * rnd(own, 4), 0, color_vary(i % 3 ? 0xd8ccA4 : 0x9c9070, own, 0.08f), own);
    }
    for (int i = 0; i < 10; i++) {
        // embers, broken roof tiles
        const unsigned int own = seed + 800u + 9u * (unsigned int) i;
        const float x = 0.15f + 0.7f * rnd(own, 1), z = 0.15f + 0.7f * rnd(own, 2);
        if (i < 6) {
            chunk(m, x, 0.014f, z, 0.028f, 0.016f, 0.02f, 6 * rnd(own, 3), 0, i & 1 ? 0xe0782a : 0xf2b443, own);
        } else {
            chunk(m, x, 0.012f, z, 0.075f, 0.014f, 0.055f, 6 * rnd(own, 3), 0.2f * rnd(own, 4), TILED(0xa04828), own);
        }
    }
    mesh_set_detail(m, old);
    // two stones of the kerb that all five pictures have
    chunk(m, 0.95f, 0.004f, 0.94f, 0.05f, 0.05f, 0.09f, 0.5f, 0, STONE_PALE, seed + 21);
    chunk(m, 0.955f, 0.004f, 0.36f, 0.045f, 0.05f, 0.13f, 0.1f, 0, STONE_PALE, seed + 22);
    switch (kind) {
        case 0:
            // a tent or a shack: a slab left standing, a low bed of gravel, a hearth of blocks
            upright(m, 0.3f, 0.09f, 0.42f, 0.22f, 0.4f, 0xb4aa84, seed + 31);
            box(m, 0.13f, 0, 0.42f, 0.6f, 0.05f, 0.88f, PATTERN_COLOR(PATTERN_ROCK, 0xa89c7c));
            gravel(m, 0.365f, 0.65f, 0.21f, 0.21f, 0.054f, 46, 0xe4dcd8, 0xa8a09c, seed + 32);
            remains(m, 0.72f, 0.72f, 0.72f, 0.2f, 0.06f, 0.06f, 0.05f, STONE_PALE, seed + 33);
            upright(m, 0.64f, 0.65f, 0.75f, 0.76f, 0.23f, 0xd8d0a0, seed + 34);
            upright(m, 0.56f, 0.4f, 0.66f, 0.5f, 0.17f, 0xc8c098, seed + 35);
            upright(m, 0.48f, 0.06f, 0.6f, 0.17f, 0.17f, STONE_PALE, seed + 36);
            upright(m, 0.63f, 0.06f, 0.78f, 0.18f, 0.16f, 0xf0ecd8, seed + 37);
            charred(m, v3(0.16f, 0.03f, 0.2f), v3(0.52f, 0.12f, 0.32f), 0.017f, seed + 38);
            charred(m, v3(0.8f, 0.02f, 0.5f), v3(0.6f, 0.19f, 0.42f), 0.014f, seed + 39);
            break;
        case 1:
            upright(m, 0.05f, 0.62f, 0.19f, 0.78f, 0.19f, STONE_PALE, seed + 41);
            upright(m, 0.65f, 0.17f, 0.77f, 0.44f, 0.36f, 0xd0c8a8, seed + 42);
            upright(m, 0.62f, 0.72f, 0.76f, 0.86f, 0.15f, STONE_PINK, seed + 43);
            upright(m, 0.79f, 0.7f, 0.95f, 0.87f, 0.18f, STONE_PINK, seed + 44);
            upright(m, 0.2f, 0.06f, 0.31f, 0.18f, 0.15f, STONE_PALE, seed + 45);
            upright(m, 0.78f, 0.06f, 0.88f, 0.16f, 0.12f, STONE_PINK, seed + 46);
            charred(m, v3(0.24f, 0.02f, 0.44f), v3(0.62f, 0.2f, 0.32f), 0.018f, seed + 47);
            charred(m, v3(0.3f, 0.03f, 0.7f), v3(0.56f, 0.05f, 0.5f), 0.016f, seed + 48);
            charred(m, v3(0.45f, 0.02f, 0.16f), v3(0.36f, 0.09f, 0.5f), 0.015f, seed + 49);
            break;
        case 2:
            // the corner of a house still stands high, its wall falling away to rubble
            remains(m, 0.1f, 0.2f, 0.34f, 0.2f, 0.1f, 0.46f, 0.46f, 0xa8a088, seed + 51);
            remains(m, 0.36f, 0.12f, 0.93f, 0.12f, 0.11f, 0.42f, 0.14f, 0xc8c4b4, seed + 52);
            gravel(m, 0.72f, 0.24f, 0.2f, 0.08f, 0.014f, 22, 0xe0dcd0, 0xa8a498, seed + 53);
            // a chest of stone, open and burnt out
            for (int i = 0; i < 4; i++) {
                const float a = PI / 2 * i;
                chunk(m, 0.2f + 0.07f * sinf(a), 0.02f, 0.68f + 0.07f * cosf(a), 0.17f, 0.19f, 0.035f, a, 0, PATTERN_COLOR(PATTERN_ROCK, STONE_PINK), seed + 54 + (unsigned int) i);
            }
            box(m, 0.13f, 0.012f, 0.61f, 0.27f, 0.1f, 0.75f, COAL);
            chunk(m, 0.17f, 0.004f, 0.84f, 0.2f, 0.035f, 0.1f, 0.1f, 0, 0xf0dcd4, seed + 59);
            patch(m, 0.62f, 0.024f, 0.72f, 0.27f, 0.2f, 11, SANDY(0x5c4c40), seed + 60);
            charred(m, v3(0.4f, 0.03f, 0.86f), v3(0.86f, 0.05f, 0.6f), 0.02f, seed + 61);
            charred(m, v3(0.5f, 0.02f, 0.62f), v3(0.44f, 0.34f, 0.2f), 0.018f, seed + 62);
            charred(m, v3(0.68f, 0.03f, 0.88f), v3(0.74f, 0.03f, 0.44f), 0.016f, seed + 63);
            break;
        case 3:
            remains(m, 0.14f, 0.7f, 0.16f, 0.18f, 0.11f, 0.27f, 0.32f, 0xb4b094, seed + 71);
            gravel(m, 0.5f, 0.57f, 0.31f, 0.29f, 0.03f, 54, 0xc4beb4, 0x908a80, seed + 72);
            gravel(m, 0.36f, 0.86f, 0.22f, 0.05f, 0.034f, 18, 0xf0e8e4, 0xc8bcb8, seed + 73);
            // the broken post, a stump of the arch on it
            upright(m, 0.78f, 0.76f, 0.88f, 0.87f, 0.31f, STONE_PALE, seed + 74);
            chunk(m, 0.795f, 0.27f, 0.78f, 0.19f, 0.08f, 0.11f, 0.75f, 0.12f, PATTERN_COLOR(PATTERN_ROCK, 0xf8f4e4), seed + 75);
            chunk(m, 0.86f, 0.0f, 0.68f, 0.1f, 0.14f, 0.1f, 0.4f, 0, PATTERN_COLOR(PATTERN_ROCK, STONE_GRAY), seed + 76);
            charred(m, v3(0.24f, 0.02f, 0.3f), v3(0.62f, 0.14f, 0.36f), 0.018f, seed + 77);
            charred(m, v3(0.7f, 0.03f, 0.3f), v3(0.42f, 0.06f, 0.5f), 0.016f, seed + 78);
            break;
        default:
            // little is left: the end of a wall, a fallen beam of stone, a slab that lies askew
            remains(m, 0.09f, 0.82f, 0.32f, 0.82f, 0.1f, 0.2f, 0.18f, STONE_GRAY, seed + 81);
            remains(m, 0.1f, 0.77f, 0.1f, 0.62f, 0.08f, 0.16f, 0.1f, STONE_PALE, seed + 82);
            chunk(m, 0.56f, 0.01f, 0.79f, 0.46f, 0.085f, 0.09f, -0.33f, 0, PATTERN_COLOR(PATTERN_ROCK, STONE_PALE), seed + 83);
            chunk(m, 0.81f, 0.01f, 0.4f, 0.26f, 0.06f, 0.32f, 0, 0.3f, PATTERN_COLOR(PATTERN_ROCK, 0xb8b4a8), seed + 84);
            charred(m, v3(0.2f, 0.02f, 0.2f), v3(0.56f, 0.05f, 0.42f), 0.018f, seed + 85);
            charred(m, v3(0.3f, 0.02f, 0.54f), v3(0.64f, 0.05f, 0.18f), 0.018f, seed + 86);
            charred(m, v3(0.4f, 0.02f, 0.12f), v3(0.46f, 0.04f, 0.62f), 0.015f, seed + 87);
            charred(m, v3(0.72f, 0.02f, 0.2f), v3(0.52f, 0.05f, 0.6f), 0.015f, seed + 88);
            break;
    }
}

/** One tongue of flame, h high, bending as it rises; bright and pale at its foot, dark orange at its tip */
static void tongue(mesh *m, float x, float y, float z, float r, float h, float bend, float lean_x, float lean_z, float time, int sides, unsigned int seed)
{
    enum { RINGS = 6, SIDES = 6 };
    // from afar three sides and every other ring do
    const int step = sides < SIDES ? 2 : 1;
    static const float UP[RINGS] = { 0, 0.14f, 0.34f, 0.56f, 0.78f, 1 }, WIDE[RINGS] = { 0.75f, 1, 0.86f, 0.56f, 0.27f, 0 };
    static const color_t TONE[RINGS] = { 0xffd060, 0xfff0a8, 0xffdc68, 0xffb438, 0xf08424, 0xc8501c };
    vec3 p[RINGS][SIDES];
    for (int k = 0; k < RINGS; k++) {
        const float t = UP[k], a = time + 3.2f * t, off = bend * t * (0.4f + t);
        const float cx = x + lean_x * t * t + off * sinf(a), cz = z + lean_z * t * t + off * cosf(a * 0.83f + 1);
        for (int i = 0; i < sides; i++) {
            const float b = 2 * PI * i / sides + 1.4f * t + 6 * rnd(seed, 1), q = r * WIDE[k] * (0.8f + 0.4f * rnd(seed, i + 3));
            p[k][i] = v3(cx + q * cosf(b), y + h * t, cz + q * sinf(b));
        }
    }
    for (int k = 0; k < RINGS - 1; k += step) {
        const int up = k + step < RINGS ? k + step : RINGS - 1;
        for (int i = 0; i < sides; i++) {
            const int n = (i + 1) % sides;
            // every other side a little darker, so that the flames stand out from one another
            const float s = i & 1 ? 0.93f : 1.0f;
            const color_t a = color_scale(TONE[k], s), b = color_scale(TONE[up], s);
            mesh_tri3(m, p[k][i], p[up][i], p[up][n], a, b, b);
            mesh_tri3(m, p[k][i], p[up][n], p[k][n], a, b, a);
        }
    }
}

void model_ruin_fire(mesh *m, int kind, unsigned int seed, int phase, int is_far)
{
    // where it burns in each picture: x, z, radius of the hearth, height of its flames
    static const float HEARTH[5][4][4] = {
        { { 0.4f, 0.46f, 0.22f, 0.66f }, { 0.62f, 0.3f, 0.1f, 0.36f }, { 0.72f, 0.86f, 0.09f, 0.24f }, { 0.22f, 0.6f, 0.1f, 0.34f } },
        { { 0.44f, 0.42f, 0.21f, 0.62f }, { 0.26f, 0.5f, 0.12f, 0.38f }, { 0.9f, 0.58f, 0.06f, 0.24f }, { 0.55f, 0.6f, 0.1f, 0.3f } },
        { { 0.46f, 0.42f, 0.17f, 0.6f }, { 0.66f, 0.4f, 0.13f, 0.4f }, { 0.36f, 0.72f, 0.1f, 0.36f }, { 0.28f, 0.44f, 0.09f, 0.4f } },
        { { 0.42f, 0.36f, 0.15f, 0.48f }, { 0.6f, 0.46f, 0.12f, 0.36f }, { 0.3f, 0.66f, 0.09f, 0.28f }, { 0.66f, 0.72f, 0.07f, 0.2f } },
        { { 0.54f, 0.5f, 0.12f, 0.42f }, { 0.38f, 0.36f, 0.1f, 0.26f }, { 0.68f, 0.68f, 0.07f, 0.24f }, { 0.6f, 0.24f, 0.08f, 0.22f } },
    };
    static const int COUNT_OF[4] = { 11, 5, 4, 4 };
    for (int j = 0; j < 4; j++) {
        const float *f = HEARTH[kind][j];
        // the glowing heart of it on the ground
        for (int i = 0; i < 9 && (!is_far || j < 2); i++) {
            const float a = 2 * PI * i / 9, b = 2 * PI * (i + 1) / 9, r0 = f[2] * (1.15f + 0.3f * rnd(seed, i + 9 * j)), r1 = f[2] * (1.15f + 0.3f * rnd(seed, (i + 1) % 9 + 9 * j));
            mesh_tri3(m, v3(f[0], 0.032f, f[1]), v3(f[0] + r1 * cosf(b), 0.026f, f[1] + r1 * sinf(b)), v3(f[0] + r0 * cosf(a), 0.026f, f[1] + r0 * sinf(a)), 0xffd860, 0x9c3410, 0x9c3410);
        }
        for (int i = 0; i < (is_far ? (COUNT_OF[j] + 1) / 2 : COUNT_OF[j]); i++) {
            const unsigned int own = seed * 3u + 97u * (unsigned int) (j * 16 + i);
            const float a = 2.4f * i + 6 * rnd(own, 1), d = i ? f[2] * sqrtf((i + 0.2f) / COUNT_OF[j]) : 0;
            // each flame shoots up, sinks back and starts again in its own time
            const float time = phase * (0.42f + 0.2f * rnd(own, 2)) + 9 * rnd(own, 3);
            const float beat = 0.76f + 0.16f * sinf(time) + 0.08f * sinf(2.3f * time + 1);
            const float h = f[3] * (1 - 0.62f * d / (f[2] + 0.01f)) * (0.78f + 0.4f * rnd(own, 4)) * beat, r = f[2] * (0.3f + 0.12f * rnd(own, 5)) * (i ? 0.86f : 1.2f) * (is_far ? 1.35f : 1);
            // drawn in towards the middle as they rise
            tongue(m, f[0] + d * cosf(a), 0.012f, f[1] + d * sinf(a), r, h, 0.045f + 0.03f * rnd(own, 6), -0.45f * d * cosf(a), -0.45f * d * sinf(a), time, is_far ? 3 : 6, own);
        }
        for (int i = 0; i < (j ? 2 : 6) && !is_far; i++) {
            // sparks that fly up
            const unsigned int own = seed + 500u + 31u * (unsigned int) (j * 8 + i);
            float t = phase * (0.02f + 0.012f * rnd(own, 1)) + rnd(own, 2);
            t -= floorf(t);
            const float a = 6 * rnd(own, 3) + 2 * t, d = f[2] * (0.3f + 0.8f * t), s = 0.0085f * (1 - 0.6f * t), y = f[3] * (0.35f + 1.05f * t);
            const float x = f[0] + d * cosf(a), z = f[1] + d * sinf(a);
            mesh_box(m, x - s, y - s, z - s, x + s, y + s, z + s, i & 1 ? 0xffb438 : 0xf08424, 0xffdc68);
        }
    }
}
