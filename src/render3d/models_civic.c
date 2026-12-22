// Senate, forum, library and market, from the game's pictures

#include "models_yards.h"
#include "models_person.h"
#include "models_sacred.h"

#define WHITE_MARBLE(c) PATTERN_COLOR(PATTERN_MARBLE, c)

/** Half round arch from (ax, az) to (bx, bz), springing at y on posts from y0; w: how thick; each part a rounded bar */
static void slim_arch(mesh *m, float ax, float az, float bx, float bz, float y0, float y, float w, color_t c)
{
    enum { N = 9 };
    vec3 p[N];
    float r[N];
    float half = sqrtf((bx - ax) * (bx - ax) + (bz - az) * (bz - az)) / 2;
    for (int i = 0; i < N; i++) {
        float a = (float) M_PI * i / (N - 1), t = (1 - cosf(a)) / 2;
        p[i] = v3(ax + (bx - ax) * t, y + half * sinf(a), az + (bz - az) * t);
        r[i] = w;
    }
    person_tube(m, p, r, N, 6, c);
}

/** Heap of small round goods on a table or in a bowl: r wide, its colour varied */
static void heap(mesh *m, float x, float y, float z, float r, color_t c, unsigned int seed)
{
    mesh_blob(m, x, y, z, r, r * 0.55f, r, c);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 7; i++) {
        float a = 6.2832f * rnd(seed, i), d = r * 0.75f * rnd(seed, i + 9), s = r * 0.3f;
        mesh_blob(m, x + cosf(a) * d, y + r * (0.62f - 0.4f * d / r), z + sinf(a) * d, s, s, s, color_vary(c, seed + (unsigned int) i, 0.2f));
    }
    mesh_set_detail(m, old);
}

/** Shallow dark bowl or basket with a heap of goods */
static void bowl(mesh *m, float x, float y, float z, float r, color_t rim, color_t goods, unsigned int seed)
{
    const float rr[] = { r * 0.6f, r * 0.96f, r, r * 0.88f, r * 0.8f }, hh[] = { 0, r * 0.55f, r * 0.72f, r * 0.72f, r * 0.5f };
    shape_lathe(m, x, y, z, rr, hh, 5, 10, rim, 0);
    heap(m, x, y + r * 0.6f, z, r * 0.8f, goods, seed);
}

