// The insulae: tall plastered houses crowded together, one model for each of the game's pictures
//
// Small and medium insulae have two pictures on one tile and one of four houses together on a merged 2x2 house; large
// and grand insulae have two pictures of 2x2 each. What they share: ochre plaster with stains, red string courses that
// rise over the windows, small blue windows with white sills, red arches, roofs that slope inwards to an opening.

#include "models_dwellings.h"

#define WALL 0xfff0a4
#define BRICK_RED 0xb04c3c
#define PINK 0xe09088
#define SLAB 0xe4e2bc
#define TILE 0xc85f36

// ---------------------------------------------------------------------------------------------
// Parts, round the origin

void hood(mesh *m, int face, float hw, float hl, float s, float y, float r, float w, color_t c)
{
    static const int LOOKS[4] = { FACE_SOUTH, FACE_EAST, FACE_NORTH, FACE_WEST };
    float x = face == 0 || face == 2 ? s : face == 1 ? hw : -hw, z = face == 1 || face == 3 ? s : face == 0 ? hl : -hl;
    decor_arch_frame(m, x, z, LOOKS[face], 0, y, y, r, w, 0.014f, c);
}

/** Arched opening: a rectangle and a half round top */
void arched(mesh *m, int face, float hw, float hl, float s, float y0, float spring, float r, float d, color_t c)
{
    on_wall(m, face, hw, hl, s, r, y0, spring, d, c);
    for (int i = 0; i < 4; i++) {
        float a0 = (float) M_PI * i / 8, a1 = (float) M_PI * (i + 1) / 8;
        on_wall(m, face, hw, hl, s, r * (cosf(a0) + cosf(a1)) / 2, spring + r * sinf(a0), spring + r * sinf(a1), d, c);
    }
}

/**
 * Windows and doors by kind: w = window with a red lintel, n = without one, a = tall window under a red arch, r = window
 * under a red hood, d = plank door, g = wide grey door, D = arched door under a red arch, o = dark archway,
 * s = shop open to the street; of the villas: v = small window in a white frame, V = arched door in a red frame,
 * p = light plank door
 */
void put(mesh *m, float hw, float hl, const feature *f)
{
    int face = f->face, old;
    float s = f->s, y = f->y;
    const color_t sill = 0xfaf6ea, red = color_vary(BRICK_RED, (unsigned int) (s * 900) + (unsigned int) (y * 700), 0.05f);
    switch (f->kind) {
        case 'w': case 'n': case 'r':
            on_wall(m, face, hw, hl, s, 0.027f, y, y + 0.09f, 0.006f, WINDOW_GLASS);
            old = mesh_set_detail(m, 1);
            on_wall(m, face, hw, hl, s, 0.036f, y - 0.004f, y + 0.098f, 0.004f, 0xa8905c);
            on_wall(m, face, hw, hl, s - 0.014f, 0.0135f, y, y + 0.09f, 0.0075f, 0x26343c);
            on_wall(m, face, hw, hl, s, 0.044f, y - 0.03f, y - 0.002f, 0.018f, sill);
            if (f->kind == 'w') {
                on_wall(m, face, hw, hl, s, 0.045f, y + 0.096f, y + 0.12f, 0.013f, red);
            } else if (f->kind == 'r') {
                hood(m, face, hw, hl, s, y + 0.085f, 0.04f, 0.026f, red);
            }
            mesh_set_detail(m, old);
            break;
        case 'a':
            arched(m, face, hw, hl, s, y, y + 0.105f, 0.03f, 0.006f, WINDOW_GLASS);
            old = mesh_set_detail(m, 1);
            arched(m, face, hw, hl, s, y - 0.004f, y + 0.105f, 0.04f, 0.004f, 0xb09a62);
            on_wall(m, face, hw, hl, s, 0.003f, y, y + 0.13f, 0.0075f, 0x26343c);
            on_wall(m, face, hw, hl, s, 0.046f, y - 0.024f, y - 0.002f, 0.018f, sill);
            hood(m, face, hw, hl, s, y + 0.13f, 0.056f, 0.026f, red);
            mesh_set_detail(m, old);
            break;
        case 'd':
            on_wall(m, face, hw, hl, s, 0.045f, y, y + 0.2f, 0.006f, PATTERN_COLOR(PATTERN_WOOD, 0x54423a));
            old = mesh_set_detail(m, 1);
            on_wall(m, face, hw, hl, s, 0.056f, y, y + 0.212f, 0.004f, 0x9a8456);
            on_wall(m, face, hw, hl, s, 0.003f, y, y + 0.195f, 0.008f, DARK);
            on_wall(m, face, hw, hl, s, 0.064f, y + 0.206f, y + 0.228f, 0.014f, 0xd8c078);
            on_wall(m, face, hw, hl, s, 0.062f, y, y + 0.018f, 0.03f, ROCKY(SLAB));
            mesh_set_detail(m, old);
            break;
        case 'g':
            on_wall(m, face, hw, hl, s, 0.082f, y, y + 0.23f, 0.006f, PATTERN_COLOR(PATTERN_WOOD, 0xa89c98));
            old = mesh_set_detail(m, 1);
            on_wall(m, face, hw, hl, s, 0.096f, y, y + 0.246f, 0.004f, 0xb8a064);
            for (int i = -1; i <= 1; i++) {
                on_wall(m, face, hw, hl, s + 0.04f * i, 0.0025f, y, y + 0.226f, 0.008f, 0x5c504c);
            }
            for (int i = 0; i < 2; i++) {
                on_wall(m, face, hw, hl, s, 0.08f, y + 0.06f + 0.1f * i, y + 0.07f + 0.1f * i, 0.009f, 0x7c706c);
            }
            mesh_set_detail(m, old);
            break;
        case 'D':
            arched(m, face, hw, hl, s, y, y + 0.17f, 0.046f, 0.006f, PATTERN_COLOR(PATTERN_WOOD, 0x6c6466));
            old = mesh_set_detail(m, 1);
            arched(m, face, hw, hl, s, y, y + 0.17f, 0.058f, 0.004f, 0xc4ac6c);
            on_wall(m, face, hw, hl, s, 0.003f, y, y + 0.2f, 0.008f, DARK);
            on_wall(m, face, hw, hl, s, 0.066f, y, y + 0.018f, 0.03f, ROCKY(SLAB));
            hood(m, face, hw, hl, s, y + 0.215f, 0.092f, 0.036f, red);
            mesh_set_detail(m, old);
            break;
        case 'o':
            arched(m, face, hw, hl, s, y, y + 0.17f, 0.062f, 0.006f, DARK);
            old = mesh_set_detail(m, 1);
            hood(m, face, hw, hl, s, y + 0.17f, 0.07f, 0.022f, 0xc4622c);
            mesh_set_detail(m, old);
            break;
        case 'v':
            on_wall(m, face, hw, hl, s, 0.026f, y, y + 0.075f, 0.006f, WINDOW_GLASS);
            old = mesh_set_detail(m, 1);
            on_wall(m, face, hw, hl, s, 0.037f, y - 0.012f, y + 0.087f, 0.004f, sill);
            on_wall(m, face, hw, hl, s - 0.013f, 0.013f, y, y + 0.075f, 0.0075f, 0x26343c);
            mesh_set_detail(m, old);
            break;
        case 'V':
            arched(m, face, hw, hl, s, y, y + 0.13f, 0.05f, 0.006f, WINDOW);
            old = mesh_set_detail(m, 1);
            hood(m, face, hw, hl, s, y + 0.13f, 0.06f, 0.03f, 0xb84838);
            on_wall(m, face, hw, hl, s - 0.063f, 0.013f, y, y + 0.13f, 0.012f, 0xb84838);
            on_wall(m, face, hw, hl, s + 0.063f, 0.013f, y, y + 0.13f, 0.012f, 0xb84838);
            mesh_set_detail(m, old);
            break;
        case 'p':
            on_wall(m, face, hw, hl, s, 0.045f, y, y + 0.17f, 0.006f, PATTERN_COLOR(PATTERN_WOOD, 0xc4806c));
            old = mesh_set_detail(m, 1);
            on_wall(m, face, hw, hl, s, 0.058f, y, y + 0.185f, 0.004f, 0x8c4438);
            on_wall(m, face, hw, hl, s, 0.003f, y, y + 0.165f, 0.008f, 0x7c4840);
            mesh_set_detail(m, old);
            break;
        default:
            on_wall(m, face, hw, hl, s, 0.1f, y, y + 0.27f, 0.006f, WINDOW);
            old = mesh_set_detail(m, 1);
            on_wall(m, face, hw, hl, s, 0.12f, y + 0.27f, y + 0.292f, 0.016f, red);
            on_wall(m, face, hw, hl, s + 0.03f, 0.055f, y, y + 0.08f, 0.012f, PATTERN_COLOR(PATTERN_WOOD, 0xc09a58));
            on_wall(m, face, hw, hl, s + 0.05f, 0.03f, y + 0.08f, y + 0.13f, 0.012f, PATTERN_COLOR(PATTERN_CLOTH, 0xe0cc98));
            mesh_set_detail(m, old);
            break;
    }
}

