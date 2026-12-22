// The five workshops (2 by 2 tiles) and what moves in them

#include "models.h"
#include "models_dwellings.h"
#include "models_person.h"
#include "models_yards.h"

#define PI_F 3.14159265f

// ---------------------------------------------------------------------------------------------
// Shared parts

/** Box in one tone, its top a little lighter */
void box(mesh *m, float x0, float y0, float z0, float x1, float y1, float z1, color_t c)
{
    mesh_box(m, x0, y0, z0, x1, y1, z1, c, color_scale(c, 1.08f));
}

void disc(mesh *m, float x, float y, float z, float r, int n, color_t c)
{
    for (int i = 0; i < n; i++) {
        float a0 = 2 * PI_F * i / n, a1 = 2 * PI_F * (i + 1) / n;
        mesh_tri_out(m, v3(x, y, z), v3(x + r * cosf(a0), y, z + r * sinf(a0)), v3(x + r * cosf(a1), y, z + r * sinf(a1)), v3(x, y - 1, z), c);
    }
}

/** Tiled roof over a building w by len round the origin */
void roof(mesh *m, float w, float len, float y, float rise, shape_roof_type type, float over, color_t gable, unsigned int seed)
{
    shape_roof(m, -w / 2, -len / 2, w / 2, len / 2, y, rise, type, over, TILED(color_vary(TILE, seed, 0.03f)), PLASTERED(gable));
}

/** Tiled roof that slopes one way: from (x0, z0)-(x1, z0) at height y0 down to z1 at y1 */
void pent(mesh *m, float x0, float x1, float z0, float z1, float y0, float y1, color_t c)
{
    const float t = 0.022f, my = (y0 + y1) / 2 - 0.3f, mz = (z0 + z1) / 2;
    vec3 a = v3(x0, y0, z0), b = v3(x1, y0, z0), e = v3(x1, y1, z1), f = v3(x0, y1, z1), up = v3(0, t, 0), in = v3((x0 + x1) / 2, my, mz);
    mesh_quad_out(m, v3_add(a, up), v3_add(b, up), v3_add(e, up), v3_add(f, up), in, TILED(c));
    color_t under = TIMBER(0x5c4028);
    mesh_quad_out(m, a, b, e, f, v3(in.x, my + 2, mz), under);
    mesh_quad_out(m, f, e, v3_add(e, up), v3_add(f, up), v3(in.x, y1, z0), color_scale(c, 0.8f));
    mesh_quad_out(m, a, f, v3_add(f, up), v3_add(a, up), v3(x1, my, mz), color_scale(c, 0.7f));
    mesh_quad_out(m, b, e, v3_add(e, up), v3_add(b, up), v3(x0, my, mz), color_scale(c, 0.7f));
    mesh_quad_out(m, a, b, v3_add(b, up), v3_add(a, up), v3(in.x, y0, z1), color_scale(c, 0.7f));
}

/**
 * Tiled roof over an L: the main part from (x0, z0) to (x2, z1), its ridge along x, and a wing (x0..x1) forward to z2, with
 * a hip over the outer corner and a valley in the inner one
 */
static void corner_roof(mesh *m, float x0, float x1, float x2, float z0, float z1, float z2, float y, float rise, color_t c, color_t gable)
{
    const float o = 0.05f, t = 0.024f, xr = (x0 + x1) / 2, zr = (z0 + z1) / 2, low = y - o * rise / (zr - z0), top = y + rise;
    vec3 ridge = v3(xr, top, zr), east = v3(x2 + o, top, zr), south = v3(xr, top, z2 + o);
    vec3 nw = v3(x0 - o, low, z0 - o), ne = v3(x2 + o, low, z0 - o), se = v3(x2 + o, low, z1 + o), inner = v3(x1 + o, low, z1 + o);
    vec3 sw = v3(x0 - o, low, z2 + o), sm = v3(x1 + o, low, z2 + o), up = v3(0, t, 0);
    const vec3 slope[4][4] = { { nw, ne, east, ridge }, { inner, se, east, ridge }, { nw, sw, south, ridge }, { inner, sm, south, ridge } };
    for (int i = 0; i < 4; i++) {
        const vec3 *p = slope[i];
        vec3 mid = v3_scale(v3_add(v3_add(p[0], p[1]), v3_add(p[2], p[3])), 0.25f);
        mesh_quad_out(m, v3_add(p[0], up), v3_add(p[1], up), v3_add(p[2], up), v3_add(p[3], up), v3(mid.x, -2, mid.z), TILED(c));
        mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(mid.x, 5, mid.z), TIMBER(0x5c4028));
        // the edge of the eaves and of the gable
        for (int k = 0; k < 2; k++) {
            mesh_quad_out(m, p[k], p[k + 1], v3_add(p[k + 1], up), v3_add(p[k], up), v3(xr + (k || i == 1 ? 0.1f : 0), p[k].y, zr), color_scale(c, 0.72f));
        }
    }
    mesh_tri_out(m, v3(x2, y, z0), v3(x2, y, z1), v3(x2, top, zr), v3(0, y, zr), gable);
    mesh_tri_out(m, v3(x0, y, z2), v3(x1, y, z2), v3(xr, top, z2), v3(xr, y, 0), gable);
    color_t cap = color_scale(c, 0.8f);
    vec3 lift = v3(0, t + 0.004f, 0);
    decor_board(m, v3_add(ridge, lift), v3_add(east, lift), 0.04f, 0.022f, cap);
    decor_board(m, v3_add(ridge, lift), v3_add(south, lift), 0.04f, 0.022f, cap);
    decor_board(m, v3_add(nw, lift), v3_add(ridge, lift), 0.04f, 0.018f, cap);
}

/** Wooden tub with staves, hoops and an open top */
void tub(mesh *m, float x, float y, float z, float r0, float r1, float h, float bottom, int n, color_t c, unsigned int seed)
{
    const float thick = r1 * 0.09f;
    vec3 mid = v3(x, y + h / 2, z);
    for (int i = 0; i < n; i++) {
        float a0 = 2 * PI_F * i / n, a1 = 2 * PI_F * (i + 1) / n, c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
        color_t tone = color_vary(c, seed + (unsigned int) i, 0.1f);
        vec3 a = v3(x + r0 * c0, y, z + r0 * s0), b = v3(x + r0 * c1, y, z + r0 * s1);
        vec3 d = v3(x + r1 * c0, y + h, z + r1 * s0), e = v3(x + r1 * c1, y + h, z + r1 * s1);
        float q = r1 - thick, p = r0 + (r1 - r0) * bottom / h - thick;
        vec3 f = v3(x + q * c0, y + h, z + q * s0), g = v3(x + q * c1, y + h, z + q * s1);
        vec3 i0 = v3(x + p * c0, y + bottom, z + p * s0), i1 = v3(x + p * c1, y + bottom, z + p * s1);
        mesh_quad_out(m, a, b, e, d, mid, TIMBER(tone));
        mesh_quad_out(m, d, e, g, f, v3(x, y, z), TIMBER(color_scale(tone, 1.25f)));
        mesh_quad_out(m, i0, i1, g, f, v3_add(v3_scale(v3_sub(a, v3(x, y, z)), 4), mid), TIMBER(color_scale(tone, 0.82f)));
    }
    disc(m, x, y + bottom, z, r1, n, TIMBER(color_scale(c, 0.7f)));
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 2; k++) {
        float at = k ? 0.8f : 0.26f, r = r0 + (r1 - r0) * at + 0.005f;
        float hr[] = { r, r + (r1 - r0) * 0.08f }, hh[] = { 0, h * 0.08f };
        shape_lathe(m, x, y + h * at, z, hr, hh, 2, n, 0x35281e, 0);
    }
    mesh_set_detail(m, old);
}

/** Closed barrel standing on its end */
void cask(mesh *m, float x, float y, float z, float r, float h, unsigned int seed)
{
    color_t c = color_vary(0x8e4a28, seed, 0.05f);
    float pr[] = { r * 0.84f, r, r, r * 0.84f, r * 0.72f }, ph[] = { 0, h * 0.35f, h * 0.65f, h, h * 0.97f };
    shape_lathe(m, x, y, z, pr, ph, 5, 14, TIMBER(c), 2);
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 2; k++) {
        float hr[] = { r * 0.985f + 0.003f, r * 0.985f + 0.003f }, hh[] = { 0, h * 0.07f };
        shape_lathe(m, x, y + h * (k ? 0.7f : 0.22f), z, hr, hh, 2, 14, 0x46301f, 0);
    }
    mesh_set_detail(m, old);
}

/** Pot or amphora: slim = 0 for a round pot, 1 for a tall jar; a painted band unless paint is 0; two handles */
void pot(mesh *m, float x, float y, float z, float h, float r, int slim, color_t c, color_t paint)
{
    float wide = slim ? 0.62f : 0.45f;
    float pr[] = { r * 0.5f, r * 0.86f, r, r * 0.84f, r * 0.46f, r * 0.42f, r * 0.72f, r * 0.55f };
    float ph[] = { 0, h * wide * 0.45f, h * wide * 0.85f, h * wide * 1.2f, h * 0.82f, h * 0.9f, h * 0.99f, h };
    shape_lathe(m, x, y, z, pr, ph, 8, 12, c, 0);
    disc(m, x, y + h * 0.995f, z, r * 0.52f, 10, DARK);
    int old = mesh_set_detail(m, 1);
    if (paint) {
        float hr[] = { r * 1.015f, r * 0.96f }, hh[] = { 0, h * 0.14f };
        shape_lathe(m, x, y + h * wide * 0.8f, z, hr, hh, 2, 12, paint, 0);
    }
    for (int k = -1; k <= 1; k += 2) {
        const vec3 p[4] = { v3(x + k * r * 0.78f, y + h * wide * 1.24f, z), v3(x + k * r * 1.05f, y + h * 0.84f, z),
            v3(x + k * r * 0.85f, y + h * 0.95f, z), v3(x + k * r * 0.5f, y + h * 0.93f, z) };
        const float w = r * 0.1f, pr2[4] = { w, w, w, w };
        person_tube(m, p, pr2, 4, 5, c);
    }
    mesh_set_detail(m, old);
}

/** Dry stone wall along the points (x, z): a rough core with lighter stones on its faces and its top */
void stone_wall(mesh *m, const float (*pt)[2], int count, float width, float y, float h, color_t c, unsigned int seed)
{
    for (int i = 0; i + 1 < count; i++) {
        float dx = pt[i + 1][0] - pt[i][0], dz = pt[i + 1][1] - pt[i][1], len = sqrtf(dx * dx + dz * dz), yaw = atan2f(-dz, dx);
        int first = m->count, n = (int) (len / 0.085f) + 1, rows = (int) (h / 0.045f) + 1;
        box(m, -len / 2 - width * 0.3f, y, -width * 0.42f, len / 2 + width * 0.3f, y + h * 0.95f, width * 0.42f, ROCKY(color_scale(c, 0.8f)));
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < rows; k++) {
            for (int q = 0; q < n; q++) {
                unsigned int s = seed + (unsigned int) (i * 97 + k * 31 + q);
                float a = -len / 2 + len * (q + (k & 1 ? 0.45f : 0) + 0.1f * rnd(s, 1)) / n, b = a + len / n * (0.84f + 0.1f * rnd(s, 2));
                float y0 = y + h * k / rows, y1 = y0 + h / rows * (0.86f + (k + 1 == rows ? 0.35f * rnd(s, 3) : 0));
                float d = width / 2 * (0.94f + 0.16f * rnd(s, 4));
                box(m, a, y0, -d, fminf(b, len / 2 + width * 0.35f), y1, d, ROCKY(color_vary(c, s, 0.13f)));
            }
        }
        mesh_set_detail(m, old);
        settle(m, first, yaw, (pt[i][0] + pt[i + 1][0]) / 2, 0, (pt[i][1] + pt[i + 1][1]) / 2);
    }
}

