/*
 * Shipyard, dock and wharf, from the game's four pictures of each. They are built with the water on the north side
 * (z = 0), as in the first picture; models_industry turns them to the side where the building has its water. The row of
 * tiles at the water is under water: the models bring the bank that falls away under their decks.
 */

#include "models_yards.h"
#include "models_person.h"

#define DECK_WOOD 0x88602c
#define BEAM_WOOD 0x5e4022
#define GREY_POST 0x767c84
#define WHITEWASH 0xf6f2e4
#define ROPE 0xd8982c
#define RED_WOOD 0x9c3418

static float smooth(float t)
{
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return t * t * (3 - 2 * t);
}

/** Bank of a building n tiles wide: from the ground round it up to `top`, and down under the water at the north */
static void bank(mesh *m, int n, float top, float shore, unsigned int seed)
{
    enum { MAX = 15 };
    const int count = n * 5;
    float h[MAX + 1][MAX + 1];
    for (int j = 0; j <= count; j++) {
        for (int i = 0; i <= count; i++) {
            float x = n * (float) i / count, z = n * (float) j / count, e = x;
            e = n - x < e ? n - x : e;
            e = n - z < e ? n - z : e;
            float land = top * smooth(e / 0.32f), r = rnd(seed + (unsigned int) (j * 16 + i), 3) - 0.5f;
            h[j][i] = -0.17f + (land + 0.17f) * smooth((z - shore - 0.1f * r) / (1 - shore)) + (e > 0.01f && z > 0.01f ? 0.025f * r : 0) + 0.004f;
        }
    }
    for (int j = 0; j < count; j++) {
        for (int i = 0; i < count; i++) {
            float a = h[j][i], b = h[j + 1][i], c = h[j + 1][i + 1], d = h[j][i + 1];
            if (a < -0.125f && b < -0.125f && c < -0.125f && d < -0.125f) {
                continue;
            }
            float x0 = n * (float) i / count, x1 = n * (float) (i + 1) / count, z0 = n * (float) j / count, z1 = n * (float) (j + 1) / count;
            float edge = x0 < n - x1 ? x0 : n - x1;
            edge = n - z1 < edge ? n - z1 : edge;
            unsigned int s = seed + 300 + (unsigned int) (j * 16 + i);
            // grass at the edge, trodden sand further in and at the water
            float green = z0 < 0.95f ? 0 : 1.15f - edge / 0.3f + 0.5f * (rnd(s, 1) - 0.5f);
            color_t col = green > 0.5f ? TURFED(color_mix(0x9c8c50, 0x586a28, smooth(green))) : SANDY(color_vary(b < -0.02f ? 0xa08c62 : 0xbcaa7c, s, 0.05f));
            mesh_quad(m, v3(x0, a, z0), v3(x0, b, z1), v3(x1, c, z1), v3(x1, d, z0), col);
        }
    }
    // stones washed out along the shore
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < n * 9; i++) {
        float x = 0.05f + (n - 0.1f) * rnd(seed + 5, i), z = shore + 0.12f + 0.3f * rnd(seed + 6, i), r = 0.02f + 0.025f * rnd(seed + 7, i);
        rock(m, x, -0.14f + 0.3f * smooth((z - shore) / (1 - shore)), z, r, r * 1.3f, color_vary(0xc4bca4, seed + (unsigned int) i, 0.12f), seed + 8 + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

/** Pier of rough stones that carries a deck */
static void pier(mesh *m, float x, float z, float top, unsigned int seed)
{
    for (int i = 0; i < 4; i++) {
        float y0 = -0.2f + (top + 0.2f) * i / 4, y1 = -0.2f + (top + 0.2f) * (i + 1) / 4, r = 0.075f - 0.007f * i;
        float dx = 0.012f * (rnd(seed, i) - 0.5f), dz = 0.012f * (rnd(seed + 1, i) - 0.5f);
        box(m, x + dx - r, y0, z + dz - r, x + dx + r, y1 - 0.004f, z + dz + r, ROCKY(color_vary(0x9aa09c, seed + (unsigned int) i, 0.1f)));
    }
}

/** Deck of planks along x with heavy timbers round it, `thick` from its top down */
static void deck(mesh *m, float x0, float z0, float x1, float z1, float top, float thick, unsigned int seed)
{
    mesh_box(m, x0 + 0.012f, top - thick, z0 + 0.012f, x1 - 0.012f, top - 0.008f, z1 - 0.012f, TIMBER(BEAM_WOOD), TIMBER(color_scale(DECK_WOOD, 0.5f)));
    mesh_quad_out(m, v3(x0, top - thick, z0), v3(x1, top - thick, z0), v3(x1, top - thick, z1), v3(x0, top - thick, z1), v3(x0, top, z0), color_scale(BEAM_WOOD, 0.6f));
    int n = (int) ((z1 - z0) / 0.085f) + 1;
    for (int i = 0; i < n; i++) {
        float a = z0 + (z1 - z0) * i / n, b = z0 + (z1 - z0) * (i + 1) / n - 0.007f, cut = x0 + (x1 - x0) * (0.3f + 0.4f * rnd(seed + 1, i));
        for (int k = 0; k < 2; k++) {
            mesh_box(m, k ? cut + 0.004f : x0 - 0.004f, top - 0.012f, a, k ? x1 + 0.004f : cut - 0.004f, top, b, TIMBER(BEAM_WOOD),
                TIMBER(color_vary(DECK_WOOD, seed + 7 + (unsigned int) (2 * i + k), 0.11f)));
        }
    }
    // short upright boards along the sides
    int old = mesh_set_detail(m, 1);
    for (int side = 0; side < 4; side++) {
        float s0 = side & 1 ? z0 : x0, s1 = side & 1 ? z1 : x1;
        int k = (int) ((s1 - s0) / 0.1f) + 1;
        for (int i = 0; i < k; i++) {
            float a = s0 + (s1 - s0) * i / k + 0.003f, b = s0 + (s1 - s0) * (i + 1) / k - 0.003f, low = top - thick - 0.012f * rnd(seed + 70 + (unsigned int) side, i);
            color_t c = TIMBER(color_vary(0x7c5428, seed + 90 + (unsigned int) (side * 32 + i), 0.12f));
            if (side == 0) box(m, a, low, z0 - 0.004f, b, top - 0.014f, z0 + 0.012f, c);
            else if (side == 1) box(m, x1 - 0.012f, low, a, x1 + 0.004f, top - 0.014f, b, c);
            else if (side == 2) box(m, a, low, z1 - 0.012f, b, top - 0.014f, z1 + 0.004f, c);
            else box(m, x0 - 0.004f, low, a, x0 + 0.012f, top - 0.014f, b, c);
        }
    }
    mesh_set_detail(m, old);
}

/** Grey posts along the points (x, z), with ropes that hang between them if rope is set */
static void posts(mesh *m, const float (*pt)[2], int count, float y, float h, float below, int rope, unsigned int seed)
{
    for (int i = 0; i < count; i++) {
        float r = 0.023f, top = y + h * (0.93f + 0.14f * rnd(seed, i));
        color_t c = TIMBER(color_vary(GREY_POST, seed + (unsigned int) i, 0.07f));
        mesh_box(m, pt[i][0] - r, y - below, pt[i][1] - r, pt[i][0] + r, top, pt[i][1] + r, c, TIMBER(0xaab0b4));
        if (!rope || i + 1 == count) {
            continue;
        }
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 2; k++) {
            vec3 a = v3(pt[i][0], y + h * (0.8f - 0.36f * k), pt[i][1]), b = v3(pt[i + 1][0], a.y, pt[i + 1][1]), mid = v3_scale(v3_add(a, b), 0.5f);
            mid.y -= 0.035f;
            decor_beam(m, a, mid, 0.0075f, 0x7c5c38);
            decor_beam(m, mid, b, 0.0075f, 0x7c5c38);
        }
        mesh_set_detail(m, old);
    }
}

/** Net of ropes that hangs from (a) to (b) down to the height low, bulging along `out` */
static void net(mesh *m, vec3 a, vec3 b, float low, vec3 out)
{
    enum { ACROSS = 6, DOWN = 6 };
    const color_t c = 0xc0a07c;
    int old = mesh_set_detail(m, 1);
    vec3 p[DOWN + 1][ACROSS + 1];
    for (int j = 0; j <= DOWN; j++) {
        for (int i = 0; i <= ACROSS; i++) {
            float u = i / (float) ACROSS, v = j / (float) DOWN;
            p[j][i] = v3_add(v3_add(a, v3_scale(v3_sub(b, a), u)), v3_scale(out, sinf(3.1416f * u) * 0.03f + 0.04f * v));
            p[j][i].y += (low - p[j][i].y) * v - 0.03f * sinf(3.1416f * u) * (1 - v);
        }
    }
    for (int j = 0; j <= DOWN; j++) {
        for (int i = 0; i <= ACROSS; i++) {
            if (i < ACROSS) decor_beam(m, p[j][i], p[j][i + 1], 0.006f, c);
            if (j < DOWN) decor_beam(m, p[j][i], p[j + 1][i], 0.006f, color_scale(c, 0.9f));
        }
    }
    mesh_set_detail(m, old);
}

/** Red mooring bollard */
static void bollard(mesh *m, float x, float y, float z)
{
    const float r[] = { 0.036f, 0.028f, 0.03f, 0.055f, 0.05f }, h[] = { 0, 0.02f, 0.05f, 0.065f, 0.095f };
    shape_lathe(m, x, y, z, r, h, 5, 10, RED_WOOD, 0);
    disc(m, x, y + 0.0955f, z, 0.05f, 10, 0xb44a28);
}

/** Coil of yellow rope: lying flat, or hung up facing +z */
static void coil(mesh *m, float x, float y, float z, float r, int hung)
{
    enum { N = 14 };
    for (int k = 0; k < 2; k++) {
        vec3 p[N + 1];
        float w[N + 1], q = r * (1 - 0.2f * k);
        for (int i = 0; i <= N; i++) {
            float a = 2 * (float) M_PI * i / N;
            p[i] = hung ? v3(x + q * 0.62f * cosf(a), y + q * sinf(a), z + 0.012f * k) : v3(x + q * cosf(a), y + 0.014f + 0.02f * k, z + q * 0.85f * sinf(a));
            w[i] = 0.014f;
        }
        person_tube(m, p, w, N + 1, 5, color_vary(ROPE, (unsigned int) k + 3, 0.06f));
    }
}

/** Wooden chest with a frame of boards */
static void chest(mesh *m, float x, float z, float y, float s, float h, float yaw, unsigned int seed)
{
    int first = m->count;
    color_t c = TIMBER(color_vary(0x8c6430, seed, 0.09f)), frame = TIMBER(color_vary(0x6c4a22, seed + 1, 0.06f));
    box(m, -s, 0, -s, s, h, s, c);
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 4; k++) {
        float cx = k & 1 ? s : -s, cz = k & 2 ? s : -s, e = 0.13f * s;
        box(m, cx - e, 0, cz - e, cx + e, h + 0.002f, cz + e, frame);
    }
    for (int k = -1; k <= 1; k += 2) {
        box(m, -s, h - 0.18f * s, k * s - 0.1f * s, s, h + 0.004f, k * s + 0.1f * s, frame);
        box(m, k * s - 0.1f * s, h - 0.18f * s, -s, k * s + 0.1f * s, h + 0.004f, s, frame);
    }
    mesh_set_detail(m, old);
    settle(m, first, yaw, x, y, z);
}

