// Farms, raw materials, workshops, market, granary, warehouse, docks and shipyards

#include "models_internal.h"

#define PI_F 3.14159265f

// ---------------------------------------------------------------------------------------------
// Small helpers

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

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

static void windows_on(mesh *m, float x0, float z0, float x1, float z1, shape_face face, float y, int n,
    float w, float h, color_t shutter)
{
    for (int i = 0; i < n; i++) {
        float t = (i + 0.5f) / n;
        window(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, y, w, h, face, shutter);
    }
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

/** Inner faces of four walls (seen from inside a courtyard) */
static void walls_inner(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, color_t c)
{
    mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y1, z0), v3(x0, y1, z0), v3(0, 0, z0 - 1), c);
    mesh_quad_out(m, v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1), v3(0, 0, z1 + 1), c);
    mesh_quad_out(m, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), v3(x0 - 1, 0, 0), c);
    mesh_quad_out(m, v3(x1, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x1, y1, z0), v3(x1 + 1, 0, 0), c);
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

/** Wooden fence with posts and two rails */
static void fence(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c)
{
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    int n = (int) (len / 0.32f) + 1;
    if (n < 2) {
        n = 2;
    }
    color_t dark = color_scale(c, 0.82f);
    for (int i = 0; i < n; i++) {
        float t = (float) i / (n - 1);
        post(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, 0, h, 0.009f, dark);
    }
    float hx = fabsf(x1 - x0) > fabsf(z1 - z0) ? 0 : 0.005f, hz = hx > 0 ? 0 : 0.005f;
    for (int r = 0; r < 2; r++) {
        float y = h * (r ? 0.82f : 0.42f);
        mesh_box(m, fminf(x0, x1) - hx, y - 0.007f, fminf(z0, z1) - hz, fmaxf(x0, x1) + hx, y + 0.007f, fmaxf(z0, z1) + hz,
            c, c);
    }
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

/** Two-wheeled cart, along x or z, optionally loaded */
static void cart_at(mesh *m, float x, float z, int along_z, color_t load, int load_kind)
{
    float hl = 0.12f, hw = 0.065f;
    float lx = along_z ? hw : hl, lz = along_z ? hl : hw;
    mesh_box(m, x - lx, 0.075f, z - lz, x + lx, 0.1f, z + lz, WOOD_DARK, WOOD);
    int old = mesh_set_detail(m, 1);
    // side boards
    if (along_z) {
        mesh_box(m, x - lx, 0.1f, z - lz, x - lx + 0.012f, 0.14f, z + lz, WOOD, WOOD);
        mesh_box(m, x + lx - 0.012f, 0.1f, z - lz, x + lx, 0.14f, z + lz, WOOD, WOOD);
        beam(m, v3(x - 0.04f, 0.085f, z + lz), v3(x - 0.04f, 0.05f, z + lz + 0.14f), 0.012f, 0.012f, WOOD_DARK);
        beam(m, v3(x + 0.04f, 0.085f, z + lz), v3(x + 0.04f, 0.05f, z + lz + 0.14f), 0.012f, 0.012f, WOOD_DARK);
    } else {
        mesh_box(m, x - lx, 0.1f, z - lz, x + lx, 0.14f, z - lz + 0.012f, WOOD, WOOD);
        mesh_box(m, x - lx, 0.1f, z + lz - 0.012f, x + lx, 0.14f, z + lz, WOOD, WOOD);
        beam(m, v3(x + lx, 0.085f, z - 0.04f), v3(x + lx + 0.14f, 0.05f, z - 0.04f), 0.012f, 0.012f, WOOD_DARK);
        beam(m, v3(x + lx, 0.085f, z + 0.04f), v3(x + lx + 0.14f, 0.05f, z + 0.04f), 0.012f, 0.012f, WOOD_DARK);
    }
    mesh_set_detail(m, old);
    // wheels
    for (int s = -1; s <= 1; s += 2) {
        vec3 c = along_z ? v3(x + s * (hw + 0.018f), 0.065f, z) : v3(x, 0.065f, z + s * (hw + 0.018f));
        wheel(m, c, !along_z, 0.065f, 0.018f, WOOD_DARK);
    }
    if (load_kind == 1) {
        lump(m, x, 0.1f, z, lx * 0.95f, 0.09f, lz * 0.95f, load, (unsigned int) (x * 100 + z * 10));
    } else if (load_kind == 2) {
        sack(m, x - (along_z ? 0 : 0.05f), z - (along_z ? 0.05f : 0), 0.1f, 0.08f, load);
        sack(m, x + (along_z ? 0 : 0.05f), z + (along_z ? 0.05f : 0), 0.1f, 0.08f, load);
    }
}

/** Cheap column: plain shaft with a square base and capital */
static void cart(mesh *m, float x, float z, float y, int along_z, color_t load, int load_kind)
{
    if (y == 0) {
        cart_at(m, x, z, along_z, load, load_kind);
        return;
    }
    mesh tmp;
    mesh_init(&tmp);
    cart_at(&tmp, x, z, along_z, load, load_kind);
    mesh_append(m, &tmp, 0, y, 0);
    mesh_free(&tmp);
}

static void column(mesh *m, float x, float z, float y0, float y1, float r, color_t c)
{
    tube(m, v3(x, y0, z), v3(x, y1, z), r, r * 0.85f, 6, c, 0, 0);
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x, z, r * 1.35f, r * 1.35f, y1 - 0.018f, y1, color_scale(c, 0.92f), c);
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
        case RESOURCE_WINE:
        case RESOURCE_OIL: {
            color_t clay = resource == RESOURCE_WINE ? 0x9a5e3c : 0xb88a4a;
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

static void wheat_field(mesh *m, int ax, float u0, float u1, float w0, float w1, float g, unsigned int seed)
{
    const int rows = 7;
    float h = 0.03f + 0.13f * g;
    color_t foot = color_mix(0x4e6e2a, 0x8a6a2a, g);
    color_t stalk = color_mix(0x74a040, 0xd0aa48, g);
    color_t top = color_mix(0x86ac48, 0xe2c25e, g);
    color_t head = color_mix(0x9cb050, 0xf0d470, g);
    float pitch = (w1 - w0) / rows;
    float bw = pitch * 0.3f, tw = pitch * 0.42f;
    for (int r = 0; r < rows; r++) {
        float w = w0 + pitch * (r + 0.5f);
        float y1 = 0.012f + h * (0.92f + 0.14f * rnd(seed, r));
        float ua = u0 + 0.025f, ub = u1 - 0.025f;
        color_t st = color_vary(stalk, seed + r, 0.04f);
        vec3 in = fp(ax, (ua + ub) / 2, y1 * 0.5f, w);
        for (int side = 0; side < 2; side++) {
            float sb = side ? bw : -bw, st_w = side ? tw : -tw;
            quad_grad(m, fp(ax, ua, 0.012f, w + sb), fp(ax, ub, 0.012f, w + sb), fp(ax, ub, y1, w + st_w),
                fp(ax, ua, y1, w + st_w), in, foot, foot, st, st);
        }
        mesh_quad_out(m, fp(ax, ua, y1, w - tw), fp(ax, ub, y1, w - tw), fp(ax, ub, y1, w + tw), fp(ax, ua, y1, w + tw),
            in, color_vary(top, seed + r + 9, 0.03f));
        for (int e = 0; e < 2; e++) {
            float u = e ? ub : ua;
            quad_grad(m, fp(ax, u, 0.012f, w - bw), fp(ax, u, 0.012f, w + bw), fp(ax, u, y1, w + tw), fp(ax, u, y1, w - tw),
                in, foot, foot, st, st);
        }
        if (g < 0.35f) {
            continue;
        }
        // ears of wheat bristling along both edges
        int old = mesh_set_detail(m, 1);
        const int n = 8;
        float len = ub - ua;
        for (int side = 0; side < 2; side++) {
            float sw = side ? tw : -tw;
            for (int i = 0; i < n; i++) {
                float ta = ua + len * i / n, tb = ua + len * (i + 1) / n;
                float um = (ta + tb) / 2 + (rnd(seed, r * 20 + i + side * 9) - 0.5f) * 0.02f;
                float yt = y1 + (0.03f + 0.025f * rnd(seed, r * 31 + i + side * 5)) * g;
                mesh_tri_out(m, fp(ax, ta, y1 - 0.02f, w + sw), fp(ax, tb, y1 - 0.02f, w + sw),
                    fp(ax, um, yt, w + sw * 1.25f), fp(ax, um, y1 - 0.02f, w), (i & 1) ? head : color_scale(head, 0.88f));
            }
        }
        mesh_set_detail(m, old);
    }
    if (g > 0.5f) {
        // a few poppies
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 2; i++) {
            float u = u0 + 0.1f + (u1 - u0 - 0.2f) * rnd(seed, 70 + i);
            float w = w0 + pitch * (1.0f + 2 * i + 2 * (int) (rnd(seed, 80 + i) * 2));
            vec3 p = fp(ax, u, h + 0.03f, w);
            gem(m, p.x, p.y, p.z, 0.014f, 0.009f, FLOWER_RED);
        }
        mesh_set_detail(m, old);
    }
}

static void vegetable_field(mesh *m, int ax, float u0, float u1, float w0, float w1, float g, unsigned int seed)
{
    const int beds = 4, plants = 6;
    float s = 0.35f + 0.65f * g;
    for (int r = 0; r < beds; r++) {
        float w = w0 + (w1 - w0) * (r + 0.5f) / beds;
        row_prism(m, ax, u0 + 0.03f, u1 - 0.03f, w, 0.012f, 0.034f, 0.08f, 0.066f, 0x584028, 0x5e4630);
        int kind = (int) ((hash(seed + r * 7) >> 4) % 4);
        for (int i = 0; i < plants; i++) {
            float u = u0 + 0.03f + (u1 - u0 - 0.06f) * (i + 0.5f) / plants;
            float jw = (rnd(seed, r * 10 + i) - 0.5f) * 0.02f;
            vec3 p = fp(ax, u, 0.034f, w + jw);
            unsigned int ps = seed + (unsigned int) (r * 10 + i);
            switch (kind) {
                case 0: // cabbages
                    gem(m, p.x, p.y + 0.03f * s, p.z, 0.058f * s, 0.036f * s, color_vary(0x7aae5a, ps, 0.07f));
                    break;
                case 1: // lettuce
                    gem(m, p.x, p.y + 0.024f * s, p.z, 0.05f * s, 0.03f * s, color_vary(0xa2cc62, ps, 0.07f));
                    break;
                case 2: // leeks
                    mesh_cone(m, p.x, p.z, 0.034f * s, p.y, p.y + 0.12f * s, 5, color_vary(0x5f9a3a, ps, 0.07f));
                    break;
                default: // red cabbage
                    gem(m, p.x, p.y + 0.028f * s, p.z, 0.054f * s, 0.034f * s, color_vary(0x7a3e62, ps, 0.07f));
                    break;
            }
        }
    }
    // bean poles
    if (g > 0.3f) {
        int old = mesh_set_detail(m, 1);
        float u = u0 + (u1 - u0) * (0.3f + 0.4f * rnd(seed, 5));
        float w = w0 + (w1 - w0) * (((hash(seed) >> 3) & 1) ? 0.375f : 0.625f);
        vec3 top = fp(ax, u, 0.2f * s + 0.06f, w);
        for (int i = 0; i < 3; i++) {
            float a = 2 * PI_F * (float) i / 3;
            vec3 f = fp(ax, u + 0.06f * cosf(a), 0.03f, w + 0.06f * sinf(a));
            beam(m, f, top, 0.008f, 0.008f, WOOD);
        }
        gem(m, top.x, top.y - 0.08f * s, top.z, 0.055f * s, 0.08f * s, 0x4f8a36);
        mesh_set_detail(m, old);
    }
}

static void fruit_tree(mesh *m, float x, float z, float s, color_t leaf, color_t fruit, int fruits, unsigned int seed)
{
    tube(m, v3(x, 0.01f, z), v3(x + (rnd(seed, 1) - 0.5f) * 0.03f, 0.1f * s, z), 0.02f * s, 0.014f * s, 4,
        WOOD_DARK, 0, 0);
    float pr[] = { 0, 0.12f * s, 0.145f * s, 0.105f * s, 0 };
    float ph[] = { 0, 0.05f * s, 0.12f * s, 0.2f * s, 0.25f * s };
    shape_lathe(m, x, 0.08f * s, z, pr, ph, 5, 5, leaf, 0);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < fruits; i++) {
        float a = 2 * PI_F * ((float) i + 0.6f * rnd(seed, i + 5)) / fruits + 0.4f;
        float y = 0.08f * s + (0.1f + 0.08f * rnd(seed, i + 9)) * s;
        gem(m, x + cosf(a) * 0.135f * s, y, z + sinf(a) * 0.135f * s, 0.024f, 0.022f, fruit);
    }
    mesh_set_detail(m, old);
}

static void olive_tree(mesh *m, float x, float z, float s, color_t leaf, int fruits, unsigned int seed)
{
    float lx = (rnd(seed, 1) - 0.5f) * 0.06f, lz = (rnd(seed, 2) - 0.5f) * 0.06f;
    vec3 knee = v3(x + lx, 0.06f * s, z + lz);
    tube(m, v3(x, 0.01f, z), knee, 0.024f * s, 0.018f * s, 4, 0x6a5a48, 0, 0);
    tube(m, knee, v3(x - lx * 0.5f, 0.12f * s, z - lz * 0.5f), 0.018f * s, 0.012f * s, 4, 0x6a5a48, 0, 0);
    float pr[] = { 0, 0.14f * s, 0.16f * s, 0.1f * s, 0 };
    float ph[] = { 0, 0.035f * s, 0.08f * s, 0.14f * s, 0.17f * s };
    shape_lathe(m, x - lx * 0.3f, 0.1f * s, z - lz * 0.3f, pr, ph, 5, 5, leaf, 0);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < fruits; i++) {
        float a = 2 * PI_F * ((float) i + rnd(seed, i + 5)) / fruits;
        gem(m, x + cosf(a) * 0.155f * s, 0.15f * s, z + sinf(a) * 0.155f * s, 0.012f, 0.014f, 0x3a3a2a);
    }
    mesh_set_detail(m, old);
}

