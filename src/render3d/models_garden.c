// Gardens after the game's seven pictures: paths of pink gravel between pale kerbs, and beds full of flowers

#include "models_plants.h"

#include "models_dwellings.h"
#include "models_internal.h"

#define PI_F 3.14159265f

#define LAWN PATTERN_COLOR(PATTERN_GRASS, 0x5c7c28)
#define FLOWERS_PURPLE 0x9c50dc
#define FLOWERS_PINK 0xf05c98
#define FLOWERS_TEAL 0x38c8cc
#define FLOWERS_RED 0xf0481c
#define FLOWERS_WHITE 0xf8f8f0
#define FLOWERS_YELLOW 0xf4dc20
#define FLOWERS_BLUE 0x7878f4

/** An open cup of petals */
static void flower(mesh *m, vec3 p, float r, color_t c)
{
    vec3 foot = v3(p.x, p.y - r * 0.9f, p.z), heart = v3(p.x, p.y - r * 0.15f, p.z);
    const color_t low = color_scale(c, 0.6f), inside = color_mix(c, 0xf8e070, 0.4f);
    for (int i = 0; i < 4; i++) {
        float a = i * PI_F / 2 + p.x * 40, b = a + PI_F / 2;
        // the petals end at different heights
        vec3 p0 = v3(p.x + cosf(a) * r, p.y + (i & 1 ? 0.2f : 0.55f) * r, p.z + sinf(a) * r), p1 = v3(p.x + cosf(b) * r, p.y + (i & 1 ? 0.55f : 0.2f) * r, p.z + sinf(b) * r);
        mesh_tri3(m, foot, p1, p0, low, c, c);
        mesh_tri3(m, heart, p1, p0, inside, c, c);
    }
}

/** A plant with upright leaves and flowers at their tips (0: none) */
static void plant(mesh *m, float x, float z, float r, float h, color_t petals, unsigned int seed)
{
    const color_t leaf = color_vary(0x3e9022, seed, 0.14f);
    const color_t low = PATTERN_COLOR(PATTERN_BUSH, color_scale(leaf, 0.42f)), high = PATTERN_COLOR(PATTERN_BUSH, color_scale(leaf, 1.15f));
    const float turn = rnd(seed, 1) * 6.28f, body = h * 0.72f;
    for (int i = 0; i < 5; i++) {
        float a = turn + i * 2 * PI_F / 5, b = a + 2 * PI_F / 5;
        vec3 p0 = v3(x + sinf(a) * r, 0.006f, z + cosf(a) * r), p1 = v3(x + sinf(b) * r, 0.006f, z + cosf(b) * r);
        vec3 q0 = v3(x + sinf(a) * r * 0.8f, body * 0.72f, z + cosf(a) * r * 0.8f), q1 = v3(x + sinf(b) * r * 0.8f, body * 0.72f, z + cosf(b) * r * 0.8f);
        mesh_tri3(m, p0, p1, q1, low, low, high);
        mesh_tri3(m, p0, q1, q0, low, high, high);
        mesh_tri3(m, q0, q1, v3(x, body, z), high, high, high);
    }
    // leaves like swords between the flowers
    plant_rosette(m, x, 0.01f, z, r * 1.15f, h * 1.05f, 5, 0.014f, color_scale(leaf, 0.8f), color_scale(leaf, 1.5f), seed);
    const int count = r > 0.075f ? 8 : 5;
    for (int i = 0; i < count && petals; i++) {
        float a = turn + i * 2.4f, d = r * 0.95f * sqrtf((i + 0.4f) / count);
        flower(m, v3(x + cosf(a) * d, h * (0.9f - 0.32f * d / r + 0.1f * rnd(seed, i + 10)), z + sinf(a) * d), 0.017f + 0.005f * rnd(seed, i + 20),
            color_vary(petals, seed + (unsigned int) i, 0.1f));
    }
}