/** Tiled roof that bends down to its eaves, ridge along z, over a building w by len round the origin */
static void bowed_roof(mesh *m, float w, float len, float y, float rise, float over, color_t gable, unsigned int seed)
{
    enum { N = 4 };
    const float hw = w / 2, hl = len / 2, f = hl + over, t = 0.022f, a = hw + over;
    const color_t tiles = TILED(color_vary(TILE, seed, 0.03f));
    vec3 p[N + 1];
    for (int i = 0; i <= N; i++) {
        float u = i / (float) N;
        p[i] = v3(a * (1 - u), y - 0.018f + (rise + 0.018f) * (1.35f * u - 0.35f * u * u), 0);
    }
    for (int k = -1; k <= 1; k += 2) {
        for (int i = 0; i < N; i++) {
            vec3 q = p[i], r = p[i + 1];
            mesh_quad_out(m, v3(k * q.x, q.y + t, -f), v3(k * q.x, q.y + t, f), v3(k * r.x, r.y + t, f), v3(k * r.x, r.y + t, -f), v3(0, y - 1, 0), tiles);
            mesh_quad_out(m, v3(k * q.x, q.y, -f), v3(k * q.x, q.y, f), v3(k * r.x, r.y, f), v3(k * r.x, r.y, -f), v3(0, y + 2, 0), 0x6c5038);
            for (int e = -1; e <= 1; e += 2) {
                mesh_quad_out(m, v3(k * q.x, q.y, e * f), v3(k * r.x, r.y, e * f), v3(k * r.x, r.y + t, e * f), v3(k * q.x, q.y + t, e * f), v3(0, y, 0), color_scale(TILE, 0.72f));
                mesh_quad_out(m, v3(k * q.x * hw / a, y - 0.02f, e * hl), v3(k * r.x * hw / a, y - 0.02f, e * hl), v3(k * r.x * hw / a, r.y + 0.004f, e * hl), v3(k * q.x * hw / a, q.y + 0.004f, e * hl),
                    v3(0, y, 0), gable);
            }
        }
        mesh_quad_out(m, v3(k * a, p[0].y, -f), v3(k * a, p[0].y, f), v3(k * a, p[0].y + t, f), v3(k * a, p[0].y + t, -f), v3(0, y, 0), color_scale(TILE, 0.72f));
    }
    decor_beam(m, v3(0, y + rise + t, -f), v3(0, y + rise + t, f), 0.017f, TILED(color_scale(TILE, 0.85f)));
}

