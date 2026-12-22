// Farms, raw materials, workshops, market, granary, warehouse, docks and shipyards

#include "models_internal.h"
#include "models_person.h"

#define PI_F 3.14159265f
#define beam decor_board

// ---------------------------------------------------------------------------------------------
// Small helpers

/** Smooth tube (or cone) from a to b; cap colours of 0 leave the ends open */
static void tube(mesh *m, vec3 a, vec3 b, float ra, float rb, int segs, color_t side, color_t cap_a, color_t cap_b)
{
    vec3 d = v3_sub(b, a);
    float len = v3_length(d);
    if (len < 1e-5f) {
        return;
    }
    d = v3_scale(d, 1.0f / len);
    vec3 ref = fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
    vec3 s = v3_normalize(v3_cross(d, ref));
    vec3 u = v3_cross(s, d);
    float slope = (ra - rb) / len;
    for (int i = 0; i < segs; i++) {
        float a0 = 2 * PI_F * (float) i / (float) segs, a1 = 2 * PI_F * (float) (i + 1) / (float) segs;
        vec3 n0 = v3_add(v3_scale(s, cosf(a0)), v3_scale(u, sinf(a0)));
        vec3 n1 = v3_add(v3_scale(s, cosf(a1)), v3_scale(u, sinf(a1)));
        vec3 pa0 = v3_add(a, v3_scale(n0, ra)), pa1 = v3_add(a, v3_scale(n1, ra));
        vec3 pb0 = v3_add(b, v3_scale(n0, rb)), pb1 = v3_add(b, v3_scale(n1, rb));
        vec3 sn0 = v3_add(n0, v3_scale(d, slope)), sn1 = v3_add(n1, v3_scale(d, slope));
        mesh_quad_smooth(m, pa0, pa1, pb1, pb0, sn0, sn1, sn1, sn0, side);
        if (cap_a) {
            mesh_tri_out(m, a, pa0, pa1, b, cap_a);
        }
        if (cap_b) {
            mesh_tri_out(m, b, pb0, pb1, a, cap_b);
        }
    }
}

/** Open wheel rim (treadwheel, cart wheel): axis along x or z */
static void wheel_ring(mesh *m, vec3 c, int axis_z, float ro, float ri, float w, int segs, color_t col)
{
    vec3 d = axis_z ? v3(0, 0, w / 2) : v3(w / 2, 0, 0);
    vec3 e[2] = { v3_sub(c, d), v3_add(c, d) };
    color_t inner = color_scale(col, 0.8f);
    for (int i = 0; i < segs; i++) {
        float a0 = 2 * PI_F * (float) i / (float) segs, a1 = 2 * PI_F * (float) (i + 1) / (float) segs;
        vec3 n0 = axis_z ? v3(cosf(a0), sinf(a0), 0) : v3(0, sinf(a0), cosf(a0));
        vec3 n1 = axis_z ? v3(cosf(a1), sinf(a1), 0) : v3(0, sinf(a1), cosf(a1));
        vec3 o00 = v3_add(e[0], v3_scale(n0, ro)), o01 = v3_add(e[0], v3_scale(n1, ro));
        vec3 o10 = v3_add(e[1], v3_scale(n0, ro)), o11 = v3_add(e[1], v3_scale(n1, ro));
        vec3 i00 = v3_add(e[0], v3_scale(n0, ri)), i01 = v3_add(e[0], v3_scale(n1, ri));
        vec3 i10 = v3_add(e[1], v3_scale(n0, ri)), i11 = v3_add(e[1], v3_scale(n1, ri));
        mesh_quad_smooth(m, o00, o01, o11, o10, n0, n1, n1, n0, col);
        mesh_quad_smooth(m, i00, i01, i11, i10, v3_scale(n0, -1), v3_scale(n1, -1), v3_scale(n1, -1),
            v3_scale(n0, -1), inner);
        mesh_quad_out(m, o00, o01, i01, i00, c, col);
        mesh_quad_out(m, o10, o11, i11, i10, c, col);
    }
}

/** Square post without top */
static void post(mesh *m, float x, float z, float y0, float y1, float r, color_t c)
{
    vec3 in = v3(x, (y0 + y1) / 2, z);
    mesh_quad_out(m, v3(x - r, y0, z - r), v3(x + r, y0, z - r), v3(x + r, y1, z - r), v3(x - r, y1, z - r), in, c);
    mesh_quad_out(m, v3(x - r, y0, z + r), v3(x + r, y0, z + r), v3(x + r, y1, z + r), v3(x - r, y1, z + r), in, c);
    mesh_quad_out(m, v3(x - r, y0, z - r), v3(x - r, y0, z + r), v3(x - r, y1, z + r), v3(x - r, y1, z - r), in, c);
    mesh_quad_out(m, v3(x + r, y0, z - r), v3(x + r, y0, z + r), v3(x + r, y1, z + r), v3(x + r, y1, z - r), in, c);
}

/** Flat polygon facing up */
static void disc(mesh *m, float cx, float cz, float rx, float rz, float y, int segs, color_t c)
{
    vec3 center = v3(cx, y, cz), below = v3(cx, y - 1, cz);
    for (int i = 0; i < segs; i++) {
        float a0 = 2 * PI_F * (float) i / (float) segs, a1 = 2 * PI_F * (float) (i + 1) / (float) segs;
        mesh_tri_out(m, center, v3(cx + rx * cosf(a0), y, cz + rz * sinf(a0)),
            v3(cx + rx * cosf(a1), y, cz + rz * sinf(a1)), below, c);
    }
}

/** Rough rock or heap of earth: a jittered half ellipsoid with facets */
static void lump(mesh *m, float cx, float y, float cz, float rx, float ry, float rz, color_t c, unsigned int seed)
{
    vec3 r0[6], r1[6];
    for (int i = 0; i < 6; i++) {
        float a = 2 * PI_F * ((float) i + 0.3f * rnd(seed, i)) / 6;
        float j0 = 0.85f + 0.3f * rnd(seed, i + 10);
        r0[i] = v3(cx + cosf(a) * rx * j0, y, cz + sinf(a) * rz * j0);
        float a1 = a + PI_F / 6;
        float j1 = 0.55f + 0.3f * rnd(seed, i + 20);
        r1[i] = v3(cx + cosf(a1) * rx * j1, y + ry * (0.45f + 0.25f * rnd(seed, i + 30)), cz + sinf(a1) * rz * j1);
    }
    vec3 top = v3(cx + (rnd(seed, 40) - 0.5f) * rx * 0.3f, y + ry * (0.9f + 0.15f * rnd(seed, 41)),
        cz + (rnd(seed, 42) - 0.5f) * rz * 0.3f);
    vec3 in = v3(cx, y + ry * 0.3f, cz);
    for (int i = 0; i < 6; i++) {
        int j = (i + 1) % 6;
        color_t a = color_vary(c, seed + (unsigned int) i * 3, 0.07f);
        mesh_tri_out(m, r0[i], r0[j], r1[i], in, a);
        mesh_tri_out(m, r0[j], r1[j], r1[i], in, color_scale(a, 0.95f));
        mesh_tri_out(m, r1[i], r1[j], top, in, color_scale(a, 1.04f));
    }
}

/** Octahedron: fruit, grapes, olives, chickens, cabbages */
static void gem(mesh *m, float x, float y, float z, float rx, float ry, color_t c)
{
    vec3 t = v3(x, y + ry, z), b = v3(x, y - ry, z), in = v3(x, y, z);
    vec3 p[4] = { v3(x + rx, y, z), v3(x, y, z + rx), v3(x - rx, y, z), v3(x, y, z - rx) };
    color_t under = color_scale(c, 0.8f);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        mesh_tri_out(m, p[i], p[j], t, in, c);
        mesh_tri_out(m, p[i], p[j], b, in, under);
    }
}