/** Yard of trodden earth with grass round its edge and pebbles */
void yard(mesh *m, color_t earth, unsigned int seed)
{
    mesh_flat(m, 0.01f, 0.01f, 1.99f, 1.99f, 0.003f, TURFED(TURF));
    patch(m, 1, 0.005f, 1, 1.12f, 1.12f, 22, SANDY(color_scale(earth, 0.94f)), seed);
    worn(m, 1.2f, 1.3f, 0.66f, 0.6f, earth, seed + 1);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 16; i++) {
        float x = 0.08f + 1.84f * rnd(seed + 2, i), z = 0.08f + 1.84f * rnd(seed + 3, i);
        rock(m, x, 0.006f, z, 0.012f + 0.012f * rnd(seed + 4, i), 0.012f, ROCKY(color_vary(0xc8b890, seed + (unsigned int) i, 0.1f)), seed + (unsigned int) i);
    }
    for (int i = 0; i < 26; i++) {
        // tufts of grass creep in from the edge
        float s = 0.04f + 1.92f * rnd(seed + 5, i), d = 0.03f + 0.06f * rnd(seed + 6, i), x = i & 1 ? s : (i & 2 ? d : 2 - d), z = i & 1 ? (i & 2 ? d : 2 - d) : s;
        for (int k = 0; k < 3; k++) {
            float a = 6.283f * rnd(seed + 7, i * 3 + k), w = 0.012f;
            vec3 tip = v3(x + 0.02f * cosf(a), 0.05f, z + 0.02f * sinf(a)), l = v3(x - w * sinf(a), 0.003f, z + w * cosf(a)), r = v3(x + w * sinf(a), 0.003f, z - w * cosf(a));
            mesh_tri_out(m, l, r, tip, v3(x - cosf(a), 0, z - sinf(a)), 0x6c8c34);
            mesh_tri_out(m, l, r, tip, v3(x + cosf(a), 0.2f, z + sinf(a)), 0x567428);
        }
    }
    mesh_set_detail(m, old);
}

/** Loose rubble stones in a plastered wall, as in the picture's rough masonry */
void rubble(mesh *m, int face, float hw, float hl, float y0, float y1, int count, color_t c, unsigned int seed)
{
    float side = face & 1 ? hl : hw;
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float w = 0.018f + 0.026f * rnd(seed, i), h = 0.014f + 0.018f * rnd(seed + 1, i);
        float s = (2 * rnd(seed + 2, i) - 1) * (side - w), y = y0 + (y1 - y0 - h) * rnd(seed + 3, i);
        on_wall(m, face, hw, hl, s, w, y, y + h, 0.0035f, ROCKY(color_vary(c, seed + (unsigned int) i, 0.16f)));
    }
    mesh_set_detail(m, old);
}

/** Corner stones up an edge of a building w by len: corner 0 = front right, 1 = back right, 2 = back left, 3 = front left */
void quoins(mesh *m, int corner, float hw, float hl, float y0, float y1, color_t c, unsigned int seed)
{
    float sx = corner == 0 || corner == 1 ? 1 : -1, sz = corner == 0 || corner == 3 ? 1 : -1;
    int n = (int) ((y1 - y0) / 0.055f), old = mesh_set_detail(m, 1);
    for (int i = 0; i < n; i++) {
        float a = y0 + (y1 - y0) * i / n, b = a + (y1 - y0) / n * 0.9f, lx = i & 1 ? 0.055f : 0.085f, lz = i & 1 ? 0.085f : 0.055f, d = 0.007f;
        float x0 = sx * (hw - lx), x1 = sx * (hw + d), z0 = sz * (hl - lz), z1 = sz * (hl + d);
        box(m, fminf(x0, x1), a, fminf(z0, z1), fmaxf(x0, x1), b, fmaxf(z0, z1), ROCKY(color_vary(c, seed + (unsigned int) i, 0.08f)));
    }
    mesh_set_detail(m, old);
}

/** Small dark window with a sill in the given colour */
void opening(mesh *m, int face, float hw, float hl, float s, float y, float half, float h, color_t sill)
{
    on_wall(m, face, hw, hl, s, half, y, y + h, 0.006f, WINDOW);
    int old = mesh_set_detail(m, 1);
    on_wall(m, face, hw, hl, s, half + 0.009f, y - 0.006f, y + h + 0.008f, 0.004f, color_scale(sill, 0.7f));
    on_wall(m, face, hw, hl, s - half * 0.5f, half * 0.5f, y, y + h, 0.0075f, 0x201a16);
    on_wall(m, face, hw, hl, s, half + 0.018f, y - 0.028f, y - 0.003f, 0.02f, sill);
    mesh_set_detail(m, old);
}

/** Small windows on the walls: which face, and where along it */
void openings(mesh *m, float hw, float hl, const float (*at)[2], int count, float y, color_t sill)
{
    for (int i = 0; i < count; i++) {
        opening(m, (int) at[i][0], hw, hl, at[i][1], y, 0.028f, 0.095f, sill);
    }
}

/** Door of upright boards with a lintel */
void boarded(mesh *m, int face, float hw, float hl, float s, float y, float half, float h, color_t c, color_t lintel)
{
    on_wall(m, face, hw, hl, s, half, y, y + h, 0.006f, TIMBER(c));
    int old = mesh_set_detail(m, 1), n = (int) (half / 0.02f) + 1;
    for (int i = 0; i <= n; i++) {
        on_wall(m, face, hw, hl, s - half + 2 * half * i / n, 0.002f, y, y + h, 0.0075f, color_scale(c, 0.5f));
    }
    on_wall(m, face, hw, hl, s, half + 0.02f, y + h, y + h + 0.025f, 0.012f, lintel);
    mesh_set_detail(m, old);
}

/** A few planks side by side from a to b, flat */
void planks(mesh *m, vec3 a, vec3 b, vec3 aside, int n, float w, color_t c, unsigned int seed)
{
    for (int i = 0; i < n; i++) {
        vec3 d = v3_scale(aside, i - (n - 1) / 2.0f);
        decor_board(m, v3_add(a, d), v3_add(b, d), w, 0.014f, TIMBER(color_vary(c, seed + (unsigned int) i, 0.09f)));
    }
}