/** Boards leaning on something, spread like a fan: from the foot (x, z) up by h along (dx, dz) */
static void leaning(mesh *m, float x, float y, float z, float dx, float dz, float h, int n, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < n; i++) {
        float s = 0.035f * (i - 0.5f * (n - 1)), px = dz != 0 ? s : 0, pz = dz != 0 ? 0 : s, lean = 0.05f * (rnd(seed, i) - 0.5f);
        decor_board(m, v3(x + px, y, z + pz), v3(x + px * 1.2f + dx + (dz != 0 ? lean : 0), y + h * (0.85f + 0.3f * rnd(seed + 1, i)), z + pz * 1.2f + dz + (dz != 0 ? 0 : lean)),
            0.026f, 0.01f, TIMBER(color_vary(0xe8cc98, seed + (unsigned int) i, 0.08f)));
    }
    mesh_set_detail(m, old);
}

/** Wooden stairs along z from (z0, y0) down to (z1, y1) between x0 and x1, open between the treads */
static void stairs(mesh *m, float x0, float x1, float z0, float y0, float z1, float y1, int n, unsigned int seed)
{
    for (int i = 0; i < n; i++) {
        float u = (i + 0.5f) / n, z = z0 + (z1 - z0) * u, y = y0 + (y1 - y0) * u, r = 0.42f * fabsf(z1 - z0) / n;
        box(m, x0, y - 0.022f, z - r, x1, y, z + r, TIMBER(color_vary(DECK_WOOD, seed + (unsigned int) i, 0.12f)));
    }
    for (int k = 0; k < 2; k++) {
        float x = k ? x1 : x0;
        decor_board(m, v3(x, y0 - 0.05f, z0), v3(x, y1 - 0.05f, z1), 0.02f, 0.05f, TIMBER(BEAM_WOOD));
    }
}

// ---------------------------------------------------------------------------------------------
// Wharf

void models_wharf(mesh *m, unsigned int seed)
{
    const float top = 0.45f, thick = 0.14f, sx = 0.42f, sz = 0.92f;
    bank(m, 2, 0.27f, 0.18f, seed);
    deck(m, sx, 0.09f, 1.94f, sz, top, thick, seed + 1);
    deck(m, 0.05f, sz, 1.94f, 1.93f, top, thick, seed + 2);
    static const float PIERS[][2] = { { 1.86f, 0.17f }, { 1.4f, 0.17f }, { 0.95f, 0.17f }, { 0.5f, 0.17f }, { 1.86f, 0.62f }, { 0.5f, 0.62f } };
    for (int i = 0; i < COUNT(PIERS); i++) {
        pier(m, PIERS[i][0], PIERS[i][1], top - thick, seed + 10 + 7u * (unsigned int) i);
    }
    // the landing stage in the corner and the stairs up from it
    deck(m, 0.06f, 0.08f, 0.38f, 0.5f, 0.1f, 0.13f, seed + 3);
    stairs(m, 0.09f, 0.36f, sz + 0.02f, top, 0.5f, 0.12f, 7, seed + 4);
    static const float LANDING[][2] = { { 0.07f, 0.5f }, { 0.07f, 0.72f }, { 0.07f, 0.95f } };
    posts(m, LANDING, COUNT(LANDING), 0.3f, 0.28f, 0.42f, 0, seed + 5);
    // the fishermen's houses, their fronts to the water
    for (int i = 0; i < 2; i++) {
        const float w = i ? 0.76f : 0.8f, len = i ? 0.55f : 0.48f, h = i ? 0.42f : 0.33f, hw = w / 2, hl = len / 2;
        int first = m->count;
        box(m, -hw - 0.04f, 0, -hl - 0.03f, hw + 0.04f, 0.022f, hl + 0.055f, ROCKY(0xb4b4ac));
        walls(m, w, len, 0.022f, h, WHITEWASH, 0, 0, seed + 20 + (unsigned int) i);
        if (i) {
            arched(m, 0, hw, hl, -0.17f, 0.03f, 0.19f, 0.085f, 0.006f, WINDOW);
            hood(m, 0, hw, hl, -0.17f, 0.19f, 0.095f, 0.03f, TIMBER(0xb88a54));
            on_wall(m, 0, hw, hl, 0.16f, 0.045f, 0.18f, 0.27f, 0.005f, WINDOW);
            arched(m, 1, hw, hl, -0.12f, 0.03f, 0.18f, 0.055f, 0.005f, DARK);
        } else {
            arched(m, 0, hw, hl, -0.31f, 0.03f, 0.16f, 0.065f, 0.006f, WINDOW);
            hood(m, 0, hw, hl, -0.31f, 0.16f, 0.072f, 0.026f, TIMBER(0xb88a54));
            on_wall(m, 0, hw, hl, 0.02f, 0.062f, 0.105f, 0.225f, 0.004f, PLASTERED(0xd0c8b0));
            on_wall(m, 0, hw, hl, 0.02f, 0.047f, 0.12f, 0.21f, 0.006f, WINDOW);
        }
        static const float BACK[][2] = { { 2, -0.18f }, { 2, 0.18f } };
        openings(m, hw, hl, BACK, 2, h - 0.17f, 0xd8d0b8);
        int turn = m->count;
        bowed_roof(m, len, w, h, i ? 0.16f : 0.14f, 0.035f, PLASTERED(WHITEWASH), seed + 23 + (unsigned int) i);
        settle(m, turn, EAST, 0, 0, 0);
        settle(m, first, 2 * EAST, i ? 1.42f : 0.53f, top, i ? 1.6f : 1.64f);
    }
    // grey posts with ropes round the open deck, nets at its corners
    static const float SIDE[][2] = { { 1.92f, 1.76f }, { 1.92f, 1.44f }, { 1.92f, 1.12f }, { 1.92f, 0.8f }, { 1.92f, 0.46f }, { 1.92f, 0.12f }, { 1.62f, 0.12f } };
    static const float INNER[][2] = { { 0.72f, 0.12f }, { 0.44f, 0.12f }, { 0.44f, 0.4f }, { 0.44f, 0.7f } };
    static const float BY_STAIRS[][2] = { { 0.44f, 1.0f }, { 0.26f, 1.02f }, { 0.08f, 1.06f } };
    posts(m, SIDE, COUNT(SIDE), top, 0.29f, 0.1f, 1, seed + 30);
    posts(m, INNER, COUNT(INNER), top, 0.29f, 0.1f, 1, seed + 40);
    posts(m, BY_STAIRS, COUNT(BY_STAIRS), top, 0.17f, 0.1f, 0, seed + 45);
    net(m, v3(1.62f, top + 0.24f, 0.09f), v3(1.94f, top + 0.24f, 0.09f), -0.1f, v3(0, 0, -1));
    net(m, v3(1.95f, top + 0.24f, 0.1f), v3(1.95f, top + 0.24f, 0.4f), -0.1f, v3(1, 0, 0));
    net(m, v3(0.44f, top + 0.24f, 0.09f), v3(0.72f, top + 0.24f, 0.09f), -0.1f, v3(0, 0, -1));
    bollard(m, 1.38f, top, 0.2f);
    bollard(m, 0.84f, top, 0.2f);
    // the catch and the gear
    coil(m, 1.15f, top, 0.86f, 0.115f, 0);
    int first = m->count;
    coil(m, 0, 0, 0.03f, 0.13f, 1);
    settle(m, first, -EAST, 0.06f, 0.42f, 1.06f);
    cask(m, 1.27f, top, 1.14f, 0.062f, 0.13f, seed + 50);
    chest(m, 1.1f, 1.13f, top, 0.06f, 0.14f, 0.1f, seed + 51);
    chest(m, 1.76f, 1.2f, top, 0.06f, 0.1f, 0.05f, seed + 52);
    chest(m, 1.76f, 1.05f, top, 0.06f, 0.1f, -0.08f, seed + 53);
    chest(m, 1.77f, 1.13f, top + 0.1f, 0.055f, 0.09f, 0.2f, seed + 54);
    planks(m, v3(1.5f, top + 0.02f, 1.02f), v3(1.5f, top + 0.045f, 1.3f), v3(0.04f, 0, 0), 5, 0.036f, 0xe4c898, seed + 55);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        // poles and oars in a heap
        float a = 0.35f + 0.16f * i, r = 0.16f, y = top + 0.012f + 0.008f * i;
        decor_beam(m, v3(1.62f - r * cosf(a), y, 0.62f - r * sinf(a)), v3(1.62f + r * cosf(a), y + 0.02f, 0.62f + r * sinf(a)), 0.008f, TIMBER(color_vary(0xe8d0a0, seed + 60 + (unsigned int) i, 0.06f)));
    }
    tub(m, 0.74f, top, 0.95f, 0.05f, 0.06f, 0.07f, 0.055f, 10, 0xa87e48, seed + 57);
    for (int i = 0; i < 7; i++) {
        mesh_blob(m, 0.74f + 0.035f * cosf(0.9f * i), top + 0.06f, 0.95f + 0.035f * sinf(0.9f * i), 0.024f, 0.01f, 0.01f, i & 1 ? 0xb8c4d0 : 0x98a8b8);
    }
    mesh_set_detail(m, old);
    leaning(m, 0.33f, top + 0.02f, 1.29f, 0.03f, 0.09f, 0.26f, 4, seed + 61);
}