/** Wicker basket with its produce heaped on top */
static void basket(mesh *m, float x, float z, float y, float r, float h, color_t produce)
{
    float pr[] = { r * 0.78f, r * 0.96f, r, r * 1.04f, r * 1.04f, r * 0.94f }, ph[] = { 0, h * 0.5f, h * 0.88f, h * 0.9f, h, h };
    shape_lathe(m, x, y, z, pr, ph, 6, 10, PATTERN_COLOR(PATTERN_THATCH, 0xa87e48), 0);
    float hr[] = { r * 0.98f, r * 0.76f, r * 0.36f, 0.002f }, hh[] = { 0, r * 0.26f, r * 0.42f, r * 0.46f };
    shape_lathe(m, x, y + h * 0.94f, z, hr, hh, 4, 10, color_scale(produce, 0.8f), 0);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 12; i++) {
        // the fruit on top
        float a = 2.4f * i, d = r * 0.86f * sqrtf((i + 0.4f) / 12), q = r * 0.2f;
        gem(m, x + d * cosf(a), y + h * 0.94f + 0.44f * r * (1 - d * d / (r * r)), z + d * sinf(a), q, q * 0.9f, color_vary(produce, (unsigned int) i, 0.12f));
    }
    mesh_set_detail(m, old);
}

static void barrel(mesh *m, float x, float z, float y, float r, float h, color_t c)
{
    float pr[] = { r * 0.85f, r, r * 0.85f };
    float ph[] = { 0, h * 0.5f, h };
    shape_lathe(m, x, y, z, pr, ph, 3, 7, c, 2);
    int old = mesh_set_detail(m, 1);
    float hr[] = { r * 0.95f + 0.003f, r * 0.95f + 0.003f };
    float hh[] = { 0, h * 0.07f };
    shape_lathe(m, x, y + h * 0.2f, z, hr, hh, 2, 7, color_scale(c, 0.55f), 0);
    shape_lathe(m, x, y + h * 0.73f, z, hr, hh, 2, 7, color_scale(c, 0.55f), 0);
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Farms

static vec3 fp(int along_x, float u, float y, float w)
{
    return along_x ? v3(u, y, w) : v3(w, y, u);
}

/** Prism along u with a trapezoid cross-section: half-width bw at y0, tw at y1 */
static void row_prism(mesh *m, int ax, float u0, float u1, float w, float y0, float y1, float bw, float tw,
    color_t side, color_t top)
{
    vec3 in = fp(ax, (u0 + u1) / 2, (y0 + y1) / 2, w);
    vec3 a0 = fp(ax, u0, y0, w - bw), a1 = fp(ax, u1, y0, w - bw), a2 = fp(ax, u1, y1, w - tw), a3 = fp(ax, u0, y1, w - tw);
    vec3 b0 = fp(ax, u0, y0, w + bw), b1 = fp(ax, u1, y0, w + bw), b2 = fp(ax, u1, y1, w + tw), b3 = fp(ax, u0, y1, w + tw);
    mesh_quad_out(m, a0, a1, a2, a3, in, side);
    mesh_quad_out(m, b0, b1, b2, b3, in, side);
    mesh_quad_out(m, a3, a2, b2, b3, in, top);
    mesh_quad_out(m, a0, b0, b3, a3, in, color_scale(side, 0.9f));
    mesh_quad_out(m, a1, b1, b2, a2, in, color_scale(side, 0.9f));
}

// The farm as in the game's pictures: a cream two-storey farmhouse with a lean-to porch and a sandy
// yard on the north-west 2x2, and five crop tiles south and east of it, each with its own growth
// stage (0 to 4) like the crop pictures.

#define FARM_SOIL 0x5e4430

/** Ploughed soil: brown ground with furrows along x */
static void ploughed(mesh *m, float x0, float z0, float x1, float z1, unsigned int seed)
{
    mesh_flat(m, x0, z0, x1, z1, 0.01f, color_vary(FARM_SOIL, seed, 0.04f));
    const int rows = 8;
    for (int r = 0; r < rows; r++) {
        float z = z0 + (z1 - z0) * (r + 0.5f) / rows;
        row_prism(m, 1, x0 + 0.02f, x1 - 0.02f, z, 0.01f, 0.028f, 0.04f, 0.018f, color_vary(0x6a4e36, seed + r, 0.05f),
            color_vary(0x76583c, seed + r + 7, 0.05f));
    }
    // pale stones in the furrows
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        gem(m, x0 + (x1 - x0) * rnd(seed, 20 + i), 0.014f, z0 + (z1 - z0) * rnd(seed, 30 + i), 0.012f, 0.006f, 0xb0a490);
    }
    mesh_set_detail(m, old);
}

static void vegetable_tile(mesh *m, float x0, float z0, float x1, float z1, int stage, unsigned int seed)
{
    if (stage == 0) {
        ploughed(m, x0, z0, x1, z1, seed);
    } else {
        models_vegetables(m, x0, z0, stage, seed);
    }
}

/** Crooked limb from a to b in a few pieces that wander off the straight line */
static vec3 crooked_limb(mesh *m, vec3 a, vec3 b, float ra, float rb, int pieces, color_t c, unsigned int seed)
{
    vec3 last = a;
    float wander = v3_length(v3_sub(b, a)) * 0.16f;
    for (int i = 1; i <= pieces; i++) {
        float t = (float) i / pieces, r0 = ra + (rb - ra) * (i - 1) / pieces, r1 = ra + (rb - ra) * t;
        vec3 p = v3_lerp(a, b, t);
        if (i < pieces) {
            p.x += wander * (rnd(seed, i * 3) - 0.5f);
            p.y += wander * 0.6f * (rnd(seed, i * 3 + 1) - 0.5f);
            p.z += wander * (rnd(seed, i * 3 + 2) - 0.5f);
        }
        tube(m, last, p, r0, r1, 5, color_vary(c, seed + (unsigned int) i, 0.05f), 0, 0);
        last = p;
    }
    return b;
}

/** Single leaves over a crown (centre c, radii rx and ry), and through its outer part */
static void crown_leaves(mesh *m, vec3 c, float rx, float ry, int count, float size, color_t leaf, unsigned int seed)
{
    for (int i = 0; i < count; i++) {
        // evenly spread directions, then some disorder
        float up = 1 - 2 * (i + 0.5f) / count, a = 2.39996f * i + 0.6f * rnd(seed, i), across = sqrtf(1 - up * up);
        float r = 0.76f + 0.28f * rnd(seed + 1, i);
        vec3 n = v3(cosf(a) * across, up, sinf(a) * across);
        vec3 p = v3(c.x + n.x * rx * r, c.y + n.y * ry * r, c.z + n.z * rx * r);
        // hanging outwards and down, each at its own slant
        vec3 along = v3_normalize(v3(n.x * 0.6f + rnd(seed + 2, i) - 0.5f, -0.35f + 0.9f * (rnd(seed + 3, i) - 0.5f), n.z * 0.6f + rnd(seed + 4, i) - 0.5f));
        vec3 side = v3_cross(along, v3_add(n, v3(0.3f * (rnd(seed + 5, i) - 0.5f), 0.2f, 0.3f * (rnd(seed + 6, i) - 0.5f))));
        float s = size * (0.75f + 0.5f * rnd(seed + 7, i));
        side = v3_scale(v3_normalize(side), s * 0.45f);
        along = v3_scale(along, s);
        color_t col = color_scale(leaf, 0.72f + 0.2f * up + 0.45f * rnd(seed + 8, i));
        mesh_quad_out(m, v3_sub(p, along), v3_add(p, side), v3_add(p, along), v3_sub(p, side), v3_sub(p, n), col);
    }
}

