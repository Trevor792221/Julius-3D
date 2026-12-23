// The small temples and the oracle, from the game's pictures

#include "models_yards.h"
#include "models_person.h"
#include "models_sacred.h"

#include <string.h>

#define PI ((float) M_PI)
#define MARBLED(c) PATTERN_COLOR(PATTERN_MARBLE, c)
#define PALE(c) color_scale(c, 1.05f)
#define SHADED(c) color_scale(c, 0.86f)
#define ORNAMENT 0xd8842c

/** The colours of a small temple */
typedef struct {
    color_t stone; /**< podium, stairs, columns, the edges of the roof */
    color_t cella; /**< the walls behind the columns */
    color_t roof;
    int veined;    /**< the walls are of marble with red veins */
} look;

/** Ionic column with a moulded foot, flutes and scrolls that look to the front (+z) */
static void ionic(mesh *m, float x, float z, float y0, float y1, float r, color_t c)
{
    const float h = y1 - y0;
    const float rr[] = { r * 1.4f, r * 1.42f, r * 1.18f, r * 1.3f, r * 1.05f, r, r * 0.97f, r * 0.84f, r * 0.96f };
    const float hh[] = { 0.02f, 0.032f, 0.04f, 0.05f, 0.058f, 0.07f, h * 0.45f, h - 0.065f, h - 0.055f };
    mesh_box_c(m, x, z, r * 1.5f, r * 1.5f, y0, y0 + 0.02f, SHADED(c), c);
    shape_lathe(m, x, y0, z, rr, hh, 9, 12, c, 0);
    mesh_box_c(m, x, z, r * 1.35f, r * 1.15f, y1 - 0.055f, y1 - 0.022f, c, c);
    mesh_box_c(m, x, z, r * 1.5f, r * 1.4f, y1 - 0.022f, y1, SHADED(c), PALE(c));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 10; i++) {
        float a = 2 * PI * (i + 0.5f) / 10;
        decor_beam(m, v3(x + r * 0.97f * cosf(a), y0 + 0.08f, z + r * 0.97f * sinf(a)), v3(x + r * 0.82f * cosf(a), y1 - 0.075f, z + r * 0.82f * sinf(a)), r * 0.16f, color_scale(c, 0.84f));
    }
    for (int s = -1; s <= 1; s += 2) {
        // the scrolls run through from front to back
        const vec3 q[2] = { v3(x + s * r * 1.32f, y1 - 0.042f, z - r * 1.25f), v3(x + s * r * 1.32f, y1 - 0.042f, z + r * 1.25f) };
        const float qr[2] = { r * 0.42f, r * 0.42f };
        person_tube(m, q, qr, 2, 8, c);
        mesh_blob(m, q[1].x, q[1].y, q[1].z, r * 0.2f, r * 0.2f, r * 0.12f, color_scale(c, 0.65f));
    }
    mesh_set_detail(m, old);
}

/** Moulded courses round the box (x0, z0)-(x1, z1): `out[i]` beyond it from y[i] to y[i + 1] */
static void mouldings(mesh *m, float x0, float z0, float x1, float z1, const float *out, const float *y, int count, color_t c)
{
    for (int i = 0; i < count; i++) {
        mesh_box(m, x0 - out[i], y[i], z0 - out[i], x1 + out[i], y[i + 1], z1 + out[i], i & 1 ? c : SHADED(c), PALE(c));
    }
}

/** Gilded ornament on the ridge or a corner of the roof */
static void crest(mesh *m, float x, float y, float z, float s, color_t c)
{
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x, z, 0.3f * s, 0.3f * s, y - 0.1f * s, y + 0.25f * s, color_scale(c, 0.6f), c);
    mesh_blob(m, x, y + 0.55f * s, z, 0.32f * s, 0.36f * s, 0.32f * s, c);
    mesh_cone(m, x, z, 0.2f * s, y + 0.8f * s, y + 1.5f * s, 6, c);
    for (int k = -1; k <= 1; k += 2) {
        decor_beam(m, v3(x, y + 0.2f * s, z), v3(x + k * 0.5f * s, y + 0.75f * s, z), 0.16f * s, c);
    }
    mesh_set_detail(m, old);
}

/** Bronze doors standing open on the dark of the cella, their frame, a lamp burning before them */
static void portal(mesh *m, float z, float half, float y0, float y1, color_t stone)
{
    mesh_box(m, -half, y0, z - 0.002f, half, y1, z + 0.004f, WINDOW, WINDOW);
    for (int s = -1; s <= 1; s += 2) {
        mesh_box(m, s > 0 ? half : -half - 0.035f, y0, z, s > 0 ? half + 0.035f : -half, y1, z + 0.022f, stone, stone);
        int first = m->count;
        mesh_box(m, -0.005f, y0 + 0.01f, 0, 0.005f, y1 - 0.01f, half * 0.85f, 0x6a4a2c, 0x6a4a2c);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 3; k++) {
            float a = y0 + 0.05f + (y1 - y0 - 0.06f) * k / 3, b = a + (y1 - y0) / 3 - 0.06f;
            mesh_box(m, -0.009f, a, half * 0.15f, 0.009f, b, half * 0.7f, 0x8c6638, 0x8c6638);
        }
        mesh_set_detail(m, old);
        settle(m, first, s * -0.25f, s * half, 0, z + 0.01f);
    }
    mesh_box(m, -half - 0.055f, y1, z, half + 0.055f, y1 + 0.03f, z + 0.03f, SHADED(stone), PALE(stone));
    mesh_box(m, -half - 0.07f, y1 + 0.03f, z, half + 0.07f, y1 + 0.045f, z + 0.045f, stone, PALE(stone));
}

/** Tripod with a bowl of fire */
static void brazier(mesh *m, float x, float y, float z)
{
    static const float R[] = { 0.012f, 0.034f, 0.042f, 0.036f, 0 }, H[] = { 0, 0.018f, 0.04f, 0.04f, 0.03f };
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        float a = 2 * PI * i / 3 + 0.5f;
        decor_beam(m, v3(x + 0.035f * cosf(a), y, z + 0.035f * sinf(a)), v3(x + 0.026f * cosf(a), y + 0.13f, z + 0.026f * sinf(a)), 0.009f, 0x7a5426);
    }
    shape_lathe(m, x, y + 0.11f, z, R, H, 5, 10, 0x9a6a30, 0);
    mesh_cone(m, x, z, 0.026f, y + 0.14f, y + 0.23f, 6, FIRE);
    mesh_cone(m, x, z, 0.014f, y + 0.14f, y + 0.19f, 5, 0xf2c04a);
    mesh_set_detail(m, old);
}