// ---------------------------------------------------------------------------------------------
// Shipyard

#define SHIP_LENGTH 1.42f

static float hull_half(float t) { return 0.385f * powf(sinf((float) M_PI * (0.13f + 0.82f * t)), 0.45f); }
static float hull_keel(float t) { float u = t < 0.74f ? 0 : (t - 0.74f) / 0.26f, v = t > 0.1f ? 0 : (0.1f - t) / 0.1f; return 0.3f * u * u + 0.05f * v * v; }
static float hull_top(float t) { return 0.29f + 0.07f * t + 0.36f * powf(t, 5) + 0.06f * (1 - t) * (1 - t); }

/** Point of the hull: t from stern to stem, v from keel to gunwale, side -1 or 1 */
static vec3 hull(float t, float v, int side)
{
    float k = hull_keel(t), h = hull_top(t), w = hull_half(t) * powf(sinf((float) M_PI / 2 * (0.02f + 0.98f * v)), 0.7f);
    return v3(side * w, k + (h - k) * powf(v, 1.7f), SHIP_LENGTH * (t - 0.5f));
}

/** The frame of a ship in pale new timber, its keel at height 0 along z with the stem at +z */
static void ship_frame(mesh *m, unsigned int seed)
{
    enum { RIBS = 13, STEPS = 4 };
    const color_t pale = 0xf4e2a8;
    for (int i = 0; i < RIBS; i++) {
        float t = i / (float) (RIBS - 1) * 0.94f + 0.02f;
        color_t c = TIMBER(color_vary(pale, seed + (unsigned int) i, 0.05f));
        for (int side = -1; side <= 1; side += 2) {
            vec3 p = hull(t, 0, side);
            for (int k = 1; k <= STEPS; k++) {
                vec3 q = hull(t, k / (float) STEPS, side);
                decor_beam(m, p, q, 0.017f, c);
                p = q;
            }
            // the heads of the ribs stand up over the gunwale
            decor_beam(m, p, v3(p.x * 1.02f, p.y + 0.07f, p.z), 0.016f, TIMBER(0xfff6d0));
        }
        if (i > 1 && i < RIBS - 2) {
            // a cross beam from side to side
            vec3 a = hull(t, 0.72f, -1), b = hull(t, 0.72f, 1);
            decor_beam(m, a, b, 0.01f, TIMBER(color_vary(0xe4cc90, seed + 40 + (unsigned int) i, 0.05f)));
        }
    }
    static const float BANDS[] = { 0.3f, 0.55f, 0.78f, 0.98f };
    for (int j = 0; j < COUNT(BANDS); j++) {
        for (int side = -1; side <= 1; side += 2) {
            vec3 p = hull(0.02f, BANDS[j], side);
            for (int i = 1; i <= 10; i++) {
                vec3 q = hull(0.02f + 0.094f * i, BANDS[j], side);
                decor_beam(m, v3(p.x * 1.03f, p.y, p.z), v3(q.x * 1.03f, q.y, q.z), j == 3 ? 0.018f : 0.012f, TIMBER(color_scale(pale, j == 3 ? 1.0f : 0.92f)));
                p = q;
            }
            // to the stem and to the stern post
            decor_beam(m, p, v3(0, p.y + 0.05f, SHIP_LENGTH * 0.53f), 0.009f, TIMBER(pale));
            vec3 s = hull(0.02f, BANDS[j], side);
            decor_beam(m, s, v3(0, s.y, -SHIP_LENGTH * 0.52f), 0.009f, TIMBER(pale));
        }
    }
    const float l = SHIP_LENGTH;
    vec3 keel[] = { v3(0, 0.42f, -0.53f * l), v3(0, 0.2f, -0.525f * l), v3(0, 0.04f, -0.48f * l), v3(0, -0.01f, -0.4f * l), v3(0, -0.01f, 0.24f * l), v3(0, 0.06f, 0.36f * l), v3(0, 0.22f, 0.46f * l),
        v3(0, 0.45f, 0.535f * l), v3(0, 0.67f, 0.565f * l), v3(0, 0.8f, 0.585f * l), v3(0, 0.88f, 0.62f * l) };
    for (int i = 0; i + 1 < COUNT(keel); i++) {
        decor_beam(m, keel[i], keel[i + 1], i > 5 ? 0.03f : 0.022f, TIMBER(i & 1 ? pale : 0xfcecb8));
    }
}