/** Cloth over four posts, sagging between them: heights at the back and the front, w by d round the origin */
static void sheet(mesh *m, float w, float d, float back, float front, float sag, color_t c, int stripes, color_t other)
{
    enum { NX = 5, NZ = 4 };
    const float hw = w / 2, hd = d / 2;
    for (int i = 0; i < NX; i++) {
        for (int k = 0; k < NZ; k++) {
            vec3 p[4];
            for (int q = 0; q < 4; q++) {
                float u = (i + (q == 1 || q == 2)) / (float) NX, v = (k + (q > 1)) / (float) NZ;
                p[q] = v3(-hw + w * u, back + (front - back) * v - sag * (sinf((float) M_PI * u) * 0.6f + 0.4f * sinf((float) M_PI * v)), -hd + d * v);
            }
            color_t k1 = stripes && (i & 1) ? other : c;
            mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(0, back - 5, 0), CLOTH(k1));
            mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(0, back + 5, 0), CLOTH(color_scale(k1, 0.65f)));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Senate. It stands at an angle on its plot: built along the axes here, then turned.

#define SENATE_TURN 0.2574f
#define SENATE_POLE_U 5.0f

static float pole_v(int i)
{
    return 3.08f - 0.807f * i;
}

/** The point (u, v) of the senate on its plot */
static vec3 senate_at(float u, float y, float v)
{
    return v3(u * cosf(SENATE_TURN) - v * sinf(SENATE_TURN), y, u * sinf(SENATE_TURN) + v * cosf(SENATE_TURN));
}

/** Gable roof with its ridge along x: tiled slopes in a frame of white marble, a pediment at each end */
static void temple_roof(mesh *m, float x0, float x1, float z0, float z1, float y, float rise, color_t tiles, color_t white, color_t field)
{
    const float zm = (z0 + z1) / 2, t = 0.05f;
    for (int side = 0; side < 2; side++) {
        float z = side ? z1 : z0, s = side ? 1.0f : -1.0f;
        vec3 in = v3((x0 + x1) / 2, y - 1, zm);
        mesh_quad_out(m, v3(x0, y + t, z), v3(x1, y + t, z), v3(x1, y + rise + t, zm), v3(x0, y + rise + t, zm), in, tiles);
        mesh_quad_out(m, v3(x0, y, z), v3(x1, y, z), v3(x1, y + rise, zm), v3(x0, y + rise, zm), v3(in.x, y + 9, zm), color_scale(white, 0.6f));
        // frame: along the eaves and up the verges
        decor_beam(m, v3(x0 - 0.03f, y + 0.035f, z + 0.005f * s), v3(x1 + 0.03f, y + 0.035f, z + 0.005f * s), 0.034f, white);
        for (int e = 0; e < 2; e++) {
            float x = e ? x1 + 0.005f : x0 - 0.005f;
            decor_beam(m, v3(x, y + 0.035f, z), v3(x, y + rise + 0.035f, zm), 0.036f, white);
        }
        for (int e = 0; e < 2 && side; e++) {
            float x = e ? x1 - 0.1f : x0 + 0.1f;
            mesh_tri_out(m, v3(x, y, z0 + 0.06f), v3(x, y, z1 - 0.06f), v3(x, y + rise - 0.01f, zm), v3((x0 + x1) / 2, y, zm), field);
        }
    }
    decor_beam(m, v3(x0 - 0.02f, y + rise + 0.05f, zm), v3(x1 + 0.02f, y + rise + 0.05f, zm), 0.034f, white);
}

/** The ground: cobbles all over the plot */
static void senate_plot(mesh *m, unsigned int seed)
{
    box(m, 0.01f, 0, 0.01f, 4.99f, 0.012f, 4.99f, COBBLES(color_vary(0xb4a88c, seed, 0.02f)));
}

/** Poles of the four ratings along the front, each on a stepped block, an eagle spread on top */
static void senate_poles(mesh *m, unsigned int seed)
{
    for (int i = 0; i < 4; i++) {
        float u = SENATE_POLE_U, v = pole_v(i);
        color_t c = ROCKY(color_vary(0xece6da, seed + (unsigned int) i, 0.03f));
        box(m, u - 0.12f, 0.02f, v - 0.12f, u + 0.12f, 0.07f, v + 0.12f, color_scale(c, 0.86f));
        box(m, u - 0.1f, 0.07f, v - 0.1f, u + 0.1f, 0.15f, v + 0.1f, c);
        box(m, u - 0.115f, 0.15f, v - 0.115f, u + 0.115f, 0.205f, v + 0.115f, c);
        mesh_cylinder(m, u, v, 0.018f, 0.2f, 1.78f, 8, 0x8a4e20, 0xa06030);
        int old = mesh_set_detail(m, 1);
        mesh_blob(m, u, 1.8f, v, 0.028f, 0.045f, 0.028f, 0xa0622c);
        for (int s = -1; s <= 1; s += 2) {
            decor_board(m, v3(u, 1.79f, v), v3(u - 0.02f, 1.84f, v + 0.13f * s), 0.05f, 0.012f, 0x8a5426);
            decor_board(m, v3(u - 0.02f, 1.835f, v + 0.1f * s), v3(u - 0.03f, 1.815f, v + 0.17f * s), 0.035f, 0.01f, 0x744420);
        }
        mesh_set_detail(m, old);
    }
}

/** Cypress of dense dark green with lighter tufts */
static void dark_cypress(mesh *m, float x, float z, float h, unsigned int seed)
{
    mesh_cylinder(m, x, z, 0.02f, 0, 0.1f, 6, 0x5a4028, 0);
    const float r = h * 0.15f, rr[] = { r * 0.5f, r, r * 0.92f, r * 0.7f, r * 0.42f, 0.004f }, hh[] = { 0.06f, h * 0.2f, h * 0.45f, h * 0.68f, h * 0.86f, h };
    shape_lathe(m, x, 0, z, rr, hh, 6, 9, PATTERN_COLOR(PATTERN_FOLIAGE, color_vary(0x1e5a34, seed, 0.06f)), 1);
    int old = mesh_set_detail(m, 1);
    static const color_t GREENS[3] = { 0x1c6a3c, 0x287848, 0x154a2a };
    for (int i = 0; i < 46; i++) {
        float t = 0.1f + 0.86f * rnd(seed, i), a = 6.2832f * rnd(seed, i + 50), f = r * (t < 0.3f ? 0.65f + 1.2f * t : 1.3f - 1.22f * t) + 0.004f, s = 0.022f + 0.02f * (1 - t);
        vec3 p = v3(x + cosf(a) * f, h * t, z + sinf(a) * f), side = v3(-sinf(a) * s, 0, cosf(a) * s), tip = v3(p.x + cosf(a) * s * 0.8f, p.y + s * 2.4f, p.z + sinf(a) * s * 0.8f);
        mesh_tri_out(m, v3_sub(p, side), v3_add(p, side), tip, v3(x, h * t - 0.2f, z), PATTERN_COLOR(PATTERN_FOLIAGE, GREENS[i % 3]));
    }
    mesh_set_detail(m, old);
}

/** Bed of grass with rounded ends behind a kerb of red stone: from x0 to x1 (the centres of its ends), r half its width */
static void grass_bed(mesh *m, float x0, float x1, float z, float r, unsigned int seed)
{
    enum { N = 9 };
    float end[2 * N], turn[2 * N];
    for (int i = 0; i < 2 * N; i++) {
        end[i] = i < N ? x0 : x1;
        turn[i] = (float) M_PI * ((i < N ? 0.5f : 1.5f) + (i % N) / (float) (N - 1));
    }
    for (int i = 0; i < 2 * N; i++) {
        int j = (i + 1) % (2 * N);
        float ca = cosf(turn[i]), sa = sinf(turn[i]), cb = cosf(turn[j]), sb = sinf(turn[j]);
#define RIM(q, cs, sn, rad, h) v3(end[q] + (cs) * (rad), h, z + (sn) * (rad))
        color_t red = ROCKY(color_vary(0xb4685c, seed + (unsigned int) i, 0.07f));
        vec3 in = v3((x0 + x1) / 2, 0, z);
        mesh_quad_out(m, RIM(i, ca, sa, r, 0), RIM(j, cb, sb, r, 0), RIM(j, cb, sb, r, 0.1f), RIM(i, ca, sa, r, 0.1f), in, color_scale(red, 0.85f));
        mesh_quad_out(m, RIM(i, ca, sa, r, 0.1f), RIM(j, cb, sb, r, 0.1f), RIM(j, cb, sb, r - 0.05f, 0.1f), RIM(i, ca, sa, r - 0.05f, 0.1f), v3(in.x, -9, z), red);
        mesh_tri_out(m, RIM(i, ca, sa, r - 0.05f, 0.09f), RIM(j, cb, sb, r - 0.05f, 0.09f), v3(in.x, 0.11f, z), v3(in.x, -9, z), TURFED(0x5c8a30));
#undef RIM
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 14; i++) {
        float x = x0 + (x1 - x0) * rnd(seed, i), dz = (r - 0.12f) * (2 * rnd(seed, i + 20) - 1);
        patch(m, x, 0.112f + 0.0004f * i, z + dz * 0.8f, 0.05f, 0.04f, 6, TURFED(i & 1 ? 0x4a7a28 : 0x7a9a3c), seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

/** Pavement of the forecourt with a pale edge */
static void forecourt(mesh *m, float u0, float u1, float v0, float v1, color_t c, color_t edge)
{
    box(m, u0, 0, v0, u1, 0.02f, v1, c);
    box(m, u0, 0, v1 - 0.03f, u1, 0.028f, v1, edge);
    box(m, u1 - 0.03f, 0, v0, u1, 0.028f, v1, edge);
}

void models_senate(mesh *m, unsigned int seed)
{
    const color_t white = WHITE_MARBLE(color_vary(0xf2ece0, seed, 0.02f)), grey = PATTERN_COLOR(PATTERN_STONE, color_vary(0xc4c0b8, seed + 1, 0.02f));
    const color_t tiles = TILED(color_vary(0xd87048, seed + 2, 0.04f)), bronze = 0xa86428;
    senate_plot(m, seed);
    int first = m->count;
    forecourt(m, 0.7f, 5.15f, 0.3f, 3.62f, COBBLES(color_vary(0xd89880, seed + 3, 0.02f)), ROCKY(0xf0e8c8));
    // four steps all round
    const float u0 = 1.25f, u1 = 4.17f, v0 = 0.84f, v1 = 3.07f, top = 0.3f;
    for (int i = 0; i < 4; i++) {
        float d = 0.075f * (4 - i);
        color_t c = WHITE_MARBLE(color_vary(0xf6eedc, seed + 10 + (unsigned int) i, 0.02f));
        mesh_box(m, u0 - d, top * i / 4 + 0.01f, v0 - d, u1 + d, top * (i + 1) / 4, v1 + d, color_scale(c, 0.8f), c);
    }
    box(m, u0, top - 0.03f, v0, u1, top, v1, SANDY(0xf8ecd4));
    // the hall within: courses of grey stone, open at the front between two piers
    const float h0 = u0 + 0.34f, h1 = u1 - 0.6f, g0 = v0 + 0.4f, g1 = v1 - 0.4f, beam = top + 1.03f;
    box(m, h0, top, g0, h1, beam, g1, MASONRY(color_vary(0xb8b4aa, seed + 4, 0.02f)));
    for (int k = 0; k < 2; k++) {
        float v = k ? g1 : g0, s = k ? 0.012f : -0.012f;
        for (int i = 0; i < 7; i++) {
            float u = h0 + 0.05f + (h1 - h0 - 0.1f) * i / 6;
            box(m, u - 0.05f, top, v + s - 0.01f, u + 0.05f, beam, v + s + 0.01f, grey);
        }
    }
    box(m, h1 - 0.02f, top, (g0 + g1) / 2 - 0.36f, h1 + 0.006f, top + 0.82f, (g0 + g1) / 2 + 0.36f, 0x241e1a);
    box(m, h1 - 0.02f, top + 0.82f, (g0 + g1) / 2 - 0.44f, h1 + 0.03f, top + 0.89f, (g0 + g1) / 2 + 0.44f, white);
    for (int k = -1; k <= 1; k += 2) {
        box(m, h1 - 0.02f, top, (g0 + g1) / 2 + k * 0.4f - 0.04f, h1 + 0.03f, top + 0.82f, (g0 + g1) / 2 + k * 0.4f + 0.04f, white);
        box(m, h1, top + 0.02f, (g0 + g1) / 2 + k * 0.17f - 0.15f, h1 + 0.012f, top + 0.8f, (g0 + g1) / 2 + k * 0.17f + 0.15f, BOARDS(0x5a3a22));
    }
    // the columns: nine along the sides, seven at the ends
    const float cu0 = 1.4f, cu1 = 4.07f, cv0 = 1.0f, cv1 = 2.92f, r = 0.056f;
    for (int i = 0; i < 9; i++) {
        float u = cu0 + (cu1 - cu0) * i / 8;
        column(m, u, cv0, top, beam, r, COL_DORIC, white);
        column(m, u, cv1, top, beam, r, COL_DORIC, white);
    }
    for (int i = 1; i < 6; i++) {
        float v = cv0 + (cv1 - cv0) * i / 6;
        column(m, cu0, v, top, beam, r, COL_DORIC, white);
        column(m, cu1, v, top, beam, r, COL_DORIC, white);
        column(m, cu1 - 0.3f, v, top, beam, r * 0.9f, COL_DORIC, color_scale(white, 0.92f));
    }
    // the beam over them: grey blocks with dark gaps, bronze bosses, a white cornice
    const float e0 = cu0 - 0.08f, e1 = cu1 + 0.08f, f0 = cv0 - 0.08f, f1 = cv1 + 0.08f;
    box(m, e0, beam, f0, e1, beam + 0.07f, f1, grey);
    box(m, e0 + 0.015f, beam + 0.07f, f0 + 0.015f, e1 - 0.015f, beam + 0.15f, f1 - 0.015f, color_scale(grey, 0.6f));
    int old = mesh_set_detail(m, 1);
    for (int side = 0; side < 4; side++) {
        int along = side & 1;   // 0: along u, 1: along v
        int n = along ? 13 : 19;
        for (int i = 0; i < n; i++) {
            float t = (i + 0.5f) / n, u = along ? (side == 1 ? e1 : e0) : e0 + (e1 - e0) * t, v = along ? f0 + (f1 - f0) * t : (side ? f1 : f0);
            float a = along ? 0.004f : 0.045f, b = along ? 0.045f : 0.004f;
            box(m, u - a, beam + 0.07f, v - b, u + a, beam + 0.15f, v + b, grey);
            if (!(i & 1)) {
                mesh_blob(m, u, beam + 0.075f, v, along ? 0.014f : 0.026f, 0.026f, along ? 0.026f : 0.014f, bronze);
            }
        }
    }
    mesh_set_detail(m, old);
    box(m, e0 - 0.04f, beam + 0.15f, f0 - 0.04f, e1 + 0.04f, beam + 0.2f, f1 + 0.04f, white);
    const float ry = beam + 0.2f, rise = 0.6f, r0 = e0 - 0.09f, r1 = e1 + 0.09f, s0 = f0 - 0.1f, s1 = f1 + 0.1f, vm = (s0 + s1) / 2;
    temple_roof(m, r0, r1, s0, s1, ry, rise, tiles, white, WHITE_MARBLE(0x8c8a86));
    // carved figures of bronze and stone in both pediments
    for (int e = 0; e < 2; e++) {
        float x = e ? r1 - 0.07f : r0 + 0.07f;
        for (int i = -5; i <= 5; i++) {
            float h = (rise - 0.05f) * (1 - (i < 0 ? -i : i) / 6.4f) * 0.82f, v = vm + i * 0.165f;
            statue_fig(m, x, v, ry + 0.02f, h, i & 1 ? 0xd8d2c4 : 0xb06a34, i % 3 ? POSE_ORATOR : POSE_PLAIN, e ? FACE_EAST : FACE_WEST, i & 1 ? 0xd8d2c4 : 0xb06a34);
        }
    }
    // bronze palmettes at the corners and the ends of the ridge
    for (int e = 0; e < 2; e++) {
        for (int k = 0; k < 3; k++) {
            float x = e ? r1 : r0, v = k == 0 ? s0 : (k == 1 ? vm : s1), y = ry + (k == 1 ? rise : 0) + 0.07f;
            for (int q = -1; q <= 1; q++) {
                decor_board(m, v3(x, y, v), v3(x, y + 0.13f - 0.03f * (q * q), v + 0.05f * q), 0.045f, 0.02f, bronze);
            }
            mesh_blob(m, x, y + 0.02f, v, 0.025f, 0.03f, 0.03f, color_scale(bronze, 0.85f));
        }
    }
    senate_poles(m, seed + 20);
    // cypresses in long beds beside it
    for (int side = 0; side < 2; side++) {
        float v = side ? 0.14f : 3.87f;
        grass_bed(m, 1.38f, 2.98f, v, 0.25f, seed + 30 + (unsigned int) side);
        for (int i = 0; i < 4; i++) {
            dark_cypress(m, 1.36f + 0.55f * i, v, 0.78f + 0.08f * rnd(seed, 40 + i + side * 5), seed + 41 + (unsigned int) (i + side * 4));
        }
    }
    settle(m, first, -SENATE_TURN, 0, 0, 0);
}

/** The high base of the grand senate, its front hollowed out in the middle; the slab on it stands out by `lip` */
static void hollowed_block(mesh *m, float u0, float u1, float v0, float v1, float y0, float y1, float lip, color_t side, color_t top)
{
    enum { N = 9 };
    const float vm = (v0 + v1) / 2, r = 0.34f - lip;
    float pu[N + 4], pv[N + 4];
    int n = 0;
    pu[n] = u1 + lip, pv[n++] = v0 - lip;
    for (int i = 0; i < N; i++) {
        float a = (float) M_PI * i / (N - 1);
        pu[n] = u1 + lip - r * 0.9f * sinf(a);
        pv[n++] = vm - r * cosf(a);
    }
    pu[n] = u1 + lip, pv[n++] = v1 + lip;
    const float back = u1 - 0.6f;
    for (int i = 0; i + 1 < n; i++) {
        float w = (pv[i] + pv[i + 1]) / 2;
        vec3 in = v3(back - 2, y0, w);
        mesh_quad_out(m, v3(pu[i], y0, pv[i]), v3(pu[i + 1], y0, pv[i + 1]), v3(pu[i + 1], y1, pv[i + 1]), v3(pu[i], y1, pv[i]), in, side);
        mesh_quad_out(m, v3(back, y1, pv[i]), v3(back, y1, pv[i + 1]), v3(pu[i + 1], y1, pv[i + 1]), v3(pu[i], y1, pv[i]), v3(back, y1 - 9, w), top);
    }
    mesh_box(m, u0 - lip, y0, v0 - lip, back, y1, v1 + lip, side, top);
    for (int k = 0; k < 2; k++) {
        float v = k ? v1 + lip : v0 - lip;
        mesh_quad_out(m, v3(back, y0, v), v3(u1 + lip, y0, v), v3(u1 + lip, y1, v), v3(back, y1, v), v3(u1, y0, vm), side);
    }
}

void models_senate_grand(mesh *m, unsigned int seed)
{
    const color_t white = WHITE_MARBLE(color_vary(0xf4f0e8, seed, 0.02f)), pale = WHITE_MARBLE(color_vary(0xeef2f2, seed + 1, 0.02f)), course = MASONRY(color_vary(0xc6c0b4, seed + 2, 0.02f));
    const color_t shaft = WHITE_MARBLE(color_vary(0xdce6f0, seed + 3, 0.01f)), tiles = TILED(color_vary(0xd87048, seed + 4, 0.04f)), stone = ROCKY(0xf0ece4);
    const float u0 = 0.86f, u1 = 4.3f, v0 = 0.77f, v1 = 2.98f, top = 0.42f;
    senate_plot(m, seed);
    int first = m->count;
    // forecourt of blue and violet marble in panels
    forecourt(m, 4.0f, 5.14f, 0.15f, 3.77f, WHITE_MARBLE(0xd8f0f4), WHITE_MARBLE(0xf0fafa));
    for (int i = 0; i < 4; i++) {
        float a = 0.27f + 0.88f * i;
        box(m, 4.4f, 0, a, 5.04f, 0.023f, a + 0.72f, WHITE_MARBLE(i & 1 ? 0xb8e4e8 : 0xe4dcf0));
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 5; k++) {
            patch(m, 4.52f + 0.42f * rnd(seed, i * 9 + k), 0.024f + 0.0006f * k, a + 0.12f + 0.46f * rnd(seed, i * 9 + k + 50), 0.1f, 0.13f, 7, WHITE_MARBLE(k & 1 ? 0xd4c4e4 : 0xa4dce0), seed + (unsigned int) (i * 9 + k));
        }
        mesh_set_detail(m, old);
    }
    // the base
    hollowed_block(m, u0 - 0.03f, u1 + 0.03f, v0 - 0.03f, v1 + 0.03f, 0, 0.07f, 0, stone, stone);
    hollowed_block(m, u0, u1, v0, v1, 0.07f, top - 0.05f, 0, course, course);
    hollowed_block(m, u0, u1, v0, v1, top - 0.05f, top, 0.04f, stone, pale);
    // a terrace along each side with stairs at its ends
    for (int side = 0; side < 2; side++) {
        const float a = side ? v0 - 0.56f : v1, b = side ? v0 : v1 + 0.56f, h = 0.32f, mid = (a + b) / 2, yaw = side ? (float) M_PI : 0;
        const float outer = side ? a : b;
        box(m, 1.45f, 0, a, 3.52f, h - 0.04f, b, course);
        box(m, 1.42f, h - 0.04f, a - (side ? 0.03f : 0), 3.55f, h, b + (side ? 0 : 0.03f), pale);
        steps(m, 1.14f, mid, -EAST, 0.5f, 0.3f, 0.01f, h, 5, seed + 5);
        // landing at the front corner: up to the terrace, down to the front and to the side
        box(m, 3.52f, 0, a, 4.0f, 0.17f, b, course);
        box(m, 3.52f, 0.14f, a, 4.02f, 0.18f, b, pale);
        steps(m, 3.86f, mid, EAST, 0.5f, 0.3f, 0.17f, h, 4, seed + 6);
        steps(m, 4.26f, mid, EAST, 0.5f, 0.26f, 0.01f, 0.18f, 4, seed + 7);
        steps(m, 3.78f, outer + (side ? -0.2f : 0.2f), yaw, 0.42f, 0.2f, 0.01f, 0.18f, 4, seed + 8);
        // panels in the wall of the terrace
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 5; i++) {
            float u = 1.62f + 0.42f * i, s = side ? -0.006f : 0.006f;
            box(m, u - 0.012f, 0.03f, outer + s - 0.006f, u + 0.012f, h - 0.05f, outer + s + 0.006f, color_scale(stone, 0.8f));
        }
        for (int i = 0; i < 9; i++) {
            float u = 1.6f + 0.21f * i;
            box(m, u, h, a + 0.03f, u + 0.008f, h + 0.002f, b - 0.03f, color_scale(pale, 0.86f));
        }
        mesh_set_detail(m, old);
    }
    // the hall: panels of grey-green marble between pale piers, the front open to a dark room
    const float cu0 = 0.98f, cu1 = 3.84f, cv0 = 0.92f, cv1 = 2.83f, beam = top + 1.06f, r = 0.068f;
    const float h0 = cu0 + 0.34f, h1 = cu1 - 0.62f, g0 = cv0 + 0.34f, g1 = cv1 - 0.34f, gm = (g0 + g1) / 2;
    box(m, h0, top, g0, h1, beam, g1, WHITE_MARBLE(color_vary(0xa8b4ac, seed + 9, 0.02f)));
    for (int k = 0; k < 2; k++) {
        float v = k ? g1 : g0, s = k ? 0.01f : -0.01f;
        for (int i = 0; i < 7; i++) {
            float u = h0 + 0.04f + (h1 - h0 - 0.08f) * i / 6;
            box(m, u - 0.04f, top, v + s - 0.012f, u + 0.04f, beam, v + s + 0.012f, pale);
        }
        box(m, h0, top, v + s - 0.014f, h1, top + 0.1f, v + s + 0.014f, color_scale(pale, 0.9f));
        box(m, h0, beam - 0.12f, v + s - 0.014f, h1, beam - 0.05f, v + s + 0.014f, color_scale(pale, 0.9f));
    }
    for (int i = 0; i < 5; i++) {
        float v = g0 + (g1 - g0) * i / 4;
        box(m, h0 - 0.02f, top, v - 0.04f, h0, beam, v + 0.04f, pale);
    }
    box(m, h1 - 0.02f, top, gm - 0.3f, h1 + 0.008f, top + 0.78f, gm + 0.3f, WINDOW);
    for (int k = -1; k <= 1; k += 2) {
        box(m, h1 - 0.02f, top, gm + k * 0.35f - 0.05f, h1 + 0.04f, top + 0.78f, gm + k * 0.35f + 0.05f, white);
        box(m, h1, top, gm + k * 0.53f - 0.1f, h1 + 0.012f, top + 0.78f, gm + k * 0.53f + 0.1f, 0x4a6a78);
        // braziers of stone before the door
        box(m, h1 + 0.14f, top, gm + k * 0.52f - 0.08f, h1 + 0.3f, top + 0.12f, gm + k * 0.52f + 0.08f, stone);
        person_ball(m, v3(h1 + 0.22f, top + 0.2f, gm + k * 0.52f), 0.085f, 0.08f, 0.085f, 9, 5, stone, stone);
    }
    box(m, h1 - 0.02f, top + 0.78f, gm - 0.46f, h1 + 0.06f, top + 0.87f, gm + 0.46f, white);
    // columns of blue-white marble on stepped blocks: seven along the sides, five at the ends
    for (int i = 0; i < 7 * 5; i++) {
        int a = i % 7, b = i / 7;
        if (a > 0 && a < 6 && b > 0 && b < 4) {
            continue;
        }
        float u = cu0 + (cu1 - cu0) * a / 6, v = cv0 + (cv1 - cv0) * b / 4;
        box(m, u - 0.125f, top, v - 0.125f, u + 0.125f, top + 0.05f, v + 0.125f, stone);
        box(m, u - 0.095f, top + 0.05f, v - 0.095f, u + 0.095f, top + 0.11f, v + 0.095f, stone);
        column(m, u, v, top + 0.1f, beam, r, COL_CORINTHIAN, shaft);
    }
    // the beam: a blue line, a red band, white mouldings with teeth
    const float e0 = cu0 - 0.09f, e1 = cu1 + 0.09f, f0 = cv0 - 0.09f, f1 = cv1 + 0.09f;
    box(m, e0, beam, f0, e1, beam + 0.05f, f1, PLASTERED(0x3a66a8));
    box(m, e0 - 0.008f, beam + 0.05f, f0 - 0.008f, e1 + 0.008f, beam + 0.075f, f1 + 0.008f, white);
    box(m, e0, beam + 0.075f, f0, e1, beam + 0.125f, f1, PLASTERED(0xa82430));
    box(m, e0 - 0.02f, beam + 0.125f, f0 - 0.02f, e1 + 0.02f, beam + 0.15f, f1 + 0.02f, white);
    box(m, e0, beam + 0.15f, f0, e1, beam + 0.2f, f1, color_scale(stone, 0.55f));
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 34; i++) {
            float u = e0 + (e1 - e0) * (i + 0.5f) / 34, v = k ? f1 : f0;
            box(m, u - 0.026f, beam + 0.155f, v - 0.02f, u + 0.026f, beam + 0.2f, v + 0.02f, stone);
        }
        for (int i = 0; i < 22; i++) {
            float v = f0 + (f1 - f0) * (i + 0.5f) / 22, u = k ? e1 : e0;
            box(m, u - 0.02f, beam + 0.155f, v - 0.026f, u + 0.02f, beam + 0.2f, v + 0.026f, stone);
        }
    }
    mesh_set_detail(m, old);
    box(m, e0 - 0.05f, beam + 0.2f, f0 - 0.05f, e1 + 0.05f, beam + 0.24f, f1 + 0.05f, white);
    const float ry = beam + 0.24f, rise = 0.62f, r0 = e0 - 0.09f, r1 = e1 + 0.09f, s0 = f0 - 0.1f, s1 = f1 + 0.1f, vm = (s0 + s1) / 2;
    temple_roof(m, r0, r1, s0, s1, ry, rise, tiles, white, PLASTERED(0xb81810));
    // the pediments: golden flames round a red sun
    old = mesh_set_detail(m, 1);
    for (int e = 0; e < 2; e++) {
        float x = e ? r1 - 0.085f : r0 + 0.085f, d = e ? 0.008f : -0.008f;
        vec3 in = v3((r0 + r1) / 2, ry, vm);
        for (int i = -8; i <= 8; i++) {
            float v = vm + 0.115f * i, room = (rise - 0.02f) * (1 - fabsf(v - vm) / ((s1 - s0) / 2)), w = 0.068f;
            float h = room * (0.62f + 0.3f * rnd(seed, 60 + i + 9)), lean = 0.04f * (i & 1 ? 1 : -1);
            color_t gold = i % 3 ? 0xd8a828 : 0xc87820;
            mesh_tri_out(m, v3(x + d, ry + 0.02f, v - w), v3(x + d, ry + 0.02f, v + w), v3(x + d, ry + 0.02f + h, v + lean), in, gold);
            mesh_tri_out(m, v3(x + 1.5f * d, ry + 0.02f, v - w * 0.4f), v3(x + 1.5f * d, ry + 0.02f, v + w * 0.4f), v3(x + 1.5f * d, ry + 0.02f + h * 0.6f, v + lean * 0.5f), in, 0xa82010);
        }
        person_ball(m, v3(x + d, ry + 0.17f, vm), 0.03f, 0.13f, 0.17f, 12, 6, 0xe01414, 0xc01010);
        for (int i = 0; i < 14; i++) {
            for (int k = -1; k <= 1; k += 2) {
                // teeth under the raking cornice
                float t = (i + 0.5f) / 14, v = vm + k * (s1 - vm - 0.05f) * (1 - t);
                box(m, x + d - 0.012f, ry + rise * t - 0.03f, v - 0.02f, x + d + 0.012f, ry + rise * t, v + 0.02f, stone);
            }
        }
    }
    mesh_set_detail(m, old);
    // stone knobs at the back, dark figures at the front
    for (int e = 0; e < 2; e++) {
        for (int k = 0; k < 3; k++) {
            float x = e ? r1 - 0.02f : r0 + 0.02f, v = k == 0 ? s0 : (k == 1 ? vm : s1), y = ry + (k == 1 ? rise : 0) + 0.07f;
            box(m, x - 0.04f, y - 0.01f, v - 0.04f, x + 0.04f, y + 0.04f, v + 0.04f, stone);
            if (e) {
                statue_fig(m, x, v, y + 0.04f, 0.2f, 0x5a4a34, POSE_VICTORY, FACE_EAST, 0x5a4a34);
            } else {
                person_ball(m, v3(x, y + 0.08f, v), 0.045f, 0.055f, 0.045f, 8, 5, ROCKY(0xd8d2c0), ROCKY(0xa8a294));
            }
        }
    }
    senate_poles(m, seed + 20);
    settle(m, first, -SENATE_TURN, 0, 0, 0);
    // two cypresses in a round bed at the corner, where the picture has them
    grass_bed(m, 1.0f, 1.0f, 4.5f, 0.42f, seed + 30);
    dark_cypress(m, 0.84f, 4.4f, 0.8f, seed + 31);
    dark_cypress(m, 1.2f, 4.56f, 0.66f, seed + 32);
}