static void vines_field(mesh *m, int ax, float u0, float u1, float w0, float w1, float g, unsigned int seed)
{
    const int rows = 3;
    float top = 0.09f + 0.12f * (0.25f + 0.75f * g);
    for (int r = 0; r < rows; r++) {
        float w = w0 + (w1 - w0) * (r + 0.5f) / rows;
        float ua = u0 + 0.05f, ub = u1 - 0.05f;
        for (int i = 0; i < 3; i++) {
            vec3 p = fp(ax, ua + (ub - ua) * i / 2, 0, w);
            post(m, p.x, p.z, 0, 0.25f, 0.011f, WOOD);
        }
        int old = mesh_set_detail(m, 1);
        beam(m, fp(ax, ua, 0.24f, w), fp(ax, ub, 0.24f, w), 0.006f, 0.006f, 0x5a4a3a);
        mesh_set_detail(m, old);
        // leafy canopy in two bays between the posts
        for (int b = 0; b < 2; b++) {
            float a = ua + (ub - ua) * b / 2 + 0.018f, e = ua + (ub - ua) * (b + 1) / 2 - 0.018f;
            row_prism(m, ax, a, e, w, 0.06f, top, 0.028f, 0.05f, color_vary(0x4a7a2e, seed + r * 2 + b, 0.07f),
                color_vary(0x5e9038, seed + r * 2 + b + 3, 0.07f));
        }
        if (g > 0.45f) {
            old = mesh_set_detail(m, 1);
            for (int i = 0; i < 5; i++) {
                float u = ua + (ub - ua) * (i + 0.5f) / 5 + (rnd(seed, r * 9 + i) - 0.5f) * 0.03f;
                float side = (i & 1) ? 0.036f : -0.036f;
                vec3 p = fp(ax, u, 0.065f, w + side);
                mesh_cone(m, p.x, p.z, 0.03f, p.y + 0.01f, p.y - 0.05f, 5, color_mix(0x6a8a3a, 0x6a2a70, g));
            }
            mesh_set_detail(m, old);
        }
    }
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

static void pig_sty(mesh *m, float x0, float z0, float x1, float z1, float g, unsigned int seed, int index)
{
    mesh_flat(m, x0, z0, x1, z1, 0.012f, 0x6a4c30);
    float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
    disc(m, cx + (rnd(seed, 1) - 0.5f) * 0.3f, cz + (rnd(seed, 2) - 0.5f) * 0.3f, 0.14f, 0.1f, 0.015f, 7, 0x4e3a26);
    // low stone wall
    shape_low_wall(m, x0, z0, x1, z1, 0, 0.07f, 0.03f, color_vary(STONE, seed, 0.05f));
    // shelter in a corner
    int corner = (int) (hash(seed + 3) & 3);
    float sx0 = (corner & 1) ? x1 - 0.36f : x0 + 0.03f, sz0 = (corner & 2) ? z1 - 0.32f : z0 + 0.03f;
    float sx1 = sx0 + 0.33f, sz1 = sz0 + 0.29f;
    shape_face low = (corner & 2) ? FACE_NORTH : FACE_SOUTH;
    mesh_box(m, sx0, 0, (corner & 2) ? sz1 - 0.025f : sz0, sx1, 0.2f, (corner & 2) ? sz1 : sz0 + 0.025f,
        color_vary(WOOD, seed + 5, 0.06f), WOOD);
    lean_to(m, sx0 - 0.01f, sz0 - 0.01f, sx1 + 0.01f, sz1 + 0.01f, 0.21f, 0.15f, low,
        color_vary(THATCH, seed + 4, 0.06f), WOOD_DARK, 2);
    // trough
    float tx = (corner & 1) ? x0 + 0.2f : x1 - 0.2f;
    float tz = (corner & 2) ? z0 + 0.1f : z1 - 0.1f;
    mesh_box_c(m, tx, tz, 0.11f, 0.03f, 0, 0.05f, WOOD_DARK, 0x7a6a4a);
    // pigs
    int count = g < 0.2f ? 0 : (g < 0.6f ? 1 : 1 + (int) ((hash(seed + 11) >> 5) & 1));
    for (int i = 0; i < count; i++) {
        float px = cx + (i ? 0.16f : -0.06f) + (rnd(seed, 20 + i) - 0.5f) * 0.1f;
        float pz = cz + (i ? -0.12f : 0.12f) + (rnd(seed, 30 + i) - 0.5f) * 0.08f;
        color_t c = ((hash(seed + 17 + i) & 7) == 0) ? 0x7a5446 : color_vary(0xe0a8a0, seed + i, 0.05f);
        pig(m, px, pz, (int) ((hash(seed + i) >> 2) & 1), ((index + i) & 1) ? 1 : -1, 0.7f + 0.35f * g, c);
    }
}

static void farmstead(mesh *m, int type, unsigned int seed)
{
    color_t wall = color_vary(PLASTER_WARM, seed, 0.05f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.07f);
    color_t shutter = color_vary(0x6a5a34, seed + 2, 0.08f);
    mesh_flat(m, 0.05f, 0.05f, 1.95f, 1.95f, 0.008f, DIRT);
    // farmhouse
    block(m, 0.14f, 0.14f, 1.16f, 0.76f, 0, 0.32f, wall, roof, SHAPE_ROOF_GABLE_X, 0.24f);
    entry(m, 0.4f, 0.76f, 0.09f, 0.16f, FACE_SOUTH, 0, WOOD_DARK);
    windows_on(m, 0.6f, 0.76f, 1.16f, 0.76f, FACE_SOUTH, 0.14f, 2, 0.065f, 0.09f, shutter);
    window(m, 0.65f, 0.14f, 0.14f, 0.065f, 0.09f, FACE_NORTH, 0);
    window(m, 0.14f, 0.45f, 0.14f, 0.065f, 0.09f, FACE_WEST, shutter);
    mesh_box(m, 0.88f, 0.3f, 0.32f, 0.97f, 0.68f, 0.41f, STONE, STONE_DARK);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, 0.87f, 0.68f, 0.31f, 0.98f, 0.70f, 0.42f, STONE_DARK, 0x3a3430);
    mesh_set_detail(m, old);
    // vine pergola in front of the door
    lean_to(m, 0.2f, 0.77f, 0.98f, 1.0f, 0.27f, 0.22f, FACE_SOUTH, color_vary(0x5e8a3a, seed + 6, 0.06f), WOOD, 3);
    // barn
    color_t barn_wall = color_vary(WOOD, seed + 3, 0.06f);
    block(m, 1.32f, 0.14f, 1.86f, 1.18f, 0, 0.28f, barn_wall, color_vary(THATCH, seed + 4, 0.06f),
        SHAPE_ROOF_GABLE_Z, 0.22f);
    wquad(m, 1.32f, 0.64f, FACE_WEST, -0.13f, 0.13f, 0.05f, 0.25f, 0.004f, 0x2a2018);
    old = mesh_set_detail(m, 1);
    wbox(m, 1.32f, 0.64f, FACE_WEST, -0.26f, -0.135f, 0.05f, 0.25f, 0, 0.012f, WOOD_DARK, WOOD_DARK);
    wbox(m, 1.32f, 0.64f, FACE_WEST, 0.135f, 0.26f, 0.05f, 0.25f, 0, 0.012f, WOOD_DARK, WOOD_DARK);
    mesh_set_detail(m, old);
    wquad(m, 1.59f, 1.18f, FACE_SOUTH, -0.05f, 0.05f, 0.31f, 0.39f, 0.004f, 0x2a2018);
    // hay bales by the barn door
    mesh_box(m, 1.16f, 0, 0.98f, 1.28f, 0.07f, 1.08f, 0xb89a58, THATCH);
    old = mesh_set_detail(m, 1);
    mesh_box(m, 1.18f, 0.07f, 1.0f, 1.28f, 0.13f, 1.07f, 0xb89a58, THATCH);
    mesh_set_detail(m, old);
    // well with a little roof
    {
        float pr[] = { 0.09f, 0.09f, 0.072f, 0.072f };
        float ph[] = { 0, 0.1f, 0.1f, 0.07f };
        shape_lathe(m, 0.42f, 0, 1.42f, pr, ph, 4, 7, color_vary(STONE, seed + 7, 0.04f), 0);
        disc(m, 0.42f, 1.42f, 0.072f, 0.072f, 0.07f, 7, WATER);
        old = mesh_set_detail(m, 1);
        post(m, 0.33f, 1.42f, 0.1f, 0.28f, 0.01f, WOOD_DARK);
        post(m, 0.51f, 1.42f, 0.1f, 0.28f, 0.01f, WOOD_DARK);
        mesh_box(m, 0.32f, 0.23f, 1.41f, 0.52f, 0.25f, 1.43f, WOOD, WOOD);
        mesh_gable_roof(m, 0.3f, 1.33f, 0.54f, 1.51f, 0.28f, 0.07f, 0, roof, WOOD_DARK);
        mesh_set_detail(m, old);
    }
    // trough and haystacks
    mesh_box(m, 0.6f, 0, 1.1f, 0.84f, 0.06f, 1.17f, STONE, STONE);
    old = mesh_set_detail(m, 1);
    mesh_flat(m, 0.615f, 1.112f, 0.825f, 1.158f, 0.062f, WATER);
    mesh_set_detail(m, old);
    {
        float pr[] = { 0.15f, 0.16f, 0.11f, 0 };
        float ph[] = { 0, 0.08f, 0.2f, 0.27f };
        shape_lathe(m, 1.05f, 0, 1.58f, pr, ph, 4, 7, color_vary(THATCH, seed + 8, 0.05f), 0);
        float pr2[] = { 0.1f, 0.07f, 0 };
        float ph2[] = { 0, 0.12f, 0.17f };
        shape_lathe(m, 1.34f, 0, 1.75f, pr2, ph2, 3, 6, color_vary(THATCH, seed + 9, 0.05f), 0);
    }
    // cart by the barn, loaded by the kind of farm
    switch (type) {
        case BUILDING_WHEAT_FARM:
            cart(m, 1.66f, 1.5f, 0, 1, 0xcdb27a, 2);
            break;
        case BUILDING_PIG_FARM:
            cart(m, 1.66f, 1.5f, 0, 1, THATCH, 1);
            break;
        default:
            cart(m, 1.66f, 1.5f, 0, 1, 0, 0);
            {
                int res = type == BUILDING_VEGETABLE_FARM ? RESOURCE_VEGETABLES : type == BUILDING_FRUIT_FARM ? RESOURCE_FRUIT :
                    type == BUILDING_OLIVE_FARM ? RESOURCE_OLIVES : RESOURCE_VINES;
                old = mesh_set_detail(m, 1);
                basket(m, 1.66f, 1.45f, 0.1f, 0.04f, 0.035f, resource_color(res));
                basket(m, 1.66f, 1.56f, 0.1f, 0.04f, 0.035f, resource_color(res));
                mesh_set_detail(m, old);
            }
            break;
    }
    // chickens and fences
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 2; i++) {
        float x = 0.7f + 0.25f * rnd(seed, 40 + i), z = 1.35f + 0.3f * rnd(seed, 50 + i);
        gem(m, x, 0.035f, z, 0.024f, 0.024f, i ? 0x9a5a2a : 0xece4d4);
    }
    fence(m, 1.93f, 1.28f, 1.93f, 1.93f, 0.11f, WOOD);
    fence(m, 0.07f, 1.93f, 0.82f, 1.93f, 0.11f, WOOD);
    fence(m, 1.14f, 1.93f, 1.93f, 1.93f, 0.11f, WOOD);
    fence(m, 0.07f, 1.0f, 0.07f, 1.93f, 0.11f, WOOD);
    mesh_set_detail(m, old);
}