void stains(mesh *m, int face, float hw, float hl, float y0, float y1, color_t wall, unsigned int seed)
{
    // brighter and darker than the wall; ochre plaster has the stronger ones
    static const float SHADE[4][3] = { { 0.8f, 0.75f, 0.63f }, { 1.0f, 1.0f, 1.18f }, { 0.67f, 0.61f, 0.51f }, { 0.89f, 0.85f, 0.8f } };
    int old = mesh_set_detail(m, 1);
    float half = face & 1 ? hl : hw, h = y1 - y0, strong = (wall & 0xff) < 0xc0 ? 1 : 0.45f;
    int n = 3 + (int) (half * h * 16);
    for (int i = 0; i < n; i++) {
        // damp that rises from the foot, streaks below the eaves, plaster come off in between
        int q = face * 40 + i, where = i % 3;
        float hs = half * (0.06f + 0.13f * rnd(seed + 1, q)), s = (half - hs) * (2 * rnd(seed + 2, q) - 1), tall = fminf(h * 0.4f, 0.03f + 0.09f * rnd(seed + 4, q));
        float at = where == 0 ? y0 : where == 1 ? y1 - tall - 0.01f : y0 + (h - tall) * rnd(seed + 3, q);
        color_t c = 0;
        for (int k = 0; k < 3; k++) {
            float v = (float) (wall >> (16 - 8 * k) & 0xff), to = v * SHADE[(q + i / 3) & 3][k];
            c = c << 8 | (color_t) fminf(255, v + (to - v) * strong);
        }
        on_wall(m, face, hw, hl, s, where == 1 ? hs * 0.35f : hs, at, at + tall, 0.0012f + 0.0002f * (i & 7), PLASTERED(c));
    }
    mesh_set_detail(m, old);
}

/** Walls w by len from y0 to y1, open at the top, stained and patched, with what is on them */
void walls(mesh *m, float w, float len, float y0, float y1, color_t color, const feature *f, int count, unsigned int seed)
{
    float hw = w / 2, hl = len / 2;
    color_t wall = PLASTERED(color_vary(color, seed, 0.03f));
    for (int face = 0; face < 4; face++) {
        on_wall(m, face, hw, hl, 0, face & 1 ? hl : hw, y0, y1, 0, wall);
    }
    for (int face = 0; face < 4; face++) {
        stains(m, face, hw, hl, y0, y1, color, seed);
    }
    for (int i = 0; i < count; i++) {
        put(m, hw, hl, &f[i]);
    }
}

static vec3 corner(float x, float y, float z, int i)
{
    return v3(i == 1 || i == 2 ? x : -x, y, i >= 2 ? z : -z);
}

/** Four slopes from the rectangle (hx, hz) at y0 to (ix, iz) at y1, moved by (dx, dz) at the inner end */
void slopes(mesh *m, float hx, float hz, float y0, float ix, float iz, float y1, float dx, float dz, vec3 in, color_t c)
{
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        vec3 a = corner(hx, y0, hz, i), b = corner(hx, y0, hz, j), d = corner(ix, y1, iz, i), e = corner(ix, y1, iz, j);
        d.x += dx; e.x += dx; d.z += dz; e.z += dz;
        mesh_quad_out(m, a, b, e, d, in, c);
    }
}

/** String course round the walls at y */
void band(mesh *m, float w, float len, float y, float h, float d, color_t c)
{
    float hw = w / 2, hl = len / 2;
    slopes(m, hw + d, hl + d, y, hw + d, hl + d, y + h, 0, 0, v3(0, y + h / 2, 0), PLASTERED(color_scale(c, 0.95f)));
    slopes(m, hw + d, hl + d, y + h, hw, hl, y + h, 0, 0, v3(0, y - 1, 0), PLASTERED(c));
    slopes(m, hw + d, hl + d, y, hw, hl, y, 0, 0, v3(0, y + 1, 0), PLASTERED(color_scale(c, 0.6f)));
}

/** String course on one face that rises over the middle, s0 to s1 */
void arched_band(mesh *m, int face, float w, float len, float y, float rise, float width, color_t c)
{
    static const int LOOKS[4] = { FACE_SOUTH, FACE_EAST, FACE_NORTH, FACE_WEST };
    float hw = w / 2, hl = len / 2, half = face & 1 ? hl : hw, pt[9][2];
    for (int i = 0; i < 9; i++) {
        float t = -1 + i / 4.0f, b = fabsf(t) < 0.62f ? cosf(t / 0.62f * (float) M_PI / 2) : 0;
        pt[i][0] = t * half;
        pt[i][1] = y + rise * b;
    }
    int old = mesh_set_detail(m, 1);
    decor_ribbon(m, face & 1 ? (face == 1 ? hw : -hw) : 0, face & 1 ? 0 : (face == 0 ? hl : -hl), LOOKS[face], (const float (*)[2]) pt, 9, width, 0.012f, c);
    mesh_set_detail(m, old);
}

static void tiles(mesh *m, float w, float len, float y, float rise, shape_roof_type type, float over, color_t c, unsigned int seed)
{
    shape_roof(m, -w / 2, -len / 2, w / 2, len / 2, y, rise, type, over, TILED(color_vary(c, seed, 0.03f)), PLASTERED(color_vary(WALL, seed, 0.03f)));
}

/**
 * Roof that slopes inwards to an opening over the court, behind a rim of plaster: w by len at y, the opening `hole` as wide
 * and long as the roof, moved back by `back`
 */
void inward_roof(mesh *m, float w, float len, float y, float depth, float hole_w, float hole_len, float back, unsigned int seed)
{
    float hw = w / 2, hl = len / 2, rim = 0.03f;
    color_t plaster = PLASTERED(color_vary(0xfcf0b8, seed, 0.02f)), tile = TILED(color_vary(TILE, seed + 1, 0.04f));
    // the rim, and the slopes seen from above
    slopes(m, hw, hl, y, hw - rim, hl - rim, y + 0.004f, 0, 0, v3(0, y - 5, 0), plaster);
    slopes(m, hw - rim, hl - rim, y, hole_w / 2, hole_len / 2, y - depth, 0, -back, v3(0, y - 5, 0), tile);
    mesh_flat(m, -hole_w / 2, -back - hole_len / 2, hole_w / 2, -back + hole_len / 2, y - depth + 0.002f, DARK);
}

/** Tiled skirt round the top of a house, from its eaves up to an attic that stands `inset` further in */
static void skirt(mesh *m, float w, float len, float y, float inset, float rise, float over, unsigned int seed)
{
    color_t tile = TILED(color_vary(TILE, seed, 0.04f));
    slopes(m, w / 2 + over, len / 2 + over, y, w / 2 - inset, len / 2 - inset, y + rise, 0, 0, v3(0, y - 1, 0), tile);
    slopes(m, w / 2 + over, len / 2 + over, y, w / 2, len / 2, y - 0.012f, 0, 0, v3(0, y + 2, 0), color_scale(TILE, 0.45f));
}

/** Pierced balustrade from (x0, z0) to (x1, z1) */
void rail(mesh *m, float x0, float z0, float x1, float z1, float y, float h, color_t c)
{
    float dx = x1 - x0, dz = z1 - z0, len = sqrtf(dx * dx + dz * dz);
    int n = (int) (len / 0.07f) + 1;
    decor_beam(m, v3(x0, y + h, z0), v3(x1, y + h, z1), 0.011f, c);
    decor_beam(m, v3(x0, y + 0.012f, z0), v3(x1, y + 0.012f, z1), 0.01f, c);
    for (int i = 0; i <= n; i++) {
        float t = (float) i / n, px = x0 + dx * t, pz = z0 + dz * t;
        int old = mesh_set_detail(m, i % 3 != 0 && i != n);
        decor_beam(m, v3(px, y, pz), v3(px, y + h, pz), i % 3 ? 0.006f : 0.01f, c);
        if (i < n) {
            mesh_set_detail(m, 1);
            decor_beam(m, v3(px, y + 0.01f, pz), v3(px + dx / n, y + h, pz + dz / n), 0.004f, c);
            decor_beam(m, v3(px, y + h, pz), v3(px + dx / n, y + 0.01f, pz + dz / n), 0.004f, c);
        }
        mesh_set_detail(m, old);
    }
}

/** Steps of white stone: w wide, `run` long, from y0 at (x, z) up to y1, climbing away from (sin yaw, cos yaw) */
void steps(mesh *m, float x, float z, float yaw, float w, float run, float y0, float y1, int count, unsigned int seed)
{
    int first = m->count;
    for (int i = 0; i < count; i++) {
        color_t c = ROCKY(color_vary(0xf6f0d8, seed + (unsigned int) i, 0.04f));
        mesh_box(m, -w / 2, 0, -run, w / 2, (y1 - y0) * (i + 1) / count, -run * i / count, ROCKY(0xa8a488), c);
    }
    settle(m, first, yaw, x, y0, z);
}