void models_senate_moving(mesh *m, int state, float t)
{
    // the flags of culture, prosperity, peace and favour hang as high as the ratings
    static const color_t FLAG[4] = { 0xe02a20, 0x2a50d0, 0xf0c820, 0x2a2628 };
    int first = m->count;
    for (int i = 0; i < 4; i++) {
        float level = ((state >> (4 + 4 * i)) & 15) / 10.0f, y = 0.62f + 1.08f * level;
        float x = SENATE_POLE_U, z = pole_v(i);
        models_cloth(m, v3(x, y, z), v3(x, y - 0.3f, z), v3(0.06f, -0.03f, -0.46f), v3(1, 0, 0.12f), 0.06f, t + 0.23f * i,
            FLAG[i], color_scale(FLAG[i], 0.8f));
        mesh_box_c(m, x, z, 0.024f, 0.024f, y - 0.31f, y + 0.012f, GOLD, GOLD);
    }
    settle(m, first, -SENATE_TURN, 0, 0, 0);
    // people without work sit before the stairs
    static const float U[5] = { 4.72f, 4.66f, 4.7f, 4.62f, 4.74f }, V[5] = { 2.6f, 1.2f, 2.0f, 3.3f, 0.6f };
    static const float H[5] = { 1.2f, 2.0f, 1.6f, 0.4f, 2.6f };
    static const color_t CLOTHES[5] = { 0xf0ece4, 0xd8b888, 0xf4f0e8, 0xb8a080, 0xe8e0d0 };
    for (int i = 0; i < ((state >> 1) & 7) && i < 5; i++) {
        vec3 p = senate_at(U[i], 0.024f, V[i]);
        person_idler(m, p.x, p.y, p.z, 0.42f, H[i], CLOTHES[i]);
    }
}

// ---------------------------------------------------------------------------------------------
// Forum

/** Stall w wide, its front towards +z: a table of brown wood under a small sheet; goods: 0 = pots, 1 = flowers and glass */
static void forum_stall(mesh *m, float x, float z, float yaw, float w, float d, color_t cloth, int goods, unsigned int seed)
{
    static const color_t BRIGHT[6] = { 0xb01c90, 0x18a050, 0x4050d8, 0x10803c, 0x8a1c78, 0x5a68e8 };
    const color_t wood = TIMBER(color_vary(0x8a5430, seed, 0.06f));
    const float hw = w / 2, hd = d / 2, ty = 0.12f, back = 0.31f, front = 0.27f;
    int first = m->count;
    for (int i = 0; i < 4; i++) {
        float px = i & 1 ? hw - 0.01f : -hw + 0.01f, pz = i & 2 ? hd - 0.01f : -hd + 0.01f;
        // the front posts of a stall with bright goods end at the table
        decor_beam(m, v3(px, 0, pz), v3(px, goods && (i & 2) ? ty : (i & 2 ? front : back), pz), 0.009f, wood);
    }
    mesh_box(m, -hw, ty - 0.022f, -hd, hw, ty, hd, wood, TIMBER(0xa86a3c));
    int old = mesh_set_detail(m, 1);
    box(m, -hw, 0.05f, -hd + 0.02f, hw, 0.06f, hd - 0.02f, wood);
    for (int i = 0; i < 8; i++) {
        float px = -hw + 0.03f + (w - 0.06f) * (i % 4 + 0.5f) / 4, pz = hd * (i < 4 ? 0.42f : -0.35f);
        if (goods) {
            heap(m, px, ty + 0.012f, pz, 0.028f + 0.008f * rnd(seed, i), BRIGHT[(i * 5 + (int) (seed & 7)) % 6], seed + (unsigned int) i);
        } else {
            pot(m, px, ty, pz, 0.06f + 0.03f * rnd(seed, i), 0.022f, 0, i & 1 ? 0xb8b0a4 : 0x6a5848, 0);
        }
    }
    mesh_set_detail(m, old);
    if (goods) {
        int own = m->count;
        sheet(m, w + 0.02f, d * 0.62f, back, back - 0.05f, 0.015f, cloth, 0, 0);
        settle(m, own, 0, 0, 0, -hd * 0.45f);
    } else {
        sheet(m, w + 0.03f, d + 0.03f, back, front, 0.02f, cloth, 0, 0);
        for (int k = 0; k < 2; k++) {
            float pz = k ? hd : -hd, y = k ? front : back;
            mesh_quad_out(m, v3(-hw - 0.01f, y, pz), v3(hw + 0.01f, y, pz), v3(hw + 0.01f, y - 0.03f, pz), v3(-hw - 0.01f, y - 0.03f, pz), v3(0, y, 0), CLOTH(color_scale(cloth, 0.9f)));
        }
    }
    settle(m, first, yaw, x, 0.025f, z);
}

/** Folding stool: two crossed pairs of curved legs and a seat */
static void stool(mesh *m, float x, float z, float yaw, color_t c)
{
    int first = m->count;
    for (int k = -1; k <= 1; k += 2) {
        for (int s = -1; s <= 1; s += 2) {
            const vec3 leg[4] = { v3(0.05f * s, 0, 0.035f * k), v3(0.02f * s, 0.045f, 0.035f * k), v3(-0.025f * s, 0.075f, 0.035f * k), v3(-0.05f * s, 0.12f, 0.035f * k) };
            const float r[4] = { 0.007f, 0.007f, 0.007f, 0.007f };
            person_tube(m, leg, r, 4, 4, c);
        }
    }
    box(m, -0.055f, 0.115f, -0.045f, 0.055f, 0.13f, 0.045f, CLOTH(0xe8dcc4));
    settle(m, first, yaw, x, 0.025f, z);
}

/** The mosaic in the middle of the square: a star with six points in a hexagon, a grey field with a flower */
static void mosaic(mesh *m, float cx, float cz, float r, float y)
{
    static const color_t RIM = 0xb8b8b0, PALE = 0xe0d0b8, ROSE = 0xc89484, SLATE_GREEN = 0x84948c;
    const vec3 below = v3(cx, y - 9, cz), c = v3(cx, y, cz);
#define SPOT(a, rad, h) v3(cx + (rad) * cosf(a), y + (h), cz + (rad) * sinf(a))
    for (int i = 0; i < 6; i++) {
        float a = (float) M_PI * (i / 3.0f + 0.25f), b = a + (float) M_PI / 3, mid = (a + b) / 2, in = r * 0.92f;
        mesh_tri_out(m, c, SPOT(a, r, 0), SPOT(b, r, 0), below, SANDY(RIM));
        mesh_tri_out(m, c, SPOT(a, in, 0.0022f), SPOT(b, in, 0.0022f), below, SANDY(PALE));
        // each point of the star in two tones; between them a slim rose triangle at the rim
        mesh_tri_out(m, SPOT(a, in, 0.0045f), SPOT(a + 0.52f, in * 0.52f, 0.0045f), SPOT(a, in * 0.4f, 0.0045f), below, SANDY(ROSE));
        mesh_tri_out(m, SPOT(a, in, 0.0045f), SPOT(a - 0.52f, in * 0.52f, 0.0045f), SPOT(a, in * 0.4f, 0.0045f), below, SANDY(0xd8c0b0));
        mesh_tri_out(m, SPOT(a + 0.12f, in * 0.93f, 0.0045f), SPOT(b - 0.12f, in * 0.93f, 0.0045f), SPOT(mid, in * 0.66f, 0.0045f), below, SANDY(0xc89c90));
        mesh_tri_out(m, SPOT(a, 0, 0.0065f), SPOT(a, r * 0.5f, 0.0065f), SPOT(b, r * 0.5f, 0.0065f), below, SANDY(0xc0c4b8));
        mesh_tri_out(m, SPOT(a, 0, 0.0085f), SPOT(a, r * 0.46f, 0.0085f), SPOT(b, r * 0.46f, 0.0085f), below, SANDY(SLATE_GREEN));
    }
    for (int i = 0; i < 4; i++) {
        float a = (float) M_PI * (i / 2.0f + 0.1f);
        mesh_quad_out(m, c, SPOT(a - 0.45f, r * 0.1f, 0.0105f), SPOT(a, r * 0.2f, 0.0105f), SPOT(a + 0.45f, r * 0.1f, 0.0105f), below, SANDY(i & 1 ? 0xd8b8b0 : 0xe4dcc8));
    }
#undef SPOT
}