static void farm(mesh *m, const building *b)
{
    float g = clampf(b->data.industry.progress / 200.0f, 0, 1);
    unsigned int seed = (unsigned int) b->id;
    // the farmstead fills the 2x2 corner, as in the game; fields on the other five tiles
    farmstead(m, b->type, seed);
    for (int ty = 0; ty < 3; ty++) {
        for (int tx = 0; tx < 3; tx++) {
            if (tx < 2 && ty < 2) {
                continue;
            }
            unsigned int ts = seed * 7u + (unsigned int) (tx * 3 + ty) * 131u;
            float x0 = tx + 0.04f, z0 = ty + 0.04f, x1 = tx + 0.96f, z1 = ty + 0.96f;
            int ax = (tx + ty) & 1;
            float u0 = ax ? x0 : z0, u1 = ax ? x1 : z1, w0 = ax ? z0 : x0, w1 = ax ? z1 : x1;
            switch (b->type) {
                case BUILDING_WHEAT_FARM:
                    mesh_flat(m, x0, z0, x1, z1, 0.012f, SOIL);
                    wheat_field(m, ax, u0, u1, w0, w1, g, ts);
                    break;
                case BUILDING_VEGETABLE_FARM:
                    mesh_flat(m, x0, z0, x1, z1, 0.012f, 0x7a6040);
                    vegetable_field(m, ax, u0, u1, w0, w1, g, ts);
                    break;
                case BUILDING_FRUIT_FARM:
                case BUILDING_OLIVE_FARM: {
                    int olive = b->type == BUILDING_OLIVE_FARM;
                    mesh_flat(m, x0, z0, x1, z1, 0.012f, olive ? 0x8e8a5a : 0x6e9443);
                    for (int i = 0; i < 4; i++) {
                        float x = x0 + (x1 - x0) * (0.25f + 0.5f * (i & 1)) + (rnd(ts, i) - 0.5f) * 0.05f;
                        float z = z0 + (z1 - z0) * (0.25f + 0.5f * (i >> 1)) + (rnd(ts, i + 4) - 0.5f) * 0.05f;
                        float s = 0.55f + 0.45f * g + 0.1f * rnd(ts, i + 8);
                        if (olive) {
                            olive_tree(m, x, z, s, color_vary(0x7f8f5f, ts + i, 0.06f), g > 0.6f ? 2 : 0, ts + i);
                        } else {
                            fruit_tree(m, x, z, s, color_vary(0x4f8a36, ts + i, 0.07f),
                                (i & 1) ? 0xd8602a : 0xe0a030, g > 0.55f ? 3 : 0, ts + i);
                        }
                    }
                    break;
                }
                case BUILDING_VINES_FARM:
                    mesh_flat(m, x0, z0, x1, z1, 0.012f, 0x8a7048);
                    vines_field(m, ax, u0, u1, w0, w1, g, ts);
                    break;
                case BUILDING_PIG_FARM:
                default:
                    pig_sty(m, x0, z0, x1, z1, g, ts, tx + ty);
                    break;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Raw materials

static void marble_quarry(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.04f, 0.04f, 1.96f, 1.96f, 0.008f, 0xc9c2b4);
    // three cut terraces stepping down from the north-west corner
    static const float EXT[3] = { 0.95f, 0.7f, 0.44f };
    static const float TOP[3] = { 0.15f, 0.3f, 0.45f };
    for (int k = 0; k < 3; k++) {
        float e = EXT[k] + (rnd(seed, k) - 0.5f) * 0.06f;
        float y0 = k ? TOP[k - 1] : 0, y1 = TOP[k];
        float end = 1.94f - 0.2f * k - 0.08f * rnd(seed, k + 5);
        color_t face = color_vary(MARBLE_SHADE, seed + k, 0.03f), cut = color_vary(MARBLE, seed + k + 3, 0.02f);
        mesh_box(m, 0.06f, y0, 0.06f, end, y1, e, face, cut);
        mesh_box(m, 0.06f, y0, e, e, y1, end, face, cut);
        // drill lines on the cut faces
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 3; i++) {
            float x = e + (end - e) * (i + 0.5f) / 3;
            mesh_quad(m, v3(x - 0.004f, y0 + 0.02f, e + 0.002f), v3(x + 0.004f, y0 + 0.02f, e + 0.002f),
                v3(x + 0.004f, y1 - 0.01f, e + 0.002f), v3(x - 0.004f, y1 - 0.01f, e + 0.002f), 0x9a958a);
            float z = e + (end - e) * (i + 0.5f) / 3;
            mesh_quad(m, v3(e + 0.002f, y0 + 0.02f, z + 0.004f), v3(e + 0.002f, y0 + 0.02f, z - 0.004f),
                v3(e + 0.002f, y1 - 0.01f, z - 0.004f), v3(e + 0.002f, y1 - 0.01f, z + 0.004f), 0x9a958a);
        }
        mesh_set_detail(m, old);
    }
    // weathered rock on top and on the outer edges
    lump(m, 0.25f, 0.45f, 0.25f, 0.2f, 0.12f, 0.18f, 0x9c988c, seed + 1);
    lump(m, 0.75f, 0.45f, 0.2f, 0.16f, 0.08f, 0.13f, 0x9c988c, seed + 2);
    lump(m, 0.2f, 0.45f, 0.75f, 0.13f, 0.09f, 0.16f, 0x9c988c, seed + 3);
    lump(m, 1.75f, 0.0f, 0.18f, 0.16f, 0.2f, 0.12f, 0xa29e92, seed + 4);
    lump(m, 0.18f, 0.0f, 1.75f, 0.12f, 0.18f, 0.16f, 0xa29e92, seed + 5);
    // a block half cut out of the lowest terrace
    mesh_flat(m, 1.16f, 0.74f, 1.44f, 0.9f, 0.153f, 0x8a857a);
    mesh_box(m, 1.18f, 0.15f, 0.76f, 1.42f, 0.24f, 0.88f, MARBLE_SHADE, MARBLE);
    // cut blocks on the floor, one on a sledge
    for (int i = 0; i < 4; i++) {
        float x = 1.05f + 0.25f * (i & 1) + 0.08f * rnd(seed, 10 + i), z = 1.3f + 0.3f * (i >> 1) + 0.06f * rnd(seed, 14 + i);
        float hx = 0.06f + 0.04f * rnd(seed, 18 + i), hz = 0.05f + 0.03f * rnd(seed, 22 + i);
        float h = 0.08f + 0.05f * rnd(seed, 26 + i);
        mesh_box_c(m, x, z, hx, hz, 0, h, color_vary(MARBLE_SHADE, seed + 30 + i, 0.03f), MARBLE);
        if (i == 1) {
            mesh_box_c(m, x, z, hx * 0.7f, hz * 0.8f, h, h + 0.07f, color_vary(MARBLE_SHADE, seed + 40, 0.03f), MARBLE);
        }
    }
    // sledge on rollers carrying a block
    log_z(m, 1.62f, 1.9f, 0.018f, 1.62f, 0.018f, WOOD);
    log_z(m, 1.62f, 1.9f, 0.018f, 1.82f, 0.018f, WOOD);
    mesh_box(m, 1.58f, 0.036f, 1.64f, 1.86f, 0.05f, 1.88f, WOOD_DARK, WOOD);
    mesh_box(m, 1.62f, 0.05f, 1.68f, 1.82f, 0.17f, 1.84f, MARBLE_SHADE, MARBLE);
    // sheerlegs lifting a block off the terrace
    vec3 apex = v3(1.02f, 0.76f, 1.02f);
    beam(m, v3(1.38f, 0, 1.12f), apex, 0.03f, 0.03f, WOOD);
    beam(m, v3(1.12f, 0, 1.38f), apex, 0.03f, 0.03f, WOOD);
    int old = mesh_set_detail(m, 1);
    beam(m, v3(1.3f, 0.2f, 1.13f), v3(1.13f, 0.2f, 1.3f), 0.018f, 0.018f, WOOD_DARK);
    beam(m, apex, v3(1.75f, 0, 1.45f), 0.006f, 0.006f, 0x8a7a5a);
    beam(m, apex, v3(1.02f, 0.42f, 1.02f), 0.006f, 0.006f, 0x8a7a5a);
    tube(m, v3(1.34f, 0.1f, 1.18f), v3(1.18f, 0.1f, 1.34f), 0.025f, 0.025f, 6, WOOD_DARK, WOOD, WOOD);
    beam(m, v3(1.31f, 0.1f, 1.31f), v3(1.38f, 0.1f, 1.38f), 0.01f, 0.01f, WOOD_DARK);
    mesh_set_detail(m, old);
    mesh_box_c(m, 1.02f, 1.02f, 0.07f, 0.06f, 0.32f, 0.42f, MARBLE_SHADE, MARBLE);
    // workers' hut
    color_t roof = color_vary(TERRACOTTA, seed + 9, 0.07f);
    block(m, 1.56f, 1.06f, 1.9f, 1.5f, 0, 0.22f, color_vary(PLASTER_WARM, seed + 8, 0.05f), roof, SHAPE_ROOF_GABLE_Z, 0.14f);
    entry(m, 1.56f, 1.3f, 0.08f, 0.14f, FACE_WEST, 0, WOOD_DARK);
}

static void iron_mine(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.04f, 0.04f, 1.96f, 1.96f, 0.008f, 0x8a8478);
    mound(m, 0.72f, 0.7f, 0.66f, 0.64f, 0.46f, 0x6e665c, seed);
    lump(m, 0.3f, 0.0f, 0.25f, 0.2f, 0.22f, 0.18f, 0x7a7266, seed + 1);
    lump(m, 1.2f, 0.0f, 0.2f, 0.18f, 0.16f, 0.14f, 0x746c60, seed + 2);
    // timbered adit in the side of the hill
    mesh_box(m, 0.56f, 0, 1.0f, 0.88f, 0.24f, 1.34f, 0x6e665c, 0x7a7266);
    wquad(m, 0.72f, 1.34f, FACE_SOUTH, -0.1f, 0.1f, 0, 0.18f, 0.004f, 0x141210);
    post(m, 0.6f, 1.36f, 0, 0.2f, 0.016f, WOOD_DARK);
    post(m, 0.84f, 1.36f, 0, 0.2f, 0.016f, WOOD_DARK);
    beam(m, v3(0.57f, 0.205f, 1.36f), v3(0.87f, 0.205f, 1.36f), 0.03f, 0.03f, WOOD_DARK);
    // rails and a cart full of ore
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float z = 1.42f + 0.11f * i;
        mesh_box(m, 0.62f, 0.008f, z, 0.82f, 0.018f, z + 0.03f, WOOD_DARK, WOOD);
    }
    beam(m, v3(0.66f, 0.022f, 1.36f), v3(0.66f, 0.022f, 1.94f), 0.01f, 0.01f, IRON);
    beam(m, v3(0.78f, 0.022f, 1.36f), v3(0.78f, 0.022f, 1.94f), 0.01f, 0.01f, IRON);
    mesh_set_detail(m, old);
    mesh_box(m, 0.64f, 0.05f, 1.55f, 0.8f, 0.14f, 1.75f, WOOD_DARK, WOOD_DARK);
    lump(m, 0.72f, 0.14f, 1.65f, 0.075f, 0.05f, 0.09f, 0x5a4a46, seed + 3);
    for (int i = 0; i < 4; i++) {
        wheel(m, v3((i & 1) ? 0.81f : 0.63f, 0.04f, (i & 2) ? 1.71f : 1.59f), 0, 0.035f, 0.016f, IRON);
    }
    // headframe over the shaft
    float sx = 1.42f, sz = 0.78f;
    mesh_box_c(m, sx, sz, 0.17f, 0.17f, 0, 0.06f, color_vary(STONE, seed + 4, 0.04f), STONE);
    mesh_flat(m, sx - 0.11f, sz - 0.11f, sx + 0.11f, sz + 0.11f, 0.062f, 0x141210);
    const float ft = 0.15f, tp = 0.07f, top = 0.5f;
    for (int i = 0; i < 4; i++) {
        float ox = (i & 1) ? 1 : -1, oz = (i & 2) ? 1 : -1;
        beam(m, v3(sx + ox * ft, 0.06f, sz + oz * ft), v3(sx + ox * tp, top, sz + oz * tp), 0.026f, 0.026f, WOOD);
    }
    beam(m, v3(sx - 0.1f, top, sz - tp), v3(sx + 0.1f, top, sz - tp), 0.03f, 0.03f, WOOD_DARK);
    beam(m, v3(sx - 0.1f, top, sz + tp), v3(sx + 0.1f, top, sz + tp), 0.03f, 0.03f, WOOD_DARK);
    wheel(m, v3(sx, top + 0.04f, sz), 0, 0.07f, 0.02f, WOOD_DARK);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 2; i++) {
        float oz = i ? 1 : -1;
        float y0 = 0.13f, y1 = 0.37f;
        float f0 = ft - (ft - tp) * (y0 - 0.06f) / (top - 0.06f), f1 = ft - (ft - tp) * (y1 - 0.06f) / (top - 0.06f);
        beam(m, v3(sx - f0, y0, sz + oz * f0), v3(sx + f1, y1, sz + oz * f1), 0.016f, 0.016f, WOOD_DARK);
        beam(m, v3(sx + f0, y0, sz + oz * f0), v3(sx - f1, y1, sz + oz * f1), 0.016f, 0.016f, WOOD_DARK);
    }
    beam(m, v3(sx, top + 0.04f, sz + 0.07f), v3(sx, 0.18f, sz + 0.07f), 0.006f, 0.006f, 0x8a7a5a);
    barrel(m, sx, sz + 0.07f, 0.1f, 0.03f, 0.06f, WOOD_DARK);
    beam(m, v3(sx, top + 0.04f, sz - 0.07f), v3(sx, 0.2f, sz - 0.34f), 0.006f, 0.006f, 0x8a7a5a);
    mesh_set_detail(m, old);
    // windlass
    post(m, sx - 0.1f, sz - 0.36f, 0, 0.16f, 0.015f, WOOD_DARK);
    post(m, sx + 0.1f, sz - 0.36f, 0, 0.16f, 0.015f, WOOD_DARK);
    tube(m, v3(sx - 0.12f, 0.14f, sz - 0.36f), v3(sx + 0.12f, 0.14f, sz - 0.36f), 0.03f, 0.03f, 6, WOOD, WOOD_DARK, WOOD_DARK);
    // ore heaps and spoil
    heap(m, 1.35f, 1.42f, 0, 0.22f, 0.16f, 0x6a4e46);
    heap(m, 1.72f, 1.72f, 0, 0.16f, 0.12f, 0x5e4840);
    heap(m, 0.22f, 1.62f, 0, 0.18f, 0.12f, 0x8a8478);
    old = mesh_set_detail(m, 1);
    lump(m, 1.55f, 0.0f, 1.3f, 0.05f, 0.04f, 0.05f, 0x6a4e46, seed + 6);
    lump(m, 1.15f, 0.0f, 1.62f, 0.05f, 0.04f, 0.04f, 0x5e4840, seed + 7);
    mesh_set_detail(m, old);
    // pit props
    log_x(m, 1.1f, 1.5f, 0.025f, 1.88f, 0.025f, WOOD);
    log_x(m, 1.1f, 1.5f, 0.025f, 1.83f, 0.025f, WOOD);
    log_x(m, 1.12f, 1.48f, 0.068f, 1.855f, 0.025f, WOOD);
}

static void timber_yard(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.04f, 0.04f, 1.96f, 1.96f, 0.008f, 0x9a8460);
    // open shed: closed at the back, open to the yard
    color_t wood = color_vary(WOOD, seed, 0.06f);
    mesh_box(m, 0.08f, 0, 0.08f, 0.96f, 0.3f, 0.12f, wood, WOOD);
    mesh_box(m, 0.08f, 0, 0.12f, 0.12f, 0.3f, 0.94f, wood, WOOD);
    post(m, 0.93f, 0.92f, 0, 0.3f, 0.018f, WOOD_DARK);
    post(m, 0.93f, 0.5f, 0, 0.3f, 0.018f, WOOD_DARK);
    post(m, 0.12f, 0.92f, 0, 0.3f, 0.018f, WOOD_DARK);
    post(m, 0.52f, 0.92f, 0, 0.3f, 0.018f, WOOD_DARK);
    beam(m, v3(0.1f, 0.29f, 0.92f), v3(0.95f, 0.29f, 0.92f), 0.03f, 0.03f, WOOD_DARK);
    beam(m, v3(0.93f, 0.29f, 0.1f), v3(0.93f, 0.29f, 0.94f), 0.03f, 0.03f, WOOD_DARK);
    shape_roof(m, 0.08f, 0.08f, 0.96f, 0.94f, 0.3f, 0.2f, SHAPE_ROOF_GABLE_X, 0.05f,
        color_vary(THATCH, seed + 1, 0.05f), wood);
    // planks stacked in the shed
    for (int i = 0; i < 4; i++) {
        mesh_box(m, 0.2f, 0.03f * i, 0.2f + 0.01f * (i & 1), 0.85f, 0.03f * i + 0.026f, 0.5f - 0.01f * (i & 1),
            0xb08a58, 0xc8a26a);
    }
    mesh_box(m, 0.2f, 0, 0.6f, 0.6f, 0.08f, 0.8f, 0xb08a58, 0xc8a26a);
    // log pile along x
    color_t bark = color_vary(0x6e5236, seed + 2, 0.05f);
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < 3 - r; i++) {
            float z = 1.2f + 0.09f * i + 0.045f * r;
            log_x(m, 0.2f + 0.03f * rnd(seed, r * 3 + i), 1.75f - 0.04f * rnd(seed, r * 3 + i + 9), 0.045f + 0.078f * r, z,
                0.045f, color_vary(bark, seed + (unsigned int) (r * 3 + i), 0.05f));
        }
    }
    // second pile along z
    for (int r = 0; r < 2; r++) {
        for (int i = 0; i < 3 - r; i++) {
            float x = 1.6f + 0.09f * i + 0.045f * r;
            log_z(m, 0.15f, 0.82f, 0.045f + 0.078f * r, x, 0.045f, color_vary(bark, seed + 20 + (unsigned int) (r * 3 + i), 0.05f));
        }
    }
    int old = mesh_set_detail(m, 1);
    post(m, 0.17f, 1.13f, 0, 0.2f, 0.012f, WOOD_DARK);
    post(m, 0.17f, 1.47f, 0, 0.2f, 0.012f, WOOD_DARK);
    post(m, 1.78f, 1.13f, 0, 0.2f, 0.012f, WOOD_DARK);
    post(m, 1.78f, 1.47f, 0, 0.2f, 0.012f, WOOD_DARK);
    mesh_set_detail(m, old);
    // saw pit with a log on trestles and a frame saw
    mesh_box(m, 1.08f, 0, 0.98f, 1.5f, 0.025f, 1.08f, WOOD_DARK, WOOD);
    mesh_box(m, 1.08f, 0, 0.2f, 1.5f, 0.025f, 0.3f, WOOD_DARK, WOOD);
    mesh_box(m, 1.08f, 0, 0.3f, 1.14f, 0.025f, 0.98f, WOOD_DARK, WOOD);
    mesh_box(m, 1.44f, 0, 0.3f, 1.5f, 0.025f, 0.98f, WOOD_DARK, WOOD);
    mesh_flat(m, 1.14f, 0.3f, 1.44f, 0.98f, 0.01f, 0x2a2218);
    log_z(m, 0.25f, 1.03f, 0.07f, 1.29f, 0.045f, bark);
    old = mesh_set_detail(m, 1);
    beam(m, v3(1.22f, 0.025f, 0.4f), v3(1.29f, 0.1f, 0.4f), 0.02f, 0.02f, WOOD);
    beam(m, v3(1.36f, 0.025f, 0.4f), v3(1.29f, 0.1f, 0.4f), 0.02f, 0.02f, WOOD);
    beam(m, v3(1.22f, 0.025f, 0.85f), v3(1.29f, 0.1f, 0.85f), 0.02f, 0.02f, WOOD);
    beam(m, v3(1.36f, 0.025f, 0.85f), v3(1.29f, 0.1f, 0.85f), 0.02f, 0.02f, WOOD);
    // frame saw standing in the cut
    beam(m, v3(1.29f, -0.05f, 0.62f), v3(1.29f, 0.36f, 0.62f), 0.004f, 0.02f, 0xb8b8b8);
    beam(m, v3(1.29f, 0.36f, 0.56f), v3(1.29f, 0.36f, 0.68f), 0.014f, 0.014f, WOOD_DARK);
    beam(m, v3(1.29f, 0.0f, 0.56f), v3(1.29f, 0.0f, 0.68f), 0.014f, 0.014f, WOOD_DARK);
    beam(m, v3(1.29f, 0.0f, 0.56f), v3(1.29f, 0.36f, 0.56f), 0.012f, 0.012f, WOOD_DARK);
    // sawdust, chopping block with an axe
    heap(m, 1.58f, 1.05f, 0, 0.1f, 0.04f, 0xd8c08a);
    mesh_cylinder(m, 1.82f, 1.72f, 0.05f, 0, 0.07f, 7, bark, 0xc8a46e);
    beam(m, v3(1.82f, 0.07f, 1.72f), v3(1.86f, 0.17f, 1.76f), 0.012f, 0.012f, WOOD);
    mesh_box_c(m, 1.83f, 1.73f, 0.012f, 0.03f, 0.062f, 0.085f, IRON, IRON);
    mesh_set_detail(m, old);
    // cart with logs
    cart(m, 0.45f, 1.75f, 0, 0, 0, 0);
    log_x(m, 0.32f, 0.58f, 0.16f, 1.72f, 0.024f, bark);
    log_x(m, 0.32f, 0.58f, 0.16f, 1.78f, 0.024f, bark);
}

