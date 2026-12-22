// The farmhouse and the fields of wheat, olives and pigs, from the game's pictures. The house stands on the
// north-west 2x2 of a farm, the five fields south and east of it, each at its own stage of growth (0 to 4).

#include "models_yards.h"
#include "models_person.h"

#define PI ((float) M_PI)
#define SHADED(c) color_scale(c, 0.84f)

/** Slope of old tiles: ribbed, with single tiles that are bleached or blackened */
static void old_tiles(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, color_t k, unsigned int seed)
{
    models_tiles(m, a, b, c, d, k);
    int old = mesh_set_detail(m, 1);
    const float wide = v3_length(v3_sub(b, a)), up = v3_length(v3_sub(d, a)), deep = 0.075f / up;
    const int columns = (int) (wide / 0.0425f), rows = (int) (1 / deep);
    static const color_t AGED[5] = { 0x5a2a20, 0xd89882, 0x74382a, 0xe4b8a4, 0xc46848 };
    for (int i = 0; i < columns; i++) {
        for (int j = 0; j < rows; j++) {
            unsigned int own = seed + (unsigned int) (i * 31 + j);
            if (rnd(own, 1) > 0.34f) {
                continue;
            }
            float u0 = (i + 0.14f) / columns, u1 = (i + 0.86f) / columns, v0 = j * deep, v1 = fminf(v0 + deep * (rnd(own, 3) < 0.3f ? 1.8f : 0.92f), 1);
            vec3 p[4];
            for (int e = 0; e < 4; e++) {
                float u = e == 1 || e == 2 ? u1 : u0, v = e > 1 ? v1 : v0;
                vec3 low = v3_add(a, v3_scale(v3_sub(b, a), u)), high = v3_add(d, v3_scale(v3_sub(c, d), u));
                p[e] = v3_add(low, v3_scale(v3_sub(high, low), v));
                p[e].y += 0.006f;
            }
            mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(p[0].x, -9, p[0].z), PLASTERED(color_vary(AGED[(int) (rnd(own, 2) * 4.99f)], own, 0.06f)));
        }
    }
    mesh_set_detail(m, old);
}

/** Window: the dark opening, a reveal lit on one side, a lintel, and a sill of old wood on two brackets */
static void casement(mesh *m, int face, float hw, float hl, float s, float y, float half, float h, int sill)
{
    on_wall(m, face, hw, hl, s, half + 0.016f, y - 0.012f, y + h + 0.014f, 0.003f, PLASTERED(0xd0bc90));
    on_wall(m, face, hw, hl, s, half, y, y + h, 0.005f, WINDOW);
    int old = mesh_set_detail(m, 1);
    on_wall(m, face, hw, hl, s, 0.004f, y, y + h, 0.009f, 0x5a4028);
    on_wall(m, face, hw, hl, s, half, y + h * 0.52f, y + h * 0.52f + 0.008f, 0.009f, 0x5a4028);
    on_wall(m, face, hw, hl, s, half + 0.022f, y + h, y + h + 0.02f, 0.01f, TIMBER(0x8a6840));
    if (sill) {
        on_wall(m, face, hw, hl, s, half + 0.034f, y - 0.03f, y - 0.008f, 0.045f, TIMBER(0xa07848));
        for (int k = -1; k <= 1; k += 2) {
            on_wall(m, face, hw, hl, s + k * (half + 0.012f), 0.009f, y - 0.055f, y - 0.03f, 0.03f, TIMBER(0x74522e));
        }
    }
    mesh_set_detail(m, old);
}

/** The bare stones where the plaster has come off, thickest at the foot of the wall, and the weather's streaks */
static void weathered(mesh *m, int face, float hw, float hl, float reach, float eave, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    static const color_t OCHRE[6] = { 0xe8c868, 0xf6e6a0, 0xd8b070, 0xf0d078, 0xc8a064, 0xfaf0c8 };
    const int patches = (int) (reach * 26);
    for (int i = 0; i < patches; i++) {
        unsigned int own = seed + (unsigned int) i;
        float s = reach * 1.86f * (rnd(own, 1) - 0.5f), y = 0.02f + (eave - 0.14f) * powf(rnd(own, 2), 1.7f), half = 0.03f + 0.05f * rnd(own, 3), h = 0.03f + 0.09f * rnd(own, 4);
        on_wall(m, face, hw, hl, s, fminf(half, reach - fabsf(s) - 0.012f), y, y + h, 0.0012f + 0.00004f * i, PLASTERED(color_vary(OCHRE[i % 6], own, 0.03f)));
    }
    const int bare = (int) (reach * 7);
    for (int i = 0; i < bare; i++) {
        // a hole in the plaster with its stones
        unsigned int own = seed + 200 + (unsigned int) i * 9;
        float s = reach * 1.6f * (rnd(own, 1) - 0.5f), y = 0.02f + (i & 1 ? 0.12f : 0.42f) * rnd(own, 2);
        for (int k = 0; k < 5; k++) {
            float a = s + 0.052f * (k % 3 - 1) + (k > 2 ? 0.026f : 0), b = y + (k > 2 ? 0.036f : 0);
            if (fabsf(a) < reach - 0.04f) {
                on_wall(m, face, hw, hl, a, 0.021f + 0.004f * rnd(own, 3 + k), b, b + 0.03f, 0.0045f, ROCKY(color_vary(k & 1 ? 0xc8a468 : 0xa88850, own + (unsigned int) k, 0.09f)));
            }
        }
    }
    for (int i = 0; i < (int) (reach * 14); i++) {
        // damp under the eaves
        unsigned int own = seed + 400 + (unsigned int) i;
        float s = reach * 1.9f * (rnd(own, 1) - 0.5f), h = 0.05f + 0.13f * rnd(own, 2);
        on_wall(m, face, hw, hl, s, 0.006f + 0.008f * rnd(own, 3), eave - h, eave, 0.0032f, PLASTERED(0xd4c090));
    }
    mesh_set_detail(m, old);
}

/** Wheel with a hub, spokes and an iron tyre, its axle along z */
static void cart_wheel(mesh *m, float x, float y, float z, float r)
{
    enum { N = 14 };
    for (int i = 0; i < N; i++) {
        float a = 2 * PI * i / N, b = 2 * PI * (i + 1) / N;
        decor_beam(m, v3(x + r * cosf(a), y + r * sinf(a), z), v3(x + r * cosf(b), y + r * sinf(b), z), 0.02f, TIMBER(0x6e5a34));
        if (i % 2 == 0) {
            decor_beam(m, v3(x, y, z), v3(x + r * cosf(a), y + r * sinf(a), z), 0.011f, TIMBER(0x8a7444));
        }
    }
    mesh_box(m, x - 0.016f, y - 0.016f, z - 0.02f, x + 0.016f, y + 0.016f, z + 0.02f, 0x4c3a22, 0x4c3a22);
}