/** Block of rough courses of stone, x0..x1 by z0..z1 and h high */
void stone_block(mesh *m, float x0, float z0, float x1, float z1, float y0, float h, color_t c, unsigned int seed)
{
    mesh_box(m, x0, y0, z0, x1, y0 + h, z1, MASONRY(c), ROCKY(color_scale(c, 1.1f)));
    int old = mesh_set_detail(m, 1), n = (int) ((x1 - x0 + z1 - z0) / 0.07f);
    for (int i = 0; i < n; i++) {
        // stones that stick out along the front and the right, and along the upper edge
        float t = rnd(seed, i), r = 0.025f + 0.025f * rnd(seed + 1, i), y = y0 + (i % 3 ? h - 0.02f : (h - 0.05f) * rnd(seed + 2, i));
        int front = rnd(seed + 3, i) < (x1 - x0) / (x1 - x0 + z1 - z0);
        rock(m, front ? x0 + (x1 - x0) * t : x1 - 0.004f, y, front ? z1 - 0.004f : z0 + (z1 - z0) * t, r, r, ROCKY(color_vary(c, seed + (unsigned int) i, 0.12f)),
            seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

/** Leaves: little tilted quads scattered in an egg round (x, y, z) */
void leaves(mesh *m, float x, float y, float z, float r, float ry, int count, unsigned int seed)
{
    static const color_t GREENS[4] = { 0x1c8a34, 0x2aa244, 0x146a28, 0x3cb450 };
    for (int i = 0; i < count; i++) {
        float a = 6.2832f * rnd(seed, i), b = 2 * rnd(seed + 1, i) - 1, c = sqrtf(1 - b * b), d = 0.75f + 0.3f * rnd(seed + 2, i), s = r * 0.3f;
        vec3 p = v3(x + cosf(a) * c * r * d, y + b * ry * d, z + sinf(a) * c * r * d), n = v3_normalize(v3(cosf(a) * c, b + 0.4f, sinf(a) * c));
        vec3 u = v3_scale(v3_normalize(v3_cross(n, v3(0.3f, 1, 0.2f))), s), v = v3_scale(v3_cross(u, n), 0.8f);
        color_t g = PATTERN_COLOR(PATTERN_FOLIAGE, GREENS[i & 3]);
        mesh_quad_out(m, v3_sub(p, u), v3_sub(p, v), v3_add(p, u), v3_add(p, v), v3(x, y - ry, z), g);
    }
}

/** Little tree of a roof garden */
void roof_tree(mesh *m, float x, float y, float z, float h, float r, unsigned int seed)
{
    decor_beam(m, v3(x, y, z), v3(x + 0.02f, y + h * 0.6f, z - 0.01f), 0.014f, 0x5c4630);
    mesh_blob(m, x + 0.01f, y + h * 0.7f, z, r * 0.8f, h * 0.27f, r * 0.8f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x187030));
    int old = mesh_set_detail(m, 1);
    leaves(m, x + 0.01f, y + h * 0.7f, z, r, h * 0.33f, 46, seed);
    mesh_set_detail(m, old);
}

void shrub(mesh *m, float x, float y, float z, float r, int in_pot, unsigned int seed)
{
    float foot = 0;
    if (in_pot) {
        float rr[] = { r * 0.4f, r * 0.62f, r * 0.7f }, hh[] = { 0, r * 0.6f, r * 0.72f };
        shape_lathe(m, x, y, z, rr, hh, 3, 8, 0xb8442e, 2);
        foot = r * 0.7f;
    }
    mesh_blob(m, x, y + foot + r * 0.7f, z, r * 0.72f, r * 0.7f, r * 0.72f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x187030));
    int old = mesh_set_detail(m, 1);
    leaves(m, x, y + foot + r * 0.75f, z, r, r * 0.85f, 22, seed);
    mesh_set_detail(m, old);
}

/** Paved plot of pale slabs, with a joint here and there */
static void paved(mesh *m, float size, color_t c, unsigned int seed)
{
    mesh_flat(m, 0.01f, 0.01f, size - 0.01f, size - 0.01f, 0.006f, PATTERN_COLOR(PATTERN_PAVING, c));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < (int) (14 * size); i++) {
        float x = 0.05f + (size - 0.25f) * rnd(seed, i), z = 0.05f + (size - 0.2f) * rnd(seed + 1, i), w = 0.08f + 0.08f * rnd(seed + 2, i);
        mesh_flat(m, x, z, x + w, z + 0.08f, 0.007f + 0.0002f * i, PATTERN_COLOR(PATTERN_ROCK, color_vary(c, seed + (unsigned int) i, 0.12f)));
    }
    mesh_set_detail(m, old);
}

static void barrel(mesh *m, float x, float y, float z, float h)
{
    float r[] = { h * 0.32f, h * 0.42f, h * 0.36f }, hh[] = { 0, h * 0.5f, h };
    shape_lathe(m, x, y, z, r, hh, 3, 9, PATTERN_COLOR(PATTERN_WOOD, 0x5c3428), 0);
    patch(m, x, y + h * 0.97f, z, h * 0.42f, h * 0.42f, 9, PATTERN_COLOR(PATTERN_CLOTH, 0xe0a860), 3);
}

// ---------------------------------------------------------------------------------------------
// Small and medium insulae

/** A house of two storeys: walls from y0 to y1, a course at `course`, a tiled roof */
static void storeys(mesh *m, float x, float z, float yaw, float w, float len, float y0, float y1, float course, color_t course_color,
    shape_roof_type roof, float rise, const feature *f, int count, unsigned int seed)
{
    int first = m->count;
    walls(m, w, len, y0, y1, WALL, f, count, seed);
    if (course > 0) {
        band(m, w, len, course, 0.022f, 0.009f, course_color);
    }
    tiles(m, w, len, y1, rise, roof, 0.045f, TILE, seed + 3);
    settle(m, first, yaw, x, 0, z);
}

static void single_insula(mesh *m, int pic, unsigned int seed)
{
    static const color_t CREAM_BAND = 0xf0dc8c;
    switch (pic) {
        case 0: {
            static const feature F[] = { { 0, 0.02f, 0.02f, 'g' }, { 0, -0.12f, 0.47f, 'n' }, { 1, -0.02f, 0.46f, 'w' }, { 1, 0.1f, 0.12f, 'n' }, { 2, 0.1f, 0.46f, 'w' },
                { 2, -0.1f, 0.14f, 'n' }, { 3, 0, 0.46f, 'w' } };
            static const float EDGE[][2] = { { 0.1f, 0.96f }, { 0.96f, 0.96f }, { 0.96f, 0.08f } };
            static const float STONES[] = { 0.07f, 0.94f, 0.12f, 0.88f, 0.08f, 0.76f, 0.2f, 0.94f, 0.3f, 0.93f, 0.95f, 0.06f, 0.1f, 0.6f, 0.4f, 0.92f, 0.92f, 0.14f, 0.52f, 0.93f };
            paved(m, 1, 0xd8c896, seed);
            kerb(m, EDGE, 3, 0.05f, 0.04f, 0xf6ecd2, seed);
            boulders(m, STONES, 10, 0, seed);
            storeys(m, 0.54f, 0.56f, 0, 0.5f, 0.5f, 0, 0.66f, 0.36f, BRICK_RED, SHAPE_ROOF_HIP, 0.21f, F, COUNT(F), seed);
            break;
        }
        case 1: {
            static const feature F[] = { { 0, 0, 0.4f, 'w' }, { 0, -0.13f, 0.17f, 'w' }, { 1, 0.16f, 0.4f, 'n' }, { 1, -0.05f, 0.02f, 'd' }, { 1, -0.22f, 0.18f, 'n' },
                { 2, 0, 0.4f, 'w' }, { 3, 0.15f, 0.4f, 'w' }, { 3, -0.15f, 0.16f, 'n' } };
            static const float EDGE[][2] = { { 0.95f, 0.95f }, { 0.95f, 0.22f } };
            static const float SIDE[][2] = { { 0.05f, 0.97f }, { 0.9f, 0.97f } };
            static const float STONES[] = { 0.07f, 0.94f, 0.13f, 0.9f, 0.06f, 0.8f, 0.94f, 0.12f, 0.9f, 0.18f, 0.88f, 0.9f, 0.9f, 0.78f, 0.89f, 0.64f, 0.9f, 0.5f };
            paved(m, 1, 0xc4bca0, seed);
            kerb(m, EDGE, 2, 0.055f, 0.045f, 0xf8ecd4, seed);
            kerb(m, SIDE, 2, 0.03f, 0.02f, 0xb8b09c, seed + 1);
            boulders(m, STONES, 9, 0, seed);
            int first = m->count;
            walls(m, 0.52f, 0.66f, 0, 0.6f, WALL, F, COUNT(F), seed);
            band(m, 0.52f, 0.66f, 0.355f, 0.022f, 0.01f, CREAM_BAND);
            arched_band(m, 0, 0.52f, 0.66f, 0.31f, 0.07f, 0.02f, 0xb8a05c);
            tiles(m, 0.52f, 0.66f, 0.6f, 0.21f, SHAPE_ROOF_HIP, 0.045f, 0xb85432, seed + 3);
            settle(m, first, 0.04f, 0.5f, 0, 0.54f);
            break;
        }
        case 2: {
            static const feature F[] = { { 0, -0.19f, 0.07f, 'o' }, { 0, -0.2f, 0.52f, 'w' }, { 0, -0.05f, 0.52f, 'w' }, { 0, 0.12f, 0.52f, 'w' }, { 1, 0.02f, 0.52f, 'n' },
                { 1, -0.04f, 0.2f, 'w' }, { 2, 0.15f, 0.52f, 'w' }, { 2, -0.15f, 0.52f, 'w' }, { 2, 0, 0.2f, 'n' }, { 3, 0, 0.52f, 'w' }, { 3, 0.1f, 0.2f, 'w' } };
            static const float EDGE[][2] = { { 0.04f, 0.88f }, { 0.92f, 0.9f }, { 0.93f, 0.04f } };
            paved(m, 1, 0xaca092, seed);
            mesh_box(m, 0.08f, 0, 0.06f, 0.9f, 0.05f, 0.86f, ROCKY(0xb8b890), PATTERN_COLOR(PATTERN_PAVING, 0xdcdcb0));
            kerb(m, EDGE, 3, 0.05f, 0.062f, 0xf8f2cc, seed);
            int first = m->count;
            walls(m, 0.62f, 0.6f, 0.05f, 0.76f, WALL, F, COUNT(F), seed);
            band(m, 0.62f, 0.6f, 0.4f, 0.05f, 0.012f, 0xe8d490);
            band(m, 0.62f, 0.6f, 0.43f, 0.022f, 0.022f, 0xf6e6a4);
            tiles(m, 0.62f, 0.6f, 0.76f, 0.24f, SHAPE_ROOF_HIP, 0.05f, 0xd4663c, seed + 3);
            settle(m, first, 0, 0.5f, 0, 0.47f);
            break;
        }
        default: {
            static const feature LOW[] = { { 0, -0.27f, 0.2f, 'w' }, { 0, 0.23f, 0.05f, 's' }, { 1, 0.1f, 0.2f, 'w' }, { 1, -0.2f, 0.2f, 'n' }, { 2, 0.2f, 0.2f, 'w' },
                { 2, -0.1f, 0.05f, 'd' }, { 3, 0.15f, 0.2f, 'w' }, { 3, -0.15f, 0.2f, 'w' } };
            static const feature HIGH[] = { { 0, 0, 0.62f, 'w' }, { 1, 0.12f, 0.6f, 'n' }, { 1, -0.18f, 0.6f, 'n' }, { 2, 0, 0.62f, 'w' }, { 3, 0.15f, 0.6f, 'w' }, { 3, -0.15f, 0.6f, 'w' } };
            static const float EDGE[][2] = { { 0.03f, 0.96f }, { 0.97f, 0.97f }, { 0.97f, 0.03f } };
            paved(m, 1, 0xb8c094, seed);
            mesh_box(m, 0.02f, 0, 0.02f, 0.94f, 0.05f, 0.93f, ROCKY(0xb0b088), PATTERN_COLOR(PATTERN_PAVING, 0xc4ccac));
            kerb(m, EDGE, 3, 0.05f, 0.07f, 0xf6f0c4, seed);
            steps(m, 0.74f, 0.98f, 0, 0.2f, 0.12f, 0, 0.06f, 3, seed);
            int first = m->count;
            walls(m, 0.84f, 0.76f, 0.05f, 0.5f, WALL, LOW, COUNT(LOW), seed);
            // the double course over the ground floor
            band(m, 0.84f, 0.76f, 0.47f, 0.03f, 0.022f, 0xc4705a);
            band(m, 0.84f, 0.76f, 0.5f, 0.018f, 0.03f, 0xf0dc9c);
            band(m, 0.84f, 0.76f, 0.518f, 0.026f, 0.022f, BRICK_RED);
            walls(m, 0.78f, 0.7f, 0.5f, 0.8f, WALL, HIGH, COUNT(HIGH), seed + 1);
            tiles(m, 0.78f, 0.7f, 0.8f, 0.25f, SHAPE_ROOF_GABLE_Z, 0.04f, 0xd85a2c, seed + 3);
            // the moulding that follows the gable
            static const float LINE[5][2] = { { -0.39f, 0.79f }, { -0.16f, 0.82f }, { 0, 0.92f }, { 0.16f, 0.82f }, { 0.39f, 0.79f } };
            int old = mesh_set_detail(m, 1);
            decor_ribbon(m, 0, 0.35f, FACE_SOUTH, LINE, 5, 0.018f, 0.012f, BRICK_RED);
            decor_ribbon(m, 0, -0.35f, FACE_NORTH, LINE, 5, 0.018f, 0.012f, BRICK_RED);
            mesh_set_detail(m, old);
            barrel(m, -0.3f, 0.05f, 0.45f, 0.14f);
            settle(m, first, 0, 0.48f, 0, 0.46f);
            break;
        }
    }
}