static void clay_pit(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.04f, 0.04f, 1.96f, 1.96f, 0.008f, 0xa8704a);
    // the pit: earth banks around a pool of water
    const int segs = 10;
    float cx = 0.78f, cz = 0.78f;
    vec3 outer[10], rim[10], inner[10];
    for (int i = 0; i < segs; i++) {
        float a = 2 * PI_F * (float) i / segs;
        float j = 0.9f + 0.18f * rnd(seed, i);
        float r = 0.55f * j;
        outer[i] = v3(cx + cosf(a) * (r + 0.12f), 0.008f, cz + sinf(a) * (r + 0.12f));
        rim[i] = v3(cx + cosf(a) * r, 0.06f + 0.02f * rnd(seed, i + 10), cz + sinf(a) * r);
        inner[i] = v3(cx + cosf(a) * (r - 0.14f), 0.016f, cz + sinf(a) * (r - 0.14f));
    }
    vec3 center = v3(cx, 0.016f, cz);
    for (int i = 0; i < segs; i++) {
        int k = (i + 1) % segs;
        mesh_quad_out(m, outer[i], outer[k], rim[k], rim[i], v3(cx, -0.5f, cz), color_vary(0xa86a48, seed + i, 0.05f));
        mesh_quad_out(m, rim[i], rim[k], inner[k], inner[i], v3(cx, -1, cz),
            color_vary(0x786e66, seed + i + 20, 0.05f));
        mesh_tri_out(m, center, inner[i], inner[k], v3(cx, -1, cz), WATER);
    }
    // clay heaps
    heap(m, 1.55f, 0.35f, 0, 0.2f, 0.14f, color_vary(0xb07048, seed + 1, 0.05f));
    heap(m, 1.72f, 0.72f, 0, 0.14f, 0.1f, color_vary(0xaa6a46, seed + 2, 0.05f));
    lump(m, 0.25f, 0, 1.68f, 0.1f, 0.08f, 0.09f, 0xaa6a46, seed + 3);
    // shed
    block(m, 1.3f, 1.3f, 1.9f, 1.9f, 0, 0.26f, color_vary(MUDBRICK, seed + 4, 0.05f), color_vary(THATCH, seed + 5, 0.05f),
        SHAPE_ROOF_GABLE_Z, 0.16f);
    entry(m, 1.3f, 1.6f, 0.08f, 0.15f, FACE_WEST, 0, WOOD_DARK);
    window(m, 1.6f, 1.3f, 0.12f, 0.06f, 0.07f, FACE_NORTH, 0);
    // bricks drying in rows and stacked
    int old = mesh_set_detail(m, 1);
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < 5; i++) {
            float x = 0.5f + 0.1f * i, z = 1.55f + 0.1f * r;
            mesh_box(m, x, 0.008f, z, x + 0.07f, 0.03f, z + 0.045f, 0xb87048, color_vary(0xc07a50, seed + (unsigned int) (r * 5 + i), 0.06f));
        }
    }
    mesh_set_detail(m, old);
    mesh_box(m, 1.05f, 0, 1.55f, 1.2f, 0.14f, 1.7f, 0xb4553a, 0xb86a48);
    mesh_box(m, 1.05f, 0, 1.74f, 1.2f, 0.09f, 1.89f, 0xb4553a, 0xb86a48);
    // brick moulding table
    mesh_box(m, 0.08f, 0.1f, 1.2f, 0.3f, 0.12f, 1.36f, WOOD, WOOD);
    old = mesh_set_detail(m, 1);
    post(m, 0.1f, 1.22f, 0, 0.1f, 0.01f, WOOD_DARK);
    post(m, 0.28f, 1.22f, 0, 0.1f, 0.01f, WOOD_DARK);
    post(m, 0.1f, 1.34f, 0, 0.1f, 0.01f, WOOD_DARK);
    post(m, 0.28f, 1.34f, 0, 0.1f, 0.01f, WOOD_DARK);
    mesh_set_detail(m, old);
    // shadoof at the edge of the pit
    post(m, 1.3f, 1.05f, 0, 0.3f, 0.016f, WOOD_DARK);
    beam(m, v3(1.5f, 0.2f, 1.25f), v3(1.02f, 0.4f, 0.77f), 0.018f, 0.018f, WOOD);
    mesh_box_c(m, 1.5f, 1.25f, 0.035f, 0.035f, 0.14f, 0.2f, ROCK, ROCK);
    old = mesh_set_detail(m, 1);
    beam(m, v3(1.02f, 0.4f, 0.77f), v3(1.02f, 0.12f, 0.77f), 0.005f, 0.005f, 0x5a4a3a);
    barrel(m, 1.02f, 0.77f, 0.06f, 0.03f, 0.06f, WOOD);
    // wheelbarrow-like hand cart and baskets of clay
    basket(m, 0.15f, 1.0f, 0.008f, 0.04f, 0.05f, 0xaa6a46);
    basket(m, 1.48f, 0.95f, 0.008f, 0.04f, 0.05f, 0xaa6a46);
    mesh_set_detail(m, old);
    // plank walkway into the pit
    beam(m, v3(1.38f, 0.04f, 0.6f), v3(1.06f, 0.03f, 0.66f), 0.06f, 0.012f, WOOD);
}

// ---------------------------------------------------------------------------------------------
// Workshops

/** Hall with a tiled roof on the west part, yard with a lean-to in the east. */
static void workshop_hall(mesh *m, unsigned int seed, color_t shutter)
{
    color_t wall = color_vary(PLASTER_WARM, seed, 0.05f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.07f);
    mesh_flat(m, 1.2f, 0.06f, 1.94f, 1.94f, 0.008f, color_vary(DIRT, seed + 2, 0.04f));
    block(m, 0.1f, 0.1f, 1.2f, 1.9f, 0, 0.36f, wall, roof, SHAPE_ROOF_GABLE_Z, 0.24f);
    entry(m, 1.2f, 1.08f, 0.12f, 0.2f, FACE_EAST, 1, WOOD_DARK);
    window(m, 1.2f, 1.5f, 0.15f, 0.07f, 0.1f, FACE_EAST, shutter);
    windows_on(m, 0.1f, 0.3f, 0.1f, 1.7f, FACE_WEST, 0.15f, 2, 0.07f, 0.1f, 0);
    entry(m, 0.45f, 1.9f, 0.1f, 0.18f, FACE_SOUTH, 0, WOOD_DARK);
    window(m, 0.88f, 1.9f, 0.15f, 0.07f, 0.1f, FACE_SOUTH, shutter);
    window(m, 0.65f, 0.1f, 0.15f, 0.07f, 0.1f, FACE_NORTH, 0);
    // lean-to over the work area
    lean_to(m, 1.2f, 0.12f, 1.62f, 0.9f, 0.3f, 0.24f, FACE_EAST, roof, WOOD, 3);
    // yard wall with a gate
    color_t yw = color_vary(STONE, seed + 3, 0.04f);
    mesh_box(m, 1.89f, 0, 0.06f, 1.94f, 0.1f, 1.94f, yw, color_scale(yw, 1.08f));
    mesh_box(m, 1.2f, 0, 0.06f, 1.89f, 0.1f, 0.1f, yw, color_scale(yw, 1.08f));
    mesh_box(m, 1.2f, 0, 1.9f, 1.42f, 0.1f, 1.94f, yw, color_scale(yw, 1.08f));
    mesh_box(m, 1.68f, 0, 1.9f, 1.89f, 0.1f, 1.94f, yw, color_scale(yw, 1.08f));
}

static void wine_workshop(mesh *m, unsigned int seed)
{
    workshop_hall(m, seed, color_vary(0x6e3a4e, seed + 4, 0.06f));
    // lever press: basin, basket, beam and weight
    mesh_cylinder(m, 1.42f, 0.5f, 0.12f, 0, 0.05f, 8, STONE, 0);
    disc(m, 1.42f, 0.5f, 0.1f, 0.1f, 0.046f, 8, 0x5a2240);
    mesh_cylinder(m, 1.42f, 0.5f, 0.06f, 0.046f, 0.1f, 7, 0x6e5232, 0x4a1a34);
    post(m, 1.36f, 0.2f, 0, 0.22f, 0.016f, WOOD_DARK);
    post(m, 1.48f, 0.2f, 0, 0.22f, 0.016f, WOOD_DARK);
    beam(m, v3(1.42f, 0.17f, 0.18f), v3(1.42f, 0.11f, 0.84f), 0.03f, 0.03f, WOOD);
    mesh_box_c(m, 1.42f, 0.84f, 0.04f, 0.04f, 0, 0.07f, ROCK, ROCK);
    int old = mesh_set_detail(m, 1);
    beam(m, v3(1.42f, 0.11f, 0.84f), v3(1.42f, 0.07f, 0.84f), 0.006f, 0.006f, 0x8a7a5a);
    mesh_set_detail(m, old);
    // dolia half sunk in the ground
    for (int i = 0; i < 3; i++) {
        jar(m, 1.76f, 0.3f + 0.24f * i, -0.04f, 0.2f, 0.08f, color_vary(0xa8673f, seed + i, 0.06f));
    }
    // amphora rack
    post(m, 1.3f, 1.25f, 0, 0.16f, 0.012f, WOOD_DARK);
    post(m, 1.3f, 1.75f, 0, 0.16f, 0.012f, WOOD_DARK);
    beam(m, v3(1.3f, 0.13f, 1.24f), v3(1.3f, 0.13f, 1.76f), 0.018f, 0.018f, WOOD);
    for (int i = 0; i < 4; i++) {
        amphora(m, 1.36f, 1.3f + 0.13f * i, -0.01f, 0.2f, color_vary(0x9a5e3c, seed + 10 + i, 0.06f));
    }
    // grapes in baskets and a cart
    basket(m, 1.62f, 1.15f, 0, 0.045f, 0.05f, 0x5a2a5a);
    basket(m, 1.72f, 1.22f, 0, 0.045f, 0.05f, 0x6e3a6e);
    basket(m, 1.62f, 1.3f, 0, 0.045f, 0.05f, 0x5a2a5a);
}

static void oil_workshop(mesh *m, unsigned int seed)
{
    workshop_hall(m, seed, color_vary(0x6b7a3a, seed + 4, 0.06f));
    // olive mill (trapetum): stone basin, pillar and two upright millstones
    float pr[] = { 0.15f, 0.15f, 0.12f, 0.12f };
    float ph[] = { 0, 0.08f, 0.08f, 0.05f };
    shape_lathe(m, 1.42f, 0, 0.5f, pr, ph, 4, 8, color_vary(STONE, seed + 5, 0.04f), 0);
    disc(m, 1.42f, 0.5f, 0.12f, 0.12f, 0.05f, 8, 0x6b7a3a);
    post(m, 1.42f, 0.5f, 0.05f, 0.2f, 0.014f, STONE_DARK);
    tube(m, v3(1.34f, 0.12f, 0.5f), v3(1.38f, 0.12f, 0.5f), 0.065f, 0.065f, 8, STONE, MARBLE_SHADE, MARBLE_SHADE);
    tube(m, v3(1.46f, 0.12f, 0.5f), v3(1.5f, 0.12f, 0.5f), 0.065f, 0.065f, 8, STONE, MARBLE_SHADE, MARBLE_SHADE);
    beam(m, v3(1.24f, 0.12f, 0.5f), v3(1.6f, 0.12f, 0.5f), 0.016f, 0.016f, WOOD);
    // oil jars
    for (int i = 0; i < 3; i++) {
        jar(m, 1.77f, 0.28f + 0.22f * i, 0, 0.18f, 0.075f, color_vary(0xb88a4a, seed + i, 0.06f));
    }
    for (int i = 0; i < 3; i++) {
        amphora(m, 1.34f + 0.12f * i, 1.72f, -0.01f, 0.19f, color_vary(0xc09a58, seed + 10 + i, 0.06f));
    }
    // olives in baskets and sacks
    basket(m, 1.4f, 1.15f, 0, 0.045f, 0.05f, 0x5a6a30);
    basket(m, 1.5f, 1.22f, 0, 0.045f, 0.05f, 0x4e5e2a);
    basket(m, 1.42f, 1.32f, 0, 0.045f, 0.05f, 0x5a6a30);
    sack(m, 1.72f, 1.2f, 0, 0.1f, 0xcdb27a);
    sack(m, 1.76f, 1.34f, 0, 0.09f, 0xc4a870);
    // a press beam against the wall
    beam(m, v3(1.26f, 0.0f, 1.4f), v3(1.25f, 0.3f, 1.5f), 0.03f, 0.03f, WOOD_DARK);
}