/**
 * Fruit tree as the game draws it: bare at stage 0, then leafing out until the crown reaches almost to
 * the ground. It has a short gnarled grey trunk that forks low, green fruit at stage 3 and red fruit at
 * stage 4.
 */
static void orchard_tree(mesh *m, float x, float z, int stage, unsigned int seed)
{
    static const float WIDE[5] = { 0.3f, 0.35f, 0.43f, 0.43f, 0.43f };
    static const float TOP[5] = { 0.8f, 1.16f, 1.26f, 1.26f, 1.26f };
    static const int LEAVES[5] = { 0, 420, 620, 600, 600 };
    color_t bark = PATTERN_COLOR(PATTERN_WOOD, color_vary(0x9c9282, seed, 0.05f));
    const float rx = WIDE[stage], top = TOP[stage], foot = 0.14f;
    vec3 c = v3(x, (top + foot) / 2, z);
    const float ry = (top - foot) / 2;
    // trunk with roots, and three or four limbs that fork again
    float turn = 2 * PI_F * rnd(seed, 1), fork_y = 0.19f;
    vec3 fork = v3(x + 0.03f * cosf(turn), fork_y, z + 0.03f * sinf(turn));
    crooked_limb(m, v3(x, 0, z), fork, 0.065f, 0.045f, 2, bark, seed + 2);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float a = turn + PI_F / 2 * i + 0.4f * rnd(seed + 3, i);
        tube(m, v3(x + 0.035f * cosf(a), 0.06f, z + 0.035f * sinf(a)), v3(x + 0.12f * cosf(a), -0.005f, z + 0.12f * sinf(a)), 0.026f, 0.01f, 4, bark, 0, 0);
    }
    mesh_set_detail(m, old);
    const int limbs = 3;
    for (int i = 0; i < limbs; i++) {
        float a = turn + 2 * PI_F * (i + 0.35f * rnd(seed + 4, i)) / limbs, out = rx * (0.4f + 0.12f * rnd(seed + 5, i));
        vec3 from = fork;
        vec3 knee = v3(x + out * cosf(a), fork_y + 0.24f + 0.08f * rnd(seed + 6, i), z + out * sinf(a));
        crooked_limb(m, from, knee, 0.034f, 0.02f, 3, bark, seed + 10 + (unsigned int) i);
        for (int k = 0; k < 3; k++) {
            float b = a + (k - 1) * 0.85f + 0.4f * (rnd(seed + 7, i * 3 + k) - 0.5f), r = k == 1 ? rx * 0.35f : rx * 0.75f;
            vec3 end = v3(x + r * cosf(b), knee.y + 0.18f + 0.16f * rnd(seed + 8, i * 3 + k) + (k == 1 ? 0.12f : 0), z + r * sinf(b));
            mesh_set_detail(m, k != 1);
            crooked_limb(m, knee, end, 0.017f, 0.008f, 2, bark, seed + 20 + (unsigned int) (i * 3 + k));
            if (stage == 0) {
                // bare twigs
                mesh_set_detail(m, 1);
                for (int t = 0; t < 2; t++) {
                    float w = b + (t ? 0.9f : -0.9f);
                    beam(m, end, v3(end.x + 0.09f * cosf(w), end.y + 0.05f + 0.06f * rnd(seed + 9, i * 6 + k * 2 + t), end.z + 0.09f * sinf(w)), 0.008f, 0.008f, bark);
                }
            }
        }
    }
    mesh_set_detail(m, old);
    if (stage == 0) {
        return;
    }
    // the dark inside of the crown, then the leaves
    color_t leaf = stage == 1 ? 0x3c8a30 : 0x2f7a2a;
    const float in = 0.8f;
    color_t inside = PATTERN_COLOR(PATTERN_FOLIAGE, color_scale(leaf, 0.6f));
    mesh_blob(m, x, c.y, z, rx * in * 0.8f, ry * in, rx * in * 0.8f, color_scale(inside, 0.85f));
    for (int i = 0; i < 13; i++) {
        // clumps all round, so that the outline is uneven
        float up = 0.8f - 1.5f * (i + 0.5f) / 13, a = 2.39996f * i + turn, across = sqrtf(1 - up * up), w = 0.36f + 0.12f * rnd(seed + 30, i);
        float r = in * (0.92f - 0.75f * w);
        mesh_blob(m, x + rx * r * across * cosf(a), c.y + ry * r * up, z + rx * r * across * sinf(a), rx * w, rx * w * 0.95f, rx * w,
            color_vary(color_scale(inside, 0.85f + 0.25f * up), seed + (unsigned int) i, 0.08f));
    }
    mesh_set_detail(m, 1);
    crown_leaves(m, c, rx, ry, LEAVES[stage], 0.041f, leaf, seed + 31);
    if (stage > 2) {
        const int count = stage == 3 ? 26 : 34;
        for (int i = 0; i < count; i++) {
            float up = 0.85f - 1.6f * (i + 0.5f) / count, a = 2.39996f * i + 0.5f * rnd(seed + 40, i), across = sqrtf(1 - up * up);
            float s = stage == 3 ? 0.02f : 0.03f;
            color_t f = stage == 3 ? 0x8ab82c : 0xd81e18;
            mesh_blob(m, x + rx * 0.93f * across * cosf(a), c.y + ry * 0.93f * up, z + rx * 0.93f * across * sinf(a), s, s * 1.05f, s, color_vary(f, seed + (unsigned int) i, 0.1f));
        }
    }
    mesh_set_detail(m, old);
}

static void orchard_tile(mesh *m, float x0, float z0, float x1, float z1, int stage, unsigned int seed)
{
    // grass in patches, trodden and shaded under the tree
    for (int i = 0; i < 16; i++) {
        float ax = x0 + (x1 - x0) * (i % 4) / 4, az = z0 + (z1 - z0) * (i / 4) / 4;
        mesh_flat(m, ax, az, ax + (x1 - x0) / 4, az + (z1 - z0) / 4, 0.008f, PATTERN_COLOR(PATTERN_GRASS, color_vary(0x5c7a2e, seed + (unsigned int) i, 0.035f)));
    }
    float x = x0 + 0.56f + 0.06f * rnd(seed, 80), z = z0 + 0.56f + 0.06f * rnd(seed, 81);
    int old = mesh_set_detail(m, 1);
    disc(m, x, z, 0.24f, 0.22f, 0.0095f, 10, PATTERN_COLOR(PATTERN_GRASS, 0x55702b));
    for (int i = 0; i < 10 && stage > 1; i++) {
        // leaves, and at last a fruit or two, on the ground
        float a = 2.4f * i, r = 0.12f + 0.28f * rnd(seed + 60, i);
        disc(m, x + r * cosf(a), z + r * sinf(a), 0.022f, 0.014f, 0.0105f, 4, 0x2c5c20);
    }
    if (stage == 4) {
        gem(m, x + 0.27f, 0.028f, z + 0.12f, 0.024f, 0.024f, 0xc8241c);
        gem(m, x - 0.1f, 0.028f, z + 0.29f, 0.024f, 0.024f, 0xd0301e);
    }
    mesh_set_detail(m, old);
    orchard_tree(m, x, z, stage, seed);
}