/** A bed full of plants, `r` wide each, by turns of one kind and the other */
static void bed(mesh *m, float x0, float z0, float x1, float z1, float r, float h, color_t f0, color_t f1, unsigned int seed)
{
    mesh_flat(m, x0, z0, x1, z1, 0.004f, LAWN);
    // the mass of the plants, which is all that is left of them from far away
    const float side = r * 0.35f, in = side + r * 0.4f, top = h * 0.55f;
    const color_t low = PATTERN_COLOR(PATTERN_BUSH, 0x1c4412), high = PATTERN_COLOR(PATTERN_BUSH, 0x3a7a24);
    vec3 a[4] = { v3(x0 + side, 0, z0 + side), v3(x1 - side, 0, z0 + side), v3(x1 - side, 0, z1 - side), v3(x0 + side, 0, z1 - side) };
    vec3 b[4] = { v3(x0 + in, top, z0 + in), v3(x1 - in, top, z0 + in), v3(x1 - in, top, z1 - in), v3(x0 + in, top, z1 - in) };
    vec3 middle = v3((x0 + x1) / 2, 0, (z0 + z1) / 2);
    for (int i = 0; i < 4; i++) {
        mesh_quad_out(m, a[i], a[(i + 1) & 3], b[(i + 1) & 3], b[i], middle, low);
    }
    mesh_quad_out(m, b[0], b[1], b[2], b[3], middle, high);
    int old = mesh_set_detail(m, 1);
    const float wide = x1 - x0, deep = z1 - z0, step = r * 1.65f;
    const int across = (int) fmaxf(wide / step + 0.3f, 1), down = (int) fmaxf(deep / step + 0.3f, 1);
    for (int j = 0; j < down; j++) {
        for (int i = 0; i < across; i++) {
            unsigned int own = seed + (unsigned int) (j * 31 + i * 7);
            float x = x0 + wide * (i + 0.5f + 0.25f * (rnd(own, 3) - 0.5f)) / across, z = z0 + deep * (j + 0.5f + 0.25f * (rnd(own, 4) - 0.5f)) / down;
            x = fminf(fmaxf(x, x0 + r * 0.7f), x1 - r * 0.7f);
            z = fminf(fmaxf(z, z0 + r * 0.7f), z1 - r * 0.7f);
            plant(m, x, z, r * (0.88f + 0.24f * rnd(own, 5)), h * (0.85f + 0.3f * rnd(own, 6)), (i + j) & 1 ? f1 : f0, own);
        }
    }
    mesh_set_detail(m, old);
}

/** A round clump of plants */
static void clump(mesh *m, float x, float z, float r, float h, color_t petals, unsigned int seed)
{
    const color_t low = PATTERN_COLOR(PATTERN_BUSH, 0x1c4412), high = PATTERN_COLOR(PATTERN_BUSH, 0x3a7a24);
    for (int i = 0; i < 6; i++) {
        float a = i * PI_F / 3, b = a + PI_F / 3;
        mesh_tri3(m, v3(x + sinf(a) * r * 0.9f, 0.006f, z + cosf(a) * r * 0.9f), v3(x + sinf(b) * r * 0.9f, 0.006f, z + cosf(b) * r * 0.9f),
            v3(x, h * 0.8f, z), low, low, high);
    }
    int old = mesh_set_detail(m, 1);
    const int count = r > 0.11f ? 6 : 4;
    for (int i = 0; i < count; i++) {
        float a = i * 2 * PI_F / (count - 1) + rnd(seed, 1), d = i == count - 1 ? 0 : r * 0.62f;
        plant(m, x + cosf(a) * d, z + sinf(a) * d, r * 0.5f, h * (i == count - 1 ? 1.1f : 0.85f), petals, seed + (unsigned int) i * 3);
    }
    mesh_set_detail(m, old);
}

#define KERB_SIDE PATTERN_COLOR(PATTERN_STONE, 0x8c8660)
#define KERB_TOP PATTERN_COLOR(PATTERN_STONE, 0xf6f2c4)
#define KERB_WIDE 0.03f
#define KERB_HIGH 0.024f