/** Roof that bends down to its eaves, ridge along z, over a building w by len round the origin; ribs: how many run down each side */
void bowed_roof(mesh *m, float w, float len, float y, float rise, float over, color_t cover, color_t gable, int ribs, unsigned int seed)
{
    enum { N = 4 };
    const float hw = w / 2, hl = len / 2, f = hl + over, t = 0.022f, a = hw + over;
    const color_t edge = color_scale(cover, 0.72f);
    vec3 p[N + 1];
    for (int i = 0; i <= N; i++) {
        float u = i / (float) N;
        p[i] = v3(a * (1 - u), y - 0.018f + (rise + 0.018f) * (1.35f * u - 0.35f * u * u), 0);
    }
    for (int k = -1; k <= 1; k += 2) {
        for (int i = 0; i < N; i++) {
            vec3 q = p[i], r = p[i + 1];
            mesh_quad_out(m, v3(k * q.x, q.y + t, -f), v3(k * q.x, q.y + t, f), v3(k * r.x, r.y + t, f), v3(k * r.x, r.y + t, -f), v3(0, y - 1, 0), cover);
            mesh_quad_out(m, v3(k * q.x, q.y, -f), v3(k * q.x, q.y, f), v3(k * r.x, r.y, f), v3(k * r.x, r.y, -f), v3(0, y + 2, 0), 0x6c5038);
            for (int e = -1; e <= 1; e += 2) {
                mesh_quad_out(m, v3(k * q.x, q.y, e * f), v3(k * r.x, r.y, e * f), v3(k * r.x, r.y + t, e * f), v3(k * q.x, q.y + t, e * f), v3(0, y, 0), edge);
                mesh_quad_out(m, v3(k * q.x * hw / a, y - 0.02f, e * hl), v3(k * r.x * hw / a, y - 0.02f, e * hl), v3(k * r.x * hw / a, r.y + 0.004f, e * hl), v3(k * q.x * hw / a, q.y + 0.004f, e * hl),
                    v3(0, y, 0), gable);
            }
        }
        mesh_quad_out(m, v3(k * a, p[0].y, -f), v3(k * a, p[0].y, f), v3(k * a, p[0].y + t, f), v3(k * a, p[0].y + t, -f), v3(0, y, 0), edge);
    }
    decor_beam(m, v3(0, y + rise + t, -f), v3(0, y + rise + t, f), 0.017f, color_scale(cover, 0.85f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < ribs; i++) {
        float z = -f + 2 * f * (i + 0.5f) / ribs;
        color_t c = color_vary(color_scale(cover, 1.12f), seed + (unsigned int) i, 0.1f);
        for (int k = -1; k <= 1; k += 2) {
            for (int j = 0; j < N; j++) {
                decor_beam(m, v3(k * p[j].x, p[j].y + t, z), v3(k * p[j + 1].x, p[j + 1].y + t, z), 0.0075f, c);
            }
        }
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Wine: a long rubble house, half of it an open store, and the treading vat on its timber stage

#define VAT_X 0.6f
#define VAT_Z 1.47f
#define VAT_Y 0.28f
#define VAT_R 0.36f
#define MUST_X 1.18f
#define MUST_Z 1.48f

void models_wine_workshop(mesh *m, unsigned int seed)
{
    yard(m, 0xb89c68, seed);
    const float hw = 0.86f, hl = 0.32f, eaves = 0.68f, div = 0.02f;
    const color_t lime = 0xf0e6bc, stone = 0xb8b08c;
    int first = m->count;
    // the closed half on the right
    float cw = hw - div;
    walls(m, cw, 2 * hl, 0, eaves, lime, 0, 0, seed + 1);
    for (int f = 0; f < 4; f++) {
        rubble(m, f, cw / 2, hl, 0.02f, eaves - 0.02f, f & 1 ? 22 : 30, stone, seed + 10 + (unsigned int) f);
        quoins(m, f, cw / 2, hl, 0, eaves, 0xd4caa0, seed + 20 + (unsigned int) f);
    }
    opening(m, 0, cw / 2, hl, -0.2f, 0.4f, 0.03f, 0.1f, 0xe8dfb8);
    opening(m, 0, cw / 2, hl, 0.16f, 0.4f, 0.03f, 0.1f, 0xe8dfb8);
    boarded(m, 0, cw / 2, hl, 0.17f, 0.04f, 0.062f, 0.2f, 0x8c3c1c, 0xd8cca0);
    opening(m, 1, cw / 2, hl, 0.02f, 0.4f, 0.03f, 0.1f, 0xc8bf98);
    opening(m, 2, cw / 2, hl, 0.05f, 0.4f, 0.03f, 0.1f, 0xe8dfb8);
    box(m, 0.07f, 0, hl, 0.27f, 0.035f, hl + 0.1f, ROCKY(0xe4dcb0));
    settle(m, first, 0, div + cw / 2, 0, 0);
    // the open store on the left: back and end wall, a corner pillar, a beam under the eaves
    int store = m->count;
    const float sx = -hw, wide = div + hw;
    box(m, sx, 0, -hl, div, eaves, -hl + 0.05f, PLASTERED(lime));
    box(m, sx, 0, -hl, sx + 0.05f, eaves, hl - 0.12f, PLASTERED(lime));
    box(m, sx, 0, hl - 0.1f, sx + 0.09f, eaves, hl, ROCKY(0xc4bc94));
    box(m, sx, eaves - 0.07f, hl - 0.06f, div, eaves, hl, TIMBER(0x5a3c24));
    mesh_flat(m, sx, -hl, div, hl, 0.008f, SANDY(0x7c6444));
    int inner = m->count;
    rubble(m, 2, wide / 2, hl, 0.02f, eaves - 0.02f, 30, stone, seed + 30);
    rubble(m, 3, wide / 2, hl, 0.02f, eaves - 0.02f, 18, stone, seed + 31);
    quoins(m, 2, wide / 2, hl, 0, eaves, 0xd4caa0, seed + 32);
    quoins(m, 3, wide / 2, hl, 0, eaves, 0xc8bf98, seed + 33);
    settle(m, inner, 0, (sx + div) / 2, 0, 0);
    // on the shelf a barrel and pale jars, below them more jars, and a heap under a white cloth
    box(m, sx + 0.05f, 0.29f, -hl + 0.05f, div, 0.315f, -0.06f, TIMBER(0x6e4a2c));
    for (int i = 0; i < 3; i++) {
        box(m, sx + 0.08f + 0.36f * i, 0, -0.1f, sx + 0.12f + 0.36f * i, 0.29f, -0.06f, TIMBER(0x5a3c24));
    }
    cask(m, -0.62f, 0.315f, -0.16f, 0.085f, 0.2f, seed + 40);
    pot(m, -0.42f, 0.315f, -0.16f, 0.24f, 0.075f, 1, 0xd8d0b4, 0);
    pot(m, -0.24f, 0.315f, -0.15f, 0.26f, 0.08f, 1, 0xe0d8bc, 0);
    pot(m, -0.08f, 0.315f, -0.17f, 0.22f, 0.07f, 1, 0xc8bea0, 0);
    pot(m, -0.16f, 0.008f, 0.12f, 0.3f, 0.09f, 1, 0xdcd4b8, 0);
    pot(m, -0.34f, 0.008f, 0.02f, 0.26f, 0.085f, 1, 0xccc2a4, 0);
    rock(m, -0.12f, 0.008f, 0.3f, 0.09f, 0.1f, CLOTH(0xf4f0e4), seed + 41);
    rock(m, -0.25f, 0.008f, 0.27f, 0.08f, 0.08f, CLOTH(0xe8e2d0), seed + 42);
    (void) store;
    roof(m, 2 * hw, 2 * hl, eaves, 0.26f, SHAPE_ROOF_GABLE_X, 0.055f, lime, seed + 2);
    settle(m, first, 0.14f, 0.96f, 0, 0.5f);

    // the stage: boards on heavy legs with a brace
    first = m->count;
    const float pw = 0.37f, pl = 0.28f;
    color_t wood = 0x8a4a2a;
    for (int i = 0; i < 9; i++) {
        float x0 = -pw + 2 * pw * i / 9;
        box(m, x0, VAT_Y - 0.03f, -pl - 0.012f * (i & 1), x0 + 2 * pw / 9 - 0.004f, VAT_Y, pl + 0.012f * (i % 3), TIMBER(color_vary(0xa85a34, seed + 50 + (unsigned int) i, 0.1f)));
    }
    box(m, -pw + 0.01f, VAT_Y - 0.085f, pl - 0.05f, pw - 0.01f, VAT_Y - 0.03f, pl - 0.01f, TIMBER(wood));
    box(m, -pw + 0.01f, VAT_Y - 0.085f, -pl + 0.01f, pw - 0.01f, VAT_Y - 0.03f, -pl + 0.05f, TIMBER(wood));
    for (int k = 0; k < 4; k++) {
        float x = (k & 1 ? 1 : -1) * (pw - 0.045f), z = (k & 2 ? 1 : -1) * (pl - 0.035f);
        box(m, x - 0.034f, 0, z - 0.034f, x + 0.034f, VAT_Y - 0.03f, z + 0.034f, TIMBER(color_scale(wood, 0.92f)));
    }
    decor_board(m, v3(-0.06f, VAT_Y - 0.06f, pl - 0.03f), v3(pw - 0.05f, 0.03f, pl - 0.03f), 0.04f, 0.05f, TIMBER(0xa0603c));
    decor_board(m, v3(pw - 0.04f, 0.06f, pl - 0.04f), v3(pw - 0.04f, VAT_Y - 0.06f, -pl + 0.06f), 0.05f, 0.04f, TIMBER(0x90522f));
    decor_board(m, v3(-pw + 0.04f, 0.06f, -pl + 0.04f), v3(-pw + 0.04f, VAT_Y - 0.06f, pl - 0.06f), 0.05f, 0.04f, TIMBER(0x90522f));
    // a ladder up its back
    for (int k = -1; k <= 1; k += 2) {
        decor_beam(m, v3(-0.24f + 0.06f * k, 0, -pl - 0.2f), v3(-0.24f + 0.06f * k, VAT_Y + 0.06f, -pl - 0.01f), 0.011f, TIMBER(0x8a5a34));
    }
    for (int i = 1; i < 5; i++) {
        float f = i / 5.0f;
        decor_beam(m, v3(-0.3f, (VAT_Y + 0.06f) * f, -pl - 0.2f + 0.19f * f), v3(-0.18f, (VAT_Y + 0.06f) * f, -pl - 0.2f + 0.19f * f), 0.008f, TIMBER(0xa06a40));
    }
    settle(m, first, 0.27f, 0.48f, 0, 1.56f);
    tub(m, VAT_X, VAT_Y, VAT_Z, 0.31f, VAT_R, 0.27f, 0.05f, 30, 0x86482a, seed + 60);
    // the spout from the vat to the tub that takes the must
    const vec3 spout[2] = { v3(VAT_X + 0.3f, VAT_Y + 0.09f, VAT_Z), v3(1.1f, VAT_Y + 0.03f, MUST_Z) };
    const float sr[2] = { 0.032f, 0.03f };
    person_tube(m, spout, sr, 2, 8, 0xd89878);
    tub(m, MUST_X, 0.006f, MUST_Z, 0.175f, 0.2f, 0.26f, 0.05f, 20, 0x80442a, seed + 61);
    // vine leaves, red and yellow, by the door
    int old = mesh_set_detail(m, 1);
    patch(m, 1.5f, 0.0085f, 1.0f, 0.2f, 0.12f, 9, SANDY(0xc88a50), seed + 5);
    for (int i = 0; i < 34; i++) {
        static const color_t LEAVES[4] = { 0xd8401c, 0xe89028, 0xe8c84c, 0x9c4424 };
        float a = 6.283f * rnd(seed + 6, i), r = sqrtf(rnd(seed + 7, i)), x = 1.46f + 0.27f * r * cosf(a), z = 1.02f + 0.17f * r * sinf(a);
        patch(m, x, 0.011f + 0.0004f * i, z, 0.016f, 0.013f, 5, LEAVES[i & 3], seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
    pot(m, 1.86f, 0.006f, 0.98f, 0.2f, 0.06f, 1, 0xc4683a, 0);
    pot(m, 1.74f, 0.006f, 1.03f, 0.18f, 0.055f, 1, 0xb85c30, 0);
}

void models_wine_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        models_raw_material(m, RESOURCE_VINES, 5u);
    }
    if (!(state & MODEL_WORKING)) {
        return;
    }
    // stage 0-2: the vat is filled with grapes; 3-7: the must bubbles; 8-11: it is drained into the tub
    const int stage = (state >> 2) & 15;
    const float vx = VAT_X, vz = VAT_Z;
    float full = stage < 3 ? (stage + 1) / 3.0f : (stage < 8 ? 1 : 1 - (stage - 7) / 4.0f);
    float level = VAT_Y + 0.07f + 0.14f * full, wide = 0.285f + 0.035f * full;
    disc(m, vx, level, vz, wide, 20, PATTERN_COLOR(PATTERN_WATER, stage < 3 ? 0x6e2468 : 0xa83098));
    int old = mesh_set_detail(m, 1);
    if (stage < 3) {
        for (int i = 0; i < 60; i++) {
            float a = 2 * PI_F * rnd(30u, i), r = (wide - 0.03f) * sqrtf(rnd(50u, i)), b = 0.022f + 0.014f * rnd(51u, i);
            mesh_blob(m, vx + cosf(a) * r, level + 0.01f, vz + sinf(a) * r, b, b * 0.8f, b, i % 3 == 0 ? 0xb83aa0 : (i % 3 == 1 ? 0x7a2070 : 0x4e1648));
        }
    } else {
        for (int i = 0; i < 26; i++) {
            float f = t + rnd(61u, i);
            f -= floorf(f);
            float a = 2 * PI_F * rnd(62u, i), r = (wide - 0.035f) * sqrtf(rnd(63u, i)), b = 0.03f * sinf(PI_F * f);
            mesh_blob(m, vx + cosf(a) * r, level + b * 0.3f, vz + sinf(a) * r, b, b * 0.7f, b, (i % 3) ? 0xb440a4 : 0xd890c8);
        }
    }
    if (stage >= 3 && stage < 8) {
        for (int i = 0; i < 9; i++) {
            // flies
            float a = 2 * PI_F * ((i & 1 ? t : -t) + i / 9.0f), r = 0.1f + 0.025f * i, y = level + 0.16f + 0.05f * sinf(3 * a + i);
            mesh_blob(m, vx + cosf(a) * r, y, vz + sinf(a) * r, 0.006f, 0.005f, 0.006f, 0x1a1614);
        }
    }
    mesh_set_detail(m, old);
    float must = stage < 8 ? 0 : (stage - 7) / 4.0f;
    if (stage >= 8) {
        const float w = 0.013f + 0.003f * sinf(2 * PI_F * t), jr[4] = { w, w, w, w * 1.2f };
        const vec3 jet[4] = { v3(1.08f, VAT_Y + 0.035f, MUST_Z), v3(1.125f, VAT_Y + 0.02f, MUST_Z), v3(1.15f, 0.2f, MUST_Z), v3(1.16f, 0.06f, MUST_Z) };
        person_tube(m, jet, jr, 4, 6, 0xa82c90);
        disc(m, MUST_X, 0.065f + 0.15f * must, MUST_Z, 0.165f + 0.01f * must, 16, PATTERN_COLOR(PATTERN_WATER, 0xa82c90));
    }
}

// ---------------------------------------------------------------------------------------------
// Oil: a pink upper floor in an L on arches and posts, jars in its shade, and the screw press

#define PRESS_X 0.29f
#define PRESS_Z 1.63f
#define PRESS_Y 0.11f
#define BASIN_X 0.7f
#define BASIN_Z 1.63f

void models_oil_workshop(mesh *m, unsigned int seed)
{
    // yellow paving stones, laid across
    mesh_flat(m, 0.01f, 0.01f, 1.99f, 1.99f, 0.003f, SANDY(0x8c8040));
    int old = mesh_set_detail(m, 1);
    const int rows = 22, n = 11;
    for (int k = 0; k < rows; k++) {
        for (int i = 0; i < n; i++) {
            float d = 1.98f / n, x0 = 0.012f + d * (i + (k & 1 ? 0.5f : 0)), x1 = fminf(x0 + d - 0.012f, 1.988f), z0 = 0.012f + 1.98f * k / rows;
            unsigned int s = seed + (unsigned int) (k * n + i);
            float y = 0.007f + 0.004f * rnd(s, 1);
            mesh_flat(m, x0, z0, x1, z0 + 1.98f / rows - 0.012f, y, PATTERN_COLOR(PATTERN_STONE, color_vary(rnd(s, 2) < 0.12f ? 0xe8d040 : 0xe6dc88, s, 0.11f)));
        }
    }
    mesh_set_detail(m, old);

    const color_t pink = 0xf6d4cc, stone = 0x9c9c84;
    const float floor_y = 0.6f, top = 1.05f, back = 0.06f, front = 0.67f, wing = 1.22f, rise = 0.26f;
    const float x0 = 0.06f, x1 = 0.68f, x2 = 1.86f;
    // ground floor: stone at the back and the ends, open to the yard
    color_t rough = MASONRY(stone);
    box(m, x0, 0, back, x2, floor_y, back + 0.07f, rough);
    box(m, x0, 0, back, x0 + 0.06f, floor_y, wing - 0.02f, rough);
    box(m, x2 - 0.06f, 0, back, x2, floor_y, front, rough);
    mesh_quad_out(m, v3(x0, floor_y, back), v3(x2, floor_y, back), v3(x2, floor_y, front), v3(x0, floor_y, front), v3(1, 2, 0.4f), TIMBER(0x4a3626));
    mesh_quad_out(m, v3(x0, floor_y, front), v3(x1, floor_y, front), v3(x1, floor_y, wing), v3(x0, floor_y, wing), v3(0.4f, 2, 0.9f), TIMBER(0x4a3626));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float x = 0.2f + 0.19f * i;
        box(m, x, floor_y - 0.04f, back, x + 0.035f, floor_y, i < 3 ? wing : front, TIMBER(0x5c4028));
    }
    mesh_set_detail(m, old);
    mesh_flat(m, x0, back, x2, front, 0.013f, SANDY(0x8a7c4c));
    // the wing stands on an arch in front and another beside it
    shape_arcade(m, x0, wing - 0.09f, x1, wing, 0, floor_y, 0.09f, 1, 0.2f, MASONRY(0xb4b498));
    shape_arcade(m, x1 - 0.08f, front, x1, wing - 0.09f, 0, floor_y, 0.08f, 1, 0.12f, MASONRY(0xa4a48a));
    // the upper floor
    {
        int first = m->count;
        walls(m, x2 - x0, front - back, 0, top - floor_y, pink, 0, 0, seed + 1);
        static const float WINDOWS[6][2] = { { 0, -0.1f }, { 0, 0.52f }, { 1, 0 }, { 2, -0.5f }, { 2, 0 }, { 2, 0.5f } };
        openings(m, (x2 - x0) / 2, (front - back) / 2, WINDOWS, 6, 0.24f, 0xf4e8e0);
        // a pilaster in a deeper pink where the two halves of the front meet
        on_wall(m, 0, (x2 - x0) / 2, (front - back) / 2, 0.235f, 0.04f, 0, top - floor_y, 0.012f, PLASTERED(0xe8a89c));
        band(m, x2 - x0, front - back, -0.015f, 0.03f, 0.01f, PLASTERED(0xd8b0a4));
        settle(m, first, 0, (x0 + x2) / 2, floor_y, (back + front) / 2);
        first = m->count;
        walls(m, x1 - x0, wing - front + 0.1f, 0, top - floor_y, pink, 0, 0, seed + 2);
        opening(m, 0, (x1 - x0) / 2, (wing - front + 0.1f) / 2, -0.06f, 0.21f, 0.03f, 0.1f, 0xf4e8e0);
        opening(m, 3, (x1 - x0) / 2, (wing - front + 0.1f) / 2, 0.05f, 0.21f, 0.028f, 0.095f, 0xf4e8e0);
        band(m, x1 - x0, wing - front + 0.1f, -0.015f, 0.03f, 0.01f, PLASTERED(0xd8b0a4));
        settle(m, first, 0, (x0 + x1) / 2, floor_y, (wing + front - 0.1f) / 2);
        corner_roof(m, x0, x1, x2, back, front, wing, top, rise, color_vary(TILE, seed + 3, 0.03f), PLASTERED(0xf0ccc0));
    }
    // the little roof over the arcade and its white posts
    pent(m, x1, x2 + 0.03f, front, front + 0.15f, floor_y + 0.09f, floor_y - 0.02f, 0xd87040);
    box(m, x1, floor_y - 0.06f, front + 0.05f, x2, floor_y - 0.02f, front + 0.1f, TIMBER(0x5c4028));
    static const float POSTS[3] = { 0.74f, 1.27f, 1.82f };
    for (int i = 0; i < 3; i++) {
        float x = POSTS[i], z = front + 0.075f, h = floor_y - 0.06f;
        float pr[] = { 0.045f, 0.045f, 0.032f, 0.028f, 0.042f, 0.042f }, ph[] = { 0, 0.03f, 0.05f, h - 0.05f, h - 0.03f, h };
        shape_lathe(m, x, 0.008f, z, pr, ph, 6, 10, PLASTERED(0xf6f4f0), 0);
    }
    // jars: tall ones with a red band, a low one, a great one for the oil
    pot(m, 0.9f, 0.012f, 0.62f, 0.36f, 0.075f, 1, 0xece2c8, 0xd8301c);
    pot(m, 0.72f, 0.012f, 0.88f, 0.34f, 0.072f, 1, 0xe4dac0, 0xd8301c);
    pot(m, 0.8f, 0.012f, 1.07f, 0.17f, 0.085f, 0, 0xf0e6cc, 0);
    pot(m, 1.5f, 0.012f, 0.58f, 0.3f, 0.14f, 0, 0xf0dcb8, 0);
    pot(m, 1.12f, 0.012f, 0.3f, 0.32f, 0.075f, 1, 0xd8ceb4, 0xc02c1c);
    pot(m, 1.32f, 0.012f, 0.28f, 0.32f, 0.075f, 1, 0xd8ceb4, 0xc02c1c);
    pot(m, 1.68f, 0.012f, 0.3f, 0.26f, 0.12f, 0, 0xd8c8a4, 0);
    pot(m, 0.3f, 0.012f, 0.5f, 0.32f, 0.075f, 1, 0xd8ceb4, 0xc02c1c);
    pot(m, 0.48f, 0.012f, 0.42f, 0.26f, 0.12f, 0, 0xd8c8a4, 0);

    // the press: a boarded stone base, a stone drum and a timber frame that holds the screw
    int first = m->count;
    box(m, -0.24f, 0, -0.27f, 0.24f, 0.07f, 0.27f, ROCKY(0x8c8c8c));
    for (int i = 0; i < 6; i++) {
        float a = -0.25f + 0.5f * i / 6;
        box(m, a, 0.07f, -0.28f, a + 0.079f, PRESS_Y, 0.28f, TIMBER(color_vary(0x844a2c, seed + 70 + (unsigned int) i, 0.08f)));
    }
    float dr[] = { 0.155f, 0.16f, 0.15f, 0.158f, 0.15f, 0.158f, 0.155f, 0.125f, 0.12f }, dh[] = { 0, 0.05f, 0.056f, 0.062f, 0.116f, 0.122f, 0.18f, 0.18f, 0.14f };
    shape_lathe(m, 0, PRESS_Y, 0, dr, dh, 9, 16, ROCKY(0xa8a8a4), 0);
    disc(m, 0, PRESS_Y + 0.15f, 0, 0.125f, 14, 0x6a7034);
    for (int k = -1; k <= 1; k += 2) {
        box(m, -0.035f, PRESS_Y, k * 0.21f - 0.03f, 0.035f, 0.72f, k * 0.21f + 0.03f, TIMBER(0x6c4228));
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 2; i++) {
            // the ends of the cross beams stick out through the posts
            float y = i ? 0.67f : 0.42f;
            box(m, -0.05f, y - 0.032f, k * 0.27f - 0.03f, 0.05f, y + 0.032f, k * 0.27f + 0.03f, TIMBER(0x845234));
        }
        mesh_set_detail(m, old);
    }
    box(m, -0.045f, 0.635f, -0.27f, 0.045f, 0.705f, 0.27f, TIMBER(0x7a4a2e));
    box(m, -0.028f, 0.395f, -0.21f, -0.012f, 0.445f, 0.21f, TIMBER(0x5a3822));
    box(m, 0.045f, 0.395f, -0.21f, 0.06f, 0.445f, 0.21f, TIMBER(0x5a3822));
    // the old stone pier that one post leans on
    box(m, -0.09f, 0, -0.36f, 0.07f, 0.64f, -0.25f, MASONRY(0xc8c8b0));
    box(m, -0.1f, 0.64f, -0.37f, 0.08f, 0.665f, -0.24f, ROCKY(0xdcdcc8));
    settle(m, first, 0.35f, PRESS_X, 0.004f, PRESS_Z);
    // its lip and the copper basin
    decor_board(m, v3(PRESS_X + 0.13f, PRESS_Y + 0.15f, PRESS_Z), v3(0.55f, PRESS_Y + 0.09f, BASIN_Z), 0.075f, 0.022f, ROCKY(0xb4b4b0));
    decor_board(m, v3(PRESS_X + 0.13f, PRESS_Y + 0.165f, PRESS_Z - 0.035f), v3(0.55f, PRESS_Y + 0.105f, BASIN_Z - 0.035f), 0.012f, 0.03f, ROCKY(0xc4c4c0));
    decor_board(m, v3(PRESS_X + 0.13f, PRESS_Y + 0.165f, PRESS_Z + 0.035f), v3(0.55f, PRESS_Y + 0.105f, BASIN_Z + 0.035f), 0.012f, 0.03f, ROCKY(0xc4c4c0));
    float br[] = { 0.1f, 0.15f, 0.18f, 0.195f, 0.18f, 0.16f, 0.135f, 0.08f }, bh[] = { 0, 0.035f, 0.09f, 0.14f, 0.14f, 0.085f, 0.04f, 0.02f };
    shape_lathe(m, BASIN_X, 0.01f, BASIN_Z, br, bh, 8, 18, 0xa04e2a, 2);
}

void models_oil_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        models_raw_material(m, RESOURCE_OLIVES, 7u);
    }
    // the screw turns down on the olives and up again
    const int working = state & MODEL_WORKING;
    float down = working ? models_swing(t) : 0, turn = working ? down * 2 * PI_F * 1.5f : 0.4f, y = PRESS_Y + 0.31f - 0.12f * down;
    int first = m->count;
    float pr[] = { 0.034f, 0.034f }, ph[] = { 0, 0.52f };
    shape_lathe(m, 0, y, 0, pr, ph, 2, 10, TIMBER(0x4c4020), 2);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 34; i++) {
        // the thread of the screw
        float a = 2 * PI_F * i / 8, a1 = 2 * PI_F * (i + 1) / 8, b = y + 0.1f + 0.012f * i;
        decor_beam(m, v3(0.037f * cosf(a), b, 0.037f * sinf(a)), v3(0.037f * cosf(a1), b + 0.012f, 0.037f * sinf(a1)), 0.005f, 0x2e2816);
    }
    mesh_set_detail(m, old);
    // the bar it is turned with
    decor_beam(m, v3(-0.3f, y + 0.1f, 0), v3(0.3f, y + 0.1f, 0), 0.013f, 0xb4a43c);
    mesh_rotate(m, first, turn, 0, 0);
    // the press board
    float qr[] = { 0.118f, 0.122f, 0.122f, 0.118f }, qh[] = { 0, 0.005f, 0.035f, 0.04f };
    shape_lathe(m, 0, y - 0.03f, 0, qr, qh, 4, 14, TIMBER(0xc4805c), 3);
    settle(m, first, 0.35f, PRESS_X, 0.004f, PRESS_Z);
    if (!working) {
        return;
    }
    const float w = 0.006f + 0.01f * down, jr[3] = { w, w, w };
    const vec3 jet[3] = { v3(0.545f, PRESS_Y + 0.105f, BASIN_Z), v3(0.59f, PRESS_Y + 0.07f, BASIN_Z), v3(0.61f, 0.05f, BASIN_Z) };
    person_tube(m, jet, jr, 3, 6, 0xd8b830);
    // the basin fills, then it is emptied while the screw goes up for the last time
    float full = t < 0.92f ? t / 0.92f : 1 - (t - 0.92f) / 0.08f;
    disc(m, BASIN_X, 0.045f + 0.085f * full, BASIN_Z, 0.13f + 0.045f * full, 18, PATTERN_COLOR(PATTERN_WATER, 0xd8b02c));
}