static void cart(mesh *m, float x, float z, float yaw, unsigned int seed)
{
    int first = m->count;
    const color_t wood = TIMBER(color_vary(0xac5426, seed, 0.03f)), pale = TIMBER(0xc06a34), dark = TIMBER(0x6c3418);
    box(m, -0.18f, 0.105f, -0.1f, 0.18f, 0.122f, 0.1f, dark);
    for (int k = 0; k < 3; k++) {
        float y = 0.124f + 0.038f * k;
        for (int s = -1; s <= 1; s += 2) {
            box(m, -0.18f, y, s * 0.1f - 0.007f, 0.18f, y + 0.035f, s * 0.1f + 0.007f, k & 1 ? pale : wood);
        }
        box(m, 0.172f, y, -0.1f, 0.186f, y + 0.035f, 0.1f, k & 1 ? pale : wood);
        if (k < 2) {
            box(m, -0.186f, y, -0.1f, -0.172f, y + 0.035f, 0.1f, k & 1 ? pale : wood);
        }
    }
    int old = mesh_set_detail(m, 1);
    for (int s = -1; s <= 1; s += 2) {
        for (int k = -1; k <= 1; k++) {
            box(m, 0.16f * k - 0.01f, 0.1f, s * 0.109f - 0.005f, 0.16f * k + 0.01f, 0.25f, s * 0.109f + 0.005f, dark);
        }
        cart_wheel(m, 0.02f, 0.09f, s * 0.135f, 0.082f);
        // the shafts, down on the ground
        decor_beam(m, v3(-0.14f, 0.11f, s * 0.075f), v3(-0.54f, 0.022f, s * 0.07f), 0.02f, TIMBER(0x7c5430));
    }
    decor_beam(m, v3(0.02f, 0.09f, -0.14f), v3(0.02f, 0.09f, 0.14f), 0.018f, 0x4c3a22);
    for (int i = 0; i < 26; i++) {
        // a load of straw
        unsigned int own = seed + 20 + (unsigned int) i;
        float px = 0.3f * (rnd(own, 1) - 0.5f), pz = 0.13f * (rnd(own, 2) - 0.5f), a = 2 * PI * rnd(own, 3);
        decor_beam(m, v3(px, 0.235f + 0.02f * rnd(own, 4), pz), v3(px + 0.07f * cosf(a), 0.25f + 0.03f * rnd(own, 5), pz + 0.05f * sinf(a)), 0.008f, color_vary(0xe0b850, own, 0.1f));
    }
    mesh_set_detail(m, old);
    box(m, -0.165f, 0.2f, -0.09f, 0.165f, 0.236f, 0.09f, THATCHED(0xd0a448));
    settle(m, first, yaw, x, 0.008f, z);
}

/** Great round vat of staves and hoops */
static void vat(mesh *m, float x, float z, unsigned int seed)
{
    static const float R[] = { 0.115f, 0.14f, 0.156f, 0.158f, 0.146f, 0.122f, 0.11f, 0.02f }, H[] = { 0, 0.05f, 0.11f, 0.17f, 0.235f, 0.285f, 0.28f, 0.28f };
    enum { N = 16 };
    shape_lathe(m, x, 0.008f, z, R, H, 8, N, TIMBER(color_vary(0x8a4624, seed, 0.03f)), 0);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < N; i++) {
        float a = 2 * PI * i / N;
        for (int k = 0; k < 5; k++) {
            decor_beam(m, v3(x + R[k] * cosf(a), 0.008f + H[k], z + R[k] * sinf(a)), v3(x + R[k + 1] * cosf(a), 0.008f + H[k + 1], z + R[k + 1] * sinf(a)), 0.007f, 0x4c2414);
        }
    }
    static const float AT[3][2] = { { 0.045f, 0.143f }, { 0.14f, 0.163f }, { 0.24f, 0.149f } };
    for (int i = 0; i < 3; i++) {
        const float hr[] = { AT[i][1], AT[i][1] + 0.004f, AT[i][1] }, hh[] = { 0, 0.011f, 0.022f };
        shape_lathe(m, x, AT[i][0], z, hr, hh, 3, N, 0x3c2c24, 0);
    }
    decor_beam(m, v3(x - 0.09f, 0.296f, z), v3(x + 0.09f, 0.296f, z), 0.016f, TIMBER(0xa86438));
    mesh_set_detail(m, old);
}

/** Tapering cypress of many small tufts */
static void cypress(mesh *m, float x, float z, float h, float r, unsigned int seed)
{
    const float rr[] = { r * 0.4f, r * 0.85f, r * 0.9f, r * 0.7f, r * 0.4f, 0 }, hh[] = { 0.05f, h * 0.2f, h * 0.4f, h * 0.62f, h * 0.84f, h };
    decor_beam(m, v3(x, 0, z), v3(x, 0.08f, z), 0.022f, 0x5a4028);
    shape_lathe(m, x, 0, z, rr, hh, 6, 9, PATTERN_COLOR(PATTERN_FOLIAGE, 0x1c5a22), 0);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 70; i++) {
        float t = (i + 0.5f) / 70, a = 2.39996f * i, q = r * (t < 0.25f ? 0.6f + 1.4f * t : 1.24f * (1 - t) + 0.05f), y = 0.05f + (h - 0.05f) * t;
        vec3 p = v3(x + q * cosf(a), y, z + q * sinf(a)), s = v3(-0.013f * sinf(a), 0, 0.013f * cosf(a));
        mesh_tri_out(m, v3_sub(p, s), v3_add(p, s), v3(x + q * 1.12f * cosf(a), y + 0.055f, z + q * 1.12f * sinf(a)), v3(x, y, z), color_vary(i & 1 ? 0x2f7a2c : 0x246424, seed + (unsigned int) i, 0.12f));
    }
    mesh_set_detail(m, old);
}