/** Gable roof of tiles between z0 and z1, `half` wide to each side, pale edges and sunk pediments with a wreath */
static void gable_roof(mesh *m, float half, float z0, float z1, float y, float rise, int back, const look *l)
{
    const color_t stone = l->stone, field = color_scale(l->roof & 0xffffff, 0.62f);
    const float top = y + rise;
    models_tiles(m, v3(half, y, z1), v3(half, y, z0), v3(0, top, z0), v3(0, top, z1), l->roof);
    models_tiles(m, v3(-half, y, z0), v3(-half, y, z1), v3(0, top, z1), v3(0, top, z0), l->roof);
    for (int k = 0; k < (back ? 2 : 1); k++) {
        const float zf = k ? z0 : z1, d = k ? -1.0f : 1.0f;
        mesh_tri_out(m, v3(-half + 0.03f, y, zf - d * 0.03f), v3(half - 0.03f, y, zf - d * 0.03f), v3(0, top - 0.015f, zf - d * 0.03f), v3(0, y, (z0 + z1) / 2), field);
        for (int s = -1; s <= 1; s += 2) {
            decor_beam(m, v3(s * (half + 0.012f), y + 0.004f, zf - d * 0.012f), v3(0, top + 0.012f, zf - d * 0.012f), 0.028f, PALE(stone));
        }
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 10; i++) {
            // a wreath in the middle of the pediment, palm leaves to both sides
            float a = 2 * PI * i / 10, r = rise * 0.2f;
            mesh_blob(m, r * cosf(a), y + rise * 0.38f + r * sinf(a), zf - d * 0.024f, 0.012f, 0.012f, 0.008f, SHADED(stone));
        }
        for (int s = -1; s <= 1; s += 2) {
            for (int i = 0; i < 3; i++) {
                decor_beam(m, v3(s * rise * 0.35f, y + rise * 0.2f, zf - d * 0.026f), v3(s * (rise * 0.35f + half * (0.5f - 0.1f * i)), y + rise * (0.1f + 0.13f * i), zf - d * 0.026f), 0.008f, SHADED(stone));
            }
        }
        mesh_set_detail(m, old);
        crest(m, 0, top + 0.03f, zf - d * 0.015f, 0.075f, ORNAMENT);
        for (int s = -1; s <= 1; s += 2) {
            crest(m, s * half, y + 0.028f, zf - d * 0.015f, 0.042f, PALE(stone));
        }
    }
    decor_beam(m, v3(0, top + 0.01f, z0), v3(0, top + 0.01f, z1), 0.022f, PALE(stone));
    for (int s = -1; s <= 1; s += 2) {
        decor_beam(m, v3(s * (half + 0.008f), y + 0.002f, z0), v3(s * (half + 0.008f), y + 0.002f, z1), 0.02f, PALE(stone));
    }
}

/** Walls of the cella on y0..y1, cw wide to each side from zb to zp, with what is on their sides and back */
static void cella(mesh *m, float cw, float zb, float zp, float y0, float y1, const look *l, unsigned int seed)
{
    int first = m->count;
    const float hl = (zp - zb) / 2, h = y1 - y0;
    mesh_box(m, -cw, y0, -hl, cw, y1, hl, l->cella, l->stone);
    // a plinth, a band under the ceiling, pilasters at the corners and between them
    static const float OUT[] = { 0.022f, 0.012f }, ABOVE[] = { 0, 0.04f, 0.06f };
    const float foot[] = { y0 + ABOVE[0], y0 + ABOVE[1], y0 + ABOVE[2] };
    mouldings(m, -cw, -hl, cw, hl, OUT, foot, 2, l->stone);
    mesh_box(m, -cw - 0.01f, y1 - 0.075f, -hl - 0.01f, cw + 0.01f, y1 - 0.055f, hl + 0.01f, l->stone, PALE(l->stone));
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? cw : -cw, z = i & 2 ? hl : -hl;
        mesh_box_c(m, x - (i & 1 ? 1 : -1) * 0.022f, z - (i & 2 ? 1 : -1) * 0.022f, 0.036f, 0.036f, y0, y1, l->stone, l->stone);
        mesh_box_c(m, x - (i & 1 ? 1 : -1) * 0.022f, z - (i & 2 ? 1 : -1) * 0.022f, 0.045f, 0.045f, y1 - 0.05f, y1 - 0.02f, l->stone, PALE(l->stone));
    }
    for (int face = 1; face < 4; face++) {
        const float reach = face == 2 ? cw : hl;
        int old = mesh_set_detail(m, 1);
        if (l->veined) {
            // slabs of marble, their red veins meeting in the middle like leaves of a book
            for (int i = 0; i < 4; i++) {
                unsigned int own = seed + (unsigned int) (i + face * 20);
                const float dir = i & 1 ? 1.0f : -1.0f;
                float a = dir * reach * (0.1f + 0.7f * rnd(own, 1)), y = y0 + 0.08f + 0.1f * (float) i * rnd(own, 2);
                for (int k = 0; k < 8 && y < y1 - 0.1f; k++) {
                    float na = a - dir * reach * (0.05f + 0.2f * rnd(own, 3 + k)), ny = y + 0.05f + 0.06f * rnd(own, 12 + k);
                    if (fabsf(na) > reach - 0.06f || ny > y1 - 0.09f) {
                        break;
                    }
                    vec3 p[2];
                    for (int e = 0; e < 2; e++) {
                        float q = e ? na : a, h1 = e ? ny : y;
                        p[e] = face == 1 ? v3(cw, h1, q) : face == 2 ? v3(q, h1, -hl) : v3(-cw, h1, q);
                    }
                    decor_beam(m, p[0], p[1], 0.005f + 0.005f * rnd(own, 22 + k), MARBLED(k & 1 ? 0xc08874 : 0xcc9c88));
                    a = na, y = ny;
                }
            }
        } else {
            // courses of squared blocks
            const int rows = 9;
            for (int row = 1; row < rows; row++) {
                float y = y0 + 0.06f + (h - 0.135f) * row / rows;
                on_wall(m, face, cw, hl, 0, reach - 0.05f, y - 0.003f, y + 0.003f, 0.002f, color_scale(l->cella, 0.72f));
            }
            for (int row = 0; row < rows; row++) {
                float y = y0 + 0.06f + (h - 0.135f) * row / rows;
                for (int i = 0; i < 4; i++) {
                    float s = -reach + reach * 2 * (i + (row & 1 ? 0.5f : 0.95f)) / 4;
                    if (fabsf(s) < reach - 0.06f) {
                        on_wall(m, face, cw, hl, s, 0.003f, y, y + (h - 0.135f) / rows, 0.002f, color_scale(l->cella, 0.72f));
                    }
                }
            }
        }
        mesh_set_detail(m, old);
        if (face == 2) {
            // the back: a niche with a shell over an urn
            const float r = 0.09f, spring = y0 + 0.44f;
            arched(m, face, cw, hl, 0, y0 + 0.18f, spring, r, 0.004f, color_scale(l->stone, 0.55f));
            hood(m, face, cw, hl, 0, spring, r + 0.008f, 0.026f, l->stone);
            for (int s = -1; s <= 1; s += 2) {
                mesh_box_c(m, s * (r + 0.015f), -hl - 0.008f, 0.014f, 0.014f, y0 + 0.18f, spring, l->stone, l->stone);
            }
            mesh_box(m, -r - 0.045f, y0 + 0.15f, -hl - 0.04f, r + 0.045f, y0 + 0.18f, -hl, l->stone, PALE(l->stone));
            static const float R[] = { 0.022f, 0.012f, 0.036f, 0.044f, 0.03f, 0.018f, 0.028f }, H[] = { 0, 0.02f, 0.07f, 0.11f, 0.15f, 0.17f, 0.19f };
            shape_lathe(m, 0, y0 + 0.18f, -hl - 0.006f, R, H, 7, 10, PALE(l->stone), 0);
        } else {
            // a barred window high in each side
            on_wall(m, face, cw, hl, 0, 0.045f, y1 - 0.24f, y1 - 0.13f, 0.004f, WINDOW);
            old = mesh_set_detail(m, 1);
            for (int i = -1; i <= 1; i++) {
                on_wall(m, face, cw, hl, 0.022f * i, 0.004f, y1 - 0.24f, y1 - 0.13f, 0.008f, 0xc0b49c);
            }
            on_wall(m, face, cw, hl, 0, 0.06f, y1 - 0.13f, y1 - 0.112f, 0.014f, l->stone);
            on_wall(m, face, cw, hl, 0, 0.056f, y1 - 0.255f, y1 - 0.24f, 0.014f, l->stone);
            mesh_set_detail(m, old);
        }
    }
    settle(m, first, 0, 0, 0, (zb + zp) / 2);
}

enum { Y_FLOOR = 0, Y_TOP, Y_EAVE };
static const float LEVEL[] = { 0.3f, 1.11f, 1.2f };