// ---------------------------------------------------------------------------------------------
// Weapons: a house with a tiled skirt, an open smithy and the long trough of glowing iron

#define TROUGH_X0 0.99f
#define TROUGH_X1 1.27f
#define TROUGH_Z0 0.86f
#define TROUGH_Z1 1.5f

void models_weapons_workshop(mesh *m, unsigned int seed)
{
    yard(m, 0xccb48c, seed);
    const color_t lime = 0xe8dcbc, red = 0xa04830;
    int first = m->count;
    // the house: the skirt's lower walls, then the upper floor; its ridge runs to the back
    static const float LOWER[][2] = { { 1, 0.1f }, { 3, 0 }, { 3, 0.35f }, { 2, 0.15f } };
    walls(m, 0.68f, 1.2f, 0, 0.35f, lime, 0, 0, seed + 1);
    openings(m, 0.34f, 0.6f, LOWER, COUNT(LOWER), 0.12f, lime);
    boarded(m, 0, 0.34f, 0.6f, -0.13f, 0, 0.06f, 0.24f, 0x5a1c14, red);
    on_wall(m, 0, 0.34f, 0.6f, 0.17f, 0.026f, 0.1f, 0.22f, 0.006f, 0x5a1c14);
    band(m, 0.68f, 1.2f, 0, 0.045f, 0.01f, ROCKY(0xb0a890));
    settle(m, first, 0, 0.38f, 0, 0.66f);
    first = m->count;
    static const float UPPER[][2] = { { 2, 0 }, { 3, 0.2f }, { 3, -0.2f } };
    walls(m, 0.56f, 1.06f, 0, 0.26f, lime, 0, 0, seed + 2);
    openings(m, 0.28f, 0.53f, UPPER, COUNT(UPPER), 0.12f, lime);
    on_wall(m, 0, 0.28f, 0.53f, 0.02f, 0.026f, 0.1f, 0.21f, 0.006f, 0x5a1c14);
    roof(m, 0.56f, 1.06f, 0.26f, 0.2f, SHAPE_ROOF_GABLE_Z, 0.06f, lime, seed + 3);
    settle(m, first, 0, 0.34f, 0.34f, 0.59f);
    // the skirt of tiles on the front and the yard side, met at the corner
    {
        const float y0 = 0.48f, y1 = 0.33f, t = 0.02f;
        color_t c = 0xd06a3e;
        vec3 a = v3(0.04f, y0, 1.12f), b = v3(0.62f, y0, 1.12f), d = v3(0.79f, y1, 1.33f), e = v3(0.0f + 0.01f, y1, 1.33f);
        vec3 f = v3(0.62f, y0, 0.06f), g = v3(0.79f, y1, 0.06f), in = v3(0.3f, -1, 0.5f);
        mesh_quad_out(m, a, b, d, e, in, TILED(c));
        mesh_quad_out(m, b, f, g, d, in, TILED(color_scale(c, 0.96f)));
        vec3 dn = v3(0, -t, 0);
        mesh_quad_out(m, e, d, v3_add(d, dn), v3_add(e, dn), v3(0.3f, y1, 0), color_scale(c, 0.75f));
        mesh_quad_out(m, d, g, v3_add(g, dn), v3_add(d, dn), v3(0, y1, 0.6f), color_scale(c, 0.75f));
        mesh_quad_out(m, a, b, d, e, v3(0.3f, 2, 0.5f), TIMBER(0x5c4028));
        mesh_quad_out(m, b, f, g, d, v3(0.3f, 2, 0.5f), TIMBER(0x5c4028));
        mesh_tri_out(m, a, e, v3(0.04f, y1, 1.12f), v3(1, y1, 1.2f), PLASTERED(lime));
        mesh_tri_out(m, f, g, v3(0.62f, y1, 0.06f), v3(0.6f, y1, 2), PLASTERED(lime));
    }
    // the small block beside it with a red band, its door to the smithy
    first = m->count;
    walls(m, 0.42f, 0.6f, 0, 0.42f, lime, 0, 0, seed + 4);
    band(m, 0.42f, 0.6f, 0.3f, 0.028f, 0.008f, red);
    on_wall(m, 1, 0.21f, 0.3f, 0.02f, 0.06f, 0, 0.23f, 0.006f, WINDOW);
    opening(m, 2, 0.21f, 0.3f, 0, 0.16f, 0.028f, 0.09f, lime);
    roof(m, 0.42f, 0.6f, 0.42f, 0.17f, SHAPE_ROOF_GABLE_X, 0.05f, lime, seed + 5);
    settle(m, first, 0, 0.8f, 0, 0.36f);
    // the smithy: a roof on braced posts, falling to the back; tools and iron in its shade
    {
        const float z0 = 0.52f, z1 = 0.06f, y0 = 0.42f, y1 = 0.26f, x0 = 1.0f, x1 = 1.94f;
        pent(m, x0, x1, z0, z1, y0, y1, 0xb04e30);
        box(m, x0 + 0.02f, 0, z1 + 0.01f, x1 - 0.03f, y1, z1 + 0.05f, BOARDS(0x5e4630));
        box(m, x1 - 0.07f, 0, z1 + 0.01f, x1 - 0.03f, y1 + 0.02f, z0 - 0.16f, TIMBER(0x5e4630));
        box(m, x0 + 0.01f, y0 - 0.05f, z0 - 0.07f, x1 - 0.02f, y0 - 0.012f, z0 - 0.03f, TIMBER(0x74452a));
        for (int i = 0; i < 4; i++) {
            float x = 1.16f + 0.24f * i, z = z0 - 0.05f;
            box(m, x - 0.018f, 0, z - 0.018f, x + 0.018f, y0 - 0.05f, z + 0.018f, TIMBER(0x8a5230));
            for (int k = -1; k <= 1; k += 2) {
                if (x + 0.09f * k < x1 - 0.04f) {
                    decor_beam(m, v3(x, y0 - 0.16f, z), v3(x + 0.09f * k, y0 - 0.05f, z), 0.011f, TIMBER(0x8a5230));
                }
            }
        }
        for (int i = 0; i < 4; i++) {
            // half-made blades and bars on the bench
            decor_board(m, v3(1.3f + 0.12f * i, 0.17f, 0.12f), v3(1.34f + 0.12f * i, 0.17f, 0.26f), 0.022f, 0.008f, i & 1 ? 0x9ab4cc : 0x7c848c);
        }
        box(m, 1.24f, 0.13f, 0.1f, 1.8f, 0.16f, 0.3f, TIMBER(0x6e4a2c));
        for (int k = 0; k < 4; k++) {
            float x = k & 1 ? 1.76f : 1.28f, z = k & 2 ? 0.27f : 0.13f;
            box(m, x - 0.014f, 0, z - 0.014f, x + 0.014f, 0.13f, z + 0.014f, TIMBER(0x5a3c24));
        }
        // the anvil on its block
        box(m, 1.44f, 0, 0.34f, 1.54f, 0.1f, 0.43f, TIMBER(0x6a4a30));
        box(m, 1.455f, 0.1f, 0.365f, 1.525f, 0.13f, 0.405f, 0x4c5058);
        box(m, 1.43f, 0.13f, 0.355f, 1.57f, 0.155f, 0.415f, 0x6c727c);
    }
    // three orange boards lean on the side of the house
    for (int i = 0; i < 3; i++) {
        float z = 1.18f - 0.17f * i;
        decor_board(m, v3(0.86f, 0.006f, z + 0.03f * (i & 1)), v3(0.745f, 0.3f, z), 0.034f, 0.016f, TIMBER(color_vary(0xd88850, seed + 60 + (unsigned int) i, 0.06f)));
    }
    decor_board(m, v3(0.85f, 0.14f, 1.2f), v3(0.8f, 0.14f, 0.82f), 0.03f, 0.014f, TIMBER(0xc07440));
    // the trough: pale green stone, black coal inside
    {
        const color_t stone = 0xb8c8bc;
        const float w = 0.045f, h = 0.16f;
        box(m, TROUGH_X0, 0, TROUGH_Z0, TROUGH_X0 + w, h, TROUGH_Z1, ROCKY(stone));
        box(m, TROUGH_X1 - w, 0, TROUGH_Z0, TROUGH_X1, h, TROUGH_Z1, ROCKY(stone));
        box(m, TROUGH_X0, 0, TROUGH_Z0, TROUGH_X1, h, TROUGH_Z0 + w, ROCKY(stone));
        box(m, TROUGH_X0, 0, TROUGH_Z1 - w, TROUGH_X1, h, TROUGH_Z1, ROCKY(stone));
        mesh_flat(m, TROUGH_X0 + w, TROUGH_Z0 + w, TROUGH_X1 - w, TROUGH_Z1 - w, 0.08f, 0x26241f);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 30; i++) {
            float x = TROUGH_X0 + 0.07f + 0.14f * rnd(seed + 71, i), z = TROUGH_Z0 + 0.07f + 0.5f * rnd(seed + 72, i);
            rock(m, x, 0.078f, z, 0.022f, 0.028f, color_vary(0x34302a, seed + (unsigned int) i, 0.15f), seed + (unsigned int) i);
        }
        for (int i = 0; i < 26; i++) {
            // the rim is worn, with paler stones in it
            unsigned int s = seed + 100 + (unsigned int) i;
            float f = rnd(s, 1);
            int side = i & 1;
            on_wall(m, side ? 1 : 0, (TROUGH_X1 - TROUGH_X0) / 2, (TROUGH_Z1 - TROUGH_Z0) / 2, (f * 2 - 1) * (side ? 0.28f : 0.1f), 0.024f, 0.02f + 0.1f * rnd(s, 2),
                0.05f + 0.1f * rnd(s, 2), 0.004f, ROCKY(color_vary(0xd4e4d8, s, 0.16f)));
            settle(m, m->count - 6, 0, (TROUGH_X0 + TROUGH_X1) / 2, 0, (TROUGH_Z0 + TROUGH_Z1) / 2);
        }
        mesh_set_detail(m, old);
    }
    // a black pan of melted metal with the crucible on its rim, a tub of water, a barrel
    {
        float pr[] = { 0.1f, 0.13f, 0.14f, 0.145f, 0.125f, 0.118f }, ph[] = { 0, 0.03f, 0.08f, 0.12f, 0.12f, 0.1f };
        shape_lathe(m, 0.78f, 0.006f, 1.62f, pr, ph, 6, 16, 0x3a3834, 0);
        disc(m, 0.78f, 0.11f, 1.62f, 0.12f, 14, 0xe09038);
        int c = m->count;
        float cr[] = { 0.04f, 0.062f, 0.066f, 0.052f, 0.04f }, ch[] = { 0, 0.03f, 0.1f, 0.1f, 0.03f };
        shape_lathe(m, 0, 0, 0, cr, ch, 5, 12, 0x5c5e62, 1);
        for (int i = c; i < m->count; i++) {
            float x = m->v[i].x, y = m->v[i].y;
            m->v[i].x = x * 0.5f + y * 0.87f;
            m->v[i].y = y * 0.5f - x * 0.87f;
        }
        settle(m, c, 0, 0.7f, 0.17f, 1.56f);
        decor_beam(m, v3(0.7f, 0.12f, 1.56f), v3(0.7f, 0.18f, 1.56f), 0.02f, 0x3a3834);
    }
    tub(m, 1.47f, 0.006f, 0.8f, 0.09f, 0.115f, 0.1f, 0.02f, 16, 0x6e3c24, seed + 80);
    disc(m, 1.47f, 0.09f, 0.8f, 0.104f, 14, PATTERN_COLOR(PATTERN_WATER, 0x4468b8));
    cask(m, 1.84f, 0.006f, 0.64f, 0.075f, 0.18f, seed + 81);
    // the pen for the ore: stone walls, a fence on them, its gate laid down
    {
        static const float WEST[][2] = { { 0.44f, 1.94f }, { 0.05f, 1.94f }, { 0.05f, 1.32f } }, SIDE[][2] = { { 0.05f, 1.36f }, { 0.14f, 1.36f } };
        static const float EASTERN[][2] = { { 1.94f, 0.62f }, { 1.94f, 0.08f } };
        stone_wall(m, WEST, 3, 0.055f, 0, 0.15f, 0x9c9c98, seed + 90);
        stone_wall(m, SIDE, 2, 0.05f, 0, 0.15f, 0x8c8c88, seed + 91);
        stone_wall(m, EASTERN, 2, 0.06f, 0, 0.12f, 0x74746c, seed + 92);
        patch(m, 0.25f, 0.009f, 1.64f, 0.2f, 0.28f, 9, SANDY(0xb8b8b4), seed);
        for (int i = 0; i < 26; i++) {
            float x = 0.12f + 0.26f * rnd(seed + 93, i), z = 1.44f + 0.42f * rnd(seed + 94, i), r = 0.03f + 0.035f * rnd(seed + 95, i);
            int old = mesh_set_detail(m, i > 9);
            rock(m, x, 0.008f + (i % 3 == 0 ? 0.03f : 0), z, r, r * 1.1f, ROCKY(color_vary(i % 4 == 0 ? 0x74767c : 0xb4b8bc, seed + (unsigned int) i, 0.12f)), seed + (unsigned int) i);
            mesh_set_detail(m, old);
        }
        color_t wood = TIMBER(0x8c7464);
        for (int i = 0; i < 5; i++) {
            float z = 1.42f + 0.09f * i;
            decor_beam(m, v3(0.45f, 0, z), v3(0.45f, 0.17f, z), 0.01f, wood);
        }
        decor_beam(m, v3(0.45f, 0.16f, 1.4f), v3(0.45f, 0.16f, 1.8f), 0.011f, wood);
        decor_beam(m, v3(0.45f, 0.08f, 1.4f), v3(0.45f, 0.08f, 1.8f), 0.01f, wood);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 6; i++) {
            decor_beam(m, v3(0.52f + 0.03f * i, 0.016f, 1.74f), v3(0.5f + 0.03f * i, 0.016f, 1.93f), 0.007f, wood);
        }
        decor_beam(m, v3(0.5f, 0.026f, 1.78f), v3(0.7f, 0.026f, 1.8f), 0.007f, wood);
        decor_beam(m, v3(0.49f, 0.026f, 1.89f), v3(0.69f, 0.026f, 1.9f), 0.007f, wood);
        for (int i = 0; i < 7; i++) {
            // lumps that rolled out
            rock(m, 0.56f + 0.4f * rnd(seed + 96, i), 0.006f, 1.42f + 0.16f * rnd(seed + 97, i), 0.025f, 0.03f, ROCKY(i & 1 ? 0x8c9096 : 0xd0d4d4), seed + (unsigned int) i);
        }
        mesh_set_detail(m, old);
    }
}

