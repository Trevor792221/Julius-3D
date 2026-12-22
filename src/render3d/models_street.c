// Paved roads and plazas after the game's pictures: round stones between low kerbs, and mosaics

#include "models_plants.h"

#include "models_dwellings.h"
#include "models_internal.h"

/** The point `along` side d (0 to 1) and `in` from its edge */
static vec3 on_side(int d, float along, float in, float y)
{
    switch (d) {
        case 0: return v3(along, y, in);
        case 1: return v3(1 - in, y, along);
        case 2: return v3(along, y, 1 - in);
        default: return v3(in, y, along);
    }
}

void model_kerb(mesh *m, int side, float from, float to, int is_wild, int climate, unsigned int seed)
{
    static const color_t KERB[3] = { 0xc4c09a, 0xbab99c, 0xd0caa4 };
    const float WIDE = 0.055f;
    int count = (int) ((to - from) * 5.5f + 0.5f);
    int old = mesh_set_detail(m, 1);
    count = count < 1 ? 1 : count;
    float at = from;
    for (int i = 0; i < count; i++) {
        unsigned int own = seed + (unsigned int) (side * 16 + i);
        float next = i == count - 1 ? to : from + (to - from) * (i + 1 + 0.4f * (rnd(own, 1) - 0.5f)) / count;
        float a = at + 0.004f, b = next - 0.004f, top = 0.03f + 0.014f * rnd(own, 2), wide = WIDE * (0.88f + 0.24f * rnd(own, 3));
        const float round = 0.01f;
        color_t c = PATTERN_COLOR(PATTERN_STONE, color_vary(KERB[climate], own, 0.09f)), low = color_scale(c, 0.72f);
        vec3 middle = on_side(side, (a + b) / 2, wide / 2, top / 2);
        low = PATTERN_COLOR(PATTERN_STONE, low);
        vec3 p[4] = { on_side(side, a, 0, 0), on_side(side, b, 0, 0), on_side(side, b, wide, 0), on_side(side, a, wide, 0) };
        vec3 q[4] = { on_side(side, a + round, round, top), on_side(side, b - round, round, top), on_side(side, b - round, wide - round, top),
            on_side(side, a + round, wide - round, top) };
        for (int k = 0; k < 4; k++) {
            int n = (k + 1) & 3;
            mesh_quad_out(m, p[k], p[n], q[n], q[k], middle, k == 2 ? low : PATTERN_COLOR(PATTERN_STONE, color_scale(c, 0.86f)));
        }
        mesh_quad_out(m, q[0], q[1], q[2], q[3], v3(middle.x, -1, middle.z), c);
        at = next;
    }
    // a dark gutter along it, and grass that grows at its foot
    mesh_quad_out(m, on_side(side, from, WIDE * 0.9f, 0.002f), on_side(side, to, WIDE * 0.9f, 0.002f), on_side(side, to, WIDE + 0.03f, 0.002f),
        on_side(side, from, WIDE + 0.03f, 0.002f), v3(0.5f, -1, 0.5f), COBBLES(0x948c74));
    if (is_wild && climate != 2 && rnd(seed, side + 90) < 0.5f) {
        float a = from + (to - from) * rnd(seed, side + 95);
        vec3 foot = on_side(side, a, -0.02f, 0);
        plant_reeds(m, foot.x, 0, foot.z, 0.05f, 0.09f, 3, climate ? 0x3f6c2a : 0x5c8426, seed + (unsigned int) side);
    }
    mesh_set_detail(m, old);
}

#define TESSERAE(c) PATTERN_COLOR(PATTERN_TESSERAE, c)
#define CREAM TESSERAE(0xf0e0b8)
#define BLUE TESSERAE(0x2a7aac)
#define RED TESSERAE(0x983c34)
#define ORANGE TESSERAE(0xe07428)
#define BLACK TESSERAE(0x20262c)