/** The crane of the shipyard round the origin on its stone disc, its jib over +z */
static void drum_crane(mesh *m, unsigned int seed)
{
    const float r[] = { 0.36f, 0.35f, 0.33f }, h[] = { 0, 0.035f, 0.04f };
    shape_lathe(m, 0, 0, 0, r, h, 3, 18, ROCKY(0xe0c494), 0);
    disc(m, 0, 0.0405f, 0, 0.33f, 18, ROCKY(0xe8cc9c));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float a = 0.698f * i;
        decor_beam(m, v3(0.12f * cosf(a), 0.041f, 0.12f * sinf(a)), v3(0.33f * cosf(a), 0.041f, 0.33f * sinf(a)), 0.003f, 0xa88c60);
    }
    mesh_set_detail(m, old);
    const color_t dark = TIMBER(0x5c3420), mid = TIMBER(0x7a4a2c);
    // the trestle that carries the drum
    const float hub = 0.33f, w = 0.13f;
    for (int k = -1; k <= 1; k += 2) {
        for (int e = -1; e <= 1; e += 2) {
            decor_board(m, v3(k * (w + 0.02f), 0.03f, e * 0.13f - 0.06f), v3(k * w, hub + 0.03f, e * 0.02f - 0.06f), 0.045f, 0.035f, dark);
        }
        decor_board(m, v3(k * w, 0.12f, -0.16f), v3(k * w, 0.12f, 0.04f), 0.03f, 0.03f, mid);
    }
    decor_beam(m, v3(-w - 0.03f, hub, -0.06f), v3(w + 0.03f, hub, -0.06f), 0.018f, dark);
    for (int i = 0; i < 7; i++) {
        // the rope on the drum
        const float x = -0.1f + 0.0286f * i;
        vec3 p[4] = { v3(x, hub, -0.06f), v3(x + 0.007f, hub, -0.06f), v3(x + 0.021f, hub, -0.06f), v3(x + 0.0286f, hub, -0.06f) };
        const float w4[4] = { 0.066f, 0.077f, 0.077f, 0.066f };
        person_tube(m, p, w4, 4, 12, color_vary(ROPE, seed + (unsigned int) i, 0.09f));
    }
    for (int k = -1; k <= 1; k += 2) {
        vec3 p[2] = { v3(k * 0.1f, hub, -0.06f), v3(k * 0.116f, hub, -0.06f) };
        const float w2[2] = { 0.092f, 0.092f };
        person_tube(m, p, w2, 2, 12, mid);
    }
    // the jib with the ropes over it
    vec3 foot = v3(0, 0.07f, 0.04f), tip = v3(0, 0.88f, 0.76f);
    decor_board(m, foot, tip, 0.06f, 0.06f, mid);
    decor_board(m, v3(0, 0.1f, 0.12f), v3(0, 0.05f, -0.14f), 0.05f, 0.05f, dark);
    for (int k = -1; k <= 1; k += 2) {
        decor_beam(m, v3(k * 0.05f, hub + 0.07f, -0.05f), v3(k * 0.03f, tip.y + 0.03f, tip.z - 0.02f), 0.007f, ROPE);
        decor_beam(m, v3(k * 0.06f, hub - 0.04f, -0.12f), v3(k * 0.1f, 0.04f, -0.26f), 0.008f, ROPE);
        decor_beam(m, v3(k * 0.02f, hub - 0.05f, -0.12f), v3(k * 0.03f, 0.04f, -0.3f), 0.008f, ROPE);
        box(m, k * 0.036f - 0.008f, tip.y - 0.05f, tip.z - 0.04f, k * 0.036f + 0.008f, tip.y + 0.05f, tip.z + 0.05f, TIMBER(0x4c3020));
    }
    // the hanging block
    decor_beam(m, v3(0, tip.y, tip.z + 0.045f), v3(0, tip.y - 0.2f, tip.z + 0.045f), 0.006f, ROPE);
    box(m, -0.022f, tip.y - 0.3f, tip.z + 0.015f, 0.022f, tip.y - 0.18f, tip.z + 0.075f, dark);
}