static void weapons_workshop(mesh *m, unsigned int seed)
{
    workshop_hall(m, seed, color_vary(0x5a5a62, seed + 4, 0.06f));
    // forge: hearth with glowing coals, chimney through the lean-to, bellows
    mesh_box(m, 1.26f, 0, 0.22f, 1.52f, 0.13f, 0.48f, STONE_DARK, STONE_DARK);
    mesh_flat(m, 1.29f, 0.25f, 1.49f, 0.45f, 0.132f, 0xe0702a);
    mesh_box(m, 1.24f, 0.13f, 0.2f, 1.36f, 0.72f, 0.32f, color_vary(STONE, seed + 5, 0.04f), 0x2a2622);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, 1.23f, 0.72f, 0.19f, 1.37f, 0.745f, 0.33f, STONE_DARK, 0x2a2622);
    gem(m, 1.4f, 0.16f, 0.36f, 0.025f, 0.015f, 0xf0a040);
    mesh_set_detail(m, old);
    beam(m, v3(1.42f, 0.09f, 0.54f), v3(1.42f, 0.08f, 0.68f), 0.08f, 0.05f, 0x5a3a24);
    // anvil on a stump, quench tub
    mesh_cylinder(m, 1.5f, 0.7f, 0.04f, 0, 0.08f, 6, WOOD_DARK, 0x9a7a52);
    mesh_box_c(m, 1.5f, 0.7f, 0.045f, 0.022f, 0.08f, 0.12f, IRON, 0x7a7a80);
    tube(m, v3(1.545f, 0.105f, 0.7f), v3(1.6f, 0.11f, 0.7f), 0.018f, 0.002f, 5, IRON, 0, 0);
    mesh_cylinder(m, 1.72f, 0.4f, 0.06f, 0, 0.09f, 7, WOOD, 0x3a5a6a);
    // shield rack: red scuta with gold bosses
    post(m, 1.3f, 1.1f, 0, 0.2f, 0.012f, WOOD_DARK);
    post(m, 1.3f, 1.62f, 0, 0.2f, 0.012f, WOOD_DARK);
    beam(m, v3(1.3f, 0.19f, 1.08f), v3(1.3f, 0.19f, 1.64f), 0.018f, 0.018f, WOOD);
    for (int i = 0; i < 3; i++) {
        float z = 1.2f + 0.16f * i;
        beam(m, v3(1.36f, 0.005f, z), v3(1.32f, 0.2f, z), 0.012f, 0.12f, i == 1 ? 0x96302a : 0x8e2c26);
        old = mesh_set_detail(m, 1);
        gem(m, 1.348f, 0.1f, z, 0.016f, 0.016f, GOLD);
        beam(m, v3(1.35f, 0.02f, z), v3(1.33f, 0.18f, z), 0.004f, 0.016f, GOLD);
        mesh_set_detail(m, old);
    }
    // spears in a rack
    beam(m, v3(1.6f, 0.2f, 1.1f), v3(1.6f, 0.2f, 1.7f), 0.016f, 0.016f, WOOD);
    post(m, 1.6f, 1.12f, 0, 0.2f, 0.012f, WOOD_DARK);
    post(m, 1.6f, 1.68f, 0, 0.2f, 0.012f, WOOD_DARK);
    for (int i = 0; i < 5; i++) {
        float z = 1.18f + 0.1f * i;
        vec3 foot = v3(1.66f, 0, z), top = v3(1.585f, 0.4f, z);
        beam(m, foot, top, 0.01f, 0.01f, 0x8a6a42);
        old = mesh_set_detail(m, 1);
        tube(m, top, v3(1.578f, 0.45f, z), 0.012f, 0, 4, 0xa0a4ac, 0, 0);
        mesh_set_detail(m, old);
    }
    // crates of finished weapons and iron bars
    crate(m, 1.76f, 0.75f, 0, 0.12f, color_vary(0x7a5a3a, seed + 6, 0.06f));
    crate(m, 1.76f, 0.88f, 0, 0.1f, color_vary(0x6e5034, seed + 7, 0.06f));
    crate(m, 1.76f, 0.8f, 0.12f, 0.09f, color_vary(0x7a5a3a, seed + 8, 0.06f));
    for (int i = 0; i < 3; i++) {
        mesh_box(m, 1.42f, 0.02f * i, 1.78f + 0.002f * i, 1.62f, 0.02f * i + 0.018f, 1.84f, 0x55555c, 0x6e6e76);
    }
}

static void furniture_workshop(mesh *m, unsigned int seed)
{
    workshop_hall(m, seed, color_vary(0x8a5a32, seed + 4, 0.06f));
    color_t wood = color_vary(0x9a6a3a, seed + 5, 0.05f), pale = 0xc29a66;
    // workbench under the lean-to with tools
    mesh_box(m, 1.27f, 0.12f, 0.2f, 1.42f, 0.145f, 0.7f, wood, pale);
    post(m, 1.3f, 0.24f, 0, 0.12f, 0.012f, WOOD_DARK);
    post(m, 1.39f, 0.24f, 0, 0.12f, 0.012f, WOOD_DARK);
    post(m, 1.3f, 0.66f, 0, 0.12f, 0.012f, WOOD_DARK);
    post(m, 1.39f, 0.66f, 0, 0.12f, 0.012f, WOOD_DARK);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, 1.3f, 0.145f, 0.3f, 1.34f, 0.155f, 0.42f, IRON, 0x9a9aa0);
    mesh_box(m, 1.32f, 0.145f, 0.5f, 1.4f, 0.17f, 0.56f, pale, pale);
    mesh_set_detail(m, old);
    // sawhorse with a plank
    beam(m, v3(1.5f, 0, 0.3f), v3(1.53f, 0.12f, 0.3f), 0.014f, 0.014f, WOOD_DARK);
    beam(m, v3(1.56f, 0, 0.3f), v3(1.53f, 0.12f, 0.3f), 0.014f, 0.014f, WOOD_DARK);
    beam(m, v3(1.5f, 0, 0.6f), v3(1.53f, 0.12f, 0.6f), 0.014f, 0.014f, WOOD_DARK);
    beam(m, v3(1.56f, 0, 0.6f), v3(1.53f, 0.12f, 0.6f), 0.014f, 0.014f, WOOD_DARK);
    mesh_box(m, 1.49f, 0.12f, 0.22f, 1.57f, 0.135f, 0.7f, pale, 0xd0aa78);
    // stacks of planks with spacers
    for (int l = 0; l < 4; l++) {
        float y = 0.035f * l;
        mesh_box(m, 1.7f, y, 0.2f, 1.78f, y + 0.025f, 0.9f, color_vary(0xb08a58, seed + l, 0.05f), pale);
        mesh_box(m, 1.79f, y, 0.2f, 1.86f, y + 0.025f, 0.9f, color_vary(0xb08a58, seed + l + 5, 0.05f), pale);
        old = mesh_set_detail(m, 1);
        mesh_box(m, 1.69f, y + 0.025f, 0.3f, 1.87f, y + 0.035f, 0.32f, WOOD_DARK, WOOD_DARK);
        mesh_box(m, 1.69f, y + 0.025f, 0.78f, 1.87f, y + 0.035f, 0.8f, WOOD_DARK, WOOD_DARK);
        mesh_set_detail(m, old);
    }
    // finished furniture: table, bench, stools, chest, cupboard
    mesh_box(m, 1.3f, 0.1f, 1.1f, 1.5f, 0.12f, 1.26f, wood, pale);
    post(m, 1.32f, 1.12f, 0, 0.1f, 0.01f, wood);
    post(m, 1.48f, 1.12f, 0, 0.1f, 0.01f, wood);
    post(m, 1.32f, 1.24f, 0, 0.1f, 0.01f, wood);
    post(m, 1.48f, 1.24f, 0, 0.1f, 0.01f, wood);
    mesh_box(m, 1.3f, 0.06f, 1.32f, 1.5f, 0.075f, 1.37f, wood, pale);
    mesh_box(m, 1.31f, 0, 1.33f, 1.33f, 0.06f, 1.36f, WOOD_DARK, WOOD_DARK);
    mesh_box(m, 1.47f, 0, 1.33f, 1.49f, 0.06f, 1.36f, WOOD_DARK, WOOD_DARK);
    mesh_cylinder(m, 1.62f, 1.15f, 0.03f, 0, 0.07f, 6, wood, pale);
    mesh_cylinder(m, 1.62f, 1.3f, 0.03f, 0, 0.07f, 6, wood, pale);
    mesh_box(m, 1.3f, 0, 1.5f, 1.48f, 0.09f, 1.62f, color_vary(0x7a4a2a, seed + 9, 0.05f), 0x8a5a32);
    old = mesh_set_detail(m, 1);
    mesh_box(m, 1.29f, 0.09f, 1.49f, 1.49f, 0.105f, 1.63f, 0x6a3e22, 0x7a4a2a);
    mesh_set_detail(m, old);
    mesh_box(m, 1.62f, 0, 1.5f, 1.82f, 0.3f, 1.62f, color_vary(0x8a5a32, seed + 10, 0.05f), 0x9a6a3a);
    old = mesh_set_detail(m, 1);
    wquad(m, 1.72f, 1.62f, FACE_SOUTH, -0.002f, 0.002f, 0.02f, 0.28f, 0.002f, 0x4a2e1a);
    mesh_set_detail(m, old);
    heap(m, 1.48f, 0.82f, 0, 0.08f, 0.035f, 0xdcc08a);
}

static void pottery_workshop(mesh *m, unsigned int seed)
{
    workshop_hall(m, seed, color_vary(0x9a5e3c, seed + 4, 0.06f));
    // kiln: domed oven on a round base, stoke hole and vent
    color_t kiln = color_vary(0xa8603e, seed + 5, 0.05f);
    mesh_cylinder(m, 1.58f, 1.36f, 0.22f, 0, 0.07f, 8, color_vary(STONE, seed + 6, 0.04f), 0);
    mesh_dome(m, 1.58f, 1.36f, 0.2f, 0.07f, 0.24f, 8, kiln);
    mesh_cylinder(m, 1.58f, 1.36f, 0.045f, 0.28f, 0.36f, 6, kiln, 0x2a2420);
    arch_opening(m, 1.58f, 1.58f, FACE_SOUTH, 0, 0.1f, 0.11f, 0x2a1a12);
    int old = mesh_set_detail(m, 1);
    gem(m, 1.58f, 0.03f, 1.585f, 0.03f, 0.015f, 0xe07030);
    mesh_set_detail(m, old);
    // fuel
    log_x(m, 1.3f, 1.5f, 0.022f, 1.76f, 0.022f, 0x6e5236);
    log_x(m, 1.3f, 1.5f, 0.022f, 1.81f, 0.022f, 0x6e5236);
    // potter's wheel under the lean-to
    post(m, 1.4f, 0.3f, 0, 0.08f, 0.012f, WOOD_DARK);
    mesh_cylinder(m, 1.4f, 0.3f, 0.06f, 0.08f, 0.095f, 8, WOOD, 0x9a7a52);
    jar(m, 1.4f, 0.3f, 0.095f, 0.07f, 0.03f, 0x9a5e3c);
    // drying shelf with pots
    mesh_box(m, 1.26f, 0.1f, 0.45f, 1.36f, 0.115f, 0.86f, WOOD, WOOD);
    mesh_box(m, 1.26f, 0.2f, 0.45f, 1.36f, 0.215f, 0.86f, WOOD, WOOD);
    post(m, 1.31f, 0.46f, 0, 0.215f, 0.01f, WOOD_DARK);
    post(m, 1.31f, 0.85f, 0, 0.215f, 0.01f, WOOD_DARK);
    for (int i = 0; i < 2; i++) {
        float z = 0.55f + 0.18f * i;
        float pr[] = { 0.018f, 0.032f, 0.02f };
        float ph[] = { 0, 0.035f, 0.065f };
        shape_lathe(m, 1.31f, 0.115f, z, pr, ph, 3, 5, color_vary(0xc07a4a, seed + i, 0.06f), 2);
        shape_lathe(m, 1.31f, 0.215f, z + 0.06f, pr, ph, 3, 5, color_vary(0xb06a3e, seed + i + 4, 0.06f), 2);
    }
    // finished jars and amphorae
    jar(m, 1.75f, 0.3f, 0, 0.2f, 0.08f, color_vary(0xb46e44, seed + 7, 0.06f));
    jar(m, 1.74f, 0.52f, 0, 0.15f, 0.065f, color_vary(0xbc7448, seed + 8, 0.06f));
    amphora(m, 1.6f, 0.75f, -0.01f, 0.2f, color_vary(0xb46e44, seed + 9, 0.06f));
    // clay heap
    heap(m, 1.76f, 0.96f, 0, 0.1f, 0.07f, 0xaa6a46);
}

// ---------------------------------------------------------------------------------------------
// Market, granary, warehouse

/** Roof over a square ring, with a ridge running round the middle of the ring */
static void ring_roof(mesh *m, float o0, float o1, float i0, float i1, float y_eave, float y_ridge, color_t roof)
{
    float r0 = (o0 + i0) / 2, r1 = (o1 + i1) / 2;
    vec3 O[4] = { v3(o0, y_eave, o0), v3(o1, y_eave, o0), v3(o1, y_eave, o1), v3(o0, y_eave, o1) };
    vec3 R[4] = { v3(r0, y_ridge, r0), v3(r1, y_ridge, r0), v3(r1, y_ridge, r1), v3(r0, y_ridge, r1) };
    vec3 I[4] = { v3(i0, y_eave, i0), v3(i1, y_eave, i0), v3(i1, y_eave, i1), v3(i0, y_eave, i1) };
    color_t under = color_scale(roof, 0.6f), ridge = color_scale(roof, 0.82f);
    const float th = 0.02f;
    for (int k = 0; k < 4; k++) {
        int j = (k + 1) & 3;
        vec3 below = v3_lerp(R[k], R[j], 0.5f);
        below.y -= 0.5f;
        mesh_quad_out(m, O[k], O[j], R[j], R[k], below, roof);
        mesh_quad_out(m, I[k], I[j], R[j], R[k], below, color_scale(roof, 0.95f));
        vec3 above = v3_lerp(R[k], R[j], 0.5f);
        above.y += 1;
        vec3 o0d = v3(O[k].x, O[k].y - th, O[k].z), o1d = v3(O[j].x, O[j].y - th, O[j].z);
        vec3 i0d = v3(I[k].x, I[k].y - th, I[k].z), i1d = v3(I[j].x, I[j].y - th, I[j].z);
        vec3 r0d = v3(R[k].x, R[k].y - th, R[k].z), r1d = v3(R[j].x, R[j].y - th, R[j].z);
        mesh_quad_out(m, o0d, o1d, r1d, r0d, above, under);
        mesh_quad_out(m, i0d, i1d, r1d, r0d, above, under);
        int old = mesh_set_detail(m, 1);
        mesh_quad_out(m, O[k], O[j], o1d, o0d, below, under);
        mesh_box(m, fminf(R[k].x, R[j].x) - 0.015f, y_ridge - 0.01f, fminf(R[k].z, R[j].z) - 0.015f,
            fmaxf(R[k].x, R[j].x) + 0.015f, y_ridge + 0.015f, fmaxf(R[k].z, R[j].z) + 0.015f, ridge, ridge);
        mesh_set_detail(m, old);
    }
}