/** Stairs up to the porch, `half` wide to each side, between two blocks with a coping; the podium's front is at z */
static void approach(mesh *m, float half, float z, float reach, color_t stone)
{
    const int count = 6;
    const float w = 0.11f;
    for (int i = 0; i < count; i++) {
        float y = 0.02f + (LEVEL[Y_FLOOR] - 0.02f) * (count - i) / (count + 1), a = z + reach * i / count, b = z + reach * (i + 1) / count;
        mesh_box(m, -half + w, 0, a, half - w, y, b, SHADED(stone), stone);
        int old = mesh_set_detail(m, 1);
        mesh_box(m, -half + w, y - 0.012f, b, half - w, y + 0.002f, b + 0.008f, PALE(stone), PALE(stone));
        mesh_set_detail(m, old);
    }
    for (int s = -1; s <= 1; s += 2) {
        float x0 = s > 0 ? half - w : -half, x1 = x0 + w;
        mesh_box(m, x0 - 0.012f, 0, z, x1 + 0.012f, 0.06f, z + reach + 0.03f, SHADED(stone), stone);
        mesh_box(m, x0, 0.06f, z, x1, 0.2f, z + reach + 0.01f, stone, stone);
        mesh_box(m, x0 - 0.016f, 0.2f, z, x1 + 0.016f, 0.235f, z + reach + 0.03f, stone, PALE(stone));
        // the upper step of the block, next to the porch
        mesh_box(m, x0, 0.235f, z, x1, LEVEL[Y_FLOOR] - 0.004f, z + reach * 0.3f, stone, PALE(stone));
    }
}

/** Small temple, its columns on the line z = 0 with their front to +z; hw is half the width at the columns */
static void shrine(mesh *m, float hw, float depth, const look *l, unsigned int seed)
{
    const float y0 = LEVEL[Y_FLOOR], y1 = LEVEL[Y_TOP], ye = LEVEL[Y_EAVE], w = hw + 0.09f, zb = -depth;
    const color_t stone = l->stone;
    static const float OUT[] = { 0.03f, 0.018f, 0, 0.012f, 0.026f }, FOOT[] = { 0, 0.05f, 0.075f, 0.235f, 0.262f, 0.3f };
    mouldings(m, -w, zb - 0.07f, w, 0.06f, OUT, FOOT, 5, stone);
    int old = mesh_set_detail(m, 1);
    for (int s = 0; s < 3; s++) {
        // sunk panels in the podium
        for (int i = 0; i < 3; i++) {
            int first = m->count;
            const float half = s == 1 ? w : (depth + 0.13f) / 2, p = half * 2 / 3 * (i - 1);
            on_wall(m, s + 1, w, (depth + 0.13f) / 2, p, half / 3 - 0.02f, 0.095f, 0.215f, 0.002f, color_scale(stone, 0.8f));
            on_wall(m, s + 1, w, (depth + 0.13f) / 2, p, half / 3 - 0.032f, 0.105f, 0.205f, 0.004f, color_scale(stone, 0.95f));
            settle(m, first, 0, 0, 0, (0.06f + zb - 0.07f) / 2);
        }
    }
    mesh_set_detail(m, old);
    approach(m, w, 0.086f, 0.27f, stone);
    // the cella, with its door in the shade of the porch
    const float zp = -depth * 0.32f, cw = hw - 0.02f;
    cella(m, cw, zb, zp, y0, y1, l, seed);
    portal(m, zp, 0.12f, y0, y1 - 0.17f, stone);
    brazier(m, 0.215f, y0, zp + 0.1f);
    static const float AT[4] = { -0.9f, -0.42f, 0.42f, 0.9f };
    for (int i = 0; i < 4; i++) {
        ionic(m, AT[i] * hw, 0, y0, y1, 0.036f, stone);
    }
    // architrave, frieze with teeth, cornice
    const float e = hw + 0.015f;
    mesh_box(m, -e, y1, zb - 0.02f, e, y1 + 0.035f, 0.045f, stone, stone);
    mesh_box(m, -e + 0.008f, y1 + 0.035f, zb - 0.012f, e - 0.008f, y1 + 0.065f, 0.037f, SHADED(stone), stone);
    mesh_box(m, -e - 0.03f, y1 + 0.065f, zb - 0.05f, e + 0.03f, ye, 0.075f, stone, PALE(stone));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 17; i++) {
        float s = -1 + 2 * (i + 0.5f) / 17, z = (zb + 0.025f) / 2 + s * (depth + 0.05f) / 2;
        mesh_box_c(m, s * e, 0.045f, 0.012f, 0.012f, y1 + 0.043f, y1 + 0.065f, PALE(stone), stone);
        mesh_box_c(m, s * e, zb - 0.02f, 0.012f, 0.012f, y1 + 0.043f, y1 + 0.065f, PALE(stone), stone);
        mesh_box_c(m, e, z, 0.012f, 0.012f, y1 + 0.043f, y1 + 0.065f, PALE(stone), stone);
        mesh_box_c(m, -e, z, 0.012f, 0.012f, y1 + 0.043f, y1 + 0.065f, PALE(stone), stone);
    }
    mesh_set_detail(m, old);
    gable_roof(m, e + 0.045f, zb - 0.06f, 0.09f, ye, 0.21f, 1, l);
}