static void four_small_insulae(mesh *m, unsigned int seed)
{
    static const feature A[] = { { 0, 0, 0.05f, 'g' }, { 0, -0.13f, 0.42f, 'n' }, { 1, 0.12f, 0.42f, 'w' }, { 2, 0, 0.42f, 'w' }, { 3, 0.15f, 0.42f, 'w' }, { 3, -0.12f, 0.15f, 'n' } };
    static const feature B[] = { { 0, 0, 0.8f, 'w' }, { 0, 0.1f, 0.42f, 'w' }, { 0, -0.12f, 0.2f, 'n' }, { 1, 0.1f, 0.75f, 'w' }, { 1, -0.15f, 0.4f, 'n' }, { 2, 0.1f, 0.8f, 'w' }, { 2, -0.1f, 0.45f, 'w' },
        { 2, 0.05f, 0.05f, 'd' }, { 3, 0.15f, 0.8f, 'w' }, { 3, -0.15f, 0.45f, 'w' } };
    static const feature C[] = { { 0, -0.02f, 0.05f, 'd' }, { 0, 0.14f, 0.44f, 'w' }, { 1, 0.1f, 0.44f, 'w' }, { 2, 0.1f, 0.44f, 'w' }, { 3, 0, 0.44f, 'w' }, { 1, -0.12f, 0.15f, 'n' } };
    static const feature D[] = { { 0, -0.02f, 0.66f, 'w' }, { 1, 0.08f, 0.36f, 'n' }, { 1, -0.16f, 0.66f, 'w' }, { 2, 0, 0.66f, 'w' }, { 2, 0.1f, 0.32f, 'n' }, { 3, 0.1f, 0.66f, 'w' } };
    static const float K1[][2] = { { 0.1f, 1.72f }, { 0.12f, 1.88f }, { 0.68f, 1.88f }, { 0.72f, 1.76f } }, K2[][2] = { { 0.76f, 1.84f }, { 0.94f, 1.84f } };
    static const float K3[][2] = { { 1.08f, 1.86f }, { 1.84f, 1.88f }, { 1.84f, 1.7f } }, K4[][2] = { { 1.93f, 1.9f }, { 1.95f, 0.04f } };
    paved(m, 2, 0xc8cca4, seed);
    kerb(m, K1, 4, 0.04f, 0.04f, 0xfcf8ec, seed);
    kerb(m, K2, 2, 0.05f, 0.05f, 0xf4f0dc, seed + 1);
    kerb(m, K3, 3, 0.04f, 0.04f, 0xfcf8ec, seed + 2);
    kerb(m, K4, 2, 0.035f, 0.03f, 0xb4b088, seed + 3);
    // the rock that the houses at the back stand on
    knoll(m, 0.94f, 0.72f, 0.7f, 0.62f, 0.24f, 0.72f, 3, 1, ROCKY(0xc8c894), ROCKY(0xb8bc84), seed + 4);
    stone_block(m, 1.3f, 0.08f, 1.9f, 0.92f, 0, 0.16f, 0xc4c08c, seed + 5);
    steps(m, 1.92f, 1.08f, EAST, 0.22f, 0.5f, 0, 0.22f, 6, seed + 6);
    storeys(m, 0.43f, 1.46f, 0, 0.5f, 0.6f, 0, 0.62f, 0.34f, BRICK_RED, SHAPE_ROOF_HIP, 0.19f, A, COUNT(A), seed);
    // tall house at the back, its courses rising over the windows
    int first = m->count;
    walls(m, 0.52f, 0.7f, 0.05f, 1.06f, WALL, B, COUNT(B), seed + 1);
    band(m, 0.52f, 0.7f, 0.72f, 0.02f, 0.008f, 0xd8c078);
    arched_band(m, 0, 0.52f, 0.7f, 0.66f, 0.06f, 0.018f, 0xa89460);
    tiles(m, 0.52f, 0.7f, 1.06f, 0.2f, SHAPE_ROOF_HIP, 0.04f, 0xb8522e, seed + 8);
    settle(m, first, 0.46f, 0.47f, 0, 0.5f);
    first = m->count;
    walls(m, 0.7f, 0.56f, 0, 0.66f, WALL, C, COUNT(C), seed + 2);
    band(m, 0.7f, 0.56f, 0.36f, 0.02f, 0.008f, 0xe4d088);
    arched_band(m, 0, 0.7f, 0.56f, 0.31f, 0.07f, 0.02f, 0xa89460);
    tiles(m, 0.7f, 0.56f, 0.66f, 0.19f, SHAPE_ROOF_HIP, 0.045f, 0xd85a30, seed + 9);
    settle(m, first, 0.05f, 1.35f, 0, 1.4f);
    storeys(m, 1.56f, 0.52f, 0.05f, 0.48f, 0.6f, 0.12f, 0.92f, 0.55f, BRICK_RED, SHAPE_ROOF_HIP, 0.2f, D, COUNT(D), seed + 3);
    // archway between the two front houses, tiles on top
    first = m->count;
    static const feature GATE[] = { { 0, 0, 0.02f, 'o' } };
    walls(m, 0.34f, 0.14f, 0, 0.36f, WALL, GATE, 1, seed + 7);
    tiles(m, 0.34f, 0.14f, 0.36f, 0.07f, SHAPE_ROOF_GABLE_X, 0.03f, 0xc8502c, seed + 7);
    settle(m, first, 0, 0.84f, 0, 1.58f);
    // washing from house to house
    static const color_t CLOTHS[4] = { 0xc4d0f4, 0xf6f0d0, 0xf8f4c8, 0xb8c8f8 };
    int old = mesh_set_detail(m, 1);
    decor_beam(m, v3(0.78f, 0.78f, 0.56f), v3(1.33f, 0.66f, 0.7f), 0.003f, 0xd8d0b0);
    mesh_set_detail(m, old);
    for (int i = 0; i < 4; i++) {
        float t0 = 0.12f + 0.21f * i, t1 = t0 + 0.15f, d = 0.1f + 0.05f * rnd(seed + 9, i);
        vec3 a = v3(0.78f + 0.55f * t0, 0.78f - 0.12f * t0, 0.56f + 0.14f * t0), b = v3(0.78f + 0.55f * t1, 0.78f - 0.12f * t1, 0.56f + 0.14f * t1);
        vec3 c = v3(b.x, b.y - d, b.z + 0.01f), e = v3(a.x, a.y - d, a.z + 0.01f);
        mesh_quad(m, a, b, c, e, CLOTH(CLOTHS[i]));
        mesh_quad(m, e, c, b, a, CLOTH(CLOTHS[i]));
    }
}

