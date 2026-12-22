// Farms, raw materials, workshops, market, granary, warehouse, docks and shipyards

#include "models_internal.h"
#include "models_person.h"

#define PI_F 3.14159265f

// ---------------------------------------------------------------------------------------------
// Small helpers

static vec3 face_n(shape_face face)
{
    static const float NX[4] = { 0, 1, 0, -1 };
    static const float NZ[4] = { -1, 0, 1, 0 };
    return v3(NX[face & 3], 0, NZ[face & 3]);
}

/** Point on a wall: (x, z) on the wall surface, s along the wall, d out of it */
static vec3 wp(float x, float z, shape_face face, float s, float y, float d)
{
    vec3 n = face_n(face);
    return v3(x - n.z * s + n.x * d, y, z + n.x * s + n.z * d);
}

static void wbox(mesh *m, float x, float z, shape_face face, float s0, float s1, float y0, float y1, float d0,
    float d1, color_t side, color_t top)
{
    vec3 a = wp(x, z, face, s0, y0, d0), b = wp(x, z, face, s1, y0, d1);
    mesh_box(m, fminf(a.x, b.x), y0, fminf(a.z, b.z), fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z), side, top);
}

static void wquad(mesh *m, float x, float z, shape_face face, float s0, float s1, float y0, float y1, float d,
    color_t c)
{
    vec3 in = wp(x, z, face, (s0 + s1) / 2, (y0 + y1) / 2, d - 1);
    mesh_quad_out(m, wp(x, z, face, s0, y0, d), wp(x, z, face, s1, y0, d), wp(x, z, face, s1, y1, d),
        wp(x, z, face, s0, y1, d), in, c);
}

/** Dark arched opening (no frame) on a wall */
static void arch_opening(mesh *m, float x, float z, shape_face face, float y, float w, float h, color_t c)
{
    float hw = w / 2, spring = y + h - hw;
    wquad(m, x, z, face, -hw, hw, y, spring, 0.004f, c);
    vec3 in = wp(x, z, face, 0, spring, -1);
    for (int i = 0; i < 4; i++) {
        float a0 = PI_F * (float) i / 4, a1 = PI_F * (float) (i + 1) / 4;
        mesh_tri_out(m, wp(x, z, face, 0, spring, 0.004f),
            wp(x, z, face, hw * cosf(a0), spring + hw * sinf(a0), 0.004f),
            wp(x, z, face, hw * cosf(a1), spring + hw * sinf(a1), 0.004f), in, c);
    }
}

/** Window with a stone sill and lintel, and open shutters unless shutter is 0 */
static void window(mesh *m, float x, float z, float y, float w, float h, shape_face face, color_t shutter)
{
    float hw = w / 2;
    wquad(m, x, z, face, -hw, hw, y, y + h, 0.004f, WINDOW);
    int old = mesh_set_detail(m, 1);
    wbox(m, x, z, face, -hw - 0.012f, hw + 0.012f, y - 0.012f, y, 0, 0.018f, STONE, MARBLE_SHADE);
    wbox(m, x, z, face, -hw - 0.008f, hw + 0.008f, y + h, y + h + 0.012f, 0, 0.01f, STONE, MARBLE_SHADE);
    if (shutter) {
        color_t dark = color_scale(shutter, 0.85f);
        wbox(m, x, z, face, -hw - hw * 0.9f, -hw - 0.002f, y, y + h, 0, 0.007f, dark, shutter);
        wbox(m, x, z, face, hw + 0.002f, hw + hw * 0.9f, y, y + h, 0, 0.007f, dark, shutter);
    }
    mesh_set_detail(m, old);
}

/** Door raised on the plinth with a stone step in front */
static void entry(mesh *m, float x, float z, float w, float h, shape_face face, int arched, color_t door)
{
    shape_door(m, x, z, 0.05f, w, h, face, arched, STONE, door);
    wbox(m, x, z, face, -w * 0.75f, w * 0.75f, 0, 0.05f, 0, 0.05f, STONE_DARK, STONE);
}

/** Four walls without top or bottom */
static void walls(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, color_t c)
{
    vec3 in = v3((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2);
    mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y1, z0), v3(x0, y1, z0), in, c);
    mesh_quad_out(m, v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1), in, c);
    mesh_quad_out(m, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), in, c);
    mesh_quad_out(m, v3(x1, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x1, y1, z0), in, c);
}

/** Walls on a stone plinth with a roof that has eaves. Returns the top. */
static float block(mesh *m, float x0, float z0, float x1, float z1, float y, float wall_h, color_t wall,
    color_t roof, shape_roof_type type, float roof_h)
{
    const float plinth = 0.05f, p = 0.012f;
    mesh_box(m, x0 - p, y, z0 - p, x1 + p, y + plinth, z1 + p, STONE_DARK, STONE);
    walls(m, x0, z0, x1, z1, y + plinth, y + wall_h, wall);
    return shape_roof(m, x0, z0, x1, z1, y + wall_h, roof_h, type, 0.045f, roof, wall);
}

/** Box between two points with the given cross-section */
static void beam(mesh *m, vec3 a, vec3 b, float w, float h, color_t c)
{
    vec3 d = v3_sub(b, a);
    float len = v3_length(d);
    if (len < 1e-5f) {
        return;
    }
    d = v3_scale(d, 1.0f / len);
    vec3 ref = fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
    vec3 s = v3_scale(v3_normalize(v3_cross(d, ref)), w / 2);
    vec3 u = v3_scale(v3_normalize(v3_cross(s, d)), h / 2);
    vec3 p[8];
    for (int e = 0; e < 2; e++) {
        vec3 c0 = e ? b : a;
        p[e * 4 + 0] = v3_sub(v3_sub(c0, s), u);
        p[e * 4 + 1] = v3_sub(v3_add(c0, s), u);
        p[e * 4 + 2] = v3_add(v3_add(c0, s), u);
        p[e * 4 + 3] = v3_add(v3_sub(c0, s), u);
    }
    vec3 mid = v3_lerp(a, b, 0.5f);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        mesh_quad_out(m, p[i], p[j], p[4 + j], p[4 + i], mid, c);
    }
    mesh_quad_out(m, p[0], p[1], p[2], p[3], mid, c);
    mesh_quad_out(m, p[4], p[5], p[6], p[7], mid, c);
}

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