void models_weapons_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        models_raw_material(m, RESOURCE_IRON, 9u);
    }
    if (!(state & MODEL_WORKING)) {
        return;
    }
    // the finished spears, blue blades up, wait on the wall behind the fire
    for (int i = 0; i < 7; i++) {
        float z = 1.24f - 0.075f * i, up = 0.03f * (i % 3);
        vec3 foot = v3(0.92f - 0.02f * (i & 1), 0.006f, z + 0.02f), head = v3(0.79f, 0.47f + up, z), d = v3_normalize(v3_sub(head, foot));
        decor_beam(m, foot, head, 0.009f, TIMBER(i & 1 ? 0x7c4a2c : 0xc4794a));
        const vec3 p[4] = { head, v3_add(head, v3_scale(d, 0.03f)), v3_add(head, v3_scale(d, 0.07f)), v3_add(head, v3_scale(d, 0.15f)) };
        const float r[4] = { 0.01f, 0.026f, 0.021f, 0.002f };
        person_tube(m, p, r, 4, 6, i & 1 ? 0x7cb0dc : 0x94c4ec);
    }
    // iron and embers in the trough, and the fire
    const float cx = (TROUGH_X0 + TROUGH_X1) / 2;
    mesh_flat(m, TROUGH_X0 + 0.05f, TROUGH_Z0 + 0.05f, TROUGH_X1 - 0.05f, TROUGH_Z1 - 0.05f, 0.104f, 0xe0782a);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 34; i++) {
        float x = TROUGH_X0 + 0.07f + 0.14f * rnd(41u, i), z = TROUGH_Z0 + 0.07f + 0.5f * rnd(42u, i), f = 0.5f + 0.5f * sinf(2 * PI_F * (t + rnd(43u, i)));
        rock(m, x, 0.1f, z, 0.02f, 0.025f, i % 3 == 0 ? 0x3a2c20 : (f > 0.5f ? 0xf2b443 : 0xe0782a), (unsigned int) i);
    }
    mesh_set_detail(m, old);
    models_flames(m, cx, 0.1f, 1.33f, 0.08f, 0.16f, t);
    models_flames(m, cx - 0.01f, 0.1f, 1.17f, 0.075f, 0.2f, t + 0.4f);
    models_flames(m, cx, 0.1f, 1.01f, 0.07f, 0.14f, t + 0.7f);
}