static void four_medium_insulae(mesh *m, unsigned int seed)
{
    static const feature A[] = { { 0, 0, 1.08f, 'w' }, { 0, -0.06f, 0.78f, 'w' }, { 1, 0.1f, 1.08f, 'w' }, { 1, -0.12f, 0.78f, 'n' }, { 2, 0.1f, 1.08f, 'w' }, { 2, -0.1f, 0.68f, 'd' }, { 3, 0.1f, 1.08f, 'w' },
        { 3, -0.12f, 0.78f, 'w' } };
    static const feature B[] = { { 0, 0.2f, 0.82f, 'w' }, { 0, -0.1f, 0.82f, 'w' }, { 1, 0.15f, 0.82f, 'n' }, { 1, -0.15f, 0.82f, 'w' }, { 1, 0, 0.3f, 'w' }, { 2, 0.2f, 0.82f, 'w' }, { 2, -0.1f, 0.82f, 'w' },
        { 2, 0.1f, 0.4f, 'w' }, { 2, -0.2f, 0.02f, 'd' }, { 3, 0, 0.82f, 'w' }, { 3, 0.2f, 0.4f, 'w' } };
    static const feature C[] = { { 0, -0.2f, 0.5f, 'w' }, { 0, -0.02f, 0.5f, 'w' }, { 0, 0.15f, 0.5f, 'w' }, { 0, 0.18f, 0.02f, 'o' }, { 1, 0.12f, 0.5f, 'n' }, { 1, -0.15f, 0.5f, 'w' }, { 2, 0, 0.5f, 'w' }, { 3, 0, 0.5f, 'w' } };
    static const feature D[] = { { 0, -0.17f, 0.52f, 'w' }, { 0, 0, 0.5f, 'n' }, { 0, 0.17f, 0.52f, 'w' }, { 1, 0.1f, 0.54f, 'w' }, { 1, -0.2f, 0.02f, 'd' }, { 1, 0.2f, 0.2f, 'w' }, { 1, -0.02f, 0.2f, 'n' },
        { 2, 0, 0.54f, 'w' }, { 2, 0.15f, 0.2f, 'w' }, { 3, 0.1f, 0.54f, 'w' } };
    static const float EDGE[][2] = { { 0.86f, 1.94f }, { 1.4f, 1.95f } }, SIDE[][2] = { { 1.95f, 1.2f }, { 1.95f, 0.05f } };
    paved(m, 2, 0xc4c89c, seed);
    kerb(m, EDGE, 2, 0.035f, 0.035f, 0xfaf4e0, seed);
    kerb(m, SIDE, 2, 0.04f, 0.04f, 0xd4d4a4, seed + 1);
    // the stone terrace with its vault, where the tall house stands
    stone_block(m, 0.03f, 0.95f, 0.82f, 1.86f, 0, 0.66f, 0xa8a878, seed + 2);
    float hw = 0.395f, hl = 0.455f;
    int first = m->count;
    arched(m, 0, hw, hl, -0.02f, 0, 0.18f, 0.11f, 0.006f, DARK);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float a = (float) M_PI * i / 8;
        rock(m, -0.02f + cosf(a) * 0.135f, 0.17f + sinf(a) * 0.135f, hl, 0.028f, 0.03f, ROCKY(0xc8c89c), seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
    settle(m, first, 0, 0.425f, 0, 1.405f);
    first = m->count;
    walls(m, 0.58f, 0.6f, 0.64f, 1.3f, WALL, A, COUNT(A), seed);
    band(m, 0.58f, 0.6f, 0.95f, 0.02f, 0.009f, 0xd0bc74);
    tiles(m, 0.58f, 0.6f, 1.3f, 0.21f, SHAPE_ROOF_HIP, 0.045f, 0xb45030, seed + 6);
    settle(m, first, 0.12f, 0.42f, 0, 1.32f);
    // the house at the back
    first = m->count;
    walls(m, 0.72f, 0.74f, 0, 1.06f, WALL, B, COUNT(B), seed + 1);
    band(m, 0.72f, 0.74f, 0.7f, 0.026f, 0.03f, BRICK_RED);
    band(m, 0.72f, 0.74f, 0.726f, 0.02f, 0.042f, 0xc87858);
    tiles(m, 0.72f, 0.74f, 1.06f, 0.22f, SHAPE_ROOF_GABLE_X, 0.045f, 0xd05c36, seed + 7);
    settle(m, first, 0, 0.64f, 0, 0.5f);
    // in front, with the archway
    first = m->count;
    walls(m, 0.64f, 0.62f, 0, 0.74f, WALL, C, COUNT(C), seed + 2);
    band(m, 0.64f, 0.62f, 0.38f, 0.024f, 0.012f, 0xe8d490);
    tiles(m, 0.64f, 0.62f, 0.74f, 0.19f, SHAPE_ROOF_HIP, 0.045f, 0xdc5a30, seed + 8);
    settle(m, first, 0, 1.17f, 0, 1.47f);
    // on the right, a double course round it like a gallery
    first = m->count;
    walls(m, 0.6f, 0.8f, 0, 0.8f, WALL, D, COUNT(D), seed + 3);
    band(m, 0.6f, 0.8f, 0.4f, 0.024f, 0.03f, BRICK_RED);
    band(m, 0.6f, 0.8f, 0.424f, 0.016f, 0.045f, 0xecd890);
    band(m, 0.6f, 0.8f, 0.44f, 0.022f, 0.035f, 0xc4644c);
    tiles(m, 0.6f, 0.8f, 0.8f, 0.2f, SHAPE_ROOF_GABLE_X, 0.045f, 0xd85e34, seed + 9);
    settle(m, first, 0, 1.55f, 0, 0.52f);
    // stairs up between them, and the bare rock beside
    steps(m, 1.9f, 1.05f, EAST, 0.2f, 0.42f, 0, 0.24f, 6, seed + 4);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 22; i++) {
        float t = rnd(seed + 10, i), u = rnd(seed + 11, i), r = 0.05f + 0.07f * rnd(seed + 12, i);
        rock(m, 1.56f + 0.3f * t, 0, 1.24f + 0.52f * u, r, r * (0.6f + 1.3f * (1 - t)), ROCKY(color_vary(0xd4d098, seed + (unsigned int) i, 0.1f)), seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
    patch(m, 1.7f, 0.05f, 1.5f, 0.18f, 0.3f, 10, ROCKY(0xc8c890), seed);
}

// ---------------------------------------------------------------------------------------------
// Large and grand insulae

/** Pavement of the big houses: a pale kerb round it, a strip of red paving along the front (and the right side) */
static void pavement(mesh *m, int right, unsigned int seed)
{
    static const float EDGE[][2] = { { 0.03f, 0.03f }, { 0.03f, 1.97f }, { 1.97f, 1.97f }, { 1.97f, 0.03f } };
    paved(m, 2, 0xd4d2a8, seed);
    kerb(m, EDGE, 4, 0.045f, 0.03f, 0xf2eec8, seed);
    mesh_flat(m, 0.06f, 1.8f, 1.94f, 1.94f, 0.014f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    if (right) {
        mesh_flat(m, 1.8f, 0.06f, 1.94f, 1.8f, 0.014f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    }
}

/** Piers of red stone at both ends of a front, w wide, with a shallow arch between them */
static void shop_front(mesh *m, float w, float len, float y0, float h, unsigned int seed)
{
    color_t red = color_vary(0xa06048, seed, 0.05f);
    for (int side = -1; side <= 1; side += 2) {
        mesh_box(m, side * (w / 2 - 0.022f) - 0.022f, y0, len / 2 - 0.01f, side * (w / 2 - 0.022f) + 0.022f, y0 + h, len / 2 + 0.018f, PLASTERED(red), PLASTERED(red));
    }
    arched_band(m, 0, w - 0.06f, len, y0 + h - 0.05f, 0.06f, 0.022f, 0x9c8858);
    band(m, w, len, y0 + h, 0.02f, 0.012f, BRICK_RED);
}

static void large_insula(mesh *m, int pic, unsigned int seed)
{
    if (pic == 0) {
        static const feature A[] = { { 0, 0, 0.1f, 'g' }, { 0, 0.05f, 0.76f, 'a' }, { 0, -0.17f, 0.58f, 'w' }, { 1, 0.15f, 0.78f, 'w' }, { 1, -0.15f, 0.5f, 'n' }, { 2, 0.1f, 0.78f, 'w' }, { 2, -0.12f, 0.5f, 'w' },
            { 3, 0.15f, 0.78f, 'w' }, { 3, -0.15f, 0.5f, 'w' }, { 3, 0.1f, 0.2f, 'n' } };
        static const feature B[] = { { 0, 0, 0.98f, 'a' }, { 1, 0, 0.98f, 'w' }, { 2, 0.12f, 0.98f, 'w' }, { 2, -0.12f, 0.6f, 'w' }, { 2, 0.05f, 0.12f, 'D' }, { 3, 0.1f, 0.98f, 'w' }, { 3, -0.12f, 0.6f, 'w' } };
        static const feature C[] = { { 0, -0.02f, 0.14f, 'D' }, { 0, 0, 0.72f, 'n' }, { 1, 0.36f, 0.3f, 'n' }, { 1, 0.04f, 0.42f, 'n' }, { 1, -0.22f, 0.72f, 'n' }, { 1, 0.16f, 0.72f, 'D' }, { 1, -0.42f, 0.36f, 'n' },
            { 2, 0, 0.72f, 'w' }, { 2, 0.1f, 0.4f, 'n' }, { 3, 0.4f, 0.72f, 'w' }, { 3, -0.3f, 0.72f, 'w' } };
        pavement(m, 0, seed);
        stone_block(m, 0.08f, 0.08f, 1.9f, 1.56f, 0, 0.11f, 0xc4c08c, seed + 1);
        // a stony slope between the two flights of steps
        knoll(m, 1.12f, 1.5f, 0.34f, 0.26f, 0.12f, 0.5f, 2, 1, ROCKY(0xc8c68c), ROCKY(0xc0c288), seed + 2);
        steps(m, 0.88f, 1.78f, 0, 0.24f, 0.24f, 0.014f, 0.12f, 4, seed);
        steps(m, 1.52f, 1.8f, 0, 0.26f, 0.26f, 0.014f, 0.14f, 5, seed + 1);
        // left house: a tiled skirt, on it an attic whose roof slopes inwards
        int first = m->count;
        walls(m, 0.6f, 0.72f, 0.1f, 1.06f, WALL, A, COUNT(A), seed);
        shop_front(m, 0.6f, 0.72f, 0.1f, 0.38f, seed);
        skirt(m, 0.6f, 0.72f, 1.06f, 0.07f, 0.1f, 0.03f, seed + 4);
        walls(m, 0.44f, 0.56f, 1.1f, 1.28f, WALL, 0, 0, seed + 5);
        inward_roof(m, 0.44f, 0.56f, 1.28f, 0.16f, 0.1f, 0.1f, 0.02f, seed + 6);
        settle(m, first, 0.3f, 0.47f, 0, 1.28f);
        // tall house at the back
        first = m->count;
        walls(m, 0.66f, 0.68f, 0.1f, 1.34f, WALL, B, COUNT(B), seed + 1);
        slopes(m, 0.35f, 0.36f, 1.31f, 0.35f, 0.36f, 1.362f, 0, 0, v3(0, 1.33f, 0), PLASTERED(0xf8eab0));
        slopes(m, 0.35f, 0.36f, 1.31f, 0.33f, 0.34f, 1.3f, 0, 0, v3(0, 3, 0), PLASTERED(0xb0a070));
        inward_roof(m, 0.7f, 0.72f, 1.362f, 0.24f, 0.13f, 0.12f, 0, seed + 7);
        settle(m, first, 0.36f, 0.78f, 0, 0.5f);
        // the long house on the right with its balcony
        first = m->count;
        walls(m, 0.6f, 1.2f, 0.1f, 1.12f, WALL, C, COUNT(C), seed + 2);
        tiles(m, 0.6f, 1.2f, 1.12f, 0.19f, SHAPE_ROOF_GABLE_Z, 0.035f, TILE, seed + 8);
        static const float LINE[7][2] = { { -0.3f, 1.0f }, { -0.18f, 1.0f }, { -0.1f, 1.08f }, { 0, 1.1f }, { 0.1f, 1.08f }, { 0.18f, 1.0f }, { 0.3f, 1.0f } };
        static const float SIDE[7][2] = { { -0.6f, 1.0f }, { -0.3f, 1.0f }, { -0.24f, 1.05f }, { -0.16f, 1.075f }, { -0.08f, 1.05f }, { -0.02f, 1.0f }, { 0.6f, 1.0f } };
        int old = mesh_set_detail(m, 1);
        decor_ribbon(m, 0, 0.6f, FACE_SOUTH, LINE, 7, 0.024f, 0.014f, BRICK_RED);
        decor_ribbon(m, 0, -0.6f, FACE_NORTH, LINE, 7, 0.024f, 0.014f, BRICK_RED);
        decor_ribbon(m, 0.3f, 0, FACE_EAST, SIDE, 7, 0.024f, 0.014f, BRICK_RED);
        decor_ribbon(m, -0.3f, 0, FACE_WEST, SIDE, 7, 0.024f, 0.014f, BRICK_RED);
        mesh_set_detail(m, old);
        mesh_box(m, 0.3f, 0.66f, -0.18f, 0.42f, 0.69f, 0.38f, PLASTERED(0xc87468), PLASTERED(PINK));
        rail(m, 0.41f, 0.37f, 0.41f, -0.17f, 0.69f, 0.1f, PINK);
        rail(m, 0.31f, 0.37f, 0.41f, 0.37f, 0.69f, 0.1f, PINK);
        rail(m, 0.31f, -0.17f, 0.41f, -0.17f, 0.69f, 0.1f, PINK);
        shrub(m, 0.36f, 0.69f, 0.28f, 0.045f, 1, seed);
        settle(m, first, -0.05f, 1.46f, 0, 0.74f);
        // gateway to the court, green growing over it
        first = m->count;
        static const feature GATE[] = { { 0, 0, 0.0f, 'o' }, { 2, 0, 0.0f, 'o' } };
        walls(m, 0.38f, 0.14f, 0.1f, 0.5f, WALL, 0, 0, seed + 9);
        for (int i = 0; i < 2; i++) {
            feature gate = GATE[i];
            gate.y = 0.12f;
            put(m, 0.19f, 0.07f, &gate);
        }
        mesh_flat(m, -0.19f, -0.07f, 0.19f, 0.07f, 0.5f, PLASTERED(0xf8eab0));
        shrub(m, -0.04f, 0.48f, 0, 0.08f, 0, seed + 1);
        shrub(m, 0.08f, 0.48f, 0.01f, 0.07f, 0, seed + 2);
        settle(m, first, 0.12f, 0.97f, 0, 1.14f);
        return;
    }
    // three deep and narrow houses side by side
    static const feature A[] = { { 0, 0.02f, 0.14f, 'g' }, { 0, -0.1f, 0.74f, 'a' }, { 0, 0.14f, 0.92f, 'w' }, { 1, 0.4f, 0.9f, 'w' }, { 1, -0.2f, 0.9f, 'w' }, { 2, 0.1f, 0.9f, 'w' }, { 2, -0.1f, 0.5f, 'w' }, { 2, 0.05f, 0.06f, 'd' },
        { 3, 0.45f, 0.9f, 'r' }, { 3, 0.1f, 0.6f, 'r' }, { 3, -0.3f, 0.9f, 'r' }, { 3, -0.1f, 0.2f, 'r' } };
    static const feature B[] = { { 0, 0, 0.88f, 'n' }, { 0, 0.02f, 0.3f, 'w' }, { 2, 0, 0.9f, 'w' }, { 2, 0.05f, 0.06f, 'd' }, { 2, -0.05f, 0.5f, 'n' }, { 1, 0.3f, 0.9f, 'w' }, { 3, 0.3f, 0.9f, 'w' } };
    static const feature C[] = { { 0, 0.02f, 0.1f, 's' }, { 0, 0.02f, 0.76f, 'a' }, { 0, -0.18f, 0.6f, 'w' }, { 1, 0.45f, 0.6f, 'r' }, { 1, 0.12f, 0.96f, 'n' }, { 1, -0.35f, 1.0f, 'r' }, { 1, 0.1f, 0.32f, 'r' }, { 1, -0.28f, 0.06f, 'D' },
        { 1, -0.6f, 0.5f, 'n' }, { 2, 0.1f, 0.9f, 'w' }, { 2, -0.12f, 0.9f, 'w' }, { 2, 0, 0.4f, 'w' } };
    pavement(m, 0, seed);
    stone_block(m, 0.08f, 0.1f, 1.88f, 1.4f, 0, 0.1f, 0xc4c08c, seed + 1);
    int first = m->count;
    walls(m, 0.56f, 1.3f, 0.02f, 1.24f, WALL, A, COUNT(A), seed);
    shop_front(m, 0.56f, 1.3f, 0.02f, 0.52f, seed);
    skirt(m, 0.56f, 1.3f, 1.24f, 0.065f, 0.1f, 0.03f, seed + 3);
    walls(m, 0.42f, 1.16f, 1.28f, 1.44f, WALL, 0, 0, seed + 4);
    inward_roof(m, 0.42f, 1.16f, 1.44f, 0.14f, 0.08f, 0.18f, 0.05f, seed + 5);
    settle(m, first, 0.04f, 0.4f, 0, 0.98f);
    first = m->count;
    walls(m, 0.42f, 1.02f, 0.06f, 1.3f, WALL, B, COUNT(B), seed + 1);
    shop_front(m, 0.42f, 1.02f, 0.1f, 0.46f, seed + 1);
    skirt(m, 0.42f, 1.02f, 1.3f, 0.055f, 0.07f, 0.03f, seed + 6);
    inward_roof(m, 0.33f, 0.93f, 1.378f, 0.11f, 0.07f, 0.2f, 0, seed + 7);
    settle(m, first, 0.02f, 0.93f, 0, 0.86f);
    first = m->count;
    walls(m, 0.56f, 1.38f, 0.02f, 1.26f, WALL, C, COUNT(C), seed + 2);
    shop_front(m, 0.56f, 1.38f, 0.02f, 0.48f, seed + 2);
    skirt(m, 0.56f, 1.38f, 1.26f, 0.065f, 0.1f, 0.03f, seed + 8);
    walls(m, 0.42f, 1.22f, 1.3f, 1.46f, WALL, 0, 0, seed + 9);
    inward_roof(m, 0.42f, 1.22f, 1.46f, 0.14f, 0.08f, 0.17f, 0.02f, seed + 10);
    settle(m, first, 0.03f, 1.6f, 0, 0.8f);
    // the slabs and stones of the forecourt, steps up between the houses
    patch(m, 0.42f, 0.02f, 1.7f, 0.34f, 0.08f, 10, ROCKY(0xf4f0d4), seed);
    knoll(m, 1.0f, 1.56f, 0.4f, 0.24f, 0.09f, 0.6f, 2, 1, ROCKY(0xc8c890), ROCKY(0xbcc084), seed + 11);
    steps(m, 0.72f, 1.68f, 0, 0.13f, 0.3f, 0.01f, 0.12f, 4, seed);
    steps(m, 1.66f, 1.78f, 0, 0.32f, 0.26f, 0.014f, 0.1f, 4, seed + 1);
    // a small awning in the alley, a plant in a red pot
    int old = mesh_set_detail(m, 1);
    vec3 a = v3(0.68f, 0.6f, 1.3f), b = v3(0.68f, 0.6f, 1.08f), c = v3(0.8f, 0.56f, 1.06f), d = v3(0.8f, 0.56f, 1.36f);
    mesh_quad_out(m, a, b, c, d, v3(0.7f, -1, 1.2f), CLOTH(0xf0e2b0));
    mesh_quad_out(m, a, b, c, d, v3(0.7f, 3, 1.2f), CLOTH(0xa89c74));
    mesh_set_detail(m, old);
    shrub(m, 1.34f, 0.09f, 1.6f, 0.085f, 1, seed + 3);
}

static void grand_insula(mesh *m, int pic, unsigned int seed)
{
    if (pic == 2) {
        // turned on its plot: everything is built round the middle, then turned at once
        static const feature A[] = { { 1, 0.05f, 0.34f, 'D' }, { 1, 0.02f, 0.94f, 'a' }, { 1, 0.19f, 0.78f, 'n' }, { 0, 0.12f, 0.84f, 'n' }, { 0, -0.12f, 0.6f, 'n' }, { 2, 0, 0.94f, 'w' }, { 3, 0.1f, 0.94f, 'w' }, { 3, -0.1f, 0.6f, 'n' } };
        static const feature B[] = { { 1, 0, 1.2f, 'w' }, { 2, 0.15f, 1.16f, 'w' }, { 2, -0.15f, 0.8f, 'w' }, { 2, 0.05f, 0.4f, 'w' }, { 2, -0.1f, 0.02f, 'D' }, { 3, 0.12f, 1.16f, 'w' }, { 3, -0.12f, 0.8f, 'w' }, { 3, 0, 0.4f, 'n' } };
        static const feature C[] = { { 1, 0.02f, 0.68f, 'a' }, { 1, -0.3f, 0.7f, 'n' }, { 1, 0.26f, 0.5f, 'n' }, { 0, 0, 0.62f, 'a' }, { 2, 0, 0.68f, 'w' }, { 2, 0.1f, 0.3f, 'n' } };
        static const float SLOPE[][2] = { { 0.05f, 1.5f }, { 0.5f, 1.85f }, { 0.78f, 1.9f } };
        pavement(m, 1, seed);
        kerb(m, SLOPE, 3, 0.04f, 0.09f, 0xf2eed0, seed + 9);
        int first = m->count, part = m->count;
        // two tall wings with a roof garden between them
        walls(m, 0.64f, 0.56f, 0, 1.28f, WALL, A, COUNT(A), seed);
        tiles(m, 0.64f, 0.56f, 1.28f, 0.19f, SHAPE_ROOF_GABLE_X, 0.035f, TILE, seed + 3);
        arched_band(m, 1, 0.64f, 0.56f, 1.16f, 0.09f, 0.024f, BRICK_RED);
        arched_band(m, 3, 0.64f, 0.56f, 1.16f, 0.09f, 0.024f, BRICK_RED);
        arched_band(m, 0, 0.64f, 0.56f, 1.16f, 0.0f, 0.024f, BRICK_RED);
        settle(m, part, 0, -0.42f, 0, 0.5f);
        part = m->count;
        walls(m, 0.64f, 0.58f, 0, 1.44f, WALL, B, COUNT(B), seed + 1);
        tiles(m, 0.64f, 0.58f, 1.44f, 0.19f, SHAPE_ROOF_GABLE_X, 0.035f, TILE, seed + 4);
        arched_band(m, 1, 0.64f, 0.58f, 1.33f, 0.08f, 0.024f, BRICK_RED);
        arched_band(m, 3, 0.64f, 0.58f, 1.33f, 0.08f, 0.024f, BRICK_RED);
        settle(m, part, 0, -0.42f, 0, -0.45f);
        mesh_box(m, -0.72f, 0, -0.2f, -0.14f, 1.12f, 0.26f, PLASTERED(WALL), PATTERN_COLOR(PATTERN_PAVING, 0xf4ecd0));
        rail(m, -0.13f, 0.22f, -0.13f, -0.72f, 1.12f, 0.1f, PINK);
        rail(m, -0.71f, 0.24f, -0.71f, -0.18f, 1.12f, 0.1f, PINK);
        mesh_cylinder(m, -0.42f, 0.03f, 0.1f, 1.12f, 1.18f, 10, PLASTERED(0xf4ecc8), SOIL);
        roof_tree(m, -0.42f, 1.17f, 0.03f, 0.44f, 0.19f, seed);
        // the lower block with an inward roof
        part = m->count;
        walls(m, 0.52f, 0.94f, 0, 0.98f, WALL, C, COUNT(C), seed + 2);
        slopes(m, 0.275f, 0.485f, 0.955f, 0.275f, 0.485f, 0.99f, 0, 0, v3(0, 0.97f, 0), PLASTERED(0xf8eab0));
        slopes(m, 0.275f, 0.485f, 0.955f, 0.26f, 0.47f, 0.95f, 0, 0, v3(0, 3, 0), PLASTERED(0xb0a070));
        inward_roof(m, 0.55f, 0.97f, 0.99f, 0.16f, 0.1f, 0.2f, 0.02f, seed + 5);
        settle(m, part, 0, 0.12f, 0, -0.27f);
        // the arcade along its foot, under a lean-to roof
        color_t wall = PLASTERED(color_vary(WALL, seed + 6, 0.03f)), pier = PLASTERED(0xb87c58), tile = TILED(TILE);
        mesh_box(m, 0.36f, 0, -0.76f, 0.57f, 0.37f, 0.42f, wall, wall);
        mesh_box(m, -0.1f, 0, 0.18f, 0.57f, 0.37f, 0.42f, wall, wall);
        for (int i = 0; i < 6; i++) {
            float s = 0.32f - 0.2f * i;
            arched(m, 1, 0.57f, 0, s, 0.015f, 0.2f, 0.066f, 0.008f, DARK);
            int old = mesh_set_detail(m, 1);
            hood(m, 1, 0.57f, 0, s, 0.2f, 0.07f, 0.02f, 0xf0dc9c);
            mesh_set_detail(m, old);
        }
        for (int i = 0; i < 7; i++) {
            if (i % 2 == 0) {
                float s = 0.42f - 0.2f * i + (i ? 0 : -0.02f);
                mesh_box(m, 0.57f, 0, s - 0.022f, 0.605f, 0.36f, s + 0.022f, pier, pier);
            }
        }
        vec3 in = v3(0, -2, 0);
        mesh_quad_out(m, v3(0.63f, 0.36f, 0.48f), v3(0.63f, 0.36f, -0.8f), v3(0.38f, 0.5f, -0.76f), v3(0.38f, 0.5f, 0.2f), in, tile);
        mesh_quad_out(m, v3(-0.12f, 0.36f, 0.48f), v3(0.63f, 0.36f, 0.48f), v3(0.38f, 0.5f, 0.2f), v3(-0.12f, 0.5f, 0.2f), in, tile);
        mesh_tri_out(m, v3(0.63f, 0.36f, -0.8f), v3(0.36f, 0.36f, -0.8f), v3(0.38f, 0.5f, -0.76f), v3(0.5f, 0.4f, 0), wall);
        mesh_quad_out(m, v3(0.63f, 0.36f, 0.48f), v3(0.63f, 0.36f, -0.8f), v3(0.57f, 0.35f, -0.76f), v3(0.57f, 0.35f, 0.42f), v3(0.6f, 3, 0), color_scale(TILE, 0.4f));
        mesh_quad_out(m, v3(-0.12f, 0.36f, 0.48f), v3(0.63f, 0.36f, 0.48f), v3(0.57f, 0.35f, 0.42f), v3(-0.12f, 0.35f, 0.42f), v3(0, 3, 0.45f), color_scale(TILE, 0.4f));
        // the outside stairs up to the door of the front wing
        mesh_box(m, -0.12f, 0, 0.42f, 0.0f, 0.33f, 0.72f, ROCKY(0xb0b084), ROCKY(0xf0ecd0));
        steps(m, 0.52f, 0.58f, EAST, 0.26f, 0.52f, 0.01f, 0.33f, 9, seed);
        stone_block(m, -0.72f, 0.78f, 0.0f, 0.86f, 0, 0.36f, 0xc4c490, seed + 7);
        settle(m, first, -0.36f, 1.0f, 0, 1.0f);
        return;
    }
    static const feature LOW[] = { { 0, 0.55f, 0.3f, 'n' }, { 0, 0.49f, 0.66f, 'r' }, { 0, 0.62f, 0.66f, 'r' }, { 1, 0.42f, 0.02f, 'D' }, { 1, 0.1f, 0.38f, 'r' }, { 1, 0.32f, 0.66f, 'r' }, { 1, -0.25f, 0.68f, 'r' }, { 1, -0.4f, 0.36f, 'n' },
        { 2, 0.5f, 0.66f, 'r' }, { 2, 0.1f, 0.66f, 'r' }, { 2, -0.4f, 0.66f, 'r' }, { 2, 0.2f, 0.3f, 'n' }, { 2, -0.2f, 0.02f, 'D' }, { 3, 0.3f, 0.66f, 'r' }, { 3, -0.2f, 0.66f, 'r' }, { 3, -0.4f, 0.3f, 'n' } };
    static const feature EASTW[] = { { 0, 0, 1.0f, 'o' }, { 1, 0.3f, 1.08f, 'r' }, { 1, -0.2f, 1.08f, 'r' }, { 3, 0.42f, 1.08f, 'n' } };
    static const feature NORTHW[] = { { 3, 0.02f, 1.0f, 'o' }, { 0, 0.18f, 1.1f, 'w' }, { 2, 0.4f, 1.08f, 'r' }, { 2, -0.1f, 1.08f, 'r' }, { 2, -0.45f, 1.08f, 'r' } };
    pavement(m, 1, seed);
    color_t wall = PLASTERED(color_vary(WALL, seed, 0.03f)), cornice = PLASTERED(0xeeda98), pink = PLASTERED(0xc4625a), pier = PLASTERED(0xc49a6c);
    color_t white = PATTERN_COLOR(PATTERN_PAVING, 0xfaf4e2);
    // the body of the house; its left front is open: piers with a loggia over them
    int first = m->count;
    walls(m, 1.66f, 1.2f, 0, 0.98f, WALL, LOW, COUNT(LOW), seed);
    settle(m, first, 0, 0.89f, 0, 0.7f);
    first = m->count;
    walls(m, 0.5f, 0.34f, 0, 0.98f, WALL, 0, 0, seed + 1);
    for (int i = 0; i < 3; i++) {
        feature f = LOW[i];
        f.s -= 0.58f;
        put(m, 0.25f, 0.17f, &f);
    }
    hood(m, 0, 0.25f, 0.17f, -0.02f, 0.5f, 0.12f, 0.04f, BRICK_RED);
    settle(m, first, 0, 1.47f, 0, 1.46f);
    mesh_flat(m, 0.06f, 1.3f, 1.22f, 1.66f, 0.016f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    on_wall(m, 0, 0, 1.302f, 0.64f, 0.56f, 0.014f, 0.48f, 0, PLASTERED(0x8a6a4c));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        arched(m, 0, 0, 1.302f, 0.28f + 0.36f * i, 0.014f, 0.24f, 0.1f, 0.004f, DARK);
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < 4; i++) {
        float x = 0.09f + 0.36f * i;
        mesh_box(m, x - 0.032f, 0, 1.56f, x + 0.032f, 0.42f, 1.63f, pier, pier);
        mesh_box(m, x - 0.045f, 0.3f, 1.55f, x + 0.045f, 0.33f, 1.64f, cornice, cornice);
    }
    // flat arches of pink stone from pier to pier
    for (int i = 0; i < 3; i++) {
        float x0 = 0.09f + 0.36f * i;
        for (int k = 0; k < 6; k++) {
            float t0 = k / 6.0f, t1 = (k + 1) / 6.0f, y0 = 0.33f + 0.1f * sinf((float) M_PI * t0), y1 = 0.33f + 0.1f * sinf((float) M_PI * t1);
            vec3 a = v3(x0 + 0.36f * t0, y0, 1.635f), b = v3(x0 + 0.36f * t1, y1, 1.635f);
            mesh_quad_out(m, a, b, v3(b.x, b.y + 0.045f, b.z), v3(a.x, a.y + 0.045f, a.z), v3(a.x, 0.4f, 0), pink);
            mesh_quad_out(m, v3(a.x, a.y + 0.045f, 1.63f), v3(b.x, b.y + 0.045f, 1.63f), v3(b.x, 0.5f, 1.63f), v3(a.x, 0.5f, 1.63f), v3(a.x, 0.4f, 0), wall);
            mesh_quad_out(m, a, b, v3(b.x, b.y, 1.56f), v3(a.x, a.y, 1.56f), v3(a.x, 3, 1.6f), color_scale(0xc4625a, 0.6f));
        }
    }
    mesh_box(m, 0.05f, 0.48f, 1.3f, 1.23f, 0.52f, 1.65f, cornice, white);
    on_wall(m, 0, 0, 1.302f, 0.64f, 0.58f, 0.52f, 0.9f, 0, PLASTERED(0x6a5238));
    for (int i = 0; i < 9; i++) {
        float x = 0.09f + 0.137f * i;
        shape_column(m, x, 1.6f, 0.52f, 0.88f, 0.021f, COLUMN_DORIC, i % 4 ? 0xe8d8a4 : 0xc89c70);
        if (i < 8) {
            old = mesh_set_detail(m, 1);
            arched(m, 0, 0, 1.302f, x + 0.068f, 0.55f, 0.74f, 0.034f, 0.004f, WINDOW_GLASS);
            shape_barrel(m, x + 0.068f, 1.61f, 0.52f, 0.02f, 0.075f, 0xf0e4bc);
            mesh_set_detail(m, old);
        }
    }
    // the attic of the loggia under the roof garden
    mesh_box(m, 0.05f, 0.88f, 1.3f, 1.23f, 0.98f, 1.64f, wall, white);
    mesh_box(m, 0.03f, 0.94f, 1.28f, 1.75f, 0.975f, 1.665f, cornice, white);
    mesh_box(m, 1.215f, 0, 1.3f, 1.255f, 0.98f, 1.66f, PLASTERED(0x5c4a38), PLASTERED(0x5c4a38));
    old = mesh_set_detail(m, 1);
    on_wall(m, 0, 0, 1.64f, 0.64f, 0.58f, 0.9f, 0.915f, 0.004f, BRICK_RED);
    on_wall(m, 0, 0, 1.63f, 1.5f, 0.24f, 0.9f, 0.915f, 0.004f, BRICK_RED);
    on_wall(m, 1, 1.72f, 0, 0.86f, 0.76f, 0.9f, 0.915f, 0.004f, BRICK_RED);
    mesh_set_detail(m, old);
    mesh_flat(m, 0.07f, 0.12f, 0.74f, 1.62f, 0.984f, white);
    mesh_flat(m, 0.74f, 1.14f, 1.7f, 1.62f, 0.984f, white);
    // parapet
    mesh_box(m, 0.04f, 0.98f, 0.62f, 0.075f, 1.03f, 1.65f, cornice, white);
    mesh_box(m, 0.04f, 0.98f, 1.62f, 1.73f, 1.03f, 1.655f, cornice, white);
    // two wings round a court whose roofs slope inwards
    first = m->count;
    walls(m, 0.5f, 1.2f, 0.96f, 1.26f, WALL, EASTW, COUNT(EASTW), seed + 2);
    tiles(m, 0.5f, 1.2f, 1.26f, 0.19f, SHAPE_ROOF_GABLE_Z, 0.04f, TILE, seed + 4);
    settle(m, first, 0, 1.47f, 0, 0.7f);
    first = m->count;
    walls(m, 1.34f, 0.5f, 0.96f, 1.27f, WALL, NORTHW, COUNT(NORTHW), seed + 3);
    tiles(m, 1.34f, 0.5f, 1.27f, 0.19f, SHAPE_ROOF_GABLE_X, 0.04f, TILE, seed + 5);
    settle(m, first, 0, 1.05f, 0, 0.35f);
    // the court: its roofs fall from the walls of the wings into an opening, level with the terrace on the other sides
    const vec3 edge[4] = { v3(0.74f, 1.12f, 0.6f), v3(1.22f, 1.2f, 0.6f), v3(1.22f, 1.12f, 1.14f), v3(0.74f, 0.985f, 1.14f) };
    const vec3 hole[4] = { v3(0.96f, 0.9f, 0.86f), v3(1.12f, 0.9f, 0.86f), v3(1.12f, 0.9f, 1.02f), v3(0.96f, 0.9f, 1.02f) };
    for (int i = 0; i < 4; i++) {
        int k = (i + 1) & 3;
        mesh_quad_out(m, edge[i], edge[k], hole[k], hole[i], v3(0.98f, -5, 0.87f), TILED(color_vary(TILE, seed + 6 + (unsigned int) i, 0.05f)));
        // what shows of it above the terrace
        mesh_quad_out(m, edge[i], edge[k], v3(edge[k].x, 0.97f, edge[k].z), v3(edge[i].x, 0.97f, edge[i].z), v3(0.98f, 1, 0.87f), wall);
    }
    mesh_flat(m, 0.96f, 0.86f, 1.12f, 1.02f, 0.902f, DARK);
    roof_tree(m, 0.24f, 0.98f, 1.42f, 0.4f, 0.17f, seed);
    roof_tree(m, 0.6f, 0.98f, 1.46f, 0.32f, 0.15f, seed + 1);
    roof_tree(m, 0.22f, 0.98f, 0.98f, 0.34f, 0.14f, seed + 2);
    // rough stones heaped against the right side, higher towards the back
    old = mesh_set_detail(m, 0);
    for (int i = 0; i < 9; i++) {
        float z = 0.1f + 0.1f * i, h = 0.5f - 0.052f * i;
        stone_block(m, 1.74f, z - 0.05f, 1.93f - 0.01f * (i & 1), z + 0.05f, 0, h, 0x9c9c74, seed + 20 + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

void models_insula(mesh *m, int level, int picture, unsigned int seed)
{
    if (level <= 9) {
        if (picture <= 3) {
            single_insula(m, picture, seed);
        } else if (picture == 4) {
            four_small_insulae(m, seed);
        } else {
            four_medium_insulae(m, seed);
        }
    } else if (picture <= 1) {
        large_insula(m, picture, seed);
    } else {
        grand_insula(m, picture, seed);
    }
}