/** Golden eagle on a ball, wings raised; heading as for a person */
static void eagle(mesh *m, float x, float y, float z, float s, float yaw)
{
    const color_t gold = 0xc88428, dark = 0x8a5420;
    int first = m->count;
    person_ball(m, v3(0, 0.06f * s, 0), 0.055f * s, 0.055f * s, 0.055f * s, 10, 7, 0xe8a030, 0xb06a1c);
    for (int k = -1; k <= 1; k += 2) {
        decor_beam(m, v3(0.02f * s * k, 0.11f * s, 0), v3(0.022f * s * k, 0.2f * s, 0), 0.01f * s, dark);
    }
    person_ball(m, v3(0, 0.27f * s, 0.0f), 0.05f * s, 0.095f * s, 0.055f * s, 10, 7, gold, dark);
    person_ball(m, v3(0, 0.385f * s, 0.025f * s), 0.03f * s, 0.034f * s, 0.036f * s, 9, 6, gold, gold);
    mesh_tri_out(m, v3(-0.012f * s, 0.385f * s, 0.055f * s), v3(0.012f * s, 0.385f * s, 0.055f * s), v3(0, 0.365f * s, 0.085f * s), v3(0, 0.36f * s, 0), 0xe8b040);
    mesh_quad_out(m, v3(-0.03f * s, 0.2f * s, -0.03f * s), v3(0.03f * s, 0.2f * s, -0.03f * s), v3(0.045f * s, 0.12f * s, -0.085f * s), v3(-0.045f * s, 0.12f * s, -0.085f * s), v3(0, 0.3f * s, 0.2f * s), dark);
    mesh_quad_out(m, v3(-0.03f * s, 0.2f * s, -0.03f * s), v3(0.03f * s, 0.2f * s, -0.03f * s), v3(0.045f * s, 0.12f * s, -0.085f * s), v3(-0.045f * s, 0.12f * s, -0.085f * s), v3(0, 0, -0.4f * s), gold);
    for (int k = -1; k <= 1; k += 2) {
        // the arm of the wing goes out and up, five feathers hang from it
        vec3 arm[4] = { v3(0.035f * s * k, 0.31f * s, 0), v3(0.12f * s * k, 0.36f * s, -0.02f * s), v3(0.2f * s * k, 0.43f * s, -0.03f * s), v3(0.27f * s * k, 0.52f * s, -0.03f * s) };
        const float w[4] = { 0.026f * s, 0.02f * s, 0.015f * s, 0.006f * s };
        person_tube(m, arm, w, 4, 6, gold);
        vec3 last_a = arm[0], last_b = arm[0];
        for (int i = 0; i < 6; i++) {
            float t = (i + 0.4f) / 6, u = t * 3;
            int j = (int) u > 2 ? 2 : (int) u;
            vec3 a = v3_add(arm[j], v3_scale(v3_sub(arm[j + 1], arm[j]), u - j));
            vec3 b = v3(a.x + (0.02f + 0.06f * t) * s * k, a.y - (0.15f - 0.05f * t) * s, a.z - 0.02f * s);
            decor_board(m, a, b, 0.045f * s, 0.008f * s, i & 1 ? dark : 0xa86c24);
            if (i) {
                mesh_quad_out(m, last_a, a, b, last_b, v3(a.x, a.y, a.z - 1), gold);
                mesh_quad_out(m, last_a, a, b, last_b, v3(a.x, a.y, a.z + 1), dark);
            }
            last_a = a;
            last_b = b;
        }
    }
    settle(m, first, yaw, x, y, z);
}

/** Statue of pale grey stone on a square block */
static void forum_statue(mesh *m, float x, float z, float h, person_dress dress, person_head head, float yaw, int spear, unsigned int seed)
{
    const color_t grey = WHITE_MARBLE(color_vary(0xcacccc, seed, 0.02f));
    box(m, x - 0.11f, 0.02f, z - 0.11f, x + 0.11f, 0.05f, z + 0.11f, color_scale(grey, 0.85f));
    box(m, x - 0.09f, 0.05f, z - 0.09f, x + 0.09f, 0.13f, z + 0.09f, grey);
    box(m, x - 0.105f, 0.13f, z - 0.105f, x + 0.105f, 0.16f, z + 0.105f, grey);
    person p = person_statue(dress, head, grey);
    p.bulk = 1.04f;
    p.foot_l = v3(0.1f, 0, -0.07f);
    p.hand_r = spear ? v3(0.1f, 0.86f, 0.22f) : v3(0.2f, 0.62f, 0.12f);
    p.hand_l = v3(0.12f, 0.56f, -0.12f);
    p.look = 0.25f;
    person_joints at = person_build(m, x, 0.16f, z, h, yaw, &p);
    if (spear) {
        mesh_cylinder(m, at.hand_r.x, at.hand_r.z, 0.007f, 0.16f, 0.16f + h * 1.1f, 6, grey, grey);
    }
}

void models_forum(mesh *m, unsigned int seed)
{
    const color_t stone = color_vary(0xe8e0cc, seed + 1, 0.02f), bronze = 0x8a5830;
    box(m, 0.02f, 0, 0.02f, 1.98f, 0.02f, 1.98f, COBBLES(color_vary(0xe8d6b8, seed, 0.02f)));
    mosaic(m, 1.03f, 1.28f, 0.6f, 0.0215f);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 26; i++) {
        // paving stones along the edge, a little higher and lighter than the rest
        float s = 0.05f + 1.9f * (i % 13) / 13;
        box(m, i < 13 ? s : 1.9f, 0, i < 13 ? 1.9f : s, i < 13 ? s + 0.135f : 1.975f, 0.026f, i < 13 ? 1.975f : s + 0.135f, ROCKY(color_vary(0xeadcc0, seed + (unsigned int) i, 0.06f)));
    }
    mesh_set_detail(m, old);
    // slender arches along the two sides at the back, five on each
    const float a0 = 0.14f, a1 = 1.76f, step = (a1 - a0) / 5, spring = 0.44f;
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i <= 5; i++) {
            float s = a0 + step * i, x = side ? s : a0, z = side ? a0 : s;
            if (i || side) {
                static const float R[] = { 0.044f, 0.044f, 0.03f, 0.027f, 0.036f, 0.036f }, H[] = { 0.02f, 0.05f, 0.06f, 0.41f, 0.42f, 0.45f };
                shape_lathe(m, x, 0, z, R, H, 6, 8, WHITE_MARBLE(stone), 0);
            }
            if (i < 5) {
                slim_arch(m, x, z, side ? s + step : a0, side ? a0 : s + step, 0, spring, 0.032f, WHITE_MARBLE(stone));
            }
        }
    }
    // the red column: a bronze foot in tiers, gilded writing round the shaft, a bronze head and the eagle
    const float cx = 0.46f, cz = 0.8f;
    static const float TIER[6][3] = { { 0.135f, 0.02f, 0.06f }, { 0.115f, 0.06f, 0.09f }, { 0.095f, 0.09f, 0.2f }, { 0.115f, 0.2f, 0.225f }, { 0.095f, 0.225f, 0.26f }, { 0.075f, 0.26f, 0.29f } };
    for (int i = 0; i < 6; i++) {
        box(m, cx - TIER[i][0], TIER[i][1], cz - TIER[i][0], cx + TIER[i][0], TIER[i][2], cz + TIER[i][0], TIMBER(color_vary(i & 1 ? 0xa06c3c : bronze, seed + (unsigned int) i, 0.05f)));
    }
    mesh_cylinder(m, cx, cz, 0.054f, 0.29f, 1.32f, 14, PLASTERED(0xc01c10), 0);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float a = (float) M_PI * (0.5f * i + 0.25f), dx = cosf(a) * 0.056f, dz = sinf(a) * 0.056f;
        for (int k = 0; k < 15; k++) {
            float y = 0.35f + 0.062f * k, w = 0.012f + 0.006f * rnd(seed, i * 20 + k), px = -dz / 0.056f * w, pz = dx / 0.056f * w;
            mesh_quad_out(m, v3(cx + dx - px, y, cz + dz - pz), v3(cx + dx + px, y + 0.01f, cz + dz + pz), v3(cx + dx + px, y + 0.036f, cz + dz + pz), v3(cx + dx - px, y + 0.03f, cz + dz - pz), v3(cx, y, cz), 0xe08818);
        }
    }
    mesh_set_detail(m, old);
    static const float HR[] = { 0.054f, 0.085f, 0.085f, 0.062f, 0.066f, 0.095f, 0.095f, 0.06f }, HH[] = { 1.3f, 1.33f, 1.37f, 1.39f, 1.47f, 1.5f, 1.53f, 1.55f };
    shape_lathe(m, cx, 0, cz, HR, HH, 8, 12, 0xa06a34, 2);
    eagle(m, cx, 1.55f, cz, 0.86f, DIAGONAL);
    // the two statues
    forum_statue(m, 0.19f, 1.84f, 0.56f, PERSON_ROBE, HEAD_CAP, DIAGONAL, 0, seed + 8);
    forum_statue(m, 1.12f, 0.27f, 0.62f, PERSON_NYMPH, HEAD_CURLS, 0.5f, 0, seed + 9);
    // stalls: a row under the arches, others round the square
    forum_stall(m, 0.46f, 0.34f, 0, 0.29f, 0.17f, 0xd89090, 1, seed + 10);
    forum_stall(m, 0.8f, 0.34f, 0, 0.29f, 0.17f, 0xa0e8e4, 1, seed + 11);
    forum_stall(m, 1.44f, 0.34f, 0, 0.29f, 0.17f, 0xf8f8f4, 1, seed + 12);
    forum_stall(m, 1.77f, 0.34f, 0, 0.27f, 0.17f, 0x98c890, 1, seed + 13);
    forum_stall(m, 0.33f, 1.2f, EAST, 0.33f, 0.18f, 0xf8f8f4, 0, seed + 14);
    forum_stall(m, 1.7f, 1.16f, -EAST, 0.31f, 0.2f, 0xd88890, 0, seed + 15);
    forum_stall(m, 1.72f, 1.68f, -EAST, 0.26f, 0.18f, 0xf8f8f4, 0, seed + 16);
    // a table with a cream cloth down to the ground, folding stools beside it
    box(m, 1.37f, 0.02f, 0.62f, 1.63f, 0.215f, 0.86f, CLOTH(0xe4d2b0));
    box(m, 1.35f, 0.215f, 0.6f, 1.65f, 0.232f, 0.88f, CLOTH(0xfcf0d4));
    for (int i = 0; i < 4; i++) {
        stool(m, 1.8f + 0.02f * i, 0.66f + 0.095f * i, 0.3f, TIMBER(0x5a4030));
    }
}

// ---------------------------------------------------------------------------------------------
// Library

/** Pale fence with crossed bars between posts, from (ax, az) to (bx, bz) */
static void lattice_fence(mesh *m, float ax, float az, float bx, float bz, float h, color_t c)
{
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz);
    const int n = (int) (len / 0.16f + 0.5f);
    decor_beam(m, v3(ax, 0.035f, az), v3(bx, 0.035f, bz), 0.02f, color_scale(c, 0.85f));
    decor_beam(m, v3(ax, h, az), v3(bx, h, bz), 0.018f, c);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= n; i++) {
        float t = i / (float) n, x = ax + dx * t, z = az + dz * t, x1 = x + dx / n, z1 = z + dz / n;
        decor_beam(m, v3(x, 0.03f, z), v3(x, h + 0.012f, z), 0.014f, c);
        if (i < n) {
            decor_beam(m, v3(x, 0.05f, z), v3(x1, h - 0.01f, z1), 0.009f, c);
            decor_beam(m, v3(x, h - 0.01f, z), v3(x1, 0.05f, z1), 0.009f, color_scale(c, 0.92f));
        }
    }
    mesh_set_detail(m, old);
}

/** Porch roof with its gable to the south: x0..x1 wide, from z0 to z1; tiles in a frame of marble, a carved pediment */
static void little_pediment(mesh *m, float x0, float x1, float z0, float z1, float y, float rise, color_t white, color_t tiles)
{
    const float xm = (x0 + x1) / 2, ends = z1 + 0.01f;
    box(m, x0, y, z0, x1, y + 0.035f, z1, white);
    box(m, x0 - 0.02f, y + 0.035f, z0, x1 + 0.02f, y + 0.055f, z1 + 0.02f, white);
    const float e = y + 0.055f;
    for (int k = 0; k < 2; k++) {
        float x = k ? x1 + 0.03f : x0 - 0.03f;
        mesh_quad_out(m, v3(x, e + 0.012f, z0), v3(x, e + 0.012f, ends), v3(xm, e + rise, ends), v3(xm, e + rise, z0), v3(xm, e - 1, (z0 + z1) / 2), tiles);
        decor_beam(m, v3(x, e + 0.006f, ends), v3(xm, e + rise, ends), 0.016f, white);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < (int) ((z1 - z0) / 0.045f); i++) {
            float z = z0 + 0.025f + 0.045f * i;
            decor_beam(m, v3(x, e + 0.018f, z), v3(xm, e + rise + 0.006f, z), 0.006f, color_scale(tiles, 0.92f));
        }
        mesh_set_detail(m, old);
    }
    decor_beam(m, v3(xm, e + rise + 0.006f, z0), v3(xm, e + rise + 0.006f, ends + 0.01f), 0.012f, tiles);
    mesh_tri_out(m, v3(x0, e, z1 - 0.012f), v3(x1, e, z1 - 0.012f), v3(xm, e + rise, z1 - 0.012f), v3(xm, e, z0 - 1), color_scale(white, 0.8f));
    int old = mesh_set_detail(m, 1);
    person_ball(m, v3(xm, e + rise * 0.38f, z1 - 0.01f), 0.022f, 0.022f, 0.012f, 8, 5, white, white);
    for (int k = -1; k <= 1; k += 2) {
        float w = (x1 - x0) / 2;
        const float leaf[4][2] = { { k * w * 0.12f, e + rise * 0.3f }, { k * w * 0.3f, e + rise * 0.38f }, { k * w * 0.5f, e + rise * 0.18f }, { k * w * 0.72f, e + rise * 0.12f } };
        decor_ribbon(m, xm, z1 - 0.012f, FACE_SOUTH, leaf, 4, 0.014f, 0.006f, white);
    }
    mesh_set_detail(m, old);
}