// ---------------------------------------------------------------------------------------------
// Furniture: a tall hall with clerestory windows on a terrace, a boarded shed, timber and saw

#define HALL_X 0.45f
#define HALL_Z 0.34f
#define HALL_YAW 0.15f
#define HALL_Y 0.13f
#define HALL_W 0.76f
#define HALL_L 0.44f
#define DOOR_S -0.12f

static float bank(float x, float z)
{
    float f = (1.12f + 0.12f * sinf(3 * x) - z) / 0.42f;
    f = f < 0 ? 0 : (f > 1 ? 1 : f);
    return 0.004f + (HALL_Y - 0.005f) * f * f * (3 - 2 * f);
}

void models_furniture_workshop(mesh *m, unsigned int seed)
{
    // the ground rises to a terrace at the back
    enum { N = 14 };
    const float e0 = 0.01f, e1 = 1.99f;
    for (int i = 0; i < N; i++) {
        for (int k = 0; k < N; k++) {
            float x0 = e0 + (e1 - e0) * i / N, x1 = e0 + (e1 - e0) * (i + 1) / N, z0 = e0 + (e1 - e0) * k / N, z1 = e0 + (e1 - e0) * (k + 1) / N;
            float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, dust = 1 - sqrtf((cx - 0.95f) * (cx - 0.95f) + (cz - 1.15f) * (cz - 1.15f)) / 0.62f;
            int edge = k == N - 1 || i == N - 1 || (i == 0 && k > 6);
            color_t c = edge ? 0x9c9c54 : color_mix(0xc0aa80, 0xf6e6c4, dust < 0 ? 0 : (dust > 0.75f ? 0.75f : dust));
            mesh_quad_out(m, v3(x0, bank(x0, z0), z0), v3(x1, bank(x1, z0), z0), v3(x1, bank(x1, z1), z1), v3(x0, bank(x0, z1), z1), v3(cx, -1, cz),
                edge ? TURFED(c) : SANDY(color_vary(c, seed + (unsigned int) (i * N + k), 0.035f)));
        }
        float a = e0 + (e1 - e0) * i / N, b = e0 + (e1 - e0) * (i + 1) / N;
        color_t face = ROCKY(color_vary(0xa49a74, seed + (unsigned int) i, 0.06f));
        mesh_quad_out(m, v3(a, 0, e0), v3(b, 0, e0), v3(b, bank(b, e0), e0), v3(a, bank(a, e0), e0), v3(1, 0, 1), face);
        mesh_quad_out(m, v3(e0, 0, a), v3(e0, 0, b), v3(e0, bank(e0, b), b), v3(e0, bank(e0, a), a), v3(1, 0, 1), face);
        mesh_quad_out(m, v3(e1, 0, a), v3(e1, 0, b), v3(e1, bank(e1, b), b), v3(e1, bank(e1, a), a), v3(1, 0, 1), face);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 40; i++) {
        // stones and chips of wood
        float x = 0.6f + 1.32f * rnd(seed + 3, i), z = 0.75f + 1.15f * rnd(seed + 4, i);
        if (i & 1) {
            rock(m, x, bank(x, z), z, 0.014f + 0.018f * rnd(seed + 5, i), 0.018f, ROCKY(color_vary(0xb8a880, seed + (unsigned int) i, 0.12f)), seed + (unsigned int) i);
        } else {
            float a = 6.283f * rnd(seed + 6, i), y = bank(x, z) + 0.008f;
            decor_board(m, v3(x, y, z), v3(x + 0.05f * cosf(a), y, z + 0.05f * sinf(a)), 0.014f, 0.006f, 0xf4dcaa);
        }
    }
    mesh_set_detail(m, old);

    const color_t cream = 0xfaf0bc;
    const float hw = HALL_W / 2, hl = HALL_L / 2, tall = 0.64f;
    int first = m->count;
    walls(m, HALL_W, HALL_L, 0, tall, cream, 0, 0, seed + 1);
    band(m, HALL_W, HALL_L, 0, 0.03f, 0.012f, ROCKY(0xb8ae88));
    band(m, HALL_W, HALL_L, 0.44f, 0.022f, 0.014f, PLASTERED(0xdcc890));
    band(m, HALL_W, HALL_L, 0.47f, 0.008f, 0.008f, PLASTERED(0xc0a870));
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < 6; i++) {
            // the clerestory
            on_wall(m, side ? 2 : 0, hw, hl, -hw + 0.09f + 0.116f * i, 0.034f, 0.495f, 0.61f, 0.006f, WINDOW);
            old = mesh_set_detail(m, 1);
            on_wall(m, side ? 2 : 0, hw, hl, -hw + 0.09f + 0.116f * i - 0.048f, 0.008f, 0.485f, 0.63f, 0.01f, PLASTERED(0xfff6d0));
            mesh_set_detail(m, old);
        }
    }
    on_wall(m, 0, hw, hl, DOOR_S, 0.2f, 0.02f, 0.3f, 0.004f, 0x1e1812); // its doors open and close
    on_wall(m, 0, hw, hl, DOOR_S, 0.22f, 0.3f, 0.33f, 0.018f, TIMBER(0x8a6a44));
    opening(m, 2, hw, hl, 0.15f, 0.16f, 0.03f, 0.1f, cream);
    opening(m, 3, hw, hl, 0, 0.16f, 0.03f, 0.1f, cream);
    roof(m, HALL_W, HALL_L, tall, 0.17f, SHAPE_ROOF_GABLE_X, 0.05f, cream, seed + 2);
    // the lean-to on its east side
    int part = m->count;
    walls(m, 0.17f, HALL_L, 0, 0.36f, cream, 0, 0, seed + 6);
    band(m, 0.17f, HALL_L, 0, 0.03f, 0.012f, ROCKY(0xb8ae88));
    opening(m, 1, 0.085f, hl, 0, 0.14f, 0.028f, 0.09f, cream);
    for (int k = -1; k <= 1; k += 2) {
        mesh_tri_out(m, v3(-0.085f, 0.36f, k * hl), v3(0.085f, 0.36f, k * hl), v3(-0.085f, 0.47f, k * hl), v3(0, 0.36f, 0), PLASTERED(cream));
    }
    settle(m, part, 0, hw + 0.085f, 0, 0);
    part = m->count;
    pent(m, -hl - 0.05f, hl + 0.05f, 0, 0.22f, 0.475f, 0.335f, TILE);
    settle(m, part, EAST, hw, 0, 0);
    // the boarded landing before the doors
    for (int i = 0; i < 7; i++) {
        float z0 = hl + 0.014f + 0.05f * i;
        box(m, DOOR_S - 0.24f, -0.06f, z0, DOOR_S + 0.24f, 0.016f, z0 + 0.046f, TIMBER(color_vary(0xb09a68, seed + 10 + (unsigned int) i, 0.07f)));
    }
    settle(m, first, HALL_YAW, HALL_X, HALL_Y, HALL_Z);
    cask(m, 0.74f, bank(0.74f, 0.68f), 0.66f, 0.07f, 0.17f, seed + 12);

    // the shed: its foot of stone, boarded doors to the yard, one of them open
    first = m->count;
    const float sw = 0.23f, sl = 0.38f, foot = 0.11f, up = 0.4f;
    box(m, -sw - 0.015f, 0, -sl - 0.015f, sw - 0.01f, foot, sl + 0.015f, ROCKY(0x8e8a68));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 24; i++) {
        unsigned int s = seed + 20 + (unsigned int) i;
        int f = i % 3 == 0 ? 0 : (i % 3 == 1 ? 3 : 2);
        float w = 0.03f + 0.03f * rnd(s, 1), side = f == 3 ? sl : sw, y = 0.01f + 0.055f * rnd(s, 2);
        on_wall(m, f, sw + 0.015f, sl + 0.015f, (2 * rnd(s, 3) - 1) * (side - w), w, y, y + 0.035f, 0.004f, ROCKY(color_vary(0xb0aa84, s, 0.14f)));
    }
    mesh_set_detail(m, old);
    part = m->count;
    walls(m, 2 * sw, 2 * sl, 0, up - foot, cream, 0, 0, seed + 7);
    settle(m, part, 0, 0, foot, 0);
    // the yard side is open below the wall plate: a dark inside, a door leaf, posts and boards
    box(m, sw - 0.012f, 0, -sl, sw + 0.004f, foot + 0.02f, sl, ROCKY(0x7c785c));
    on_wall(m, 1, sw, sl, 0, sl - 0.02f, 0.02f, up - 0.06f, 0.006f, DARK);
    boarded(m, 1, sw + 0.004f, sl, -0.24f, 0.02f, 0.1f, 0.3f, 0x90421f, TIMBER(0x6a4426));
    boarded(m, 1, sw + 0.004f, sl, 0.27f, 0.02f, 0.085f, 0.3f, 0x7c3a1e, TIMBER(0x6a4426));
    for (int i = 0; i < 4; i++) {
        float z = -sl + 0.02f + (2 * sl - 0.04f) * i / 3;
        box(m, sw, 0, z - 0.018f, sw + 0.024f, up, z + 0.018f, TIMBER(0x74482a));
    }
    {
        // the open leaf
        int leaf = m->count;
        box(m, 0, 0.02f, -0.008f, 0.17f, 0.32f, 0.008f, TIMBER(0x8a3e20));
        settle(m, leaf, 0.5f, sw + 0.02f, 0, 0.12f);
    }
    opening(m, 0, sw, sl, 0.02f, 0.22f, 0.026f, 0.08f, cream);
    opening(m, 3, sw, sl, 0.1f, 0.22f, 0.026f, 0.08f, cream);
    roof(m, 2 * sw, 2 * sl, up, 0.17f, SHAPE_ROOF_GABLE_Z, 0.05f, cream, seed + 8);
    settle(m, first, 0, 0.27f, 0, 1.5f);
    for (int i = 0; i < 3; i++) {
        // boards leaning on it
        float z = 1.2f + 0.055f * i;
        decor_board(m, v3(0.6f + 0.02f * i, bank(0.6f, z), z - 0.02f), v3(0.525f, 0.36f, z), 0.04f, 0.012f, TIMBER(color_vary(0xd08c54, seed + 30 + (unsigned int) i, 0.08f)));
    }
    decor_board(m, v3(0.61f, bank(0.61f, 1.18f) + 0.01f, 1.2f), v3(0.65f, HALL_Y + 0.02f, 0.88f), 0.07f, 0.016f, TIMBER(0xf0cc94)); // a ramp to the landing
    // a heap of old grey timber
    for (int i = 0; i < 13; i++) {
        unsigned int s = seed + 40 + (unsigned int) i;
        float x = 1.3f + 0.42f * rnd(s, 1), z = 0.16f + 0.5f * rnd(s, 2), y = bank(x, z) + 0.02f + 0.028f * (i / 2), a = -0.6f + 1.9f * rnd(s, 3), l = 0.16f + 0.12f * rnd(s, 4);
        old = mesh_set_detail(m, i > 8);
        decor_board(m, v3(x - l * cosf(a), y - 0.01f, z - l * sinf(a)), v3(fminf(x + l * cosf(a), 1.95f), y + 0.05f * rnd(s, 5), fmaxf(z + l * sinf(a), 0.05f)), 0.05f, 0.036f,
            TIMBER(color_vary(i & 1 ? 0x6e685a : 0x8c8674, s, 0.12f)));
        mesh_set_detail(m, old);
    }
    // two trestles, and on them the plank that is being sawn
    for (int s = 0; s < 2; s++) {
        float x = s ? 1.42f : 1.31f, z = s ? 0.24f : 0.56f, y = bank(x, z), h = s ? 0.31f : 0.15f;
        for (int k = 0; k < 4; k++) {
            float sx = k & 1 ? 0.12f : -0.12f, sz = k & 2 ? 0.05f : -0.05f;
            decor_beam(m, v3(x + sx, y, z + sz), v3(x + sx * 0.85f, y + h, z), 0.011f, TIMBER(0x7c5030));
        }
        decor_board(m, v3(x - 0.14f, y + h, z), v3(x + 0.14f, y + h, z), 0.035f, 0.035f, TIMBER(0x8a5a36));
    }
    planks(m, v3(1.29f, 0.24f, 0.7f), v3(1.44f, 0.52f, 0.12f), v3(0.075f, 0, 0), 2, 0.07f, 0xf0c088, seed + 60);
    // sawdust below it, finished pieces beside
    float dust[] = { 0.09f, 0.05f, 0.005f }, dh[] = { 0, 0.03f, 0.045f };
    shape_lathe(m, 1.14f, bank(1.14f, 0.72f) - 0.004f, 0.74f, dust, dh, 3, 10, SANDY(0xfff2d4), 0);
    first = m->count;
    box(m, -0.14f, 0.13f, -0.08f, 0.14f, 0.15f, 0.08f, TIMBER(0xb06a36));
    for (int k = 0; k < 4; k++) {
        float x = k & 1 ? 0.12f : -0.12f, z = k & 2 ? 0.06f : -0.06f;
        box(m, x - 0.012f, 0, z - 0.012f, x + 0.012f, 0.13f, z + 0.012f, TIMBER(0x9c5a2c));
    }
    settle(m, first, 0.4f, 1.72f, bank(1.72f, 0.95f), 0.96f);
}