/** Solid wheel with an axle along x or z */
static void wheel(mesh *m, vec3 c, int axis_z, float r, float w, color_t col)
{
    vec3 d = axis_z ? v3(0, 0, w / 2) : v3(w / 2, 0, 0);
    tube(m, v3_sub(c, d), v3_add(c, d), r, r, 7, col, color_scale(col, 0.85f), color_scale(col, 0.85f));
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

/** Larger rocky mound */
static void mound(mesh *m, float cx, float cz, float rx, float rz, float h, color_t c, unsigned int seed)
{
    vec3 r0[8], r1[8], r2[8];
    for (int i = 0; i < 8; i++) {
        float a = 2 * PI_F * ((float) i + 0.3f * rnd(seed, i)) / 8;
        float j0 = 0.9f + 0.14f * rnd(seed, i + 10);
        r0[i] = v3(cx + cosf(a) * rx * j0, 0, cz + sinf(a) * rz * j0);
        float a1 = a + PI_F / 8;
        float j1 = 0.6f + 0.16f * rnd(seed, i + 20);
        r1[i] = v3(cx + cosf(a1) * rx * j1, h * (0.42f + 0.16f * rnd(seed, i + 30)), cz + sinf(a1) * rz * j1);
        float j2 = 0.24f + 0.12f * rnd(seed, i + 40);
        r2[i] = v3(cx + cosf(a) * rx * j2, h * (0.8f + 0.12f * rnd(seed, i + 50)), cz + sinf(a) * rz * j2);
    }
    vec3 top = v3(cx, h, cz), in = v3(cx, h * 0.3f, cz);
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) % 8;
        color_t a = color_vary(c, seed + (unsigned int) i * 5, 0.08f);
        color_t b = color_vary(c, seed + (unsigned int) i * 5 + 1, 0.08f);
        mesh_tri_out(m, r0[i], r0[j], r1[i], in, a);
        mesh_tri_out(m, r1[i], r0[j], r1[j], in, b);
        mesh_tri_out(m, r1[i], r2[j], r2[i], in, b);
        mesh_tri_out(m, r1[i], r1[j], r2[j], in, a);
        mesh_tri_out(m, r2[i], r2[j], top, in, color_scale(a, 1.05f));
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

/** Pile of loose material (grain, ore, clay, sawdust) */
static void heap(mesh *m, float x, float z, float y, float r, float h, color_t c)
{
    float pr[] = { r, r * 0.5f, 0 };
    float ph[] = { 0, h * 0.68f, h };
    shape_lathe(m, x, y, z, pr, ph, 3, 7, c, 0);
}

/** Big storage jar (dolium) or pot */
static void jar(mesh *m, float x, float z, float y, float h, float r, color_t c)
{
    float pr[] = { r * 0.55f, r, r * 0.8f, r * 0.55f };
    float ph[] = { 0, h * 0.5f, h * 0.88f, h };
    shape_lathe(m, x, y, z, pr, ph, 4, 5, c, 2);
}

/** Amphora with a pointed foot */
static void amphora(mesh *m, float x, float z, float y, float h, color_t c)
{
    float pr[] = { 0, h * 0.17f, h * 0.18f, h * 0.06f, h * 0.075f };
    float ph[] = { 0, h * 0.3f, h * 0.62f, h * 0.86f, h };
    shape_lathe(m, x, y, z, pr, ph, 5, 5, c, 2);
}

/** Simpler amphora for stacks of goods */
static void amphora_small(mesh *m, float x, float z, float y, float h, color_t c)
{
    float pr[] = { 0, h * 0.18f, h * 0.065f, h * 0.075f };
    float ph[] = { 0, h * 0.45f, h * 0.86f, h };
    shape_lathe(m, x, y, z, pr, ph, 4, 5, c, 2);
}

static void sack(mesh *m, float x, float z, float y, float s, color_t c)
{
    float pr[] = { s * 0.42f, s * 0.47f, s * 0.22f, 0 };
    float ph[] = { 0, s * 0.42f, s * 0.86f, s };
    shape_lathe(m, x, y, z, pr, ph, 4, 5, c, 0);
}

/** Wicker basket with its produce heaped on top */
static void basket(mesh *m, float x, float z, float y, float r, float h, color_t produce)
{
    mesh_cylinder(m, x, z, r, y, y + h, 6, 0x8a6a3e, 0);
    mesh_cone(m, x, z, r * 0.98f, y + h, y + h + r * 0.55f, 6, produce);
}

static void crate(mesh *m, float x, float z, float y, float s, color_t c)
{
    mesh_box_c(m, x, z, s / 2, s / 2, y, y + s, color_scale(c, 0.9f), c);
    int old = mesh_set_detail(m, 1);
    color_t band = color_scale(c, 0.68f);
    mesh_box_c(m, x, z, s / 2 + 0.003f, s / 2 + 0.003f, y + s * 0.42f, y + s * 0.58f, band, band);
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

/** Lying log: bark sides and pale cut ends */
static void log_x(mesh *m, float x0, float x1, float y, float z, float r, color_t bark)
{
    tube(m, v3(x0, y, z), v3(x1, y, z), r, r, 6, bark, 0xc8a46e, 0xc8a46e);
}

static void log_z(mesh *m, float z0, float z1, float y, float x, float r, color_t bark)
{
    tube(m, v3(x, y, z0), v3(x, y, z1), r, r, 6, bark, 0xc8a46e, 0xc8a46e);
}

/**
 * Lean-to roof on posts: high along one side, low on the `low` side, where the posts stand.
 */
static void lean_to(mesh *m, float x0, float z0, float x1, float z1, float y_high, float y_low, shape_face low,
    color_t roof, color_t wood, int posts)
{
    float xs[4] = { x0, x1, x1, x0 }, zs[4] = { z0, z0, z1, z1 };
    vec3 top[4], bot[4];
    for (int i = 0; i < 4; i++) {
        int is_low = (low == FACE_EAST && xs[i] == x1) || (low == FACE_WEST && xs[i] == x0) ||
            (low == FACE_SOUTH && zs[i] == z1) || (low == FACE_NORTH && zs[i] == z0);
        float y = is_low ? y_low : y_high;
        top[i] = v3(xs[i], y + 0.016f, zs[i]);
        bot[i] = v3(xs[i], y, zs[i]);
    }
    vec3 c = v3((x0 + x1) / 2, (y_low + y_high) / 2, (z0 + z1) / 2);
    mesh_quad_out(m, top[0], top[1], top[2], top[3], v3_sub(c, v3(0, 1, 0)), roof);
    mesh_quad_out(m, bot[0], bot[1], bot[2], bot[3], v3_add(c, v3(0, 1, 0)), color_scale(roof, 0.6f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        mesh_quad_out(m, bot[i], bot[j], top[j], top[i], c, color_scale(roof, 0.7f));
    }
    mesh_set_detail(m, old);
    // posts along the low side
    float ax0, az0, ax1, az1;
    const float in = 0.025f;
    switch (low) {
        case FACE_EAST: ax0 = ax1 = x1 - in; az0 = z0 + in; az1 = z1 - in; break;
        case FACE_WEST: ax0 = ax1 = x0 + in; az0 = z0 + in; az1 = z1 - in; break;
        case FACE_SOUTH: az0 = az1 = z1 - in; ax0 = x0 + in; ax1 = x1 - in; break;
        default: az0 = az1 = z0 + in; ax0 = x0 + in; ax1 = x1 - in; break;
    }
    for (int i = 0; i < posts; i++) {
        float t = posts > 1 ? (float) i / (posts - 1) : 0.5f;
        post(m, ax0 + (ax1 - ax0) * t, az0 + (az1 - az0) * t, 0, y_low, 0.012f, wood);
    }
    old = mesh_set_detail(m, 1);
    beam(m, v3(ax0, y_low - 0.01f, az0), v3(ax1, y_low - 0.01f, az1), 0.022f, 0.02f, color_scale(wood, 0.85f));
    mesh_set_detail(m, old);
}

/**
 * Striped cloth awning from a wall line (x0, z0)-(x1, z1) at height y, sloping out `depth` towards
 * `face` and down `drop`, with a valance.
 */
static void awning(mesh *m, float x0, float z0, float x1, float z1, float y, float depth, float drop,
    shape_face face, int stripes, color_t a, color_t b)
{
    vec3 n = face_n(face);
    for (int i = 0; i < stripes; i++) {
        float t0 = (float) i / stripes, t1 = (float) (i + 1) / stripes;
        vec3 p0 = v3(x0 + (x1 - x0) * t0, y, z0 + (z1 - z0) * t0);
        vec3 p1 = v3(x0 + (x1 - x0) * t1, y, z0 + (z1 - z0) * t1);
        vec3 q0 = v3(p0.x + n.x * depth, y - drop, p0.z + n.z * depth);
        vec3 q1 = v3(p1.x + n.x * depth, y - drop, p1.z + n.z * depth);
        color_t c = (i & 1) ? b : a;
        mesh_quad_out(m, p0, p1, q1, q0, v3(p0.x, y - 1, p0.z), c);
        mesh_quad_out(m, p0, p1, q1, q0, v3(p0.x, y + 1, p0.z), color_scale(c, 0.75f));
        int old = mesh_set_detail(m, 1);
        vec3 r0 = v3(q0.x, q0.y - 0.025f, q0.z), r1 = v3(q1.x, q1.y - 0.025f, q1.z);
        vec3 out = v3(q0.x + n.x, q0.y, q0.z + n.z), in = v3(q0.x - n.x, q0.y, q0.z - n.z);
        mesh_quad_out(m, q0, q1, r1, r0, in, c);
        mesh_quad_out(m, q0, q1, r1, r0, out, color_scale(c, 0.75f));
        mesh_set_detail(m, old);
    }
}

/** Stack of goods of one resource around (x, z), filling about `s` across */
static void goods(mesh *m, int resource, float x, float z, float y, float s, unsigned int seed)
{
    color_t c = resource_color(resource);
    float q = s * 0.26f;
    switch (resource) {
        case RESOURCE_WHEAT:
            for (int i = 0; i < 4; i++) {
                sack(m, x + ((i & 1) ? q : -q), z + ((i & 2) ? q : -q), y, s * 0.5f, color_vary(0xcdb27a, seed + i, 0.05f));
            }
            break;
        case RESOURCE_VEGETABLES:
        case RESOURCE_FRUIT:
        case RESOURCE_OLIVES:
        case RESOURCE_VINES:
            for (int i = 0; i < 4; i++) {
                basket(m, x + ((i & 1) ? q : -q), z + ((i & 2) ? q : -q), y, s * 0.21f, s * 0.24f,
                    color_vary(c, seed + i, 0.08f));
            }
            break;
        case RESOURCE_MEAT:
            jar(m, x - q, z - q, y, s * 0.38f, s * 0.17f, 0x8a5a3a);
            jar(m, x + q, z + q, y, s * 0.38f, s * 0.17f, 0x7a4e32);
            crate(m, x + q, z - q, y, s * 0.34f, 0x9a6a4a);
            crate(m, x - q, z + q, y, s * 0.34f, c);
            break;
        case RESOURCE_OIL:
        {
            // a big round oil jar
            float pr[] = { s * 0.14f, s * 0.33f, s * 0.35f, s * 0.2f, s * 0.08f, s * 0.1f };
            float ph[] = { 0, s * 0.16f, s * 0.32f, s * 0.52f, s * 0.58f, s * 0.63f };
            shape_lathe(m, x, y, z, pr, ph, 6, 10, color_vary(0x7c7c4c, seed, 0.05f), 2);
            break;
        }
        case RESOURCE_WINE: {
            color_t clay = 0x7a4a6e; // purple-red wine jars
            for (int i = 0; i < 3; i++) {
                float a = 2 * PI_F * (float) i / 3 + 0.5f;
                amphora_small(m, x + cosf(a) * q * 1.05f, z + sinf(a) * q * 1.05f, y - 0.01f, s * 0.72f,
                    color_vary(clay, seed + i, 0.06f));
            }
            int old = mesh_set_detail(m, 1);
            mesh_box(m, x - s * 0.45f, y + s * 0.3f, z - s * 0.45f, x - s * 0.42f, y + s * 0.33f, z + s * 0.45f, WOOD, WOOD);
            mesh_box(m, x + s * 0.42f, y + s * 0.3f, z - s * 0.45f, x + s * 0.45f, y + s * 0.33f, z + s * 0.45f, WOOD, WOOD);
            mesh_set_detail(m, old);
            break;
        }
        case RESOURCE_IRON:
            for (int layer = 0; layer < 3; layer++) {
                for (int i = 0; i < 2; i++) {
                    float o = (i ? q : -q) * 0.8f;
                    float yy = y + layer * s * 0.08f;
                    if (layer & 1) {
                        mesh_box(m, x + o - s * 0.07f, yy, z - s * 0.3f, x + o + s * 0.07f, yy + s * 0.08f, z + s * 0.3f, 0x55555c, 0x6e6e76);
                    } else {
                        mesh_box(m, x - s * 0.3f, yy, z + o - s * 0.07f, x + s * 0.3f, yy + s * 0.08f, z + o + s * 0.07f, 0x55555c, 0x6e6e76);
                    }
                }
            }
            break;
        case RESOURCE_TIMBER:
            log_x(m, x - s * 0.42f, x + s * 0.42f, y + s * 0.09f, z - s * 0.1f, s * 0.09f, color_vary(c, seed, 0.06f));
            log_x(m, x - s * 0.42f, x + s * 0.42f, y + s * 0.09f, z + s * 0.1f, s * 0.09f, color_vary(c, seed + 1, 0.06f));
            log_x(m, x - s * 0.4f, x + s * 0.4f, y + s * 0.24f, z, s * 0.09f, color_vary(c, seed + 2, 0.06f));
            break;
        case RESOURCE_CLAY:
            heap(m, x, z, y, s * 0.42f, s * 0.34f, color_vary(0xb07048, seed, 0.05f));
            lump(m, x + q, y, z + q, s * 0.16f, s * 0.14f, s * 0.14f, color_vary(0xa86a48, seed + 1, 0.06f), seed);
            break;
        case RESOURCE_MARBLE:
            mesh_box_c(m, x - q * 0.5f, z, s * 0.28f, s * 0.36f, y, y + s * 0.3f, MARBLE_SHADE, MARBLE);
            mesh_box_c(m, x + q * 1.1f, z + q * 0.6f, s * 0.14f, s * 0.18f, y, y + s * 0.22f, MARBLE_SHADE, MARBLE);
            break;
        case RESOURCE_WEAPONS:
            crate(m, x - q, z - q * 0.5f, y, s * 0.36f, 0x7a5a3a);
            crate(m, x + q, z - q * 0.5f, y, s * 0.3f, 0x6e5034);
            for (int i = 0; i < 3; i++) {
                float px = x - q + i * q;
                beam(m, v3(px, y, z + q * 1.2f), v3(px + 0.01f, y + s * 0.34f, z + q * 0.9f), s * 0.2f, 0.012f,
                    i == 1 ? 0x96302a : 0x8a2c26);
                int old = mesh_set_detail(m, 1);
                gem(m, px + 0.005f, y + s * 0.17f, z + q * 1.03f, 0.012f, 0.012f, GOLD);
                mesh_set_detail(m, old);
            }
            break;
        case RESOURCE_FURNITURE:
            mesh_box_c(m, x - q, z - q, s * 0.2f, s * 0.14f, y, y + s * 0.22f, 0x8a5a32, 0x9a6a3a);
            mesh_box_c(m, x - q, z - q, s * 0.21f, s * 0.15f, y + s * 0.22f, y + s * 0.26f, 0x6e4628, 0x7a5030);
            mesh_box_c(m, x + q, z + q * 0.3f, s * 0.14f, s * 0.24f, y, y + s * 0.46f, 0x8a5a32, 0x9a6a3a);
            mesh_box(m, x - s * 0.4f, y + s * 0.14f, z + q * 0.8f, x + s * 0.05f, y + s * 0.18f, z + q * 1.5f, 0x9a6a3a, 0xa87a48);
            post(m, x - s * 0.36f, z + q * 1.15f, y, y + s * 0.14f, 0.01f, 0x7a5030);
            post(m, x + s * 0.01f, z + q * 1.15f, y, y + s * 0.14f, 0.01f, 0x7a5030);
            break;
        case RESOURCE_POTTERY:
        default:
            for (int i = 0; i < 3; i++) {
                float a = 2 * PI_F * (float) i / 3 + 0.3f;
                jar(m, x + cosf(a) * q, z + sinf(a) * q, y, s * (0.3f + 0.08f * (i & 1)), s * 0.16f,
                    color_vary(0xb46e44, seed + i, 0.07f));
            }
            break;
    }
}

// ---------------------------------------------------------------------------------------------
// Farms

static vec3 fp(int along_x, float u, float y, float w)
{
    return along_x ? v3(u, y, w) : v3(w, y, u);
}

/** Quad with a colour per corner, turned to face away from `inside` */
static void quad_grad(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, vec3 inside, color_t ca, color_t cb, color_t cc,
    color_t cd)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    vec3 center = v3_scale(v3_add(v3_add(a, b), v3_add(c, d)), 0.25f);
    if (v3_dot(n, v3_sub(center, inside)) < 0) {
        mesh_tri3(m, a, c, b, ca, cc, cb);
        mesh_tri3(m, a, d, c, ca, cd, cc);
    } else {
        mesh_tri3(m, a, b, c, ca, cb, cc);
        mesh_tri3(m, a, c, d, ca, cc, cd);
    }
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

static void pig(mesh *m, float x, float z, int along_z, int dir, float s, color_t c)
{
    float dx = along_z ? 0 : (float) dir, dz = along_z ? (float) dir : 0;
    float rx = along_z ? 0.05f * s : 0.085f * s, rz = along_z ? 0.085f * s : 0.05f * s;
    mesh_blob(m, x, 0.07f * s, z, rx, 0.05f * s, rz, c);
    vec3 neck = v3(x + dx * 0.065f * s, 0.075f * s, z + dz * 0.065f * s);
    vec3 snout = v3(x + dx * 0.125f * s, 0.06f * s, z + dz * 0.125f * s);
    tube(m, neck, snout, 0.035f * s, 0.022f * s, 5, c, 0, color_scale(c, 0.8f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 2; i++) {
        float a = i ? 0.05f * s : -0.05f * s;
        mesh_box_c(m, x + (along_z ? 0 : a), z + (along_z ? a : 0), (along_z ? 0.03f : 0.008f) * s,
            (along_z ? 0.008f : 0.03f) * s, 0, 0.04f * s, color_scale(c, 0.85f), c);
    }
    // ears
    for (int e = -1; e <= 1; e += 2) {
        vec3 base = v3(x + dx * 0.08f * s + dz * e * 0.02f * s, 0.1f * s, z + dz * 0.08f * s + dx * e * 0.02f * s);
        vec3 tip = v3(base.x + dx * 0.02f * s + dz * e * 0.015f * s, 0.12f * s, base.z + dz * 0.02f * s + dx * e * 0.015f * s);
        vec3 side = v3(dz * 0.012f * s, 0, dx * 0.012f * s);
        mesh_tri_out(m, v3_sub(base, side), v3_add(base, side), tip, v3(x, 0, z), color_scale(c, 0.9f));
    }
    mesh_set_detail(m, old);
}

// The farm as in the game's pictures: a cream two-storey farmhouse with a lean-to porch and a sandy
// yard on the north-west 2x2, and five crop tiles south and east of it, each with its own growth
// stage (0 to 4) like the crop pictures.

#define FARM_SOIL 0x5e4430
#define FARM_TIMBER 0x4c4034

static float stalk_height(int stage)
{
    static const float H[5] = { 0, 0.1f, 0.24f, 0.42f, 0.52f };
    return H[stage];
}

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

static void wheat_tile(mesh *m, float x0, float z0, float x1, float z1, int stage, unsigned int seed)
{
    if (stage == 0) {
        ploughed(m, x0, z0, x1, z1, seed);
        return;
    }
    mesh_flat(m, x0, z0, x1, z1, 0.01f, color_mix(0x3e5a26, 0x4a4a26, stage / 4.0f));
    float g = stage / 4.0f, h = stalk_height(stage);
    const int rows = 8;
    float pitch = (x1 - x0) / rows;
    color_t foot = 0x2e6a2a;
    color_t stalk = stage < 3 ? 0x4e9a3a : color_mix(0x8a9a3a, 0xb89a3a, (stage - 3.0f));
    color_t top = stage < 3 ? 0x62aa44 : color_mix(0xa8a446, 0xd0b04e, (stage - 3.0f));
    color_t head = color_mix(0x9cb850, 0xe0c060, g);
    float bw = pitch * 0.3f, tw = pitch * 0.46f;
    const int clumps = 8;
    for (int r = 0; r < rows; r++) {
        float w = x0 + pitch * (r + 0.5f) + (rnd(seed, r + 50) - 0.5f) * pitch * 0.2f;
        // clumps of stalks along the row, each its own height, with ears or blades on top
        for (int k = 0; k < clumps; k++) {
            float ua = z0 + 0.02f + (z1 - z0 - 0.04f) * k / clumps, ub = z0 + 0.02f + (z1 - z0 - 0.04f) * (k + 1) / clumps;
            unsigned int cs = seed + (unsigned int) (r * 17 + k);
            float y1 = 0.01f + h * (0.82f + 0.3f * rnd(cs, 1));
            color_t st = color_vary(stalk, cs, 0.07f);
            vec3 in = fp(0, (ua + ub) / 2, y1 * 0.5f, w);
            for (int side = 0; side < 2; side++) {
                float sb = side ? bw : -bw, st_w = side ? tw : -tw;
                quad_grad(m, fp(0, ua, 0.01f, w + sb), fp(0, ub, 0.01f, w + sb), fp(0, ub, y1, w + st_w),
                    fp(0, ua, y1, w + st_w), in, foot, foot, st, st);
            }
            mesh_quad_out(m, fp(0, ua, y1, w - tw), fp(0, ub, y1, w - tw), fp(0, ub, y1, w + tw), fp(0, ua, y1, w + tw),
                in, color_vary(top, cs + 9, 0.06f));
            for (int e = 0; e < 2; e++) {
                float u = e ? ub : ua;
                quad_grad(m, fp(0, u, 0.01f, w - bw), fp(0, u, 0.01f, w + bw), fp(0, u, y1, w + tw), fp(0, u, y1, w - tw),
                    in, foot, foot, color_scale(st, 0.85f), color_scale(st, 0.85f));
            }
            int old = mesh_set_detail(m, 1);
            float um = (ua + ub) / 2;
            float yt = y1 + (0.04f + 0.04f * rnd(cs, 2)) * (0.4f + g);
            for (int side = 0; side < 2; side++) {
                float sw = side ? tw : -tw;
                mesh_tri_out(m, fp(0, ua, y1 - 0.03f, w + sw), fp(0, ub, y1 - 0.03f, w + sw),
                    fp(0, um, yt, w + sw * 0.6f), fp(0, um, y1 - 0.03f, w), side ? head : color_scale(head, 0.85f));
            }
            mesh_set_detail(m, old);
        }
    }
}

/** Squash plant: a mound of big leaves with yellow fruit lying around it as it ripens */
static void squash_plant(mesh *m, float x, float z, int stage, unsigned int seed)
{
    static const float R[5] = { 0, 0.07f, 0.12f, 0.17f, 0.19f };
    float r = R[stage];
    color_t leaf = color_vary(stage < 2 ? 0x6ab83e : 0x3e7a2a, seed, 0.06f);
    mesh_blob(m, x, 0.01f + r * 0.35f, z, r, r * 0.8f, r, leaf);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float a = 2 * PI_F * ((float) i + rnd(seed, i)) / 4;
        mesh_blob(m, x + cosf(a) * r * 0.85f, 0.01f + r * 0.3f, z + sinf(a) * r * 0.85f, r * 0.5f, r * 0.42f, r * 0.5f,
            color_vary(stage < 2 ? 0x7cc848 : 0x4a8a30, seed + i + 3, 0.07f));
    }
    if (stage >= 2) {
        // curling vine stems on stakes
        for (int i = 0; i < 2; i++) {
            float a = PI_F * (0.25f + i) + rnd(seed, 9 + i);
            vec3 f = v3(x + cosf(a) * r * 0.9f, 0.01f, z + sinf(a) * r * 0.9f);
            vec3 t = v3(x + cosf(a) * r * 0.6f, r * 1.7f, z + sinf(a) * r * 0.6f);
            beam(m, f, t, 0.008f, 0.008f, 0x8ab040);
            gem(m, t.x, t.y, t.z, 0.035f, 0.02f, 0x5a9a36);
        }
    }
    mesh_set_detail(m, old);
    if (stage >= 3) {
        int n = stage == 3 ? 2 : 4;
        float fs = stage == 3 ? 0.04f : 0.075f;
        for (int i = 0; i < n; i++) {
            float a = 2 * PI_F * ((float) i + 0.5f + 0.5f * rnd(seed, 15 + i)) / n;
            float fx = x + cosf(a) * r * 0.95f, fz = z + sinf(a) * r * 0.95f;
            int along_x = (hash(seed + i) >> 3) & 1;
            mesh_blob(m, fx, 0.01f + fs * 0.6f, fz, along_x ? fs * 1.5f : fs, fs * 0.75f, along_x ? fs : fs * 1.5f,
                color_vary(0xe8d23c, seed + i + 20, 0.05f));
        }
    }
}

static void vegetable_tile(mesh *m, float x0, float z0, float x1, float z1, int stage, unsigned int seed)
{
    if (stage == 0) {
        ploughed(m, x0, z0, x1, z1, seed);
        return;
    }
    mesh_flat(m, x0, z0, x1, z1, 0.01f, color_vary(0x34521e, seed, 0.04f));
    for (int i = 0; i < 4; i++) {
        float x = x0 + (x1 - x0) * (0.27f + 0.46f * (i & 1)) + (rnd(seed, i) - 0.5f) * 0.06f;
        float z = z0 + (z1 - z0) * (0.27f + 0.46f * (i >> 1)) + (rnd(seed, i + 4) - 0.5f) * 0.06f;
        squash_plant(m, x, z, stage, seed + (unsigned int) i * 17);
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
 * Fruit or olive tree as the game draws it: bare at stage 0, then leafing out until the crown reaches almost to
 * the ground. The fruit tree has a short gnarled grey trunk that forks low, green fruit at stage 3 and red fruit at
 * stage 4; the olive tree a straight brown trunk with looser leaves, light green olives at stage 4.
 */
static void orchard_tree(mesh *m, float x, float z, int stage, int olive, unsigned int seed)
{
    static const float WIDE[2][5] = { { 0.3f, 0.35f, 0.43f, 0.43f, 0.43f }, { 0.3f, 0.34f, 0.35f, 0.43f, 0.43f } };
    static const float TOP[2][5] = { { 0.8f, 1.16f, 1.26f, 1.26f, 1.26f }, { 0.95f, 1.1f, 1.14f, 1.26f, 1.26f } };
    static const int LEAVES[2][5] = { { 0, 420, 620, 600, 600 }, { 0, 320, 440, 480, 480 } };
    color_t bark = PATTERN_COLOR(PATTERN_WOOD, color_vary(olive ? 0x6a4c40 : 0x9c9282, seed, 0.05f));
    const float rx = WIDE[olive][stage], top = TOP[olive][stage], foot = olive ? 0.24f : 0.14f;
    vec3 c = v3(x, (top + foot) / 2, z);
    const float ry = (top - foot) / 2;
    // trunk with roots, and three or four limbs that fork again
    float turn = 2 * PI_F * rnd(seed, 1), fork_y = olive ? 0.3f : 0.19f;
    vec3 fork = v3(x + 0.03f * cosf(turn), fork_y, z + 0.03f * sinf(turn));
    crooked_limb(m, v3(x, 0, z), fork, olive ? 0.045f : 0.065f, olive ? 0.036f : 0.045f, 2, bark, seed + 2);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4 && !olive; i++) {
        float a = turn + PI_F / 2 * i + 0.4f * rnd(seed + 3, i);
        tube(m, v3(x + 0.035f * cosf(a), 0.06f, z + 0.035f * sinf(a)), v3(x + 0.12f * cosf(a), -0.005f, z + 0.12f * sinf(a)), 0.026f, 0.01f, 4, bark, 0, 0);
    }
    mesh_set_detail(m, old);
    const int limbs = olive ? 4 : 3;
    for (int i = 0; i < limbs; i++) {
        float a = turn + 2 * PI_F * (i + 0.35f * rnd(seed + 4, i)) / limbs, out = rx * (0.4f + 0.12f * rnd(seed + 5, i));
        vec3 from = olive && i & 1 ? v3(x, 0.22f, z) : fork;
        vec3 knee = v3(x + out * cosf(a), fork_y + (olive ? 0.32f : 0.24f) + 0.08f * rnd(seed + 6, i), z + out * sinf(a));
        crooked_limb(m, from, knee, olive ? 0.026f : 0.034f, 0.02f, 3, bark, seed + 10 + (unsigned int) i);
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
    color_t leaf = olive ? (stage == 1 ? 0x4f9a44 : 0x3a7a34) : (stage == 1 ? 0x3c8a30 : 0x2f7a2a);
    if (stage > 1 || !olive) {
        const float in = olive ? 0.66f : 0.8f;
        color_t inside = PATTERN_COLOR(PATTERN_FOLIAGE, color_scale(leaf, 0.6f));
        mesh_blob(m, x, c.y, z, rx * in * 0.8f, ry * in, rx * in * 0.8f, color_scale(inside, 0.85f));
        for (int i = 0; i < 13; i++) {
            // clumps all round, so that the outline is uneven
            float up = 0.8f - 1.5f * (i + 0.5f) / 13, a = 2.39996f * i + turn, across = sqrtf(1 - up * up), w = 0.36f + 0.12f * rnd(seed + 30, i);
            float r = in * (0.92f - 0.75f * w);
            mesh_blob(m, x + rx * r * across * cosf(a), c.y + ry * r * up, z + rx * r * across * sinf(a), rx * w, rx * w * 0.95f, rx * w,
                color_vary(color_scale(inside, 0.85f + 0.25f * up), seed + (unsigned int) i, 0.08f));
        }
    }
    mesh_set_detail(m, 1);
    crown_leaves(m, c, rx, ry, LEAVES[olive][stage], olive ? 0.034f : 0.041f, leaf, seed + 31);
    if (stage > (olive ? 3 : 2)) {
        const int count = olive ? 46 : (stage == 3 ? 26 : 34);
        for (int i = 0; i < count; i++) {
            float up = 0.85f - 1.6f * (i + 0.5f) / count, a = 2.39996f * i + 0.5f * rnd(seed + 40, i), across = sqrtf(1 - up * up);
            float s = olive ? 0.014f : (stage == 3 ? 0.02f : 0.03f);
            color_t f = olive ? 0x9ad24a : (stage == 3 ? 0x8ab82c : 0xd81e18);
            mesh_blob(m, x + rx * 0.93f * across * cosf(a), c.y + ry * 0.93f * up, z + rx * 0.93f * across * sinf(a), s, s * 1.05f, s, color_vary(f, seed + (unsigned int) i, 0.1f));
        }
    }
    mesh_set_detail(m, old);
}

static void orchard_tile(mesh *m, float x0, float z0, float x1, float z1, int stage, int olive, unsigned int seed)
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
    if (stage == 4 && !olive) {
        gem(m, x + 0.27f, 0.028f, z + 0.12f, 0.024f, 0.024f, 0xc8241c);
        gem(m, x - 0.1f, 0.028f, z + 0.29f, 0.024f, 0.024f, 0xd0301e);
    }
    mesh_set_detail(m, old);
    orchard_tree(m, x, z, stage, olive, seed);
}

/** Vine pergola: four stout posts with beams and cross-pieces on top; the vines climb as they grow */
static void vines_tile(mesh *m, float x0, float z0, float x1, float z1, int stage, unsigned int seed)
{
    mesh_flat(m, x0, z0, x1, z1, 0.008f, color_vary(0xc4a862, seed, 0.04f));
    const float top = 0.6f, pw = 0.05f;
    float px[2] = { x0 + 0.24f, x1 - 0.24f }, pz[2] = { z0 + 0.24f, z1 - 0.24f };
    color_t wood = color_vary(FARM_TIMBER, seed, 0.05f);
    for (int i = 0; i < 4; i++) {
        mesh_box_c(m, px[i & 1], pz[i >> 1], pw, pw, 0, top, wood, wood);
    }
    // beams along x over the posts, cross-pieces along z on them
    for (int j = 0; j < 2; j++) {
        mesh_box(m, x0 + 0.08f, top, pz[j] - 0.045f, x1 - 0.08f, top + 0.08f, pz[j] + 0.045f, color_scale(wood, 0.92f), wood);
    }
    for (int i = 0; i < 3; i++) {
        float x = x0 + 0.16f + (x1 - x0 - 0.32f) * i / 2;
        mesh_box(m, x - 0.035f, top + 0.08f, z0 + 0.1f, x + 0.035f, top + 0.13f, z1 - 0.1f, color_scale(wood, 0.92f), wood);
    }
    if (stage == 0) {
        // an empty pergola: a few tendrils at the foot of the posts
        return;
    }
    color_t leaf = stage < 3 ? 0x4e9a36 : 0x2e7a2a;
    int old = mesh_set_detail(m, 1);
    // leaves climbing the posts
    for (int i = 0; i < 4; i++) {
        if (stage == 1 && i != 0) {
            continue;
        }
        float climb = stage == 1 ? 0.35f : top;
        for (int k = 0; k < 4; k++) {
            float y = 0.08f + (climb - 0.08f) * k / 3;
            float a = rnd(seed, i * 8 + k) * 2 * PI_F;
            gem(m, px[i & 1] + cosf(a) * pw * 1.6f, y, pz[i >> 1] + sinf(a) * pw * 1.6f, 0.06f, 0.05f,
                color_vary(leaf, seed + (unsigned int) (i * 8 + k), 0.08f));
        }
    }
    mesh_set_detail(m, old);
    if (stage >= 3) {
        // the canopy over the beams, hanging down the sides
        int n = stage == 3 ? 3 : 6;
        for (int i = 0; i < n; i++) {
            float x = x0 + 0.2f + (x1 - x0 - 0.4f) * (float) (i % 3) / 2;
            float z = pz[i / 3 % 2];
            mesh_blob(m, x, top + 0.06f, z, 0.17f, 0.1f, 0.15f, color_vary(leaf, seed + 30 + i, 0.07f));
        }
        if (stage == 4) {
            old = mesh_set_detail(m, 1);
            for (int i = 0; i < 16; i++) {
                float x = x0 + 0.12f + (x1 - x0 - 0.24f) * rnd(seed, 40 + i);
                float z = pz[i & 1] + ((i >> 1) & 1 ? 0.15f : -0.15f);
                mesh_cone(m, x, z, 0.045f, top, top - 0.18f, 5, color_vary(0x5a2a78, seed + i, 0.08f));
            }
            mesh_set_detail(m, old);
        }
    }
}

/** Stout pen fence: posts with three rails */
static void pen_fence(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c)
{
    float len = fabsf(x1 - x0) + fabsf(z1 - z0);
    int n = (int) (len / 0.24f) + 1;
    color_t dark = color_scale(c, 0.8f);
    for (int i = 0; i <= n; i++) {
        float t = (float) i / n;
        post(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, 0, h + 0.03f, 0.014f, dark);
    }
    float hx = fabsf(x1 - x0) > fabsf(z1 - z0) ? 0 : 0.008f, hz = hx > 0 ? 0 : 0.008f;
    for (int r = 0; r < 3; r++) {
        float y = h * (0.3f + 0.35f * r);
        mesh_box(m, fminf(x0, x1) - hx, y - 0.012f, fminf(z0, z1) - hz, fmaxf(x0, x1) + hx, y + 0.012f,
            fmaxf(z0, z1) + hz, c, c);
    }
}

static void pig_tile(mesh *m, float x0, float z0, float x1, float z1, int stage, int index, unsigned int seed)
{
    mesh_flat(m, x0, z0, x1, z1, 0.008f, color_vary(0x4a4a2a, seed, 0.05f));
    disc(m, (x0 + x1) / 2 + (rnd(seed, 1) - 0.5f) * 0.3f, (z0 + z1) / 2 + (rnd(seed, 2) - 0.5f) * 0.3f, 0.18f, 0.12f,
        0.011f, 7, 0x3e3020);
    color_t wood = color_vary(0x7a5034, seed + 3, 0.05f);
    pen_fence(m, x0 + 0.02f, z1 - 0.02f, x1 - 0.02f, z1 - 0.02f, 0.2f, wood);
    pen_fence(m, x1 - 0.02f, z0 + 0.02f, x1 - 0.02f, z1 - 0.02f, 0.2f, wood);
    pen_fence(m, x0 + 0.02f, z0 + 0.02f, x1 - 0.02f, z0 + 0.02f, 0.2f, wood);
    pen_fence(m, x0 + 0.02f, z0 + 0.02f, x0 + 0.02f, z1 - 0.02f, 0.2f, wood);
    // water trough along the back and a barrel in the corner
    mesh_box(m, x0 + 0.2f, 0, z0 + 0.06f, x1 - 0.22f, 0.07f, z0 + 0.14f, WOOD_DARK, WOOD_DARK);
    int old = mesh_set_detail(m, 1);
    mesh_flat(m, x0 + 0.215f, z0 + 0.075f, x1 - 0.235f, z0 + 0.125f, 0.072f, WATER);
    mesh_set_detail(m, old);
    barrel(m, x1 - 0.12f, z0 + 0.12f, 0, 0.06f, 0.14f, 0x6a4628);
    // pigs grow in number and size: at the end a big grey sow, a white pig and a piglet
    static const float SIZE[3] = { 2.7f, 2.0f, 1.2f };
    static const color_t COLOR[3] = { 0x9a9690, 0xe6e2dc, 0xece6e0 };
    static const float PX[3] = { 0.35f, 0.62f, 0.5f }, PZ[3] = { 0.4f, 0.55f, 0.8f };
    static const int SHOWN[5] = { 0, 1, 2, 2, 3 };
    for (int i = 0; i < SHOWN[stage]; i++) {
        int kind = stage == 1 || (stage == 2 && i == 0) ? 1 : i;
        float s = stage <= 2 ? SIZE[kind] * 0.75f : SIZE[kind];
        pig(m, x0 + PX[i] * (x1 - x0), z0 + PZ[i] * (z1 - z0), 0, ((index + i) & 1) ? 1 : -1, s,
            color_vary(COLOR[kind], seed + (unsigned int) i, 0.03f));
    }
}

/** Dry stone wall along z from z0 to z1, with rough stones on top */
static void dry_stone_wall(mesh *m, float x, float z0, float z1, float h, unsigned int seed)
{
    color_t stone = color_vary(0x7c776c, seed, 0.04f);
    mesh_box(m, x - 0.045f, 0, z0, x + 0.045f, h, z1, PATTERN_COLOR(PATTERN_ROCK, stone), PATTERN_COLOR(PATTERN_ROCK, stone));
    int old = mesh_set_detail(m, 1), count = (int) ((z1 - z0) / 0.075f);
    for (int i = 0; i < count; i++) {
        float z = z0 + (z1 - z0) * (i + 0.5f) / count;
        lump(m, x, h - 0.012f, z, 0.05f, 0.03f + 0.018f * rnd(seed + 1, i), 0.043f, color_vary(stone, seed + (unsigned int) i, 0.1f), seed + (unsigned int) i);
        for (int side = 0; side < 2; side++) {
            for (int k = 0; k < 3; k++) {
                // the joints between the stones
                float s = (side ? -1 : 1) * (z - (z0 + z1) / 2) + 0.03f * (rnd(seed + 2, i * 6 + side * 3 + k) - 0.5f), y = h * (0.12f + 0.29f * k);
                wquad(m, x + (side ? 0.045f : -0.045f), (z0 + z1) / 2, side ? FACE_EAST : FACE_WEST, s - 0.026f, s + 0.026f, y, y + h * 0.2f, 0.003f,
                    PATTERN_COLOR(PATTERN_ROCK, color_vary(stone, seed + (unsigned int) (i * 6 + side * 3 + k), 0.16f)));
            }
        }
    }
    mesh_set_detail(m, old);
}

/**
 * Farmhouse as the game draws it: a cream house of two storeys under a hipped roof, its plaster stained and off the
 * stones in places; a long tiled porch on white posts, a sandy yard with a great round vat, a cart and a cypress by the arched
 * door, a dry stone wall on the east side. The buildings stand a little turned on their plot.
 */
static void farmhouse(mesh *m, unsigned int seed)
{
    color_t wall = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xf4e7c0, seed, 0.02f));
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xc0613e, seed + 1, 0.04f));
    color_t sand = PATTERN_COLOR(PATTERN_SAND, color_vary(0xeac586, seed + 2, 0.03f));
    color_t post_c = PATTERN_COLOR(PATTERN_PLASTER, 0xe6e2d2), wood = PATTERN_COLOR(PATTERN_WOOD, 0x7a4a2a);
    // the yard, warm sand in patches, with a fringe of grass at the edge of the plot
    mesh_flat(m, 0.005f, 0.005f, 1.995f, 1.995f, 0.006f, PATTERN_COLOR(PATTERN_GRASS, 0x7a8a3a));
    mesh_flat(m, 0.06f, 0.1f, 1.88f, 1.95f, 0.008f, sand);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 26; i++) {
        static const color_t EARTH[4] = { 0xe2a468, 0xf2da90, 0xdc9458, 0xeed0a0 };
        float r = 0.05f + 0.11f * rnd(seed + 3, i);
        disc(m, 0.66f + 1.05f * rnd(seed + 4, i), 1.1f + 0.68f * rnd(seed + 5, i), r, r * (0.5f + 0.4f * rnd(seed + 6, i)), 0.0085f + 0.0002f * i, 8,
            PATTERN_COLOR(PATTERN_SAND, EARTH[i & 3]));
    }
    mesh_set_detail(m, old);

    int first = m->count;
    const float x0 = 0.375f, x1 = 1.805f, z0 = 0.215f, z1 = 0.905f, eave = 0.72f, xm = (x0 + x1) / 2, zm = (z0 + z1) / 2;
    walls(m, x0, z0, x1, z1, 0, eave, wall);
    shape_roof(m, x0, z0, x1, z1, eave, 0.29f, SHAPE_ROOF_HIP, 0.05f, roof, wall);
    window(m, xm - 0.45f, z1, 0.45f, 0.085f, 0.13f, FACE_SOUTH, 0);
    window(m, xm + 0.065f, z1, 0.45f, 0.085f, 0.13f, FACE_SOUTH, 0);
    window(m, xm - 0.05f, z1, 0.18f, 0.085f, 0.13f, FACE_SOUTH, 0);
    window(m, x1, zm, 0.44f, 0.08f, 0.12f, FACE_EAST, 0x6a4a2c);
    window(m, xm - 0.4f, z0, 0.45f, 0.08f, 0.12f, FACE_NORTH, 0);
    window(m, xm + 0.1f, z0, 0.45f, 0.08f, 0.12f, FACE_NORTH, 0);
    window(m, xm - 0.15f, z0, 0.18f, 0.08f, 0.12f, FACE_NORTH, 0);
    window(m, x0, zm - 0.1f, 0.47f, 0.08f, 0.11f, FACE_WEST, 0);
    entry(m, xm + 0.42f, z0, 0.15f, 0.29f, FACE_NORTH, 0, 0x6a4a2c);
    entry(m, xm + 0.45f, z1, 0.18f, 0.31f, FACE_SOUTH, 1, 0x6e7c6a);
    old = mesh_set_detail(m, 1);
    // boards of the door, and its arched hood of tiles
    for (int i = -1; i <= 1; i++) {
        wquad(m, xm + 0.45f, z1, FACE_SOUTH, i * 0.05f - 0.004f, i * 0.05f + 0.004f, 0.01f, 0.27f, 0.012f, 0x3a4438);
    }
    for (int i = 0; i < 8; i++) {
        float a0 = PI_F * (0.08f + 0.84f * i / 8), a1 = PI_F * (0.08f + 0.84f * (i + 1) / 8), dx = xm + 0.45f;
        vec3 p = v3(dx + 0.125f * cosf(a0), 0.25f + 0.115f * sinf(a0), z1), q = v3(dx + 0.125f * cosf(a1), 0.25f + 0.115f * sinf(a1), z1);
        vec3 r = v3(dx + 0.14f * cosf(a1), 0.235f + 0.11f * sinf(a1), z1 + 0.07f), s = v3(dx + 0.14f * cosf(a0), 0.235f + 0.11f * sinf(a0), z1 + 0.07f);
        vec3 in = v3(dx, 0.1f, z1 + 0.03f);
        mesh_quad_out(m, p, q, r, s, in, roof);
        mesh_quad_out(m, p, q, r, s, v3(2 * p.x - in.x, 0.8f, in.z), color_scale(0xc0613e, 0.6f));
    }
    // window sills of old wood, stains and bare stones on the plaster, stones at the corners
    wbox(m, xm - 0.45f, z1, FACE_SOUTH, -0.07f, 0.07f, 0.42f, 0.445f, 0, 0.04f, wood, wood);
    wbox(m, xm + 0.065f, z1, FACE_SOUTH, -0.07f, 0.07f, 0.42f, 0.445f, 0, 0.04f, wood, wood);
    for (int i = 0; i < 44; i++) {
        static const color_t STAIN[4] = { 0xecd27c, 0xe2c79a, 0xd8b884, 0xf0dca0 };
        int side = i < 26 ? FACE_SOUTH : (i < 36 ? FACE_NORTH : (i & 1 ? FACE_EAST : FACE_WEST));
        int along = side == FACE_SOUTH || side == FACE_NORTH;
        float s = (along ? 1.3f : 0.58f) * (rnd(seed + 7, i) - 0.5f), y = 0.03f + 0.56f * powf(rnd(seed + 8, i), 1.6f), w = 0.02f + 0.03f * rnd(seed + 9, i);
        wquad(m, along ? xm : (side == FACE_EAST ? x1 : x0), along ? (side == FACE_SOUTH ? z1 : z0) : zm, side, s - w, s + w, y, y + 0.025f + 0.03f * rnd(seed + 10, i), 0.0025f,
            PATTERN_COLOR(PATTERN_ROCK, STAIN[i & 3]));
    }
    for (int i = 0; i < 9; i++) {
        float y = 0.01f + 0.073f * i, w = i & 1 ? 0.035f : 0.06f;
        color_t q = PATTERN_COLOR(PATTERN_ROCK, color_vary(0xdccfae, seed + (unsigned int) i, 0.08f));
        wquad(m, xm, z1, FACE_SOUTH, -(x1 - xm) + 0.002f, -(x1 - xm) + w, y, y + 0.06f, 0.004f, q);
        wquad(m, xm, z1, FACE_SOUTH, x1 - xm - w, x1 - xm - 0.002f, y, y + 0.06f, 0.004f, q);
        wquad(m, x1, zm, FACE_EAST, z1 - zm - (0.095f - w), z1 - zm - 0.002f, y, y + 0.06f, 0.004f, q);
        wquad(m, x1, zm, FACE_EAST, -(z1 - zm) + 0.002f, -(z1 - zm) + (0.095f - w), y, y + 0.06f, 0.004f, q);
    }
    mesh_set_detail(m, old);

    // the porch: back wall and south end closed, tools on the wall; white posts towards the yard
    const float px0 = 0.1f, px1 = 0.5f, pz0 = 0.62f, pz1 = 1.79f, low = 0.33f, high = 0.43f;
    color_t grey = PATTERN_COLOR(PATTERN_PLASTER, 0xe4e4da);
    walls(m, px0, pz0, px0 + 0.05f, pz1, 0, high - 0.02f, grey);
    walls(m, px0, pz1 - 0.05f, px1 - 0.13f, pz1, 0, low + 0.03f, grey);
    mesh_quad_out(m, v3(px0, low + 0.03f, pz1), v3(px1 - 0.13f, low + 0.03f, pz1), v3(px1 - 0.13f, low + 0.035f, pz1), v3(px0, high - 0.01f, pz1), v3(px0 + 0.1f, 0.3f, pz1 - 1), grey);
    mesh_box(m, px0 + 0.05f, 0, pz0, px1 - 0.02f, 0.02f, pz1 - 0.05f, 0x8a7458, PATTERN_COLOR(PATTERN_PAVING, 0xa08a68));
    lean_to(m, px0 - 0.04f, pz0, px1 + 0.03f, pz1 + 0.03f, high, low, FACE_EAST, roof, wood, 0);
    for (int i = 0; i < 5; i++) {
        float z = pz1 - 0.05f - 0.205f * i;
        mesh_box_c(m, px1 - 0.02f, z, 0.024f, 0.024f, 0, low + 0.01f, color_scale(post_c, 0.9f), post_c);
    }
    beam(m, v3(px1 - 0.02f, low - 0.012f, pz0), v3(px1 - 0.02f, low - 0.012f, pz1), 0.03f, 0.03f, wood);
    window(m, px0, 1.25f, 0.18f, 0.07f, 0.09f, FACE_WEST, 0);
    old = mesh_set_detail(m, 1);
    beam(m, v3(px0 + 0.07f, 0.04f, pz1 + 0.012f), v3(px0 + 0.1f, 0.3f, pz1 + 0.012f), 0.014f, 0.014f, wood);
    beam(m, v3(px0 + 0.19f, 0.03f, pz1 + 0.012f), v3(px0 + 0.15f, 0.31f, pz1 + 0.012f), 0.014f, 0.014f, wood);
    mesh_box(m, px0 + 0.12f, 0.29f, pz1 + 0.004f, px0 + 0.2f, 0.315f, pz1 + 0.024f, 0x5a5650, 0x5a5650);
    sack(m, px0 + 0.2f, pz1 - 0.3f, 0.02f, 0.07f, 0xd8c49a);
    sack(m, px0 + 0.19f, pz1 - 0.45f, 0.02f, 0.06f, 0xc8b48a);
    basket(m, px1 - 0.09f, pz1 - 0.16f, 0.02f, 0.06f, 0.07f, 0xd87a30);
    amphora_small(m, px0 + 0.13f, pz1 - 0.65f, 0.02f, 0.18f, 0xb06a44);
    amphora_small(m, px0 + 0.22f, pz1 - 0.7f, 0.02f, 0.18f, 0xa86040);
    mesh_set_detail(m, old);
    mesh_rotate(m, first, 0.19f, xm, zm);

    // the vat by the corner of the house: round, of dark red clay, with a lid
    float vr[] = { 0.09f, 0.135f, 0.15f, 0.14f, 0.105f, 0.115f, 0.115f, 0.09f, 0 };
    float vh[] = { 0, 0.05f, 0.13f, 0.21f, 0.255f, 0.265f, 0.285f, 0.285f, 0.26f };
    shape_lathe(m, 0.93f, 0.008f, 1.17f, vr, vh, 9, 14, color_vary(0x96502c, seed + 11, 0.04f), 1);
    float gr[] = { 0.152f, 0.156f, 0.151f }, gh[] = { 0, 0.012f, 0.024f };
    shape_lathe(m, 0.93f, 0.12f, 1.17f, gr, gh, 3, 14, 0x74381e, 0);
    // the cart: a red-brown box on two wheels, its shafts on the ground
    first = m->count;
    const float cx = 1.42f, cz = 1.29f;
    color_t box = PATTERN_COLOR(PATTERN_WOOD, 0xa65424);
    mesh_box(m, cx - 0.17f, 0.1f, cz - 0.1f, cx + 0.17f, 0.12f, cz + 0.1f, box, box);
    mesh_box(m, cx - 0.17f, 0.12f, cz - 0.1f, cx + 0.17f, 0.23f, cz - 0.08f, box, box);
    mesh_box(m, cx - 0.17f, 0.12f, cz + 0.08f, cx + 0.17f, 0.23f, cz + 0.1f, box, box);
    mesh_box(m, cx + 0.15f, 0.12f, cz - 0.08f, cx + 0.17f, 0.23f, cz + 0.08f, box, box);
    mesh_box(m, cx - 0.17f, 0.12f, cz - 0.08f, cx - 0.15f, 0.2f, cz + 0.08f, box, box);
    for (int side = -1; side <= 1; side += 2) {
        wheel(m, v3(cx + 0.02f, 0.085f, cz + 0.125f * side), 1, 0.085f, 0.02f, 0x6e6238);
        beam(m, v3(cx - 0.15f, 0.11f, cz + 0.07f * side), v3(cx - 0.5f, 0.02f, cz + 0.07f * side), 0.018f, 0.018f, 0x5a3c22);
    }
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 12; i++) {
        float lx = cx - 0.12f + 0.08f * (i % 4), lz = cz - 0.055f + 0.055f * (i / 4);
        gem(m, lx, 0.17f + 0.02f * rnd(seed + 12, i), lz, 0.045f, 0.04f, color_vary(0xc88a3a, seed + (unsigned int) i, 0.12f));
    }
    mesh_set_detail(m, old);
    mesh_rotate(m, first, 0.14f, cx, cz);
    // a cypress and a dead sapling by the door
    float cr[] = { 0.03f, 0.058f, 0.062f, 0.05f, 0.028f, 0 }, ch[] = { 0.03f, 0.08f, 0.17f, 0.29f, 0.39f, 0.47f };
    post(m, 1.41f, 0.97f, 0, 0.06f, 0.012f, WOOD_DARK);
    shape_lathe(m, 1.41f, 0, 0.97f, cr, ch, 6, 8, PATTERN_COLOR(PATTERN_FOLIAGE, color_vary(0x2f6a2a, seed + 6, 0.05f)), 1);
    beam(m, v3(1.5f, 0, 0.95f), v3(1.49f, 0.38f, 0.94f), 0.012f, 0.012f, 0x6a5a44);
    beam(m, v3(1.495f, 0.2f, 0.945f), v3(1.53f, 0.32f, 0.96f), 0.008f, 0.008f, 0x6a5a44);
    // the wall on the east side ends in a white pillar
    dry_stone_wall(m, 1.94f, 0.06f, 1.05f, 0.2f, seed + 13);
    mesh_box_c(m, 1.94f, 1.09f, 0.055f, 0.05f, 0, 0.22f, color_scale(post_c, 0.9f), post_c);
}