/** Venus' temple: a broad porch, behind it a round cella with columns all round, half a dome of tiles in a pale rim */
static void round_shrine(mesh *m, const look *l, unsigned int seed)
{
    enum { N = 16 };
    const float y0 = LEVEL[Y_FLOOR], y1 = LEVEL[Y_TOP], ye = LEVEL[Y_EAVE], hw = 0.5f, zc = -0.36f, r = 0.42f, cr = 0.31f, top = ye + 0.27f;
    const color_t stone = l->stone;
    static const float OUT[] = { 0.03f, 0.018f, 0, 0.012f, 0.026f }, FOOT[] = { 0, 0.05f, 0.075f, 0.235f, 0.262f, 0.3f };
    mouldings(m, -0.58f, -0.2f, 0.58f, 0.06f, OUT, FOOT, 5, stone);
    static const float DRUM[] = { 0.55f, 0.55f, 0.538f, 0.538f, 0.52f, 0.52f, 0.546f, 0.546f }, RISE[] = { 0, 0.05f, 0.05f, 0.075f, 0.075f, 0.25f, 0.262f, 0.3f };
    shape_lathe(m, 0, 0, zc, DRUM, RISE, 8, 28, stone, 2);
    approach(m, 0.58f, 0.086f, 0.26f, stone);
    // the round wall, a square porch wall before it with the door
    const float WALL[] = { cr + 0.015f, cr + 0.015f, cr, cr, cr + 0.012f, cr + 0.012f }, UP[] = { y0, y0 + 0.05f, y0 + 0.055f, y1 - 0.06f, y1 - 0.06f, y1 };
    shape_lathe(m, 0, 0, zc, WALL, UP, 6, 24, l->cella, 0);
    mesh_box(m, -cr, y0, zc, cr, y1, -0.17f, l->cella, stone);
    for (int s = -1; s <= 1; s += 2) {
        mesh_box_c(m, s * (cr - 0.02f), -0.185f, 0.04f, 0.04f, y0, y1, stone, stone);
        mesh_box_c(m, s * (cr - 0.02f), -0.185f, 0.05f, 0.05f, y1 - 0.055f, y1 - 0.02f, stone, PALE(stone));
    }
    portal(m, -0.17f, 0.125f, y0, y1 - 0.17f, stone);
    brazier(m, 0.22f, y0, -0.08f);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 11; i++) {
        // flat pilasters round the drum, a dark window in every other bay
        float a = PI + PI * i / 10, c = cosf(a), s = sinf(a), b = a + PI / 20;
        shape_sector_block(m, 0, zc, cr - 0.01f, cr + 0.018f, a - 0.05f, a + 0.05f, y0, y1, stone, stone);
        if (i < 10 && i % 2 == 0) {
            shape_sector_block(m, 0, zc, cr - 0.01f, cr + 0.004f, b - 0.09f, b + 0.09f, y0 + 0.4f, y0 + 0.6f, WINDOW, WINDOW);
            shape_sector_block(m, 0, zc, cr - 0.01f, cr + 0.02f, b - 0.12f, b + 0.12f, y0 + 0.6f, y0 + 0.625f, stone, stone);
        }
        (void) c, (void) s;
    }
    mesh_set_detail(m, old);
    static const float AT[4] = { -0.92f, -0.42f, 0.42f, 0.92f };
    for (int i = 0; i < 4; i++) {
        ionic(m, AT[i] * hw, 0, y0, y1, 0.038f, stone);
    }
    for (int i = 0; i < 7; i++) {
        float a = PI + PI * i / 6;
        int first = m->count;
        ionic(m, 0, 0, y0, y1, 0.036f, stone);
        settle(m, first, PI / 2 - a, r * 1.06f * cosf(a), 0, zc + r * 1.06f * sinf(a));
    }
    // the beam over the columns: straight round the porch, then the broad rim round the back only
    mesh_box(m, -hw - 0.02f, y1, -0.05f, hw + 0.02f, y1 + 0.06f, 0.045f, SHADED(stone), stone);
    for (int s = -1; s <= 1; s += 2) {
        mesh_box(m, s > 0 ? hw - 0.09f : -hw - 0.02f, y1, zc, s > 0 ? hw + 0.02f : 0.09f - hw, y1 + 0.06f, -0.05f, SHADED(stone), stone);
    }
    mesh_box(m, -hw - 0.05f, y1 + 0.06f, zc, hw + 0.05f, ye, 0.075f, stone, PALE(stone));
    enum { RINGS = 8, ROWS = 6 };
    const float RIM[RINGS] = { r - 0.02f, r + 0.075f, r + 0.075f, r + 0.11f, r + 0.125f, r + 0.11f, r + 0.02f, r - 0.02f }, LIFT[RINGS] = { y1, y1, y1 + 0.05f, y1 + 0.06f, y1 + 0.1f, y1 + 0.135f, y1 + 0.14f, y1 + 0.12f };
    static const float BOWL[ROWS] = { 1.0f, 0.93f, 0.78f, 0.56f, 0.3f, 0.02f }, CROWN[ROWS] = { 0, 0.3f, 0.6f, 0.83f, 0.96f, 1.0f };
    const float half = hw + 0.08f, rise = top - ye, rd = r + 0.01f;
    vec3 last[ROWS];
    for (int i = 0; i <= N; i++) {
        // half a dome, lobe by lobe; next to the porch it takes on the slopes of the porch's roof
        const float a = PI + PI * i / N, c = cosf(a), s = sinf(a), before = a - PI / N, c0 = cosf(before), s0 = sinf(before);
        const float t = fminf(1, -s * 1.5f), round = t * t * (3 - 2 * t);
        vec3 row[ROWS];
        for (int k = 0; k < ROWS; k++) {
            const float q = rd * BOWL[k], slope = ye + rise * (1 - q / half), dome = ye + 0.02f + (rise - 0.02f) * CROWN[k];
            row[k] = v3(q * c, slope + (dome - slope) * round, zc + q * s);
        }
        if (i > 0) {
            const vec3 middle = v3(0, ye - 0.3f, zc);
            for (int k = 0; k + 1 < RINGS; k++) {
                mesh_quad_out(m, v3(RIM[k] * c0, LIFT[k], zc + RIM[k] * s0), v3(RIM[k] * c, LIFT[k], zc + RIM[k] * s), v3(RIM[k + 1] * c, LIFT[k + 1], zc + RIM[k + 1] * s), v3(RIM[k + 1] * c0, LIFT[k + 1], zc + RIM[k + 1] * s0),
                    v3((r + 0.05f) * (c + c0) / 2, y1 + 0.07f, zc + (r + 0.05f) * (s + s0) / 2), PALE(stone));
            }
            // the ceiling between the wall and the rim, and the foot of the tiles
            mesh_quad_out(m, v3((cr - 0.02f) * c0, y1 + 0.004f, zc + (cr - 0.02f) * s0), v3((cr - 0.02f) * c, y1 + 0.004f, zc + (cr - 0.02f) * s), v3(r * c, y1 + 0.004f, zc + r * s), v3(r * c0, y1 + 0.004f, zc + r * s0), v3(0, top, zc), SHADED(stone));
            mesh_quad_out(m, v3(last[0].x, y1 + 0.12f, last[0].z), v3(row[0].x, y1 + 0.12f, row[0].z), row[0], last[0], middle, l->roof);
            for (int k = 0; k + 1 < ROWS; k++) {
                mesh_quad_out(m, last[k], row[k], row[k + 1], last[k + 1], middle, l->roof);
            }
        }
        old = mesh_set_detail(m, 1);
        for (int k = 0; k + 1 < ROWS && i > 0 && i < N; k++) {
            vec3 p = row[k], q = row[k + 1];
            p.y += 0.004f, q.y += 0.004f;
            decor_beam(m, p, q, 0.013f, color_scale(l->roof, i & 1 ? 1.12f : 0.85f));
        }
        mesh_set_detail(m, old);
        memcpy(last, row, sizeof(last));
    }
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 1; k + 2 < RINGS; k++) {
            // the ends of the rim
            mesh_tri_out(m, v3(s * RIM[0], LIFT[0], zc), v3(s * RIM[k], LIFT[k], zc), v3(s * RIM[k + 1], LIFT[k + 1], zc), v3(s * r, y1, zc - 1), PALE(stone));
        }
        // the end of the porch's roof behind its eaves, where the dome is narrower
        mesh_tri_out(m, v3(s * half, ye - 0.01f, zc), v3(s * (rd - 0.01f), ye - 0.01f, zc), v3(s * (rd - 0.01f), ye + rise * (1 - (rd - 0.01f) / half), zc), v3(s * rd, ye, 0), PALE(stone));
    }
    gable_roof(m, half, zc, 0.09f, ye, rise, 0, l);
    (void) seed;
}

// ---------------------------------------------------------------------------------------------
// The altar before the stairs with the sign of the god

/** Leaf from (x, y) to its tip at (tx, ty), half as wide as `w`, with a rib */
static void leaf(mesh *m, float x, float y, float tx, float ty, float z, float w, color_t c)
{
    const float dx = tx - x, dy = ty - y, len = sqrtf(dx * dx + dy * dy), nx = -dy / len * w, ny = dx / len * w;
    static const float ALONG[] = { 0, 0.2f, 0.5f, 0.8f, 1 }, WIDE[] = { 0, 0.75f, 1, 0.6f, 0 };
    for (int i = 0; i < 4; i++) {
        for (int s = -1; s <= 1; s += 2) {
            vec3 a = v3(x + dx * ALONG[i], y + dy * ALONG[i], z + 0.012f), b = v3(x + dx * ALONG[i + 1], y + dy * ALONG[i + 1], z + 0.012f);
            vec3 p = v3(a.x + s * nx * WIDE[i], a.y + s * ny * WIDE[i], z), q = v3(b.x + s * nx * WIDE[i + 1], b.y + s * ny * WIDE[i + 1], z);
            mesh_quad_out(m, a, p, q, b, v3(a.x, a.y, z - 1), color_scale(c, s > 0 ? 1.12f : 0.88f));
        }
    }
    decor_beam(m, v3(x, y, z + 0.012f), v3(tx, ty, z + 0.006f), 0.006f, color_scale(c, 1.4f));
}