/** Market stall: posts, a cloth canopy, a counter with goods */
static void stall(mesh *m, float cx, float cz, int along_x, color_t cloth, int res, unsigned int seed)
{
    float hx = along_x ? 0.15f : 0.11f, hz = along_x ? 0.11f : 0.15f;
    const float y0 = 0.04f, y1 = 0.25f;
    for (int i = 0; i < 4; i++) {
        post(m, cx + ((i & 1) ? hx - 0.012f : -hx + 0.012f), cz + ((i & 2) ? hz - 0.012f : -hz + 0.012f), y0, y1, 0.008f,
            WOOD_DARK);
    }
    float x0 = cx - hx - 0.025f, x1 = cx + hx + 0.025f, z0 = cz - hz - 0.025f, z1 = cz + hz + 0.025f;
    mesh_gable_roof(m, x0, z0, x1, z1, y1, 0.08f, along_x ? 0 : 1, cloth, CANVAS);
    // underside of the cloth
    vec3 above = v3(cx, y1 + 1, cz);
    color_t under = color_scale(cloth, 0.7f);
    if (along_x) {
        mesh_quad_out(m, v3(x0, y1, z0), v3(x1, y1, z0), v3(x1, y1 + 0.08f, cz), v3(x0, y1 + 0.08f, cz), above, under);
        mesh_quad_out(m, v3(x0, y1, z1), v3(x1, y1, z1), v3(x1, y1 + 0.08f, cz), v3(x0, y1 + 0.08f, cz), above, under);
    } else {
        mesh_quad_out(m, v3(x0, y1, z0), v3(x0, y1, z1), v3(cx, y1 + 0.08f, z1), v3(cx, y1 + 0.08f, z0), above, under);
        mesh_quad_out(m, v3(x1, y1, z0), v3(x1, y1, z1), v3(cx, y1 + 0.08f, z1), v3(cx, y1 + 0.08f, z0), above, under);
    }
    mesh_box_c(m, cx, cz, along_x ? hx - 0.02f : 0.045f, along_x ? 0.045f : hz - 0.02f, y0, 0.11f, WOOD, color_vary(WOOD, seed, 0.08f));
    int old = mesh_set_detail(m, 1);
    basket(m, cx + (along_x ? -0.06f : 0), cz + (along_x ? 0 : -0.06f), 0.11f, 0.034f, 0.025f, resource_color(res));
    mesh_box_c(m, cx + (along_x ? 0.06f : 0), cz + (along_x ? 0 : 0.06f), 0.03f, 0.03f, 0.11f, 0.15f,
        color_vary(0x8a6a42, seed, 0.06f), resource_color(1 + (res + 6) % 15));
    mesh_set_detail(m, old);
}

static void market(mesh *m, unsigned int seed)
{
    static const color_t AWNINGS[] = { 0xb03a2e, 0x3b5ba8, 0xd9b23c, 0x4f8a36, 0xd0702e, 0x8a3a8a };
    color_t wall = color_vary(PLASTER, seed, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.07f);
    const float o0 = 0.1f, o1 = 1.9f, i0 = 0.47f, i1 = 1.53f;
    // stone platform and paved court
    mesh_box(m, INSET, 0, INSET, 2 - INSET, 0.04f, 2 - INSET, STONE_DARK, color_vary(PAVING, seed + 2, 0.03f));
    // shops all round under a ring of tiled roof, open to the court through columns
    walls(m, o0, o0, o1, o1, 0.04f, 0.32f, wall);
    walls_inner(m, o0 + 0.03f, o0 + 0.03f, o1 - 0.03f, o1 - 0.03f, 0.04f, 0.32f, color_scale(wall, 0.8f));
    ring_roof(m, o0 - 0.025f, o1 + 0.025f, i0 - 0.02f, i1 + 0.02f, 0.32f, 0.45f, roof);
    for (int k = 0; k < 4; k++) {
        column(m, (k & 1) ? i1 - 0.02f : i0 + 0.02f, (k & 2) ? i1 - 0.02f : i0 + 0.02f, 0.04f, 0.31f, 0.022f, MARBLE);
        column(m, (k & 1) ? (k & 2 ? 1.0f : i1 - 0.02f) : (k & 2 ? i0 + 0.02f : 1.0f),
            (k & 1) ? (k & 2 ? i1 - 0.02f : 1.0f) : (k & 2 ? 1.0f : i0 + 0.02f), 0.04f, 0.31f, 0.02f, MARBLE);
    }
    // shop fronts with awnings on the outside, an entrance on each side
    for (int f = 0; f < 4; f++) {
        shape_face face = (shape_face) f;
        float wx = face == FACE_EAST ? o1 : (face == FACE_WEST ? o0 : 1.0f);
        float wz = face == FACE_SOUTH ? o1 : (face == FACE_NORTH ? o0 : 1.0f);
        arch_opening(m, wx, wz, face, 0.04f, 0.13f, 0.22f, 0x2a2018);
        for (int s = -1; s <= 1; s += 2) {
            float sc = (float) s * 0.47f;
            wquad(m, wx, wz, face, sc - 0.14f, sc + 0.14f, 0.04f, 0.2f, 0.004f, 0x3a2e24);
            color_t a = AWNINGS[hash(seed + (unsigned int) (f * 2 + (s > 0))) % 6];
            vec3 p0 = wp(wx, wz, face, sc - 0.16f, 0.24f, 0), p1 = wp(wx, wz, face, sc + 0.16f, 0.24f, 0);
            awning(m, p0.x, p0.z, p1.x, p1.z, 0.25f, 0.11f, 0.06f, face, 3, a, CANVAS);
        }
    }
    // stalls in the court around a fountain
    for (int k = 0; k < 4; k++) {
        float cx = (k & 1) ? 1.28f : 0.72f, cz = (k & 2) ? 1.28f : 0.72f;
        stall(m, cx, cz, ((k >> 1) ^ k) & 1, AWNINGS[hash(seed * 3 + (unsigned int) k) % 6],
            1 + (int) (hash(seed * 7 + (unsigned int) k) % 15), seed + (unsigned int) k);
    }
    float pr[] = { 0.11f, 0.11f, 0.09f, 0.09f };
    float ph[] = { 0, 0.07f, 0.07f, 0.05f };
    shape_lathe(m, 1, 0.04f, 1, pr, ph, 4, 7, MARBLE, 0);
    disc(m, 1, 1, 0.09f, 0.09f, 0.09f, 7, WATER);
    int old = mesh_set_detail(m, 1);
    tube(m, v3(1, 0.04f, 1), v3(1, 0.2f, 1), 0.018f, 0.012f, 5, MARBLE_SHADE, 0, MARBLE);
    mesh_set_detail(m, old);
}

/** Louvred vent: dark slot with slanted slats */
static void louvre(mesh *m, float x, float z, float y, float w, float h, shape_face face)
{
    wquad(m, x, z, face, -w / 2, w / 2, y, y + h, 0.004f, 0x2a241e);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 2; i++) {
        float yy = y + h * (0.3f + 0.4f * i);
        vec3 a = wp(x, z, face, -w / 2, yy + 0.015f, 0.004f), b = wp(x, z, face, w / 2, yy + 0.015f, 0.004f);
        vec3 c = wp(x, z, face, w / 2, yy - 0.01f, 0.025f), d = wp(x, z, face, -w / 2, yy - 0.01f, 0.025f);
        mesh_quad_out(m, a, b, c, d, wp(x, z, face, 0, yy - 1, 0), WOOD);
    }
    mesh_set_detail(m, old);
}

static void buttress(mesh *m, float x, float z, shape_face face, float y0, float y1, color_t c)
{
    wbox(m, x, z, face, -0.03f, 0.03f, y0, y1 - 0.1f, 0, 0.06f, c, c);
    vec3 a = wp(x, z, face, -0.03f, y1 - 0.1f, 0.06f), b = wp(x, z, face, 0.03f, y1 - 0.1f, 0.06f);
    vec3 cc = wp(x, z, face, 0.03f, y1, 0.0f), d = wp(x, z, face, -0.03f, y1, 0.0f);
    vec3 in = wp(x, z, face, 0, y1 - 0.2f, -0.1f);
    mesh_quad_out(m, a, b, cc, d, in, color_scale(c, 1.05f));
    mesh_tri_out(m, a, d, wp(x, z, face, -0.03f, y1 - 0.1f, 0.0f), wp(x, z, face, 0.1f, y1 - 0.1f, 0), c);
    mesh_tri_out(m, b, cc, wp(x, z, face, 0.03f, y1 - 0.1f, 0.0f), wp(x, z, face, -0.1f, y1 - 0.1f, 0), c);
}

static void granary(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER_WARM, seed, 0.04f);
    color_t stone = color_vary(STONE, seed + 1, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.06f);
    const float base = 0.15f;
    // raised podium with air vents
    color_t paving = color_vary(PAVING, seed + 3, 0.03f);
    mesh_box(m, 0.4f, 0, INSET, 2.6f, base, 3 - INSET, stone, paving);
    for (int e = 0; e < 2; e++) {
        float x0 = e ? 2.6f : INSET, x1 = e ? 3 - INSET : 0.4f;
        mesh_box(m, x0, 0, INSET, x1, base, 1.35f, stone, paving);
        mesh_box(m, x0, 0, 1.65f, x1, base, 3 - INSET, stone, paving);
    }
    int old = mesh_set_detail(m, 1);
    shape_cornice(m, INSET, INSET, 3 - INSET, 3 - INSET, base - 0.02f, 0.02f, 0.012f, MARBLE_SHADE);
    for (int f = 0; f < 4; f++) {
        for (int i = 0; i < 6; i++) {
            float t = (i + 0.5f) / 6 * (3 - 2 * INSET) + INSET;
            float x = f == FACE_EAST ? 3 - INSET : (f == FACE_WEST ? INSET : t);
            float z = f == FACE_SOUTH ? 3 - INSET : (f == FACE_NORTH ? INSET : t);
            if ((f == FACE_EAST || f == FACE_WEST) && t > 1.25f && t < 1.75f) {
                continue;
            }
            arch_opening(m, x, z, (shape_face) f, 0.03f, 0.07f, 0.08f, 0x1e1a16);
        }
    }
    mesh_set_detail(m, old);
    // two long wings and the tall middle hall
    for (int w = 0; w < 2; w++) {
        float z0 = w ? 1.78f : 0.18f, z1 = w ? 2.82f : 1.22f;
        float x0 = 0.18f, x1 = 2.82f;
        mesh_box(m, x0 - 0.012f, base, z0 - 0.012f, x1 + 0.012f, base + 0.05f, z1 + 0.012f, STONE_DARK, STONE);
        walls(m, x0, z0, x1, z1, base + 0.05f, base + 0.47f, wall);
        shape_roof(m, x0, z0, x1, z1, base + 0.47f, 0.3f, SHAPE_ROOF_GABLE_X, 0.05f, roof, wall);
        shape_face outer = w ? FACE_SOUTH : FACE_NORTH, inner = w ? FACE_NORTH : FACE_SOUTH;
        float zo = w ? z1 : z0, zi = w ? z0 : z1;
        for (int i = 0; i < 7; i++) {
            float x = x0 + 0.06f + (x1 - x0 - 0.12f) * i / 6;
            buttress(m, x, zo, outer, base, base + 0.4f, stone);
            if (i < 6) {
                float xm = x + (x1 - x0 - 0.12f) / 12;
                louvre(m, xm, zo, base + 0.27f, 0.06f, 0.1f, outer);
                if (xm < 1.1f || xm > 1.9f) {
                    louvre(m, xm, zi, base + 0.27f, 0.06f, 0.1f, inner);
                }
            }
        }
        // gable ends
        for (int e = 0; e < 2; e++) {
            float x = e ? x1 : x0;
            shape_face face = e ? FACE_EAST : FACE_WEST;
            buttress(m, x, z0 + 0.25f, face, base, base + 0.4f, stone);
            buttress(m, x, z1 - 0.25f, face, base, base + 0.4f, stone);
            louvre(m, x, (z0 + z1) / 2, base + 0.5f, 0.05f, 0.09f, face);
        }
        // ridge ventilators
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 3; i++) {
            float x = 0.6f + 0.9f * i;
            float zm = (z0 + z1) / 2;
            mesh_box_c(m, x, zm, 0.06f, 0.05f, base + 0.75f, base + 0.81f, 0x3a302a, roof);
            mesh_gable_roof(m, x - 0.075f, zm - 0.065f, x + 0.075f, zm + 0.065f, base + 0.81f, 0.04f, 0, roof, roof);
        }
        mesh_set_detail(m, old);
    }
    // middle hall joining the wings, a little higher
    mesh_box(m, 1.14f, base, 1.1f, 1.86f, base + 0.05f, 1.9f, STONE_DARK, STONE);
    walls(m, 1.15f, 1.1f, 1.85f, 1.9f, base + 0.05f, base + 0.55f, wall);
    shape_roof(m, 1.15f, 1.1f, 1.85f, 1.9f, base + 0.55f, 0.3f, SHAPE_ROOF_GABLE_Z, 0.05f, roof, wall);
    for (int e = 0; e < 2; e++) {
        shape_face face = e ? FACE_EAST : FACE_WEST;
        float x = e ? 1.85f : 1.15f;
        shape_door(m, x, 1.5f, base, 0.16f, 0.24f, face, 1, MARBLE_SHADE, WOOD_DARK);
        louvre(m, x, 1.5f, base + 0.36f, 0.06f, 0.1f, face);
    }
    // stairs up to the podium at both ends of the court
    shape_stairs(m, 2.6f, 1.36f, 3 - INSET, 1.64f, 0, base, FACE_EAST, 4, stone);
    shape_stairs(m, INSET, 1.36f, 0.4f, 1.64f, 0, base, FACE_WEST, 4, stone);
    // sacks, grain heaps and a cart in the courtyards
    for (int c = 0; c < 2; c++) {
        float cx = c ? 2.35f : 0.65f;
        heap(m, cx - 0.18f, 1.5f, base, 0.13f, 0.1f, color_vary(0xd8b64a, seed + 5 + c, 0.04f));
        for (int i = 0; i < 4; i++) {
            float x = cx + 0.08f + 0.1f * (i & 1) + (c ? -0.1f : 0.05f), z = 1.4f + 0.11f * (i >> 1) + 0.05f * (i & 1);
            sack(m, x, z, base, 0.1f, color_vary(0xcdb27a, seed + 10 + i + c * 4, 0.05f));
        }
        sack(m, cx + 0.17f + (c ? -0.1f : 0.05f), 1.48f, base + 0.07f, 0.09f, color_vary(0xc4a870, seed + 20 + c, 0.05f));
    }
    cart(m, 2.45f, 1.5f, base, 1, 0xcdb27a, 2);
}