static void farm(mesh *m, const building *b)
{
    // crop tiles in the order they ripen, as the game sets them
    static const int CX[5] = { 0, 1, 2, 2, 2 }, CY[5] = { 2, 2, 2, 1, 0 };
    unsigned int seed = (unsigned int) b->id;
    farmhouse(m, seed);
    int growth = b->data.industry.progress / 10;
    for (int i = 0; i < 5; i++) {
        int stage = growth - 4 * i;
        stage = stage < 0 ? 0 : (stage > 4 ? 4 : stage);
        unsigned int ts = seed * 7u + (unsigned int) i * 131u;
        float x0 = (float) CX[i], z0 = (float) CY[i], x1 = x0 + 1, z1 = z0 + 1;
        switch (b->type) {
            case BUILDING_WHEAT_FARM:
                wheat_tile(m, x0, z0, x1, z1, stage, ts);
                break;
            case BUILDING_VEGETABLE_FARM:
                vegetable_tile(m, x0, z0, x1, z1, stage, ts);
                break;
            case BUILDING_FRUIT_FARM:
            case BUILDING_OLIVE_FARM:
                orchard_tile(m, x0, z0, x1, z1, stage, b->type == BUILDING_OLIVE_FARM, ts);
                break;
            case BUILDING_VINES_FARM:
                vines_tile(m, x0, z0, x1, z1, stage, ts);
                break;
            case BUILDING_PIG_FARM:
            default:
                pig_tile(m, x0, z0, x1, z1, stage, i, ts);
                break;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Raw materials

// The raw material buildings as the game draws them. The quarry and the clay pit are dug into the
// ground: they draw their own ground (model_has_own_ground) with the pit below it.

/** Ground of a 2x2 site with a rectangular hole x0..x1, z0..z1 */
static void ground_around(mesh *m, float x0, float z0, float x1, float z1, float y, color_t c, unsigned int seed)
{
    mesh_flat(m, 0, 0, 2, z0, y, color_vary(c, seed, 0.03f));
    mesh_flat(m, 0, z1, 2, 2, y, color_vary(c, seed + 1, 0.03f));
    mesh_flat(m, 0, z0, x0, z1, y, color_vary(c, seed + 2, 0.03f));
    mesh_flat(m, x1, z0, 2, z1, y, color_vary(c, seed + 3, 0.03f));
}

/** Pit wall from a to b (on the rim), down to `floor`, in rough vertical strips; `out` points into the pit */
static void pit_wall(mesh *m, vec3 a, vec3 b, float floor, vec3 out, color_t c, color_t streak, unsigned int seed)
{
    const int strips = 7;
    for (int i = 0; i < strips; i++) {
        vec3 p = v3_lerp(a, b, (float) i / strips), q = v3_lerp(a, b, (float) (i + 1) / strips);
        vec3 mid = v3_lerp(p, q, 0.5f);
        vec3 in = v3(mid.x - out.x, (a.y + floor) / 2, mid.z - out.z);
        color_t col = (hash(seed + (unsigned int) i) & 3) == 0 ? streak : color_vary(c, seed + (unsigned int) i, 0.08f);
        mesh_quad_out(m, v3(p.x, floor, p.z), v3(q.x, floor, q.z), v3(q.x, a.y, q.z), v3(p.x, a.y, p.z), in, col);
    }
}

/** A pit x0..x1, z0..z1 from y = 0 down to -depth, with its walls and floor */
static void pit(mesh *m, float x0, float z0, float x1, float z1, float depth, color_t wall, color_t streak,
    color_t floor, unsigned int seed)
{
    float y = 0.006f;
    pit_wall(m, v3(x0, y, z0), v3(x1, y, z0), -depth, v3(0, 0, 1), wall, streak, seed);
    pit_wall(m, v3(x0, y, z0), v3(x0, y, z1), -depth, v3(1, 0, 0), color_scale(wall, 0.92f), streak, seed + 10);
    pit_wall(m, v3(x0, y, z1), v3(x1, y, z1), -depth, v3(0, 0, -1), color_scale(wall, 0.85f), streak, seed + 20);
    pit_wall(m, v3(x1, y, z0), v3(x1, y, z1), -depth, v3(-1, 0, 0), color_scale(wall, 0.8f), streak, seed + 30);
    mesh_flat(m, x0, z0, x1, z1, -depth, floor);
}

static void ladder(mesh *m, vec3 foot, vec3 top, float half_width, color_t c)
{
    vec3 d = v3_sub(top, foot);
    vec3 side = v3_scale(v3_normalize(v3(-d.z, 0, d.x)), half_width);
    beam(m, v3_sub(foot, side), v3_sub(top, side), 0.02f, 0.02f, c);
    beam(m, v3_add(foot, side), v3_add(top, side), 0.02f, 0.02f, c);
    int old = mesh_set_detail(m, 1);
    int rungs = (int) (v3_length(d) / 0.07f);
    for (int i = 1; i < rungs; i++) {
        vec3 p = v3_lerp(foot, top, (float) i / rungs);
        beam(m, v3_sub(p, side), v3_add(p, side), 0.012f, 0.012f, color_scale(c, 0.9f));
    }
    mesh_set_detail(m, old);
}

static void marble_quarry(mesh *m, unsigned int seed)
{
    const float px0 = 0.55f, pz0 = 0.55f, px1 = 1.7f, pz1 = 1.65f, depth = 0.42f;
    ground_around(m, px0, pz0, px1, pz1, 0.006f, 0x7a9a38, seed);
    pit(m, px0, pz0, px1, pz1, depth, 0x625f58, 0xa4a096, 0x6a665e, seed + 5);
    // rough outcrops of rock along the walls
    for (int i = 0; i < 6; i++) {
        float t = (i + 0.5f) / 6;
        lump(m, px0 + (px1 - px0) * t, -depth, pz0 + 0.04f, 0.1f, 0.2f + 0.15f * rnd(seed, 80 + i), 0.06f, 0x5a5852, seed + 80 + i);
        lump(m, px0 + 0.04f, -depth, pz0 + (pz1 - pz0) * t, 0.06f, 0.18f + 0.15f * rnd(seed, 90 + i), 0.1f, 0x55534d, seed + 90 + i);
    }
    // rubble on the floor and a block half cut out of the north wall
    lump(m, 0.8f, -depth, 1.4f, 0.12f, 0.08f, 0.1f, 0x7a7870, seed + 6);
    lump(m, 1.45f, -depth, 1.35f, 0.1f, 0.06f, 0.12f, 0x6e6c66, seed + 7);
    mesh_box(m, 1.1f, -depth, pz0, 1.36f, -depth + 0.16f, pz0 + 0.14f, 0xd8d2c6, 0xe8e4dc);
    // grass and rubble patches on the rim
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 8; i++) {
        float x = 0.1f + 1.8f * rnd(seed, 40 + i), z = 0.1f + 1.8f * rnd(seed, 50 + i);
        if (x > px0 - 0.05f && x < px1 + 0.05f && z > pz0 - 0.05f && z < pz1 + 0.05f) {
            continue;
        }
        gem(m, x, 0.02f, z, 0.06f, 0.025f, (i & 1) ? 0x5e8a2e : 0xa8a494);
    }
    mesh_set_detail(m, old);
    // fence posts along the near rim
    for (int i = 0; i < 6; i++) {
        post(m, px0 + 0.1f + (px1 - px0 - 0.1f) * i / 5, pz1 + 0.04f, 0, 0.12f, 0.012f, 0xa07850);
        if (i < 5) {
            post(m, px1 + 0.04f, pz0 + 0.1f + (pz1 - pz0 - 0.2f) * i / 4, 0, 0.12f, 0.012f, 0xa07850);
        }
    }
    // a long ladder from the floor up to the north-west corner
    ladder(m, v3(1.0f, -depth, 1.0f), v3(px0 + 0.02f, 0.14f, pz0 + 0.02f), 0.05f, 0xd0a070);
    // the treadwheel crane on the north side, its jib over the pit
    {
        float cx = 1.5f, cz = 0.3f, r = 0.3f;
        vec3 axle = v3(cx, r + 0.04f, cz);
        for (int s = -1; s <= 1; s += 2) {
            float x = cx + s * 0.1f;
            beam(m, v3(x, 0, cz - 0.18f), v3(x, axle.y, cz), 0.03f, 0.03f, WOOD_DARK);
            beam(m, v3(x, 0, cz + 0.18f), v3(x, axle.y, cz), 0.03f, 0.03f, WOOD_DARK);
        }
        vec3 tip = v3(1.18f, 0.78f, 0.98f);
        beam(m, v3(cx - 0.14f, 0, pz0 - 0.04f), tip, 0.035f, 0.035f, 0x7a5434);
        beam(m, v3(cx + 0.1f, 0, pz0 - 0.04f), tip, 0.035f, 0.035f, 0x7a5434);
        old = mesh_set_detail(m, 1);
        beam(m, tip, axle, 0.008f, 0.008f, 0x8a7a5a);
        mesh_set_detail(m, old);
    }
    // cut blocks stacked in the west corner, grey rocks at the back, a block on a sledge
    static const float BX[5] = { 0.2f, 0.4f, 0.24f, 0.16f, 0.36f }, BZ[5] = { 1.5f, 1.4f, 1.74f, 1.15f, 1.85f };
    for (int i = 0; i < 5; i++) {
        float hx = 0.08f + 0.03f * rnd(seed, 60 + i), hz = 0.06f + 0.02f * rnd(seed, 65 + i);
        float h = 0.09f + 0.04f * rnd(seed, 70 + i);
        color_t c = i == 3 ? 0x9a968c : color_vary(0xe6ded0, seed + i, 0.03f);
        mesh_box_c(m, BX[i], BZ[i], hx, hz, 0, h, color_scale(c, 0.9f), c);
        if (i == 1) {
            mesh_box_c(m, BX[i] + 0.02f, BZ[i], hx * 0.8f, hz * 0.8f, h, h + 0.08f, 0xd8c8c4, 0xe8dcd8);
        }
    }
    lump(m, 0.25f, 0, 0.18f, 0.12f, 0.1f, 0.1f, 0xb4b0a6, seed + 8);
    lump(m, 0.45f, 0, 0.12f, 0.1f, 0.08f, 0.09f, 0xc4c0b6, seed + 9);
    log_z(m, 0.16f, 0.46f, 0.02f, 1.74f, 0.02f, WOOD);
    log_z(m, 0.16f, 0.46f, 0.02f, 1.9f, 0.02f, WOOD);
    mesh_box(m, 1.7f, 0.04f, 0.14f, 1.96f, 0.055f, 0.48f, WOOD_DARK, WOOD);
    mesh_box(m, 1.72f, 0.055f, 0.18f, 1.94f, 0.21f, 0.44f, 0xd8c8c4, 0xece2de);
}

static void iron_mine(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.02f, 0.02f, 1.98f, 1.98f, 0.006f, 0x6e8a36);
    mesh_flat(m, 0.2f, 0.2f, 1.85f, 1.8f, 0.008f, 0x6e604e);
    // the rocky hill, highest at the back, with a lower spur to the east
    mound(m, 0.78f, 0.72f, 0.66f, 0.6f, 0.64f, 0x6e5a4e, seed);
    mound(m, 1.12f, 0.98f, 0.52f, 0.46f, 0.46f, 0x76645a, seed + 1);
    mound(m, 0.5f, 1.2f, 0.36f, 0.4f, 0.34f, 0x6a584c, seed + 2);
    mound(m, 1.58f, 0.68f, 0.38f, 0.46f, 0.36f, 0x6e5e52, seed + 6);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 12; i++) {
        float a = 2 * PI_F * rnd(seed, 10 + i), r = 0.2f + 0.5f * rnd(seed, 20 + i);
        float x = 0.9f + cosf(a) * r, z = 0.85f + sinf(a) * r;
        lump(m, x, 0.12f, z, 0.1f, 0.1f + 0.1f * rnd(seed, 30 + i), 0.09f, (i & 1) ? 0x54483e : 0x8a7a6c, seed + 40 + i);
    }
    mesh_set_detail(m, old);
    // the stone-framed adit on the south face, timber props and a tilted lintel
    const float ex = 1.27f, ez = 1.46f;
    mesh_box(m, ex - 0.22f, 0, ez - 0.4f, ex + 0.22f, 0.42f, ez, 0x8a8680, 0x7a6a5c);
    arch_opening(m, ex, ez, FACE_SOUTH, 0.02f, 0.26f, 0.34f, 0x1c1a18);
    post(m, ex - 0.15f, ez + 0.02f, 0, 0.34f, 0.02f, 0x8a6a44);
    post(m, ex + 0.15f, ez + 0.02f, 0, 0.34f, 0.02f, 0x8a6a44);
    beam(m, v3(ex - 0.22f, 0.32f, ez + 0.04f), v3(ex + 0.02f, 0.62f, ez - 0.1f), 0.07f, 0.04f, 0xd0a868);
    mesh_box(m, ex - 0.16f, 0, ez, ex + 0.16f, 0.02f, ez + 0.12f, 0x5a564e, 0x6a665e);
    // the chute down which the ore runs
    mesh_quad_out(m, v3(ex - 0.07f, 0.15f, ez - 0.02f), v3(ex + 0.07f, 0.15f, ez - 0.02f), v3(ex + 0.07f, 0.03f, ez + 0.3f),
        v3(ex - 0.07f, 0.03f, ez + 0.3f), v3(ex, -1, ez), WOOD);
    for (int k = -1; k <= 1; k += 2) {
        beam(m, v3(ex + 0.08f * k, 0.17f, ez - 0.02f), v3(ex + 0.08f * k, 0.05f, ez + 0.3f), 0.02f, 0.05f, WOOD_DARK);
    }
    heap(m, ex, ez + 0.4f, 0.008f, 0.13f, 0.07f, 0x5a4a44);
    // a couple of pale boulders and the ore heap
    lump(m, 0.26f, 0, 0.98f, 0.1f, 0.12f, 0.1f, 0xd8d4c8, seed + 3);
    lump(m, 1.0f, 0, 1.62f, 0.1f, 0.1f, 0.09f, 0xd0ccc0, seed + 4);
    heap(m, 1.62f, 1.5f, 0.008f, 0.14f, 0.1f, 0x5a4a44);
    // bushes on and around the hill
    static const float SX[9] = { 0.84f, 0.66f, 0.74f, 1.55f, 1.75f, 1.66f, 1.4f, 0.36f, 1.82f };
    static const float SZ[9] = { 1.38f, 1.28f, 1.5f, 1.12f, 0.78f, 0.48f, 0.4f, 0.64f, 1.02f };
    static const float SY[9] = { 0.04f, 0.1f, 0.02f, 0.06f, 0.08f, 0.22f, 0.3f, 0.12f, 0.02f };
    for (int i = 0; i < 9; i++) {
        mesh_blob(m, SX[i], SY[i] + 0.05f, SZ[i], 0.11f, 0.08f, 0.1f, color_vary(0x2e6a26, seed + 50 + i, 0.08f));
    }
}