static void kerb_bar(mesh *m, float x0, float z0, float x1, float z1)
{
    vec3 in = v3((x0 + x1) / 2, 0, (z0 + z1) / 2);
    const float X[5] = { x0, x1, x1, x0, x0 }, Z[5] = { z0, z0, z1, z1, z0 };
    for (int i = 0; i < 4; i++) {
        mesh_quad_out(m, v3(X[i], 0, Z[i]), v3(X[i + 1], 0, Z[i + 1]), v3(X[i + 1], KERB_HIGH, Z[i + 1]), v3(X[i], KERB_HIGH, Z[i]), in, KERB_SIDE);
    }
    mesh_flat(m, x0, z0, x1, z1, KERB_HIGH, KERB_TOP);
}

/** Kerb round the inside of the square from a to b */
static void kerb_square(mesh *m, float a, float b)
{
    kerb_bar(m, a, a, b, a + KERB_WIDE);
    kerb_bar(m, a, b - KERB_WIDE, b, b);
    kerb_bar(m, a, a + KERB_WIDE, a + KERB_WIDE, b - KERB_WIDE);
    kerb_bar(m, b - KERB_WIDE, a + KERB_WIDE, b, b - KERB_WIDE);
}

/** Kerb along part of a circle, inside the radius r */
static void kerb_arc(mesh *m, float cx, float cz, float r, float from, float to, int parts)
{
    for (int i = 0; i < parts; i++) {
        float a = from + (to - from) * i / parts, b = from + (to - from) * (i + 1) / parts, in = r - KERB_WIDE;
        vec3 p[2] = { v3(cosf(a), 0, sinf(a)), v3(cosf(b), 0, sinf(b)) }, c = v3(cx, 0, cz), up = v3(0, KERB_HIGH, 0);
        vec3 o0 = v3_add(c, v3_scale(p[0], r)), o1 = v3_add(c, v3_scale(p[1], r)), i0 = v3_add(c, v3_scale(p[0], in)), i1 = v3_add(c, v3_scale(p[1], in));
        vec3 middle = v3_scale(v3_add(o0, i1), 0.5f);
        mesh_quad_out(m, o0, o1, v3_add(o1, up), v3_add(o0, up), middle, KERB_SIDE);
        mesh_quad_out(m, i0, i1, v3_add(i1, up), v3_add(i0, up), middle, KERB_SIDE);
        mesh_quad_out(m, v3_add(o0, up), v3_add(o1, up), v3_add(i1, up), v3_add(i0, up), v3(middle.x, -1, middle.z), KERB_TOP);
    }
}

static void disc(mesh *m, float cx, float cz, float r, float from, float to, float y, int parts, color_t c)
{
    for (int i = 0; i < parts; i++) {
        float a = from + (to - from) * i / parts, b = from + (to - from) * (i + 1) / parts;
        mesh_tri_out(m, v3(cx, y, cz), v3(cx + cosf(a) * r, y, cz + sinf(a) * r), v3(cx + cosf(b) * r, y, cz + sinf(b) * r), v3(cx, -1, cz), c);
    }
}

/** Beds along the four sides of the square 0..size, `w` wide; the colours by turns in north, east, south and west */
static void ring(mesh *m, float size, float w, float r, float h, const color_t f[8], unsigned int seed)
{
    bed(m, 0, 0, size, w, r, h, f[0], f[1], seed);
    bed(m, size - w, w, size, size - w, r, h, f[2], f[3], seed + 100);
    bed(m, 0, size - w, size, size, r, h, f[4], f[5], seed + 200);
    bed(m, 0, w, w, size - w, r, h, f[6], f[7], seed + 300);
}