static void warehouse(mesh *m, unsigned int seed)
{
    color_t stone = color_vary(STONE, seed, 0.04f);
    color_t wall = color_vary(PLASTER_WARM, seed + 1, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.06f);
    const float x0 = 0.1f, x1 = 0.9f, z0 = 0.1f, z1 = 0.9f;
    // loading platforms on two sides
    mesh_box(m, INSET, 0, INSET, 0.97f, 0.05f, 0.97f, STONE_DARK, color_vary(PAVING, seed + 3, 0.03f));
    // stone ground floor with big doors
    mesh_box(m, x0, 0.05f, z0, x1, 0.32f, z1, stone, stone);
    int old = mesh_set_detail(m, 1);
    shape_cornice(m, x0, z0, x1, z1, 0.3f, 0.02f, 0.012f, MARBLE_SHADE);
    mesh_set_detail(m, old);
    shape_door(m, 0.5f, z1, 0.05f, 0.2f, 0.22f, FACE_SOUTH, 1, MARBLE_SHADE, WOOD_DARK);
    shape_door(m, x1, 0.5f, 0.05f, 0.2f, 0.22f, FACE_EAST, 1, MARBLE_SHADE, WOOD_DARK);
    arch_opening(m, 0.5f, z0, FACE_NORTH, 0.05f, 0.14f, 0.2f, WOOD_DARK);
    arch_opening(m, x0, 0.5f, FACE_WEST, 0.05f, 0.14f, 0.2f, WOOD_DARK);
    // timber-framed upper floor, slightly jettied
    const float j = 0.015f, yu = 0.32f, yt = 0.56f;
    walls(m, x0 - j, z0 - j, x1 + j, z1 + j, yu, yt, wall);
    mesh_box(m, x0 - j - 0.006f, yu - 0.02f, z0 - j - 0.006f, x1 + j + 0.006f, yu + 0.01f, z1 + j + 0.006f,
        WOOD_DARK, WOOD_DARK);
    old = mesh_set_detail(m, 1);
    for (int f = 0; f < 4; f++) {
        shape_face face = (shape_face) f;
        float wx = face == FACE_EAST ? x1 + j : (face == FACE_WEST ? x0 - j : 0.5f);
        float wz = face == FACE_SOUTH ? z1 + j : (face == FACE_NORTH ? z0 - j : 0.5f);
        float half = 0.4f + j;
        for (int i = 0; i < 4; i++) {
            float s = -half + 0.01f + (2 * half - 0.02f) * i / 3;
            wbox(m, wx, wz, face, s - 0.01f, s + 0.01f, yu, yt, 0, 0.006f, WOOD_DARK, WOOD_DARK);
        }
    }
    mesh_set_detail(m, old);
    window(m, 0.5f, z1 + j, 0.4f, 0.08f, 0.1f, FACE_SOUTH, WOOD_DARK);
    window(m, x1 + j, 0.5f, 0.4f, 0.08f, 0.1f, FACE_EAST, WOOD_DARK);
    window(m, 0.5f, z0 - j, 0.4f, 0.08f, 0.1f, FACE_NORTH, WOOD_DARK);
    window(m, x0 - j, 0.5f, 0.4f, 0.08f, 0.1f, FACE_WEST, WOOD_DARK);
    // gable roof with a hoist beam out of the east gable
    shape_roof(m, x0 - j, z0 - j, x1 + j, z1 + j, yt, 0.22f, SHAPE_ROOF_GABLE_X, 0.04f, roof, wall);
    wquad(m, x1 + j, 0.5f, FACE_EAST, -0.05f, 0.05f, yt + 0.01f, yt + 0.12f, 0.004f, 0x2a2018);
    beam(m, v3(x1 - 0.1f, yt + 0.15f, 0.5f), v3(0.99f, yt + 0.15f, 0.5f), 0.03f, 0.03f, WOOD_DARK);
    old = mesh_set_detail(m, 1);
    wheel(m, v3(0.97f, yt + 0.12f, 0.5f), 1, 0.025f, 0.012f, WOOD);
    beam(m, v3(0.985f, yt + 0.12f, 0.5f), v3(0.985f, 0.3f, 0.5f), 0.005f, 0.005f, 0x8a7a5a);
    mesh_set_detail(m, old);
    crate(m, 0.985f - 0.035f, 0.5f, 0.23f, 0.07f, 0x8a6a42);
    // goods waiting on the platform
    crate(m, 0.22f, 0.945f, 0.05f, 0.05f, 0x8a6a42);
    sack(m, 0.8f, 0.94f, 0.05f, 0.06f, 0xcdb27a);
    amphora(m, 0.94f, 0.2f, 0.04f, 0.1f, 0x9a5e3c);
}

static void warehouse_space(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    mesh_flat(m, 0.02f, 0.02f, 0.98f, 0.98f, 0.012f, color_vary(PAVING, seed, 0.03f));
    int old = mesh_set_detail(m, 1);
    mesh_box(m, 0.02f, 0, 0.02f, 0.98f, 0.02f, 0.04f, STONE, STONE);
    mesh_box(m, 0.02f, 0, 0.04f, 0.04f, 0.02f, 0.98f, STONE, STONE);
    mesh_set_detail(m, old);
    int loads = b->loads_stored;
    int resource = b->subtype.warehouse_resource_id;
    if (loads <= 0 || resource <= 0) {
        return;
    }
    if (loads > 4) {
        loads = 4;
    }
    // one pallet of goods per load, filling the quarters of the tile
    static const int ORDER[4] = { 0, 3, 1, 2 };
    for (int i = 0; i < loads; i++) {
        int q = ORDER[(i + (int) (seed & 3)) & 3];
        float cx = 0.28f + 0.44f * (q & 1), cz = 0.28f + 0.44f * (q >> 1);
        mesh_box_c(m, cx, cz, 0.17f, 0.17f, 0.012f, 0.026f, WOOD_DARK, color_vary(0x8a6a46, seed + i, 0.06f));
        goods(m, resource, cx, cz, 0.028f, 0.38f, seed * 13u + (unsigned int) i);
    }
}

// ---------------------------------------------------------------------------------------------
// Docks, wharves and shipyards: modelled with the water on the north side (z = 0); the caller turns them

static void bollard(mesh *m, float x, float z, float y)
{
    float pr[] = { 0.026f, 0.022f, 0.032f, 0 };
    float ph[] = { 0, 0.055f, 0.068f, 0.078f };
    shape_lathe(m, x, y, z, pr, ph, 4, 5, 0x4a4a4e, 0);
}

/** Stone quay; nx0..nx1 (if nx1 > nx0) is left open from the water edge to nz for steps */
static void quay(mesh *m, float x0, float z0, float x1, float z1, float top, float nx0, float nx1, float nz,
    unsigned int seed)
{
    color_t stone = color_vary(STONE, seed, 0.03f), paving = color_vary(PAVING, seed + 1, 0.03f);
    color_t coping = color_vary(0xbab4a6, seed + 2, 0.03f);
    if (nx1 > nx0) {
        mesh_box(m, x0, -0.35f, nz, x1, top, z1, stone, paving);
        mesh_box(m, x0, -0.35f, z0, nx0, top, nz, stone, paving);
        mesh_box(m, nx1, -0.35f, z0, x1, top, nz, stone, paving);
        mesh_box(m, x0, top, z0 - 0.025f, nx0, top + 0.025f, z0 + 0.09f, MARBLE_SHADE, coping);
        mesh_box(m, nx1, top, z0 - 0.025f, x1, top + 0.025f, z0 + 0.09f, MARBLE_SHADE, coping);
    } else {
        mesh_box(m, x0, -0.35f, z0, x1, top, z1, stone, paving);
        // coping along the water
        mesh_box(m, x0, top, z0 - 0.025f, x1, top + 0.025f, z0 + 0.09f, MARBLE_SHADE, coping);
    }
    int old = mesh_set_detail(m, 1);
    int n = (int) ((x1 - x0) / 0.5f);
    for (int i = 0; i < n; i++) {
        float x = x0 + (x1 - x0) * (i + 0.5f) / n;
        if (nx1 > nx0 && x > nx0 - 0.03f && x < nx1 + 0.03f) {
            continue;
        }
        mesh_box(m, x - 0.018f, -0.14f, z0 - 0.02f, x + 0.018f, top, z0, WOOD_DARK, WOOD_DARK);
    }
    mesh_set_detail(m, old);
}

static void treadwheel_crane(mesh *m, float x, float z, float y, float h)
{
    vec3 tip = v3(x, y + h, z - 0.57f);
    color_t wood = WOOD;
    mesh_box_c(m, x, z + 0.12f, 0.15f, 0.2f, y, y + 0.03f, WOOD_DARK, wood);
    beam(m, v3(x - 0.11f, y + 0.03f, z + 0.02f), tip, 0.03f, 0.03f, wood);
    beam(m, v3(x + 0.11f, y + 0.03f, z + 0.02f), tip, 0.03f, 0.03f, wood);
    int old = mesh_set_detail(m, 1);
    beam(m, v3(x - 0.075f, y + h * 0.35f, z - 0.18f), v3(x + 0.075f, y + h * 0.35f, z - 0.18f), 0.02f, 0.02f, WOOD_DARK);
    beam(m, v3(x - 0.04f, y + h * 0.65f, z - 0.36f), v3(x + 0.04f, y + h * 0.65f, z - 0.36f), 0.02f, 0.02f, WOOD_DARK);
    // stays and the lifting rope
    beam(m, tip, v3(x - 0.13f, y + 0.03f, z + 0.3f), 0.006f, 0.006f, 0x8a7a5a);
    beam(m, tip, v3(x + 0.13f, y + 0.03f, z + 0.3f), 0.006f, 0.006f, 0x8a7a5a);
    beam(m, tip, v3(x, y + h * 0.45f, z - 0.57f), 0.006f, 0.006f, 0x8a7a5a);
    beam(m, tip, v3(x, y + 0.2f, z + 0.12f), 0.006f, 0.006f, 0x8a7a5a);
    mesh_set_detail(m, old);
    // load: a net of amphorae
    crate(m, x, z - 0.57f, y + h * 0.45f - 0.07f, 0.07f, 0x8a6a42);
    // the treadwheel
    vec3 c = v3(x, y + 0.2f, z + 0.14f);
    wheel_ring(m, c, 0, 0.17f, 0.15f, 0.1f, 10, WOOD);
    beam(m, v3(x - 0.08f, y + 0.03f, z + 0.14f), v3(x - 0.08f, c.y, z + 0.14f), 0.02f, 0.02f, WOOD_DARK);
    beam(m, v3(x + 0.08f, y + 0.03f, z + 0.14f), v3(x + 0.08f, c.y, z + 0.14f), 0.02f, 0.02f, WOOD_DARK);
    old = mesh_set_detail(m, 1);
    beam(m, v3(x - 0.09f, c.y, c.z), v3(x + 0.09f, c.y, c.z), 0.02f, 0.02f, WOOD_DARK);
    for (int i = 0; i < 3; i++) {
        float a = PI_F * (float) i / 3;
        vec3 d = v3(0, sinf(a) * 0.155f, cosf(a) * 0.155f);
        beam(m, v3(x - 0.04f, c.y - d.y, c.z - d.z), v3(x - 0.04f, c.y + d.y, c.z + d.z), 0.012f, 0.012f, WOOD_DARK);
        beam(m, v3(x + 0.04f, c.y - d.y, c.z - d.z), v3(x + 0.04f, c.y + d.y, c.z + d.z), 0.012f, 0.012f, WOOD_DARK);
    }
    mesh_set_detail(m, old);
}

static void dock(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    const float top = 0.1f;
    quay(m, INSET, INSET + 0.03f, 3 - INSET, 3 - INSET, top, 2.5f, 2.86f, 0.5f, seed);
    for (int i = 0; i < 4; i++) {
        bollard(m, 0.3f + 0.7f * i, 0.24f, top);
    }
    // steps down to the water at the east end
    shape_stairs(m, 2.5f, 0.09f, 2.86f, 0.5f, -0.12f, top, FACE_NORTH, 5, color_vary(STONE, seed + 9, 0.03f));
    treadwheel_crane(m, 0.75f, 0.62f, top, 0.95f);
    // warehouse at the back
    color_t wall = color_vary(PLASTER_WARM, seed + 3, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 4, 0.06f);
    block(m, 0.2f, 1.98f, 2.8f, 2.82f, top, 0.38f, wall, roof, SHAPE_ROOF_GABLE_X, 0.24f);
    for (int i = 0; i < 3; i++) {
        shape_door(m, 0.75f + 0.75f * i, 1.98f, top + 0.05f, 0.15f, 0.22f, FACE_NORTH, 1, MARBLE_SHADE, WOOD_DARK);
    }
    windows_on(m, 0.2f, 2.82f, 2.8f, 2.82f, FACE_SOUTH, top + 0.17f, 3, 0.07f, 0.1f, 0);
    window(m, 0.2f, 2.4f, top + 0.17f, 0.07f, 0.1f, FACE_WEST, WOOD_DARK);
    window(m, 2.8f, 2.4f, top + 0.17f, 0.07f, 0.1f, FACE_EAST, WOOD_DARK);
    // open store on the east side with amphorae and crates
    mesh_box(m, 2.86f, top, 0.7f, 2.93f, top + 0.34f, 1.82f, color_vary(STONE, seed + 5, 0.04f), STONE);
    lean_to(m, 2.3f, 0.68f, 2.94f, 1.84f, top + 0.35f, top + 0.27f, FACE_WEST, roof, WOOD, 3);
    for (int i = 0; i < 4; i++) {
        amphora(m, 2.54f + 0.13f * (i & 1), 0.84f + 0.15f * (i >> 1), top - 0.01f, 0.2f, color_vary(0x9a5e3c, seed + 30 + i, 0.06f));
    }
    int old = mesh_set_detail(m, 1);
    mesh_box(m, 2.42f, top + 0.07f, 0.74f, 2.8f, top + 0.09f, 0.77f, WOOD, WOOD);
    mesh_box(m, 2.42f, top + 0.07f, 1.13f, 2.8f, top + 0.09f, 1.16f, WOOD, WOOD);
    mesh_set_detail(m, old);
    for (int i = 0; i < 6; i++) {
        float x = 2.5f + 0.12f * (i % 3), z = 1.38f + 0.13f * (i / 3);
        crate(m, x, z, top, 0.11f, color_vary(0x8a6a42, seed + 20 + i, 0.07f));
    }
    crate(m, 2.56f, 1.44f, top + 0.11f, 0.1f, color_vary(0x7a5a3a, seed + 26, 0.07f));
    crate(m, 2.68f, 1.42f, top + 0.11f, 0.1f, color_vary(0x8a6a42, seed + 27, 0.07f));
    // cargo landed on the quay
    for (int i = 0; i < 4; i++) {
        float x = 1.25f + 0.13f * (i & 1), z = 0.95f + 0.13f * (i >> 1);
        crate(m, x, z, top, 0.11f, color_vary(0x8a6a42, seed + 10 + i, 0.07f));
    }
    crate(m, 1.31f, 1.01f, top + 0.11f, 0.1f, color_vary(0x7a5a3a, seed + 15, 0.07f));
    for (int i = 0; i < 5; i++) {
        sack(m, 0.36f + 0.12f * (i % 3), 1.35f + 0.12f * (i / 3), top, 0.1f, color_vary(0xcdb27a, seed + 40 + i, 0.05f));
    }
    sack(m, 0.42f, 1.41f, top + 0.08f, 0.09f, color_vary(0xc4a870, seed + 46, 0.05f));
    basket(m, 1.85f, 1.05f, top, 0.05f, 0.05f, resource_color(RESOURCE_FRUIT));
    basket(m, 1.96f, 1.1f, top, 0.05f, 0.05f, resource_color(RESOURCE_OLIVES));
    cart(m, 1.7f, 1.6f, top, 0, 0xcdb27a, 2);
    // coiled rope and a net by the water
    old = mesh_set_detail(m, 1);
    mesh_cylinder(m, 1.6f, 0.3f, 0.05f, top, top + 0.025f, 7, 0x9a8a62, 0x7a6a48);
    lump(m, 2.05f, top, 0.35f, 0.14f, 0.04f, 0.1f, 0x7a7462, seed + 60);
    mesh_set_detail(m, old);
}

static void net_frame(mesh *m, float x0, float x1, float z, float y, float h, color_t net)
{
    post(m, x0, z, y, y + h, 0.012f, WOOD_DARK);
    post(m, x1, z, y, y + h, 0.012f, WOOD_DARK);
    beam(m, v3(x0, y + h - 0.01f, z), v3(x1, y + h - 0.01f, z), 0.014f, 0.014f, WOOD);
    vec3 a = v3(x0 + 0.015f, y + h - 0.015f, z), b = v3(x1 - 0.015f, y + h - 0.015f, z);
    vec3 c = v3(x1 - 0.02f, y + 0.08f, z + 0.01f), d = v3(x0 + 0.02f, y + 0.08f, z + 0.01f);
    vec3 mid = v3((x0 + x1) / 2, y + 0.04f, z + 0.015f);
    mesh_quad_out(m, a, b, c, d, v3(0, 0, z - 1), net);
    mesh_quad_out(m, a, b, c, d, v3(0, 0, z + 1), color_scale(net, 0.85f));
    mesh_tri_out(m, d, c, mid, v3(0, 0, z - 1), net);
    mesh_tri_out(m, d, c, mid, v3(0, 0, z + 1), color_scale(net, 0.85f));
}