void models_farmhouse(mesh *m, unsigned int seed)
{
    const color_t lime = PLASTERED(color_vary(0xfaf0cc, seed, 0.012f)), clay = TILED(color_vary(0xa44c38, seed + 1, 0.03f)), wood = TIMBER(0x7a5230), white = PLASTERED(0xeceae0);
    // the yard: warm sand trodden in patches, stones, tufts of grass along the edge
    mesh_flat(m, 0.005f, 0.005f, 1.995f, 1.995f, 0.004f, TURFED(0x7a8a3a));
    patch(m, 1.0f, 0.007f, 1.08f, 0.99f, 0.93f, 26, SANDY(0xc8a868), seed + 2);
    patch(m, 0.98f, 0.0085f, 1.12f, 0.92f, 0.84f, 26, SANDY(color_vary(0xf0cc90, seed + 2, 0.02f)), seed + 3);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 46; i++) {
        static const color_t EARTH[6] = { 0xe89c64, 0xfae496, 0xe48c54, 0xf4d8a8, 0xf0b070, 0xfcf0b8 };
        float r = 0.035f + 0.085f * rnd(seed + 4, i);
        patch(m, 0.56f + 1.24f * rnd(seed + 5, i), 0.0092f + 0.00012f * i, 1.02f + 0.78f * rnd(seed + 6, i), r, r * (0.4f + 0.4f * rnd(seed + 7, i)), 9, SANDY(EARTH[i % 6]), seed + 10 + (unsigned int) i);
    }
    for (int i = 0; i < 26; i++) {
        unsigned int own = seed + 70 + (unsigned int) i;
        float x = 0.1f + 1.8f * rnd(own, 1), z = 1.0f + 0.92f * rnd(own, 2);
        rock(m, x, 0.012f, z, 0.012f + 0.014f * rnd(own, 3), 0.014f, 0xc8b48c, own);
    }
    for (int i = 0; i < 60; i++) {
        unsigned int own = seed + 120 + (unsigned int) i;
        float t = rnd(own, 1) * 1.94f + 0.03f, e = 0.02f + 0.07f * rnd(own, 2), x = i & 1 ? t : (i & 2 ? 1.99f - e : e), z = i & 1 ? (i & 2 ? 1.99f - e : e) : t;
        for (int k = 0; k < 3; k++) {
            float a = 2.1f * k + 6 * rnd(own, 3);
            vec3 q = v3(0.008f * sinf(a), 0, -0.008f * cosf(a)), p = v3(x, 0.004f, z), tip = v3(x + 0.022f * cosf(a), 0.045f + 0.02f * rnd(own, 4), z + 0.022f * sinf(a));
            mesh_tri_out(m, v3_sub(p, q), v3_add(p, q), tip, v3(x + cosf(a), 0, z + sinf(a)), 0x7c9438);
            mesh_tri_out(m, v3_sub(p, q), v3_add(p, q), tip, v3(x - cosf(a), 0, z - sinf(a)), 0x688030);
        }
    }
    mesh_set_detail(m, old);

    // the house, two storeys of plastered rubble
    const float hw = 0.715f, hl = 0.345f, eave = 0.72f, over = 0.055f, ridge = eave + 0.29f;
    const float turn = 0.19f, cx = 1.09f, cz = 0.56f;
    int first = m->count;
    box(m, -hw, 0, -hl, hw, eave, hl, lime);
    for (int face = 0; face < 4; face++) {
        const float reach = face & 1 ? hl : hw;
        weathered(m, face, hw, hl, reach, eave, seed + 300 + 700u * (unsigned int) face);
        on_wall(m, face, hw, hl, 0, reach + 0.02f, eave - 0.03f, eave, 0.025f, TIMBER(0x5c3c24));
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < (int) (reach * 14); i++) {
            // ends of the rafters
            on_wall(m, face, hw, hl, -reach + 0.04f + (reach * 2 - 0.08f) * i / ((int) (reach * 14) - 1), 0.011f, eave - 0.034f, eave - 0.006f, 0.052f, TIMBER(0x7c5432));
        }
        mesh_set_detail(m, old);
        quoins(m, face, hw, hl, 0, eave - 0.03f, 0xdccca0, seed + 20 + (unsigned int) face);
    }
    const float ex = hw + over, ez = hl + over, rx = hw - hl + 0.03f;
    old_tiles(m, v3(-ex, eave, ez), v3(ex, eave, ez), v3(rx, ridge, 0), v3(-rx, ridge, 0), clay, seed + 30);
    old_tiles(m, v3(ex, eave, -ez), v3(-ex, eave, -ez), v3(-rx, ridge, 0), v3(rx, ridge, 0), clay, seed + 1030);
    for (int s = -1; s <= 1; s += 2) {
        old_tiles(m, v3(s * ex, eave, s * ez), v3(s * ex, eave, -s * ez), v3(s * rx, ridge, -s * 0.002f), v3(s * rx, ridge, s * 0.002f), clay, seed + 2030 + (unsigned int) s);
        for (int k = -1; k <= 1; k += 2) {
            // rounded tiles over the hips
            for (int i = 0; i < 6; i++) {
                float a = i / 6.0f, b = (i + 1.12f) / 6;
                decor_beam(m, v3(s * (ex + (rx - ex) * a), eave + (ridge - eave) * a + 0.012f, k * ez * (1 - a)), v3(s * (ex + (rx - ex) * b), eave + (ridge - eave) * b + 0.006f, k * ez * (1 - b)), 0.034f, PLASTERED(color_vary(0xb06048, seed + (unsigned int) (i * 5 + k + s), 0.12f)));
            }
        }
    }
    for (int i = 0; i < 9; i++) {
        float a = -rx + 2 * rx * i / 9, b = -rx + 2 * rx * (i + 1.08f) / 9;
        decor_beam(m, v3(a, ridge + 0.013f, 0), v3(b, ridge + 0.007f, 0), 0.036f, PLASTERED(color_vary(0xb06048, seed + 60 + (unsigned int) i, 0.12f)));
    }
    casement(m, 0, hw, hl, -0.45f, 0.455f, 0.042f, 0.13f, 1);
    casement(m, 0, hw, hl, 0.065f, 0.455f, 0.042f, 0.13f, 1);
    casement(m, 0, hw, hl, -0.05f, 0.19f, 0.042f, 0.12f, 0);
    casement(m, 1, hw, hl, 0.02f, 0.44f, 0.04f, 0.12f, 1);
    casement(m, 1, hw, hl, -0.12f, 0.17f, 0.04f, 0.11f, 0);
    casement(m, 2, hw, hl, -0.42f, 0.455f, 0.042f, 0.13f, 1);
    casement(m, 2, hw, hl, 0.02f, 0.455f, 0.042f, 0.13f, 1);
    casement(m, 2, hw, hl, 0.44f, 0.455f, 0.042f, 0.13f, 1);
    casement(m, 2, hw, hl, -0.16f, 0.19f, 0.042f, 0.12f, 0);
    casement(m, 3, hw, hl, -0.14f, 0.47f, 0.04f, 0.12f, 1);
    // the arched door with its hood of tiles, one leaf of green boards ajar
    const float dx = 0.45f;
    arched(m, 0, hw, hl, dx, 0.0f, 0.215f, 0.106f, 0.004f, ROCKY(0xd8c8a0));
    arched(m, 0, hw, hl, dx, 0.02f, 0.21f, 0.084f, 0.008f, WINDOW);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        float s = dx - 0.07f + 0.028f * i, u = (s - dx) / 0.084f, top = 0.21f + 0.084f * sqrtf(fmaxf(0, 1 - u * u)) - 0.006f;
        on_wall(m, 0, hw, hl, s, 0.0125f, 0.022f, top, i == 3 ? 0.0095f : 0.012f, TIMBER(color_vary(0x6c7c5c, seed + 80 + (unsigned int) i, 0.07f)));
    }
    on_wall(m, 0, hw, hl, dx, 0.076f, 0.07f, 0.084f, 0.017f, 0x3c4434);
    on_wall(m, 0, hw, hl, dx, 0.076f, 0.19f, 0.204f, 0.017f, 0x3c4434);
    mesh_set_detail(m, old);
    hood(m, 0, hw, hl, dx, 0.218f, 0.118f, 0.085f, clay);
    box(m, dx - 0.13f, 0, hl, dx + 0.13f, 0.024f, hl + 0.09f, ROCKY(0xccbc98));
    // the back: a plank door, a bench, firewood and a ladder up to the loft
    boarded(m, 2, hw, hl, -0.42f, 0, 0.075f, 0.28f, 0x7c5a38, 0x5c3c24);
    box(m, -0.12f, 0.075f, -hl - 0.1f, 0.18f, 0.092f, -hl - 0.02f, wood);
    box(m, -0.1f, 0, -hl - 0.09f, -0.08f, 0.075f, -hl - 0.03f, wood);
    box(m, 0.14f, 0, -hl - 0.09f, 0.16f, 0.075f, -hl - 0.03f, wood);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 15; i++) {
        int row = i < 6 ? 0 : (i < 11 ? 1 : 2), at = i - (row == 0 ? 0 : (row == 1 ? 6 : 11));
        float x = -0.42f + 0.042f * at + 0.021f * row, y = 0.022f + 0.036f * row;
        const vec3 q[2] = { v3(x, y, -hl - 0.012f), v3(x, y, -hl - 0.12f - 0.02f * rnd(seed + 90, i)) };
        const float r[2] = { 0.02f, 0.02f };
        person_tube(m, q, r, 2, 6, color_vary(0x8c6640, seed + (unsigned int) i, 0.12f));
    }
    for (int s = 0; s < 2; s++) {
        decor_beam(m, v3(0.36f + 0.1f * s, 0, -hl - 0.16f), v3(0.36f + 0.1f * s, 0.64f, -hl - 0.03f), 0.014f, wood);
    }
    for (int i = 0; i < 8; i++) {
        float t = (i + 0.7f) / 8.6f;
        decor_beam(m, v3(0.36f, 0.64f * t, -hl - 0.16f + 0.13f * t), v3(0.46f, 0.64f * t, -hl - 0.16f + 0.13f * t), 0.01f, TIMBER(0x9c7448));
    }
    mesh_set_detail(m, old);
    settle(m, first, turn, cx, 0, cz);

    // the porch on its row of white posts; the west and south sides are closed. Built with the same turn as the house
    first = m->count;
    const float px0 = -0.99f, px1 = -0.59f, pz0 = 0.06f, pz1 = 1.23f, low = 0.33f, high = 0.43f;
    box(m, px0, 0, pz0, px0 + 0.045f, high - 0.025f, pz1, white);
    box(m, px0, 0, pz1 - 0.045f, px1 - 0.13f, low + 0.02f, pz1, white);
    mesh_quad_out(m, v3(px0, low + 0.02f, pz1 - 0.001f), v3(px1 - 0.13f, low + 0.02f, pz1 - 0.001f), v3(px1 - 0.13f, low + 0.026f, pz1 - 0.001f), v3(px0, high - 0.02f, pz1 - 0.001f), v3(px0, 0, 0), white);
    box(m, px0 + 0.045f, 0, pz0, px1, 0.018f, pz1 - 0.045f, PATTERN_COLOR(PATTERN_PAVING, 0xb09a74));
    old_tiles(m, v3(px1 + 0.045f, low, pz1 + 0.035f), v3(px1 + 0.045f, low, pz0 - 0.02f), v3(px0 - 0.04f, high, pz0 - 0.02f), v3(px0 - 0.04f, high, pz1 + 0.035f), TILED(color_vary(0x8c4434, seed + 2, 0.03f)), seed + 3030);
    for (int i = 0; i < 5; i++) {
        float z = pz1 - 0.035f - 0.215f * i;
        box(m, px1 - 0.034f, 0, z - 0.03f, px1 + 0.026f, 0.03f, z + 0.03f, SHADED(white));
        box(m, px1 - 0.026f, 0.03f, z - 0.022f, px1 + 0.018f, low - 0.03f, z + 0.022f, white);
        box(m, px1 - 0.034f, low - 0.05f, z - 0.03f, px1 + 0.026f, low - 0.03f, z + 0.03f, white);
    }
    box(m, px1 - 0.024f, low - 0.03f, pz0, px1 + 0.016f, low - 0.005f, pz1 + 0.01f, wood);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 7; i++) {
        float z = pz0 + 0.05f + 0.175f * i;
        decor_beam(m, v3(px0 + 0.03f, high - 0.03f, z), v3(px1 + 0.04f, low - 0.012f, z), 0.018f, wood);
    }
    for (int i = 0; i < 16; i++) {
        // grey stones through the whitewash
        unsigned int own = seed + 500 + (unsigned int) i;
        float y = 0.02f + 0.24f * rnd(own, 1), h = 0.03f + 0.02f * rnd(own, 2);
        if (i < 6) {
            float x = px0 + 0.03f + 0.17f * rnd(own, 3);
            mesh_quad_out(m, v3(x, y, pz1 + 0.002f), v3(x + 0.05f, y, pz1 + 0.002f), v3(x + 0.05f, y + h, pz1 + 0.002f), v3(x, y + h, pz1 + 0.002f), v3(x, y, 0), ROCKY(color_vary(0xb4b8b0, own, 0.08f)));
        } else {
            float z = pz0 + 0.05f + (pz1 - pz0 - 0.16f) * rnd(own, 3);
            mesh_quad_out(m, v3(px0 - 0.002f, y, z), v3(px0 - 0.002f, y, z + 0.06f), v3(px0 - 0.002f, y + h, z + 0.06f), v3(px0 - 0.002f, y + h, z), v3(0, y, z), ROCKY(color_vary(0xb4b8b0, own, 0.08f)));
        }
    }
    // tools against the south end: a hoe, a mattock and a fork
    const float tz = pz1 + 0.014f;
    decor_beam(m, v3(px0 + 0.05f, 0.01f, tz + 0.03f), v3(px0 + 0.09f, 0.29f, tz), 0.014f, TIMBER(0x9c5a34));
    decor_beam(m, v3(px0 + 0.055f, 0.28f, tz + 0.004f), v3(px0 + 0.13f, 0.265f, tz + 0.01f), 0.018f, 0x5c5450);
    decor_beam(m, v3(px0 + 0.15f, 0.01f, tz + 0.03f), v3(px0 + 0.13f, 0.27f, tz), 0.014f, TIMBER(0x8c4c2c));
    decor_beam(m, v3(px0 + 0.23f, 0.01f, tz + 0.035f), v3(px0 + 0.2f, 0.24f, tz), 0.013f, TIMBER(0x9c5a34));
    for (int k = -1; k <= 1; k++) {
        decor_beam(m, v3(px0 + 0.2f + 0.02f * k, 0.235f, tz), v3(px0 + 0.196f + 0.024f * k, 0.305f, tz), 0.007f, 0x5c5450);
    }
    mesh_set_detail(m, old);
    // what is kept under the porch: jars, sacks, a basket of apples
    for (int i = 0; i < 4; i++) {
        pot(m, px0 + 0.12f + 0.06f * (i & 1), 0.018f, pz0 + 0.22f + 0.1f * i, 0.19f - 0.02f * (i & 1), 0.045f, 1, color_vary(0xb4643c, seed + (unsigned int) i, 0.07f), 0);
    }
    for (int i = 0; i < 3; i++) {
        float x = px0 + 0.13f + 0.03f * i, z = pz1 - 0.42f + 0.1f * i;
        mesh_blob(m, x, 0.07f, z, 0.055f, 0.06f, 0.05f, CLOTH(color_vary(0xd8c49a, seed + (unsigned int) i, 0.05f)));
        mesh_cone(m, x, z, 0.024f, 0.115f, 0.15f, 6, CLOTH(0xc8b080));
    }
    tub(m, px1 - 0.1f, 0.018f, pz1 - 0.13f, 0.05f, 0.066f, 0.07f, 0.04f, 10, 0xa86a34, seed + 7);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float a = 2.4f * i, r = 0.012f * sqrtf((float) i) + 0.004f;
        mesh_blob(m, px1 - 0.1f + r * cosf(a), 0.09f + 0.012f * (i < 4), pz1 - 0.13f + r * sinf(a), 0.018f, 0.017f, 0.018f, color_vary(0xd8501c, seed + (unsigned int) i, 0.14f));
    }
    mesh_set_detail(m, old);
    settle(m, first, turn, cx, 0, cz);

    vat(m, 0.93f, 1.17f, seed + 8);
    cart(m, 1.42f, 1.29f, -0.14f, seed + 9);
    cypress(m, 1.41f, 0.99f, 0.48f, 0.062f, seed + 11);
    old = mesh_set_detail(m, 1);
    // the dry sapling next to it
    decor_beam(m, v3(1.5f, 0, 0.97f), v3(1.49f, 0.4f, 0.95f), 0.012f, 0x74644c);
    decor_beam(m, v3(1.496f, 0.2f, 0.96f), v3(1.535f, 0.33f, 0.97f), 0.008f, 0x74644c);
    decor_beam(m, v3(1.493f, 0.27f, 0.955f), v3(1.455f, 0.37f, 0.96f), 0.007f, 0x74644c);
    mesh_set_detail(m, old);
    // the dry wall on the east side ends in a white pillar
    const float line[2][2] = { { 1.93f, 0.05f }, { 1.93f, 1.06f } };
    stone_wall(m, line, 2, 0.1f, 0, 0.2f, 0x7c786c, seed + 13);
    box(m, 1.885f, 0, 1.055f, 1.985f, 0.2f, 1.15f, white);
    box(m, 1.875f, 0.2f, 1.045f, 1.99f, 0.228f, 1.16f, white);
}