/** The bed in a corner of the great gardens (0 north-west, 1 north-east, 2 south-east, 3 south-west), outside the round path */
static void corner_bed(mesh *m, int corner, color_t petals, unsigned int seed)
{
    const float cx = corner == 1 || corner == 2 ? 2 : 0, cz = corner >= 2 ? 2 : 0, r = 0.96f, spread = 0.4f;
    const float sx = cx > 0 ? -1.0f : 1.0f, sz = cz > 0 ? -1.0f : 1.0f, middle = PI_F * (1.25f + corner * 0.5f);
    const int parts = 6;
    for (int i = 0; i < parts; i++) {
        float a = middle - spread + 2 * spread * i / parts, b = middle - spread + 2 * spread * (i + 1) / parts;
        float ea = 1 / fmaxf(fabsf(cosf(a)), fabsf(sinf(a))), eb = 1 / fmaxf(fabsf(cosf(b)), fabsf(sinf(b)));
        mesh_quad_out(m, v3(1 + cosf(a) * r, 0.007f, 1 + sinf(a) * r), v3(1 + cosf(b) * r, 0.007f, 1 + sinf(b) * r), v3(1 + cosf(b) * eb, 0.007f, 1 + sinf(b) * eb),
            v3(1 + cosf(a) * ea, 0.007f, 1 + sinf(a) * ea), v3(1, -1, 1), LAWN);
    }
    kerb_arc(m, 1, 1, r + KERB_WIDE / 2, middle - spread, middle + spread, parts);
    static const float ALONG[7] = { 0.1f, 0.26f, 0.1f, 0.4f, 0.1f, 0.23f, 0.52f }, OUT[7] = { 0.1f, 0.1f, 0.26f, 0.09f, 0.4f, 0.23f, 0.08f };
    for (int i = 0; i < 7; i++) {
        clump(m, cx + sx * ALONG[i], cz + sz * OUT[i], i == 6 ? 0.07f : 0.09f, 0.15f, i == 2 ? 0 : petals, seed + (unsigned int) i * 11);
    }
}