static void timber_yard(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.02f, 0.02f, 1.98f, 1.98f, 0.006f, 0x7e9a48);
    mesh_flat(m, 0.2f, 0.25f, 1.8f, 1.85f, 0.008f, color_vary(0xa4a486, seed, 0.03f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 10; i++) {
        float x = 0.25f + 1.5f * rnd(seed, 10 + i), z = 0.3f + 1.5f * rnd(seed, 20 + i);
        gem(m, x, 0.012f, z, 0.03f, 0.008f, (i & 1) ? 0xc8a878 : 0x8a9a5a); // sawdust and tufts
    }
    mesh_set_detail(m, old);
    // the open shelter with a pyramid thatch roof
    color_t thatch = color_vary(0x7a5a44, seed + 1, 0.05f);
    const float sx0 = 0.35f, sz0 = 0.28f, sx1 = 0.95f, sz1 = 0.9f, eave = 0.45f;
    for (int i = 0; i < 4; i++) {
        post(m, (i & 1) ? sx1 - 0.03f : sx0 + 0.03f, (i & 2) ? sz1 - 0.03f : sz0 + 0.03f, 0, eave, 0.022f, 0xa07850);
    }
    shape_roof(m, sx0, sz0, sx1, sz1, eave, 0.32f, SHAPE_ROOF_HIP, 0.08f, thatch, WOOD_DARK);
    log_x(m, sx0 + 0.08f, sx1 - 0.08f, 0.04f, 0.5f, 0.04f, 0x6a4a30);
    log_x(m, sx0 + 0.08f, sx1 - 0.08f, 0.04f, 0.6f, 0.04f, 0x6a4a30);
    log_x(m, sx0 + 0.1f, sx1 - 0.1f, 0.11f, 0.55f, 0.04f, 0x6a4a30);
    // the hut on the east
    block(m, 1.32f, 0.1f, 1.88f, 0.66f, 0, 0.36f, color_vary(0x5e4432, seed + 2, 0.05f), color_vary(0x7a5a44, seed + 3, 0.05f),
        SHAPE_ROOF_GABLE_X, 0.2f);
    wquad(m, 1.6f, 0.66f, FACE_SOUTH, -0.08f, 0.08f, 0.05f, 0.28f, 0.004f, 0x1e1812);
    // the stack of sawn planks, stepping up to the back
    static const float STEP_Z[4] = { 0.7f, 0.9f, 1.1f, 1.28f }, STEP_H[3] = { 0.4f, 0.34f, 0.28f };
    for (int s = 0; s < 3; s++) {
        mesh_box(m, 1.28f, 0, STEP_Z[s], 1.9f, STEP_H[s], STEP_Z[s + 1], color_vary(0xc89a6c, seed + 4 + s, 0.03f),
            color_vary(0xdcb488, seed + 7 + s, 0.03f));
    }
    old = mesh_set_detail(m, 1);
    for (int r = 1; r < 6; r++) {
        float y = 0.28f * r / 6;
        mesh_box(m, 1.28f, y - 0.004f, 1.28f, 1.9f, y + 0.004f, 1.284f, 0x8a6648, 0x8a6648);
        mesh_box(m, 1.9f, y - 0.004f, 0.7f, 1.904f, y + 0.004f, 1.28f, 0x8a6648, 0x8a6648);
    }
    mesh_set_detail(m, old);
    // a log on trestles with a long saw, logs piled on the west, sacks of sawdust
    for (int s = 0; s < 2; s++) {
        float x = 0.8f + 0.36f * s;
        beam(m, v3(x - 0.06f, 0, 1.3f), v3(x, 0.2f, 1.3f), 0.025f, 0.025f, WOOD_DARK);
        beam(m, v3(x + 0.06f, 0, 1.3f), v3(x, 0.2f, 1.3f), 0.025f, 0.025f, WOOD_DARK);
    }
    log_x(m, 0.7f, 1.28f, 0.24f, 1.3f, 0.05f, 0x6a4a30);
    log_x(m, 0.6f, 0.98f, 0.04f, 1.62f, 0.04f, 0x6a4a30);
    for (int i = 0; i < 3; i++) {
        log_x(m, 0.14f, 0.62f, 0.04f, 0.86f + 0.09f * i, 0.045f, 0x7a4e30);
    }
    log_x(m, 0.16f, 0.6f, 0.12f, 0.9f, 0.045f, 0x7a4e30);
    log_x(m, 0.16f, 0.6f, 0.12f, 0.99f, 0.045f, 0x7a4e30);
    sack(m, 0.26f, 1.45f, 0.008f, 0.1f, 0xe8e4dc);
    sack(m, 0.36f, 1.52f, 0.008f, 0.08f, 0xdcd8d0);
}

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

#define SHOP_PLASTER 0xe6d8b4
#define SHOP_STONE 0xd8ccb0