// ---------------------------------------------------------------------------------------------
// Fields, on the tile that begins at (x0, z0)

/** Ploughed earth: ridges of clods along x, pale stones, a few shoots */
static void ploughed(mesh *m, float x0, float z0, int shoots, unsigned int seed)
{
    enum { ROWS = 7, LONG = 9 };
    const color_t soil = ROCKY(color_vary(0x5c4430, seed, 0.03f));
    mesh_flat(m, x0, z0, x0 + 1, z0 + 1, 0.006f, ROCKY(0x3c2c1e));
    for (int r = 0; r < ROWS; r++) {
        const float zm = z0 + (r + 0.5f) / ROWS;
        for (int i = 0; i < LONG; i++) {
            vec3 low[2], top[2], high[2];
            for (int e = 0; e < 2; e++) {
                int k = i + e, end = k == 0 || k == LONG;
                float x = x0 + 0.01f + 0.98f * k / LONG, w = 0.056f + 0.012f * rnd(seed + 1, r * 20 + k), at = zm + (end ? 0 : 0.016f * (rnd(seed + 2, r * 20 + k) - 0.5f));
                low[e] = v3(x, 0.006f, fmaxf(at - w, z0 + 0.004f)), high[e] = v3(x, 0.006f, fminf(at + w, z0 + 0.996f)), top[e] = v3(x, 0.032f + 0.024f * rnd(seed + 3, r * 20 + k), at);
            }
            color_t c = color_vary(soil, seed + (unsigned int) (r * 20 + i), 0.1f);
            vec3 in = v3(x0 + (i + 0.5f) / LONG, -1, zm);
            mesh_quad_out(m, low[0], low[1], top[1], top[0], in, color_scale(c, 0.8f));
            mesh_quad_out(m, high[0], high[1], top[1], top[0], in, c);
        }
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 44; i++) {
        unsigned int own = seed + 100 + (unsigned int) i;
        int row = i % ROWS;
        float x = x0 + 0.05f + 0.9f * rnd(own, 1), z = z0 + (row + 0.5f + 0.5f * (rnd(own, 2) - 0.5f)) / ROWS;
        if (i < 14) {
            rock(m, x, 0.026f, z, 0.012f + 0.014f * rnd(own, 3), 0.02f, color_vary(0xc0a890, own, 0.08f), own);
        } else if (i < 36 || !shoots) {
            rock(m, x, 0.02f, z, 0.02f + 0.012f * rnd(own, 3), 0.026f, color_vary(0x6c5038, own, 0.1f), own);
        } else {
            for (int k = 0; k < 3; k++) {
                float a = 2.1f * k + 6 * rnd(own, 4);
                decor_beam(m, v3(x, 0.03f, z), v3(x + 0.022f * cosf(a), 0.08f + 0.02f * rnd(own, 5 + k), z + 0.022f * sinf(a)), 0.006f, i & 1 ? 0x7c9838 : 0xa8a050);
            }
        }
    }
    mesh_set_detail(m, old);
}