void model_garden(mesh *m, int kind, unsigned int seed)
{
    const float size = kind >= 4 ? 2.0f : 1.0f;
    mesh_flat(m, 0, 0, size, size, 0.003f, PATTERN_COLOR(PATTERN_SAND, color_vary(0xf0a496, seed, 0.02f)));
    switch (kind) {
        case 0:
        case 2: {
            static const color_t F[8] = { FLOWERS_PURPLE, 0, 0, FLOWERS_YELLOW, FLOWERS_PURPLE, 0, 0, 0x8ce05c };
            ring(m, 1, 0.2f, 0.066f, 0.15f, F, seed);
            kerb_square(m, 0.2f, 0.8f);
            if (kind == 2) {
                clump(m, 0.5f, 0.5f, 0.12f, 0.15f, FLOWERS_PINK, seed + 9);
                break;
            }
            plant_crown(m, CROWN_SLIM, 0.5f, 0, 0.5f, 0.11f, 0.11f, 1.3f, 0x2c6428, seed);
            clump(m, 0.5f, 0.5f, 0.12f, 0.08f, 0, seed + 4);
            break;
        }
        case 1: {
            static const color_t F[8] = { FLOWERS_PINK, FLOWERS_PINK, FLOWERS_TEAL, 0, FLOWERS_PINK, 0xe03050, FLOWERS_TEAL, 0 };
            ring(m, 1, 0.29f, 0.075f, 0.16f, F, seed);
            kerb_square(m, 0.29f, 0.71f);
            break;
        }
        case 3:
            bed(m, 0, 0, 0.35f, 1, 0.115f, 0.2f, FLOWERS_YELLOW, FLOWERS_WHITE, seed);
            bed(m, 0.75f, 0, 1, 1, 0.1f, 0.19f, FLOWERS_WHITE, FLOWERS_YELLOW, seed + 50);
            kerb_bar(m, 0.35f, 0, 0.35f + KERB_WIDE, 1);
            kerb_bar(m, 0.75f - KERB_WIDE, 0, 0.75f, 1);
            break;
        case 4:
        case 5: {
            static const color_t CORNER[4] = { FLOWERS_RED, FLOWERS_YELLOW, FLOWERS_PINK, FLOWERS_PURPLE };
            for (int i = 0; i < 4; i++) {
                corner_bed(m, i, CORNER[i], seed + (unsigned int) i * 97);
            }
            // the kerb goes on along the sides between them
            kerb_bar(m, 0.6f, 0, 1.4f, KERB_WIDE);
            kerb_bar(m, 0.6f, 2 - KERB_WIDE, 1.4f, 2);
            kerb_bar(m, 0, 0.6f, KERB_WIDE, 1.4f);
            kerb_bar(m, 2 - KERB_WIDE, 0.6f, 2, 1.4f);
            const float r = 0.56f;
            disc(m, 1, 1, r, 0, 2 * PI_F, 0.009f, 20, LAWN);
            kerb_arc(m, 1, 1, r, 0, 2 * PI_F, 20);
            if (kind == 5) {
                static const color_t MIX[7] = { FLOWERS_PINK, FLOWERS_PURPLE, 0, FLOWERS_YELLOW, 0xe02848, 0, FLOWERS_RED };
                for (int i = 0; i < 12; i++) {
                    float a = i * 2.4f, d = r * 0.8f * sqrtf((i + 0.3f) / 12);
                    clump(m, 1 + cosf(a) * d, 1 + sinf(a) * d, 0.12f + 0.03f * rnd(seed, i), 0.17f, MIX[i % 7], seed + (unsigned int) i * 13);
                }
                break;
            }
            for (int i = 0; i < 4; i++) {
                float a = PI_F / 4 + i * PI_F / 2;
                clump(m, 1 + cosf(a) * 0.34f, 1 + sinf(a) * 0.34f, 0.14f, 0.17f, i & 1 ? FLOWERS_YELLOW : FLOWERS_WHITE, seed + (unsigned int) i * 13);
            }
            // two hedges of flowers across it, longer than the round bed
            kerb_bar(m, 0.24f, 0.88f, 1.76f, 0.88f + KERB_WIDE);
            kerb_bar(m, 0.24f, 1.12f - KERB_WIDE, 1.76f, 1.12f);
            kerb_bar(m, 0.88f, 0.24f, 0.88f + KERB_WIDE, 1.76f);
            kerb_bar(m, 1.12f - KERB_WIDE, 0.24f, 1.12f, 1.76f);
            for (int i = 0; i < 4; i++) {
                float at = i & 1 ? 1.76f - KERB_WIDE : 0.24f;
                kerb_bar(m, i & 2 ? at : 0.88f, i & 2 ? 0.88f : at, i & 2 ? at + KERB_WIDE : 1.12f, i & 2 ? 1.12f : at + KERB_WIDE);
            }
            mesh_flat(m, 0.27f, 0.91f, 1.73f, 1.09f, 0.013f, LAWN);
            mesh_flat(m, 0.91f, 0.27f, 1.09f, 1.73f, 0.013f, LAWN);
            bed(m, 0.27f, 0.91f, 1.73f, 1.09f, 0.075f, 0.15f, FLOWERS_BLUE, FLOWERS_PURPLE, seed + 20);
            bed(m, 0.91f, 0.27f, 1.09f, 0.91f, 0.075f, 0.15f, FLOWERS_TEAL, FLOWERS_TEAL, seed + 40);
            bed(m, 0.91f, 1.09f, 1.09f, 1.73f, 0.075f, 0.15f, FLOWERS_TEAL, FLOWERS_TEAL, seed + 60);
            clump(m, 1, 1, 0.11f, 0.19f, 0xf03c5c, seed + 22);
            break;
        }
        default: {
            static const color_t F[8] = { FLOWERS_RED, FLOWERS_WHITE, FLOWERS_WHITE, FLOWERS_RED, FLOWERS_WHITE, FLOWERS_RED, FLOWERS_RED, FLOWERS_WHITE };
            ring(m, 2, 0.24f, 0.095f, 0.2f, F, seed);
            kerb_square(m, 0.24f, 1.76f);
            kerb_square(m, 0.54f, 1.46f);
            mesh_flat(m, 0.54f + KERB_WIDE, 0.54f + KERB_WIDE, 1.46f - KERB_WIDE, 1.46f - KERB_WIDE, 0.012f, LAWN);
            clump(m, 1, 1, 0.17f, 0.18f, FLOWERS_PURPLE, seed + 5);
            for (int i = 0; i < 4; i++) {
                clump(m, i & 1 ? 1.27f : 0.73f, i & 2 ? 1.27f : 0.73f, 0.13f, 0.16f, FLOWERS_WHITE, seed + 60 + (unsigned int) i * 13);
            }
            break;
        }
    }
}