static void sign_ceres(mesh *m, float cx, float y, float z)
{
    // a sprig of olive
    const vec3 stem[4] = { v3(cx - 0.17f, y - 0.16f, z + 0.004f), v3(cx - 0.08f, y - 0.075f, z + 0.008f), v3(cx - 0.01f, y - 0.02f, z + 0.01f), v3(cx + 0.02f, y + 0.0f, z + 0.008f) };
    const float r[4] = { 0.013f, 0.01f, 0.008f, 0.006f };
    person_tube(m, stem, r, 4, 6, 0x4c6a28);
    leaf(m, cx + 0.01f, y - 0.01f, cx + 0.225f, y + 0.09f, z + 0.004f, 0.05f, 0x3f8420);
    leaf(m, cx - 0.09f, y - 0.09f, cx + 0.05f, y - 0.12f, z + 0.004f, 0.028f, 0x4a8c28);
    leaf(m, cx - 0.12f, y - 0.11f, cx - 0.2f, y + 0.0f, z + 0.004f, 0.026f, 0x35741c);
    decor_beam(m, v3(cx - 0.055f, y - 0.05f, z + 0.008f), v3(cx - 0.06f, y + 0.05f, z + 0.012f), 0.008f, 0x4c6a28);
    mesh_blob(m, cx - 0.062f, y + 0.085f, z + 0.012f, 0.036f, 0.044f, 0.03f, 0x2c2430);
    mesh_blob(m, cx - 0.072f, y + 0.1f, z + 0.036f, 0.008f, 0.01f, 0.006f, 0x8c84a0);
}

static void sign_neptune(mesh *m, float cx, float y, float z)
{
    enum { N = 12 };
    // a ship with high ends, her planks, mast, yard and sail, on waves
    for (int row = 0; row < 3; row++) {
        for (int i = 0; i < N; i++) {
            float t0 = -1 + 2.0f * i / N, t1 = -1 + 2.0f * (i + 1) / N, lift = 0.036f * row, thin = 0.036f;
#define KEEL(t) (y - 0.155f + 0.15f * (t) * (t) * (0.6f + 0.4f * (t) * (t)))
            float a = KEEL(t0) + lift * (1 - 0.5f * t0 * t0), b = KEEL(t1) + lift * (1 - 0.5f * t1 * t1), ha = thin * (1 - 0.45f * t0 * t0), hb = thin * (1 - 0.45f * t1 * t1);
            float bulge = 0.012f + 0.006f * row;
            mesh_quad_out(m, v3(cx + t0 * 0.215f, a, z + bulge), v3(cx + t1 * 0.215f, b, z + bulge), v3(cx + t1 * 0.215f, b + hb, z + bulge + 0.005f), v3(cx + t0 * 0.215f, a + ha, z + bulge + 0.005f), v3(cx, y, z - 1),
                row == 2 ? 0x9c5c34 : row ? 0x7c4426 : 0x683820);
#undef KEEL
        }
    }
    decor_beam(m, v3(cx - 0.215f, y - 0.015f, z + 0.02f), v3(cx - 0.185f, y + 0.055f, z + 0.02f), 0.02f, 0x9c5c34);
    decor_beam(m, v3(cx + 0.215f, y - 0.015f, z + 0.02f), v3(cx + 0.235f, y + 0.03f, z + 0.02f), 0.018f, 0x9c5c34);
    const float mx = cx - 0.01f, top = y + 0.165f;
    decor_beam(m, v3(mx, y - 0.08f, z + 0.016f), v3(mx, top, z + 0.016f), 0.018f, 0x6c3c20);
    decor_beam(m, v3(mx - 0.13f, y + 0.12f, z + 0.024f), v3(mx + 0.1f, y + 0.145f, z + 0.024f), 0.012f, 0x6c3c20);
    for (int i = 0; i < 4; i++) {
        // the sail, filled by the wind
        float a = i / 4.0f, b = (i + 1) / 4.0f, da = 0.02f + 0.025f * sinf(PI * a), db = 0.02f + 0.025f * sinf(PI * b);
        mesh_quad_out(m, v3(mx - 0.1f + 0.17f * a, y + 0.115f, z + 0.018f), v3(mx - 0.1f + 0.17f * b, y + 0.12f, z + 0.018f), v3(mx - 0.075f + 0.15f * b, y - 0.03f, z + db), v3(mx - 0.075f + 0.15f * a, y - 0.03f, z + da), v3(cx, y, z - 1),
            CLOTH(i & 1 ? 0xc89468 : 0xb47c54));
    }
    decor_beam(m, v3(mx, top, z + 0.014f), v3(cx + 0.2f, y - 0.03f, z + 0.02f), 0.005f, 0x8c6444);
    decor_beam(m, v3(mx, top, z + 0.014f), v3(cx - 0.19f, y - 0.02f, z + 0.02f), 0.005f, 0x8c6444);
    decor_beam(m, v3(cx - 0.17f, y + 0.03f, z + 0.028f), v3(cx - 0.21f, y - 0.14f, z + 0.028f), 0.011f, 0xa87048);
    for (int i = 0; i < 7; i++) {
        float x = cx - 0.2f + 0.066f * i;
        const vec3 w[3] = { v3(x - 0.034f, y - 0.165f, z + 0.012f), v3(x, y - 0.15f, z + 0.02f), v3(x + 0.034f, y - 0.165f, z + 0.012f) };
        const float wr[3] = { 0.005f, 0.01f, 0.005f };
        person_tube(m, w, wr, 3, 5, i & 1 ? 0x5c94b8 : 0x78b0cc);
    }
}

/** Upright disc of n sides at (cx, cy) with its face at z */
static void disc_face(mesh *m, float cx, float cy, float z, float r0, float r1, float dz, int n, color_t c)
{
    for (int i = 0; i < n; i++) {
        float a = 2 * PI * i / n, b = 2 * PI * (i + 1) / n;
        mesh_quad_out(m, v3(cx + r1 * cosf(a), cy + r1 * sinf(a), z), v3(cx + r1 * cosf(b), cy + r1 * sinf(b), z), v3(cx + r0 * cosf(b), cy + r0 * sinf(b), z + dz), v3(cx + r0 * cosf(a), cy + r0 * sinf(a), z + dz), v3(cx, cy, z - 1), c);
    }
}

static void sign_mercury(mesh *m, float cx, float y, float z)
{
    // a great coin with his head in a winged hat
    disc_face(m, cx, y, z, 0.215f, 0.235f, 0.03f, 28, 0xa85e1c);
    disc_face(m, cx, y, z + 0.03f, 0.2f, 0.215f, 0, 28, 0xe09434);
    disc_face(m, cx, y, z + 0.03f, 0.185f, 0.2f, -0.012f, 28, 0x9c5a1c);
    disc_face(m, cx, y, z + 0.018f, 0.001f, 0.185f, 0, 28, 0xcc7e26);
    for (int i = 0; i < 26; i++) {
        float a = 2 * PI * i / 26;
        mesh_blob(m, cx + 0.168f * cosf(a), y + 0.168f * sinf(a), z + 0.02f, 0.008f, 0.008f, 0.007f, 0xecaa4c);
    }
    static const float HEAD[][2] = { { 0.05f, 0.09f }, { 0.0f, 0.105f }, { -0.045f, 0.09f }, { -0.066f, 0.06f }, { -0.066f, 0.035f }, { -0.092f, 0.004f }, { -0.07f, -0.006f }, { -0.076f, -0.022f }, { -0.064f, -0.03f },
        { -0.07f, -0.044f }, { -0.054f, -0.068f }, { -0.02f, -0.066f }, { -0.03f, -0.12f }, { 0.07f, -0.128f }, { 0.048f, -0.05f }, { 0.072f, 0.0f }, { 0.076f, 0.05f } };
    const int n = COUNT(HEAD);
    for (int i = 0; i < n; i++) {
        const float *a = HEAD[i], *b = HEAD[(i + 1) % n];
        vec3 mid = v3(cx, y + 0.01f, z + 0.042f), p = v3(cx + a[0], y + a[1], z + 0.026f), q = v3(cx + b[0], y + b[1], z + 0.026f);
        mesh_tri_out(m, mid, p, q, v3(cx, y, z - 1), 0xe49c40);
        mesh_quad_out(m, p, q, v3(q.x, q.y, z + 0.018f), v3(p.x, p.y, z + 0.018f), mid, 0x8c5018);
    }
    mesh_blob(m, cx - 0.05f, y + 0.026f, z + 0.034f, 0.009f, 0.006f, 0.006f, 0x7a4214);
    for (int i = 0; i < 5; i++) {
        mesh_blob(m, cx + 0.03f + 0.012f * i, y + 0.028f - 0.024f * i, z + 0.034f, 0.018f, 0.018f, 0.014f, i & 1 ? 0xb86e20 : 0xd48a30);
    }
    decor_beam(m, v3(cx - 0.085f, y + 0.058f, z + 0.04f), v3(cx + 0.085f, y + 0.05f, z + 0.04f), 0.012f, 0xf0b458);
    leaf(m, cx + 0.01f, y + 0.07f, cx + 0.12f, y + 0.12f, z + 0.036f, 0.026f, 0xe8a848);
}