void models_native_field(mesh *m, unsigned int seed)
{
    ploughed(m, 0, 0, 1, seed);
}

/** Blade of grass from p that bends over to its tip, seen from both sides */
static void blade(mesh *m, vec3 p, vec3 tip, float w, color_t c)
{
    float dx = tip.x - p.x, dz = tip.z - p.z, len = sqrtf(dx * dx + dz * dz) + 0.0001f;
    vec3 q = v3(-dz / len * w, 0, dx / len * w), mid = v3((p.x + tip.x) / 2, 0, (p.z + tip.z) / 2);
    mesh_tri_out(m, v3_sub(p, q), v3_add(p, q), tip, v3(mid.x - dx / len, tip.y, mid.z - dz / len), c);
    mesh_tri_out(m, v3_sub(p, q), v3_add(p, q), tip, v3(mid.x + dx / len, tip.y, mid.z + dz / len), color_scale(c, 0.75f));
}

void models_wheat(mesh *m, float x0, float z0, int stage, unsigned int seed)
{
    static const float HIGH[5] = { 0, 0.1f, 0.2f, 0.42f, 0.56f };
    if (stage == 0) {
        ploughed(m, x0, z0, 0, seed);
        return;
    }
    enum { ACROSS = 12 };
    const float h = HIGH[stage];
    mesh_flat(m, x0, z0, x0 + 1, z0 + 1, 0.006f, ROCKY(0x2c2a14));
    if (stage > 2) {
        // the shade between the stalks; from afar it stands for the whole field
        mesh_box(m, x0 + 0.08f, 0.006f, z0 + 0.08f, x0 + 0.92f, h * 0.5f, z0 + 0.92f, PATTERN_COLOR(PATTERN_GRASS, 0x2c6c36), PATTERN_COLOR(PATTERN_GRASS, 0x3e4018));
    }
    int old = mesh_set_detail(m, 0);
    for (int i = 0; i < 120 && stage > 2; i++) {
        // the leaves stand thick along the edge of the field
        unsigned int own = seed + 900 + (unsigned int) i;
        const float u = (i / 4 + rnd(own, 1)) / 30, in = 0.012f + 0.07f * rnd(own, 2), up = h * (0.3f + 0.45f * rnd(own, 3)), sway = 0.07f * (rnd(own, 4) - 0.5f);
        const float x = i & 1 ? u : (i & 2 ? 1 - in : in), z = i & 1 ? (i & 2 ? 1 - in : in) : u, tx = i & 1 ? fminf(fmaxf(u + sway, 0), 1) : x, tz = i & 1 ? z : fminf(fmaxf(u + sway, 0), 1);
        mesh_set_detail(m, i % 12 > 7);
        blade(m, v3(x0 + x, 0.006f, z0 + z), v3(x0 + tx + 0.001f, up, z0 + tz), 0.012f, color_vary(i % 3 == 0 ? 0x74d488 : (i % 3 == 1 ? 0x3c9c50 : 0x54b868), own, 0.12f));
    }
    mesh_set_detail(m, stage < 3);
    for (int i = 0; i < ACROSS * ACROSS; i++) {
        unsigned int own = seed + (unsigned int) i * 3;
        int row = i / ACROSS, edge = row == 0 || row == ACROSS - 1 || i % ACROSS == 0 || i % ACROSS == ACROSS - 1;
        float x = x0 + (i % ACROSS + 0.5f + 0.5f * (rnd(own, 1) - 0.5f)) / ACROSS, z = z0 + (row + 0.5f + 0.5f * (rnd(own, 2) - 0.5f)) / ACROSS, a = 2 * PI * rnd(own, 3), y = h * (0.85f + 0.25f * rnd(own, 4));
        if (stage < 3) {
            // young corn: a few green blades from each root
            for (int k = 0; k < 3; k++) {
                float b = a + 2.1f * k, out = 0.018f + 0.02f * rnd(own, 5 + k);
                blade(m, v3(x, 0.006f, z), v3(x + out * cosf(b), y * (0.7f + 0.4f * rnd(own, 8 + k)), z + out * sinf(b)), 0.007f, color_vary(k & 1 ? 0x2c8c34 : 0x44b844, own + (unsigned int) k, 0.1f));
            }
            continue;
        }
        // straw and ear, the ear nodding a little
        const float lean = 0.03f, tx = x + lean * cosf(a), tz = z + lean * sinf(a), ear = y * 0.66f;
        const color_t gold = color_vary(stage == 3 ? 0xa08a30 : 0xb08a2c, own, 0.12f), green = color_vary(0x34904c, own, 0.12f);
        mesh_set_detail(m, !edge);
        blade(m, v3(x, 0.006f, z), v3(x + 0.8f * (tx - x), ear + 0.03f, z + 0.8f * (tz - z)), 0.016f, green);
        mesh_set_detail(m, 0);
        const float r = 0.02f;
        const vec3 foot = v3(x + 0.7f * (tx - x), ear - 0.02f, z + 0.7f * (tz - z)), top = v3(tx, y + 0.045f, tz);
        for (int k = 0; k < 3; k++) {
            float b = a + 2 * PI * k / 3, c = b + 2 * PI / 3, mid = ear + (y - ear) * 0.45f;
            vec3 p = v3(tx + r * cosf(b), mid, tz + r * sinf(b)), q = v3(tx + r * cosf(c), mid, tz + r * sinf(c)), in = v3(tx, mid, tz);
            mesh_tri_out(m, p, q, top, in, color_scale(gold, k == 1 ? 1.18f : 0.95f));
            mesh_tri_out(m, p, q, foot, in, color_scale(gold, 0.7f));
        }
        mesh_set_detail(m, 1);
        for (int k = 0; k < (edge ? 4 : 1); k++) {
            float b = a + 1.6f * k + 0.8f, out = 0.03f + 0.03f * rnd(own, 9 + k), from = y * (0.04f + 0.3f * rnd(own, 13 + k));
            vec3 tip = v3(fminf(fmaxf(x + out * cosf(b), x0), x0 + 1), from + y * 0.3f, fminf(fmaxf(z + out * sinf(b), z0), z0 + 1));
            blade(m, v3(x, from, z), tip, 0.009f, color_vary(k & 1 ? 0x58c070 : 0x2c7c40, own + (unsigned int) k, 0.1f));
        }
        for (int k = 0; k < 2; k++) {
            // the beard of the ear
            blade(m, v3(tx, y - 0.03f, tz), v3(tx + 0.022f * cosf(a + 3 * k), y + 0.085f, tz + 0.022f * sinf(a + 3 * k)), 0.004f, 0xd8b858);
        }
    }
    mesh_set_detail(m, old);
}