/** Bare yard: trampled earth with a grass edge */
static void shop_yard(mesh *m, color_t earth, unsigned int seed)
{
    mesh_flat(m, 0.01f, 0.01f, 1.99f, 1.99f, 0.006f, 0x7e9a48);
    mesh_flat(m, 0.06f, 0.06f, 1.94f, 1.94f, 0.008f, color_vary(earth, seed, 0.03f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        float x = 0.2f + 1.6f * rnd(seed, 90 + i), z = 0.2f + 1.6f * rnd(seed, 96 + i);
        disc(m, x, z, 0.1f, 0.07f, 0.01f, 6, color_vary(earth, seed + 20 + i, 0.08f));
    }
    mesh_set_detail(m, old);
}

static void wine_workshop(mesh *m, unsigned int seed)
{
    shop_yard(m, 0xb0946a, seed);
    color_t wall = color_vary(SHOP_STONE, seed + 1, 0.03f), roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    // the long stone house, its west end an open shed
    const float hz0 = 0.1f, hz1 = 0.74f, wall_h = 0.72f;
    mesh_box(m, 0.85f, 0, hz0, 1.82f, wall_h, hz1, wall, wall);
    mesh_box(m, 0.2f, 0, hz0, 0.85f, wall_h, hz0 + 0.06f, wall, wall);
    mesh_box(m, 0.2f, 0, hz0, 0.26f, wall_h, hz1, wall, wall);
    mesh_flat(m, 0.26f, hz0 + 0.06f, 0.85f, hz1, 0.012f, 0x5a4a3a);
    wquad(m, 0.85f, 0.42f, FACE_WEST, -0.3f, 0.3f, 0.02f, 0.66f, 0.004f, 0x3a2e24);
    for (int i = 0; i < 3; i++) {
        post(m, 0.3f + 0.27f * i, hz1 - 0.02f, 0, wall_h, 0.022f, 0x8a6a48);
    }
    shape_roof(m, 0.2f, hz0, 1.82f, hz1, wall_h, 0.24f, SHAPE_ROOF_GABLE_X, 0.05f, roof, wall);
    window(m, 1.12f, hz1, 0.46f, 0.06f, 0.1f, FACE_SOUTH, 0);
    window(m, 1.52f, hz1, 0.46f, 0.06f, 0.1f, FACE_SOUTH, 0);
    entry(m, 1.52f, hz1, 0.14f, 0.28f, FACE_SOUTH, 0, 0x8a4a22);
    window(m, 1.82f, 0.42f, 0.46f, 0.06f, 0.1f, FACE_EAST, 0);
    window(m, 1.2f, hz0, 0.46f, 0.06f, 0.1f, FACE_NORTH, 0);
    // the great grape vat on a timber platform, with steps up to it
    mesh_box(m, 0.22f, 0, 1.08f, 0.96f, 0.28f, 1.82f, color_vary(0x8a5a3a, seed + 3, 0.04f), 0xb07a4e);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        mesh_box(m, 0.08f, 0, 1.2f + 0.1f * i, 0.22f, 0.09f * (i + 1), 1.3f + 0.1f * i, 0xa06a42, 0xc08a5a);
    }
    mesh_set_detail(m, old);
    {
        float pr[] = { 0.33f, 0.36f, 0.34f, 0.31f };
        float ph[] = { 0, 0.16f, 0.3f, 0.3f };
        shape_lathe(m, 0.59f, 0.28f, 1.45f, pr, ph, 4, 14, 0x7a4a2c, 0);
        disc(m, 0.59f, 1.45f, 0.31f, 0.31f, 0.3f, 12, 0x3a2418);
        old = mesh_set_detail(m, 1);
        float hr[] = { 0.355f, 0.355f };
        float hh[] = { 0, 0.025f };
        shape_lathe(m, 0.59f, 0.36f, 1.45f, hr, hh, 2, 14, 0x3a2a1e, 0);
        shape_lathe(m, 0.59f, 0.48f, 1.45f, hr, hh, 2, 14, 0x3a2a1e, 0);
        mesh_set_detail(m, old);
    }
    // the press: a tub with a lever and a screw post
    barrel(m, 1.16f, 1.44f, 0.008f, 0.17f, 0.24f, 0x7a4a2c);
    beam(m, v3(0.9f, 0.4f, 1.45f), v3(1.02f, 0.38f, 1.45f), 0.05f, 0.02f, 0x8a5a3a); // the spout of the vat
    post(m, 1.16f, 1.44f, 0.24f, 0.46f, 0.025f, 0x6a4a30);
    beam(m, v3(0.98f, 0.4f, 1.3f), v3(1.36f, 0.46f, 1.6f), 0.04f, 0.04f, 0xb08a5a);
    // amphorae and baskets by the door
    for (int i = 0; i < 3; i++) {
        amphora(m, 1.62f + 0.11f * i, 0.92f + 0.05f * (i & 1), 0.008f, 0.2f, color_vary(0xc86a32, seed + 10 + i, 0.06f));
    }
    basket(m, 1.4f, 0.95f, 0.008f, 0.06f, 0.06f, 0x6a2a6a);
}

static void oil_workshop(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.01f, 0.01f, 1.99f, 1.99f, 0.008f, 0xd0c070);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            if ((i + j) & 1) {
                mesh_flat(m, 0.03f + 0.245f * i, 0.03f + 0.245f * j, 0.25f + 0.245f * i, 0.25f + 0.245f * j, 0.01f,
                    color_vary(0xb8a458, seed + (unsigned int) (i * 8 + j), 0.04f));
            }
        }
    }
    mesh_set_detail(m, old);
    color_t pink = color_vary(0xe6c8c0, seed + 1, 0.03f), roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    color_t dark = 0x9a8478;
    // main block: an arcade below, a pink upper floor, ridge along x
    const float hz0 = 0.06f, hz1 = 0.72f, floor_y = 0.56f, top = 1.12f;
    mesh_box(m, 0.9f, 0, hz0, 1.9f, floor_y, hz0 + 0.1f, dark, dark);
    mesh_box(m, 1.84f, 0, hz0, 1.9f, floor_y, hz1, dark, dark);
    mesh_box(m, 0.9f, floor_y, hz0, 1.9f, top, hz1, pink, pink);
    mesh_flat(m, 0.9f, hz0, 1.9f, hz1, floor_y - 0.005f, 0x3a3028);
    for (int i = 0; i < 3; i++) {
        post(m, 1.05f + 0.38f * i, hz1 - 0.03f, 0, floor_y, 0.025f, 0xece6dc);
    }
    shape_roof(m, 0.9f, hz0, 1.9f, hz1, top, 0.26f, SHAPE_ROOF_GABLE_X, 0.05f, roof, pink);
    // west wing on posts, ridge along z with its gable to the south
    const float wx0 = 0.3f, wx1 = 0.9f, wz1 = 1.12f;
    mesh_box(m, wx0, 0, hz0, wx1, floor_y, hz0 + 0.1f, dark, dark);
    mesh_box(m, wx0, 0, hz0, wx0 + 0.06f, floor_y, wz1, dark, dark);
    mesh_box(m, wx0, floor_y, hz0, wx1, top, wz1, pink, pink);
    mesh_flat(m, wx0, hz0, wx1, wz1, floor_y - 0.005f, 0x3a3028);
    post(m, wx1 - 0.03f, wz1 - 0.03f, 0, floor_y, 0.025f, 0xece6dc);
    post(m, wx1 - 0.03f, hz1 - 0.03f, 0, floor_y, 0.025f, 0xece6dc);
    shape_roof(m, wx0, hz0, wx1, wz1, top, 0.26f, SHAPE_ROOF_GABLE_Z, 0.05f, roof, pink);
    // the tiled pent roof over the arcade
    lean_to(m, 0.9f, hz1, 1.84f, 0.98f, floor_y + 0.02f, floor_y - 0.1f, FACE_SOUTH, color_vary(0xd07040, seed + 3, 0.05f),
        0xece6dc, 0);
    window(m, 0.6f, wz1, 0.8f, 0.06f, 0.1f, FACE_SOUTH, 0);
    window(m, 1.2f, hz1, 0.8f, 0.06f, 0.1f, FACE_SOUTH, 0);
    window(m, 1.62f, hz1, 0.8f, 0.06f, 0.1f, FACE_SOUTH, 0);
    window(m, 1.9f, 0.4f, 0.8f, 0.06f, 0.1f, FACE_EAST, 0);
    window(m, 1.3f, hz0, 0.8f, 0.06f, 0.1f, FACE_NORTH, 0);
    // oil jars with red bands under the arcade
    for (int i = 0; i < 4; i++) {
        float x = 1.0f + 0.2f * i, z = 0.5f + 0.08f * (i & 1);
        jar(m, x, z, 0.01f, 0.24f, 0.08f, 0xe8e0d0);
        old = mesh_set_detail(m, 1);
        float hr[] = { 0.082f, 0.082f };
        float hh[] = { 0, 0.03f };
        shape_lathe(m, x, 0.13f, z, hr, hh, 2, 5, 0xc0302a, 0);
        mesh_set_detail(m, old);
    }
    jar(m, 0.62f, 0.8f, 0.01f, 0.22f, 0.12f, 0xe0d4b8);
    // the olive press on a stone platform: a basin, a crushing stone and a timber frame with a screw
    mesh_box(m, 0.04f, 0, 1.28f, 0.6f, 0.08f, 1.96f, 0x8a8478, 0xa09a8e);
    {
        float pr[] = { 0.2f, 0.2f, 0.17f, 0.17f };
        float ph[] = { 0, 0.2f, 0.2f, 0.16f };
        shape_lathe(m, 0.3f, 0.08f, 1.62f, pr, ph, 4, 12, 0x9a968c, 0);
        disc(m, 0.3f, 1.62f, 0.17f, 0.17f, 0.24f, 10, 0x6a6a30);
    }
    color_t wood = color_vary(0x6a4a30, seed + 4, 0.05f);
    mesh_box(m, 0.1f, 0.08f, 1.36f, 0.18f, 0.82f, 1.44f, wood, wood);
    mesh_box(m, 0.1f, 0.08f, 1.8f, 0.18f, 0.82f, 1.88f, wood, wood);
    mesh_box(m, 0.06f, 0.74f, 1.34f, 0.22f, 0.84f, 1.9f, wood, color_scale(wood, 1.1f));
    // a copper basin catching the oil
    float br[] = { 0.09f, 0.16f, 0.18f, 0.16f, 0.13f };
    float bh[] = { 0, 0.08f, 0.13f, 0.12f, 0.03f };
    shape_lathe(m, 0.74f, 0.01f, 1.68f, br, bh, 5, 14, 0xb06a38, 2);
    beam(m, v3(0.44f, 0.2f, 1.64f), v3(0.62f, 0.17f, 1.67f), 0.05f, 0.02f, 0x8a8478); // the lip of the press
}

static void weapons_workshop(mesh *m, unsigned int seed)
{
    shop_yard(m, 0xbca884, seed);
    color_t wall = color_vary(SHOP_PLASTER, seed + 1, 0.03f), roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    // the house: two storeys, ridge along z, a lower tiled roof over its front
    block(m, 0.25f, 0.1f, 1.0f, 0.95f, 0, 0.78f, wall, roof, SHAPE_ROOF_GABLE_Z, 0.3f);
    lean_to(m, 0.12f, 0.95f, 1.0f, 1.22f, 0.5f, 0.4f, FACE_SOUTH, color_vary(0xd07446, seed + 3, 0.05f), WOOD_DARK, 3);
    entry(m, 0.45f, 0.95f, 0.13f, 0.3f, FACE_SOUTH, 0, 0x5a2a1e);
    window(m, 0.75f, 0.95f, 0.62f, 0.06f, 0.1f, FACE_SOUTH, 0);
    window(m, 0.25f, 0.5f, 0.55f, 0.06f, 0.1f, FACE_WEST, 0);
    window(m, 0.6f, 0.1f, 0.55f, 0.06f, 0.1f, FACE_NORTH, 0);
    // a lower block at the back
    block(m, 1.0f, 0.1f, 1.5f, 0.6f, 0, 0.56f, wall, roof, SHAPE_ROOF_GABLE_X, 0.22f);
    window(m, 1.25f, 0.6f, 0.36f, 0.06f, 0.1f, FACE_SOUTH, 0);
    // the open shed on the east
    mesh_box(m, 1.2f, 0, 0.6f, 1.94f, 0.52f, 0.66f, 0x3a2e26, 0x3a2e26);
    mesh_box(m, 1.88f, 0, 0.6f, 1.94f, 0.52f, 1.16f, 0x5a4434, 0x5a4434);
    lean_to(m, 1.16f, 0.56f, 1.98f, 1.2f, 0.58f, 0.42f, FACE_SOUTH, color_vary(0xc0603a, seed + 4, 0.05f), 0x6a4a30, 4);
    crate(m, 1.45f, 0.82f, 0.008f, 0.08f, 0x8a6a42);
    crate(m, 1.7f, 0.8f, 0.008f, 0.07f, 0x7a5a3a);
    // spears with blue iron heads racked against the house
    int old = mesh_set_detail(m, 1);
    beam(m, v3(0.98f, 0.36f, 1.0f), v3(1.32f, 0.36f, 1.0f), 0.02f, 0.02f, WOOD_DARK);
    for (int i = 0; i < 6; i++) {
        float x = 1.0f + 0.06f * i;
        vec3 foot = v3(x, 0, 1.1f), tip = v3(x, 0.62f, 0.99f);
        beam(m, foot, tip, 0.014f, 0.014f, 0x8a6a44);
        tube(m, tip, v3(x, 0.72f, 0.97f), 0.025f, 0.004f, 4, 0x7a9ac8, 0, 0);
    }
    mesh_set_detail(m, old);
    // the forge: a stone hearth glowing with hot iron, a black cauldron, a water tub, a barrel
    mesh_box(m, 0.98f, 0, 1.24f, 1.46f, 0.18f, 1.52f, 0xc8ccc4, 0xb0b4ac);
    mesh_flat(m, 1.02f, 1.28f, 1.42f, 1.48f, 0.182f, 0xe88a2a);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        gem(m, 1.08f + 0.1f * i, 0.2f, 1.33f + 0.08f * (i & 1), 0.03f, 0.02f, (i & 1) ? 0xffd060 : 0xf0a030);
    }
    mesh_set_detail(m, old);
    {
        float pr[] = { 0.09f, 0.13f, 0.12f };
        float ph[] = { 0, 0.1f, 0.15f };
        shape_lathe(m, 0.74f, 0.008f, 1.46f, pr, ph, 3, 10, 0x2a2826, 0);
        disc(m, 0.74f, 1.46f, 0.11f, 0.11f, 0.15f, 10, 0xe8a030);
    }
    barrel(m, 1.62f, 1.32f, 0.008f, 0.1f, 0.1f, 0x6a4a30);
    disc(m, 1.62f, 1.32f, 0.085f, 0.085f, 0.106f, 8, WATER);
    barrel(m, 1.84f, 1.38f, 0.008f, 0.07f, 0.16f, 0x8a5a32);
    // a pen of dark stone walls with iron ore on the west
    shape_low_wall(m, 0.06f, 1.0f, 0.44f, 1.94f, 0, 0.16f, 0.04f, 0x4e4c48);
    for (int i = 0; i < 4; i++) {
        lump(m, 0.18f + 0.14f * (i & 1), 0.008f, 1.2f + 0.18f * i, 0.09f, 0.08f, 0.08f, 0x6a6660, seed + 40 + i);
    }
}

static void furniture_workshop(mesh *m, unsigned int seed)
{
    shop_yard(m, 0xb8a080, seed);
    int old = mesh_set_detail(m, 1);
    mesh_flat(m, 0.55f, 0.5f, 1.3f, 1.15f, 0.011f, 0xe0d0b4); // sawdust
    mesh_set_detail(m, old);
    color_t wall = color_vary(0xe8dcb0, seed + 1, 0.03f), roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    // the tall workshop at the back: clerestory windows and great doors
    block(m, 0.1f, 0.04f, 1.0f, 0.46f, 0, 0.86f, wall, roof, SHAPE_ROOF_GABLE_X, 0.26f);
    wbox(m, 0.55f, 0.46f, FACE_SOUTH, -0.44f, 0.44f, 0.64f, 0.67f, 0, 0.02f, 0x8a7a5a, 0x8a7a5a);
    for (int i = 0; i < 6; i++) {
        wquad(m, 0.18f + 0.14f * i, 0.46f, FACE_SOUTH, 0, 0.07f, 0.69f, 0.8f, 0.004f, 0x1e1a16);
    }
    wquad(m, 0.5f, 0.46f, FACE_SOUTH, -0.2f, 0.2f, 0.05f, 0.5f, 0.004f, 0x1e1812); // its doors open and close
    wbox(m, 0.5f, 0.46f, FACE_SOUTH, -0.23f, 0.23f, 0.5f, 0.54f, 0, 0.02f, 0x8a7a5a, 0x8a7a5a);
    // a lower annex to its east
    block(m, 1.0f, 0.06f, 1.5f, 0.56f, 0, 0.5f, wall, roof, SHAPE_ROOF_GABLE_X, 0.2f);
    window(m, 1.25f, 0.56f, 0.3f, 0.06f, 0.1f, FACE_SOUTH, 0);
    // the shed on the west with its barn doors to the east
    block(m, 0.04f, 0.88f, 0.46f, 1.86f, 0, 0.42f, wall, roof, SHAPE_ROOF_GABLE_Z, 0.22f);
    wquad(m, 0.46f, 1.4f, FACE_EAST, -0.3f, 0.3f, 0.05f, 0.38f, 0.004f, 0x7a3e22);
    old = mesh_set_detail(m, 1);
    wquad(m, 0.46f, 1.4f, FACE_EAST, -0.004f, 0.004f, 0.05f, 0.38f, 0.008f, 0x3a2414);
    mesh_set_detail(m, old);
    window(m, 0.25f, 1.86f, 0.26f, 0.06f, 0.09f, FACE_SOUTH, 0);
    // timber on a trestle, a barrel, finished pieces
    for (int s = 0; s < 2; s++) {
        float z = 0.62f + 0.4f * s;
        beam(m, v3(1.42f, 0, z), v3(1.52f, 0.2f, z), 0.025f, 0.025f, WOOD_DARK);
        beam(m, v3(1.62f, 0, z), v3(1.52f, 0.2f, z), 0.025f, 0.025f, WOOD_DARK);
    }
    for (int i = 0; i < 4; i++) {
        float y = 0.21f + 0.025f * i;
        mesh_box(m, 1.34f + 0.05f * i, y, 0.5f, 1.48f + 0.05f * i, y + 0.02f, 1.16f, 0xc89a62, 0xe0b880);
    }
    beam(m, v3(1.2f, 0, 1.2f), v3(1.42f, 0.34f, 1.0f), 0.08f, 0.02f, 0xe0b880);
    beam(m, v3(1.75f, 0, 1.25f), v3(1.6f, 0.3f, 1.0f), 0.08f, 0.02f, 0xc89a62);
    barrel(m, 0.5f, 0.6f, 0.008f, 0.07f, 0.15f, 0x8a5430);
    mesh_box(m, 0.72f, 0, 1.4f, 0.92f, 0.16f, 1.52f, 0x8a5a32, 0xa06a3e); // a chest
}