void models_furniture_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        models_raw_material(m, RESOURCE_TIMBER, 11u);
    }
    const int working = state & MODEL_WORKING;
    // the great doors open, the finished chair shows, they close
    float open = working ? models_ease(t, 0.5f, 0.62f) - models_ease(t, 0.88f, 1.0f) : 0;
    const float dx = DOOR_S, dz = HALL_L / 2 + 0.008f;
    int start = m->count;
    for (int k = -1; k <= 1; k += 2) {
        int first = m->count;
        float x0 = k > 0 ? dx : dx - 0.2f;
        box(m, x0, 0.02f, dz, x0 + 0.199f, 0.3f, dz + 0.014f, TIMBER(0x9a4a26));
        int old = mesh_set_detail(m, 1);
        for (int side = 0; side < 2; side++) {
            float z = side ? dz - 0.002f : dz + 0.014f;
            for (int i = 0; i < 2; i++) {
                box(m, x0 + 0.01f, 0.07f + 0.16f * i, z, x0 + 0.19f, 0.095f + 0.16f * i, z + 0.008f - 0.01f * side, TIMBER(0x5a3018));
            }
            for (int i = 1; i < 6; i++) {
                box(m, x0 + 0.033f * i - 0.0015f, 0.02f, z, x0 + 0.033f * i + 0.0015f, 0.3f, z + 0.002f, 0x4e2412);
            }
        }
        mesh_set_detail(m, old);
        // hinged at the jamb, swinging outwards
        mesh_rotate(m, first, -k * open * 1.9f, dx + k * 0.2f, dz);
    }
    if (open > 0.02f) {
        // a new chair is pushed out onto the landing
        float out = models_ease(t, 0.58f, 0.7f) - models_ease(t, 0.8f, 0.9f), z = dz - 0.09f + 0.24f * out, y = 0.017f;
        color_t w = 0xeaa868, seat = 0xf8cc90;
        box(m, dx - 0.07f, y + 0.1f, z - 0.06f, dx + 0.07f, y + 0.118f, z + 0.06f, seat);
        for (int i = 0; i < 4; i++) {
            float x = dx + (i & 1 ? 0.058f : -0.058f), pz = z + (i & 2 ? 0.048f : -0.048f);
            box(m, x - 0.01f, y, pz - 0.01f, x + 0.01f, i & 2 ? y + 0.1f : y + 0.24f, pz + 0.01f, w);
        }
        for (int i = 0; i < 2; i++) {
            box(m, dx - 0.058f, y + 0.15f + 0.055f * i, z - 0.054f, dx + 0.058f, y + 0.18f + 0.055f * i, z - 0.042f, w);
        }
        box(m, dx - 0.012f, y + 0.12f, z - 0.054f, dx + 0.012f, y + 0.22f, z - 0.044f, w);
    }
    settle(m, start, HALL_YAW, HALL_X, HALL_Y, HALL_Z);
    if (!working) {
        return;
    }
    // the bow saw on the plank
    float s = t < 0.56f ? 0.07f * sinf(2 * PI_F * t / 0.14f) : 0;
    const vec3 along = v3_normalize(v3(0.42f, 0.25f, -0.24f));
    vec3 across = v3_normalize(v3_cross(v3_cross(along, v3(0, 1, 0)), along));
    vec3 c = v3_add(v3(1.37f, 0.4f - 0.03f * (t < 0.56f ? t / 0.56f : 1 - models_ease(t, 0.7f, 0.95f)), 0.42f), v3_scale(along, s));
    vec3 a = v3_sub(c, v3_scale(along, 0.23f)), b = v3_add(c, v3_scale(along, 0.23f));
    decor_board(m, a, b, 0.007f, 0.036f, 0xe4e8ec);
    for (int k = 0; k < 2; k++) {
        vec3 e = k ? b : a, o = v3_scale(along, k ? 0.02f : -0.02f);
        decor_board(m, v3_sub(e, v3_scale(across, 0.035f)), v3_add(v3_add(e, o), v3_scale(across, 0.17f)), 0.03f, 0.022f, TIMBER(0xe08c54));
    }
    decor_board(m, v3_add(a, v3_scale(across, 0.1f)), v3_add(b, v3_scale(across, 0.1f)), 0.018f, 0.018f, TIMBER(0xf0b070));
    decor_beam(m, v3_add(a, v3_scale(across, 0.165f)), v3_add(b, v3_scale(across, 0.165f)), 0.0035f, 0xe0d4b0);
    // sawdust falls while it cuts
    const float dust = 0.006f * (models_ease(t, 0.01f, 0.06f) - models_ease(t, 0.5f, 0.56f)) + 0.0001f;
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float f = t * 6 + i / 9.0f;
        f -= floorf(f);
        float x = c.x + 0.05f * (rnd(3u, i) - 0.5f), z = c.z + 0.06f * (rnd(5u, i) - 0.5f);
        mesh_blob(m, x, 0.36f - 0.2f * f * f, z, dust, dust, dust, 0xf6dca8);
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Pottery: a house, a kiln between its walls on a terrace, shelves of pots and the potter's wheel

#define TERRACE 0.11f
#define KILN_X 0.76f
#define KILN_Z 0.38f
#define KILN_HL 0.17f
#define WHEEL_X 1.22f
#define WHEEL_Z 0.37f
#define WHEEL_Y (TERRACE + 0.27f)