/** Tall dark window between two slim columns, its sill and lintel of marble; wide: half its width */
static void tall_window(mesh *m, int face, float x, float z, float y, float half, float h, color_t white)
{
    const int along = face == FACE_EAST || face == FACE_WEST;
    const float d = face == FACE_EAST || face == FACE_SOUTH ? 1.0f : -1.0f;
#define PIECE(s0, s1, a, b, out, c) do { \
        float o0 = d > 0 ? -0.01f : -(out), o1 = d > 0 ? (out) : 0.01f; \
        if (along) box(m, x + o0, a, z + (s0), x + o1, b, z + (s1), c); \
        else box(m, x + (s0), a, z + o0, x + (s1), b, z + o1, c); \
    } while (0)
    PIECE(-half, half, y, y + h, 0.004f, WINDOW);
    int old = mesh_set_detail(m, 1);
    PIECE(-half - 0.03f, half + 0.03f, y - 0.03f, y, 0.022f, white);
    PIECE(-half - 0.03f, half + 0.03f, y + h, y + h + 0.03f, 0.02f, white);
    PIECE(-half - 0.018f, -half, y, y + h, 0.014f, white);
    PIECE(half, half + 0.018f, y, y + h, 0.014f, white);
    PIECE(-0.006f, 0.006f, y, y + h, 0.008f, color_scale(white, 0.8f));
    mesh_set_detail(m, old);
#undef PIECE
}

void models_library(mesh *m, unsigned int seed)
{
    const color_t white = WHITE_MARBLE(color_vary(0xf6f3ec, seed, 0.02f)), wall = ROCKY(color_vary(0xb8b6b0, seed + 1, 0.02f)), blue = WHITE_MARBLE(0xa8bcc4);
    const color_t tiles = TILED(color_vary(0xc85a30, seed + 2, 0.04f)), course = MASONRY(color_vary(0xb0aea8, seed + 3, 0.02f)), cream = ROCKY(color_vary(0xf0e8d0, seed + 4, 0.02f));
    const float yf = 0.3f, y1 = 0.96f, y2 = 1.64f, x0 = 0.2f, x1 = 1.5f, z0 = 0.12f, zu = 0.86f, zb = 1.16f;
    // the plot: slabs, a flower bed by the wall, the fence
    box(m, 0.02f, 0, 0.02f, 1.98f, 0.02f, 1.98f, PATTERN_COLOR(PATTERN_PAVING, color_vary(0xc4c4b4, seed + 5, 0.02f)));
    box(m, 0.02f, 0, 0.02f, 1.98f, 0.045f, 0.08f, cream);
    box(m, 0.02f, 0, 0.02f, 0.08f, 0.045f, 1.98f, cream);
    box(m, 1.92f, 0, 0.02f, 1.98f, 0.045f, 1.98f, cream);
    box(m, 1.3f, 0, 1.92f, 1.98f, 0.045f, 1.98f, cream);
    box(m, 0.02f, 0, 1.92f, 0.42f, 0.045f, 1.98f, cream);
    lattice_fence(m, 1.95f, 0.05f, 1.95f, 1.95f, 0.17f, cream);
    lattice_fence(m, 1.95f, 1.95f, 1.33f, 1.95f, 0.17f, cream);
    lattice_fence(m, 0.05f, 1.95f, 0.05f, 0.05f, 0.17f, cream);
    lattice_fence(m, 0.05f, 0.05f, 1.95f, 0.05f, 0.17f, cream);
    lattice_fence(m, 0.05f, 1.95f, 0.38f, 1.95f, 0.17f, cream);
    static const float POSTS[6][2] = { { 0.05f, 0.05f }, { 1.95f, 0.05f }, { 1.95f, 1.95f }, { 0.05f, 1.95f }, { 1.33f, 1.95f }, { 0.4f, 1.95f } };
    for (int i = 0; i < 6; i++) {
        box(m, POSTS[i][0] - 0.03f, 0, POSTS[i][1] - 0.03f, POSTS[i][0] + 0.03f, 0.2f, POSTS[i][1] + 0.03f, cream);
        box(m, POSTS[i][0] - 0.038f, 0.2f, POSTS[i][1] - 0.038f, POSTS[i][0] + 0.038f, 0.215f, POSTS[i][1] + 0.038f, cream);
    }
    // the base in courses, the stairs between two low walls
    const float s0 = 0.46f, s1 = 1.24f;
    box(m, x0 - 0.06f, 0, z0 - 0.02f, x1 + 0.05f, yf - 0.04f, zb + 0.2f, course);
    box(m, x0 - 0.08f, yf - 0.04f, z0 - 0.04f, x1 + 0.07f, yf, zb + 0.22f, white);
    steps(m, (s0 + s1) / 2, 1.96f, 0, s1 - s0 - 0.12f, 1.96f - zb - 0.18f, 0.0f, yf, 8, seed + 6);
    for (int k = 0; k < 2; k++) {
        float a = k ? s1 - 0.06f : s0, b = a + 0.06f, z = zb + 0.18f, far = 1.93f;
        vec3 in = v3((a + b) / 2, 0.02f, z + 0.1f);
        color_t side = color_scale(wall, 0.86f);
        for (int q = 0; q < 2; q++) {
            float x = q ? b : a;
            mesh_quad_out(m, v3(x, 0, z), v3(x, yf + 0.06f, z), v3(x, 0.1f, far), v3(x, 0, far), in, side);
        }
        mesh_quad_out(m, v3(a, yf + 0.06f, z), v3(b, yf + 0.06f, z), v3(b, 0.1f, far), v3(a, 0.1f, far), v3(in.x, -1, in.z), white);
        mesh_quad_out(m, v3(a, 0, far), v3(b, 0, far), v3(b, 0.1f, far), v3(a, 0.1f, far), in, side);
        // blocks of blue marble at the head of the stairs
        float mx = k ? 1.14f : 0.56f;
        box(m, mx - 0.1f, yf, zb + 0.2f, mx + 0.1f, yf + 0.05f, zb + 0.3f, blue);
    }
    // ground floor: stone walls, half columns on the front and pilasters elsewhere, blue panels under the cornice
    box(m, x0, yf, z0, x1, y1, zb, wall);
    for (int side = 0; side < 4; side++) {
        const int along = side == 1 || side == 3;
        const float a = along ? z0 : x0, b = along ? zb : x1;
        const int n = along ? 7 : 8;
        for (int i = 0; i < n; i++) {
            float s = a + 0.035f + (b - a - 0.07f) * i / (n - 1), x = side == 1 ? x1 : (side == 3 ? x0 : s), z = side == 0 ? zb : (side == 2 ? z0 : s);
            float hx = along ? 0.02f : 0.032f, hz = along ? 0.032f : 0.02f;
            if (side == 0 && s > 0.45f && s < 1.24f) {
                continue;
            }
            box(m, x - hx, yf, z - hz, x + hx, y1 - 0.13f, z + hz, white);
            box(m, x - hx - 0.01f, yf, z - hz - 0.01f, x + hx + 0.01f, yf + 0.04f, z + hz + 0.01f, white);
            box(m, x - hx - 0.01f, y1 - 0.16f, z - hz - 0.01f, x + hx + 0.01f, y1 - 0.13f, z + hz + 0.01f, white);
        }
    }
    box(m, x0 - 0.025f, y1 - 0.13f, z0 - 0.025f, x1 + 0.025f, y1 - 0.02f, zb + 0.025f, blue);
    box(m, x0 - 0.045f, y1 - 0.02f, z0 - 0.045f, x1 + 0.045f, y1 + 0.02f, zb + 0.045f, white);
    box(m, x0 - 0.07f, y1 + 0.02f, z0 - 0.07f, x1 + 0.07f, y1 + 0.06f, zb + 0.07f, white);
    tall_window(m, FACE_SOUTH, 1.36f, zb, yf + 0.1f, 0.045f, 0.32f, white);
    tall_window(m, FACE_SOUTH, 0.32f, zb, yf + 0.1f, 0.045f, 0.32f, white);
    for (int i = 0; i < 4; i++) {
        tall_window(m, FACE_WEST, x0, 0.31f + 0.225f * i, yf + 0.1f, 0.045f, 0.3f, white);
        tall_window(m, FACE_NORTH, 0.32f + 0.355f * i, z0, yf + 0.1f, 0.05f, 0.3f, white);
    }
    tall_window(m, FACE_EAST, x1, 0.99f, yf + 0.1f, 0.045f, 0.3f, white);
    // upper floor: courses of stone, small windows in pairs, a balcony at the front between two little temples
    const float yb = y1 + 0.06f;
    box(m, x0, yb, z0, x1, y2 - 0.08f, zu, course);
    box(m, x0 - 0.02f, y2 - 0.22f, z0 - 0.02f, x1 + 0.02f, y2 - 0.19f, zu + 0.02f, white);
    box(m, x0 - 0.012f, y2 - 0.19f, z0 - 0.012f, x1 + 0.012f, y2 - 0.08f, zu + 0.012f, blue);
    box(m, x0 - 0.012f, yb, z0 - 0.012f, x1 + 0.012f, yb + 0.06f, zu + 0.012f, white);
    for (int i = 0; i < 3; i++) {
        tall_window(m, FACE_EAST, x1, 0.27f + 0.22f * i, yb + 0.12f, 0.035f, 0.17f, white);
        tall_window(m, FACE_WEST, x0, 0.27f + 0.22f * i, yb + 0.12f, 0.035f, 0.17f, white);
    }
    for (int i = 0; i < 5; i++) {
        tall_window(m, FACE_NORTH, 0.33f + 0.26f * i, z0, yb + 0.12f, 0.035f, 0.17f, white);
    }
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 6; k++) {
        // carved figures in the blue frieze over the balcony
        person carved = person_statue(k & 1 ? PERSON_ROBE : PERSON_TUNIC, HEAD_CURLS, white);
        carved.coarse = 1;
        carved.hand_r = v3(0.1f, 0.6f + 0.1f * (k % 3), 0.14f);
        person_build(m, 0.64f + 0.084f * k, y2 - 0.185f, zu + 0.018f, 0.1f, 0.6f * (k % 3) - 0.6f, &carved);
    }
    mesh_set_detail(m, old);
    box(m, 0.72f, yb + 0.02f, zu - 0.01f, 0.98f, yb + 0.34f, zu + 0.006f, PATTERN_COLOR(PATTERN_CLOTH, 0xd8d4bc));
    for (int k = 0; k < 9; k++) {
        box(m, 0.725f + 0.0285f * k, yb + 0.02f, zu, 0.732f + 0.0285f * k, yb + 0.34f, zu + 0.012f, 0xb4b09a);
    }
    for (int i = 0; i < 2; i++) {
        float a = i ? x1 - 0.41f : x0 - 0.01f, b = a + 0.42f, h = 0.4f, front = zb + 0.01f, mid = (a + b) / 2;
        box(m, a + 0.03f, yb, zu - 0.02f, b - 0.03f, yb + h, front - 0.03f, wall);
        box(m, a + 0.01f, yb, zu, b - 0.01f, yb + 0.05f, front + 0.01f, white);
        box(m, mid - 0.075f, yb + 0.05f, front - 0.04f, mid + 0.075f, yb + h - 0.05f, front - 0.024f, WINDOW);
        for (int k = 0; k < 4; k++) {
            float x = a + 0.05f + (b - a - 0.1f) * k / 3;
            column(m, x, front - 0.01f, yb + 0.05f, yb + h, 0.024f, COL_TUSCAN, white);
        }
        for (int k = 0; k < 2; k++) {
            float x = k ? b - 0.028f : a + 0.018f;
            for (int q = 0; q < 2; q++) {
                box(m, x, yb + 0.05f, zu + 0.03f + 0.15f * q, x + 0.012f, yb + h, zu + 0.07f + 0.15f * q, white);
            }
        }
        little_pediment(m, a, b, zu - 0.02f, front + 0.02f, yb + h, 0.13f, white, tiles);
    }
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float x = x0 + 0.44f + i * 0.0525f;
        static const float R[] = { 0.012f, 0.006f, 0.014f, 0.006f, 0.012f }, H[] = { 0, 0.02f, 0.05f, 0.085f, 0.1f };
        shape_lathe(m, x, yb, zb + 0.03f, R, H, 5, 6, white, 0);
    }
    mesh_set_detail(m, old);
    box(m, x0 + 0.38f, yb + 0.1f, zb + 0.008f, x1 - 0.38f, yb + 0.13f, zb + 0.055f, white);
    // the roof: great slabs of rough marble with joints, a rim along three sides, a figure at the corner
    const float ex = 0.09f, r0 = y2 + 0.03f;
    box(m, x0 - 0.05f, y2 - 0.08f, z0 - 0.05f, x1 + 0.05f, y2 - 0.03f, zu + 0.12f, white);
    box(m, x0 - ex, y2 - 0.03f, z0 - ex, x1 + ex, r0, zu + 0.17f, white);
    float z = z0 - 0.04f;
    for (int row = 0; row < 4; row++) {
        float x = x0 - 0.04f, depth = (zu + 0.17f - z0 + 0.04f) / 4;
        for (int i = 0; x < x1 + ex - 0.02f; i++) {
            unsigned int own = seed + 70 + (unsigned int) (row * 8 + i);
            float w = 0.24f + 0.2f * rnd(own, 1), lift = 0.012f * rnd(own, 2);
            w = x + w > x1 + ex - 0.12f ? x1 + ex - x : w;
            box(m, x + 0.005f, r0, z + 0.005f, x + w - 0.005f, r0 + 0.02f + lift, z + depth - 0.005f, ROCKY(color_vary(0xf8f6ec, own, 0.03f)));
            x += w;
        }
        z += depth;
    }
    box(m, x0 - ex, r0, z0 - ex, x1 + ex, r0 + 0.075f, z0 - 0.04f, white);
    box(m, x0 - ex, r0, z0 - ex, x0 - 0.04f, r0 + 0.075f, zu + 0.17f, white);
    statue_fig(m, x0 - 0.05f, zu + 0.13f, r0 + 0.075f, 0.18f, white, POSE_VICTORY, FACE_SOUTH, white);
    person_ball(m, v3(x1 + 0.05f, r0 + 0.1f, z0 - 0.05f), 0.03f, 0.035f, 0.03f, 8, 5, white, white);
    // the porch: a dark door behind two thick square piers and two columns
    const float p0 = 0.42f, p1 = 1.28f, pz = zb + 0.2f;
    box(m, 0.68f, yf, zb - 0.02f, 1.02f, yf + 0.42f, zb + 0.012f, WINDOW);
    box(m, 0.64f, yf, zb, 0.68f, yf + 0.42f, zb + 0.03f, white);
    box(m, 1.02f, yf, zb, 1.06f, yf + 0.42f, zb + 0.03f, white);
    for (int k = 0; k < 2; k++) {
        float px = k ? 1.14f : 0.56f, out = k ? 1.23f : 0.47f;
        box(m, px - 0.065f, yf, zb + 0.03f, px + 0.065f, yf + 0.44f, pz - 0.02f, wall);
        box(m, px - 0.08f, yf, zb + 0.02f, px + 0.08f, yf + 0.05f, pz, white);
        box(m, px - 0.08f, yf + 0.39f, zb + 0.02f, px + 0.08f, yf + 0.44f, pz, white);
        column(m, out, pz - 0.05f, yf, yf + 0.44f, 0.026f, COL_IONIC, white);
        column(m, out, zb + 0.05f, yf, yf + 0.44f, 0.026f, COL_IONIC, white);
    }
    little_pediment(m, p0, p1, zb - 0.02f, pz + 0.02f, yf + 0.44f, 0.17f, white, tiles);
    // the round shrine at the side: a thick step, columns, a rough slab, a figure on a rock
    const float rx = x1 + 0.02f, rz = 0.56f, rr = 0.29f;
    enum { ARC = 10 };
    for (int i = 0; i < ARC; i++) {
        float a = -(float) M_PI / 2 + (float) M_PI * i / ARC, b = a + (float) M_PI / ARC;
        shape_sector_block(m, rx, rz, 0.01f, rr + 0.07f, a, b, 0.02f, 0.12f, course, white);
        shape_sector_block(m, rx, rz, 0.01f, rr + 0.04f, a, b, 0.12f, 0.2f, course, white);
        shape_sector_block(m, rx, rz, 0.01f, rr + 0.02f, a, b, 0.74f, 0.79f, white, white);
        shape_sector_block(m, rx, rz, 0.01f, rr + 0.06f, a, b, 0.79f, 0.85f, white, ROCKY(0xf4f2ea));
    }
    for (int i = 0; i < 6; i++) {
        float a = -(float) M_PI / 2 + 0.16f + ((float) M_PI - 0.32f) * i / 5;
        column(m, rx + cosf(a) * (rr - 0.02f), rz + sinf(a) * (rr - 0.02f), 0.2f, 0.74f, 0.034f, COL_DORIC, white);
    }
    box(m, x1, 0.2f, rz - rr + 0.03f, x1 + 0.022f, 0.74f, rz + rr - 0.03f, ROCKY(0x6c6a66));
    box(m, x1, 0.2f, rz - 0.09f, x1 + 0.028f, 0.62f, rz + 0.09f, WINDOW);
    for (int i = 0; i < 5; i++) {
        float a = 6.2832f * i / 5;
        rock(m, rx + 0.14f + 0.06f * cosf(a), 0.84f, rz + 0.07f * sinf(a), 0.06f, 0.07f + 0.03f * rnd(seed, i), ROCKY(color_vary(0xe8e6dc, seed + (unsigned int) i, 0.05f)), seed + (unsigned int) i);
    }
    person p = person_statue(PERSON_NYMPH, HEAD_CURLS, white);
    p.hand_r = v3(0.24f, 0.66f, 0.12f);
    p.hand_l = v3(0.04f, 0.55f, -0.16f);
    p.foot_r = v3(0.1f, 0, 0.07f);
    person_build(m, rx + 0.14f, 0.9f, rz, 0.4f, EAST - 0.5f, &p);
    // broken marble and flowers at its foot
    for (int i = 0; i < 9; i++) {
        float a = -1.0f + 0.3f * i, d = rr + 0.1f + 0.03f * rnd(seed, i + 30);
        if (i & 1) {
            shrub(m, rx + cosf(a) * d * 0.9f, 0.02f, rz + sinf(a) * d + 0.1f, 0.045f, 0, seed + (unsigned int) i);
        } else {
            rock(m, rx + cosf(a) * d * 0.92f, 0.02f, rz + sinf(a) * d + 0.1f, 0.045f, 0.06f, ROCKY(0xf4f0e8), seed + (unsigned int) i);
        }
    }
    // ivy climbs the front corner, thick at the foot
    old = mesh_set_detail(m, 0);
    for (int i = 0; i < 9; i++) {
        float y = 0.07f + 0.095f * i, r = 0.085f - 0.0055f * i, sx = 0.02f * (rnd(seed, i + 40) - 0.5f);
        mesh_blob(m, x1 + 0.03f + sx, y, zb + 0.03f - sx, r, 0.075f, r, PATTERN_COLOR(PATTERN_FOLIAGE, 0x0c5a14));
    }
    for (int i = 0; i < 5; i++) {
        // spreading along both walls near the foot
        mesh_blob(m, x1 + 0.05f, 0.1f + 0.1f * i, zb - 0.04f - 0.022f * (4 - i), 0.04f, 0.085f, 0.06f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x0e6018));
        mesh_blob(m, x1 - 0.03f - 0.014f * (4 - i), 0.34f + 0.08f * i, zb + 0.03f, 0.05f, 0.07f, 0.035f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x127020));
    }
    mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        leaves(m, x1 + 0.055f, 0.12f + 0.13f * i, zb - 0.1f + 0.02f * i, 0.075f, 0.09f, 18, seed + 110 + (unsigned int) i);
    }
    for (int i = 0; i < 6; i++) {
        leaves(m, x1 + 0.03f, 0.1f + 0.14f * i, zb + 0.03f, 0.105f - 0.008f * i, 0.09f, 26, seed + 90 + (unsigned int) i);
    }
    // a bench of rose marble in the corner
    box(m, 1.5f, 0.02f, 1.6f, 1.54f, 0.07f, 1.7f, white);
    box(m, 1.68f, 0.02f, 1.6f, 1.72f, 0.07f, 1.7f, white);
    mesh_set_detail(m, old);
    box(m, 1.47f, 0.07f, 1.59f, 1.75f, 0.095f, 1.71f, WHITE_MARBLE(0xe8b498));
    // the great scroll on its black stand, both ends rolled up on gilded rods
    int first = m->count;
    const color_t paper = SANDY(0xf0d8a0);
    box(m, -0.2f, 0, -0.1f, 0.2f, 0.1f, 0.1f, 0x4a4642);
    box(m, -0.22f, 0.1f, -0.12f, 0.22f, 0.13f, 0.12f, white);
    box(m, -0.12f, 0.13f, -0.06f, 0.12f, 0.17f, 0.06f, 0x55504a);
    enum { BEND = 6 };
    float sy[BEND + 1], sz[BEND + 1];
    for (int i = 0; i <= BEND; i++) {
        float t = i / (float) BEND;
        sy[i] = 0.2f + 0.36f * t;
        sz[i] = 0.055f - 0.11f * t - 0.03f * sinf((float) M_PI * t);
    }
    for (int i = 0; i < BEND; i++) {
        vec3 a = v3(-0.2f, sy[i], sz[i]), b = v3(0.2f, sy[i], sz[i]), c = v3(0.2f, sy[i + 1], sz[i + 1]), d = v3(-0.2f, sy[i + 1], sz[i + 1]);
        mesh_quad_out(m, a, b, c, d, v3(0, 0.4f, -2), color_scale(paper, 0.9f + 0.1f * (i % 3 == 0)));
        mesh_quad_out(m, a, b, c, d, v3(0, 0.4f, 2), color_scale(paper, 0.7f));
    }
    for (int k = 0; k < 2; k++) {
        vec3 roll[2] = { v3(-0.225f, k ? 0.585f : 0.2f, k ? -0.035f : 0.085f), v3(0.225f, k ? 0.585f : 0.2f, k ? -0.035f : 0.085f) };
        const float w[2] = { 0.045f, 0.045f }, rod[2] = { 0.016f, 0.016f };
        person_tube(m, roll, w, 2, 12, SANDY(0xfce8b8));
        vec3 stick[2] = { v3(-0.26f, roll[0].y, roll[0].z), v3(0.26f, roll[0].y, roll[0].z) };
        person_tube(m, stick, rod, 2, 8, 0x9a5a28);
    }
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float t = (i + 1.1f) / 5.3f, y = 0.2f + 0.36f * t, d = 0.055f - 0.11f * t - 0.03f * sinf((float) M_PI * t) + 0.004f;
        for (int k = 0; k < 15; k++) {
            // strokes of the pen, now and then a gap between words
            float a = -0.168f + 0.0225f * k, w = 0.018f * (rnd(seed, i * 15 + k) - 0.4f), up = 0.014f + 0.01f * rnd(seed + 1, i * 15 + k);
            if (rnd(seed + 2, i * 15 + k) > 0.16f) {
                decor_beam(m, v3(a, y - 0.012f, d + 0.004f), v3(a + w, y + up, d - 0.004f), 0.0036f, 0x2c2018);
                decor_beam(m, v3(a, y - 0.012f + up * (k % 3) * 0.7f, d + 0.002f), v3(a + 0.015f, y - 0.01f + up * (k % 3) * 0.7f, d + 0.002f), 0.003f, 0x2c2018);
            }
        }
    }
    mesh_set_detail(m, old);
    settle(m, first, 0.3f, 0.27f, 0.02f, 1.68f);
}