static void pottery_workshop(mesh *m, unsigned int seed)
{
    shop_yard(m, 0xccb48c, seed);
    color_t wall = color_vary(0xe0d0b0, seed + 1, 0.03f), roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    // the house on the south-west
    block(m, 0.06f, 1.1f, 1.0f, 1.9f, 0, 0.52f, wall, roof, SHAPE_ROOF_GABLE_X, 0.28f);
    entry(m, 0.72f, 1.9f, 0.13f, 0.28f, FACE_SOUTH, 0, 0x5a3a24);
    window(m, 0.3f, 1.9f, 0.3f, 0.06f, 0.09f, FACE_SOUTH, 0x9a3a2a);
    window(m, 1.0f, 1.5f, 0.3f, 0.06f, 0.09f, FACE_EAST, 0x9a3a2a);
    window(m, 0.5f, 1.1f, 0.3f, 0.06f, 0.09f, FACE_NORTH, 0);
    mesh_blob(m, 0.04f, 0.1f, 1.3f, 0.06f, 0.12f, 0.1f, 0x2e6a26);
    mesh_blob(m, 0.04f, 0.08f, 1.7f, 0.06f, 0.1f, 0.1f, 0x3a7a2e);
    // the beehive kiln with its chimney and glowing mouth
    {
        color_t kiln = color_vary(0xa8a878, seed + 3, 0.04f);
        float pr[] = { 0.26f, 0.26f, 0.22f, 0.12f, 0.08f, 0.08f };
        float ph[] = { 0, 0.22f, 0.4f, 0.56f, 0.62f, 0.98f };
        shape_lathe(m, 0.72f, 0.008f, 0.32f, pr, ph, 6, 10, kiln, color_scale(kiln, 0.6f));
        arch_opening(m, 0.72f, 0.58f, FACE_SOUTH, 0.03f, 0.2f, 0.22f, 0xf0a030);
        mesh_box(m, 0.62f, 0, 0.56f, 0.82f, 0.03f, 0.66f, 0x8a8a68, 0x9a9a78);
        beam(m, v3(0.45f, 0, 0.66f), v3(0.5f, 0.3f, 0.6f), 0.06f, 0.015f, 0xd0a060); // a peel
    }
    // pots on stands, white with red bands, drying
    static const float SX[2] = { 0.5f, 1.3f }, SZ[2] = { 0.9f, 0.36f }, SH[2] = { 0.3f, 0.42f };
    for (int s = 0; s < 2; s++) {
        color_t wood = 0x5a4030;
        for (int k = 0; k < 4; k++) {
            post(m, SX[s] + ((k & 1) ? 0.1f : -0.1f), SZ[s] + ((k & 2) ? 0.1f : -0.1f), 0, SH[s], 0.015f, wood);
        }
        mesh_box(m, SX[s] - 0.13f, SH[s], SZ[s] - 0.13f, SX[s] + 0.13f, SH[s] + 0.03f, SZ[s] + 0.13f, wood, 0x7a5a40);
        for (int i = 0; !s && i < 2; i++) {
            float x = SX[s] + (i ? 0.05f : -0.05f), z = SZ[s] + (i ? -0.04f : 0.04f);
            jar(m, x, z, SH[s] + 0.03f, 0.16f, 0.07f, 0xe8e4e0);
            float hr[] = { 0.072f, 0.072f };
            float hh[] = { 0, 0.03f };
            shape_lathe(m, x, SH[s] + 0.1f, z, hr, hh, 2, 6, 0xc0302a, 0);
        }
    }
    // a wall closing the yard at the back
    mesh_box(m, 1.1f, 0, 0.04f, 1.96f, 0.4f, 0.1f, wall, 0xe8a070);
    mesh_box(m, 1.9f, 0, 0.04f, 1.96f, 0.4f, 0.96f, wall, 0xe8a070);
    // a low rack of tiles drying across the yard, and pots
    mesh_box(m, 0.98f, 0, 1.06f, 1.86f, 0.1f, 1.16f, 0x3a4630, 0x4a5a3a);
    mesh_box(m, 1.2f, 0, 1.0f, 1.34f, 0.16f, 1.2f, 0x6a7a4a, 0x7a8a5a);
    jar(m, 1.62f, 0.86f, 0.008f, 0.14f, 0.08f, 0x8a4a2a);
    jar(m, 1.74f, 0.94f, 0.008f, 0.12f, 0.07f, 0x9a5a32);
}

// ---------------------------------------------------------------------------------------------
// Market, granary, warehouse

/**
 * Market as the game draws it: a pink square with a pale kerb. The shop stands on a stone dais,
 * turned towards the front corner: white walls, a white awning over a dark counter, a tiled roof
 * behind a parapet. Jars lie on the dais before a trellis of vines, stairs lead down to a rug and
 * bowls of goods, a striped awning covers a stall at the side.
 */
static void market(mesh *m, unsigned int seed)
{
    color_t cream = PATTERN_COLOR(PATTERN_STONE, color_vary(0xe8dcae, seed, 0.02f));
    color_t shade = color_scale(cream, 0.88f);
    color_t pink = PATTERN_COLOR(PATTERN_SAND, color_vary(0xe08c88, seed + 1, 0.02f));
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xa05c38, seed + 2, 0.04f));
    color_t white = color_vary(0xf4eee0, seed + 3, 0.02f);
    mesh_box(m, 0.03f, 0, 0.03f, 1.97f, 0.06f, 1.97f, shade, cream);
    mesh_box(m, 0.1f, 0.06f, 0.1f, 1.9f, 0.065f, 1.9f, pink, pink);
    // the dais in two steps, blocks beside the stairs down to the square
    mesh_box(m, 0.12f, 0.06f, 0.34f, 1.18f, 0.3f, 1.16f, shade, cream);
    mesh_box(m, 0.4f, 0.3f, 0.28f, 1.18f, 0.44f, 0.94f, shade, cream);
    shape_stairs(m, 0.62f, 1.16f, 0.98f, 1.5f, 0.06f, 0.3f, FACE_SOUTH, 5, cream);
    shape_stairs(m, 0.62f, 0.94f, 0.98f, 1.1f, 0.3f, 0.44f, FACE_SOUTH, 3, cream);
    mesh_box(m, 0.44f, 0.06f, 1.16f, 0.62f, 0.26f, 1.34f, shade, cream);
    mesh_box(m, 0.98f, 0.06f, 1.16f, 1.18f, 0.26f, 1.36f, shade, cream);
    // the shop, built facing south with the middle of its front at (sx, sz), then turned
    int first = m->count;
    const float sx = 0.93f, sz = 0.8f, hw = 0.3f, d = 0.44f, y0 = 0.44f, y1 = 0.92f;
    walls(m, sx - hw, sz - d, sx + hw, sz, y0, y1, white);
    wquad(m, sx, sz, FACE_SOUTH, -0.22f, 0.22f, y0, y0 + 0.26f, 0.004f, 0x201812);
    awning(m, sx - 0.25f, sz, sx + 0.25f, sz, y0 + 0.4f, 0.13f, 0.1f, FACE_SOUTH, 3, 0xfafaf6, 0xe4e4e0);
    mesh_quad_out(m, v3(sx - hw, y1 - 0.04f, sz), v3(sx + hw, y1 - 0.04f, sz), v3(sx + hw, y1 + 0.13f, sz - d), v3(sx - hw, y1 + 0.13f, sz - d),
        v3(sx, 0, sz - d / 2), roof);
    for (int side = 0; side < 2; side++) {
        // the sloping parapets at the sides
        float x0 = side ? sx + hw - 0.045f : sx - hw - 0.015f, x1 = x0 + 0.06f;
        vec3 in = v3((x0 + x1) / 2, y1, sz - d / 2);
        vec3 p[4] = { v3(x0, y1 + 0.03f, sz + 0.015f), v3(x1, y1 + 0.03f, sz + 0.015f), v3(x1, y1 + 0.19f, sz - d), v3(x0, y1 + 0.19f, sz - d) };
        mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(in.x, 0, in.z), white);
        mesh_quad_out(m, v3(x0, y1 - 0.05f, sz + 0.015f), v3(x0, y1 - 0.05f, sz - d), p[3], p[0], in, white);
        mesh_quad_out(m, v3(x1, y1 - 0.05f, sz + 0.015f), v3(x1, y1 - 0.05f, sz - d), p[2], p[1], in, white);
    }
    mesh_box(m, sx - hw - 0.015f, y1 - 0.05f, sz - 0.03f, sx + hw + 0.015f, y1 + 0.03f, sz + 0.02f, white, white);
    mesh_box(m, sx - hw - 0.015f, y1 - 0.05f, sz - d - 0.02f, sx + hw + 0.015f, y1 + 0.19f, sz - d + 0.03f, white, white);
    jar(m, sx - 0.27f, sz + 0.07f, y0, 0.15f, 0.045f, 0xc84a30);
    jar(m, sx + 0.27f, sz + 0.07f, y0, 0.17f, 0.05f, 0xc84a30);
    mesh_rotate(m, first, 0.57f, sx, sz);
    // vines on a trellis along the back of the dais
    for (int i = 0; i < 4; i++) {
        post(m, 0.17f, 0.4f + 0.16f * i, 0.3f, 0.76f, 0.014f, 0x5a4636);
    }
    post(m, 0.17f, 0.4f, 0.3f, 0.76f, 0.014f, 0x5a4636);
    mesh_box(m, 0.155f, 0.7f, 0.39f, 0.185f, 0.725f, 0.89f, 0x5a4636, 0x6a5444);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 12; i++) {
        mesh_blob(m, 0.17f + 0.02f * rnd(seed, i), 0.36f + 0.3f * rnd(seed, i + 20), 0.42f + 0.44f * rnd(seed, i + 40), 0.035f, 0.06f, 0.055f,
            color_vary(0x2c4a22, seed + (unsigned int) i, 0.15f));
    }
    mesh_set_detail(m, old);
    // a heap of clay jars before it
    for (int i = 0; i < 9; i++) {
        float x = 0.25f + 0.1f * (i % 3) + 0.02f * rnd(seed, i + 50), z = 0.72f + 0.13f * (i / 3) + 0.03f * rnd(seed, i + 60);
        jar(m, x, z, x > 0.4f && z < 0.94f ? 0.44f : 0.3f, 0.1f, 0.05f, color_vary(0xc07050, seed + 8 + (unsigned int) i, 0.1f));
    }
    // the stall at the side: a sheet striped in green and red over crates and a barrel
    for (int i = 0; i < 4; i++) {
        post(m, i & 1 ? 1.44f : 1.24f, i & 2 ? 0.68f : 0.16f, 0.065f, i & 1 ? 0.42f : 0.46f, 0.013f, WOOD_DARK);
    }
    mesh_box(m, 1.24f, 0.065f, 0.18f, 1.44f, 0.22f, 0.36f, WOOD, color_vary(WOOD, seed + 5, 0.08f));
    mesh_box(m, 1.26f, 0.065f, 0.4f, 1.42f, 0.18f, 0.54f, 0x9a7446, 0xb08a58);
    basket(m, 1.42f, 0.8f, 0.065f, 0.075f, 0.13f, 0xc8a870);
    barrel(m, 1.6f, 0.36f, 0.065f, 0.07f, 0.17f, 0x7a5634);
    // bowls and baskets of goods on the paving
    static const color_t BOWLS[] = { 0xf0a020, 0xe02a20, 0x30a83a, 0xc050c8, 0xd06a34, 0x9a4a2a };
    for (int i = 0; i < 12; i++) {
        float x = 1.28f + 0.13f * (i % 4) + 0.03f * rnd(seed, i + 70), z = 0.95f + 0.14f * (i / 4) + 0.03f * rnd(seed, i + 80);
        if (i % 3 == 2) {
            jar(m, x, z, 0.065f, 0.12f, 0.05f, color_vary(0xb0603e, seed + 30 + (unsigned int) i, 0.1f));
        } else {
            basket(m, x, z, 0.065f, 0.058f, 0.045f, BOWLS[(i * 5 + (int) (seed & 3)) % 6]);
        }
    }
    basket(m, 1.52f, 1.5f, 0.065f, 0.065f, 0.04f, 0xc050c8);
    // the blue rug at the left with more of them, two posts for its sunshade
    mesh_box(m, 0.26f, 0.065f, 1.38f, 0.76f, 0.072f, 1.8f, 0x2a8a9a, PATTERN_COLOR(PATTERN_CLOTH, 0x2a92a4));
    for (int i = 0; i < 6; i++) {
        basket(m, 0.36f + 0.15f * (i % 3), 1.5f + 0.17f * (i / 3), 0.072f, 0.052f, 0.04f, BOWLS[(i * 7 + 3) % 6]);
    }
    post(m, 0.22f, 1.42f, 0.065f, 0.44f, 0.013f, WOOD_DARK);
    post(m, 0.22f, 1.78f, 0.065f, 0.4f, 0.013f, WOOD_DARK);
    mesh_box(m, 0.212f, 0.4f, 1.42f, 0.228f, 0.42f, 1.78f, WOOD_DARK, WOOD);
}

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

/**
 * Warehouse as the game draws it: an open hall on four rough stone piers under a cross-gabled
 * tiled roof, with a gable and its round vent on every side, goods on the dark stone floor.
 */
static void warehouse(mesh *m, unsigned int seed)
{
    color_t stone = color_vary(0xb4b49a, seed, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    const float e0 = 0.08f, e1 = 0.92f, pier = 0.17f, eave = 1.0f, ridge = 1.36f;
    // dark stone floor
    mesh_box(m, INSET, 0, INSET, 1 - INSET, 0.04f, 1 - INSET, STONE_DARK, color_vary(0x56564a, seed + 2, 0.04f));
    // piers at the corners, a stone beam on each side above the opening
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? e1 - pier : e0, z = (i & 2) ? e1 - pier : e0;
        mesh_box(m, x - 0.01f, 0.04f, z - 0.01f, x + pier + 0.01f, 0.12f, z + pier + 0.01f, color_scale(stone, 0.9f),
            stone);
        mesh_box(m, x, 0.12f, z, x + pier, eave - 0.12f, z + pier, stone, stone);
    }
    mesh_box(m, e0, eave - 0.2f, e0, e1, eave, e0 + 0.12f, stone, stone);
    mesh_box(m, e0, eave - 0.2f, e1 - 0.12f, e1, eave, e1, stone, stone);
    mesh_box(m, e0, eave - 0.2f, e0 + 0.12f, e0 + 0.12f, eave, e1 - 0.12f, stone, stone);
    mesh_box(m, e1 - 0.12f, eave - 0.2f, e0 + 0.12f, e1, eave, e1 - 0.12f, stone, stone);
    // the dark ceiling with its beams
    mesh_box(m, e0 + 0.12f, eave - 0.06f, e0 + 0.12f, e1 - 0.12f, eave - 0.04f, e1 - 0.12f, WOOD_DARK, WOOD_DARK);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        float t = 0.3f + 0.2f * i;
        mesh_box(m, t - 0.02f, eave - 0.12f, e0 + 0.12f, t + 0.02f, eave - 0.06f, e1 - 0.12f, WOOD, WOOD);
    }
    mesh_set_detail(m, old);
    // two gable roofs crossing: a gable and a round vent on each side
    const float o = 0.15f;
    mesh_gable_roof(m, e0 - o, e0 - 0.02f, e1 + o, e1 + 0.02f, eave, ridge - eave, 0, roof, stone);
    mesh_gable_roof(m, e0 - 0.02f, e0 - o, e1 + 0.02f, e1 + o, eave, ridge - eave, 1, roof, stone);
    for (int f = 0; f < 4; f++) {
        shape_face face = (shape_face) f;
        float x = face == FACE_EAST ? e1 + 0.02f : (face == FACE_WEST ? e0 - 0.02f : 0.5f);
        float z = face == FACE_SOUTH ? e1 + 0.02f : (face == FACE_NORTH ? e0 - 0.02f : 0.5f);
        wquad(m, x, z, face, -0.04f, 0.04f, eave + 0.08f, eave + 0.16f, 0.004f, 0x2a241e);
    }
    // goods on the floor at the two side corners
    jar(m, 0.24f, 0.76f, 0.04f, 0.14f, 0.07f, color_vary(0x8a3e22, seed + 3, 0.05f));
    jar(m, 0.76f, 0.24f, 0.04f, 0.14f, 0.07f, color_vary(0x8a3e22, seed + 4, 0.05f));
    crate(m, 0.62f, 0.4f, 0.04f, 0.12f, 0x8a6a42);
}

/** The warehouse's storage space: a big plank pallet on braced sides, with a load of goods per quarter */
static void warehouse_space(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    const float lo = 0.03f, hi = 0.97f, top = 0.2f;
    color_t wood = color_vary(0x8a7458, seed, 0.04f);
    color_t dark = color_scale(wood, 0.62f);
    // frame of the sides, the dark inside, the planks on top
    mesh_box(m, lo + 0.03f, 0, lo + 0.03f, hi - 0.03f, top - 0.025f, hi - 0.03f, 0x2c241c, 0x2c241c);
    mesh_box(m, lo, top - 0.025f, lo, hi, top, hi, dark, wood);
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? hi - 0.04f : lo, z = (i & 2) ? hi - 0.04f : lo;
        mesh_box(m, x, 0, z, x + 0.04f, top - 0.025f, z + 0.04f, dark, dark);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float x = lo + 0.02f, z = lo + 0.02f;
        // gaps between the planks
        float t = lo + (hi - lo) * (i + 1) / 5;
        mesh_box(m, t - 0.004f, top, lo, t + 0.004f, top + 0.003f, hi, dark, dark);
        // braces on the sides seen from the south and east
        float s0 = lo + (hi - lo) * i / 4, s1 = lo + (hi - lo) * (i + 1) / 4;
        beam(m, v3(s0 + 0.02f, 0.01f, hi + 0.005f), v3(s1 - 0.02f, top - 0.03f, hi + 0.005f), 0.016f, 0.01f, dark);
        beam(m, v3(s1 - 0.02f, 0.01f, hi + 0.005f), v3(s0 + 0.02f, top - 0.03f, hi + 0.005f), 0.016f, 0.01f, dark);
        beam(m, v3(hi + 0.005f, 0.01f, s0 + 0.02f), v3(hi + 0.005f, top - 0.03f, s1 - 0.02f), 0.01f, 0.016f, dark);
        beam(m, v3(hi + 0.005f, 0.01f, s1 - 0.02f), v3(hi + 0.005f, top - 0.03f, s0 + 0.02f), 0.01f, 0.016f, dark);
        (void) x;
        (void) z;
    }
    mesh_set_detail(m, old);
    int loads = b->loads_stored;
    int resource = b->subtype.warehouse_resource_id;
    if (loads <= 0 || resource <= 0) {
        return;
    }
    if (loads > 4) {
        loads = 4;
    }
    // one load of goods per quarter, from the back
    static const int ORDER[4] = { 0, 1, 2, 3 };
    for (int i = 0; i < loads; i++) {
        int q = ORDER[i];
        float cx = 0.28f + 0.44f * (q & 1), cz = 0.28f + 0.44f * (q >> 1);
        goods(m, resource, cx, cz, top + 0.003f, 0.62f, seed * 13u + (unsigned int) i);
    }
}

// ---------------------------------------------------------------------------------------------
// Docks, wharves and shipyards: modelled with the water on the north side (z = 0); the caller turns them

/** Big wooden wheel men walk in, its axle along x, turned by `turn` radians */
static void treadwheel(mesh *m, vec3 c, float r, float w, float turn, color_t col)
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

/**
 * Treadwheel crane with its jib towards -z. turn: of its wheel; lift: how far the jib is raised (0 to 1);
 * load: height of the crate on its rope
 */
static void treadwheel_crane(mesh *m, float x, float z, float y, float h, float turn, float lift, float load)
{
    const float reach = h * (0.92f - 0.16f * lift), top = h * (0.72f + 0.2f * lift);
    vec3 tip = v3(x, y + top, z - reach);
    color_t wood = WOOD;
    mesh_box_c(m, x, z + 0.12f, 0.17f, 0.28f, y, y + 0.03f, WOOD_DARK, wood);
    beam(m, v3(x - 0.11f, y + 0.03f, z + 0.02f), tip, 0.035f, 0.035f, wood);
    beam(m, v3(x + 0.11f, y + 0.03f, z + 0.02f), tip, 0.035f, 0.035f, wood);
    int old = mesh_set_detail(m, 1);
    for (int i = 1; i < 5; i++) {
        float f = i / 5.5f;
        beam(m, v3(x - 0.11f * (1 - f), y + 0.03f + (top - 0.03f) * f, z + 0.02f - (reach + 0.02f) * f),
            v3(x + 0.11f * (1 - f), y + 0.03f + (top - 0.03f) * f, z + 0.02f - (reach + 0.02f) * f), 0.02f, 0.02f, WOOD_DARK);
    }
    // the pulley, the stays and the lifting rope
    wheel_ring(m, v3(x, tip.y, tip.z - 0.02f), 0, 0.03f, 0.01f, 0.02f, 8, 0x6a5a4a);
    beam(m, tip, v3(x - 0.15f, y + 0.03f, z + 0.34f), 0.007f, 0.007f, 0xb0a080);
    beam(m, tip, v3(x + 0.15f, y + 0.03f, z + 0.34f), 0.007f, 0.007f, 0xb0a080);
    float ly = y + load;
    beam(m, tip, v3(x, ly + 0.14f, tip.z), 0.007f, 0.007f, 0xb0a080);
    beam(m, tip, v3(x, y + 0.38f, z + 0.1f), 0.007f, 0.007f, 0xb0a080);
    for (int i = 0; i < 4; i++) {
        beam(m, v3(x, ly + 0.14f, tip.z), v3(x + ((i & 1) ? 0.05f : -0.05f), ly + 0.08f, tip.z + ((i & 2) ? 0.05f : -0.05f)),
            0.005f, 0.005f, 0xb0a080);
    }
    mesh_set_detail(m, old);
    crate(m, x, tip.z, ly, 0.1f, 0x9a7646);
    // twin wheels at either side of the frame
    const float r = h * 0.24f;
    vec3 c = v3(x, y + r + 0.03f, z + 0.16f);
    for (int k = -1; k <= 1; k += 2) {
        treadwheel(m, v3(x + k * 0.1f, c.y, c.z), r, 0.11f, turn, WOOD);
        beam(m, v3(x + k * 0.17f, y + 0.03f, c.z - 0.14f), v3(x + k * 0.17f, c.y, c.z), 0.025f, 0.025f, WOOD_DARK);
        beam(m, v3(x + k * 0.17f, y + 0.03f, c.z + 0.14f), v3(x + k * 0.17f, c.y, c.z), 0.025f, 0.025f, WOOD_DARK);
    }
}