static void farm(mesh *m, const building *b)
{
    // crop tiles in the order they ripen, as the game sets them
    static const int CX[5] = { 0, 1, 2, 2, 2 }, CY[5] = { 2, 2, 2, 1, 0 };
    unsigned int seed = (unsigned int) b->id;
    models_farmhouse(m, seed);
    int growth = b->data.industry.progress / 10;
    for (int i = 0; i < 5; i++) {
        int stage = growth - 4 * i;
        stage = stage < 0 ? 0 : (stage > 4 ? 4 : stage);
        unsigned int ts = seed * 7u + (unsigned int) i * 131u;
        float x0 = (float) CX[i], z0 = (float) CY[i], x1 = x0 + 1, z1 = z0 + 1;
        switch (b->type) {
            case BUILDING_WHEAT_FARM:
                models_wheat(m, x0, z0, stage, ts);
                break;
            case BUILDING_VEGETABLE_FARM:
                vegetable_tile(m, x0, z0, x1, z1, stage, ts);
                break;
            case BUILDING_FRUIT_FARM:
                orchard_tile(m, x0, z0, x1, z1, stage, ts);
                break;
            case BUILDING_OLIVE_FARM:
                models_olive(m, x0, z0, stage, ts);
                break;
            case BUILDING_VINES_FARM:
                models_vines(m, x0, z0, stage, ts);
                break;
            case BUILDING_PIG_FARM:
            default:
                models_pigsty(m, x0, z0, stage, ts);
                break;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Raw materials

// The raw material buildings as the game draws them. The quarry and the clay pit are dug into the
// ground: they draw their own ground (model_has_own_ground) with the pit below it.

// The clay pit: where its floor is, and the crane that lifts the clay (the bucket is a moving part)
#define CLAY_DEPTH 0.36f
#define CRANE_X 1.05f
#define CRANE_Y 0.94f
#define CRANE_Z 1.4f

/** Cut block of clay or stone, turned by `angle` round its middle */
static void clay_block(mesh *m, float x, float y, float z, float hx, float h, float hz, float angle, color_t c)
{
    int first = m->count;
    mesh_box_c(m, x, z, hx, hz, y, y + h, color_scale(c, 0.9f), c);
    mesh_rotate(m, first, angle, x, z);
}

/** Heap of blocks in rows, alternately red and white, a row shorter on each layer */
static void clay_heap(mesh *m, float x, float z, float y, int across, int deep, int layers, float angle, unsigned int seed)
{
    const float w = 0.105f, d = 0.085f, h = 0.062f;
    float ca = cosf(angle), sa = sinf(angle);
    for (int l = 0; l < layers; l++) {
        int nx = across - l, nz = deep - (l + 1) / 2;
        for (int i = 0; i < nx; i++) {
            for (int k = 0; k < nz; k++) {
                unsigned int id = (unsigned int) (l * 37 + i * 7 + k * 3);
                float u = (i - (nx - 1) / 2.0f) * w + 0.012f * (rnd(seed, id) - 0.5f), v = (k - (nz - 1) / 2.0f) * d + 0.012f * (rnd(seed + 1, id) - 0.5f);
                color_t c = (i + k + l) % 2 ? color_vary(0xf0dcc8, seed + id, 0.05f) : color_vary(0xe07870, seed + id, 0.07f);
                clay_block(m, x + u * ca - v * sa, y + l * h, z + u * sa + v * ca, w * 0.46f, h * 0.94f, d * 0.45f,
                    angle + 0.16f * (rnd(seed + 2, id) - 0.5f), PATTERN_COLOR(PATTERN_ROCK, c));
            }
        }
    }
}

/**
 * Clay pit as the game draws it: a ragged round hole in sandy ground, dark steep earth in the west and a long slope of
 * red clay in the east; heaps of cut blocks, red and white, on the floor and a few on the grass; a crane made of a
 * pole and a long arm with a stone as its counterweight.
 */
static void clay_pit(mesh *m, unsigned int seed)
{
    enum { AROUND = 64, RINGS = 17, HOLE = 9, POINTS = 14 };
    // the edge of the hole
    static const float EDGE[POINTS][2] = { { 0.5f, 1.63f }, { 0.95f, 1.86f }, { 1.45f, 1.94f }, { 1.78f, 1.76f }, { 1.93f, 1.28f },
        { 1.95f, 0.82f }, { 1.9f, 0.6f }, { 1.67f, 0.47f }, { 1.12f, 0.46f }, { 0.75f, 0.38f }, { 0.52f, 0.46f }, { 0.42f, 0.72f }, { 0.33f, 0.95f }, { 0.36f, 1.25f } };
    const float cx = 1.1f, cz = 1.15f;
    vec3 grid[AROUND][RINGS];
    int kind[AROUND]; // of the slope: dark earth, dark clay, red clay
    for (int i = 0; i < AROUND; i++) {
        float a = 2 * PI_F * i / AROUND;
        for (int k = 0; k < 4; k++) {
            // the corners of the plot
            float corner = atan2f((k & 1 ? 2 : 0) - cz, (k & 2 ? 2 : 0) - cx);
            corner += corner < 0 ? 2 * PI_F : 0;
            if (fabsf(corner - a) <= PI_F / AROUND) {
                a = corner;
            }
        }
        float dx = cosf(a), dz = sinf(a), rim = 0.8f;
        for (int k = 0; k < POINTS; k++) {
            const float *p = EDGE[k], *q = EDGE[(k + 1) % POINTS];
            float ex = q[0] - p[0], ez = q[1] - p[1], px = p[0] - cx, pz = p[1] - cz, det = dz * ex - dx * ez;
            if (fabsf(det) < 1e-6f) {
                continue;
            }
            float r = (pz * ex - px * ez) / det, s = (dx * pz - dz * px) / det;
            if (r > 0 && s >= 0 && s <= 1) {
                rim = r;
            }
        }
        float bx = dx > 1e-5f ? (2 - cx) / dx : (dx < -1e-5f ? -cx / dx : 99), bz = dz > 1e-5f ? (2 - cz) / dz : (dz < -1e-5f ? -cz / dz : 99);
        float border = fminf(bx, bz);
        rim = fminf(rim * (0.97f + 0.06f * rnd(seed, i)), border - 0.04f);
        // steep in the west, a slope one can walk up in the east
        float east = models_ease(dx, -0.1f, 0.75f), foot = fmaxf(rim - (0.17f + 0.45f * east), 0.2f);
        kind[i] = dx < -0.55f || (dz > 0.45f && dx < 0.25f) ? 0 : (dx < 0.35f && dz < 0 ? 1 : 2);
        for (int k = 0; k < RINGS; k++) {
            float r, y;
            if (k < 4) {
                r = foot * k / 3;
                y = -CLAY_DEPTH + (k == 3 ? 0.015f * rnd(seed + 1, i * 16 + k) : 0.01f);
            } else if (k < HOLE) {
                float t = (k - 3) / (float) (HOLE - 3);
                float rough = 0.6f * (rim - foot) / (HOLE - 3) * (1 - 0.5f * east);
                r = foot + (rim - foot) * t + rough * (rnd(seed + 2, i * 16 + k) - 0.5f);
                y = -CLAY_DEPTH * (1 - t) + (0.04f - 0.022f * east) * (rnd(seed + 3, i * 16 + k) - 0.5f);
            } else {
                float t = (k - HOLE) / (float) (RINGS - 1 - HOLE);
                r = rim + (border - rim) * t;
                y = k == RINGS - 1 ? 0 : 0.018f * (1 - t) * rnd(seed + 4, i * 16 + k);
            }
            grid[i][k] = v3(cx + dx * r, y, cz + dz * r);
        }
    }
    for (int i = 0; i < AROUND; i++) {
        for (int k = 0; k < RINGS - 1; k++) {
            int j = (i + 1) % AROUND;
            vec3 p = grid[i][k], q = grid[j][k], r = grid[j][k + 1], s = grid[i][k + 1];
            vec3 mid = v3_scale(v3_add(v3_add(p, q), v3_add(r, s)), 0.25f);
            for (int half = 0; half < 2; half++) {
                float n = rnd(seed + 5, (i * RINGS + k) * 2 + half), vary = 0.03f;
                color_t c;
                if (k < 3) {
                    // the floor: sand, red along the south and where the slope starts
                    vary = 0;
                    c = PATTERN_COLOR(PATTERN_SAND, mid.z > 1.42f || mid.x > 1.5f ? 0xc67c70 : 0xd4bc70);
                } else if (k < HOLE) {
                    static const color_t SLOPE[3][3] = { { 0x604a33, 0x4c3a29, 0x786040 }, { 0x985452, 0x864846, 0xa65f58 }, { 0xcf7a77, 0xc57270, 0xd6847e } };
                    c = PATTERN_COLOR(PATTERN_SAND, SLOPE[kind[i]][n < 0.5f ? 0 : (n < 0.8f ? 1 : 2)]);
                } else {
                    // sand round the hole that turns into the grass at the edges of the plot
                    float edge = fminf(fminf(mid.x, mid.z), fminf(2 - mid.x, 2 - mid.z)), near = (k - HOLE) / (float) (RINGS - 2 - HOLE);
                    float g = fmaxf(models_ease(edge, 0.24f, 0.02f), models_ease(near * v3_length(v3_sub(grid[i][RINGS - 1], grid[i][HOLE])), 0.12f, 0.45f));
                    vary = 0.015f;
                    c = PATTERN_COLOR(g < 0.25f ? PATTERN_SAND : PATTERN_GRASS, color_mix(0xdcc67c, 0x749030, g));
                }
                c = color_vary(c, seed + (unsigned int) ((i * RINGS + k) * 2 + half), vary);
                vec3 below = v3(mid.x + (mid.x - cx) * 0.6f, mid.y - 1, mid.z + (mid.z - cz) * 0.6f);
                if (half == 0) {
                    mesh_tri_out(m, p, r, s, below, c);
                } else if (k) {
                    mesh_tri_out(m, p, q, r, below, c);
                }
            }
        }
    }
    int old = mesh_set_detail(m, 1);
    // clods on the slope and round the edge
    for (int i = 0; i < 46; i++) {
        int at = (int) (AROUND * rnd(seed + 6, i)) % AROUND, k = 4 + (int) (6 * rnd(seed + 7, i));
        vec3 p = grid[at][k];
        float r = 0.014f + 0.022f * rnd(seed + 8, i);
        color_t c = k >= HOLE ? 0xb49a5c : (kind[at] == 0 ? 0x5e4832 : (kind[at] == 1 ? 0x8a4a48 : 0xb85e5a));
        lump(m, p.x, p.y - r * 0.4f, p.z, r, r, r * 0.9f, color_vary(c, seed + (unsigned int) i, 0.1f), seed + 60 + (unsigned int) i);
    }
    mesh_set_detail(m, old);

    // trampled clay on the floor
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 14; i++) {
        float a = 2.4f * i, r = 0.42f * sqrtf(rnd(seed + 9, i));
        disc(m, cx - 0.12f + r * cosf(a), cz + 0.02f + r * sinf(a), 0.02f + 0.05f * rnd(seed + 10, i), 0.02f + 0.035f * rnd(seed + 11, i), -CLAY_DEPTH + 0.026f, 7,
            color_vary(i % 3 ? 0xc07a68 : 0xb89c58, seed + (unsigned int) i, 0.06f));
    }
    mesh_set_detail(m, old);
    // blocks on the floor
    clay_heap(m, 0.8f, 0.82f, -CLAY_DEPTH + 0.01f, 5, 3, 3, -0.72f, seed + 20);
    clay_heap(m, 1.34f, 1.06f, -CLAY_DEPTH + 0.01f, 3, 3, 4, -0.35f, seed + 21);
    // planks laid ready beside them
    for (int i = 0; i < 4; i++) {
        beam(m, v3(0.92f + 0.055f * i, -CLAY_DEPTH + 0.035f, 1.08f + 0.03f * i), v3(0.86f + 0.055f * i, -CLAY_DEPTH + 0.035f, 1.24f + 0.03f * i), 0.03f, 0.02f,
            PATTERN_COLOR(PATTERN_WOOD, 0xf0e2c6));
    }
    // blocks on the grass in the north
    clay_block(m, 0.17f, 0, 0.29f, 0.07f, 0.1f, 0.055f, 0.2f, PATTERN_COLOR(PATTERN_ROCK, 0xd8685e));
    clay_block(m, 0.17f, 0.1f, 0.27f, 0.06f, 0.09f, 0.055f, 0.6f, PATTERN_COLOR(PATTERN_ROCK, 0xe87c70));
    clay_block(m, 0.31f, 0, 0.32f, 0.045f, 0.07f, 0.05f, 0.9f, PATTERN_COLOR(PATTERN_ROCK, 0x9aa8b0));
    clay_block(m, 0.28f, 0, 0.17f, 0.055f, 0.09f, 0.05f, -0.2f, PATTERN_COLOR(PATTERN_ROCK, 0xf2ead8));
    clay_block(m, 0.43f, 0, 0.19f, 0.05f, 0.12f, 0.055f, 0.3f, PATTERN_COLOR(PATTERN_ROCK, 0xe07468));

    // the crane: a pole with props, the arm lashed over it, a stone at its short end
    color_t wood = PATTERN_COLOR(PATTERN_WOOD, 0xe2cfae), rope = 0xc9b48a;
    const float px = 0.94f, pz = 1.47f, top = 0.74f;
    post(m, px, pz, -CLAY_DEPTH - 0.02f, top + 0.06f, 0.026f, wood);
    beam(m, v3(px - 0.16f, -CLAY_DEPTH, pz - 0.12f), v3(px, -CLAY_DEPTH + 0.3f, pz), 0.026f, 0.026f, wood);
    beam(m, v3(px + 0.2f, -CLAY_DEPTH, pz + 0.02f), v3(px, -CLAY_DEPTH + 0.3f, pz), 0.026f, 0.026f, wood);
    beam(m, v3(px + 0.02f, -CLAY_DEPTH, pz - 0.2f), v3(px, -CLAY_DEPTH + 0.3f, pz), 0.026f, 0.026f, wood);
    vec3 tail = v3(0.44f, 0.27f, 1.81f), tip = v3(CRANE_X, CRANE_Y, CRANE_Z);
    beam(m, tail, tip, 0.04f, 0.04f, wood);
    mesh_box_c(m, px, pz, 0.036f, 0.036f, top - 0.02f, top + 0.05f, rope, rope);
    mesh_box_c(m, CRANE_X - 0.005f, CRANE_Z + 0.004f, 0.03f, 0.03f, CRANE_Y - 0.035f, CRANE_Y + 0.03f, rope, rope);
    // its counterweight, roped on
    lump(m, 0.4f, 0.1f, 1.83f, 0.1f, 0.16f, 0.085f, 0xd8ccb4, seed + 30);
    for (int k = -1; k <= 1; k += 2) {
        beam(m, v3(0.4f + 0.07f * k, 0.12f, 1.83f + 0.04f * k), v3(0.46f, 0.29f, 1.8f), 0.012f, 0.012f, rope);
    }
}

// ---------------------------------------------------------------------------------------------
// Workshops

/** Hall with a tiled roof on the west part, yard with a lean-to in the east. */
// Each workshop as the game draws it: wine with its grape vat and press, oil with its arcade and
// olive press, weapons with its forge yard, furniture with its sheds and timber, pottery with its kiln.


/** Bare yard: trampled earth with a grass edge */
// ---------------------------------------------------------------------------------------------
// Market, granary, warehouse

/**
 * Granary as the game draws it: a round two-storey store on four stone piers. The lower drum has a
 * tiled roof all round it, the upper drum a low cone with an opening at the top; a hoist pole stands
 * at the front corner.
 */
static void granary(mesh *m, unsigned int seed)
{
    const float cx = 1.5f, cz = 1.5f;
    color_t stone = color_vary(0xa6a068, seed, 0.03f);       // yellowish stone of the piers
    color_t band = color_vary(0xc4bc7c, seed + 1, 0.03f);    // mouldings
    color_t panel = color_vary(0xa8aeb2, seed + 2, 0.03f);   // the grey store walls
    color_t roof = color_vary(TERRACOTTA, seed + 3, 0.05f);
    color_t paving = color_vary(0xb8ad96, seed + 4, 0.03f);
    // paved ground, the store's dark floor with a red kerb
    mesh_box(m, INSET, 0, INSET, 3 - INSET, 0.03f, 3 - INSET, STONE_DARK, paving);
    mesh_box(m, 0.42f, 0.03f, 0.42f, 2.58f, 0.06f, 2.58f, 0x7a2e20, 0x3c3026);
    // four piers under the drum, wider at the foot
    for (int i = 0; i < 4; i++) {
        float px = (i & 1) ? cx + 0.87f : cx - 0.87f;
        float pz = (i & 2) ? cz + 0.87f : cz - 0.87f;
        mesh_box_c(m, px, pz, 0.23f, 0.23f, 0.06f, 0.3f, color_scale(stone, 0.95f), stone);
        mesh_box_c(m, px, pz, 0.19f, 0.19f, 0.3f, 1.12f, stone, stone);
        int old = mesh_set_detail(m, 1);
        for (int k = 1; k < 5; k++) {
            float y = 0.3f + 0.16f * k;
            mesh_box_c(m, px, pz, 0.193f, 0.193f, y, y + 0.012f, color_scale(stone, 0.82f), stone);
        }
        mesh_set_detail(m, old);
    }
    // lower drum: flat underside, a moulding at the foot, piers and grey panels
    mesh_cylinder(m, cx, cz, 1.44f, 1.08f, 1.22f, 40, band, band);
    shape_bay_drum(m, cx, cz, 1.38f, 1.22f, 1.86f, 10, PI_F / 4, 0.24f, stone, panel);
    mesh_cylinder(m, cx, cz, 1.41f, 1.78f, 1.86f, 40, band, band);
    // the tiled roof round the lower drum, sloping gently up to the upper drum
    {
        float pr[] = { 1.48f, 1.48f, 1.0f };
        float ph[] = { 0, 0.04f, 0.16f };
        shape_lathe(m, cx, 1.81f, cz, pr, ph, 3, 40, roof, 0);
        float ur[] = { 1.0f, 1.48f };
        float uh[] = { 0, 0 };
        shape_lathe(m, cx, 1.81f, cz, ur, uh, 2, 40, color_scale(roof, 0.55f), 0);
    }
    // upper drum
    shape_bay_drum(m, cx, cz, 1.0f, 1.86f, 2.42f, 8, 0, 0.2f, stone, panel);
    mesh_cylinder(m, cx, cz, 1.03f, 2.36f, 2.42f, 32, band, band);
    // low cone roof with an opening at the top
    {
        float pr[] = { 1.13f, 1.13f, 0.9f, 0.62f, 0.36f, 0.17f, 0.17f };
        float ph[] = { 0, 0.03f, 0.14f, 0.23f, 0.29f, 0.32f, 0.3f };
        shape_lathe(m, cx, 2.39f, cz, pr, ph, 7, 40, roof, 0);
        mesh_cylinder(m, cx, cz, 0.165f, 2.58f, 2.69f, 12, 0x1c1814, 0x1c1814);
        int old = mesh_set_detail(m, 1);
        // rows of tiles running down the cone
        for (int i = 0; i < 24; i++) {
            float a = 2 * PI_F * (i + 0.5f) / 24;
            float ca = cosf(a), sa = sinf(a);
            beam(m, v3(cx + 1.12f * ca, 2.43f, cz + 1.12f * sa), v3(cx + 0.2f * ca, 2.715f, cz + 0.2f * sa),
                0.025f, 0.012f, color_scale(roof, 0.82f));
        }
        mesh_set_detail(m, old);
    }
    // hoist pole at the front corner: a box at its foot, four struts, a cross-arm at the top
    const float hx = 2.71f, hz = 2.71f;
    mesh_box_c(m, hx, hz, 0.14f, 0.14f, 0.03f, 0.16f, WOOD_DARK, color_scale(WOOD_DARK, 0.7f));
    beam(m, v3(hx, 0.1f, hz), v3(hx, 2.74f, hz), 0.04f, 0.04f, WOOD);
    for (int i = 0; i < 4; i++) {
        float dx = (i & 1) ? 0.12f : -0.12f, dz = (i & 2) ? 0.12f : -0.12f;
        beam(m, v3(hx + dx, 0.16f, hz + dz), v3(hx, 0.55f, hz), 0.025f, 0.025f, WOOD);
    }
    beam(m, v3(hx + 0.12f, 2.66f, hz - 0.12f), v3(hx - 0.12f, 2.66f, hz + 0.12f), 0.03f, 0.03f, WOOD);
    beam(m, v3(hx, 2.72f, hz), v3(hx - 0.4f, 2.84f, hz - 0.4f), 0.03f, 0.03f, WOOD);
}

// ---------------------------------------------------------------------------------------------
// Treadwheel, for the cranes of the quarry and the dock

/** Big wooden wheel men walk in, its axle along x, turned by `turn` radians */
void models_treadwheel(mesh *m, vec3 c, float r, float w, float turn, color_t col)
{
    wheel_ring(m, c, 0, r, r * 0.88f, w * 0.22f, 18, col); // two rims joined by treads
    wheel_ring(m, v3(c.x - w * 0.42f, c.y, c.z), 0, r, r * 0.86f, w * 0.16f, 18, col);
    wheel_ring(m, v3(c.x + w * 0.42f, c.y, c.z), 0, r, r * 0.86f, w * 0.16f, 18, col);
    int old = mesh_set_detail(m, 1);
    beam(m, v3(c.x - w * 0.75f, c.y, c.z), v3(c.x + w * 0.75f, c.y, c.z), r * 0.12f, r * 0.12f, WOOD_DARK);
    for (int i = 0; i < 4; i++) {
        float a = PI_F * (float) i / 4 + turn;
        vec3 d = v3(0, sinf(a) * r * 0.92f, cosf(a) * r * 0.92f);
        for (int k = -1; k <= 1; k += 2) {
            vec3 o = v3(c.x + k * w * 0.42f, c.y, c.z);
            beam(m, v3_sub(o, d), v3_add(o, d), 0.055f * r, 0.07f * r, WOOD_DARK);
        }
    }
    // the treads
    for (int i = 0; i < 16; i++) {
        float a = 2 * PI_F * (float) i / 16 + turn;
        vec3 o = v3(c.x, c.y + sinf(a) * r * 0.88f, c.z + cosf(a) * r * 0.88f);
        beam(m, v3(o.x - w * 0.48f, o.y, o.z), v3(o.x + w * 0.48f, o.y, o.z), 0.05f * r, 0.05f * r, color_scale(col, 0.7f));
    }
    mesh_set_detail(m, old);
}

int models_industry(mesh *out, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 747796405u;
    switch (b->type) {
        case BUILDING_MARKET:
            if (models_fancy_market(b)) {
                models_market_grand(out, seed);
            } else {
                models_market(out, seed);
            }
            return MODEL_FIXED;
        case BUILDING_GRANARY: granary(out, seed); return MODEL_FIXED;
        case BUILDING_WAREHOUSE: models_warehouse(out, seed); return MODEL_FIXED;
        case BUILDING_WAREHOUSE_SPACE: models_warehouse_space(out, b->subtype.warehouse_resource_id, b->loads_stored, (unsigned int) b->id); return MODEL_FIXED;
        case BUILDING_SHIPYARD:
        case BUILDING_DOCK:
        case BUILDING_WHARF:
            {
                const int water_side = (b->type == BUILDING_DOCK ? b->data.dock.orientation : b->data.industry.orientation) & 3;
                if (b->type == BUILDING_DOCK) {
                    models_dock(out, seed);
                } else if (b->type == BUILDING_WHARF) {
                    models_wharf(out, seed);
                } else {
                    // the four pictures show the ship with its stem to the water or to the land
                    models_shipyard(out, water_side == 0 || water_side == 3, seed);
                }
                return MODEL_FIXED_TURNS + (4 - water_side) % 4;
            }
        case BUILDING_WHEAT_FARM: case BUILDING_VEGETABLE_FARM: case BUILDING_FRUIT_FARM:
        case BUILDING_OLIVE_FARM: case BUILDING_VINES_FARM: case BUILDING_PIG_FARM:
            farm(out, b);
            return MODEL_FIXED;
        case BUILDING_MARBLE_QUARRY: models_marble_quarry(out, seed); return MODEL_FIXED;
        case BUILDING_IRON_MINE: models_iron_mine(out, seed); return MODEL_FIXED;
        case BUILDING_TIMBER_YARD: models_timber_yard(out, seed); return MODEL_FIXED;
        case BUILDING_CLAY_PIT: clay_pit(out, seed); return MODEL_FIXED;
        case BUILDING_WINE_WORKSHOP: models_wine_workshop(out, seed); return MODEL_FIXED;
        case BUILDING_OIL_WORKSHOP: models_oil_workshop(out, seed); return MODEL_FIXED;
        case BUILDING_WEAPONS_WORKSHOP: models_weapons_workshop(out, seed); return MODEL_FIXED;
        case BUILDING_FURNITURE_WORKSHOP: models_furniture_workshop(out, seed); return MODEL_FIXED;
        case BUILDING_POTTERY_WORKSHOP: models_pottery_workshop(out, seed); return MODEL_FIXED;
        default:
            return -1;
    }
}

// ---------------------------------------------------------------------------------------------
// Moving parts, as in the game's animations

/** The raw material that waits in the yard of a workshop, at its front corner */
void models_raw_material(mesh *m, int resource, unsigned int seed)
{
    const float x = 1.66f, z = 1.68f, y = 0.01f;
    switch (resource) {
        case RESOURCE_IRON:
        case RESOURCE_TIMBER:
        case RESOURCE_VINES:
        case RESOURCE_OLIVES:
            models_goods(m, resource, x, y, z, seed);
            break;
        default:
            // blocks of clay, pink and grey
            for (int i = 0; i < 9; i++) {
                int layer = i < 5 ? 0 : (i < 8 ? 1 : 2), k = i < 5 ? i : (i < 8 ? i - 5 : 0);
                float bx = x - 0.13f + 0.13f * (k % 3) + 0.05f * layer, bz = z - 0.07f + 0.14f * (k / 3) + 0.03f * layer;
                color_t c = color_vary((i % 3) == 1 ? 0xb0a49c : 0xd08878, seed + (unsigned int) i, 0.05f);
                mesh_box_c(m, bx, bz, 0.055f, 0.06f, y + 0.08f * layer, y + 0.08f * layer + 0.075f, color_scale(c, 0.88f), c);
            }
            break;
    }
}

static void clay_pit_moving(mesh *m, float t)
{
    // the bucket on its rope: full of clay on the way up
    float up = models_ease(t, 0.1f, 0.45f) - models_ease(t, 0.55f, 0.95f);
    float y = -CLAY_DEPTH + 0.02f + 0.62f * up, sway = 0.02f * sinf(2 * PI_F * t * 2) * up;
    const float z = CRANE_Z;
    float x = CRANE_X + sway;
    color_t wood = PATTERN_COLOR(PATTERN_WOOD, 0x7a5c3c);
    beam(m, v3(CRANE_X, CRANE_Y, z), v3(x, y + 0.34f, z), 0.011f, 0.011f, 0xf0ece0);
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 4; k++) {
        float a = PI_F / 2 * k;
        beam(m, v3(x, y + 0.34f, z), v3(x + 0.115f * cosf(a), y + 0.17f, z + 0.115f * sinf(a)), 0.007f, 0.007f, 0xd8cdb4);
    }
    float hr[] = { 0.112f, 0.119f }, hh[] = { 0, 0.018f };
    shape_lathe(m, x, y + 0.04f, z, hr, hh, 2, 12, 0x3e342a, 0);
    shape_lathe(m, x, y + 0.13f, z, hr, hh, 2, 12, 0x3e342a, 0);
    static const float LUMP[6][3] = { { 0, 0, 0.055f }, { 0.055f, 0.02f, 0.042f }, { -0.05f, 0.03f, 0.045f }, { 0.01f, -0.06f, 0.04f }, { -0.01f, 0.065f, 0.038f },
        { -0.055f, -0.035f, 0.036f } };
    for (int i = 0; i < 6; i++) {
        mesh_blob(m, x + LUMP[i][0], y + 0.165f + (i ? 0 : 0.02f), z + LUMP[i][1], LUMP[i][2], LUMP[i][2] * 0.85f, LUMP[i][2], i & 1 ? 0xe28078 : 0xcc6660);
    }
    mesh_set_detail(m, old);
    float pr[] = { 0.085f, 0.115f, 0.115f, 0.098f, 0.09f };
    float ph[] = { 0, 0.17f, 0.18f, 0.18f, 0.12f };
    shape_lathe(m, x, y, z, pr, ph, 5, 12, wood, 1);
}

/** What is stored behind a bay of the granary's drum: sacks and loaves heaped up to the top */
static void granary_bay(mesh *m, float r, float a, float half, float y0, float y1, unsigned int seed)
{
    const float cx = 1.5f, cz = 1.5f;
    for (int i = 0; i < 4; i++) {
        float a0 = a - half + half * i / 2, a1 = a - half + half * (i + 1) / 2;
        mesh_quad_out(m, v3(cx + r * cosf(a0), y0, cz + r * sinf(a0)), v3(cx + r * cosf(a1), y0, cz + r * sinf(a1)),
            v3(cx + r * cosf(a1), y1, cz + r * sinf(a1)), v3(cx + r * cosf(a0), y1, cz + r * sinf(a0)), v3(cx, (y0 + y1) / 2, cz), 0x6a4c22);
    }
    static const color_t GRAIN[5] = { 0xc8a058, 0xb08040, 0xdcbc78, 0x946830, 0xc09048 };
    int columns = (int) (2 * half * r / 0.115f), rows = (int) ((y1 - y0) / 0.09f);
    for (int k = 0; k < rows; k++) {
        for (int i = 0; i < columns; i++) {
            unsigned int n = seed + (unsigned int) (k * 31 + i);
            float b = a - half + 2 * half * (i + 0.5f + 0.5f * (k & 1) - 0.25f) / columns;
            person_ball(m, v3(cx + r * cosf(b), y0 + (k + 0.5f) * (y1 - y0) / rows, cz + r * sinf(b)), 0.064f, 0.046f, 0.064f, 6, 4, GRAIN[(int) (rnd(n, 3) * 4.99f)], 0x6a4c22);
        }
    }
}

static void granary_moving(mesh *m, int state, float t)
{
    const int full = state >> 1;
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        if (i >= full) {
            break;
        }
        // from the left of the picture to the right, and the same behind
        for (int back = 0; back < 2; back++) {
            granary_bay(m, 1.355f, PI_F * (99 - 36 * i + 180 * back) / 180, 0.205f, 1.27f, 1.76f, 40u + (unsigned int) i);
            granary_bay(m, 0.975f, PI_F * (112.5f - 45 * i + 180 * back) / 180, 0.27f, 1.98f, 2.34f, 80u + (unsigned int) i);
        }
    }
    if (full == 4) {
        granary_bay(m, 1.355f, PI_F * 0.75f, 0.205f, 1.27f, 1.76f, 60u);
        granary_bay(m, 1.355f, -PI_F * 0.25f, 0.205f, 1.27f, 1.76f, 61u);
    }
    mesh_set_detail(m, old);
    // the hoist: a basket of grain goes up and down at the pole
    const float hx = 2.71f, hz = 2.71f;
    float up = state & MODEL_WORKING ? models_swing(t) : 0;
    float y = 0.1f + 0.78f * up;
    const float bx = hx + 0.1f, bz = hz - 0.32f; // clear of the pier
    beam(m, v3(hx, 2.6f, hz), v3(bx, 2.72f, bz), 0.03f, 0.03f, WOOD);
    beam(m, v3(bx, 2.72f, bz), v3(bx, y + 0.24f, bz), 0.016f, 0.016f, 0xd8ccb0);
    for (int k = -1; k <= 1; k += 2) {
        beam(m, v3(bx, y + 0.24f, bz), v3(bx, y + 0.12f, bz + k * 0.09f), 0.007f, 0.007f, 0xd8ccb0);
    }
    basket(m, bx, bz, y, 0.1f, 0.14f, 0xd8b050);
    if (state & MODEL_WORKING) {
        models_cloth(m, v3(hx, 2.74f, hz), v3(hx, 2.6f, hz), v3(0.17f, 0, -0.12f), v3(0.57f, 0, 0.82f), 0.03f, t * 4, 0x9a5a34, 0x7a4226);
    }
}