// ---------------------------------------------------------------------------------------------
// Markets

static const color_t GOODS[7] = { 0xf0a020, 0xe02a20, 0x20a83a, 0xc850d0, 0xe06a34, 0xf0d850, 0x8a3420 };

/** Posts of a stall at the corners of w by d, the back ones `back` high, the front ones `front` */
static void stall_posts(mesh *m, float w, float d, float back, float front, color_t c)
{
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? w / 2 - 0.02f : -w / 2 + 0.02f, z = i & 2 ? d / 2 - 0.02f : -d / 2 + 0.02f;
        decor_beam(m, v3(x, 0, z), v3(x, i & 2 ? front : back, z), 0.013f, c);
    }
}

/** Counter of boards with a shelf below and goods on it, w wide with its front at z */
static void counter(mesh *m, float w, float z, float d, float h, int row, unsigned int seed)
{
    const color_t c = TIMBER(0x8a6038);
    box(m, -w / 2, h - 0.02f, z - d, w / 2, h, z, BOARDS(0xa87c4c));
    box(m, -w / 2, 0, z - 0.02f, w / 2, h - 0.02f, z - 0.005f, TIMBER(0x4a2e1c));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float x = -w / 2 + w * i / 4;
        box(m, x - 0.008f, 0, z - 0.008f, x + 0.008f, h - 0.02f, z + 0.004f, c);
    }
    for (int i = 0; i < row; i++) {
        float x = -w / 2 + w * (i + 0.5f) / row, r = w / row * 0.4f;
        if (i % 4 == 3) {
            pot(m, x, h, z - d / 2, 0.1f, r * 0.8f, 1, 0x3048b8, 0);
        } else {
            bowl(m, x, h, z - d / 2, r, 0x6a4a2c, GOODS[(i * 3 + (int) (seed & 7)) % 7], seed + (unsigned int) i);
        }
    }
    mesh_set_detail(m, old);
}