void sign_block(mesh *m, float cx, float zf, float y0, float angle, float w, float d, float h, color_t stone, int god)
{
    int first = m->count;
    const float hw = w / 2, z0 = zf - d;
    static const float OUT[] = { 0.045f, 0.03f, 0.012f }, FOOT[] = { 0.0f, 0.075f, 0.12f, 0.14f }, CAP[] = { 0.012f, 0.028f, 0.045f };
    const float foot[] = { y0 + FOOT[0], y0 + FOOT[1], y0 + FOOT[2], y0 + FOOT[3] }, cap[] = { y0 + h - 0.1f, y0 + h - 0.08f, y0 + h - 0.055f, y0 + h };
    mouldings(m, cx - hw, z0, cx + hw, zf, OUT, foot, 3, stone);
    mesh_box(m, cx - hw, y0 + 0.14f, z0, cx + hw, y0 + h - 0.1f, zf, stone, stone);
    mouldings(m, cx - hw, z0, cx + hw, zf, CAP, cap, 3, stone);
    // the top, worn in the middle by offerings
    mesh_box(m, cx - hw + 0.06f, y0 + h, z0 + 0.05f, cx + hw - 0.06f, y0 + h + 0.008f, zf - 0.05f, PALE(stone), color_scale(stone, 1.1f));
    int old = mesh_set_detail(m, 1);
    const float mid = y0 + (0.14f + h - 0.1f) / 2, p0 = y0 + 0.16f, p1 = y0 + h - 0.12f;
    if (god != GOD_MERCURY) {
        // a frame round the sign
        for (int k = 0; k < 4; k++) {
            float a = k & 1 ? hw - 0.02f : -hw + 0.02f, b = k & 1 ? p1 : p0;
            decor_beam(m, k & 2 ? v3(cx + a, p0, zf + 0.002f) : v3(cx - hw + 0.02f, b, zf + 0.002f), k & 2 ? v3(cx + a, p1, zf + 0.002f) : v3(cx + hw - 0.02f, b, zf + 0.002f), 0.012f, PALE(stone));
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        // sunk panels on the short sides, a wreath at the back
        float x = cx + s * (hw + 0.002f);
        mesh_quad_out(m, v3(x, p0 + 0.02f, z0 + 0.05f), v3(x, p0 + 0.02f, zf - 0.05f), v3(x, p1 - 0.02f, zf - 0.05f), v3(x, p1 - 0.02f, z0 + 0.05f), v3(cx, mid, (z0 + zf) / 2), color_scale(stone, 0.86f));
    }
    for (int i = 0; i < 14; i++) {
        float a = 2 * PI * i / 14;
        mesh_blob(m, cx + 0.1f * cosf(a), mid + 0.1f * sinf(a), z0 - 0.004f, 0.022f, 0.022f, 0.014f, i & 1 ? SHADED(stone) : stone);
    }
    if (god == GOD_CERES) sign_ceres(m, cx, mid, zf + 0.004f);
    else if (god == GOD_NEPTUNE) sign_neptune(m, cx, mid, zf + 0.004f);
    else if (god == GOD_MERCURY) sign_mercury(m, cx, mid, zf + 0.002f);
    mesh_set_detail(m, old);
    mesh_rotate(m, first, angle, cx, zf);
}

/** Low pedestal of a statue, half `half` wide, its top at h */
static void statue_base(mesh *m, float x, float z, float half, float h, float yaw, color_t c)
{
    int first = m->count;
    static const float OUT[] = { 0.03f, 0.016f, 0, 0.014f, 0.03f };
    const float y[] = { 0, 0.045f, 0.07f, h - 0.065f, h - 0.045f, h };
    mouldings(m, -half, -half, half, half, OUT, y, 5, c);
    int old = mesh_set_detail(m, 1);
    for (int face = 0; face < 4; face++) {
        on_wall(m, face, half, half, 0, half - 0.04f, 0.09f, h - 0.085f, 0.002f, SHADED(c));
        on_wall(m, face, half, half, 0, half - 0.052f, 0.1f, h - 0.095f, 0.004f, c);
    }
    mesh_set_detail(m, old);
    settle(m, first, yaw, x, 0, z);
}

// ---------------------------------------------------------------------------------------------

/** Gravel plot with a yard of pink bricks in a ring of white stones; the yard is an oval, squarer with a higher p */
static void yard_of_bricks(mesh *m, float cx, float cz, float rx, float rz, float p, unsigned int seed)
{
    enum { N = 48 };
    float pt[N + 1][2];
    mesh_flat(m, 0, 0, 2, 2, 0.004f, COBBLES(color_vary(0xaca68c, seed, 0.03f)));
    for (int i = 0; i <= N; i++) {
        float a = 2 * PI * i / N, c = cosf(a), s = sinf(a), r = powf(powf(fabsf(c), p) + powf(fabsf(s), p), -1 / p);
        pt[i][0] = fminf(fmaxf(cx + rx * r * c, 0.03f), 1.97f);
        pt[i][1] = fminf(fmaxf(cz + rz * r * s, 0.03f), 1.97f);
    }
    const color_t brick = PATTERN_COLOR(PATTERN_PAVING, color_vary(0xe49878, seed + 1, 0.02f));
    for (int i = 0; i < N; i++) {
        mesh_tri_out(m, v3(cx, 0.016f, cz), v3(pt[i][0], 0.016f, pt[i][1]), v3(pt[i + 1][0], 0.016f, pt[i + 1][1]), v3(cx, -1, cz), brick);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 26; i++) {
        // the joints of the courses, and bricks burnt darker or lighter
        float z = 0.08f + 0.072f * i, u = fabsf(z - cz) / rz;
        if (u >= 0.97f) {
            continue;
        }
        float reach = rx * powf(1 - powf(u, p), 1 / p) - 0.03f, x0 = fmaxf(cx - reach, 0.05f), x1 = fminf(cx + reach, 1.95f);
        mesh_flat(m, x0, z - 0.004f, x1, z + 0.004f, 0.0185f, 0xa86a54);
        for (int k = 0; k < 5; k++) {
            unsigned int own = seed + 50u + (unsigned int) (i * 6 + k);
            float x = x0 + (x1 - x0 - 0.13f) * rnd(own, 1);
            mesh_flat(m, x, z + 0.006f, x + 0.12f, z + 0.066f, 0.018f, PATTERN_COLOR(PATTERN_PLASTER, color_vary(k & 1 ? 0xf0b090 : 0xc87c60, own, 0.05f)));
        }
    }
    mesh_set_detail(m, old);
    kerb(m, (const float (*)[2]) pt, N + 1, 0.05f, 0.034f, 0xf4eed4, seed + 2);
}

void models_small_temple(mesh *m, int god, unsigned int seed)
{
    static const struct {
        color_t stone, cella, roof;
        float yaw, x, z;           // the way it looks, the middle of its row of columns
        float hw, depth;
        float yx, yz, rx, rz, p;   // the yard
    } PLAN[5] = {
        { 0xf0e8cc, 0xaca08c, 0x2c6444, 1.06f, 0.89f, 0.95f, 0.34f, 0.74f, 1.0f, 1.0f, 0.95f, 0.95f, 3.0f },
        { 0xeef2f6, 0x70767e, 0x4a5c90, 0.235f, 0.985f, 0.87f, 0.34f, 0.74f, 0.96f, 0.97f, 0.7f, 0.97f, 4.0f },
        { 0xf4e8c8, 0x645a48, 0xe8a024, 0.0f, 1.06f, 0.8f, 0.34f, 0.74f, 1.0f, 0.96f, 0.76f, 0.96f, 8.0f },
        { 0xf0d4c8, 0xe8c4b4, 0x4a4a54, PI / 2, 0.8f, 1.08f, 0.35f, 0.72f, 1.0f, 1.0f, 0.95f, 0.95f, 12.0f },
        { 0xece2de, 0xb4aaa6, 0xd8442c, 1.52f, 0.8f, 0.9f, 0.5f, 0.74f, 1.0f, 1.0f, 0.95f, 0.95f, 2.0f },
    };
    const look l = { MARBLED(color_vary(PLAN[god].stone, seed, 0.015f)), god == GOD_MARS ? MARBLED(PLAN[god].cella) : ROCKY(color_vary(PLAN[god].cella, seed + 1, 0.03f)), TILED(color_vary(PLAN[god].roof, seed + 2, 0.02f)), god == GOD_MARS };
    yard_of_bricks(m, PLAN[god].yx, PLAN[god].yz, PLAN[god].rx, PLAN[god].rz, PLAN[god].p, seed + 3);
    int first = m->count;
    if (god == GOD_VENUS) round_shrine(m, &l, seed + 4);
    else shrine(m, PLAN[god].hw, PLAN[god].depth, &l, seed + 4);
    settle(m, first, PLAN[god].yaw, PLAN[god].x, 0.01f, PLAN[god].z);
    const color_t white = MARBLED(0xf4f0ec);
    switch (god) {
        case GOD_CERES: sign_block(m, 1.76f, 1.4f, 0.01f, 1.06f, 0.6f, 0.34f, 0.61f, MARBLED(0xece4c8), god); break;
        case GOD_NEPTUNE: sign_block(m, 1.2f, 1.87f, 0.01f, 0.235f, 0.58f, 0.38f, 0.6f, MARBLED(0xd4e6f0), god); break;
        case GOD_MERCURY: sign_block(m, 0.94f, 1.9f, 0.01f, 0, 0.58f, 0.48f, 0.73f, MARBLED(0xf0e6c8), god); break;
        case GOD_MARS:
            statue_base(m, 1.59f, 0.88f, 0.26f, 0.31f, 0, l.stone);
            mars_statue(m, 1.6f, 0.86f, 0.31f, 1.46f, white);
            break;
        default:
            statue_base(m, 1.62f, 0.97f, 0.235f, 0.31f, 0, l.stone);
            {
                // Venus in a mantle over her long dress, one arm held out
                person p = person_statue(PERSON_TOGA, HEAD_BUN, white);
                p.hand_r = v3(0.17f, 0.66f, 0.1f);
                p.hand_l = v3(0.13f, 0.6f, -0.05f);
                p.tilt = 0.07f;
                p.look = -0.3f;
                person_build(m, 1.62f, 0.31f, 0.97f, 1.42f, person_heading(FACE_SOUTH), &p);
            }
            break;
    }
}

// ---------------------------------------------------------------------------------------------
// Oracle

/** Grey column of drums with a bowl for the fire on it */
static void torch(mesh *m, float x, float z, float h, color_t stone)
{
    mesh_box_c(m, x, z, 0.1f, 0.1f, 0, 0.035f, SHADED(0xd0c8b4), 0xe8e0c8);
    mesh_box_c(m, x, z, 0.08f, 0.08f, 0.035f, 0.065f, SHADED(0xd0c8b4), 0xf0e8d0);
    const int drums = 6;
    for (int i = 0; i < drums; i++) {
        float y0 = 0.065f + (h - 0.065f) * i / drums, y1 = 0.065f + (h - 0.065f) * (i + 1) / drums;
        const float r[] = { 0.05f, 0.056f, 0.056f, 0.05f }, y[] = { y0, y0 + 0.008f, y1 - 0.008f, y1 };
        shape_lathe(m, x, 0, z, r, y, 4, 12, color_vary(stone, (unsigned int) i * 77u, 0.05f), 0);
    }
    static const float R[] = { 0.045f, 0.06f, 0.095f, 0.105f, 0.09f, 0.03f }, H[] = { 0, 0.02f, 0.05f, 0.075f, 0.078f, 0.055f };
    shape_lathe(m, x, h, z, R, H, 6, 14, ROCKY(0xd8ccac), 0);
}

void models_oracle(mesh *m, unsigned int seed)
{
    enum { BAYS = 10 };
    const float c = 1.0f, r = 0.665f, y0 = 0.26f, y1 = 0.93f, spring = y0 + 0.3f, half = 0.1f;
    const color_t wall = ROCKY(color_vary(0xb4a090, seed, 0.02f)), grey = ROCKY(color_vary(0x8c98a4, seed + 1, 0.02f)), cream = ROCKY(color_vary(0xe8dcbc, seed + 2, 0.02f));
    yard_of_bricks(m, 1, 1, 0.965f, 0.965f, 2.6f, seed + 3);
    // three round steps
    static const float STEP[] = { 0.91f, 0.84f, 0.77f };
    for (int i = 0; i < 3; i++) {
        float a = i ? 0.02f + 0.08f * i : 0, b = 0.1f + 0.08f * i;
        const float rr[] = { STEP[i] - 0.012f, STEP[i] - 0.012f, STEP[i], STEP[i], STEP[i] - 0.1f }, hh[] = { a, b - 0.025f, b - 0.02f, b, b };
        shape_lathe(m, c, 0, c, rr, hh, 5, 40, cream, 0);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 24; k++) {
            float t = 2 * PI * (k + 0.5f * (i & 1)) / 24, x = cosf(t), z = sinf(t);
            decor_beam(m, v3(c + x * (STEP[i] - 0.07f), b + 0.001f, c + z * (STEP[i] - 0.07f)), v3(c + x * (STEP[i] - 0.002f), b + 0.001f, c + z * (STEP[i] - 0.002f)), 0.005f, 0xa89c80);
        }
        mesh_set_detail(m, old);
    }
    mesh_cylinder(m, c, c, 0.68f, 0.2f, y0, 40, cream, PATTERN_COLOR(PATTERN_PAVING, 0xd8ccb0));
    // the dark hall within, a fire burning in its middle; the wall round it stands on piers and arches
    mesh_cylinder(m, c, c, r - 0.09f, y0, y1, 20, 0x2c2420, 0x2c2420);
    for (int i = 0; i < BAYS; i++) {
        enum { N = 8 };
        const float mid = PI / 4 + 0.14f + 2 * PI * i / BAYS, open = half / r, step = PI / BAYS;
        // solid wall to both sides of the arch and over it
        for (int s = -1; s <= 1; s += 2) {
            float a = mid + s * open, b = mid + s * step;
            shape_sector_block(m, c, c, r - 0.1f, r, fminf(a, b), fmaxf(a, b), y0, y1, wall, wall);
            // pale foot, jambs of grey blocks
            shape_sector_block(m, c, c, r - 0.02f, r + 0.014f, fminf(a, b), fmaxf(a, b), y0, y0 + 0.035f, cream, cream);
            for (int k = 0; k < 4; k++) {
                float ya = y0 + 0.075f * k, wide = k & 1 ? 0.038f : 0.048f, e = a + s * wide / r;
                shape_sector_block(m, c, c, r - 0.05f, r + 0.024f, fminf(a, e), fmaxf(a, e), ya + 0.003f, ya + 0.072f, color_vary(grey, seed + (unsigned int) (i * 9 + k * 3 + s), 0.06f), color_scale(grey, 1.1f));
            }
        }
        for (int k = 0; k < N; k++) {
            float u0 = -1 + 2.0f * k / N, u1 = -1 + 2.0f * (k + 1) / N, h0 = spring + half * sqrtf(1 - u0 * u0), h1 = spring + half * sqrtf(1 - u1 * u1), a = mid + u0 * open, b = mid + u1 * open;
            vec3 p = v3(c + r * cosf(a), h0, c + r * sinf(a)), q = v3(c + r * cosf(b), h1, c + r * sinf(b)), in = v3(c, 0.6f, c);
            mesh_quad_out(m, p, q, v3(q.x, y1, q.z), v3(p.x, y1, p.z), in, wall);
            const float ri = r - 0.09f;
            mesh_quad_out(m, p, q, v3(c + ri * cosf(b), h1, c + ri * sinf(b)), v3(c + ri * cosf(a), h0, c + ri * sinf(a)), v3(c + r * cosf(mid), 9, c + r * sinf(mid)), color_scale(wall, 0.6f));
        }
        // the ring of wedge stones round the arch
        const vec3 o = v3(c + (r + 0.018f) * cosf(mid), spring, c + (r + 0.018f) * sinf(mid)), along = v3(-sinf(mid), 0, cosf(mid));
        for (int k = 0; k < 9; k++) {
            float a = PI * k / 9 + 0.03f, b = PI * (k + 1) / 9 - 0.03f, rr = half + 0.024f;
            decor_beam(m, v3(o.x + along.x * rr * cosf(a), o.y + rr * sinf(a), o.z + along.z * rr * cosf(a)), v3(o.x + along.x * rr * cosf(b), o.y + rr * sinf(b), o.z + along.z * rr * cosf(b)), 0.038f,
                color_vary(k == 4 ? color_scale(grey, 1.2f) : grey, seed + (unsigned int) (i * 11 + k), 0.06f));
        }
        // doors of dark wood half open in the back of the arch, light from within
        for (int s = -1; s <= 1; s += 2) {
            float a = mid + s * open, b = mid + s * open * 0.35f;
            shape_sector_block(m, c, c, r - 0.1f, r - 0.082f, fminf(a, b), fmaxf(a, b), y0, spring + 0.03f, BOARDS(0x4c3626), 0x4c3626);
        }
        shape_sector_block(m, c, c, r - 0.095f, r - 0.0885f, mid - open * 0.35f, mid + open * 0.35f, y0, spring + 0.05f, WINDOW, WINDOW);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 4; k++) {
            // stones in the plaster, and the dark holes of the beams under the rim
            unsigned int own = seed + 300u + (unsigned int) (i * 7 + k);
            float a = mid + (k & 1 ? 1 : -1) * (open + 0.13f + 0.05f * rnd(own, 1)), y = y0 + 0.08f + 0.5f * rnd(own, 2);
            shape_sector_block(m, c, c, r - 0.01f, r + 0.005f, a - 0.03f, a + 0.03f, y, y + 0.045f, color_vary(k & 2 ? 0xc4b4a0 : 0x9c8878, own, 0.06f), 0xc4b4a0);
            float q = mid + 2 * PI / BAYS * (k + 0.5f) / 4;
            shape_sector_block(m, c, c, r - 0.02f, r + 0.003f, q - 0.022f, q + 0.022f, y1 - 0.085f, y1 - 0.04f, 0x3c3028, 0x3c3028);
        }
        mesh_set_detail(m, old);
    }
    // the thick rim
    static const float RIM[] = { 0.64f, 0.7f, 0.735f, 0.75f, 0.745f, 0.72f, 0.67f, 0.62f }, LIFT[] = { 0, 0.0f, 0.03f, 0.07f, 0.115f, 0.145f, 0.15f, 0.135f };
    shape_lathe(m, c, y1 - 0.01f, c, RIM, LIFT, 8, 40, cream, 0);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 26; i++) {
        float a = 2 * PI * i / 26, x = cosf(a), z = sinf(a);
        decor_beam(m, v3(c + 0.748f * x, y1 + 0.06f, c + 0.748f * z), v3(c + 0.725f * x, y1 + 0.13f, c + 0.725f * z), 0.007f, 0xa89c80);
        decor_beam(m, v3(c + 0.725f * x, y1 + 0.135f, c + 0.725f * z), v3(c + 0.64f * x, y1 + 0.14f, c + 0.64f * z), 0.007f, 0xa89c80);
    }
    mesh_set_detail(m, old);
    // the dome: plates of gilded bronze between ribs, polished brighter where the light falls
    enum { PLATES = 20, ROWS = 6 };
    float dr[ROWS + 1], dh[ROWS + 1];
    for (int k = 0; k <= ROWS; k++) {
        float t = PI / 2 * k / ROWS;
        dr[k] = 0.63f * cosf(t) + (k == ROWS ? 0.04f : 0);
        dh[k] = y1 + 0.12f + 0.45f * sinf(t);
    }
    for (int i = 0; i < PLATES; i++) {
        float a = 2 * PI * i / PLATES, b = 2 * PI * (i + 1) / PLATES;
        for (int k = 0; k < ROWS; k++) {
            unsigned int own = seed + 600u + (unsigned int) (i * 8 + k);
            color_t gold = color_vary((i + k) % 3 ? 0xb8842c : 0xcc983a, own, 0.07f);
            vec3 p = v3(c + dr[k] * cosf(a), dh[k], c + dr[k] * sinf(a)), q = v3(c + dr[k] * cosf(b), dh[k], c + dr[k] * sinf(b)), s = v3(c + dr[k + 1] * cosf(b), dh[k + 1], c + dr[k + 1] * sinf(b)),
                 t = v3(c + dr[k + 1] * cosf(a), dh[k + 1], c + dr[k + 1] * sinf(a));
            mesh_quad_out(m, p, q, s, t, v3(c, y1, c), PATTERN_COLOR(PATTERN_PLASTER, gold));
            old = mesh_set_detail(m, k > 0);
            decor_beam(m, p, t, 0.008f, i & 1 ? 0x8c641c : 0xdcac4c);
            decor_beam(m, p, q, 0.005f, 0x946c24);
            mesh_set_detail(m, old);
        }
    }
    mesh_cylinder(m, c, c, 0.06f, y1 + 0.56f, y1 + 0.59f, 12, 0xe0b04c, 0xe0b04c);
    mesh_blob(m, c, y1 + 0.61f, c, 0.03f, 0.035f, 0.03f, 0xf0c868);
    // torches at the front, bushes beside the steps
    torch(m, 0.3f, 1.78f, 0.61f, grey);
    torch(m, 1.32f, 1.82f, 0.61f, grey);
    static const float BUSH[][2] = { { 0.24f, 1.5f }, { 1.7f, 1.7f } };
    for (int i = 0; i < 2; i++) {
        mesh_blob(m, BUSH[i][0], 0.1f, BUSH[i][1], 0.09f, 0.085f, 0.09f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x145c20));
        leaves(m, BUSH[i][0], 0.13f, BUSH[i][1], 0.12f, 0.11f, 60, seed + 700u + (unsigned int) i);
    }
}