void models_shipyard(mesh *m, int stem_to_water, unsigned int seed)
{
    const float top = 0.32f, slip = 0.6f;
    bank(m, 2, top - 0.03f, 0.18f, seed);
    // the yard: trodden earth, planks at its water side
    box(m, 0.1f, -0.1f, 0.62f, 1.86f, top - 0.012f, 1.88f, SANDY(0xb8a084));
    box(m, 0.05f, top - 0.1f, slip, 1.86f, top - 0.013f, 0.66f, TIMBER(BEAM_WOOD));
    static const float PATCHES[][4] = { { 1.1f, 1.72f, 0.26f, 0.1f }, { 1.6f, 1.76f, 0.2f, 0.07f }, { 0.3f, 1.75f, 0.16f, 0.09f } };
    for (int i = 0; i < 3; i++) {
        patch(m, PATCHES[i][0], top - 0.0105f + 0.0004f * i, PATCHES[i][1], PATCHES[i][2], PATCHES[i][3], 9, SANDY(i & 1 ? 0xa48c74 : 0xc8b498), seed + 3 + (unsigned int) i);
    }
    deck(m, 0.06f, slip, 1.0f, 1.42f, top + 0.004f, 0.07f, seed + 1);
    deck(m, 1.0f, slip, 1.9f, 1.3f, top + 0.002f, 0.07f, seed + 2);
    // the slipway down into the water: boards across broad runners
    {
        const float x0 = 0.32f, x1 = 1.76f, z0 = slip, z1 = 0.04f, y0 = top, y1 = -0.13f;
        int n = 13;
        for (int i = 0; i < n; i++) {
            float a = i / (float) n, b = (i + 0.93f) / n;
            for (int k = 0; k < 6; k++) {
                float xa = x0 + (x1 - x0) * k / 6 + 0.006f, xb = x0 + (x1 - x0) * (k + 1) / 6 - 0.006f, d = 0.008f * rnd(seed + 9 + (unsigned int) k, i);
                color_t c = TIMBER(color_vary(0xb48a4a, seed + 20 + (unsigned int) (i * 6 + k), 0.09f));
                mesh_quad_out(m, v3(xa, y0 + (y1 - y0) * a + d, z0 + (z1 - z0) * a), v3(xb, y0 + (y1 - y0) * a + d, z0 + (z1 - z0) * a),
                    v3(xb, y0 + (y1 - y0) * b + d, z0 + (z1 - z0) * b), v3(xa, y0 + (y1 - y0) * b + d, z0 + (z1 - z0) * b), v3(1, -3, 1), c);
            }
        }
        vec3 a = v3(x0, y0 - 0.012f, z0), b = v3(x1, y0 - 0.012f, z0), c = v3(x1, y1 - 0.012f, z1), d = v3(x0, y1 - 0.012f, z1);
        mesh_quad_out(m, a, b, c, d, v3(1, -3, 1), TIMBER(color_scale(BEAM_WOOD, 0.7f)));
        mesh_quad_out(m, a, b, c, d, v3(1, 3, 1), color_scale(BEAM_WOOD, 0.5f));
        for (int k = 0; k <= 3; k++) {
            float x = x0 + (x1 - x0) * k / 3;
            decor_board(m, v3(x, y0 - 0.05f, z0), v3(x, y1 - 0.05f, z1), 0.035f, 0.07f, TIMBER(BEAM_WOOD));
            box(m, x - 0.03f, -0.2f, 0.36f, x + 0.03f, 0.09f, 0.42f, TIMBER(0x4c3622));
        }
    }
    // the old stone wall round the land side
    static const float WALL[][2] = { { 1.87f, 1.36f }, { 1.87f, 1.89f }, { 0.09f, 1.89f }, { 0.09f, 1.44f } };
    stone_wall(m, WALL, COUNT(WALL), 0.07f, top - 0.25f, 0.32f, 0xb4b48c, seed + 5);
    static const float EAST_POSTS[][2] = { { 1.88f, 1.28f }, { 1.88f, 1.06f }, { 1.88f, 0.84f }, { 1.88f, 0.63f } };
    static const float WEST_POSTS[][2] = { { 0.08f, 1.4f }, { 0.08f, 1.14f }, { 0.08f, 0.88f }, { 0.08f, 0.62f } };
    posts(m, EAST_POSTS, COUNT(EAST_POSTS), top, 0.22f, 0.3f, 0, seed + 6);
    posts(m, WEST_POSTS, COUNT(WEST_POSTS), top, 0.22f, 0.3f, 1, seed + 7);
    stairs(m, 0.06f, 0.26f, slip, top, 0.16f, -0.06f, 7, seed + 8);
    static const float FOOT[][2] = { { 0.05f, 0.38f }, { 0.05f, 0.18f } };
    posts(m, FOOT, COUNT(FOOT), 0.05f, 0.25f, 0.25f, 1, seed + 11);
    int first = m->count;
    coil(m, 0, 0, 0.03f, 0.11f, 1);
    settle(m, first, -EAST, 0.07f, top + 0.02f, 0.62f);
    // the ship on its blocks
    const float cx = 1.4f, cz = 1.04f, keel = top + 0.055f;
    for (int i = 0; i < 5; i++) {
        float z = cz - 0.5f + 0.25f * i;
        box(m, cx - 0.1f, top, z - 0.03f, cx + 0.1f, keel - 0.025f, z + 0.03f, TIMBER(color_vary(0x6a4828, seed + 12 + (unsigned int) i, 0.1f)));
        for (int k = -1; k <= 1; k += 2) {
            decor_beam(m, v3(cx + k * 0.42f, top, z + 0.02f), v3(cx + k * 0.3f, keel + 0.14f, z), 0.011f, TIMBER(0x7a5630));
        }
    }
    first = m->count;
    ship_frame(m, seed + 13);
    settle(m, first, stem_to_water ? 2 * EAST : 0, cx, keel, cz);
    // the crane
    first = m->count;
    drum_crane(m, seed + 14);
    settle(m, first, 2 * EAST - 0.32f, 0.53f, top + 0.002f, 1.52f);
    // a trestle with boards beside the ship, a barrel of pitch
    for (int e = 0; e < 2; e++) {
        float z = e ? 1.12f : 0.68f;
        for (int k = -1; k <= 1; k += 2) {
            decor_beam(m, v3(0.92f + k * 0.07f, top, z), v3(0.92f + k * 0.03f, top + 0.27f, z), 0.013f, TIMBER(0x6e4c26));
        }
        decor_beam(m, v3(0.87f, top + 0.1f, z), v3(0.97f, top + 0.1f, z), 0.01f, TIMBER(0x6e4c26));
    }
    planks(m, v3(0.92f, top + 0.275f, 0.6f), v3(0.92f, top + 0.275f, 1.2f), v3(0.037f, 0, 0), 4, 0.034f, 0x9a7038, seed + 15);
    const float br[] = { 0.055f, 0.062f, 0.055f }, bh[] = { 0, 0.07f, 0.15f };
    shape_lathe(m, 0.98f, top - 0.01f, 1.7f, br, bh, 3, 12, 0xd8b0a0, 0);
    disc(m, 0.98f, top + 0.1405f, 1.7f, 0.055f, 12, 0xb84a28);
}

// ---------------------------------------------------------------------------------------------
// Dock

#define DOCK_TOP 0.46f