/** Two-wheeled handcart on its legs, its bed towards +z: slatted sides, the poles standing up at the back */
static void handcart(mesh *m, float x, float z, float yaw, unsigned int seed)
{
    int first = m->count;
    const color_t grey = TIMBER(0x94786c), dark = TIMBER(0x6a5046);
    enum { RIM = 14 };
    for (int k = -1; k <= 1; k += 2) {
        vec3 p[RIM + 1];
        float w[RIM + 1];
        for (int i = 0; i <= RIM; i++) {
            float a = 6.2832f * i / RIM;
            p[i] = v3(0.2f * k, 0.11f + 0.095f * sinf(a), -0.12f + 0.095f * cosf(a));
            w[i] = 0.013f;
        }
        person_tube(m, p, w, 8, 5, dark);
        person_tube(m, p + 7, w, 8, 5, dark);
        for (int i = 0; i < 3; i++) {
            decor_beam(m, p[i * 2], p[i * 2 + 7], 0.008f, grey);
        }
        // the side boards slope down towards the front
        for (int i = 0; i < 3; i++) {
            decor_board(m, v3(0.17f * k, 0.14f + 0.05f * i, -0.24f), v3(0.17f * k, 0.09f + 0.04f * i, 0.24f), 0.014f, 0.036f, i & 1 ? dark : grey);
        }
        decor_beam(m, v3(0.17f * k, 0.05f, -0.24f), v3(0.17f * k, 0.5f, -0.27f), 0.014f, grey);
        decor_beam(m, v3(0.17f * k, 0.0f, 0.22f), v3(0.17f * k, 0.19f, 0.23f), 0.012f, grey);
    }
    for (int i = 0; i < 4; i++) {
        decor_board(m, v3(-0.17f, 0.12f + 0.055f * i, -0.245f), v3(0.17f, 0.12f + 0.055f * i, -0.245f), 0.014f, 0.042f, i & 1 ? grey : dark);
    }
    // a striped blanket spread over the bed, falling over its end; greens heaped on it
    static const color_t STRIPES[7] = { 0xe87838, 0x58a8c8, 0xf0c890, 0xe05c30, 0x4890b8, 0xf0a060, 0x58a8c8 };
    for (int i = 0; i < 7; i++) {
        float a = -0.15f + 0.3f * i / 7, b = a + 0.3f / 7;
        vec3 in = v3(0, -3, 0);
        mesh_quad_out(m, v3(a, 0.165f, -0.22f), v3(b, 0.165f, -0.22f), v3(b, 0.13f, 0.27f), v3(a, 0.13f, 0.27f), in, CLOTH(STRIPES[i]));
        mesh_quad_out(m, v3(a, 0.13f, 0.27f), v3(b, 0.13f, 0.27f), v3(b, 0.035f, 0.31f), v3(a, 0.035f, 0.31f), v3(0, 0.1f, 0), CLOTH(STRIPES[i]));
    }
    for (int i = 0; i < 4; i++) {
        heap(m, -0.07f + 0.05f * (i % 3), 0.165f, -0.08f + 0.07f * (i / 2), 0.05f, 0x18983c, seed + (unsigned int) i);
    }
    settle(m, first, yaw, x, 0.012f, z);
}

/** Stack of round clay pots, wide mouths up, in a heap of `rows` */
static void pot_stack(mesh *m, float x, float y, float z, float yaw, int across, int rows, float r, color_t c, unsigned int seed)
{
    int first = m->count;
    for (int row = 0; row < rows; row++) {
        for (int k = 0; k < 2; k++) {
            for (int i = 0; i < across - row; i++) {
                float px = (i - (across - row - 1) / 2.0f) * r * 2.05f + 0.01f * (rnd(seed, i + row * 7) - 0.5f), pz = (k - 0.5f) * r * 2.0f + (row & 1 ? r * 0.4f : 0);
                color_t k1 = color_vary(c, seed + (unsigned int) (row * 11 + k * 5 + i), 0.1f);
                const float rr[] = { r * 0.5f, r * 0.98f, r * 0.9f, r * 0.55f, r * 0.62f }, hh[] = { 0, r * 0.7f, r * 1.1f, r * 1.4f, r * 1.55f };
                shape_lathe(m, px, y + r * 1.5f * row, pz, rr, hh, 5, 9, k1, 0);
                disc(m, px, y + r * 1.5f * row + r * 1.45f, pz, r * 0.56f, 8, 0x3a2018);
            }
        }
    }
    settle(m, first, yaw, x, 0, z);
}

void models_market(mesh *m, unsigned int seed)
{
    // a patch of trodden earth in the grass
    const color_t earth = color_vary(0xc4bc94, seed, 0.03f);
    mesh_flat(m, 0.01f, 0.01f, 1.99f, 1.99f, 0.003f, TURFED(TURF));
    patch(m, 1, 0.0045f, 1, 0.99f, 0.99f, 30, SANDY(color_mix(earth, 0x76883a, 0.7f)), seed);
    patch(m, 1, 0.006f, 1, 0.94f, 0.94f, 30, SANDY(color_mix(earth, 0x84924a, 0.45f)), seed + 1);
    patch(m, 1.02f, 0.0075f, 1.03f, 0.88f, 0.87f, 26, SANDY(color_mix(earth, 0x9aa060, 0.25f)), seed + 2);
    patch(m, 1.05f, 0.009f, 1.12f, 0.7f, 0.66f, 22, SANDY(earth), seed + 3);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 40; i++) {
        rock(m, 0.12f + 1.76f * rnd(seed + 2, i), 0.008f, 0.12f + 1.76f * rnd(seed + 3, i), 0.01f + 0.012f * rnd(seed + 4, i), 0.012f,
            ROCKY(color_vary(i % 3 ? 0xd8cca0 : 0x6c6040, seed + (unsigned int) i, 0.1f)), seed + (unsigned int) i);
    }
    for (int i = 0; i < 60; i++) {
        // tufts of grass along the edge of the bare earth
        float a = 6.2832f * i / 60, d = 0.72f + 0.2f * rnd(seed + 5, i), x = 1.03f + cosf(a) * d, z = 1.06f + sinf(a) * d;
        for (int k = 0; k < 3; k++) {
            float b = 2.1f * k + a, w = 0.014f;
            vec3 tip = v3(x + 0.022f * cosf(b), 0.045f, z + 0.022f * sinf(b)), l = v3(x - w * sinf(b), 0.004f, z + w * cosf(b)), r = v3(x + w * sinf(b), 0.004f, z - w * cosf(b));
            mesh_tri_out(m, l, r, tip, v3(x - cosf(b), 0, z - sinf(b)), 0x6c8c34);
            mesh_tri_out(m, l, r, tip, v3(x + cosf(b), 0.2f, z + sinf(b)), 0x567428);
        }
    }
    mesh_set_detail(m, old);
    // the stall with the striped sheet, the other one beside it; their sheets are moving parts
    int first = m->count;
    stall_posts(m, 0.5f, 0.34f, 0.52f, 0.43f, TIMBER(0xe4d08c));
    counter(m, 0.44f, 0.12f, 0.2f, 0.17f, 5, seed + 1);
    settle(m, first, DIAGONAL, 0.6f, 0.012f, 0.66f);
    first = m->count;
    stall_posts(m, 0.6f, 0.44f, 0.5f, 0.4f, TIMBER(0xc8a868));
    counter(m, 0.52f, 0.12f, 0.24f, 0.17f, 6, seed + 5);
    settle(m, first, 0.24f, 1.27f, 0.012f, 0.52f);
    handcart(m, 0.76f, 1.62f, EAST, seed + 9);
    // a rack of slats between the cart and the stall
    first = m->count;
    for (int i = 0; i < 4; i++) {
        decor_board(m, v3(-0.17f, 0.05f + 0.06f * i, 0.1f - 0.07f * i), v3(0.17f, 0.05f + 0.06f * i, 0.1f - 0.07f * i), 0.06f, 0.014f, TIMBER(i & 1 ? 0xa88478 : 0x8c6c60));
    }
    for (int k = -1; k <= 1; k += 2) {
        decor_beam(m, v3(0.15f * k, 0, 0.12f), v3(0.15f * k, 0.27f, -0.13f), 0.012f, TIMBER(0x6a5046));
        decor_beam(m, v3(0.15f * k, 0.27f, -0.13f), v3(0.15f * k, 0, -0.17f), 0.012f, TIMBER(0x6a5046));
    }
    settle(m, first, 0.9f, 0.4f, 0.012f, 1.12f);
    // sacks of flour in a row, tied at the neck
    static const float SACKS[6][2] = { { 0.76f, 1.0f }, { 0.88f, 0.95f }, { 0.99f, 0.88f }, { 0.8f, 1.12f }, { 0.93f, 1.07f }, { 1.05f, 1.0f } };
    for (int i = 0; i < 6; i++) {
        static const float R[] = { 0.05f, 0.062f, 0.058f, 0.024f, 0.036f }, H[] = { 0, 0.04f, 0.085f, 0.115f, 0.135f };
        shape_lathe(m, SACKS[i][0], 0.012f, SACKS[i][1], R, H, 5, 9, SANDY(color_vary(i == 3 ? 0xa83828 : 0xf0dcac, seed + (unsigned int) i, 0.04f)), 2);
    }
    // bowls of goods all over the square
    static const float BOWLS[12][4] = { { 1.12f, 1.12f, 0.085f, 0 }, { 1.24f, 0.98f, 0.075f, 1 }, { 1.38f, 0.96f, 0.08f, 1 }, { 1.27f, 1.14f, 0.05f, 0 }, { 1.36f, 1.2f, 0.045f, 4 },
        { 1.24f, 1.27f, 0.04f, 6 }, { 0.98f, 1.24f, 0.055f, 5 }, { 1.56f, 1.51f, 0.085f, 5 }, { 1.5f, 1.72f, 0.085f, 3 }, { 1.1f, 1.62f, 0.08f, 2 }, { 1.22f, 1.55f, 0.05f, 6 }, { 1.18f, 1.72f, 0.045f, 6 } };
    for (int i = 0; i < 12; i++) {
        bowl(m, BOWLS[i][0], 0.012f, BOWLS[i][1], BOWLS[i][2], color_vary(0x6a4228, seed + (unsigned int) i, 0.1f), GOODS[(int) BOWLS[i][3]], seed + 20 + (unsigned int) i);
    }
    // a chest with a cloth on it, the table at the side
    box(m, 1.43f, 0.012f, 0.86f, 1.6f, 0.18f, 1.0f, BOARDS(0x9a6c54));
    box(m, 1.42f, 0.18f, 0.85f, 1.61f, 0.2f, 1.01f, TIMBER(0xc89474));
    box(m, 1.47f, 0.2f, 0.88f, 1.57f, 0.21f, 0.98f, CLOTH(0xf0c878));
    bowl(m, 1.72f, 0.012f, 0.98f, 0.075f, 0x5a3a20, 0x1c9c3c, seed + 40);
    first = m->count;
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? 0.16f : -0.16f, z = i & 2 ? 0.11f : -0.11f;
        decor_beam(m, v3(x, 0, z), v3(x, 0.2f, z), 0.015f, TIMBER(0xb89880));
    }
    box(m, -0.19f, 0.2f, -0.14f, 0.19f, 0.225f, 0.14f, BOARDS(0x7a5c30));
    pot(m, -0.08f, 0.225f, 0.02f, 0.09f, 0.035f, 0, 0xc8a070, 0);
    pot(m, 0.06f, 0.225f, -0.04f, 0.07f, 0.03f, 0, 0xd8c8a0, 0);
    settle(m, first, 0.2f, 1.75f, 0.012f, 0.66f);
    pot_stack(m, 1.72f, 0.012f, 1.2f, 0.5f, 3, 2, 0.05f, 0xe08a70, seed + 50);
}