/** Limb from a to b, bent and tapering; returns b */
static vec3 limb(mesh *m, vec3 a, vec3 b, float r0, float r1, int segs, color_t c, unsigned int seed)
{
    vec3 q[4];
    float r[4];
    const float bend = 0.16f * v3_length(v3_sub(b, a));
    for (int i = 0; i < 4; i++) {
        float t = i / 3.0f, k = i == 0 || i == 3 ? 0 : bend;
        q[i] = v3(a.x + (b.x - a.x) * t + k * (rnd(seed, i) - 0.5f), a.y + (b.y - a.y) * t + 0.5f * k * (rnd(seed, i + 4) - 0.2f), a.z + (b.z - a.z) * t + k * (rnd(seed, i + 8) - 0.5f));
        r[i] = r0 + (r1 - r0) * t;
    }
    person_tube(m, q, r, 4, segs, c);
    return b;
}

void models_olive(mesh *m, float x0, float z0, int stage, unsigned int seed)
{
    static const float WIDE[5] = { 0.33f, 0.33f, 0.36f, 0.46f, 0.46f }, TOP[5] = { 0.98f, 1.08f, 1.12f, 1.24f, 1.24f };
    static const int LEAVES[5] = { 0, 8, 20, 23, 23 };
    // grass, darker and trodden under the tree
    for (int i = 0; i < 16; i++) {
        mesh_flat(m, x0 + (i % 4) * 0.25f, z0 + (i / 4) * 0.25f, x0 + (i % 4 + 1) * 0.25f, z0 + (i / 4 + 1) * 0.25f, 0.008f, TURFED(color_vary(0x587428, seed + (unsigned int) i, 0.03f)));
    }
    const float x = x0 + 0.62f + 0.05f * (rnd(seed, 80) - 0.5f), z = z0 + 0.62f + 0.05f * (rnd(seed, 81) - 0.5f), wide = WIDE[stage], top = TOP[stage], turn = 2 * PI * rnd(seed, 1);
    patch(m, x, 0.0095f, z, 0.26f, 0.23f, 12, TURFED(0x48602a), seed + 1);
    const color_t bark = TIMBER(color_vary(0x5c463c, seed + 2, 0.05f)), leaf_c = stage == 1 ? 0x2c9034 : 0x1c6c26;
    int old = mesh_set_detail(m, 1);
    patch(m, x, 0.0105f, z, 0.11f, 0.1f, 9, SANDY(0x6c5c34), seed + 2);
    for (int i = 0; i < 5; i++) {
        float a = turn + 1.26f * i;
        decor_beam(m, v3(x + 0.03f * cosf(a), 0.07f, z + 0.03f * sinf(a)), v3(x + 0.11f * cosf(a), -0.004f, z + 0.11f * sinf(a)), 0.026f, bark);
    }
    mesh_set_detail(m, old);
    // a trunk that forks at knee height; each limb forks again into three
    const vec3 fork = limb(m, v3(x, 0, z), v3(x + 0.02f * cosf(turn), 0.27f, z + 0.02f * sinf(turn)), 0.052f, 0.042f, 8, bark, seed + 3);
    enum { LIMBS = 5 };
    for (int i = 0; i < LIMBS; i++) {
        const float a = turn + 2 * PI * (i + 0.3f * rnd(seed + 4, i)) / LIMBS, out = i == 0 ? 0.05f : wide * (0.42f + 0.14f * rnd(seed + 5, i));
        const vec3 knee = limb(m, fork, v3(x + out * cosf(a), 0.5f + (i == 0 ? 0.2f : 0.12f * rnd(seed + 6, i)), z + out * sinf(a)), 0.03f, 0.02f, 6, bark, seed + 10 + (unsigned int) i);
        for (int k = 0; k < 4; k++) {
            unsigned int own = seed + 30 + (unsigned int) (i * 8 + k);
            const float b = a + (k - 1.5f) * 0.75f + (i == 0 ? 1.57f * k : 0), r = wide * (i == 0 ? 0.3f : (k & 1 ? 0.92f : 0.68f)), rise = i == 0 ? 0.95f : (k == 0 ? 0.92f : (k == 1 ? 0.62f : (k == 2 ? 0.8f : 0.42f)));
            const vec3 end = v3(x + r * cosf(b), top * rise - 0.07f + 0.08f * (rnd(own, 1) - 0.5f), z + r * sinf(b));
            mesh_set_detail(m, k > 1);
            limb(m, knee, end, 0.014f, 0.006f, 4, bark, own);
            mesh_set_detail(m, 1);
            if (stage == 0) {
                for (int t = 0; t < 3; t++) {
                    float w = b + 1.1f * (t - 1);
                    decor_beam(m, end, v3(end.x + 0.07f * cosf(w), end.y + 0.03f + 0.06f * rnd(own, 3 + t), end.z + 0.07f * sinf(w)), 0.007f, bark);
                }
                continue;
            }
            // a tuft of leaves round every twig, ragged and open so that the sky shows through
            const float tuft = stage == 1 ? 0.13f : 0.17f;
            mesh_set_detail(m, 0);
            if (stage > 1) {
                const float s = tuft * (0.42f + 0.16f * rnd(own, 6));
                mesh_blob(m, end.x, end.y, end.z, s, s * 0.6f, s, PATTERN_COLOR(PATTERN_FOLIAGE, color_vary(0x14481a, own, 0.1f)));
            }
            mesh_set_detail(m, stage > 1);
            for (int t = 0; t < LEAVES[stage] * 2; t++) {
                unsigned int me = own * 7 + (unsigned int) t;
                float up = 1 - 2 * (t + 0.5f) / (LEAVES[stage] * 2), c = 2.39996f * t + b, across = sqrtf(1 - up * up), q = tuft * (0.42f + 0.75f * rnd(me, 1));
                vec3 n = v3(across * cosf(c), up, across * sinf(c)), p = v3(end.x + q * n.x, end.y + q * 0.9f * n.y, end.z + q * n.z);
                vec3 along = v3_normalize(v3(n.x * 0.5f + rnd(me, 2) - 0.5f, -0.2f + 0.9f * (rnd(me, 3) - 0.5f), n.z * 0.5f + rnd(me, 4) - 0.5f)), side = v3_normalize(v3_cross(along, v3_add(n, v3(0.1f, 0.25f, 0.1f))));
                const float s = 0.037f * (0.8f + 0.5f * rnd(me, 5));
                side = v3_scale(side, s * 0.42f), along = v3_scale(along, s);
                color_t col = color_scale(leaf_c, 0.62f + 0.24f * up + 0.7f * rnd(me, 6));
                mesh_quad_out(m, v3_sub(p, along), v3_add(p, side), v3_add(p, along), v3_sub(p, side), v3_sub(p, n), col);
            }
            mesh_set_detail(m, 1);
            for (int t = 0; t < 3 && stage == 4; t++) {
                float c = b + 2.1f * t;
                mesh_blob(m, end.x + tuft * cosf(c), end.y - 0.06f + 0.08f * rnd(own, 8 + t), end.z + tuft * sinf(c), 0.014f, 0.018f, 0.014f, color_vary(0x9cdc44, own + (unsigned int) t, 0.1f));
            }
        }
    }
    for (int i = 0; i < 12 && stage > 1; i++) {
        // leaves on the ground
        float a = 2.4f * i, r = 0.08f + 0.26f * rnd(seed + 60, i);
        patch(m, x + r * cosf(a), 0.0115f, z + r * sinf(a), 0.022f, 0.012f, 4, 0x2c5c20, seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

/** Pig as long as L that looks along yaw, its snout near the ground if `rooting` */
static void swine(mesh *m, float x, float z, float yaw, float L, int rooting, color_t c, unsigned int seed)
{
    int first = m->count;
    const float y = 0.29f * L, dip = rooting ? 0.1f * L : 0;
    const color_t skin = PLASTERED(c), pink = color_mix(c, 0xd89080, 0.45f), shade = PLASTERED(color_scale(c, 0.82f));
    // barrel of a body, thick neck, head and snout in one line
    const vec3 q[] = { v3(0, y + 0.02f * L, -0.475f * L), v3(0, y + 0.02f * L, -0.44f * L), v3(0, y + 0.01f * L, -0.33f * L), v3(0, y - 0.015f * L, -0.12f * L), v3(0, y, 0.08f * L), v3(0, y + 0.02f * L - 0.2f * dip, 0.19f * L), v3(0, y + 0.02f * L - 0.6f * dip, 0.29f * L), v3(0, y - 0.02f * L - 0.9f * dip, 0.375f * L), v3(0, y - 0.05f * L - 1.1f * dip, 0.415f * L),
        v3(0, y - 0.06f * L - 1.2f * dip, 0.485f * L) };
    const float r[] = { 0.05f * L, 0.125f * L, 0.165f * L, 0.18f * L, 0.165f * L, 0.135f * L, 0.122f * L, 0.098f * L, 0.062f * L, 0.052f * L };
    person_tube(m, q, r, 10, 12, skin);
    person_ball(m, q[9], 0.058f * L, 0.052f * L, 0.014f * L, 8, 4, pink, pink);
    for (int i = 0; i < 4; i++) {
        const float s = i & 1 ? 1 : -1, at = i & 2 ? 0.14f * L : -0.31f * L, step = (rnd(seed, i) - 0.5f) * 0.1f * L;
        const vec3 leg[4] = { v3(s * 0.085f * L, y - 0.05f * L, at), v3(s * 0.09f * L, y - 0.15f * L, at + 0.3f * step), v3(s * 0.088f * L, 0.045f * L, at + step), v3(s * 0.088f * L, 0, at + step + 0.012f * L) };
        const float w[4] = { 0.07f * L, 0.045f * L, 0.024f * L, 0.028f * L };
        person_tube(m, leg, w, 4, 6, shade);
        int old = mesh_set_detail(m, 1);
        person_ball(m, v3(leg[3].x, 0.012f * L, leg[3].z + 0.008f * L), 0.03f * L, 0.018f * L, 0.034f * L, 6, 3, 0x4c4038, 0x4c4038);
        mesh_set_detail(m, old);
    }
    int old = mesh_set_detail(m, 1);
    for (int s = -1; s <= 1; s += 2) {
        // ears that flop forward, eyes, nostrils
        const vec3 e0 = v3(s * 0.035f * L, y + 0.13f * L - 0.6f * dip, 0.28f * L), e1 = v3(s * 0.115f * L, y + 0.075f * L - 0.6f * dip, 0.28f * L), tip = v3(s * 0.12f * L, y + 0.13f * L - 0.8f * dip, 0.4f * L);
        mesh_tri_out(m, e0, e1, tip, v3(0, y - L, 0.2f * L), skin);
        mesh_tri_out(m, e0, e1, tip, v3(s * L, y + L, 0.5f * L), pink);
        mesh_blob(m, s * 0.074f * L, y + 0.025f * L - 0.9f * dip, 0.385f * L, 0.013f * L, 0.013f * L, 0.013f * L, 0x1c1412);
        mesh_blob(m, s * 0.02f * L, q[9].y, 0.499f * L, 0.01f * L, 0.013f * L, 0.006f * L, 0x7c4c44);
    }
    enum { K = 8 };
    vec3 t[K];
    float w[K];
    for (int i = 0; i < K; i++) {
        float a = 1.3f * i;
        t[i] = v3(0.022f * L * sinf(a), y + 0.04f * L + 0.022f * L * cosf(a), -0.48f * L - 0.011f * L * i);
        w[i] = 0.01f * L - 0.0008f * L * i;
    }
    person_tube(m, t, w, K, 4, pink);
    mesh_set_detail(m, old);
    settle(m, first, yaw, x, 0.01f, z);
}

/** Fence of rough posts with two crooked rails */
static void hurdle(mesh *m, float x0, float z0, float x1, float z1, unsigned int seed)
{
    enum { N = 3 };
    const float h = 0.27f;
    const color_t wood = TIMBER(color_vary(0x8e5e40, seed, 0.03f));
    float lift[N + 1][2];
    for (int i = 0; i <= N; i++) {
        float t = i / (float) N, x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t, top = h + 0.03f * (rnd(seed + 1, i) - 0.3f);
        mesh_box_c(m, x, z, 0.018f, 0.018f, 0, top, color_vary(wood, seed + (unsigned int) i, 0.1f), TIMBER(0xb48660));
        lift[i][0] = 0.1f + 0.025f * (rnd(seed + 2, i) - 0.5f), lift[i][1] = 0.2f + 0.03f * (rnd(seed + 3, i) - 0.5f);
    }
    const float len = fabsf(x1 - x0) + fabsf(z1 - z0), ax = (x1 - x0) / len, az = (z1 - z0) / len;
    for (int i = 0; i < N; i++) {
        for (int k = 0; k < 2; k++) {
            // rails nailed on by turns before and behind the post, their ends sticking out
            float s = (i + k) & 1 ? 0.016f : -0.016f, a = len * i / N - (i ? 0.03f : 0), b = len * (i + 1) / N + (i < N - 1 ? 0.03f : 0);
            decor_board(m, v3(x0 + ax * a + az * s, lift[i][k], z0 + az * a - ax * s), v3(x0 + ax * b + az * s, lift[i + 1][k], z0 + az * b - ax * s), 0.014f, 0.036f, color_vary(wood, seed + 9 + (unsigned int) (i * 2 + k), 0.12f));
        }
    }
}

void models_pigsty(mesh *m, float x0, float z0, int stage, unsigned int seed)
{
    mesh_flat(m, x0, z0, x0 + 1, z0 + 1, 0.006f, ROCKY(color_vary(0x4c4a24, seed, 0.04f)));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        // mud and puddles
        unsigned int own = seed + 10 + (unsigned int) i;
        patch(m, x0 + 0.2f + 0.6f * rnd(own, 1), 0.0075f + 0.0004f * i, z0 + 0.2f + 0.6f * rnd(own, 2), 0.06f + 0.12f * rnd(own, 3), 0.05f + 0.07f * rnd(own, 4), 11, ROCKY(i % 3 == 0 ? 0x5c4a28 : (i % 3 == 1 ? 0x34301a : 0x3e2e1c)), own);
    }
    mesh_set_detail(m, old);
    hurdle(m, x0 + 0.02f, z0 + 0.98f, x0 + 0.98f, z0 + 0.98f, seed + 30);
    hurdle(m, x0 + 0.98f, z0 + 0.02f, x0 + 0.98f, z0 + 0.98f, seed + 40);
    hurdle(m, x0 + 0.02f, z0 + 0.02f, x0 + 0.98f, z0 + 0.02f, seed + 50);
    hurdle(m, x0 + 0.02f, z0 + 0.02f, x0 + 0.02f, z0 + 0.98f, seed + 60);
    // water barrel in the corner, the trough next to it, a heap of straw
    cask(m, x0 + 0.17f, 0.006f, z0 + 0.17f, 0.1f, 0.26f, seed + 1);
    const color_t wood = TIMBER(0x5c3c24);
    box(m, x0 + 0.32f, 0.02f, z0 + 0.06f, x0 + 0.78f, 0.032f, z0 + 0.17f, wood);
    box(m, x0 + 0.32f, 0.032f, z0 + 0.06f, x0 + 0.78f, 0.09f, z0 + 0.074f, wood);
    box(m, x0 + 0.32f, 0.032f, z0 + 0.156f, x0 + 0.78f, 0.09f, z0 + 0.17f, wood);
    box(m, x0 + 0.32f, 0.032f, z0 + 0.074f, x0 + 0.334f, 0.09f, z0 + 0.156f, wood);
    box(m, x0 + 0.766f, 0.032f, z0 + 0.074f, x0 + 0.78f, 0.09f, z0 + 0.156f, wood);
    mesh_flat(m, x0 + 0.334f, z0 + 0.074f, x0 + 0.766f, z0 + 0.156f, 0.074f, PATTERN_COLOR(PATTERN_WATER, 0x2c64b0));
    const float hx = x0 + 0.45f, hz = z0 + 0.78f;
    static const float R[] = { 0.17f, 0.13f, 0.07f, 0 }, H[] = { 0, 0.028f, 0.05f, 0.056f };
    shape_lathe(m, hx, 0.008f, hz, R, H, 4, 11, THATCHED(0xa08038), 0);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 46; i++) {
        unsigned int own = seed + 70 + (unsigned int) i;
        float a = 2.39996f * i, r = 0.19f * sqrtf(i / 46.0f), b = 2 * PI * rnd(own, 1), y = 0.014f + 0.05f * (1 - r / 0.19f);
        decor_beam(m, v3(hx + r * cosf(a), y, hz + r * sinf(a)), v3(hx + r * cosf(a) + 0.055f * cosf(b), y + 0.018f * rnd(own, 2), hz + r * sinf(a) + 0.055f * sinf(b)), 0.006f, color_vary(0xc8a450, own, 0.14f));
    }
    mesh_set_detail(m, old);
    // the litter grows up: two piglets, two young pigs, a grey sow with a white pig, at last with piglets of her own
    static const struct {
        int stage;
        float x, z, yaw, length;
        color_t color;
        int rooting;
    } HERD[] = { { 1, 0.32f, 0.46f, 0.3f, 0.25f, 0xf0e8e4, 0 }, { 1, 0.62f, 0.52f, -1.1f, 0.26f, 0xf4eeea, 1 }, { 2, 0.3f, 0.45f, 0.1f, 0.42f, 0xd8d4d0, 1 }, { 2, 0.64f, 0.5f, -0.9f, 0.42f, 0xf0e8e4, 0 },
        { 3, 0.27f, 0.52f, 0.05f, 0.64f, 0xb0aca8, 1 }, { 3, 0.66f, 0.5f, -0.8f, 0.54f, 0xece6e2, 0 }, { 4, 0.27f, 0.5f, 0.05f, 0.66f, 0xa8a4a0, 1 }, { 4, 0.66f, 0.4f, -0.85f, 0.52f, 0xf2ece8, 0 },
        { 4, 0.58f, 0.76f, -1.2f, 0.25f, 0xf6f0ec, 1 }, { 4, 0.8f, 0.74f, 0.4f, 0.24f, 0xf0e4de, 0 } };
    for (int i = 0; i < COUNT(HERD); i++) {
        if (HERD[i].stage == stage) {
            float jitter = 0.05f * (rnd(seed + 5, i) - 0.5f);
            swine(m, x0 + HERD[i].x + jitter, z0 + HERD[i].z - jitter, HERD[i].yaw + 6 * jitter, HERD[i].length, HERD[i].rooting, color_vary(HERD[i].color, seed + (unsigned int) i, 0.02f), seed + 90 + (unsigned int) i);
        }
    }
}