/** The square between h0 and h1 from the middle; its corners up and down on the map may have another colour than the others */
static void frame(mesh *m, float c, float outer, float inner, float y, color_t up, color_t across)
{
    for (int side = 0; side < 4; side++) {
        for (int half = 0; half < 2; half++) {
            // each half of a side belongs to the corner it runs to
            float s = half ? 1.0f : -1.0f, d = side < 2 ? -1.0f : 1.0f;
            float x[4] = { 0, s * outer, s * inner, 0 }, z[4] = { d * outer, d * outer, d * inner, d * inner };
            color_t color = s * d > 0 ? up : across;
            vec3 p[4];
            for (int k = 0; k < 4; k++) {
                p[k] = side & 1 ? v3(c + z[k], y, c + x[k]) : v3(c + x[k], y, c + z[k]);
            }
            mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(c, -1, c), color);
        }
    }
}

static void square(mesh *m, float x, float z, float r, float y, color_t color)
{
    mesh_flat(m, x - r, z - r, x + r, z + r, y, color);
}

static void diamond(mesh *m, float c, float r, float y, color_t color)
{
    mesh_quad_out(m, v3(c - r, y, c), v3(c, y, c + r), v3(c + r, y, c), v3(c, y, c - r), v3(c, -1, c), color);
}

void model_plaza(mesh *m, int kind, unsigned int seed)
{
    const float c = kind == 3 ? 1.0f : 0.5f, y = 0.004f;
    const float rim = kind == 3 ? 0.055f : 0.05f;
    (void) seed;
    frame(m, c, c, c - rim, y, COBBLES(0xd4cab6), COBBLES(0xd4cab6));
    square(m, c, c, c - rim, y, CREAM);
    if (kind == 0) {
        frame(m, c, 0.37f, 0.31f, y + 0.001f, RED, RED);
        square(m, c, c, 0.31f, y + 0.001f, TESSERAE(0x58a0c4));
        diamond(m, c, 0.44f, y + 0.0015f, CREAM);
        frame(m, c, 0.37f, 0.31f, y + 0.002f, RED, RED);
        frame(m, c, 0.17f, 0.05f, y + 0.0025f, ORANGE, TESSERAE(0xb85430));
    } else if (kind == 1) {
        frame(m, c, 0.4f, 0.32f, y + 0.001f, BLUE, BLUE);
        frame(m, c, 0.27f, 0.17f, y + 0.001f, ORANGE, RED);
        for (int i = 0; i < 4; i++) {
            float sx = i & 1 ? 1.0f : -1.0f, sz = i & 2 ? 1.0f : -1.0f;
            square(m, c + sx * 0.36f, c + sz * 0.36f, 0.04f, y + 0.0015f, BLACK);
            square(m, c + sx * 0.065f, c + sz * 0.065f, 0.045f, y + 0.001f, i == 0 || i == 3 ? RED : ORANGE);
        }
    } else if (kind == 2) {
        frame(m, c, 0.4f, 0.33f, y + 0.001f, BLUE, BLUE);
        frame(m, c, 0.33f, 0, y + 0.001f, ORANGE, RED);
        diamond(m, c, 0.31f, y + 0.0015f, CREAM);
        square(m, c, c, 0.19f, y + 0.002f, CREAM);
        square(m, c, c, 0.115f, y + 0.0025f, BLUE);
        diamond(m, c, 0.09f, y + 0.003f, BLACK);
    } else {
        frame(m, c, 0.84f, 0.68f, y + 0.001f, BLUE, BLUE);
        for (int i = 0; i < 4; i++) {
            float sx = i & 1 ? 1.0f : -1.0f, sz = i & 2 ? 1.0f : -1.0f, x = c + sx * 0.47f, z = c + sz * 0.47f;
            color_t color = i == 0 || i == 3 ? RED : ORANGE;
            square(m, c + sx * 0.66f, c + sz * 0.66f, 0.07f, y + 0.0015f, BLACK);
            // an angle at each corner of the inner square
            square(m, x, z, 0.075f, y + 0.001f, color);
            mesh_flat(m, fminf(x - sx * 0.075f, x - sx * 0.39f), z - 0.075f, fmaxf(x - sx * 0.075f, x - sx * 0.39f), z + 0.075f, y + 0.001f, color);
            mesh_flat(m, x - 0.075f, fminf(z - sz * 0.075f, z - sz * 0.39f), x + 0.075f, fmaxf(z - sz * 0.075f, z - sz * 0.39f), y + 0.001f, color);
            square(m, c + sx * 0.16f, c + sz * 0.16f, 0.085f, y + 0.001f, i == 0 || i == 3 ? ORANGE : RED);
        }
    }
}