void models_market_grand(mesh *m, unsigned int seed)
{
    const color_t cream = ROCKY(color_vary(0xf0e8c0, seed, 0.02f)), course = MASONRY(color_vary(0xe4dab0, seed + 1, 0.02f)), pink = SANDY(color_vary(0xe49c94, seed + 2, 0.02f));
    const color_t tiles = TILED(color_vary(0xb06840, seed + 3, 0.04f)), plaster = PLASTERED(color_vary(0xfaf4dc, seed + 4, 0.02f));
    // the square: a kerb in two steps round pink paving
    box(m, 0.02f, 0, 0.02f, 1.98f, 0.035f, 1.98f, course);
    box(m, 0.05f, 0.035f, 0.05f, 1.95f, 0.065f, 1.95f, cream);
    box(m, 0.11f, 0.04f, 0.11f, 1.89f, 0.067f, 1.89f, pink);
    // the terrace in two levels of dressed stone with slabs on top
    static const float BLOCKS[4][6] = { { 0.13f, 0.32f, 1.16f, 1.2f, 0.065f, 0.33f }, { 0.4f, 0.26f, 1.2f, 0.92f, 0.33f, 0.45f }, { 0.44f, 1.2f, 0.62f, 1.36f, 0.065f, 0.29f },
        { 0.98f, 1.2f, 1.16f, 1.38f, 0.065f, 0.29f } };
    for (int i = 0; i < 4; i++) {
        const float *b = BLOCKS[i];
        box(m, b[0], b[4], b[1], b[2], b[5] - 0.03f, b[3], course);
        box(m, b[0] - 0.02f, b[5] - 0.03f, b[1] - 0.02f, b[2] + 0.02f, b[5], b[3] + 0.02f, cream);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 7; k++) {
            float x = b[0] + (b[2] - b[0] - 0.12f) * rnd(seed + (unsigned int) i, k), z = b[1] + (b[3] - b[1] - 0.12f) * rnd(seed + (unsigned int) i, k + 9);
            box(m, x, b[5] - 0.01f, z, x + 0.12f, b[5] + 0.002f + 0.0008f * k, z + 0.11f, ROCKY(color_vary(0xf4ecc8, seed + (unsigned int) (i * 7 + k), 0.06f)));
        }
        mesh_set_detail(m, old);
    }
    steps(m, 0.8f, 1.58f, 0, 0.34f, 0.38f, 0.065f, 0.33f, 6, seed + 5);
    steps(m, 0.8f, 1.08f, 0, 0.36f, 0.16f, 0.33f, 0.45f, 3, seed + 6);
    // the shop: thick white walls that rise above a sloping roof of tiles, the front open under a white blind
    int first = m->count;
    const float hw = 0.31f, hl = 0.23f, y0 = 0.45f, y1 = 0.95f;
    box(m, -hw + 0.02f, y0, -hl, hw - 0.02f, y1 - 0.02f, -hl + 0.04f, plaster);
    mesh_quad_out(m, v3(-hw + 0.02f, y0 + 0.01f, -hl + 0.12f), v3(hw - 0.02f, y0 + 0.01f, -hl + 0.12f), v3(hw - 0.02f, y1, -hl + 0.12f), v3(-hw + 0.02f, y1, -hl + 0.12f), v3(0, 0.6f, -1), WINDOW);
    mesh_quad_out(m, v3(-hw, y1 + 0.0f, hl), v3(hw, y1 + 0.0f, hl), v3(hw, y1 + 0.17f, -hl), v3(-hw, y1 + 0.17f, -hl), v3(0, -3, 0), tiles);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 11; i++) {
        float x = -hw + 0.055f + (2 * hw - 0.11f) * i / 10;
        decor_beam(m, v3(x, y1 + 0.006f, hl - 0.02f), v3(x, y1 + 0.172f, -hl + 0.03f), 0.01f, color_scale(tiles, i & 1 ? 0.85f : 1.1f));
    }
    mesh_set_detail(m, old);
    for (int k = -1; k <= 1; k += 2) {
        // side walls with sloping tops, painted red at the foot
        float a = k < 0 ? -hw - 0.02f : hw - 0.035f, b = a + 0.055f, back = y1 + 0.215f, front = y1 + 0.045f;
        vec3 in = v3((a + b) / 2, 0.7f, 0);
        for (int q = 0; q < 2; q++) {
            float x = q ? b : a;
            mesh_quad_out(m, v3(x, y0, -hl - 0.02f), v3(x, y0, hl + 0.015f), v3(x, front, hl + 0.015f), v3(x, back, -hl - 0.02f), in, plaster);
        }
        mesh_quad_out(m, v3(a, front, hl + 0.015f), v3(b, front, hl + 0.015f), v3(b, back, -hl - 0.02f), v3(a, back, -hl - 0.02f), v3(in.x, 0, 0), plaster);
        mesh_quad_out(m, v3(a, y0, hl + 0.015f), v3(b, y0, hl + 0.015f), v3(b, front, hl + 0.015f), v3(a, front, hl + 0.015f), in, plaster);
        pot(m, k * (hw - 0.01f), y0, hl + 0.075f, 0.17f, 0.052f, 0, 0xc83c2c, 0);
        disc(m, k * (hw - 0.01f), y0 + 0.165f, hl + 0.075f, 0.03f, 8, 0xe86050);
    }
    box(m, -hw - 0.02f, y0, -hl - 0.03f, hw + 0.02f, y1 + 0.215f, -hl + 0.02f, plaster);
    box(m, -hw - 0.02f, y1 - 0.06f, hl - 0.03f, hw + 0.02f, y1 + 0.045f, hl + 0.02f, plaster);
    box(m, -0.05f, y1 + 0.16f, -hl + 0.01f, 0.05f, y1 + 0.25f, -hl + 0.07f, plaster);
    // the blind with a scalloped edge
    for (int i = 0; i < 9; i++) {
        float a = -hw + 0.05f + (2 * hw - 0.1f) * i / 9, b = a + (2 * hw - 0.1f) / 9, low = i & 1 ? 0.0f : 0.02f;
        color_t c = CLOTH(i & 1 ? 0xfcfcfc : 0xe4e4e8);
        for (int k = 0; k < 2; k++) {
            mesh_quad_out(m, v3(a, y1 - 0.05f, hl + 0.022f), v3(b, y1 - 0.05f, hl + 0.022f), v3(b, y1 - 0.2f - low, hl + 0.11f), v3(a, y1 - 0.2f - low, hl + 0.11f), v3(0, k ? 9 : -9, 0), k ? color_scale(c, 0.6f) : c);
        }
    }
    // inside: a counter with bowls, shelves with jars
    int own = m->count;
    counter(m, 2 * hw - 0.14f, 0, 0.12f, 0.17f, 4, seed + 7);
    settle(m, own, 0, 0, y0, hl - 0.06f);
    old = mesh_set_detail(m, 1);
    box(m, -hw + 0.04f, y0 + 0.24f, -hl + 0.12f, hw - 0.04f, y0 + 0.255f, -hl + 0.2f, TIMBER(0x7a5234));
    for (int i = 0; i < 6; i++) {
        pot(m, -0.2f + 0.08f * i, y0 + 0.255f, -hl + 0.16f, 0.08f, 0.026f, i & 1, i % 3 ? 0xb8583c : 0xe0c890, 0);
    }
    mesh_set_detail(m, old);
    // back: a small barred window and a door of boards
    box(m, 0.04f, y0, -hl - 0.036f, 0.2f, y0 + 0.32f, -hl - 0.028f, BOARDS(0x6a452a));
    box(m, 0.02f, y0 + 0.32f, -hl - 0.045f, 0.22f, y0 + 0.35f, -hl - 0.028f, TIMBER(0x4a3020));
    box(m, -0.2f, y0 + 0.2f, -hl - 0.036f, -0.08f, y0 + 0.32f, -hl - 0.028f, WINDOW);
    box(m, -0.21f, y0 + 0.18f, -hl - 0.05f, -0.07f, y0 + 0.2f, -hl - 0.028f, cream);
    for (int i = 0; i < 3; i++) {
        box(m, -0.176f + 0.032f * i, y0 + 0.2f, -hl - 0.042f, -0.168f + 0.032f * i, y0 + 0.32f, -hl - 0.03f, 0x4a4038);
    }
    settle(m, first, 0.5f, 0.84f, 0, 0.62f);
    // vines on a trellis along the back of the terrace
    for (int i = 0; i < 4; i++) {
        decor_beam(m, v3(0.17f, 0.33f, 0.38f + 0.24f * i), v3(0.17f, 0.76f, 0.38f + 0.24f * i), 0.02f, TIMBER(0x7c6a5c));
    }
    for (int k = 0; k < 3; k++) {
        decor_beam(m, v3(0.17f, 0.42f + 0.13f * k, 0.36f), v3(0.17f, 0.42f + 0.13f * k, 1.12f), 0.007f, TIMBER(0x5a4636));
    }
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 7; i++) {
        leaves(m, 0.175f, 0.5f + 0.14f * rnd(seed, i), 0.42f + 0.105f * i, 0.085f, 0.12f, 26, seed + 60 + (unsigned int) i);
        if (i & 1) {
            heap(m, 0.21f, 0.46f + 0.1f * rnd(seed, i + 20), 0.42f + 0.105f * i, 0.025f, 0xd8d060, seed + (unsigned int) i);
        }
    }
    mesh_set_detail(m, old);
    // a heap of clay pots before it
    pot_stack(m, 0.4f, 0.33f, 1.0f, 0.75f, 4, 3, 0.05f, 0xd87c60, seed + 70);
    // the stall under the striped sheet (a moving part): propped posts, crates, sacks in the shade
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? 1.43f : 1.25f, z = i & 2 ? 0.7f : 0.16f, top = i & 1 ? 0.41f : 0.45f;
        decor_beam(m, v3(x, 0.065f, z), v3(x, top, z), 0.014f, TIMBER(0xa08048));
    }
    decor_beam(m, v3(1.45f, 0.065f, 0.86f), v3(1.42f, 0.41f, 0.7f), 0.012f, TIMBER(0xf0dc90));
    decor_beam(m, v3(1.56f, 0.065f, 0.2f), v3(1.43f, 0.41f, 0.18f), 0.012f, TIMBER(0xf0dc90));
    box(m, 1.24f, 0.065f, 0.2f, 1.42f, 0.22f, 0.4f, BOARDS(0x8a6040));
    bowl(m, 1.33f, 0.22f, 0.3f, 0.08f, 0x5a3c24, 0xe05a20, seed + 80);
    box(m, 1.25f, 0.065f, 0.44f, 1.41f, 0.18f, 0.6f, BOARDS(0xa87c50));
    bowl(m, 1.33f, 0.18f, 0.52f, 0.07f, 0x5a3c24, 0x24a040, seed + 81);
    // a great barrel, and bowls, baskets and jars on the paving
    cask(m, 1.66f, 0.065f, 0.6f, 0.085f, 0.18f, seed + 82);
    disc(m, 1.66f, 0.248f, 0.6f, 0.072f, 12, SANDY(0xd8a868));
    static const float BOWLS[9][4] = { { 1.35f, 0.88f, 0.075f, 0 }, { 1.54f, 0.83f, 0.07f, 1 }, { 1.52f, 1.06f, 0.078f, 1 }, { 1.72f, 0.94f, 0.072f, 2 }, { 1.76f, 1.4f, 0.082f, 3 },
        { 1.32f, 1.04f, 0.045f, 0 }, { 1.44f, 1.2f, 0.05f, 6 }, { 1.58f, 1.26f, 0.05f, 4 }, { 1.66f, 1.16f, 0.04f, 5 } };
    for (int i = 0; i < 9; i++) {
        bowl(m, BOWLS[i][0], 0.067f, BOWLS[i][1], BOWLS[i][2], color_vary(0x5a3826, seed + (unsigned int) i, 0.1f), GOODS[(int) BOWLS[i][3]], seed + 90 + (unsigned int) i);
    }
    static const float JARS[6][3] = { { 1.24f, 1.4f, 0.15f }, { 1.35f, 1.32f, 0.12f }, { 1.38f, 1.42f, 0.1f }, { 1.2f, 0.9f, 0.13f }, { 0.52f, 1.45f, 0.14f }, { 0.64f, 1.43f, 0.15f } };
    for (int i = 0; i < 6; i++) {
        pot(m, JARS[i][0], 0.067f, JARS[i][1], JARS[i][2], JARS[i][2] * 0.36f, i & 1, color_vary(i == 3 ? 0xf09880 : 0x9a5c48, seed + (unsigned int) i, 0.08f), i & 1 ? 0xe0b070 : 0);
    }
    // the carpet at the left: blue-green with a pattern of diamonds, more goods on it, posts for its shade
    box(m, 0.24f, 0.066f, 1.42f, 0.84f, 0.074f, 1.8f, CLOTH(0x2a98a8));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 14; i++) {
        float x = 0.29f + 0.085f * (i % 7), z = 1.5f + 0.21f * (i / 7), r = 0.036f;
        mesh_quad_out(m, v3(x - r, 0.0755f, z), v3(x, 0.0755f, z - r * 1.6f), v3(x + r, 0.0755f, z), v3(x, 0.0755f, z + r * 1.6f), v3(x, -1, z), CLOTH(i & 1 ? 0xb03838 : 0x1c5c78));
    }
    mesh_set_detail(m, old);
    bowl(m, 0.42f, 0.074f, 1.56f, 0.07f, 0x5a3826, 0xe8dc60, seed + 100);
    bowl(m, 0.62f, 0.074f, 1.62f, 0.075f, 0x5a3826, 0xd058d8, seed + 101);
    bowl(m, 0.36f, 0.074f, 1.7f, 0.05f, 0x5a3826, 0xe06a34, seed + 102);
    pot(m, 0.74f, 0.074f, 1.52f, 0.14f, 0.05f, 0, 0x6a4a40, 0);
    for (int i = 0; i < 4; i++) {
        float x = i < 3 ? 0.27f + 0.31f * i : 0.27f, z = i < 3 ? 1.8f : 1.44f;
        decor_beam(m, v3(x, 0.066f, z), v3(x, 0.4f, z), 0.016f, TIMBER(0x74645c));
    }
    decor_beam(m, v3(0.27f, 0.36f, 1.8f), v3(0.27f, 0.36f, 1.44f), 0.007f, TIMBER(0xb8a888));
}

/** Sheet of a stall in the wind, w by d round the origin: striped along its slope, or in the 7 colours `across` it */
static void windy_sheet(mesh *m, float w, float d, float back, float front, float amp, float t, const color_t *stripes, int count,
    const color_t *across, int hem)
{
    enum { ROWS = 7 };
    const float hw = w / 2, hd = d / 2;
    for (int i = 0; i < count; i++) {
        vec3 last[2];
        for (int k = 0; k <= ROWS; k++) {
            float v = k / (float) ROWS;
            vec3 p[2];
            for (int q = 0; q < 2; q++) {
                float u = (i + q) / (float) count, lift = amp * sinf(2 * (float) M_PI * (v * 1.3f - t + 0.6f * u)) * (0.3f + v);
                p[q] = v3(-hw + w * u, back + (front - back) * v + lift - 0.012f * sinf((float) M_PI * u), -hd + d * v);
            }
            if (k) {
                color_t c = across ? across[k - 1] : stripes[i];
                if (!hem) {
                    c = stripes[(int) (rnd(977, i * 9 + k) * count) % count];   // patches
                }
                mesh_quad_out(m, last[0], last[1], p[1], p[0], v3(0, -9, 0), CLOTH(c));
                mesh_quad_out(m, last[0], last[1], p[1], p[0], v3(0, 9, 0), color_scale(c, 0.6f));
            }
            last[0] = p[0];
            last[1] = p[1];
        }
        if (hem) {
            // the edge hangs down at the front
            vec3 a = v3(last[0].x, last[0].y - 0.07f, last[0].z + 0.008f), b = v3(last[1].x, last[1].y - 0.07f, last[1].z + 0.008f);
            mesh_quad_out(m, last[0], last[1], b, a, v3(0, 0.3f, -9), CLOTH(stripes[i]));
            mesh_quad_out(m, last[0], last[1], b, a, v3(0, 0.3f, 9), color_scale(stripes[i], 0.6f));
        }
    }
}

void models_market_moving(mesh *m, int state, float t)
{
    static const color_t BANDS[7] = { 0x4a9a48, 0x5aa850, 0xe84020, 0xf05028, 0x5aa850, 0x4a9a48, 0x3e8a40 };
    static const color_t AWNING[9] = { 0x4a9a48, 0xf05028, 0x5aa850, 0xf05028, 0x5aa850, 0xf05028, 0x5aa850, 0xf05028, 0x4a9a48 };
    static const color_t PATCHED[8] = { 0x5878a8, 0x6a80a0, 0x9a6c54, 0x5474a4, 0x8a7068, 0x5c7cac, 0xa06c4c, 0x506c98 };
    const float amp = state & MODEL_WORKING ? 0.018f : 0.005f;
    int first = m->count;
    if (state & 2) {
        windy_sheet(m, 0.62f, 0.32f, 0.475f, 0.43f, amp, t, BANDS, 7, 0, 1);
        settle(m, first, EAST, 1.34f, 0, 0.43f);
    } else {
        windy_sheet(m, 0.54f, 0.4f, 0.55f, 0.46f, amp, t, AWNING, 9, BANDS, 1);
        settle(m, first, DIAGONAL, 0.6f, 0, 0.66f);
        first = m->count;
        windy_sheet(m, 0.66f, 0.52f, 0.535f, 0.42f, amp * 0.8f, t + 0.3f, PATCHED, 8, 0, 0);
        settle(m, first, 0.24f, 1.27f, 0, 0.52f);
    }
}