static void wharf(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    const float top = 0.08f;
    // stone quay on the land side, timber jetty over the water
    quay(m, INSET, 0.95f, 2 - INSET, 2 - INSET, top, 0, 0, 0, seed);
    mesh_box(m, INSET, top - 0.04f, INSET, 2 - INSET, top, 0.95f, WOOD_DARK, color_vary(WOOD, seed + 2, 0.05f));
    for (int i = 0; i < 7; i++) {
        float x = INSET + 0.03f + (2 - 2 * INSET - 0.06f) * i / 6;
        post(m, x, INSET + 0.03f, -0.35f, top + 0.03f, 0.022f, WOOD_DARK);
        post(m, x, 0.5f, -0.35f, top - 0.04f, 0.02f, WOOD_DARK);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 1; i < 10; i++) {
        float z = INSET + (0.95f - INSET) * i / 10;
        mesh_quad(m, v3(INSET, top + 0.002f, z - 0.003f), v3(INSET, top + 0.002f, z + 0.003f),
            v3(2 - INSET, top + 0.002f, z + 0.003f), v3(2 - INSET, top + 0.002f, z - 0.003f), WOOD_DARK);
    }
    mesh_set_detail(m, old);
    // fishermen's hut
    block(m, 1.0f, 1.1f, 1.88f, 1.86f, top, 0.28f, color_vary(WOOD, seed + 3, 0.06f), color_vary(THATCH, seed + 4, 0.06f),
        SHAPE_ROOF_GABLE_X, 0.2f);
    shape_door(m, 1.25f, 1.1f, top + 0.05f, 0.09f, 0.16f, FACE_NORTH, 0, WOOD, WOOD_DARK);
    window(m, 1.6f, 1.1f, top + 0.13f, 0.07f, 0.08f, FACE_NORTH, WOOD_DARK);
    window(m, 1.0f, 1.48f, top + 0.13f, 0.07f, 0.08f, FACE_WEST, WOOD_DARK);
    window(m, 1.44f, 1.86f, top + 0.13f, 0.07f, 0.08f, FACE_SOUTH, 0);
    // nets drying on frames
    net_frame(m, 0.15f, 0.82f, 1.25f, top, 0.24f, 0x8a8470);
    net_frame(m, 0.15f, 0.82f, 1.62f, top, 0.24f, 0x7e7a66);
    // davit crane at the end of the jetty
    post(m, 1.4f, 0.34f, top, top + 0.42f, 0.02f, WOOD);
    beam(m, v3(1.4f, top + 0.4f, 0.38f), v3(1.4f, top + 0.42f, 0.09f), 0.025f, 0.025f, WOOD);
    old = mesh_set_detail(m, 1);
    beam(m, v3(1.4f, top + 0.2f, 0.34f), v3(1.4f, top + 0.4f, 0.2f), 0.016f, 0.016f, WOOD_DARK);
    beam(m, v3(1.4f, top + 0.42f, 0.1f), v3(1.4f, top + 0.24f, 0.1f), 0.005f, 0.005f, 0x8a7a5a);
    mesh_set_detail(m, old);
    basket(m, 1.4f, 0.1f, top + 0.16f, 0.04f, 0.05f, 0xa8b0b8);
    // catch in baskets, barrels and bollards
    for (int i = 0; i < 3; i++) {
        basket(m, 0.6f + 0.1f * i, 0.62f + 0.05f * (i & 1), top, 0.045f, 0.045f, color_vary(0xa8b0b8, seed + i, 0.05f));
    }
    barrel(m, 0.3f, 0.7f, top, 0.05f, 0.12f, color_vary(WOOD, seed + 5, 0.05f));
    barrel(m, 0.3f, 0.82f, top, 0.05f, 0.12f, color_vary(WOOD, seed + 6, 0.05f));
    for (int i = 0; i < 3; i++) {
        bollard(m, 0.25f + 0.8f * i, 0.16f, top);
    }
    lump(m, 1.1f, top, 0.5f, 0.15f, 0.045f, 0.1f, 0x7a7462, seed + 7);
    // an upturned boat on trestles
    old = mesh_set_detail(m, 1);
    post(m, 1.65f, 0.48f, top, top + 0.06f, 0.012f, WOOD_DARK);
    post(m, 1.65f, 0.78f, top, top + 0.06f, 0.012f, WOOD_DARK);
    mesh_set_detail(m, old);
    {
        vec3 a = v3(1.65f, top + 0.07f, 0.38f), c = v3(1.65f, top + 0.07f, 0.9f);
        for (int i = 0; i < 4; i++) {
            float a0 = PI_F * (float) i / 4, a1 = PI_F * (float) (i + 1) / 4;
            vec3 n0 = v3(cosf(a0), sinf(a0), 0), n1 = v3(cosf(a1), sinf(a1), 0);
            vec3 p0 = v3(a.x + n0.x * 0.08f, a.y + n0.y * 0.06f, 0.46f), p1 = v3(a.x + n1.x * 0.08f, a.y + n1.y * 0.06f, 0.46f);
            vec3 q0 = v3(a.x + n0.x * 0.08f, a.y + n0.y * 0.06f, 0.82f), q1 = v3(a.x + n1.x * 0.08f, a.y + n1.y * 0.06f, 0.82f);
            color_t hull = color_vary(0x6a4a2e, seed + 8, 0.05f);
            mesh_quad_smooth(m, p0, p1, q1, q0, n0, n1, n1, n0, hull);
            mesh_tri_out(m, p0, p1, v3(a.x, a.y, a.z), v3(a.x, a.y + 0.02f, 0.6f), hull);
            mesh_tri_out(m, q0, q1, v3(c.x, c.y, c.z), v3(c.x, c.y + 0.02f, 0.6f), hull);
        }
    }
}

static void shipyard(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    // ground on the land side
    const float sx0 = 0.55f, sx1 = 1.45f, za = 1.92f, zb = 0.08f, ya = 0.1f, yb = -0.08f;
    color_t ground = color_vary(0x9a8460, seed, 0.04f);
    mesh_flat(m, INSET, 1.0f, sx0, 2 - INSET, 0.008f, ground);
    mesh_flat(m, sx1, 1.0f, 2 - INSET, 2 - INSET, 0.008f, ground);
    // slipway sloping down into the water
    color_t slip = color_vary(STONE, seed + 1, 0.04f);
    vec3 in = v3(1, -0.5f, 1);
    mesh_quad_out(m, v3(sx0, ya, za), v3(sx1, ya, za), v3(sx1, yb, zb), v3(sx0, yb, zb), in, color_vary(PAVING, seed + 2, 0.03f));
    mesh_quad_out(m, v3(sx0, -0.35f, za), v3(sx0, ya, za), v3(sx0, yb, zb), v3(sx0, -0.35f, zb), in, slip);
    mesh_quad_out(m, v3(sx1, -0.35f, za), v3(sx1, ya, za), v3(sx1, yb, zb), v3(sx1, -0.35f, zb), in, slip);
    mesh_quad_out(m, v3(sx0, -0.35f, zb), v3(sx1, -0.35f, zb), v3(sx1, yb, zb), v3(sx0, yb, zb), v3(1, -0.2f, 1), slip);
    mesh_quad_out(m, v3(sx0, 0, za), v3(sx1, 0, za), v3(sx1, ya, za), v3(sx0, ya, za), v3(1, -0.2f, 1), slip);
    // workers' jetty beside the slip
    mesh_box(m, 1.55f, 0.02f, INSET, 1.9f, 0.05f, 1.02f, WOOD_DARK, color_vary(WOOD, seed + 8, 0.05f));
    for (int i = 0; i < 2; i++) {
        post(m, 1.57f, INSET + 0.02f + 0.9f * i, -0.35f, 0.06f, 0.018f, WOOD_DARK);
        post(m, 1.88f, INSET + 0.02f + 0.9f * i, -0.35f, 0.06f, 0.018f, WOOD_DARK);
    }
#define RAMP_Y(z) (yb + (ya - yb) * ((z) - zb) / (za - zb))
    // timber ways on the slipway
    beam(m, v3(0.8f, ya + 0.012f, za), v3(0.8f, yb + 0.012f, zb), 0.04f, 0.024f, WOOD_DARK);
    beam(m, v3(1.2f, ya + 0.012f, za), v3(1.2f, yb + 0.012f, zb), 0.04f, 0.024f, WOOD_DARK);
    // the ship on the stocks: keel, stem, sternpost, ribs, some planking and the gunwales
    const float kb = 0.3f, ke = 1.66f, lift = 0.11f;
    color_t timber = color_vary(0x9a7448, seed + 3, 0.05f);
    color_t dark = color_scale(timber, 0.8f);
    vec3 keel0 = v3(1, RAMP_Y(kb) + lift, kb), keel1 = v3(1, RAMP_Y(ke) + lift, ke);
    beam(m, keel0, keel1, 0.035f, 0.035f, dark);
    for (int i = 0; i < 3; i++) {
        float z = 0.5f + 0.48f * i;
        float y0 = RAMP_Y(z) + 0.012f;
        mesh_box_c(m, 1, z, 0.05f, 0.035f, y0, RAMP_Y(z) + lift - 0.015f, WOOD_DARK, WOOD);
    }
    vec3 stem[4] = { keel0, v3(1, keel0.y + 0.1f, kb - 0.1f), v3(1, keel0.y + 0.28f, kb - 0.15f), v3(1, keel0.y + 0.42f, kb - 0.12f) };
    for (int i = 0; i < 3; i++) {
        beam(m, stem[i], stem[i + 1], 0.03f, 0.03f, dark);
    }
    vec3 stern[3] = { keel1, v3(1, keel1.y + 0.14f, ke + 0.08f), v3(1, keel1.y + 0.36f, ke + 0.14f) };
    for (int i = 0; i < 2; i++) {
        beam(m, stern[i], stern[i + 1], 0.03f, 0.03f, dark);
    }
    const int ribs = 7;
    vec3 bilge[2][7], top_pts[2][7], low[7];
    for (int i = 0; i < ribs; i++) {
        float t = (i + 0.5f) / ribs;
        float z = kb + (ke - kb) * t;
        float half = 0.26f * sqrtf(sinf(PI_F * t)) + 0.02f;
        float yk = RAMP_Y(z) + lift;
        low[i] = v3(1, yk, z);
        for (int s = 0; s < 2; s++) {
            float sg = s ? 1.0f : -1.0f;
            bilge[s][i] = v3(1 + sg * half * 0.85f, yk + 0.07f, z);
            top_pts[s][i] = v3(1 + sg * half, yk + 0.27f + 0.06f * fabsf(t - 0.5f), z);
            beam(m, low[i], bilge[s][i], 0.022f, 0.022f, timber);
            beam(m, bilge[s][i], top_pts[s][i], 0.022f, 0.022f, timber);
        }
    }
    // planking on the bottom and gunwales along the rib tops
    for (int s = 0; s < 2; s++) {
        for (int i = 0; i < ribs - 1; i++) {
            vec3 a = low[i], bb = bilge[s][i], c = bilge[s][i + 1], d = low[i + 1];
            vec3 outward = v3(s ? 10.0f : -10.0f, -2, (a.z + d.z) / 2);
            vec3 inward = v3(1, a.y + 1, (a.z + d.z) / 2);
            mesh_quad_out(m, a, bb, c, d, inward, timber);
            mesh_quad_out(m, a, bb, c, d, outward, dark);
        }
        beam(m, stem[2], top_pts[s][0], 0.02f, 0.02f, timber);
        beam(m, top_pts[s][0], top_pts[s][3], 0.02f, 0.02f, timber);
        beam(m, top_pts[s][3], top_pts[s][ribs - 1], 0.02f, 0.02f, timber);
        beam(m, top_pts[s][ribs - 1], stern[2], 0.02f, 0.02f, timber);
    }
    // shores propping the hull
    int old = mesh_set_detail(m, 1);
    for (int s = 0; s < 2; s++) {
        for (int i = 1; i < ribs; i += 3) {
            vec3 p = bilge[s][i];
            float sg = s ? 1.0f : -1.0f;
            beam(m, v3(1 + sg * 0.42f, RAMP_Y(p.z) + 0.012f, p.z), v3(p.x + sg * 0.015f, p.y + 0.05f, p.z), 0.018f, 0.018f, WOOD_DARK);
        }
    }
    mesh_set_detail(m, old);
#undef RAMP_Y
    // shed and timber on the land
    lean_to(m, 0.08f, 1.3f, 0.5f, 1.92f, 0.32f, 0.24f, FACE_EAST, color_vary(TERRACOTTA, seed + 5, 0.06f), WOOD, 3);
    mesh_box(m, 0.08f, 0, 1.3f, 0.11f, 0.32f, 1.92f, color_vary(WOOD, seed + 6, 0.05f), WOOD);
    for (int l = 0; l < 3; l++) {
        mesh_box(m, 0.15f, 0.03f * l, 1.4f, 0.4f, 0.03f * l + 0.026f, 1.85f - 0.02f * l, 0xb08a58, 0xc8a26a);
    }
    color_t bark = color_vary(0x6e5236, seed + 7, 0.05f);
    log_z(m, 1.2f, 1.9f, 0.04f, 1.62f, 0.04f, bark);
    log_z(m, 1.2f, 1.9f, 0.04f, 1.71f, 0.04f, bark);
    // a curved timber waiting to become a rib
    old = mesh_set_detail(m, 1);
    beam(m, v3(1.84f, 0.02f, 1.25f), v3(1.86f, 0.05f, 1.45f), 0.03f, 0.03f, timber);
    beam(m, v3(1.86f, 0.05f, 1.45f), v3(1.82f, 0.12f, 1.6f), 0.03f, 0.03f, timber);
    mesh_set_detail(m, old);
    bollard(m, 0.3f, 1.05f, 0.008f);
}

int models_industry(mesh *out, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 747796405u;
    switch (b->type) {
        case BUILDING_MARKET: market(out, seed); return MODEL_ROTATABLE;
        case BUILDING_GRANARY: granary(out, seed); return MODEL_ROTATABLE;
        case BUILDING_WAREHOUSE: warehouse(out, seed); return MODEL_ROTATABLE;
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
        case BUILDING_MARBLE_QUARRY: marble_quarry(out, seed); return MODEL_ROTATABLE;
        case BUILDING_IRON_MINE: iron_mine(out, seed); return MODEL_ROTATABLE;
        case BUILDING_TIMBER_YARD: timber_yard(out, seed); return MODEL_ROTATABLE;
        case BUILDING_CLAY_PIT: clay_pit(out, seed); return MODEL_ROTATABLE;
        case BUILDING_WINE_WORKSHOP: wine_workshop(out, seed); return MODEL_ROTATABLE;
        case BUILDING_OIL_WORKSHOP: oil_workshop(out, seed); return MODEL_ROTATABLE;
        case BUILDING_WEAPONS_WORKSHOP: weapons_workshop(out, seed); return MODEL_ROTATABLE;
        case BUILDING_FURNITURE_WORKSHOP: furniture_workshop(out, seed); return MODEL_ROTATABLE;
        case BUILDING_POTTERY_WORKSHOP: pottery_workshop(out, seed); return MODEL_ROTATABLE;
        default:
            return -1;
    }
}