void models_dock(mesh *m, unsigned int seed)
{
    const float top = DOCK_TOP, thick = 0.14f, sx = 0.44f, sz = 1.5f, front = 0.5f;
    bank(m, 3, 0.3f, 0.32f, seed);
    deck(m, sx, front, 2.9f, sz, top, thick, seed + 1);
    deck(m, 0.12f, sz, 1.8f, 2.3f, top, thick, seed + 2);
    static const float PIERS[][2] = { { 0.54f, 0.58f }, { 1.06f, 0.58f }, { 1.62f, 0.58f }, { 2.2f, 0.58f }, { 2.8f, 0.58f }, { 0.54f, 1.0f }, { 2.8f, 1.0f } };
    for (int i = 0; i < COUNT(PIERS); i++) {
        pier(m, PIERS[i][0], PIERS[i][1], top - thick, seed + 10 + 7u * (unsigned int) i);
    }
    deck(m, 0.08f, 0.5f, 0.4f, 1.05f, 0.13f, 0.14f, seed + 3);
    stairs(m, 0.11f, 0.38f, sz + 0.02f, top, 1.05f, 0.15f, 7, seed + 4);
    static const float LANDING[][2] = { { 0.09f, 1.05f }, { 0.09f, 1.28f }, { 0.09f, 1.5f } };
    posts(m, LANDING, COUNT(LANDING), 0.32f, 0.28f, 0.4f, 0, seed + 5);

    // the long store with its gallery to the quay
    const color_t white = WHITEWASH;
    {
        const float x0 = 0.3f, x1 = 1.5f, z0 = 2.14f, z1 = 2.66f, eave = 0.92f, w = x1 - x0, len = z1 - z0, hw = w / 2, hl = len / 2, up = eave - top;
        int first = m->count;
        walls(m, w, len, -0.34f, up, white, 0, 0, seed + 20);
        // front (to the water): three arches, a ledge, a row of short columns with dark between
        for (int i = 0; i < 3; i++) {
            float s = -0.38f + 0.38f * i;
            arched(m, 0, hw, hl, s, 0.004f, 0.13f, 0.135f, 0.004f, i == 1 ? WINDOW : DARK);
        }
        for (int i = 0; i < 4; i++) {
            float s = -0.57f + 0.38f * i;
            box(m, s - 0.045f, 0, hl, s + 0.045f, 0.12f, hl + 0.03f, PLASTERED(0xfffcf0));
            box(m, s - 0.055f, 0.12f, hl, s + 0.055f, 0.14f, hl + 0.04f, PLASTERED(0xfffcf0));
        }
        box(m, -hw - 0.02f, 0.285f, hl, hw + 0.02f, 0.325f, hl + 0.06f, PLASTERED(0xffffff));
        on_wall(m, 0, hw, hl, 0, hw - 0.03f, 0.335f, up - 0.015f, 0.003f, WINDOW);
        for (int i = 0; i < 11; i++) {
            float s = -0.55f + 0.11f * i;
            box(m, s - 0.016f, 0.325f, hl + 0.004f, s + 0.016f, up, hl + 0.034f, PLASTERED(0xffffff));
        }
        static const float SMALL[][2] = { { 1, 0 }, { 3, 0 } };
        openings(m, hw, hl, SMALL, 1, 0.2f, 0xd8d0b8);
        int turn = m->count;
        bowed_roof(m, len + 0.05f, w, up, 0.15f, 0.04f, PLASTERED(white), seed + 21);
        settle(m, turn, EAST, 0, 0, 0.01f);
        settle(m, first, 2 * EAST, (x0 + x1) / 2, top, (z0 + z1) / 2);
        // the link to the warehouse: a lower roof, a small arch with a tiled hood
        box(m, x1, 0.1f, 2.24f, 1.82f, 0.78f, 2.6f, PLASTERED(0xf0ead8));
        first = m->count;
        arched(m, 0, 0.16f, 0.18f, 0, 0.004f, 0.15f, 0.075f, 0.004f, WINDOW);
        settle(m, first, 2 * EAST, 1.66f, top, 2.42f);
        first = m->count;
        pent(m, -0.17f, 0.17f, 0, 0.2f, 0.42f, 0.33f, 0xd8764a);
        settle(m, first, 2 * EAST, 1.66f, top, 2.4f);
        first = m->count;
        pent(m, -0.17f, 0.17f, 0, 0.27f, 0.42f, 0.32f, TILE);
        settle(m, first, 0, 1.66f, top, 2.38f);
    }
    // the warehouse, open to the quay under a broad arch
    {
        const float x0 = 1.8f, x1 = 2.74f, z0 = 1.28f, z1 = 2.68f, eave = 1.0f, up = eave - top, hw = (x1 - x0) / 2, hl = (z1 - z0) / 2, rise = 0.23f, t = 0.05f;
        const color_t wall = PLASTERED(white), warm = PLASTERED(0xe8e0c8);
        int start = m->count, first = start;
        walls(m, 2 * hw, 2 * hl - 0.7f, -0.4f, up, white, 0, 0, seed + 30);
        settle(m, first, 0, 0, 0, -0.35f);
        // the front half is a hall with thin walls
        box(m, -hw, -0.3f, hl - 0.72f, -hw + t, up, hl, wall);
        box(m, hw - t, -0.3f, hl - 0.72f, hw, up, hl, wall);
        mesh_flat(m, -hw + t, hl - 0.71f, hw - t, hl, 0.003f, TIMBER(0x6e4e28));
        box(m, -hw + t, 0, hl - 0.71f, hw - t, up, hl - 0.698f, PLASTERED(0x8a7860));
        enum { N = 10 };
        for (int i = 0; i < N; i++) {
            float a = (float) M_PI * i / N, b = (float) M_PI * (i + 1) / N, r = hw - t;
            vec3 p = v3(-cosf(a) * r, 0.26f + 0.21f * sinf(a), hl), q = v3(-cosf(b) * r, 0.26f + 0.21f * sinf(b), hl);
            for (int e = 0; e < 2; e++) {
                float z = e ? hl : hl - 0.04f;
                mesh_quad_out(m, v3(p.x, p.y, z), v3(q.x, q.y, z), v3(q.x, up + 0.002f, z), v3(p.x, up + 0.002f, z), v3(0, 0.3f, e ? 0 : 9), e ? wall : warm);
            }
            mesh_quad_out(m, v3(p.x, p.y, hl), v3(q.x, q.y, hl), v3(q.x, q.y, hl - 0.04f), v3(p.x, p.y, hl - 0.04f), v3(0, 3, hl), warm);
            decor_beam(m, v3(p.x, p.y, hl + 0.004f), v3(q.x, q.y, hl + 0.004f), 0.011f, PLASTERED(0xfffcf0));
        }
        for (int k = -1; k <= 1; k += 2) {
            box(m, k * (hw - 0.025f) - 0.035f, 0, hl - 0.05f, k * (hw - 0.025f) + 0.035f, 0.27f, hl + 0.012f, PLASTERED(0xfffcf0));
            box(m, k * (hw + 0.008f) - 0.012f, up - 0.07f, -hl, k * (hw + 0.008f) + 0.012f, up - 0.035f, hl, PLASTERED(0xfffaf0));
        }
        static const float SIDES[][2] = { { 1, -0.35f }, { 1, -0.05f }, { 3, -0.45f } };
        openings(m, hw, hl, SIDES, COUNT(SIDES), 0.26f, 0xd8d0b8);
        boarded(m, 2, hw, hl, 0, -0.2f, 0.09f, 0.3f, 0x6a4828, PLASTERED(0xfffaf0));
        bowed_roof(m, 2 * hw, 2 * hl, up, rise, 0.05f, wall, seed + 31);
        // the loft on the roof with a smoke hole
        const float lx = 0.32f, lz = 0.25f, ly = up + 0.27f;
        first = m->count;
        box(m, -lx, up, -lz, lx, ly, lz, wall);
        shape_roof(m, -lx, -lz, lx, lz, ly, 0.13f, SHAPE_ROOF_HIP, 0.04f, TILED(color_vary(TILE, seed + 32, 0.03f)), wall);
        box(m, -0.055f, ly + 0.09f, -0.055f, 0.055f, ly + 0.128f, 0.055f, TILED(color_scale(TILE, 0.8f)));
        mesh_flat(m, -0.045f, -0.045f, 0.045f, 0.045f, ly + 0.129f, DARK);
        settle(m, first, 0, 0.08f, 0, -0.2f);
        // what is stored in the hall
        cask(m, 0.18f, 0.003f, hl - 0.26f, 0.09f, 0.2f, seed + 33);
        chest(m, -0.26f, hl - 0.2f, 0.003f, 0.08f, 0.13f, 0.1f, seed + 34);
        chest(m, -0.1f, hl - 0.36f, 0.003f, 0.08f, 0.13f, -0.1f, seed + 35);
        chest(m, -0.2f, hl - 0.3f, 0.133f, 0.07f, 0.11f, 0.25f, seed + 36);
        settle(m, start, 2 * EAST, (x0 + x1) / 2, top, (z0 + z1) / 2);
    }
    // posts, ropes, nets and bollards along the quay
    static const float EAST_END[][2] = { { 2.87f, 1.16f }, { 2.87f, 0.84f }, { 2.87f, 0.54f }, { 2.56f, 0.54f } };
    static const float WEST_END[][2] = { { 0.86f, 0.54f }, { 0.47f, 0.54f }, { 0.47f, 0.85f }, { 0.47f, 1.18f } };
    static const float BY_STAIRS[][2] = { { 0.46f, 1.56f }, { 0.3f, 1.57f }, { 0.14f, 1.58f } };
    posts(m, EAST_END, COUNT(EAST_END), top, 0.29f, 0.1f, 1, seed + 40);
    posts(m, WEST_END, COUNT(WEST_END), top, 0.29f, 0.1f, 1, seed + 44);
    posts(m, BY_STAIRS, COUNT(BY_STAIRS), top, 0.17f, 0.1f, 0, seed + 48);
    net(m, v3(2.5f, top + 0.2f, 0.5f), v3(2.9f, top + 0.2f, 0.5f), -0.1f, v3(0, 0, -1));
    net(m, v3(2.91f, top + 0.24f, 0.5f), v3(2.91f, top + 0.24f, 0.86f), -0.1f, v3(1, 0, 0));
    net(m, v3(0.44f, top + 0.24f, 0.5f), v3(0.86f, top + 0.24f, 0.5f), -0.1f, v3(0, 0, -1));
    bollard(m, 1.1f, top, 0.58f);
    bollard(m, 2.05f, top, 0.58f);
    int first = m->count;
    coil(m, 0, 0, 0.03f, 0.14f, 1);
    settle(m, first, -EAST, 0.11f, 0.44f, 1.58f);
    // goods in the corner of the two stores
    chest(m, 1.56f, 1.62f, top, 0.085f, 0.13f, 0.1f, seed + 50);
    chest(m, 1.38f, 1.6f, top, 0.075f, 0.12f, -0.15f, seed + 51);
    chest(m, 1.6f, 1.8f, top, 0.075f, 0.12f, 0.3f, seed + 52);
    chest(m, 1.5f, 1.64f, top + 0.13f, 0.075f, 0.12f, 0.35f, seed + 53);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        pot(m, 0.62f + 0.1f * (i % 3), top, 1.72f + 0.1f * (i / 3), 0.13f, 0.035f, 1, color_vary(0xb8683c, seed + 54 + (unsigned int) i, 0.1f), 0);
    }
    for (int i = 0; i < 3; i++) {
        shape_sack(m, 1.0f + 0.11f * i, 1.72f + 0.03f * (i & 1), top, 0.09f, color_vary(0xdcc48c, seed + 60 + (unsigned int) i, 0.06f));
    }
    mesh_set_detail(m, old);
    // bushes at the end of the long store
    static const float BUSHES[][3] = { { 0.17f, 2.2f, 0.12f }, { 0.12f, 2.36f, 0.1f }, { 0.2f, 2.5f, 0.09f }, { 0.13f, 2.05f, 0.08f } };
    for (int i = 0; i < COUNT(BUSHES); i++) {
        shrub(m, BUSHES[i][0], 0.12f, BUSHES[i][1], BUSHES[i][2], 0, seed + 65 + (unsigned int) i);
        leaves(m, BUSHES[i][0], 0.12f + BUSHES[i][2] * 1.5f, BUSHES[i][1], BUSHES[i][2] * 0.9f, BUSHES[i][2], 30, seed + 70 + (unsigned int) i);
    }
}