static void warehouse_moving(mesh *m, int state, float t)
{
    if (state & MODEL_WORKING) {
        // two buckets on pulleys under the eaves; one goes up as the other goes down
        for (int k = 0; k < 2; k++) {
            float f = models_swing(k ? t + 0.5f : t), y = 0.06f + 0.62f * f;
            float x = k ? 1.03f : 0.5f, z = k ? 0.5f : 1.03f;
            wheel_ring(m, v3(x, 0.94f, z), k ? 0 : 1, 0.05f, 0.02f, 0.025f, 10, 0x6a4a30);
            beam(m, v3(x, 0.93f, z), v3(x, y + 0.2f, z), 0.009f, 0.009f, 0xd8ccb0);
            int old = mesh_set_detail(m, 1);
            for (int s = -1; s <= 1; s += 2) {
                beam(m, v3(x, y + 0.2f, z), v3(x + (k ? 0 : s * 0.055f), y + 0.11f, z + (k ? s * 0.055f : 0)), 0.007f, 0.007f, 0x3a3230);
            }
            mesh_set_detail(m, old);
            barrel(m, x, z, y, 0.065f, 0.12f, k ? 0xa8622e : 0x8a5230);
            mesh_blob(m, x, y + 0.115f, z, 0.05f, 0.03f, 0.05f, k ? 0xd8b050 : 0xb04a30);
        }
    }
    if (state & 2) {
        // the trade centre flies a purple flag with golden scales
        const float y = 1.34f, w = 0.36f;
        post(m, 0.5f, 0.5f, y, y + 0.56f, 0.014f, GOLD);
        mesh_blob(m, 0.5f, y + 0.58f, 0.5f, 0.024f, 0.024f, 0.024f, GOLD);
        float s = 0.02f * sinf(2 * PI_F * t);
        const float q = 0.7071f; // it faces the corner that looks at the player
        vec3 a = v3(0.5f - w / 2 * q, y + 0.54f, 0.5f + w / 2 * q), b = v3(0.5f + w / 2 * q, y + 0.54f, 0.5f - w / 2 * q);
        vec3 c = v3(a.x + s, y + 0.24f, a.z + s), d = v3(b.x + s, y + 0.24f, b.z + s), out = v3(q, 0, q);
        beam(m, a, b, 0.02f, 0.02f, GOLD);
        person_drape(m, a, b, c, d, 4, out, 0.012f, 0x5a1a8a, GOLD);
        for (int side = -1; side <= 1; side += 2) {
#define FP(u, v) v3(0.5f + (u) * q + side * 0.026f * q + s * 0.5f, y + (v), 0.5f - (u) * q + side * 0.026f * q + s * 0.5f)
            beam(m, FP(0, 0.3f), FP(0, 0.48f), 0.012f, 0.012f, GOLD);
            beam(m, FP(-0.1f, 0.46f), FP(0.1f, 0.46f), 0.012f, 0.012f, GOLD);
            beam(m, FP(-0.05f, 0.3f), FP(0.05f, 0.3f), 0.012f, 0.012f, GOLD);
            for (int k = -1; k <= 1; k += 2) {
                beam(m, FP(k * 0.1f, 0.46f), FP(k * 0.13f, 0.37f), 0.006f, 0.006f, GOLD);
                beam(m, FP(k * 0.1f, 0.46f), FP(k * 0.07f, 0.37f), 0.006f, 0.006f, GOLD);
                beam(m, FP(k * 0.14f, 0.365f), FP(k * 0.06f, 0.365f), 0.014f, 0.014f, GOLD);
            }
#undef FP
        }
    }
}