void models_pottery_workshop(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.01f, 0.01f, 1.99f, 1.99f, 0.003f, TURFED(0x7a8c34));
    patch(m, 1.2f, 0.005f, 1.3f, 0.52f, 0.46f, 13, SANDY(0xc8a880), seed);
    worn(m, 1.2f, 1.22f, 0.4f, 0.34f, 0xdcb898, seed + 1);
    // the upper yard
    static const float TOP[][2] = { { 0.02f, 0.02f }, { 1.96f, 0.02f }, { 1.96f, 0.7f }, { 1.5f, 0.7f }, { 1.33f, 0.8f }, { 1.1f, 0.86f }, { 0.93f, 1.64f }, { 0.4f, 1.6f }, { 0.02f, 1.5f } };
    for (int i = 0; i < COUNT(TOP); i++) {
        const float *a = TOP[i], *b = TOP[(i + 1) % COUNT(TOP)];
        mesh_tri_out(m, v3(0.9f, TERRACE, 0.6f), v3(a[0], TERRACE, a[1]), v3(b[0], TERRACE, b[1]), v3(0.9f, -1, 0.6f), SANDY(0xd0b088));
        mesh_quad_out(m, v3(a[0], 0, a[1]), v3(b[0], 0, b[1]), v3(b[0], TERRACE, b[1]), v3(a[0], TERRACE, a[1]), v3(0.9f, 0, 0.6f), ROCKY(0x6c7050));
    }
    int first = m->count;
    worn(m, 0.95f, 0.8f, 0.24f, 0.2f, 0xe4c4a0, seed + 2);
    worn(m, 1.6f, 0.45f, 0.2f, 0.16f, 0xc8c090, seed + 3);
    settle(m, first, 0, 0, TERRACE, 0);
    // its wall of dark mossy stones and the steps
    static const float LEFT[][2] = { { 0.93f, 1.7f }, { 1.1f, 0.88f } }, RIGHT[][2] = { { 1.33f, 0.82f }, { 1.5f, 0.71f }, { 1.93f, 0.71f }, { 1.95f, 0.06f } };
    stone_wall(m, LEFT, 2, 0.07f, 0, TERRACE + 0.035f, 0x7e8262, seed + 10);
    stone_wall(m, RIGHT, 4, 0.07f, 0, TERRACE + 0.035f, 0x7e8262, seed + 11);
    for (int i = 0; i < 4; i++) {
        float z = 1.1f - 0.07f * i;
        box(m, 1.12f + 0.012f * (i & 1), 0, 0.78f, 1.31f, TERRACE * (i + 1) / 4, z, ROCKY(color_vary(0xbcbc94, seed + 12 + (unsigned int) i, 0.06f)));
    }
    int old = mesh_set_detail(m, 1);
    static const float WHITES[][2] = { { 1.06f, 1.5f }, { 1.1f, 1.42f }, { 1.02f, 1.62f }, { 1.86f, 0.8f }, { 1.93f, 0.78f }, { 1.78f, 0.82f }, { 0.1f, 1.92f }, { 0.16f, 1.95f } };
    for (int i = 0; i < COUNT(WHITES); i++) {
        rock(m, WHITES[i][0], 0.004f, WHITES[i][1], 0.022f, 0.032f, 0xfaf8f4, seed + (unsigned int) i); // shards
    }
    mesh_set_detail(m, old);
    shrub(m, 1.37f, 0.004f, 0.92f, 0.05f, 0, seed + 13);

    // the walls behind, with a coping of tiles
    const color_t lime = 0xf0e0c0;
    const float wall_h = 0.46f, th = 0.05f;
    box(m, 0.03f, 0, 0.03f, 1.9f, wall_h, 0.03f + th, PLASTERED(lime));
    box(m, 0.03f, 0, 0.03f, 0.03f + th, wall_h, 1.24f, PLASTERED(lime));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 20; i++) {
        float x = 0.02f + 1.89f * i / 20;
        box(m, x, wall_h, 0.015f, x + 0.088f, wall_h + 0.026f, 0.095f, color_vary(0xeaa468, seed + 200 + (unsigned int) i, 0.06f));
        if (i < 13) {
            float z = 0.1f + 1.14f * i / 13;
            box(m, 0.015f, wall_h, z, 0.095f, wall_h + 0.026f, z + 0.082f, color_vary(0xeaa468, seed + 230 + (unsigned int) i, 0.06f));
        }
    }
    mesh_set_detail(m, old);

    // the house, a little askew
    first = m->count;
    const float hw = 0.4f, hl = 0.3f, up = 0.5f;
    const color_t brick = 0xb84c34;
    walls(m, 2 * hw, 2 * hl, 0, up, 0xe8d8b8, 0, 0, seed + 20);
    opening(m, 0, hw, hl, -0.22f, 0.28f, 0.032f, 0.1f, brick);
    opening(m, 0, hw, hl, 0.12f, 0.28f, 0.032f, 0.1f, brick);
    opening(m, 1, hw, hl, -0.06f, 0.29f, 0.04f, 0.11f, brick);
    opening(m, 2, hw, hl, 0.1f, 0.29f, 0.032f, 0.1f, brick);
    opening(m, 3, hw, hl, 0, 0.29f, 0.032f, 0.1f, brick);
    on_wall(m, 1, hw, hl, 0.2f, 0.055f, 0, 0.15f, 0.006f, WINDOW);
    on_wall(m, 1, hw, hl, 0.2f, 0.07f, 0.15f, 0.175f, 0.016f, brick);
    boarded(m, 2, hw, hl, -0.2f, TERRACE, 0.055f, 0.21f, 0x7c4426, brick);
    on_wall(m, 1, hw, hl, 0, hl, up - 0.012f, up + 0.014f, 0.01f, brick);
    on_wall(m, 3, hw, hl, 0, hl, up - 0.012f, up + 0.014f, 0.01f, brick);
    roof(m, 2 * hw, 2 * hl, up, 0.17f, SHAPE_ROOF_GABLE_X, 0.05f, 0xdccaa8, seed + 21);
    settle(m, first, -0.22f, 0.49f, 0, 1.55f);
    static const float BUSHES[][3] = { { 0.07f, 1.82f, 0.075f }, { 0.2f, 1.9f, 0.06f }, { 0.36f, 1.94f, 0.05f } };
    for (int i = 0; i < 3; i++) {
        shrub(m, BUSHES[i][0], 0.004f, BUSHES[i][1], BUSHES[i][2], 0, seed + 22 + (unsigned int) i);
    }

    // the kiln faces the corner: a stone body with an arched mouth, a hood and a chimney
    first = m->count;
    const color_t stone = 0xb8bc94, pale = 0xf4f0b0;
    const float kw = 0.19f, kl = KILN_HL, body = 0.31f;
    box(m, -kw, 0, -kl, kw, body, kl, MASONRY(stone));
    box(m, -kw - 0.012f, body - 0.025f, -kl - 0.012f, kw + 0.012f, body, kl + 0.012f, ROCKY(0xccd0a8));
    box(m, -kw + 0.01f, 0, kl, kw - 0.01f, 0.075f, kl + 0.06f, ROCKY(0xb0b48c));
    arched(m, 0, kw, kl, 0, 0.08f, 0.13f, 0.115f, 0.006f, DARK);
    hood(m, 0, kw, kl, 0, 0.13f, 0.125f, 0.035f, ROCKY(0xc8ccA4));
    slopes(m, kw, kl, body, 0.1f, 0.09f, 0.58f, 0, 0, v3(0, 0.3f, 0), ROCKY(pale));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 40; i++) {
        // rough stones show in the hood
        unsigned int s = seed + 300 + (unsigned int) i;
        int f = i % 4;
        float v = 0.04f + 0.86f * rnd(s, 1), half = f & 1 ? kl + (0.09f - kl) * v : kw + (0.1f - kw) * v, dist = f & 1 ? kw + (0.1f - kw) * v : kl + (0.09f - kl) * v;
        float u = (2 * rnd(s, 2) - 1) * (half - 0.02f), y = body + (0.58f - body) * v, sgn = f < 2 ? 1 : -1;
        vec3 at = f & 1 ? v3(sgn * dist, y, u) : v3(u, y, sgn * dist);
        rock(m, at.x, at.y - 0.008f, at.z, 0.014f, 0.014f, ROCKY(color_vary(i % 3 ? 0xd4d090 : 0x8c8c64, s, 0.1f)), s);
    }
    mesh_set_detail(m, old);
    box(m, -0.1f, 0.58f, -0.09f, 0.1f, 0.8f, 0.09f, MASONRY(0xb4b888));
    box(m, -0.115f, 0.775f, -0.105f, 0.115f, 0.81f, 0.105f, ROCKY(0xc8cca0));
    mesh_flat(m, -0.07f, -0.06f, 0.07f, 0.06f, 0.812f, DARK);
    settle(m, first, DIAGONAL, KILN_X, TERRACE, KILN_Z);
    // the baker's shovel against it
    decor_board(m, v3(0.62f, TERRACE + 0.004f, 0.66f), v3(0.6f, TERRACE + 0.13f, 0.62f), 0.11f, 0.014f, TIMBER(0xf4c078));
    decor_beam(m, v3(0.6f, TERRACE + 0.12f, 0.622f), v3(0.575f, TERRACE + 0.4f, 0.54f), 0.01f, TIMBER(0xe0a468));

    // shelves by the wall: white pots with red and blue bands
    const color_t wood = TIMBER(0x5a3420), white = 0xfaf8f4, blue = 0x4c70c0, paint = 0xd8402c;
    for (int k = 0; k < 4; k++) {
        float x = k & 1 ? 0.38f : 0.11f, z = k & 2 ? 1.06f : 0.5f;
        box(m, x - 0.02f, TERRACE, z - 0.02f, x + 0.02f, TERRACE + (k == 1 ? 0.46f : 0.24f), z + 0.02f, wood);
    }
    box(m, 0.09f, TERRACE + 0.22f, 0.48f, 0.4f, TERRACE + 0.245f, 1.08f, wood);
    box(m, 0.09f, TERRACE + 0.08f, 0.48f, 0.4f, TERRACE + 0.1f, 1.08f, wood);
    pot(m, 0.27f, TERRACE + 0.245f, 0.64f, 0.29f, 0.078f, 1, white, paint);
    pot(m, 0.25f, TERRACE + 0.245f, 0.83f, 0.17f, 0.082f, 0, white, blue);
    pot(m, 0.2f, TERRACE + 0.245f, 0.99f, 0.18f, 0.072f, 0, white, paint);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        pot(m, 0.17f + 0.15f * (i & 1), TERRACE + 0.1f, 0.58f + 0.12f * i, 0.105f, 0.052f, 0, i & 1 ? 0xd08048 : 0xe8e0d0, 0);
    }
    mesh_set_detail(m, old);
    pot(m, 0.56f, TERRACE, 0.96f, 0.22f, 0.09f, 0, white, 0);
    pot(m, 0.76f, TERRACE, 1.1f, 0.26f, 0.095f, 0, white, 0x3c4048);

    // the wheel table, a grey turning stone leaning on the wall, a clay basket
    for (int k = 0; k < 4; k++) {
        float sx = k & 1 ? 1 : -1, sz = k & 2 ? 1 : -1;
        decor_board(m, v3(WHEEL_X + 0.15f * sx, TERRACE, WHEEL_Z + 0.15f * sz), v3(WHEEL_X + 0.095f * sx, WHEEL_Y - 0.03f, WHEEL_Z + 0.095f * sz), 0.036f, 0.036f, TIMBER(0x643822));
    }
    for (int k = 0; k < 4; k++) {
        float a = PI_F / 2 * k + PI_F / 4, b = a + PI_F / 2, r = 0.185f, y = TERRACE + 0.08f;
        decor_board(m, v3(WHEEL_X + r * cosf(a), y, WHEEL_Z + r * sinf(a)), v3(WHEEL_X + r * cosf(b), y, WHEEL_Z + r * sinf(b)), 0.022f, 0.026f, TIMBER(0x54301c));
    }
    float tr[] = { 0.13f, 0.155f, 0.155f, 0.15f }, thh[] = { 0, 0.005f, 0.03f, 0.035f };
    shape_lathe(m, WHEEL_X, WHEEL_Y - 0.035f, WHEEL_Z, tr, thh, 4, 18, TIMBER(0x6e3e26), 3);
    first = m->count;
    float gr[] = { 0.185f, 0.19f, 0.19f, 0.18f, 0.03f }, gh[] = { 0, 0.006f, 0.05f, 0.056f, 0.05f };
    shape_lathe(m, 0, 0, 0, gr, gh, 5, 22, ROCKY(0x5c6064), 3);
    for (int i = first; i < m->count; i++) {
        // stood on its edge: the axis from up to front
        float y = m->v[i].y, z = m->v[i].z;
        m->v[i].y = -z * 0.97f + y * 0.24f;
        m->v[i].z = y * 0.97f + z * 0.24f;
    }
    settle(m, first, 0, 1.36f, TERRACE + 0.185f, 0.12f);
    float cr[] = { 0.05f, 0.062f, 0.085f, 0.09f, 0.075f, 0.05f }, ch[] = { 0, 0.02f, 0.085f, 0.1f, 0.1f, 0.03f };
    shape_lathe(m, 1.74f, TERRACE, 0.42f, cr, ch, 6, 14, 0xb05a30, 0);
    disc(m, 1.74f, TERRACE + 0.06f, 0.42f, 0.068f, 12, 0x5a2a18);
    pot(m, 1.62f, TERRACE, 0.2f, 0.19f, 0.07f, 0, 0xc06a3c, 0);
    pot(m, 1.8f, TERRACE, 0.17f, 0.23f, 0.062f, 1, 0xd07a48, 0);
}

void models_pottery_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        models_raw_material(m, RESOURCE_CLAY, 13u);
    }
    // a painted pot on the wheel
    static const float R[9] = { 0.06f, 0.1f, 0.122f, 0.12f, 0.095f, 0.066f, 0.064f, 0.12f, 0.118f };
    static const float Y[9] = { 0, 0.035f, 0.08f, 0.13f, 0.175f, 0.21f, 0.235f, 0.285f, 0.325f };
    const float x = WHEEL_X, z = WHEEL_Z, y = WHEEL_Y;
    float dr[] = { 0.1f, 0.1f }, dh[] = { 0, 0.014f };
    shape_lathe(m, x, y, z, dr, dh, 2, 18, 0x4a3a30, 2);
    int working = state & MODEL_WORKING, first = m->count;
    const int n = 20;
    for (int k = 0; k < 8; k++) {
        for (int i = 0; i < n; i++) {
            float a0 = 2 * PI_F * i / n, a1 = 2 * PI_F * (i + 1) / n;
            // zigzags in red and blue on white
            color_t c = 0xf8f6f2;
            if (k == 1 || k == 3) {
                c = i % 5 ? 0xd4342c : 0xf4f0ea;
            } else if (k == 2) {
                c = (i & 3) < 2 ? 0xe4dcd8 : 0xf8f6f2;
            } else if (k == 4) {
                c = i & 1 ? 0x3c68cc : 0x7ca0e4;
            } else if (k == 0) {
                c = i & 1 ? 0x3050a8 : 0xdce0ec;
            }
            vec3 p00 = v3(x + R[k] * cosf(a0), y + 0.014f + Y[k], z + R[k] * sinf(a0));
            vec3 p01 = v3(x + R[k] * cosf(a1), y + 0.014f + Y[k], z + R[k] * sinf(a1));
            vec3 p10 = v3(x + R[k + 1] * cosf(a0), y + 0.014f + Y[k + 1], z + R[k + 1] * sinf(a0));
            vec3 p11 = v3(x + R[k + 1] * cosf(a1), y + 0.014f + Y[k + 1], z + R[k + 1] * sinf(a1));
            float dy = (R[k] - R[k + 1]) / (Y[k + 1] - Y[k]);
            vec3 n0 = v3_normalize(v3(cosf(a0), dy, sinf(a0))), n1 = v3_normalize(v3(cosf(a1), dy, sinf(a1)));
            mesh_quad_smooth(m, p00, p01, p11, p10, n0, n1, n1, n0, c);
        }
    }
    mesh_rotate(m, first, working ? 2 * PI_F * t : 0, x, z);
    disc(m, x, y + 0.337f, z, 0.118f, 16, 0xe8e4e0);
    disc(m, x, y + 0.3385f, z, 0.075f, 14, 0x3a3430);
    if (working) {
        // the fire in the mouth of the kiln
        const float d = (KILN_HL + 0.015f) * 0.7071f;
        models_flames(m, KILN_X + d, TERRACE + 0.078f, KILN_Z + d, 0.07f, 0.15f, t);
    }
}

int models_workshop_fire(const building *b, vec3 *at)
{
    if (b->type == BUILDING_WEAPONS_WORKSHOP) {
        *at = v3((TROUGH_X0 + TROUGH_X1) / 2, 0.26f, (TROUGH_Z0 + TROUGH_Z1) / 2);
    } else if (b->type == BUILDING_POTTERY_WORKSHOP) {
        const float d = (KILN_HL + 0.12f) * 0.7071f;
        *at = v3(KILN_X + d, TERRACE + 0.16f, KILN_Z + d);
    } else {
        return 0;
    }
    return 1;
}