/**
 * The crane on the quay: two wheels men walk in, a heavy jib over +z. turn: of its wheels; lift: how far the jib is
 * raised (0 to 1); load: height of the chest on its rope
 */
static void tread_crane(mesh *m, float turn, float lift, float load)
{
    const color_t brown = TIMBER(0x82502e), dark = TIMBER(0x5a3822);
    const float r = 0.235f, angle = 0.62f + 0.2f * lift, reach = 0.98f, hub = r + 0.03f;
    for (int k = -1; k <= 1; k += 2) {
        models_treadwheel(m, v3(k * 0.15f, hub, -0.1f), r, 0.13f, turn, TIMBER(0x7a4e30));
        decor_board(m, v3(k * 0.245f, 0, -0.3f), v3(k * 0.235f, hub + 0.04f, -0.1f), 0.03f, 0.03f, dark);
        decor_board(m, v3(k * 0.245f, 0, 0.1f), v3(k * 0.235f, hub + 0.04f, -0.1f), 0.03f, 0.03f, dark);
        decor_board(m, v3(k * 0.08f, 0, 0.16f), v3(k * 0.05f, 0.2f, 0.06f), 0.035f, 0.035f, dark);
        box(m, k * 0.245f - 0.02f, 0, -0.34f, k * 0.245f + 0.02f, 0.03f, 0.2f, dark);
    }
    decor_beam(m, v3(-0.26f, hub, -0.1f), v3(0.26f, hub, -0.1f), 0.018f, dark);
    box(m, -0.26f, 0, 0.13f, 0.26f, 0.035f, 0.18f, dark);
    vec3 foot = v3(0, 0.17f, 0.04f), tip = v3(0, foot.y + reach * sinf(angle), foot.z + reach * cosf(angle));
    decor_board(m, foot, tip, 0.075f, 0.075f, brown);
    decor_board(m, v3_add(foot, v3_scale(v3_sub(tip, foot), 0.12f)), v3_add(foot, v3_scale(v3_sub(tip, foot), 0.42f)), 0.095f, 0.095f, dark);
    for (int k = -1; k <= 1; k += 2) {
        decor_beam(m, v3(k * 0.07f, hub + r * 0.3f, -0.05f), v3(k * 0.03f, tip.y + 0.045f, tip.z - 0.02f), 0.007f, 0xd8c094);
    }
    mesh_blob(m, 0, tip.y - 0.015f, tip.z + 0.02f, 0.045f, 0.045f, 0.045f, 0xf4ead0);
    decor_beam(m, v3(0, tip.y, tip.z + 0.05f), v3(0, load + 0.19f, tip.z + 0.05f), 0.007f, 0xd8c094);
    for (int i = 0; i < 4; i++) {
        decor_beam(m, v3(0, load + 0.19f, tip.z + 0.05f), v3(i & 1 ? 0.06f : -0.06f, load + 0.125f, tip.z + (i & 2 ? 0.11f : -0.01f)), 0.005f, 0xd8c094);
    }
    chest(m, 0, tip.z + 0.05f, load, 0.068f, 0.125f, 0.2f, 7u);
}

void models_dock_moving(mesh *m, int state, float t)
{
    const float up = state & MODEL_WORKING ? models_swing(t) : 0.35f;
    int first = m->count;
    tread_crane(m, up * 5.0f, up, 0.03f + 0.36f * up);
    settle(m, first, -EAST + 0.06f, 2.5f, DOCK_TOP, 0.9f);
    // dockers without work sit on the quay
    static const float X[3] = { 1.25f, 1.55f, 1.7f }, Z[3] = { 1.28f, 1.36f, 1.12f }, H[3] = { 1.1f, -2.6f, -1.2f };
    for (int i = 0; i < (state >> 1) && i < 3; i++) {
        person_idler(m, X[i], DOCK_TOP, Z[i], 0.42f, H[i], 0xf4f0e8);
    }
}