void models_industry_moving(mesh *out, const building *b, int state, float t)
{
    switch (b->type) {
        case BUILDING_MARBLE_QUARRY: models_marble_quarry_moving(out, t); break;
        case BUILDING_IRON_MINE: if (state & MODEL_WORKING) models_iron_mine_moving(out, t); break;
        case BUILDING_CLAY_PIT: if (state & MODEL_WORKING) clay_pit_moving(out, t); break;
        case BUILDING_TIMBER_YARD: if (state & MODEL_WORKING) models_timber_yard_moving(out, t); break;
        case BUILDING_WINE_WORKSHOP: models_wine_workshop_moving(out, state, t); break;
        case BUILDING_OIL_WORKSHOP: models_oil_workshop_moving(out, state, t); break;
        case BUILDING_WEAPONS_WORKSHOP: models_weapons_workshop_moving(out, state, t); break;
        case BUILDING_FURNITURE_WORKSHOP: models_furniture_workshop_moving(out, state, t); break;
        case BUILDING_POTTERY_WORKSHOP: models_pottery_workshop_moving(out, state, t); break;
        case BUILDING_MARKET: models_market_moving(out, state, t); break;
        case BUILDING_GRANARY: granary_moving(out, state, t); break;
        case BUILDING_WAREHOUSE: warehouse_moving(out, state, t); break;
        case BUILDING_DOCK: models_dock_moving(out, state, t); break;
        default: break;
    }
}