/*
 * The harbour buildings are drawn as the game draws them with the water to the east, which is
 * how the model frame wants them (models_industry turns them to the building's water side).
 */
#define HARBOUR_PLASTER 0xe4dcc6

/** Timber platform x0..x1, z0..z1 with its top at `top`, planks along x and piles under it */
static void timber_deck(mesh *m, float x0, float z0, float x1, float z1, float top, unsigned int seed)
{
    color_t deck = color_vary(0x8a6a40, seed, 0.04f), side = color_vary(0x5a4026, seed + 1, 0.04f);
    mesh_box(m, x0, -0.3f, z0, x1, top, z1, side, deck);
    int old = mesh_set_detail(m, 1);
    int n = (int) ((z1 - z0) / 0.11f);
    for (int i = 1; i < n; i++) {
        float z = z0 + (z1 - z0) * i / n;
        mesh_quad(m, v3(x0, top + 0.002f, z - 0.004f), v3(x0, top + 0.002f, z + 0.004f),
            v3(x1, top + 0.002f, z + 0.004f), v3(x1, top + 0.002f, z - 0.004f), color_scale(deck, 0.78f));
    }
    // heavy timbers along the sides
    mesh_box(m, x0 - 0.01f, top - 0.07f, z1 - 0.02f, x1 + 0.01f, top - 0.01f, z1 + 0.012f, side, side);
    mesh_box(m, x1 - 0.02f, top - 0.07f, z0 - 0.01f, x1 + 0.012f, top - 0.01f, z1 + 0.01f, side, side);
    mesh_set_detail(m, old);
}

/** Posts under the water side of a deck, every `step` along z at x */
static void piles(mesh *m, float x, float z0, float z1, float top, float step)
{
    int n = (int) ((z1 - z0) / step + 0.5f);
    for (int i = 0; i <= n; i++) {
        post(m, x, z0 + (z1 - z0) * i / (n ? n : 1), -0.4f, top - 0.02f, 0.026f, WOOD_DARK);
    }
}

/** Railing of dark posts with two rails from (x0, z0) to (x1, z1) standing on y */
static void deck_rail(mesh *m, float x0, float z0, float x1, float z1, float y, float h)
{
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    int n = (int) (len / 0.28f) + 1;
    color_t c = 0x4a4038;
    for (int i = 0; i <= n; i++) {
        float t = (float) i / n;
        post(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, y, y + h, 0.014f, c);
    }
    beam(m, v3(x0, y + h - 0.015f, z0), v3(x1, y + h - 0.015f, z1), 0.018f, 0.02f, c);
    int old = mesh_set_detail(m, 1);
    beam(m, v3(x0, y + h * 0.5f, z0), v3(x1, y + h * 0.5f, z1), 0.012f, 0.014f, 0x5a4e42);
    mesh_set_detail(m, old);
}

/** White plastered store with a tiled roof, as on the dock and the wharf */
static void harbour_house(mesh *m, float x0, float z0, float x1, float z1, float y, float wall_h,
    shape_roof_type roof_type, float roof_h, unsigned int seed)
{
    color_t wall = color_vary(HARBOUR_PLASTER, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    mesh_box(m, x0, y, z0, x1, y + wall_h, z1, wall, wall);
    shape_roof(m, x0, z0, x1, z1, y + wall_h, roof_h, roof_type, 0.04f, roof, wall);
}

static void dock(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    const float top = 0.12f;
    // grass round the buildings on the land side
    mesh_flat(m, INSET, INSET, 2.4f, 3 - INSET, 0.006f, color_vary(0x6e8a3e, seed + 50, 0.05f));
    // timber quay along the north, out over the water to the east
    timber_deck(m, 0.12f, 0.1f, 2.98f, 1.72f, top, seed);
    piles(m, 2.96f, 0.12f, 1.7f, top, 0.4f);
    deck_rail(m, 0.6f, 0.12f, 1.25f, 0.12f, top, 0.26f);
    deck_rail(m, 1.6f, 0.12f, 2.4f, 0.12f, top, 0.26f);
    deck_rail(m, 0.14f, 0.3f, 0.14f, 0.9f, top, 0.26f);
    // the white stores along the south side
    harbour_house(m, 0.18f, 1.72f, 1.5f, 2.86f, 0, 0.62f, SHAPE_ROOF_GABLE_X, 0.3f, seed + 2);
    harbour_house(m, 1.5f, 1.38f, 2.6f, 2.86f, 0, 0.56f, SHAPE_ROOF_HIP, 0.28f, seed + 4);
    // a loft rising out of the second roof
    mesh_box(m, 1.72f, 0.56f, 1.95f, 2.18f, 0.88f, 2.4f, color_vary(HARBOUR_PLASTER, seed + 6, 0.03f), 0xcfc6b0);
    mesh_box(m, 1.82f, 0.88f, 2.05f, 2.08f, 0.9f, 2.3f, 0x3a3028, 0x3a3028);
    shape_door(m, 0.9f, 2.86f, 0.02f, 0.16f, 0.3f, FACE_SOUTH, 0, MARBLE_SHADE, WOOD_DARK);
    shape_door(m, 1.95f, 2.86f, 0.02f, 0.16f, 0.3f, FACE_SOUTH, 0, MARBLE_SHADE, WOOD_DARK);
    shape_door(m, 0.6f, 1.72f, top, 0.16f, 0.28f, FACE_NORTH, 0, MARBLE_SHADE, WOOD_DARK);
    shape_window(m, 2.6f, 2.2f, 0.3f, 0.08f, 0.1f, FACE_EAST, 0, MARBLE_SHADE, 0);
    // a bush against the west wall
    mesh_blob(m, 0.16f, 0.2f, 1.78f, 0.12f, 0.16f, 0.12f, color_vary(0x3e7a2a, seed + 8, 0.06f));
    // cargo on the quay: a red bollard, crates, amphorae and sacks
    mesh_cylinder(m, 1.95f, 0.3f, 0.06f, top, top + 0.1f, 8, 0x8a3a22, 0xa04a2a);
    for (int i = 0; i < 4; i++) {
        crate(m, 1.1f + 0.13f * (i & 1), 0.85f + 0.13f * (i >> 1), top, 0.11f, color_vary(0x8a6a42, seed + 10 + i, 0.07f));
    }
    crate(m, 1.16f, 0.91f, top + 0.11f, 0.1f, color_vary(0x7a5a3a, seed + 15, 0.07f));
    for (int i = 0; i < 4; i++) {
        amphora(m, 0.45f + 0.13f * (i & 1), 0.5f + 0.15f * (i >> 1), top - 0.01f, 0.2f,
            color_vary(0x9a5e3c, seed + 30 + i, 0.06f));
    }
    for (int i = 0; i < 3; i++) {
        sack(m, 1.7f + 0.12f * i, 1.2f, top, 0.1f, color_vary(0xcdb27a, seed + 40 + i, 0.05f));
    }
}

static void wharf(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    const float top = 0.14f;
    // the whole wharf stands on a timber platform, out over the water to the east
    timber_deck(m, 0.06f, 0.06f, 1.96f, 1.94f, top, seed);
    piles(m, 1.94f, 0.08f, 1.92f, top, 0.45f);
    for (int i = 0; i < 4; i++) {
        post(m, 0.4f + 0.45f * i, 1.94f, -0.4f, top - 0.02f, 0.026f, WOOD_DARK);
    }
    // two white fishermen's houses along the south side
    harbour_house(m, 0.1f, 1.22f, 0.6f, 1.86f, top, 0.36f, SHAPE_ROOF_GABLE_X, 0.2f, seed + 2);
    harbour_house(m, 0.7f, 1.08f, 1.38f, 1.92f, top, 0.46f, SHAPE_ROOF_GABLE_X, 0.24f, seed + 4);
    shape_door(m, 1.0f, 1.9f, top, 0.12f, 0.24f, FACE_SOUTH, 0, MARBLE_SHADE, WOOD_DARK);
    shape_window(m, 0.38f, 1.9f, top + 0.2f, 0.07f, 0.09f, FACE_SOUTH, 0, MARBLE_SHADE, 0);
    shape_window(m, 1.36f, 1.5f, top + 0.22f, 0.07f, 0.09f, FACE_EAST, 0, MARBLE_SHADE, 0);
    // railings round the open deck
    deck_rail(m, 0.55f, 0.08f, 1.94f, 0.08f, top, 0.24f);
    deck_rail(m, 1.94f, 0.1f, 1.94f, 1.9f, top, 0.24f);
    deck_rail(m, 0.08f, 0.2f, 0.08f, 0.8f, top, 0.24f);
    // red mooring posts, barrels and the day's catch
    mesh_cylinder(m, 1.2f, 0.3f, 0.05f, top, top + 0.09f, 8, 0x8a3a22, 0xa04a2a);
    mesh_cylinder(m, 1.75f, 0.9f, 0.05f, top, top + 0.09f, 8, 0x8a3a22, 0xa04a2a);
    barrel(m, 0.45f, 0.4f, top, 0.05f, 0.12f, color_vary(WOOD, seed + 5, 0.05f));
    barrel(m, 0.57f, 0.42f, top, 0.05f, 0.12f, color_vary(WOOD, seed + 6, 0.05f));
    for (int i = 0; i < 3; i++) {
        basket(m, 1.2f + 0.1f * i, 0.8f + 0.05f * (i & 1), top, 0.045f, 0.045f, color_vary(0xa8b0b8, seed + i, 0.05f));
    }
    int old = mesh_set_detail(m, 1);
    lump(m, 1.5f, top, 0.55f, 0.15f, 0.045f, 0.1f, 0x7a7462, seed + 7);
    mesh_set_detail(m, old);
}

/** Rib of the ship's frame: from the keel out and up to the gunwale on both sides */
static void hull_rib(mesh *m, float cx, float z, float y_keel, float half, float h, color_t c)
{
    for (int s = -1; s <= 1; s += 2) {
        vec3 k = v3(cx, y_keel, z);
        vec3 bilge = v3(cx + s * half * 0.8f, y_keel + h * 0.25f, z);
        vec3 top = v3(cx + s * half, y_keel + h, z);
        beam(m, k, bilge, 0.03f, 0.03f, c);
        beam(m, bilge, top, 0.03f, 0.03f, c);
    }
}

static void shipyard(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    // earth floor inside a low stone kerb, open to the water on the east
    color_t kerb = color_vary(0xb8b09a, seed, 0.03f), earth = color_vary(0x9c8a74, seed + 1, 0.04f);
    mesh_flat(m, 0.04f, 0.04f, 1.96f, 1.96f, 0.004f, color_vary(0x6e8a3e, seed + 9, 0.05f));
    mesh_box(m, 0.12f, 0, 0.12f, 1.8f, 0.06f, 1.88f, kerb, earth);
    mesh_box(m, 0.12f, 0.06f, 0.12f, 1.8f, 0.11f, 0.2f, kerb, kerb);
    mesh_box(m, 0.12f, 0.06f, 1.8f, 1.8f, 0.11f, 1.88f, kerb, kerb);
    mesh_box(m, 0.12f, 0.06f, 0.2f, 0.2f, 0.11f, 1.8f, kerb, kerb);
    // slipway timbers out to the water
    mesh_box(m, 1.8f, -0.3f, 0.3f, 1.96f, 0.04f, 1.5f, WOOD_DARK, color_vary(WOOD, seed + 2, 0.05f));
    // the ship on the stocks: a big frame of pale new timber, its stem curling up at the north
    const float cx = 1.22f, zs = 1.82f, ze = 0.22f, yk = 0.1f;
    color_t timber = color_vary(0xe6d4a4, seed + 3, 0.04f), dark = color_scale(timber, 0.8f);
    beam(m, v3(cx, yk, zs), v3(cx, yk, ze), 0.05f, 0.05f, dark);
    for (int i = 0; i < 4; i++) {
        float z = zs - 0.1f - 0.4f * i;
        mesh_box_c(m, cx, z, 0.06f, 0.04f, 0.06f, yk - 0.02f, WOOD_DARK, WOOD);
    }
    const int ribs = 13;
    for (int i = 0; i < ribs; i++) {
        float t = (i + 0.5f) / ribs;
        float z = zs + (ze - zs) * t;
        float half = 0.4f * sqrtf(sinf(PI_F * (0.1f + 0.85f * t))) + 0.03f;
        hull_rib(m, cx, z, yk, half, 0.34f + 0.12f * t, timber);
    }
    // gunwales and a stringer along the ribs
    for (int s = -1; s <= 1; s += 2) {
        vec3 prev = v3(0, 0, 0), prev_low = v3(0, 0, 0);
        for (int i = 0; i < ribs; i++) {
            float t = (i + 0.5f) / ribs;
            float z = zs + (ze - zs) * t;
            float half = 0.4f * sqrtf(sinf(PI_F * (0.1f + 0.85f * t))) + 0.03f;
            vec3 p = v3(cx + s * half, yk + 0.34f + 0.12f * t, z);
            vec3 q = v3(cx + s * half * 0.8f, yk + (0.34f + 0.12f * t) * 0.25f, z);
            if (i) {
                beam(m, prev, p, 0.024f, 0.024f, timber);
                beam(m, prev_low, q, 0.02f, 0.02f, dark);
            }
            prev = p;
            prev_low = q;
        }
    }
    // the stem, curving up high and back over the bow
    vec3 stem[6] = { v3(cx, yk, ze), v3(cx, yk + 0.22f, ze - 0.12f), v3(cx, yk + 0.5f, ze - 0.18f),
        v3(cx, yk + 0.78f, ze - 0.14f), v3(cx, yk + 0.98f, ze - 0.02f), v3(cx, yk + 1.06f, ze + 0.12f) };
    for (int i = 0; i < 5; i++) {
        beam(m, stem[i], stem[i + 1], 0.045f, 0.04f, timber);
    }
    // frames of the bow rising to the stem
    for (int s = -1; s <= 1; s += 2) {
        beam(m, v3(cx + s * 0.12f, yk + 0.46f, ze + 0.12f), stem[3], 0.024f, 0.024f, timber);
        beam(m, v3(cx + s * 0.08f, yk + 0.3f, ze + 0.06f), stem[2], 0.024f, 0.024f, timber);
    }
    vec3 stern[3] = { v3(cx, yk, zs), v3(cx, yk + 0.2f, zs + 0.08f), v3(cx, yk + 0.42f, zs + 0.1f) };
    beam(m, stern[0], stern[1], 0.04f, 0.04f, dark);
    beam(m, stern[1], stern[2], 0.04f, 0.04f, dark);
    // shores propping the hull
    int old = mesh_set_detail(m, 1);
    for (int i = 1; i < ribs; i += 3) {
        float z = zs + (ze - zs) * (i + 0.5f) / ribs;
        beam(m, v3(cx - 0.56f, 0.06f, z), v3(cx - 0.34f, yk + 0.15f, z), 0.02f, 0.02f, WOOD_DARK);
        beam(m, v3(cx + 0.56f, 0.06f, z), v3(cx + 0.34f, yk + 0.15f, z), 0.02f, 0.02f, WOOD_DARK);
    }
    mesh_set_detail(m, old);
    // the crane and its winch at the north-west corner, lifting timber to the ship
    treadwheel_crane(m, 0.5f, 0.85f, 0.06f, 0.95f, 0.3f, 0.4f, 0.4f);
    // timber stacked on the floor
    color_t bark = color_vary(0x6e5236, seed + 7, 0.05f);
    log_z(m, 1.1f, 1.75f, 0.1f, 0.35f, 0.04f, bark);
    log_z(m, 1.1f, 1.75f, 0.1f, 0.44f, 0.04f, bark);
    log_z(m, 1.15f, 1.7f, 0.17f, 0.4f, 0.04f, bark);
}

int models_industry(mesh *out, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 747796405u;
    switch (b->type) {
        case BUILDING_MARKET: market(out, seed); return MODEL_FIXED;
        case BUILDING_GRANARY: granary(out, seed); return MODEL_FIXED;
        case BUILDING_WAREHOUSE: warehouse(out, seed); return MODEL_FIXED;
        case BUILDING_WAREHOUSE_SPACE: warehouse_space(out, b); return MODEL_FIXED;
        case BUILDING_SHIPYARD:
        case BUILDING_DOCK:
        case BUILDING_WHARF:
            if (b->type == BUILDING_DOCK) {
                dock(out, b);
            } else if (b->type == BUILDING_WHARF) {
                wharf(out, b);
            } else {
                shipyard(out, b);
            }
            {
                int water_side = b->type == BUILDING_DOCK ? b->data.dock.orientation : b->data.industry.orientation;
                return MODEL_FIXED_TURNS + (4 - (water_side & 3)) % 4;
            }
        case BUILDING_WHEAT_FARM: case BUILDING_VEGETABLE_FARM: case BUILDING_FRUIT_FARM:
        case BUILDING_OLIVE_FARM: case BUILDING_VINES_FARM: case BUILDING_PIG_FARM:
            farm(out, b);
            return MODEL_FIXED;
        case BUILDING_MARBLE_QUARRY: marble_quarry(out, seed); return MODEL_FIXED;
        case BUILDING_IRON_MINE: iron_mine(out, seed); return MODEL_FIXED;
        case BUILDING_TIMBER_YARD: timber_yard(out, seed); return MODEL_FIXED;
        case BUILDING_CLAY_PIT: clay_pit(out, seed); return MODEL_FIXED;
        case BUILDING_WINE_WORKSHOP: wine_workshop(out, seed); return MODEL_FIXED;
        case BUILDING_OIL_WORKSHOP: oil_workshop(out, seed); return MODEL_FIXED;
        case BUILDING_WEAPONS_WORKSHOP: weapons_workshop(out, seed); return MODEL_FIXED;
        case BUILDING_FURNITURE_WORKSHOP: furniture_workshop(out, seed); return MODEL_FIXED;
        case BUILDING_POTTERY_WORKSHOP: pottery_workshop(out, seed); return MODEL_FIXED;
        default:
            return -1;
    }
}

// ---------------------------------------------------------------------------------------------
// Moving parts, as in the game's animations

/** The raw material that waits in the yard of a workshop, at its front corner */
static void raw_material(mesh *m, int resource, unsigned int seed)
{
    const float x = 1.66f, z = 1.68f, y = 0.01f;
    switch (resource) {
        case RESOURCE_IRON:
        case RESOURCE_TIMBER:
        case RESOURCE_VINES:
        case RESOURCE_OLIVES:
            goods(m, resource, x, z, y, 0.62f, seed);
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

static void marble_quarry_moving(mesh *m, float t)
{
    // up out of the pit with a block, a pause, down again
    float up = models_ease(t, 0.05f, 0.45f) - models_ease(t, 0.55f, 0.95f);
    const float cx = 1.5f, cz = 0.3f, r = 0.3f;
    treadwheel(m, v3(cx, r + 0.04f, cz), r, 0.12f, up * 7.0f, 0x9a6a46);
    vec3 tip = v3(1.18f, 0.78f, 0.98f);
    float y = -0.41f + 0.72f * up;
    int old = mesh_set_detail(m, 1);
    wheel_ring(m, tip, 0, 0.035f, 0.012f, 0.024f, 8, 0x6a5a4a);
    beam(m, tip, v3(tip.x, y + 0.24f, tip.z), 0.01f, 0.01f, 0xd8ccb0);
    for (int k = -1; k <= 1; k += 2) {
        // the sling round the block
        beam(m, v3(tip.x, y + 0.24f, tip.z), v3(tip.x + k * 0.07f, y + 0.15f, tip.z), 0.008f, 0.008f, 0xd8ccb0);
        mesh_box(m, tip.x + k * 0.07f - 0.006f, y - 0.004f, tip.z - 0.075f, tip.x + k * 0.07f + 0.006f, y + 0.154f, tip.z + 0.075f, 0xb8a880, 0xc8b890);
    }
    mesh_set_detail(m, old);
    mesh_box_c(m, tip.x, tip.z, 0.11f, 0.07f, y, y + 0.15f, 0xdcd6ca, 0xf0ece4);
}

static void iron_mine_moving(mesh *m, float t)
{
    // ore tumbles out of the mouth of the mine and down the chute
    const float ex = 1.27f, ez = 1.46f;
    for (int i = 0; i < 22; i++) {
        float f = (float) i / 22 + t;
        f -= floorf(f);
        float x = ex + 0.1f * (rnd(7u, i) - 0.5f), z, y;
        if (f < 0.75f) {
            float g = f / 0.75f;
            z = ez - 0.06f + 0.38f * g;
            y = 0.18f - 0.13f * g + 0.02f * fabsf(sinf(PI_F * (g * 4 + rnd(9u, i))));
        } else {
            float g = (f - 0.75f) / 0.25f; // off the end, onto the heap
            z = ez + 0.32f + 0.09f * g;
            y = 0.05f + 0.03f * sinf(PI_F * g);
        }
        static const color_t ORE[4] = { 0x8a8e94, 0x5e6066, 0xb4b8bc, 0x74685e };
        gem(m, x, y + 0.01f, z, 0.018f + 0.012f * rnd(11u, i), 0.016f, ORE[i & 3]);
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

static void timber_yard_moving(mesh *m, float t)
{
    // two men draw a long saw to and fro across the log
    const float x = 1.0f, z = 1.3f, y = 0.27f, s = 0.09f * sinf(2 * PI_F * t);
    const float half = 0.3f;
    vec3 a = v3(x, y, z + s - half), b = v3(x, y, z + s + half);
    for (int side = -1; side <= 1; side += 2) {
        vec3 in = v3(x - side, y, z);
        mesh_quad_out(m, a, b, v3(x, y + 0.055f, b.z), v3(x, y + 0.055f, a.z), in, 0xc8ccd0);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 20; i++) {
            float z0 = a.z + 2 * half * i / 20, z1 = a.z + 2 * half * (i + 1) / 20;
            mesh_tri_out(m, v3(x, y, z0), v3(x, y, z1), v3(x, y - 0.018f, (z0 + z1) / 2), in, 0x9aa0a6);
        }
        mesh_set_detail(m, old);
    }
    for (int k = -1; k <= 1; k += 2) {
        float hz = z + s + k * half;
        beam(m, v3(x, y - 0.02f, hz), v3(x, y + 0.12f, hz), 0.022f, 0.022f, 0xa86a3a);
        // the man at this end leans back as he pulls
        float pull = k * s / 0.09f;
        const float h = 0.42f, mz = z + k * 0.52f, reach = fabsf(mz - hz) / h;
        person p = person_living(PERSON_LOIN, HEAD_CURLS, k > 0 ? 0xe0d4b8 : 0xb8543a);
        p.hand_r = v3(reach, (y + 0.09f - 0.01f) / h, 0.02f);
        p.hand_l = v3(reach, (y + 0.03f - 0.01f) / h, -0.02f);
        p.bend = 0.34f - 0.22f * pull;
        p.foot_l = v3(0.13f, 0, -0.07f);
        p.foot_r = v3(-0.1f, 0, 0.08f);
        person_build(m, x, 0.01f, mz, h, k > 0 ? PI_F : 0, &p);
    }
    // sawdust falls
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 10; i++) {
        float f = i / 10.0f + 2 * t;
        f -= floorf(f);
        gem(m, x + 0.05f * (rnd(3u, i) - 0.5f), 0.19f * (1 - f * f) + 0.01f, z + 0.1f * (rnd(5u, i) - 0.5f), 0.007f, 0.006f, 0xe8cc98);
    }
    mesh_set_detail(m, old);
}

static void wine_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        raw_material(m, RESOURCE_VINES, 5u);
    }
    if (!(state & MODEL_WORKING)) {
        return;
    }
    // stage 0-2: the vat is filled with grapes; 3-7: the must bubbles; 8-11: it is drained into the tub
    const int stage = (state >> 2) & 15;
    const float vx = 0.59f, vz = 1.45f;
    float full = stage < 3 ? (stage + 1) / 3.0f : (stage < 8 ? 1 : 1 - (stage - 7) / 4.0f);
    float level = 0.31f + 0.23f * full;
    disc(m, vx, vz, 0.315f, 0.315f, level, 16, 0x7a2458);
    int old = mesh_set_detail(m, 1);
    if (stage < 3) {
        for (int i = 0; i < 26; i++) {
            float a = 2 * PI_F * rnd(30u, i), r = 0.27f * sqrtf(rnd(50u, i));
            gem(m, vx + cosf(a) * r, level + 0.012f, vz + sinf(a) * r, 0.04f, 0.028f, (i & 1) ? 0x8a3a8a : 0x5a1e5a);
        }
    } else {
        for (int i = 0; i < 18; i++) {
            float f = t + rnd(61u, i);
            f -= floorf(f);
            float a = 2 * PI_F * rnd(62u, i), r = 0.26f * sqrtf(rnd(63u, i)), b = 0.035f * sinf(PI_F * f);
            mesh_blob(m, vx + cosf(a) * r, level + b * 0.3f, vz + sinf(a) * r, b, b * 0.8f, b, (i % 3) ? 0xa8487a : 0xe0a8c0);
        }
    }
    if (stage >= 3 && stage < 8) {
        for (int i = 0; i < 6; i++) {
            // flies
            float a = 2 * PI_F * ((i & 1 ? t : -t) + i / 6.0f), r = 0.12f + 0.03f * i;
            gem(m, vx + cosf(a) * r, level + 0.14f + 0.05f * sinf(3 * a + i), vz + sinf(a) * r, 0.009f, 0.007f, 0x1a1614);
        }
    }
    mesh_set_detail(m, old);
    float tub = stage < 8 ? 0 : (stage - 7) / 4.0f;
    if (stage >= 8) {
        // red wine from the spout
        const vec3 jet[4] = { v3(1.0f, 0.395f, 1.45f), v3(1.05f, 0.38f, 1.45f), v3(1.085f, 0.3f, 1.45f), v3(1.1f, 0.06f, 1.45f) };
        const float w = 0.013f + 0.003f * sinf(2 * PI_F * t), jr[4] = { w, w, w, w * 1.2f };
        person_tube(m, jet, jr, 4, 6, 0x9a1c3a);
    }
    disc(m, 1.16f, 1.44f, 0.15f, 0.15f, 0.06f + 0.17f * tub, 12, tub > 0 ? 0x8a1a34 : 0x3a2418);
}

static void oil_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        raw_material(m, RESOURCE_OLIVES, 7u);
    }
    // the screw turns down on the olives and up again
    const float x = 0.3f, z = 1.62f;
    float down = models_swing(t), turn = down * 2 * PI_F * 1.5f, y = 0.44f - 0.14f * down;
    if (!(state & MODEL_WORKING)) {
        down = 0;
        turn = 0.4f;
        y = 0.44f;
    }
    int first = m->count;
    post(m, x, z, y, 0.98f - 0.14f * down, 0.032f, 0x8a6a48);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 28; i++) {
        // the thread of the screw
        float a = 2 * PI_F * i / 8, a1 = 2 * PI_F * (i + 1) / 8, b = y + 0.12f + 0.013f * i;
        beam(m, v3(x + 0.036f * cosf(a), b, z + 0.036f * sinf(a)), v3(x + 0.036f * cosf(a1), b + 0.013f, z + 0.036f * sinf(a1)), 0.012f, 0.008f, 0x5a3e28);
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < 2; i++) {
        vec3 d = i ? v3(0.25f, 0, 0) : v3(0, 0, 0.25f);
        vec3 c = v3(x, y + 0.08f, z);
        beam(m, v3_sub(c, d), v3_add(c, d), 0.03f, 0.03f, 0xe0c040);
    }
    mesh_rotate(m, first, turn, x, z);
    // the press board
    float pr[] = { 0.155f, 0.155f };
    float ph[] = { 0, 0.03f };
    shape_lathe(m, x, y - 0.03f, z, pr, ph, 2, 12, 0x7a5434, 3);
    if (!(state & MODEL_WORKING)) {
        return;
    }
    const float w = 0.006f + 0.01f * down;
    const vec3 jet[3] = { v3(0.62f, 0.185f, 1.67f), v3(0.67f, 0.17f, 1.675f), v3(0.69f, 0.05f, 1.68f) };
    const float jr[3] = { w, w, w };
    person_tube(m, jet, jr, 3, 6, 0xd8b830);
    // the basin fills, then it is emptied while the screw goes up for the last time
    float full = t < 0.92f ? t / 0.92f : 1 - (t - 0.92f) / 0.08f;
    disc(m, 0.74f, 1.68f, 0.13f + 0.03f * full, 0.13f + 0.03f * full, 0.05f + 0.075f * full, 14, 0xc8a828);
}

static void weapons_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        raw_material(m, RESOURCE_IRON, 9u);
    }
    if (!(state & MODEL_WORKING)) {
        return;
    }
    // the fire of the forge
    models_flames(m, 1.14f, 0.18f, 1.38f, 0.09f, 0.26f, t);
    models_flames(m, 1.32f, 0.18f, 1.37f, 0.07f, 0.19f, t + 0.4f);
}

static void furniture_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        raw_material(m, RESOURCE_TIMBER, 11u);
    }
    const int working = state & MODEL_WORKING;
    // the great doors open, the finished piece shows, they close
    float open = working ? models_ease(t, 0.5f, 0.62f) - models_ease(t, 0.88f, 1.0f) : 0;
    const float dx = 0.5f, dz = 0.468f;
    for (int k = -1; k <= 1; k += 2) {
        int first = m->count;
        float x0 = k > 0 ? dx : dx - 0.2f;
        mesh_box(m, x0, 0.05f, dz, x0 + 0.2f, 0.5f, dz + 0.016f, 0x8a4626, 0x8a4626);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 2; i++) {
            mesh_box(m, x0 + 0.01f, 0.13f + 0.24f * i, dz + 0.016f, x0 + 0.19f, 0.16f + 0.24f * i, dz + 0.024f, 0x4a2a18, 0x5a3420);
        }
        for (int i = 1; i < 5; i++) {
            mesh_box(m, x0 + 0.04f * i - 0.002f, 0.05f, dz + 0.016f, x0 + 0.04f * i + 0.002f, 0.5f, dz + 0.018f, 0x5a2c18, 0x5a2c18);
        }
        mesh_set_detail(m, old);
        // hinged at the jamb, swinging outwards
        mesh_rotate(m, first, -k * open * 1.9f, dx + k * 0.2f, dz);
    }
    if (!working) {
        return;
    }
    if (open > 0.02f) {
        // a table with a chair on it comes to the doorway
        float out = models_ease(t, 0.58f, 0.7f) - models_ease(t, 0.8f, 0.9f);
        float z = dz - 0.06f + 0.17f * out;
        color_t w = 0xa8622e;
        mesh_box(m, dx - 0.13f, 0.15f, z - 0.07f, dx + 0.13f, 0.175f, z + 0.07f, w, 0xc07a3c);
        for (int i = 0; i < 4; i++) {
            post(m, dx + ((i & 1) ? 0.11f : -0.11f), z + ((i & 2) ? 0.05f : -0.05f), 0.01f, 0.15f, 0.012f, w);
        }
        mesh_box(m, dx - 0.05f, 0.24f, z - 0.04f, dx + 0.05f, 0.255f, z + 0.04f, w, 0xd08a48);
        mesh_box(m, dx - 0.05f, 0.255f, z - 0.045f, dx + 0.05f, 0.4f, z - 0.03f, w, w);
        for (int i = 0; i < 4; i++) {
            post(m, dx + ((i & 1) ? 0.04f : -0.04f), z + ((i & 2) ? 0.03f : -0.03f), 0.175f, 0.24f, 0.008f, w);
        }
    }
    // the bow saw on the boards of the trestle
    float s = t < 0.56f ? 0.07f * sinf(2 * PI_F * t / 0.14f) : 0;
    const float y = 0.31f - (t < 0.56f ? 0.05f * t / 0.56f : 0.05f * (1 - models_ease(t, 0.7f, 0.95f))), z = 0.86f, x = 1.53f + s;
    beam(m, v3(x - 0.17f, y, z), v3(x + 0.17f, y, z), 0.008f, 0.03f, 0xd0d4d8);
    beam(m, v3(x - 0.17f, y - 0.02f, z), v3(x - 0.19f, y + 0.2f, z), 0.02f, 0.02f, 0xa8622e);
    beam(m, v3(x + 0.17f, y - 0.02f, z), v3(x + 0.19f, y + 0.2f, z), 0.02f, 0.02f, 0xa8622e);
    beam(m, v3(x - 0.18f, y + 0.1f, z), v3(x + 0.18f, y + 0.1f, z), 0.018f, 0.018f, 0xc07a3c);
    beam(m, v3(x - 0.19f, y + 0.19f, z), v3(x + 0.19f, y + 0.19f, z), 0.008f, 0.008f, 0xe0d4b0);
}

static void pottery_workshop_moving(mesh *m, int state, float t)
{
    if (state & 2) {
        raw_material(m, RESOURCE_CLAY, 13u);
    }
    // a painted pot on the wheel
    const float x = 1.3f, z = 0.36f, y = 0.45f;
    static const float R[7] = { 0.065f, 0.105f, 0.125f, 0.115f, 0.08f, 0.07f, 0.115f };
    static const float Y[7] = { 0, 0.05f, 0.11f, 0.17f, 0.22f, 0.26f, 0.32f };
    float dr[] = { 0.13f, 0.13f };
    float dh[] = { 0, 0.02f };
    shape_lathe(m, x, y, z, dr, dh, 2, 16, 0x6a5a4a, 3);
    int working = state & MODEL_WORKING, first = m->count;
    const int n = 16;
    for (int k = 0; k < 6; k++) {
        for (int i = 0; i < n; i++) {
            float a0 = 2 * PI_F * i / n, a1 = 2 * PI_F * (i + 1) / n;
            // zigzags in red and blue on white
            color_t c = k == 1 || k == 3 ? (i % 4 ? 0xc0302a : 0xf0ece4) : (k == 2 && (i & 3) < 2 ? 0x2a50b0 : (k == 4 && (i & 1) ? 0x4a78d0 : 0xf6f4f0));
            vec3 p00 = v3(x + R[k] * cosf(a0), y + 0.02f + Y[k], z + R[k] * sinf(a0));
            vec3 p01 = v3(x + R[k] * cosf(a1), y + 0.02f + Y[k], z + R[k] * sinf(a1));
            vec3 p10 = v3(x + R[k + 1] * cosf(a0), y + 0.02f + Y[k + 1], z + R[k + 1] * sinf(a0));
            vec3 p11 = v3(x + R[k + 1] * cosf(a1), y + 0.02f + Y[k + 1], z + R[k + 1] * sinf(a1));
            float dy = (R[k] - R[k + 1]) / (Y[k + 1] - Y[k]);
            vec3 n0 = v3_normalize(v3(cosf(a0), dy, sinf(a0))), n1 = v3_normalize(v3(cosf(a1), dy, sinf(a1)));
            mesh_quad_smooth(m, p00, p01, p11, p10, n0, n1, n1, n0, c);
        }
    }
    mesh_rotate(m, first, working ? 2 * PI_F * t : 0, x, z);
    disc(m, x, z, 0.1f, 0.1f, y + 0.325f, 12, 0xd8d0c8);
    disc(m, x, z, 0.06f, 0.06f, y + 0.327f, 12, 0x3a2a22);
    if (working) {
        // the fire in the mouth of the kiln
        models_flames(m, 0.72f, 0.035f, 0.6f, 0.07f, 0.2f, t);
    }
}

static void market_moving(mesh *m, int state, float t)
{
    // the sheet over the stall, striped in green and red, ripples in the wind
    static const color_t STRIPE[5] = { 0x4f8a36, 0x4f8a36, 0xe04428, 0x5a9a3e, 0x5a9a3e };
    const int rows = 8;
    const float amp = state & MODEL_WORKING ? 0.02f : 0.006f;
    for (int i = 0; i < 5; i++) {
        for (int k = 0; k < rows; k++) {
            vec3 p[4];
            for (int q = 0; q < 4; q++) {
                float u = (i + (q == 1 || q == 2)) / 5.0f, v = (k + (q > 1)) / (float) rows;
                float lift = amp * sinf(2 * PI_F * (v * 1.6f - t + 0.25f * u)) * (0.35f + u);
                p[q] = v3(1.2f + 0.28f * u, 0.47f - 0.05f * u - 0.03f * v + lift, 0.1f + 0.64f * v);
            }
            mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(1.3f, -1, 0.4f), PATTERN_COLOR(PATTERN_CLOTH, STRIPE[i]));
            mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(1.3f, 2, 0.4f), color_scale(STRIPE[i], 0.6f));
        }
    }
    // its hanging edge
    for (int k = 0; k < rows; k++) {
        float v0 = k / (float) rows, v1 = (k + 1) / (float) rows;
        float y0 = 0.42f - 0.03f * v0 + 1.35f * amp * sinf(2 * PI_F * (v0 * 1.6f - t + 0.25f));
        float y1 = 0.42f - 0.03f * v1 + 1.35f * amp * sinf(2 * PI_F * (v1 * 1.6f - t + 0.25f));
        vec3 a = v3(1.48f, y0, 0.1f + 0.64f * v0), b = v3(1.48f, y1, 0.1f + 0.64f * v1);
        color_t c = k & 1 ? 0xe04428 : 0x4f8a36;
        mesh_quad_out(m, a, b, v3(1.485f, y1 - 0.05f, b.z), v3(1.485f, y0 - 0.05f, a.z), v3(0, 0.4f, 0.4f), c);
        mesh_quad_out(m, a, b, v3(1.485f, y1 - 0.05f, b.z), v3(1.485f, y0 - 0.05f, a.z), v3(3, 0.4f, 0.4f), color_scale(c, 0.6f));
    }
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

static void dock_moving(mesh *m, int state, float t)
{
    const float top = 0.12f;
    float up = state & MODEL_WORKING ? models_swing(t) : 0.35f;
    int crane = m->count;
    treadwheel_crane(m, 2.42f, 0.5f, top, 1.25f, up * 5.0f, up, 0.06f + 0.62f * up);
    mesh_turn(m, crane, 1, 2.42f, 0.5f);
    // dockers without work sit on the quay
    static const float X[3] = { 2.02f, 2.3f, 2.52f }, Z[3] = { 1.08f, 1.24f, 1.06f }, H[3] = { 1.1f, -2.6f, -1.2f };
    for (int i = 0; i < (state >> 1) && i < 3; i++) {
        person_idler(m, X[i], top, Z[i], 0.42f, H[i], 0xf4f0e8);
    }
}

void models_industry_moving(mesh *out, const building *b, int state, float t)
{
    switch (b->type) {
        case BUILDING_MARBLE_QUARRY: marble_quarry_moving(out, t); break;
        case BUILDING_IRON_MINE: if (state & MODEL_WORKING) iron_mine_moving(out, t); break;
        case BUILDING_CLAY_PIT: if (state & MODEL_WORKING) clay_pit_moving(out, t); break;
        case BUILDING_TIMBER_YARD: if (state & MODEL_WORKING) timber_yard_moving(out, t); break;
        case BUILDING_WINE_WORKSHOP: wine_workshop_moving(out, state, t); break;
        case BUILDING_OIL_WORKSHOP: oil_workshop_moving(out, state, t); break;
        case BUILDING_WEAPONS_WORKSHOP: weapons_workshop_moving(out, state, t); break;
        case BUILDING_FURNITURE_WORKSHOP: furniture_workshop_moving(out, state, t); break;
        case BUILDING_POTTERY_WORKSHOP: pottery_workshop_moving(out, state, t); break;
        case BUILDING_MARKET: market_moving(out, state, t); break;
        case BUILDING_GRANARY: granary_moving(out, state, t); break;
        case BUILDING_WAREHOUSE: warehouse_moving(out, state, t); break;
        case BUILDING_DOCK: dock_moving(out, state, t); break;
        default: break;
    }
}
