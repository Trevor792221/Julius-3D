// Houses: tents, shacks, hovels, casae, insulae, villas and palaces
//
// Every level should look clearly richer than the one below it: canvas tents, timber and wattle
// shacks, mud-brick hovels with yards, plastered casae with tiled roofs and gardens, apartment
// blocks with shops and balconies, domus villas around an atrium and a peristyle, and palaces with
// porticoes, pools, statues and a domed hall.
//
// The small houses are built as "units" around the origin with their front towards +z, and then
// turned and moved into place, so merged 2x2 houses can be clusters of units around a shared yard.

#include "models_internal.h"

#define OPENING 0x231c16
#define WATTLE 0x8b6b47
#define DAUB 0xb59a74
#define HIDE 0x9a7a52
#define EMBER 0xe0662a
#define FLAME 0xf2b443
#define ROPE 0xc9b88c
#define BRICK 0xa65a3c
#define FIELDSTONE 0x8c8579
#define BLANKET_RED 0x9a3a32
#define BLANKET_BLUE 0x3d5a8a
#define TRAVERTINE 0xe2dccb
#define IRON_POT 0x3c3a38
#define VINE 0x557d2e
#define HAY 0xcfb060

// ---------------------------------------------------------------------------------------------
// Small helpers

static const float FNX[4] = { 0, 1, 0, -1 };
static const float FNZ[4] = { -1, 0, 1, 0 };

static int pick(unsigned int seed, int n, int count)
{
    int i = (int) (rnd(seed, n) * count);
    return i >= count ? count - 1 : i;
}

static color_t plaster_color(unsigned int seed, int n)
{
    static const color_t COLORS[] = { 0xe9e1cd, 0xe6d9bc, 0xe4cda4, 0xdfc4aa, 0xebdfc6, 0xdcbf8f };
    return color_vary(COLORS[pick(seed, n, 6)], seed + (unsigned int) n, 0.025f);
}

static color_t shutter_color(unsigned int seed, int n)
{
    static const color_t COLORS[] = { 0x4f6b3a, 0x3f5f7a, 0x6b4a2e, 0x7d3428, 0x5a6440 };
    return COLORS[pick(seed, n, 5)];
}

static color_t cloth_color(unsigned int seed, int n)
{
    static const color_t COLORS[] = { 0xa83232, 0x3e6a9a, 0xc99a2e, 0x2f7a5a, 0x8a3f7a, 0xd06a2a };
    return COLORS[pick(seed, n, 6)];
}

/** Point on a wall: (x, z) on the wall surface, s along the wall, y up, d out of the wall */
static vec3 fp(int f, float x, float z, float s, float y, float d)
{
    float nx = FNX[f & 3], nz = FNZ[f & 3];
    return v3(x - nz * s + nx * d, y, z + nx * s + nz * d);
}

/** Quad on a wall, d out from its surface */
static void fquad(mesh *m, int f, float x, float z, float s0, float s1, float y0, float y1, float d, color_t c)
{
    mesh_quad_out(m, fp(f, x, z, s0, y0, d), fp(f, x, z, s1, y0, d), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        fp(f, x, z, (s0 + s1) / 2, (y0 + y1) / 2, d - 1), c);
}

/** Block sticking out of a wall by d: front, top and ends (and the bottom if asked) */
static void fslab(mesh *m, int f, float x, float z, float s0, float s1, float y0, float y1, float d, color_t side,
    color_t top, int bottom)
{
    vec3 in = fp(f, x, z, (s0 + s1) / 2, (y0 + y1) / 2, d * 0.5f);
    mesh_quad_out(m, fp(f, x, z, s0, y0, d), fp(f, x, z, s1, y0, d), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        in, side);
    mesh_quad_out(m, fp(f, x, z, s0, y1, 0), fp(f, x, z, s1, y1, 0), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        in, top);
    mesh_quad_out(m, fp(f, x, z, s0, y0, 0), fp(f, x, z, s0, y0, d), fp(f, x, z, s0, y1, d), fp(f, x, z, s0, y1, 0),
        in, side);
    mesh_quad_out(m, fp(f, x, z, s1, y0, 0), fp(f, x, z, s1, y0, d), fp(f, x, z, s1, y1, d), fp(f, x, z, s1, y1, 0),
        in, side);
    if (bottom) {
        mesh_quad_out(m, fp(f, x, z, s0, y0, 0), fp(f, x, z, s1, y0, 0), fp(f, x, z, s1, y0, d),
            fp(f, x, z, s0, y0, d), in, color_scale(side, 0.8f));
    }
}

/** Thin ledge on a wall: front and top only */
static void fledge(mesh *m, int f, float x, float z, float s0, float s1, float y0, float y1, float d, color_t c)
{
    vec3 in = fp(f, x, z, (s0 + s1) / 2, (y0 + y1) / 2 - 0.5f, d * 0.5f - 0.5f);
    mesh_quad_out(m, fp(f, x, z, s0, y0, d), fp(f, x, z, s1, y0, d), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        fp(f, x, z, (s0 + s1) / 2, (y0 + y1) / 2, d - 1), color_scale(c, 0.9f));
    mesh_quad_out(m, fp(f, x, z, s0, y1, 0), fp(f, x, z, s1, y1, 0), fp(f, x, z, s1, y1, d), fp(f, x, z, s0, y1, d),
        in, c);
}

/** Framed window with a sill and (if shutter is not 0) open shutters */
static void window_at(mesh *m, int f, float x, float z, float y, float w, float h, color_t frame, color_t shutter)
{
    float hw = w / 2, fw = 0.011f;
    fquad(m, f, x, z, -hw, hw, y, y + h, 0.008f, OPENING);
    int old = mesh_set_detail(m, 1);
    fquad(m, f, x, z, -hw - fw, hw + fw, y - fw * 0.5f, y + h + fw, 0.004f, frame);
    fledge(m, f, x, z, -hw - fw * 1.6f, hw + fw * 1.6f, y - fw - 0.008f, y - fw * 0.5f, 0.02f, frame);
    if (shutter) {
        color_t s = color_scale(shutter, 0.92f);
        fquad(m, f, x, z, -hw - fw - hw * 0.9f, -hw - fw - 0.002f, y, y + h, 0.009f, s);
        fquad(m, f, x, z, hw + fw + 0.002f, hw + fw + hw * 0.9f, y, y + h, 0.009f, s);
    }
    mesh_set_detail(m, old);
}

/** Two windows side by side in one frame, with a shared sill */
static void window_pair(mesh *m, int f, float x, float z, float y, float w, float h, color_t frame)
{
    const float gap = 0.018f, fw = 0.011f;
    fquad(m, f, x, z, -gap / 2 - w, -gap / 2, y, y + h, 0.008f, OPENING);
    fquad(m, f, x, z, gap / 2, gap / 2 + w, y, y + h, 0.008f, OPENING);
    int old = mesh_set_detail(m, 1);
    fquad(m, f, x, z, -gap / 2 - w - fw, gap / 2 + w + fw, y - fw * 0.5f, y + h + fw, 0.004f, frame);
    fledge(m, f, x, z, -gap / 2 - w - fw * 1.6f, gap / 2 + w + fw * 1.6f, y - fw - 0.008f, y - fw * 0.5f, 0.02f, frame);
    mesh_set_detail(m, old);
}

/** Small window: an opening with a frame only */
static void small_window(mesh *m, int f, float x, float z, float y, float w, float h, color_t frame)
{
    fquad(m, f, x, z, -w / 2, w / 2, y, y + h, 0.008f, OPENING);
    int old = mesh_set_detail(m, 1);
    fquad(m, f, x, z, -w / 2 - 0.01f, w / 2 + 0.01f, y - 0.008f, y + h + 0.01f, 0.004f, frame);
    mesh_set_detail(m, old);
}

/** Door with a frame, a lintel and (if step) a stone step */
static void door_at(mesh *m, int f, float x, float z, float y, float w, float h, color_t frame, color_t door,
    int step)
{
    float hw = w / 2, fw = 0.013f;
    fquad(m, f, x, z, -hw, hw, y, y + h, 0.008f, door);
    int old = mesh_set_detail(m, 1);
    fquad(m, f, x, z, -hw - fw, hw + fw, y, y + h + fw, 0.004f, frame);
    fledge(m, f, x, z, -hw - fw * 1.5f, hw + fw * 1.5f, y + h + fw * 0.4f, y + h + fw * 1.5f, 0.018f, frame);
    // planks
    color_t dark = color_scale(door, 0.75f);
    fquad(m, f, x, z, -0.003f, 0.003f, y + 0.01f, y + h - 0.01f, 0.01f, dark);
    mesh_set_detail(m, old);
    if (step) {
        old = mesh_set_detail(m, 1);
        fslab(m, f, x, z, -hw - fw * 2, hw + fw * 2, 0, y + 0.02f, 0.05f, color_scale(STONE, 0.95f), STONE, 0);
        mesh_set_detail(m, old);
    }
}

/** Moves the triangles added since `start`: scaled, turned by q quarter turns around the origin, moved */
static void place_since(mesh *m, int start, int q, float scale, float dx, float dz)
{
    static const float C[4] = { 1, 0, -1, 0 };
    static const float S[4] = { 0, 1, 0, -1 };
    float c = C[q & 3], s = S[q & 3];
    for (int i = start; i < m->count; i++) {
        r3d_vertex *v = &m->v[i];
        float x = v->x * scale, z = v->z * scale;
        v->x = x * c - z * s + dx;
        v->z = x * s + z * c + dz;
        v->y *= scale;
        vec3 n = m->vertex_normals[i];
        m->vertex_normals[i] = v3(n.x * c - n.z * s, n.y, n.x * s + n.z * c);
    }
    for (int t = start / 3; t < m->count / 3; t++) {
        vec3 n = m->normals[t];
        m->normals[t] = v3(n.x * c - n.z * s, n.y, n.x * s + n.z * c);
    }
}

/** Quarter turns that make a unit's front (+z) face the direction (dx, dz) */
static int turns_to_face(int dx, int dz)
{
    if (dz > 0) {
        return 0;
    }
    if (dx < 0) {
        return 1;
    }
    if (dz < 0) {
        return 2;
    }
    return 3;
}

/** Smooth low-poly lump (24 triangles) for bushes, sacks, foliage */
static void lump(mesh *m, float cx, float cy, float cz, float rx, float ry, float rz, color_t color)
{
    const int segments = 6, rings = 3;
    for (int r = 0; r < rings; r++) {
        float b0 = (float) (-M_PI / 2 + M_PI * r / rings);
        float b1 = (float) (-M_PI / 2 + M_PI * (r + 1) / rings);
        for (int i = 0; i < segments; i++) {
            float a0 = (float) (2 * M_PI * (i + 0.5 * r) / segments);
            float a1 = (float) (2 * M_PI * (i + 1 + 0.5 * r) / segments);
            float ua[4] = { a0, a1, a1, a0 };
            float ub[4] = { b0, b0, b1, b1 };
            vec3 p[4], n[4];
            for (int k = 0; k < 4; k++) {
                float ex = cosf(ub[k]) * cosf(ua[k]), ey = sinf(ub[k]), ez = cosf(ub[k]) * sinf(ua[k]);
                p[k] = v3(cx + rx * ex, cy + ry * ey, cz + rz * ez);
                n[k] = v3(ex / rx, ey / ry, ez / rz);
            }
            color_t c = r == 0 ? color_scale(color, 0.8f) : color;
            if (r == 0) {
                mesh_tri_smooth(m, p[0], p[2], p[3], n[0], n[2], n[3], c);
            } else if (r == rings - 1) {
                mesh_tri_smooth(m, p[0], p[1], p[2], n[0], n[1], n[2], c);
            } else {
                mesh_quad_smooth(m, p[0], p[1], p[2], p[3], n[0], n[1], n[2], n[3], c);
            }
        }
    }
}

/** Round log or bar from a to b (horizontal-ish), with end caps */
static void log_between(mesh *m, vec3 a, vec3 b, float r, int sides, color_t bark, color_t end)
{
    vec3 d = v3_normalize(v3_sub(b, a));
    vec3 u = fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
    vec3 v = v3_normalize(v3_cross(d, u));
    u = v3_cross(v, d);
    vec3 mid = v3_scale(v3_add(a, b), 0.5f);
    for (int i = 0; i < sides; i++) {
        float a0 = (float) (2 * M_PI * i / sides), a1 = (float) (2 * M_PI * (i + 1) / sides);
        vec3 n0 = v3_add(v3_scale(u, cosf(a0)), v3_scale(v, sinf(a0)));
        vec3 n1 = v3_add(v3_scale(u, cosf(a1)), v3_scale(v, sinf(a1)));
        vec3 p0 = v3_add(a, v3_scale(n0, r)), p1 = v3_add(a, v3_scale(n1, r));
        vec3 q0 = v3_add(b, v3_scale(n0, r)), q1 = v3_add(b, v3_scale(n1, r));
        mesh_quad_smooth(m, p0, p1, q1, q0, n0, n1, n1, n0, bark);
        if (end) {
            mesh_tri_out(m, a, p0, p1, mid, end);
            mesh_tri_out(m, b, q0, q1, mid, end);
        }
    }
}

/** Thin rope strip from a to b, facing up */
static void rope(mesh *m, vec3 a, vec3 b)
{
    vec3 d = v3_sub(b, a);
    vec3 side = v3_cross(d, v3(0, 1, 0));
    if (v3_dot(side, side) < 1e-8f) {
        return;
    }
    side = v3_scale(v3_normalize(side), 0.0035f);
    vec3 below = v3((a.x + b.x) / 2, (a.y + b.y) / 2 - 1, (a.z + b.z) / 2);
    mesh_quad_out(m, v3_sub(a, side), v3_add(a, side), v3_add(b, side), v3_sub(b, side), below, ROPE);
}

/** Irregular patch of ground (dirt, gravel, grass) slightly above the terrain */
static void ground_patch(mesh *m, float cx, float cz, float rx, float rz, float y, color_t color, unsigned int seed)
{
    const int n = 8;
    vec3 c = v3(cx, y, cz);
    vec3 below = v3(cx, y - 1, cz);
    for (int i = 0; i < n; i++) {
        float a0 = (float) (2 * M_PI * i / n), a1 = (float) (2 * M_PI * (i + 1) / n);
        float f0 = 0.85f + 0.15f * rnd(seed, i), f1 = 0.85f + 0.15f * rnd(seed, (i + 1) % n);
        mesh_tri_out(m, c, v3(cx + cosf(a0) * rx * f0, y, cz + sinf(a0) * rz * f0),
            v3(cx + cosf(a1) * rx * f1, y, cz + sinf(a1) * rz * f1), below, color);
    }
}

/** Small tree: a tapering trunk and a leafy crown of one or two lumps */
static void little_tree(mesh *m, float x, float z, float y, float h, float r, color_t leaf, unsigned int seed)
{
    float tr[] = { r * 0.16f, r * 0.1f };
    float th[] = { 0, h * 0.6f };
    shape_lathe(m, x, y, z, tr, th, 2, 5, WOOD_DARK, 0);
    lump(m, x, y + h * 0.66f, z, r, h * 0.36f, r, color_vary(leaf, seed, 0.08f));
    int old = mesh_set_detail(m, 1);
    float a = rnd(seed, 1) * 6.28f;
    lump(m, x + cosf(a) * r * 0.45f, y + h * 0.82f, z + sinf(a) * r * 0.45f, r * 0.6f, h * 0.22f, r * 0.6f,
        color_vary(color_scale(leaf, 1.1f), seed + 1, 0.06f));
    mesh_set_detail(m, old);
}

/** Row of crops: a low green ridge along x */
static void crop_row(mesh *m, float x0, float x1, float z, float w, float h, color_t c)
{
    vec3 in = v3((x0 + x1) / 2, 0, z);
    mesh_quad_out(m, v3(x0, 0.006f, z - w), v3(x1, 0.006f, z - w), v3(x1, h, z), v3(x0, h, z), in, c);
    mesh_quad_out(m, v3(x0, 0.006f, z + w), v3(x1, 0.006f, z + w), v3(x1, h, z), v3(x0, h, z), in,
        color_scale(c, 1.08f));
    mesh_tri_out(m, v3(x0, 0.006f, z - w), v3(x0, 0.006f, z + w), v3(x0, h, z), in, color_scale(c, 0.9f));
    mesh_tri_out(m, v3(x1, 0.006f, z - w), v3(x1, 0.006f, z + w), v3(x1, h, z), in, color_scale(c, 0.9f));
}

/** Upright post */
static void post(mesh *m, float x, float z, float y0, float y1, float r, color_t c)
{
    if (r >= 0.01f) {
        mesh_box_c(m, x, z, r, r, y0, y1, color_scale(c, 0.9f), c);
        return;
    }
    vec3 in = v3(x, (y0 + y1) / 2, z);
    color_t side = color_scale(c, 0.9f);
    static const float CX[4] = { -1, 1, 1, -1 };
    static const float CZ[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        vec3 a0 = v3(x + CX[i] * r, y0, z + CZ[i] * r), b0 = v3(x + CX[j] * r, y0, z + CZ[j] * r);
        mesh_quad_out(m, a0, b0, v3(b0.x, y1, b0.z), v3(a0.x, y1, a0.z), in, side);
    }
}

/** Flat horizontal disc facing up */
static void disc(mesh *m, float x, float z, float y, float r, int segments, color_t c)
{
    vec3 center = v3(x, y, z), below = v3(x, y - 1, z);
    for (int i = 0; i < segments; i++) {
        float a0 = (float) (2 * M_PI * i / segments), a1 = (float) (2 * M_PI * (i + 1) / segments);
        mesh_tri_out(m, center, v3(x + r * cosf(a0), y, z + r * sinf(a0)), v3(x + r * cosf(a1), y, z + r * sinf(a1)),
            below, c);
    }
}

/** Storage jar or amphora standing on the ground */
static void jar(mesh *m, float x, float z, float y, float h, color_t c)
{
    float r[] = { h * 0.17f, h * 0.31f, h * 0.12f, h * 0.15f };
    float hh[] = { 0, h * 0.5f, h * 0.88f, h };
    shape_lathe(m, x, y, z, r, hh, 4, 6, c, 0);
}

/** Cooking pot (open, dark inside) */
static void pot(mesh *m, float x, float z, float y, float r, color_t c)
{
    float pr[] = { r * 0.6f, r, r * 0.85f };
    float ph[] = { 0, r * 0.7f, r * 1.2f };
    shape_lathe(m, x, y, z, pr, ph, 3, 6, c, 0);
    disc(m, x, z, y + r * 1.1f, r * 0.8f, 6, OPENING);
}

/** Box with a darker band: crate */
static void crate(mesh *m, float x, float z, float s, color_t c)
{
    mesh_box_c(m, x, z, s / 2, s / 2, 0, s, color_scale(c, 0.88f), c);
    int old = mesh_set_detail(m, 1);
    mesh_flat(m, x - s / 2, z - 0.006f, x + s / 2, z + 0.006f, s + 0.003f, color_scale(c, 0.7f));
    mesh_set_detail(m, old);
}

/** Ring of stones with embers, a couple of logs and a small flame; with a pot on a tripod if asked */
static void campfire(mesh *m, float x, float z, int with_pot, unsigned int seed)
{
    mesh_cylinder(m, x, z, 0.055f, 0, 0.022f, 6, FIELDSTONE, color_scale(FIELDSTONE, 0.8f));
    disc(m, x, z, 0.026f, 0.04f, 6, 0x3a302a);
    int old = mesh_set_detail(m, 1);
    float a = rnd(seed, 3) * 3.0f;
    for (int i = 0; i < 2; i++) {
        float aa = a + i * 1.6f;
        vec3 p = v3(x - cosf(aa) * 0.04f, 0.03f, z - sinf(aa) * 0.04f);
        vec3 q = v3(x + cosf(aa) * 0.04f, 0.036f, z + sinf(aa) * 0.04f);
        log_between(m, p, q, 0.008f, 3, WOOD_DARK, 0);
    }
    mesh_set_detail(m, old);
    mesh_cone(m, x, z, 0.022f, 0.026f, 0.085f, 5, FLAME);
    mesh_cone(m, x + 0.01f, z - 0.006f, 0.016f, 0.026f, 0.06f, 4, EMBER);
    if (with_pot) {
        old = mesh_set_detail(m, 1);
        float top = 0.15f;
        for (int i = 0; i < 3; i++) {
            float aa = (float) (i * 2.094 + 0.4);
            vec3 foot = v3(x + cosf(aa) * 0.07f, 0, z + sinf(aa) * 0.07f);
            vec3 side = v3(-sinf(aa) * 0.004f, 0, cosf(aa) * 0.004f);
            mesh_quad_out(m, v3_sub(foot, side), v3_add(foot, side), v3(x + side.x, top, z + side.z),
                v3(x - side.x, top, z - side.z), v3(x, top * 0.4f, z), WOOD_DARK);
        }
        pot(m, x, z, 0.075f, 0.026f, IRON_POT);
        mesh_set_detail(m, old);
    }
}

/** Blanket roll lying on the ground */
static void bedroll(mesh *m, float x, float z, float len, int along_x, color_t c)
{
    float hx = along_x ? len / 2 : 0.04f, hz = along_x ? 0.04f : len / 2;
    mesh_box(m, x - hx, 0, z - hz, x + hx, 0.008f, z + hz, color_scale(c, 0.85f), c);
    int old = mesh_set_detail(m, 1);
    vec3 a = along_x ? v3(x + hx - 0.02f, 0.022f, z - hz) : v3(x - hx, 0.022f, z + hz - 0.02f);
    vec3 b = along_x ? v3(x + hx - 0.02f, 0.022f, z + hz) : v3(x + hx, 0.022f, z + hz - 0.02f);
    log_between(m, a, b, 0.018f, 6, color_scale(c, 0.95f), color_scale(c, 0.7f));
    mesh_set_detail(m, old);
}

/** Stack of firewood logs along x */
static void woodpile(mesh *m, float x, float z, float len, int rows, int along_x)
{
    int old = mesh_set_detail(m, 1);
    for (int r = 0; r < rows; r++) {
        int count = rows - r + 1;
        for (int i = 0; i < count; i++) {
            float o = (i - (count - 1) / 2.0f) * 0.03f;
            float y = 0.015f + r * 0.025f;
            vec3 a = along_x ? v3(x - len / 2, y, z + o) : v3(x + o, y, z - len / 2);
            vec3 b = along_x ? v3(x + len / 2, y, z + o) : v3(x + o, y, z + len / 2);
            log_between(m, a, b, 0.014f, 4, color_scale(WOOD, 0.9f + 0.05f * (float) ((i + r) & 1)), 0xb08a5a);
        }
    }
    mesh_set_detail(m, old);
}

/** Wattle hurdle fence panel from (x0, z0) to (x1, z1), seen from both sides, with posts */
static void hurdle(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c)
{
    vec3 a = v3(x0, 0, z0), b = v3(x1, 0, z1), b2 = v3(x1, h, z1), a2 = v3(x0, h, z0);
    float dx = z1 - z0, dz = -(x1 - x0);
    vec3 mid = v3((x0 + x1) / 2, h / 2, (z0 + z1) / 2);
    mesh_quad_out(m, a, b, b2, a2, v3(mid.x + dx, mid.y, mid.z + dz), c);
    mesh_quad_out(m, a, b, b2, a2, v3(mid.x - dx, mid.y, mid.z - dz), color_scale(c, 0.85f));
    int old = mesh_set_detail(m, 1);
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    int posts = len > 0.3f ? 3 : 2;
    for (int i = 0; i < posts; i++) {
        float t = (float) i / (posts - 1);
        post(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, 0, h + 0.02f, 0.007f, WOOD_DARK);
    }
    mesh_set_detail(m, old);
}

/**
 * Sloping slab roof (lean-to) over x0..x1, z0..z1: high edge at yh, low edge at yl on side `low`
 */
static void pent_roof(mesh *m, float x0, float z0, float x1, float z1, float yl, float yh, int low, float th,
    color_t top, color_t edge)
{
    float xs[4] = { x0, x1, x1, x0 }, zs[4] = { z0, z0, z1, z1 }, ys[4];
    for (int i = 0; i < 4; i++) {
        int is_low = (low == FACE_NORTH && zs[i] == z0) || (low == FACE_SOUTH && zs[i] == z1) ||
            (low == FACE_WEST && xs[i] == x0) || (low == FACE_EAST && xs[i] == x1);
        ys[i] = is_low ? yl : yh;
    }
    vec3 t[4], b[4];
    for (int i = 0; i < 4; i++) {
        t[i] = v3(xs[i], ys[i], zs[i]);
        b[i] = v3(xs[i], ys[i] - th, zs[i]);
    }
    vec3 c = v3((x0 + x1) / 2, (yl + yh) / 2 - th / 2, (z0 + z1) / 2);
    mesh_quad_out(m, t[0], t[1], t[2], t[3], v3(c.x, c.y - 1, c.z), top);
    mesh_quad_out(m, b[0], b[1], b[2], b[3], v3(c.x, c.y + 1, c.z), color_scale(top, 0.6f));
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        mesh_quad_out(m, b[i], b[j], t[j], t[i], c, edge);
    }
}

// local roof frame: u along the ridge, w across it
static vec3 rp(int axis, float u, float y, float w)
{
    return axis ? v3(w, y, u) : v3(u, y, w);
}

/**
 * Thick thatched roof over the walls x0..x1, z0..z1 (tops at y): gable with the ridge along x
 * (axis 0) or z (axis 1), or hip. The middle of a gable ridge sags by `sag`. Returns the top.
 */
static float thatch_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float rise, int axis, int hip,
    float o, float sag, color_t thatch, color_t gable)
{
    const float th = 0.04f;
    color_t under = color_scale(thatch, 0.5f), edge = color_scale(thatch, 0.72f);
    color_t roll = color_scale(thatch, 0.84f);
    if (hip) {
        float half = fminf(x1 - x0, z1 - z0) / 2;
        float slope = rise / half;
        float ye = y - o * slope, yr = y + rise;
        float X0 = x0 - o, X1 = x1 + o, Z0 = z0 - o, Z1 = z1 + o;
        int along_x = (x1 - x0) >= (z1 - z0);
        float hw = half + o;
        vec3 r0, r1;
        if (along_x) {
            r0 = v3(X0 + hw, yr, (z0 + z1) / 2);
            r1 = v3(X1 - hw, yr, (z0 + z1) / 2);
        } else {
            r0 = v3((x0 + x1) / 2, yr, Z0 + hw);
            r1 = v3((x0 + x1) / 2, yr, Z1 - hw);
        }
        vec3 in = v3((x0 + x1) / 2, y - 0.2f, (z0 + z1) / 2);
        vec3 c00 = v3(X0, ye, Z0), c10 = v3(X1, ye, Z0), c11 = v3(X1, ye, Z1), c01 = v3(X0, ye, Z1);
        if (along_x) {
            mesh_quad_out(m, c00, c10, r1, r0, in, thatch);
            mesh_quad_out(m, c01, c11, r1, r0, in, thatch);
            mesh_tri_out(m, c00, c01, r0, in, color_scale(thatch, 0.96f));
            mesh_tri_out(m, c10, c11, r1, in, color_scale(thatch, 0.96f));
        } else {
            mesh_quad_out(m, c00, c01, r1, r0, in, thatch);
            mesh_quad_out(m, c10, c11, r1, r0, in, thatch);
            mesh_tri_out(m, c00, c10, r0, in, color_scale(thatch, 0.96f));
            mesh_tri_out(m, c01, c11, r1, in, color_scale(thatch, 0.96f));
        }
        vec3 mid = v3((x0 + x1) / 2, ye, (z0 + z1) / 2);
        vec3 cs[4] = { c00, c10, c11, c01 };
        for (int i = 0; i < 4; i++) {
            vec3 a = cs[i], b = cs[(i + 1) & 3];
            mesh_quad_out(m, a, b, v3(b.x, b.y - th, b.z), v3(a.x, a.y - th, a.z), mid, edge);
        }
        mesh_quad_out(m, v3(X0, ye - th, Z0), v3(X1, ye - th, Z0), v3(X1, ye - th, Z1), v3(X0, ye - th, Z1),
            v3(mid.x, ye + 1, mid.z), under);
        int old = mesh_set_detail(m, 1);
        // ridge roll and hip rolls
        vec3 ends[2] = { r0, r1 };
        if (along_x) {
            mesh_quad_out(m, v3(r0.x - 0.02f, yr - 0.012f, r0.z - 0.03f), v3(r1.x + 0.02f, yr - 0.012f, r1.z - 0.03f),
                v3(r1.x + 0.02f, yr + 0.016f, r1.z), v3(r0.x - 0.02f, yr + 0.016f, r0.z), in, roll);
            mesh_quad_out(m, v3(r0.x - 0.02f, yr - 0.012f, r0.z + 0.03f), v3(r1.x + 0.02f, yr - 0.012f, r1.z + 0.03f),
                v3(r1.x + 0.02f, yr + 0.016f, r1.z), v3(r0.x - 0.02f, yr + 0.016f, r0.z), in, roll);
        } else {
            mesh_quad_out(m, v3(r0.x - 0.03f, yr - 0.012f, r0.z - 0.02f), v3(r1.x - 0.03f, yr - 0.012f, r1.z + 0.02f),
                v3(r1.x, yr + 0.016f, r1.z + 0.02f), v3(r0.x, yr + 0.016f, r0.z - 0.02f), in, roll);
            mesh_quad_out(m, v3(r0.x + 0.03f, yr - 0.012f, r0.z - 0.02f), v3(r1.x + 0.03f, yr - 0.012f, r1.z + 0.02f),
                v3(r1.x, yr + 0.016f, r1.z + 0.02f), v3(r0.x, yr + 0.016f, r0.z - 0.02f), in, roll);
        }
        (void) ends;
        mesh_set_detail(m, old);
        return yr + 0.016f;
    }
    float u0 = axis ? z0 : x0, u1 = axis ? z1 : x1, w0 = axis ? x0 : z0, w1 = axis ? x1 : z1;
    float wm = (w0 + w1) / 2, half = (w1 - w0) / 2;
    float slope = rise / half;
    float yr = y + rise, ye = y - o * slope;
    float U[3] = { u0 - o * 0.8f, (u0 + u1) / 2, u1 + o * 0.8f };
    float sg[3] = { 0, sag, 0 };
    vec3 in = rp(axis, (u0 + u1) / 2, y - 0.2f, wm);
    vec3 above = rp(axis, (u0 + u1) / 2, yr + 5, wm);
    for (int side = 0; side < 2; side++) {
        float w = side ? w1 + o : w0 - o;
        vec3 eave_in = rp(axis, (u0 + u1) / 2, ye, wm);
        for (int k = 0; k < 2; k++) {
            vec3 e0 = rp(axis, U[k], ye - sg[k] * 0.6f, w), e1 = rp(axis, U[k + 1], ye - sg[k + 1] * 0.6f, w);
            vec3 r0 = rp(axis, U[k], yr - sg[k], wm), r1 = rp(axis, U[k + 1], yr - sg[k + 1], wm);
            vec3 dn = v3(0, -th, 0);
            mesh_quad_out(m, e0, e1, r1, r0, in, thatch);
            mesh_quad_out(m, v3_add(e0, dn), v3_add(e1, dn), v3_add(r1, dn), v3_add(r0, dn), above, under);
            mesh_quad_out(m, e0, e1, v3_add(e1, dn), v3_add(e0, dn), eave_in, edge);
        }
        // rakes
        for (int end = 0; end < 2; end++) {
            float u = end ? U[2] : U[0];
            vec3 e = rp(axis, u, ye, w), r = rp(axis, u, yr, wm);
            vec3 inside = rp(axis, (u0 + u1) / 2, ye, wm);
            mesh_quad_out(m, e, r, v3(r.x, r.y - th, r.z), v3(e.x, e.y - th, e.z), inside, edge);
        }
    }
    for (int end = 0; end < 2; end++) {
        float u = end ? u1 : u0;
        mesh_tri_out(m, rp(axis, u, y, w0), rp(axis, u, y, w1), rp(axis, u, yr - th, wm),
            rp(axis, (u0 + u1) / 2, y, wm), gable);
    }
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 2; k++) {
        for (int side = -1; side <= 1; side += 2) {
            vec3 a = rp(axis, U[k], yr - sg[k] - 0.012f, wm + side * 0.03f);
            vec3 b = rp(axis, U[k + 1], yr - sg[k + 1] - 0.012f, wm + side * 0.03f);
            vec3 c = rp(axis, U[k + 1], yr - sg[k + 1] + 0.016f, wm);
            vec3 d = rp(axis, U[k], yr - sg[k] + 0.016f, wm);
            mesh_quad_out(m, a, b, c, d, in, roll);
        }
    }
    mesh_set_detail(m, old);
    return yr + 0.016f;
}

// ---------------------------------------------------------------------------------------------
// Tents

/**
 * Ridge tent around the origin: ridge along z, half width hw, half length hl, height h, with
 * low side walls if wall > 0. The entrance faces +z.
 */
static void tent(mesh *m, float hw, float hl, float h, float wall, color_t canvas, color_t stripe, unsigned int seed)
{
    float px[4], py[4];
    int n = 0;
    px[n] = hw; py[n++] = 0;
    if (wall > 0) {
        px[n] = hw; py[n++] = wall;
    }
    px[n] = hw * 0.5f; py[n++] = wall + (h - wall) * 0.56f;
    px[n] = 0; py[n++] = h;
    vec3 in = v3(0, h * 0.3f, 0);
    int panels = stripe != canvas ? 3 : 1;
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < n - 1; i++) {
            float xa = px[i] * side, xb = px[i + 1] * side;
            for (int p = 0; p < panels; p++) {
                float za = -hl + 2 * hl * p / panels, zb = -hl + 2 * hl * (p + 1) / panels;
                color_t c = (p & 1) ? stripe : canvas;
                if (i < n - 2) {
                    c = color_scale(c, 0.94f);
                }
                mesh_quad_out(m, v3(xa, py[i], za), v3(xa, py[i], zb), v3(xb, py[i + 1], zb), v3(xb, py[i + 1], za),
                    in, c);
            }
        }
    }
    // back end
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < n - 1; i++) {
            mesh_tri_out(m, v3(0, 0, -hl), v3(px[i] * side, py[i], -hl), v3(px[i + 1] * side, py[i + 1], -hl), in,
                color_scale(canvas, 0.97f));
        }
    }
    // front end with the entrance
    float ow = hw * 0.36f, ah = h * 0.78f;
    for (int side = -1; side <= 1; side += 2) {
        vec3 base = v3(ow * side, 0, hl);
        for (int i = 0; i < n; i++) {
            vec3 a = v3(px[i] * side, py[i], hl);
            vec3 b = i < n - 1 ? v3(px[i + 1] * side, py[i + 1], hl) : v3(0, ah, hl);
            mesh_tri_out(m, base, a, b, in, color_scale(canvas, 0.97f));
        }
    }
    mesh_tri_out(m, v3(-ow, 0, hl - 0.01f), v3(ow, 0, hl - 0.01f), v3(0, ah, hl - 0.01f), in, OPENING);
    int old = mesh_set_detail(m, 1);
    // flaps tied back
    for (int side = -1; side <= 1; side += 2) {
        vec3 a = v3(ow * side, 0.01f, hl), b = v3(0, ah, hl);
        vec3 c = v3((ow + 0.05f) * side, 0.04f, hl + 0.045f);
        mesh_tri(m, a, b, c, color_scale(canvas, 0.85f));
        mesh_tri(m, a, c, b, color_scale(canvas, 0.85f));
    }
    // poles, ridge pole and guy ropes
    post(m, 0, hl + 0.004f, 0, h + 0.035f, 0.006f, WOOD_DARK);
    post(m, 0, -hl - 0.004f, 0, h + 0.035f, 0.006f, WOOD_DARK);
    mesh_box(m, -0.006f, h - 0.004f, -hl - 0.02f, 0.006f, h + 0.01f, hl + 0.02f, WOOD_DARK, WOOD);
    for (int end = -1; end <= 1; end += 2) {
        rope(m, v3(0, h + 0.025f, end * (hl + 0.004f)), v3(0, 0, end * (hl + 0.1f)));
        for (int side = -1; side <= 1; side += 2) {
            float zr = end * hl * 0.6f;
            rope(m, v3(px[n - 2] * side, py[n - 2], zr), v3((hw + 0.1f) * side, 0, zr));
        }
    }
    // a patch on the canvas
    if (rnd(seed, 11) < 0.7f) {
        int side = rnd(seed, 12) < 0.5f ? -1 : 1;
        vec3 lo = v3(px[n - 2] * side, py[n - 2], 0), hi = v3(0, h, 0);
        vec3 nrm = v3_normalize(v3(side * (hi.y - lo.y), fabsf(lo.x - hi.x), 0));
        vec3 off = v3_scale(nrm, 0.004f);
        float z0 = -hl * 0.6f + rnd(seed, 13) * hl * 0.6f, z1 = z0 + hl * 0.45f;
        vec3 a = v3_add(v3_lerp(lo, hi, 0.2f), off), b = v3_add(v3_lerp(lo, hi, 0.65f), off);
        mesh_quad_out(m, v3(a.x, a.y, z0), v3(a.x, a.y, z1), v3(b.x, b.y, z1), v3(b.x, b.y, z0), in,
            color_scale(color_mix(canvas, 0x9a8a6a, 0.5f), 0.95f));
    }
    mesh_set_detail(m, old);
}

/** Small tent (level 0) or large tent (level 1) with its camp, as a unit around the origin */
static void tent_unit(mesh *m, int large, unsigned int seed, int lod)
{
    color_t canvas = color_vary(CANVAS, seed, 0.05f);
    int flip = rnd(seed, 1) < 0.5f ? -1 : 1;
    if (lod == 0) {
        ground_patch(m, 0, 0.02f, 0.4f, 0.38f, 0.004f, color_vary(0xa08a68, seed + 5, 0.05f), seed);
    }
    if (!large) {
        int start = m->count;
        tent(m, 0.17f, 0.2f, 0.25f, 0, canvas, canvas, seed);
        place_since(m, start, 0, 1, -0.06f * flip, -0.08f);
        if (lod == 0) {
            campfire(m, 0.2f * flip, 0.25f, 1, seed);
            bedroll(m, -0.27f * flip, 0.26f, 0.15f, 1, rnd(seed, 4) < 0.5f ? BLANKET_RED : BLANKET_BLUE);
            jar(m, 0.22f * flip, -0.2f, 0, 0.1f, CLAY);
            int old = mesh_set_detail(m, 1);
            lump(m, 0.29f * flip, 0.035f, -0.12f, 0.04f, 0.035f, 0.035f, 0xb59d70);
            mesh_set_detail(m, old);
        } else {
            bedroll(m, 0.18f * flip, 0.24f, 0.14f, 0, rnd(seed, 4) < 0.5f ? BLANKET_RED : BLANKET_BLUE);
        }
        return;
    }
    // large tent: a wall tent with stripes and a canopy in front
    color_t stripe = color_mix(canvas, rnd(seed, 6) < 0.5f ? 0xb8a070 : 0xa86a50, 0.45f);
    int start = m->count;
    tent(m, 0.2f, 0.22f, 0.3f, 0.1f, canvas, stripe, seed);
    // canopy over the entrance
    float hl = 0.22f;
    vec3 a = v3(-0.17f, 0.24f, hl), b = v3(0.17f, 0.24f, hl), c = v3(0.17f, 0.19f, hl + 0.16f),
        d = v3(-0.17f, 0.19f, hl + 0.16f);
    mesh_quad_out(m, a, b, c, d, v3(0, 0, hl), stripe);
    mesh_quad_out(m, a, b, c, d, v3(0, 1, hl), color_scale(stripe, 0.7f));
    int old = mesh_set_detail(m, 1);
    post(m, -0.17f, hl + 0.16f, 0, 0.2f, 0.006f, WOOD_DARK);
    post(m, 0.17f, hl + 0.16f, 0, 0.2f, 0.006f, WOOD_DARK);
    rope(m, v3(-0.17f, 0.2f, hl + 0.16f), v3(-0.23f, 0, hl + 0.24f));
    rope(m, v3(0.17f, 0.2f, hl + 0.16f), v3(0.23f, 0, hl + 0.24f));
    mesh_set_detail(m, old);
    place_since(m, start, 0, 1, -0.05f * flip, -0.12f);
    if (lod == 0) {
        campfire(m, 0.26f * flip, 0.22f, 1, seed);
        // under the canopy: a rug, crates and amphorae
        mesh_box(m, -0.17f - 0.05f * flip, 0, 0.12f, 0.07f - 0.05f * flip, 0.006f, 0.26f, BLANKET_RED,
            color_vary(BLANKET_RED, seed, 0.1f));
        old = mesh_set_detail(m, 1);
        crate(m, 0.3f * flip, -0.22f, 0.08f, WOOD);
        crate(m, 0.3f * flip, -0.12f, 0.07f, color_scale(WOOD, 1.1f));
        jar(m, 0.31f * flip, -0.02f, 0, 0.11f, CLAY);
        jar(m, -0.32f * flip, 0.3f, 0, 0.1f, color_scale(CLAY, 1.1f));
        lump(m, -0.3f * flip, 0.04f, 0.18f, 0.045f, 0.04f, 0.04f, 0xb59d70);
        mesh_set_detail(m, old);
    }
}

// ---------------------------------------------------------------------------------------------
// Shacks: timber and wattle huts with sagging thatch and a lean-to

static void shack_unit(mesh *m, int large, unsigned int seed, int lod)
{
    int sx = rnd(seed, 1) < 0.5f ? -1 : 1;   // side of the lean-to
    float bx = large ? 0.24f : 0.2f, bz = large ? 0.19f : 0.165f;
    float cx = -0.07f * sx, cz = -0.05f;
    float wall_h = large ? 0.22f : 0.2f;
    color_t wattle = color_vary(WATTLE, seed, 0.06f);
    color_t thatch = color_vary(color_scale(THATCH, 0.9f), seed + 2, 0.07f);
    if (lod == 0) {
        ground_patch(m, 0, 0, 0.42f, 0.4f, 0.004f, color_vary(0x9a8462, seed + 3, 0.05f), seed);
    }
    float x0 = cx - bx, x1 = cx + bx, z0 = cz - bz, z1 = cz + bz;
    mesh_box(m, x0, 0, z0, x1, wall_h, z1, wattle, wattle);
    int old = mesh_set_detail(m, 1);
    // daub patches and the timber frame
    fquad(m, FACE_SOUTH, cx + bx * 0.45f, z1, -0.05f, 0.05f, 0.05f, 0.14f, 0.003f, DAUB);
    fquad(m, FACE_NORTH, cx - bx * 0.3f, z0, -0.06f, 0.05f, 0.04f, 0.12f, 0.003f, DAUB);
    fquad(m, sx > 0 ? FACE_WEST : FACE_EAST, sx > 0 ? x0 : x1, cz, -0.05f, 0.04f, 0.06f, 0.15f, 0.003f, DAUB);
    for (int i = 0; i < 4; i++) {
        post(m, (i & 1) ? x1 : x0, (i & 2) ? z1 : z0, 0, wall_h + 0.01f, 0.012f, WOOD_DARK);
    }
    if (large) {
        post(m, cx, z1, 0, wall_h, 0.009f, WOOD_DARK);
        post(m, cx, z0, 0, wall_h, 0.009f, WOOD_DARK);
        fledge(m, FACE_SOUTH, cx, z1, -bx, bx, wall_h * 0.55f, wall_h * 0.55f + 0.014f, 0.01f, WOOD_DARK);
        fledge(m, FACE_NORTH, cx, z0, -bx, bx, wall_h * 0.55f, wall_h * 0.55f + 0.014f, 0.01f, WOOD_DARK);
    }
    mesh_set_detail(m, old);
    // door with a hide curtain, small window
    float dx = cx - bx * 0.35f * sx;
    fquad(m, FACE_SOUTH, dx, z1, -0.045f, 0.045f, 0, 0.16f, 0.006f, OPENING);
    old = mesh_set_detail(m, 1);
    fquad(m, FACE_SOUTH, dx, z1, -0.05f * sx, 0.012f * sx, 0.02f, 0.165f, 0.009f, HIDE);
    log_between(m, fp(FACE_SOUTH, dx, z1, -0.06f, 0.168f, 0.008f), fp(FACE_SOUTH, dx, z1, 0.06f, 0.168f, 0.008f),
        0.007f, 4, WOOD_DARK, 0);
    mesh_set_detail(m, old);
    small_window(m, FACE_SOUTH, cx + bx * 0.5f * sx, z1, 0.1f, 0.05f, 0.045f, WOOD_DARK);
    small_window(m, FACE_NORTH, cx, z0, 0.1f, 0.05f, 0.045f, WOOD_DARK);
    float top = thatch_roof(m, x0, z0, x1, z1, wall_h, large ? 0.21f : 0.2f, 0, 0, 0.055f, 0.022f, thatch,
        color_scale(wattle, 0.95f));
    (void) top;
    // lean-to on the side
    float lx0 = sx > 0 ? x1 : x1 + 0, lx1 = x1 + 0.17f;
    if (sx < 0) {
        lx1 = x0;
        lx0 = x0 - 0.17f;
    }
    float lz0 = z0 + 0.02f, lz1 = z1 - 0.02f;
    float louter = sx > 0 ? lx1 : lx0;
    post(m, louter - 0.01f * sx, lz0 + 0.01f, 0, 0.14f, 0.009f, WOOD_DARK);
    post(m, louter - 0.01f * sx, lz1 - 0.01f, 0, 0.14f, 0.009f, WOOD_DARK);
    color_t lean = rnd(seed, 7) < 0.5f ? color_scale(thatch, 0.92f) : color_vary(WOOD, seed + 7, 0.08f);
    pent_roof(m, lx0, lz0 - 0.02f, lx1, lz1 + 0.02f, 0.14f, wall_h - 0.01f, sx > 0 ? FACE_EAST : FACE_WEST, 0.02f,
        lean, color_scale(lean, 0.7f));
    woodpile(m, (lx0 + lx1) / 2, (lz0 + lz1) / 2, (lz1 - lz0) * 0.8f, lod ? 1 : 2, 0);
    if (lod == 0) {
        old = mesh_set_detail(m, 1);
        jar(m, dx + 0.1f * sx, z1 + 0.06f, 0, 0.1f, CLAY);
        // chopping block with an axe
        mesh_cylinder(m, louter + 0.05f * sx, z1 + 0.1f, 0.025f, 0, 0.04f, 5, WOOD, 0xb08a5a);
        mesh_set_detail(m, old);
        if (!large) {
            campfire(m, -0.05f * sx, 0.3f, 1, seed);
        }
    }
    if (large) {
        // a wattle pen at the back with hay
        float px0 = sx > 0 ? -0.4f : 0.12f, px1 = px0 + 0.28f;
        float pz0 = -0.4f, pz1 = z0 - 0.02f;
        if (pz1 - pz0 > 0.08f && lod == 0) {
            hurdle(m, px0, pz0, px1, pz0, 0.08f, wattle);
            hurdle(m, px0, pz0, px0, pz1, 0.08f, wattle);
            hurdle(m, px1, pz0, px1, pz1, 0.08f, wattle);
            old = mesh_set_detail(m, 1);
            lump(m, (px0 + px1) / 2, 0.038f, (pz0 + pz1) / 2, 0.08f, 0.036f, 0.05f, HAY);
            mesh_set_detail(m, old);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Hovels: mud brick with thatch, a yard and a fence

static void bread_oven(mesh *m, float x, float z, float r)
{
    mesh_cylinder(m, x, z, r * 1.1f, 0, 0.03f, 7, FIELDSTONE, color_scale(FIELDSTONE, 0.9f));
    mesh_dome(m, x, z, r, 0.03f, r * 0.9f, 7, color_vary(MUDBRICK, 3, 0.05f));
    int old = mesh_set_detail(m, 1);
    fquad(m, FACE_SOUTH, x, z + r * 0.95f, -r * 0.3f, r * 0.3f, 0.035f, 0.035f + r * 0.4f, 0.004f, OPENING);
    mesh_set_detail(m, old);
}

static void hovel_unit(mesh *m, int large, unsigned int seed, int lod)
{
    int sx = rnd(seed, 1) < 0.5f ? -1 : 1;
    color_t mud = color_vary(rnd(seed, 2) < 0.5f ? MUDBRICK : 0xae8a62, seed, 0.05f);
    color_t thatch = color_vary(THATCH, seed + 2, 0.06f);
    color_t frame = color_vary(WOOD, seed + 4, 0.08f);
    float bx = large ? 0.27f : 0.24f, bz = 0.18f;
    float cx = large ? 0.08f * sx : 0, cz = -0.12f;
    float wall_h = 0.29f;
    float x0 = cx - bx, x1 = cx + bx, z0 = cz - bz, z1 = cz + bz;
    // yard
    if (lod == 0) {
        ground_patch(m, 0, 0.18f, 0.42f, 0.25f, 0.004f, color_vary(0x9c8664, seed + 3, 0.05f), seed);
    }
    // fieldstone footing and mud brick walls
    mesh_box(m, x0 - 0.01f, 0, z0 - 0.01f, x1 + 0.01f, 0.04f, z1 + 0.01f, color_vary(FIELDSTONE, seed, 0.05f),
        FIELDSTONE);
    mesh_box(m, x0, 0.04f, z0, x1, wall_h, z1, mud, mud);
    door_at(m, FACE_SOUTH, cx - bx * 0.3f * sx, z1, 0.02f, 0.09f, 0.17f, frame, color_vary(WOOD_DARK, seed, 0.1f), 0);
    int old = mesh_set_detail(m, 1);
    fslab(m, FACE_SOUTH, cx - bx * 0.3f * sx, z1, -0.06f, 0.06f, 0, 0.02f, 0.04f, FIELDSTONE, FIELDSTONE, 0);
    mesh_set_detail(m, old);
    small_window(m, FACE_SOUTH, cx + bx * 0.45f * sx, z1, 0.15f, 0.055f, 0.05f, frame);
    small_window(m, FACE_NORTH, cx - bx * 0.4f, z0, 0.15f, 0.05f, 0.05f, frame);
    small_window(m, FACE_NORTH, cx + bx * 0.4f, z0, 0.15f, 0.05f, 0.05f, frame);
    small_window(m, sx > 0 ? FACE_WEST : FACE_EAST, sx > 0 ? x0 : x1, cz, 0.15f, 0.05f, 0.05f, frame);
    old = mesh_set_detail(m, 1);
    // mud plaster flaking off: patches of bare brick
    fquad(m, FACE_SOUTH, cx + bx * 0.1f * sx, z1, -0.03f, 0.04f, 0.06f, 0.11f, 0.003f, color_scale(BRICK, 0.95f));
    fquad(m, FACE_NORTH, cx, z0, -0.05f, 0.02f, 0.18f, 0.24f, 0.003f, color_scale(BRICK, 0.95f));
    mesh_set_detail(m, old);
    thatch_roof(m, x0, z0, x1, z1, wall_h, 0.21f, 0, 1, 0.05f, 0, thatch, mud);
    if (large) {
        // annex with a lean-to roof
        float ax0 = sx > 0 ? -0.42f : x1, ax1 = sx > 0 ? x0 : 0.42f;
        float az0 = z0 + 0.03f, az1 = z1 - 0.02f;
        mesh_box(m, ax0, 0, az0, ax1, 0.2f, az1, color_scale(mud, 0.96f), mud);
        small_window(m, sx > 0 ? FACE_WEST : FACE_EAST, sx > 0 ? ax0 : ax1, (az0 + az1) / 2, 0.1f, 0.04f, 0.04f,
            frame);
        fquad(m, FACE_SOUTH, (ax0 + ax1) / 2, az1, -0.035f, 0.035f, 0, 0.14f, 0.006f, OPENING);
        pent_roof(m, ax0 - (sx > 0 ? 0.03f : 0), az0 - 0.03f, ax1 + (sx > 0 ? 0 : 0.03f), az1 + 0.04f, 0.19f, 0.25f,
            sx > 0 ? FACE_WEST : FACE_EAST, 0.03f, color_scale(thatch, 0.95f), color_scale(thatch, 0.7f));
    }
    // yard fence with a gap for the gate
    float fz = 0.41f, fx0 = -0.41f, fx1 = 0.41f;
    color_t fence = color_vary(WATTLE, seed + 9, 0.06f);
    hurdle(m, fx0, fz, -0.06f, fz, 0.09f, fence);
    hurdle(m, 0.08f, fz, fx1, fz, 0.09f, fence);
    hurdle(m, fx0, z1 + 0.02f, fx0, fz, 0.09f, fence);
    hurdle(m, fx1, z1 + 0.02f, fx1, fz, 0.09f, fence);
    if (lod == 0) {
        bread_oven(m, 0.27f * sx, 0.24f, 0.07f);
        old = mesh_set_detail(m, 1);
        jar(m, -0.3f * sx, 0.25f, 0, 0.11f, CLAY);
        jar(m, -0.33f * sx, 0.33f, 0, 0.09f, color_scale(CLAY, 1.1f));
        // bench
        mesh_box(m, cx + bx * 0.3f * sx - 0.07f, 0.04f, z1 + 0.03f, cx + bx * 0.3f * sx + 0.07f, 0.055f, z1 + 0.07f,
            WOOD, color_scale(WOOD, 1.1f));
        mesh_set_detail(m, old);
        if (large) {
            // vegetable rows
            for (int i = 0; i < 3; i++) {
                float z = 0.27f + i * 0.045f;
                mesh_flat(m, -0.11f, z - 0.022f, 0.11f, z + 0.022f, 0.006f, SOIL);
                crop_row(m, -0.1f, 0.1f, z, 0.016f, 0.035f, color_vary(LEAF, seed + (unsigned int) i, 0.1f));
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Casae: plastered, tiled roofs, shutters and a small garden

static void pergola(mesh *m, float x0, float z0, float x1, float z1, float y0, float h, unsigned int seed)
{
    for (int i = 0; i < 4; i++) {
        post(m, (i & 1) ? x1 : x0, (i & 2) ? z1 : z0, y0, y0 + h, 0.009f, WOOD);
    }
    float y = y0 + h;
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x0 - 0.01f, y, z0 - 0.005f, x1 + 0.01f, y + 0.012f, z0 + 0.005f, WOOD_DARK, WOOD);
    mesh_box(m, x0 - 0.01f, y, z1 - 0.005f, x1 + 0.01f, y + 0.012f, z1 + 0.005f, WOOD_DARK, WOOD);
    mesh_set_detail(m, old);
    // vine leaves on top
    float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
    lump(m, cx, y + 0.02f, cz, (x1 - x0) * 0.55f, 0.03f, (z1 - z0) * 0.55f, color_vary(VINE, seed, 0.08f));
    old = mesh_set_detail(m, 1);
    lump(m, x0 + 0.01f, y0 + h * 0.55f, z1, 0.02f, h * 0.45f, 0.02f, color_vary(VINE, seed + 1, 0.1f));
    mesh_set_detail(m, old);
}

static void casa_unit(mesh *m, int large, unsigned int seed, int lod)
{
    int sx = rnd(seed, 1) < 0.5f ? -1 : 1;
    color_t wall = plaster_color(seed, 2);
    color_t roof = color_vary(TERRACOTTA, seed + 3, 0.06f);
    color_t shut = shutter_color(seed, 4);
    color_t frame = color_scale(wall, 0.86f);
    color_t plinth = color_vary(STONE, seed + 5, 0.04f);
    color_t door = rnd(seed, 6) < 0.5f ? color_vary(WOOD_DARK, seed, 0.1f) : color_scale(shut, 0.8f);
    float bx = large ? 0.25f : 0.23f, bz = 0.2f;
    float cx = (large ? 0.1f : 0.07f) * sx, cz = -0.1f;
    float wall_h = large ? 0.42f : 0.39f;
    float x0 = cx - bx, x1 = cx + bx, z0 = cz - bz, z1 = cz + bz;
    if (lod == 0) {
        ground_patch(m, 0, 0.18f, 0.4f, 0.24f, 0.004f, color_vary(0x9a9078, seed + 7, 0.04f), seed);
    }
    mesh_box(m, x0 - 0.008f, 0, z0 - 0.008f, x1 + 0.008f, 0.05f, z1 + 0.008f, color_scale(plinth, 0.95f), plinth);
    mesh_box(m, x0, 0.05f, z0, x1, wall_h, z1, wall, wall);
    if (rnd(seed, 10) < 0.5f) {
        // painted dado
        color_t dado = rnd(seed, 11) < 0.5f ? 0x9a4a36 : 0xc08a4a;
        for (int f = 0; f < 4; f++) {
            float wx = f == FACE_EAST ? x1 : (f == FACE_WEST ? x0 : cx);
            float wz = f == FACE_SOUTH ? z1 : (f == FACE_NORTH ? z0 : cz);
            float half = (f == FACE_NORTH || f == FACE_SOUTH) ? bx : bz;
            fquad(m, f, wx, wz, -half, half, 0.05f, 0.12f, 0.003f, dado);
        }
    }
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x0 - 0.012f, wall_h - 0.042f, z0 - 0.012f, x1 + 0.012f, wall_h - 0.016f, z1 + 0.012f, frame, frame);
    mesh_set_detail(m, old);
    float dx = cx - bx * 0.35f * sx;
    door_at(m, FACE_SOUTH, dx, z1, 0.05f, 0.09f, 0.18f, color_scale(frame, 0.95f), door, 1);
    window_at(m, FACE_SOUTH, cx + bx * 0.45f * sx, z1, 0.17f, 0.06f, 0.1f, frame, shut);
    window_at(m, FACE_NORTH, cx - bx * 0.45f, z0, 0.19f, 0.06f, 0.09f, frame, shut);
    window_at(m, FACE_NORTH, cx + bx * 0.45f, z0, 0.19f, 0.06f, 0.09f, frame, shut);
    window_at(m, FACE_EAST, x1, cz, 0.17f, 0.06f, 0.1f, frame, shut);
    window_at(m, FACE_WEST, x0, cz, 0.17f, 0.06f, 0.1f, frame, shut);
    if (!large) {
        int axis = rnd(seed, 8) < 0.7f ? 0 : 1;
        shape_roof(m, x0, z0, x1, z1, wall_h, 0.14f, axis ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.045f, roof,
            wall);
    } else {
        shape_roof(m, x0, z0, x1, z1, wall_h, 0.13f, SHAPE_ROOF_HIP, 0.045f, roof, wall);
        // lower wing beside the garden
        float wx0 = sx > 0 ? -0.42f : x1 + 0.0f, wx1 = sx > 0 ? x0 : 0.42f;
        float wz0 = z0 + 0.02f, wz1 = z0 + 0.3f;
        mesh_box(m, wx0, 0, wz0, wx1, 0.04f, wz1, plinth, plinth);
        mesh_box(m, wx0 + 0.004f, 0.04f, wz0 + 0.004f, wx1 - 0.004f, 0.3f, wz1 - 0.004f, wall, wall);
        window_at(m, FACE_SOUTH, (wx0 + wx1) / 2, wz1 - 0.004f, 0.13f, 0.05f, 0.08f, frame, shut);
        shape_roof(m, wx0 + 0.004f, wz0 + 0.004f, wx1 - 0.004f, wz1 - 0.004f, 0.3f, 0.1f, SHAPE_ROOF_GABLE_Z,
            0.03f, color_scale(roof, 0.95f), wall);
    }
    // garden
    float gx0 = -0.42f, gx1 = 0.42f, gz0 = z1 + 0.04f, gz1 = 0.42f;
    color_t low_wall = color_scale(wall, 0.95f);
    if (lod == 0) {
        old = mesh_set_detail(m, 0);
        mesh_box(m, gx0, 0, gz1 - 0.03f, -0.07f, 0.08f, gz1, low_wall, plinth);
        mesh_box(m, 0.07f, 0, gz1 - 0.03f, gx1, 0.08f, gz1, low_wall, plinth);
        mesh_box(m, sx > 0 ? gx0 : gx1 - 0.03f, 0, gz0, sx > 0 ? gx0 + 0.03f : gx1, 0.08f, gz1 - 0.03f, low_wall,
            plinth);
        mesh_set_detail(m, old);
    }
    // pergola with a vine over the door, or a little tree
    if (lod == 0) {
        if (large || rnd(seed, 9) < 0.6f) {
            pergola(m, dx - 0.09f, z1 + 0.03f, dx + 0.09f, z1 + 0.17f, 0, 0.22f, seed);
        } else {
            little_tree(m, cx + bx * 0.6f * sx, z1 + 0.12f, 0, 0.24f, 0.08f, LEAF, seed);
        }
        old = mesh_set_detail(m, 1);
        float bxp = -0.3f * sx;
        if (large) {
            // a fruit tree in the corner of the garden
            little_tree(m, bxp, 0.26f, 0, 0.24f, 0.07f, LEAF_DARK, seed + 1);
        } else {
            // flower bed
            mesh_box(m, bxp - 0.08f, 0, 0.3f, bxp + 0.08f, 0.02f, 0.37f, SOIL, SOIL);
            lump(m, bxp - 0.04f, 0.035f, 0.335f, 0.035f, 0.025f, 0.03f, color_vary(LEAF, seed + 3, 0.1f));
            lump(m, bxp + 0.04f, 0.035f, 0.335f, 0.035f, 0.025f, 0.03f, FLOWER_RED);
            jar(m, dx + 0.08f * sx, z1 + 0.22f, 0, 0.08f, CLAY);
        }
        mesh_set_detail(m, old);
    }
}

// ---------------------------------------------------------------------------------------------
// Low houses: one unit on 1x1, clusters of units around a yard when merged into 2x2

static void low_unit(mesh *m, int level, unsigned int seed, int lod)
{
    switch (level) {
        case HOUSE_SMALL_TENT: tent_unit(m, 0, seed, lod); break;
        case HOUSE_LARGE_TENT: tent_unit(m, 1, seed, lod); break;
        case HOUSE_SMALL_SHACK: shack_unit(m, 0, seed, lod); break;
        case HOUSE_LARGE_SHACK: shack_unit(m, 1, seed, lod); break;
        case HOUSE_SMALL_HOVEL: hovel_unit(m, 0, seed, lod); break;
        case HOUSE_LARGE_HOVEL: hovel_unit(m, 1, seed, lod); break;
        case HOUSE_SMALL_CASA: casa_unit(m, 0, seed, lod); break;
        default: casa_unit(m, 1, seed, lod); break;
    }
}

/** Shared yard in the middle of a cluster */
static void cluster_yard(mesh *m, int level, float cx, float cz, unsigned int seed)
{
    if (level <= HOUSE_LARGE_TENT) {
        campfire(m, cx, cz, 1, seed);
        int old = mesh_set_detail(m, 1);
        log_between(m, v3(cx - 0.12f, 0.018f, cz + 0.12f), v3(cx + 0.06f, 0.018f, cz + 0.16f), 0.018f, 5, WOOD,
            0xb08a5a);
        log_between(m, v3(cx - 0.16f, 0.018f, cz - 0.08f), v3(cx - 0.12f, 0.018f, cz + 0.06f), 0.018f, 5, WOOD,
            0xb08a5a);
        jar(m, cx + 0.15f, cz - 0.1f, 0, 0.11f, CLAY);
        mesh_set_detail(m, old);
        bedroll(m, cx + 0.16f, cz + 0.1f, 0.14f, 0, BLANKET_BLUE);
    } else if (level <= HOUSE_LARGE_SHACK) {
        campfire(m, cx + 0.05f, cz + 0.05f, 1, seed);
        woodpile(m, cx - 0.15f, cz - 0.15f, 0.2f, 2, 1);
        int old = mesh_set_detail(m, 1);
        jar(m, cx + 0.2f, cz - 0.15f, 0, 0.11f, CLAY);
        mesh_set_detail(m, old);
        hurdle(m, cx - 0.35f, cz + 0.3f, cx - 0.05f, cz + 0.3f, 0.08f, WATTLE);
    } else if (level <= HOUSE_LARGE_HOVEL) {
        bread_oven(m, cx - 0.15f, cz - 0.12f, 0.08f);
        // well
        mesh_cylinder(m, cx + 0.12f, cz + 0.1f, 0.06f, 0, 0.07f, 8, FIELDSTONE, color_scale(FIELDSTONE, 0.8f));
        disc(m, cx + 0.12f, cz + 0.1f, 0.074f, 0.045f, 8, 0x2a3a4a);
        int old = mesh_set_detail(m, 1);
        post(m, cx + 0.06f, cz + 0.1f, 0.07f, 0.2f, 0.006f, WOOD_DARK);
        post(m, cx + 0.18f, cz + 0.1f, 0.07f, 0.2f, 0.006f, WOOD_DARK);
        log_between(m, v3(cx + 0.05f, 0.19f, cz + 0.1f), v3(cx + 0.19f, 0.19f, cz + 0.1f), 0.008f, 4, WOOD, 0);
        jar(m, cx - 0.2f, cz + 0.15f, 0, 0.1f, CLAY);
        mesh_set_detail(m, old);
    } else {
        // walled garden with a pergola, a tree and a well
        ground_patch(m, cx, cz, 0.36f, 0.36f, 0.008f, color_vary(GRASS, seed, 0.06f), seed);
        pergola(m, cx - 0.2f, cz - 0.2f, cx + 0.05f, cz - 0.02f, 0, 0.22f, seed);
        little_tree(m, cx + 0.15f, cz + 0.12f, 0, 0.3f, 0.1f, LEAF, seed);
        mesh_cylinder(m, cx - 0.12f, cz + 0.15f, 0.05f, 0, 0.06f, 8, STONE, color_scale(STONE, 0.85f));
        disc(m, cx - 0.12f, cz + 0.15f, 0.064f, 0.038f, 8, 0x2a3a4a);
        int old = mesh_set_detail(m, 1);
        lump(m, cx + 0.2f, 0.03f, cz - 0.18f, 0.05f, 0.03f, 0.04f, FLOWER_RED);
        lump(m, cx - 0.25f, 0.03f, cz + 0.25f, 0.05f, 0.03f, 0.04f, FLOWER_YELLOW);
        mesh_set_detail(m, old);
    }
}

static color_t yard_color(int level, unsigned int seed)
{
    if (level <= HOUSE_LARGE_SHACK) {
        return color_vary(0x9a8462, seed, 0.04f);
    }
    if (level <= HOUSE_LARGE_HOVEL) {
        return color_vary(0x9c8664, seed, 0.04f);
    }
    return color_vary(0x9a9078, seed, 0.04f);
}

static void low_house(mesh *m, int size, int level, unsigned int seed)
{
    if (size == 1) {
        int start = m->count;
        low_unit(m, level, seed, 0);
        place_since(m, start, 0, 1, 0.5f, 0.5f);
        return;
    }
    // clusters: units in the corners facing a shared yard in the middle; one corner is a yard
    // or garden too, except for tents, which gather around one fire
    int cells = size;
    float c = size / 2.0f;
    int tents = level <= HOUSE_LARGE_TENT;
    int yard_cell = tents || cells != 2 ? -1 : pick(seed, 50, 4);
    ground_patch(m, c, c, size * 0.47f, size * 0.47f, 0.004f, yard_color(level, seed), seed);
    for (int gy = 0; gy < cells; gy++) {
        for (int gx = 0; gx < cells; gx++) {
            int idx = gy * cells + gx;
            unsigned int s = hash(seed + (unsigned int) idx * 977u);
            float ux = gx + 0.5f, uz = gy + 0.5f;
            if (idx == yard_cell) {
                cluster_yard(m, level, ux, uz, s);
                continue;
            }
            int dx = ux < c ? 1 : -1, dz = uz < c ? 1 : -1;
            int q = rnd(s, 3) < 0.5f ? turns_to_face(dx, 0) : turns_to_face(0, dz);
            // the odd unit of the larger levels is one of the smaller kind
            int unit_level = level;
            // (the unit across from the yard always is)
            if ((level & 1) && (rnd(s, 5) < 0.3f || (yard_cell >= 0 && idx == 3 - yard_cell))) {
                unit_level = level - 1;
            }
            int start = m->count;
            low_unit(m, unit_level, s, 1);
            float shift = tents ? -0.04f : 0.03f;
            float scale = tents ? 1.1f : (level <= HOUSE_LARGE_SHACK ? 1.05f : 1.0f);
            place_since(m, start, q, scale, ux - dx * shift, uz - dz * shift);
        }
    }
    if (tents) {
        campfire(m, c, c, 1, seed);
        int old = mesh_set_detail(m, 1);
        log_between(m, v3(c - 0.14f, 0.018f, c + 0.12f), v3(c + 0.04f, 0.018f, c + 0.17f), 0.018f, 5, WOOD,
            0xb08a5a);
        log_between(m, v3(c + 0.15f, 0.018f, c - 0.1f), v3(c + 0.17f, 0.018f, c + 0.06f), 0.018f, 5, WOOD,
            0xb08a5a);
        jar(m, c - 0.15f, c - 0.13f, 0, 0.11f, CLAY);
        mesh_set_detail(m, old);
    }
}

// ---------------------------------------------------------------------------------------------
// Vacant lot: stakes with a rope, a sign and a few building materials

static void vacant_lot(mesh *m, int size, unsigned int seed)
{
    float a = 0.14f, b = size - 0.14f;
    vec3 corners[4] = { v3(a, 0.1f, a), v3(b, 0.1f, a), v3(b, 0.1f, b), v3(a, 0.1f, b) };
    for (int i = 0; i < 4; i++) {
        post(m, corners[i].x, corners[i].z, 0, 0.12f, 0.012f, WOOD);
        int old = mesh_set_detail(m, 1);
        rope(m, corners[i], corners[(i + 1) & 3]);
        mesh_set_detail(m, old);
    }
    float c = size / 2.0f;
    post(m, c - 0.15f, c + 0.1f, 0, 0.26f, 0.012f, WOOD_DARK);
    mesh_box(m, c - 0.26f, 0.17f, c + 0.09f, c - 0.04f, 0.28f, c + 0.112f, PLASTER, PLASTER);
    int old = mesh_set_detail(m, 1);
    fquad(m, FACE_SOUTH, c - 0.15f, c + 0.112f, -0.08f, 0.08f, 0.21f, 0.24f, 0.002f, RED_CLOTH);
    // stones and planks
    for (int i = 0; i < 3; i++) {
        float x = c + 0.08f + i * 0.08f, z = c - 0.15f + rnd(seed, i) * 0.05f;
        mesh_box_c(m, x, z, 0.035f, 0.025f, 0, 0.04f, STONE, color_scale(STONE, 1.05f));
    }
    mesh_box_c(m, c + 0.16f, c - 0.13f, 0.035f, 0.025f, 0.04f, 0.08f, STONE, color_scale(STONE, 1.05f));
    for (int i = 0; i < 3; i++) {
        float z = c + 0.15f + i * 0.035f;
        mesh_box(m, c + 0.02f, i * 0.004f, z, c + 0.3f, 0.014f + i * 0.004f, z + 0.03f, WOOD, color_scale(WOOD, 1.1f));
    }
    mesh_set_detail(m, old);
    ground_patch(m, c, c, size * 0.42f, size * 0.42f, 0.004f, 0x9a8a6a, seed);
}

// ---------------------------------------------------------------------------------------------
// Insulae, villas and palaces (first versions)

// ---------------------------------------------------------------------------------------------
// Shared pieces of the large houses

/** Box between two points on a wall: s0..s1 along it, y0..y1, d0..d1 out of it */
static void fbox(mesh *m, int f, float x, float z, float s0, float s1, float y0, float y1, float d0, float d1,
    color_t side, color_t top)
{
    vec3 a = fp(f, x, z, s0, y0, d0), b = fp(f, x, z, s1, y0, d1);
    mesh_box(m, fminf(a.x, b.x), y0, fminf(a.z, b.z), fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z), side, top);
}

/** Sloping cloth or board on a wall: from height y at the wall out by depth and down by drop */
static void canopy(mesh *m, int f, float x, float z, float s0, float s1, float y, float depth, float drop,
    color_t c)
{
    vec3 a = fp(f, x, z, s0, y, 0), b = fp(f, x, z, s1, y, 0);
    vec3 c2 = fp(f, x, z, s1, y - drop, depth), d = fp(f, x, z, s0, y - drop, depth);
    vec3 mid = fp(f, x, z, (s0 + s1) / 2, y - drop / 2, depth / 2);
    mesh_quad_out(m, a, b, c2, d, v3(mid.x, mid.y - 1, mid.z), c);
    mesh_quad_out(m, a, b, c2, d, v3(mid.x, mid.y + 1, mid.z), color_scale(c, 0.7f));
}

/** Walls of a rectangle facing out (or in, towards the middle, if `inward`) */
static void ring_walls(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, int inward, color_t c)
{
    float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
    vec3 p[4] = { v3(x0, 0, z0), v3(x1, 0, z0), v3(x1, 0, z1), v3(x0, 0, z1) };
    for (int i = 0; i < 4; i++) {
        vec3 a = p[i], b = p[(i + 1) & 3];
        vec3 mid = v3((a.x + b.x) / 2, (y0 + y1) / 2, (a.z + b.z) / 2);
        vec3 ref = inward ? v3(2 * mid.x - cx, mid.y, 2 * mid.z - cz) : v3(cx, mid.y, cz);
        mesh_quad_out(m, v3(a.x, y0, a.z), v3(b.x, y0, b.z), v3(b.x, y1, b.z), v3(a.x, y1, a.z), ref, c);
    }
}

/**
 * Tiled roof over a ring of rooms around a courtyard: from the outer walls (ox0..ox1, oz0..oz1)
 * and the courtyard walls (ix0..ix1, iz0..iz1), both with their tops at y, the roof rises by
 * `rise` to a ridge in the middle and slopes down on both sides with eaves overhanging by o.
 * Returns the top.
 */
static float ring_roof(mesh *m, float ox0, float oz0, float ox1, float oz1, float ix0, float iz0, float ix1,
    float iz1, float y, float rise, float o, color_t roof)
{
    const float th = 0.022f;
    color_t under = color_scale(roof, 0.62f), ridge = color_scale(roof, 0.82f);
    float depth = fminf(fminf(ix0 - ox0, ox1 - ix1), fminf(iz0 - oz0, oz1 - iz1));
    float half = depth / 2;
    float slope = rise / half;
    float ye = y - o * slope, yr = y + rise;
    float ex[4] = { ox0 - o, ox1 + o, ox1 + o, ox0 - o }, ez[4] = { oz0 - o, oz0 - o, oz1 + o, oz1 + o };
    float rx[4] = { ox0 + half, ox1 - half, ox1 - half, ox0 + half };
    float rz[4] = { oz0 + half, oz0 + half, oz1 - half, oz1 - half };
    float jx[4] = { ix0 + o, ix1 - o, ix1 - o, ix0 + o }, jz[4] = { iz0 + o, iz0 + o, iz1 - o, iz1 - o };
    float wx[4] = { ox0, ox1, ox1, ox0 }, wz[4] = { oz0, oz0, oz1, oz1 };
    float vx[4] = { ix0, ix1, ix1, ix0 }, vz[4] = { iz0, iz0, iz1, iz1 };
    for (int k = 0; k < 4; k++) {
        int l = (k + 1) & 3;
        vec3 below = v3((rx[k] + rx[l]) / 2, yr - 0.3f, (rz[k] + rz[l]) / 2);
        vec3 r0 = v3(rx[k], yr, rz[k]), r1 = v3(rx[l], yr, rz[l]);
        mesh_quad_out(m, v3(ex[k], ye, ez[k]), v3(ex[l], ye, ez[l]), r1, r0, below, roof);
        mesh_quad_out(m, v3(jx[k], ye, jz[k]), v3(jx[l], ye, jz[l]), r1, r0, below, color_scale(roof, 0.97f));
        // soffits
        vec3 up = v3(below.x, ye + 1, below.z);
        mesh_quad_out(m, v3(ex[k], ye - th, ez[k]), v3(ex[l], ye - th, ez[l]), v3(wx[l], ye - th, wz[l]),
            v3(wx[k], ye - th, wz[k]), up, under);
        mesh_quad_out(m, v3(jx[k], ye - th, jz[k]), v3(jx[l], ye - th, jz[l]), v3(vx[l], ye - th, vz[l]),
            v3(vx[k], ye - th, vz[k]), up, under);
    }
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 4; k++) {
        int l = (k + 1) & 3;
        vec3 mid = v3((rx[k] + rx[l]) / 2, ye, (rz[k] + rz[l]) / 2);
        mesh_quad_out(m, v3(ex[k], ye, ez[k]), v3(ex[l], ye, ez[l]), v3(ex[l], ye - th, ez[l]),
            v3(ex[k], ye - th, ez[k]), mid, under);
        mesh_quad_out(m, v3(jx[k], ye, jz[k]), v3(jx[l], ye, jz[l]), v3(jx[l], ye - th, jz[l]),
            v3(jx[k], ye - th, jz[k]), mid, under);
        // ridge cap
        mesh_box(m, fminf(rx[k], rx[l]) - 0.016f, yr - 0.008f, fminf(rz[k], rz[l]) - 0.016f,
            fmaxf(rx[k], rx[l]) + 0.016f, yr + 0.016f, fmaxf(rz[k], rz[l]) + 0.016f, ridge, ridge);
    }
    mesh_set_detail(m, old);
    return yr + 0.016f;
}

/** Leafy potted shrub */
static void potted_plant(mesh *m, float x, float z, float y, float s, color_t leaf, unsigned int seed)
{
    float r[] = { s * 0.3f, s * 0.42f };
    float h[] = { 0, s * 0.45f };
    shape_lathe(m, x, y, z, r, h, 2, 6, CLAY, 0);
    lump(m, x, y + s * 0.75f, z, s * 0.5f, s * 0.4f, s * 0.5f, color_vary(leaf, seed, 0.1f));
}

/**
 * Odds and ends along the outside of a house's walls, in the strip between the walls and the
 * edge of its tiles: amphorae, potted plants, a bench, crates and sacks. `margin` is the width
 * of that strip; the face `skip` (or -1) is left clear.
 */
static void margin_props(mesh *m, float x0, float z0, float x1, float z1, float margin, int skip, unsigned int seed)
{
    if (margin < 0.07f) {
        return;
    }
    float d = margin * 0.45f;
    float s = fminf(margin * 0.75f, 0.12f);
    int old = mesh_set_detail(m, 1);
    for (int f = 0; f < 4; f++) {
        if (f == skip) {
            continue;
        }
        float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
        float wx = f == FACE_EAST ? x1 : (f == FACE_WEST ? x0 : cx);
        float wz = f == FACE_SOUTH ? z1 : (f == FACE_NORTH ? z0 : cz);
        float len = (f == FACE_NORTH || f == FACE_SOUTH) ? x1 - x0 : z1 - z0;
        int slots = (int) (len / 0.42f);
        for (int i = 0; i < slots; i++) {
            unsigned int h = seed * 31u + (unsigned int) (f * 17 + i) * 2654435761u;
            float r = rnd(h, 1);
            if (r > 0.55f) {
                continue;
            }
            float at = -len / 2 + len * (i + 0.3f + 0.4f * rnd(h, 2)) / slots;
            vec3 p = fp(f, wx, wz, at, 0, d);
            int kind = pick(h, 3, 5);
            if (kind == 0) {
                // a pair of amphorae leaning on the wall
                vec3 q = fp(f, wx, wz, at + s * 0.45f, 0, d * 0.8f);
                jar(m, p.x, p.z, 0, s * 1.2f, color_vary(CLAY, h, 0.08f));
                jar(m, q.x, q.z, 0, s * 1.05f, color_vary(TERRACOTTA, h + 1, 0.08f));
            } else if (kind == 1) {
                potted_plant(m, p.x, p.z, 0, s * 1.1f, rnd(h, 4) < 0.3f ? FLOWER_RED : LEAF, h);
            } else if (kind == 2) {
                // stone bench against the wall
                vec3 a = fp(f, wx, wz, at - s * 1.1f, 0, d * 0.4f), b = fp(f, wx, wz, at + s * 1.1f, 0, d * 1.3f);
                color_t stone = color_vary(TRAVERTINE, h, 0.04f);
                mesh_box(m, fminf(a.x, b.x), 0, fminf(a.z, b.z), fmaxf(a.x, b.x), s * 0.42f, fmaxf(a.z, b.z),
                    color_scale(stone, 0.9f), stone);
            } else if (kind == 3) {
                crate(m, p.x, p.z, s * 0.75f, color_vary(WOOD, h, 0.08f));
                vec3 q = fp(f, wx, wz, at + s * 0.8f, 0, d);
                shape_sack(m, q.x, q.z, 0, s * 0.6f, color_vary(CANVAS, h + 2, 0.06f));
            } else {
                // water jar on a little stand
                mesh_box_c(m, p.x, p.z, s * 0.3f, s * 0.3f, 0, s * 0.25f, STONE, color_scale(STONE, 1.05f));
                jar(m, p.x, p.z, s * 0.25f, s * 0.9f, color_vary(CLAY, h + 3, 0.08f));
            }
        }
    }
    mesh_set_detail(m, old);
}

/** Laundry hanging on a line between two points */
static void laundry(mesh *m, vec3 a, vec3 b, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    rope(m, a, b);
    for (int i = 0; i < 3; i++) {
        float t = 0.22f + i * 0.28f;
        vec3 p = v3_lerp(a, b, t), q = v3_lerp(a, b, t + 0.14f);
        float h = 0.05f + 0.025f * rnd(seed, i);
        color_t c = i == 1 ? 0xe8e2d4 : cloth_color(seed, i + 3);
        vec3 d = v3_sub(q, p);
        vec3 n = v3(-d.z, 0, d.x);
        vec3 mid = v3((p.x + q.x) / 2, p.y - h / 2, (p.z + q.z) / 2);
        mesh_quad_out(m, p, q, v3(q.x, q.y - h, q.z), v3(p.x, p.y - h, p.z), v3_add(mid, n), c);
        mesh_quad_out(m, p, q, v3(q.x, q.y - h, q.z), v3(p.x, p.y - h, p.z), v3_sub(mid, n), color_scale(c, 0.85f));
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Insulae: apartment blocks with shops, balconies and rows of windows

typedef struct {
    color_t wall;     // upper floors
    color_t lower;    // ground floor
    color_t frame;    // window frames, bands, lintels
    color_t shutter;
    color_t roof;
    color_t door;
    float g;          // height of the ground floor (with the plinth)
    float fh;         // height of an upper floor
    int floors;
    int brick;
    int rank;         // 0 small .. 3 grand
} insula_style;

static void insula_style_for(insula_style *st, int level, unsigned int seed)
{
    st->rank = level - HOUSE_SMALL_INSULA;
    st->floors = level == HOUSE_SMALL_INSULA ? 2 : (level == HOUSE_GRAND_INSULA ? 4 : 3);
    st->g = level >= HOUSE_LARGE_INSULA ? 0.32f : 0.3f;
    st->fh = level >= HOUSE_LARGE_INSULA ? 0.28f : 0.27f;
    st->brick = rnd(seed, 20) < 0.4f;
    if (st->brick) {
        // brick-faced, like the insulae of Ostia
        st->wall = color_vary(BRICK, seed + 21, 0.05f);
        st->lower = st->wall;
        st->frame = color_vary(TRAVERTINE, seed + 22, 0.03f);
    } else {
        st->wall = plaster_color(seed, 21);
        float r = rnd(seed, 23);
        st->lower = r < 0.35f ? color_vary(BRICK, seed + 24, 0.05f) :
            (r < 0.6f ? color_vary(0xa8503a, seed + 24, 0.05f) : color_scale(st->wall, 0.94f));
        st->frame = rnd(seed, 25) < 0.5f ? color_vary(TRAVERTINE, seed + 22, 0.03f) : color_scale(st->wall, 0.84f);
    }
    st->shutter = shutter_color(seed, 26);
    st->roof = color_vary(TERRACOTTA, seed + 27, 0.06f);
    st->door = rnd(seed, 28) < 0.5f ? color_vary(WOOD_DARK, seed + 29, 0.1f) : color_scale(st->shutter, 0.75f);
}

/** Shop on the ground floor: opening, counter with goods, lintel and an awning */
static void taberna(mesh *m, int f, float x, float z, float s, float bw, const insula_style *st, unsigned int seed)
{
    float w = bw * 0.7f, h = st->g * 0.66f;
    float y0 = 0.05f;
    fquad(m, f, x, z, s - w / 2, s + w / 2, y0, y0 + h, 0.006f, OPENING);
    int old = mesh_set_detail(m, 1);
    fledge(m, f, x, z, s - w / 2 - 0.015f, s + w / 2 + 0.015f, y0 + h, y0 + h + 0.022f, 0.016f, st->frame);
    // counter across part of the opening, goods on it
    float side = rnd(seed, 1) < 0.5f ? -1.0f : 1.0f;
    float c0 = s - w / 2 * side, c1 = s + w * 0.15f * side;
    fslab(m, f, x, z, fminf(c0, c1), fmaxf(c0, c1), 0, y0 + 0.07f, 0.04f, color_scale(st->frame, 0.92f), st->frame, 0);
    color_t goods = resource_color(RESOURCE_WHEAT + pick(seed, 2, 12));
    float g0 = fminf(c0, c1) + 0.02f, g1 = fmaxf(c0, c1) - 0.02f;
    fslab(m, f, x, z, g0, g1, y0 + 0.07f, y0 + 0.095f, 0.03f, color_scale(goods, 0.85f), goods, 0);
    mesh_set_detail(m, old);
    // awning: striped cloth or boards
    float r = rnd(seed, 3);
    if (r < 0.65f) {
        color_t a = cloth_color(seed, 4), b = 0xe6dcc4;
        int stripes = w > 0.3f ? 3 : 2;
        for (int i = 0; i < stripes; i++) {
            float sa = s - w / 2 - 0.02f + (w + 0.04f) * i / stripes;
            float sb = s - w / 2 - 0.02f + (w + 0.04f) * (i + 1) / stripes;
            canopy(m, f, x, z, sa, sb, y0 + h + 0.05f, 0.1f, 0.05f, (i & 1) ? b : a);
        }
        old = mesh_set_detail(m, 1);
        fquad(m, f, x, z, s - w / 2 - 0.02f, s + w / 2 + 0.02f, y0 + h - 0.025f, y0 + h, 0.102f, a);
        mesh_set_detail(m, old);
    } else if (r < 0.85f) {
        canopy(m, f, x, z, s - w / 2 - 0.02f, s + w / 2 + 0.02f, y0 + h + 0.05f, 0.1f, 0.04f,
            color_vary(WOOD, seed + 5, 0.1f));
    }
}

/**
 * One outer face of an insula: (x, z) is the middle of the wall, len its length. Floors from
 * first_floor up are drawn. kind: 0 shops, 1 dwellings with a stair door, 2 with the main
 * entrance (into the courtyard if there is one). balcony: the first upper floor has a balcony.
 */
static void insula_face(mesh *m, int f, float x, float z, float len, int first_floor, const insula_style *st,
    int kind, int balcony, unsigned int seed)
{
    int nb = (int) (len / (len > 2.2f ? 0.64f : 0.46f) + 0.5f);
    if (nb < 1) {
        nb = 1;
    }
    float bw = len / nb;
    int door_bay = pick(seed, 1, nb);
    int old;
    for (int i = 0; i < nb; i++) {
        float s = -len / 2 + bw * (i + 0.5f);
        unsigned int bs = seed + (unsigned int) i * 31u;
        if (first_floor == 0) {
            if (kind == 2 && i == nb / 2) {
                // main entrance: arched doorway with a travertine frame
                shape_door(m, fp(f, x, z, s, 0, 0).x, fp(f, x, z, s, 0, 0).z, 0.05f, 0.13f, 0.22f, (shape_face) f, 1,
                    st->frame, OPENING);
            } else if (kind == 0 && i != door_bay) {
                taberna(m, f, x, z, s, bw, st, bs);
                if (i > 0) {
                    float sp = s - bw / 2;
                    fslab(m, f, x, z, sp - 0.022f, sp + 0.022f, 0.05f, st->g - 0.01f, 0.016f, color_scale(st->frame, 0.93f),
                        st->frame, 0);
                }
            } else if (i == door_bay || (kind == 0 && i == door_bay)) {
                door_at(m, f, fp(f, x, z, s, 0, 0).x, fp(f, x, z, s, 0, 0).z, 0.05f, 0.09f, 0.18f, st->frame, st->door,
                    1);
            } else {
                small_window(m, f, fp(f, x, z, s, 0, 0).x, fp(f, x, z, s, 0, 0).z, st->g * 0.5f, 0.06f, 0.07f,
                    st->frame);
            }
        }
        int start = first_floor > 1 ? first_floor : 1;
        for (int fl = start; fl < st->floors; fl++) {
            float y = st->g + (fl - 1) * st->fh;
            vec3 p = fp(f, x, z, s, 0, 0);
            if (fl == 1 && balcony) {
                door_at(m, f, p.x, p.z, y + 0.01f, 0.08f, 0.19f, st->frame, st->door, 0);
            } else if (fl == 1 || (fl == 2 && st->rank >= 2 && fl < st->floors - 1)) {
                window_at(m, f, p.x, p.z, y + st->fh * 0.28f, 0.08f, 0.125f, st->frame, st->shutter);
            } else if (bw > 0.45f && fl < st->floors - 1) {
                window_pair(m, f, p.x, p.z, y + st->fh * 0.28f, 0.06f, 0.115f, st->frame);
            } else if (fl < st->floors - 1 || st->floors == 2) {
                window_at(m, f, p.x, p.z, y + st->fh * 0.28f, 0.075f, 0.115f, st->frame, 0);
            } else {
                small_window(m, f, p.x, p.z, y + st->fh * 0.32f, 0.07f, 0.095f, st->frame);
            }
            if (st->brick && fl == 1 && !balcony && (st->rank < 3 || (i & 1) == 0)) {
                // relieving arch over the window
                int old2 = mesh_set_detail(m, 1);
                float yt = y + st->fh * 0.28f + 0.125f + 0.011f;
                vec3 c = fp(f, x, z, s, yt, 0.003f);
                for (int k = 0; k < 3; k++) {
                    float a0 = (float) (M_PI * k / 3), a1 = (float) (M_PI * (k + 1) / 3);
                    mesh_tri_out(m, c, fp(f, x, z, s + 0.05f * cosf(a0), yt + 0.035f * sinf(a0), 0.003f),
                        fp(f, x, z, s + 0.05f * cosf(a1), yt + 0.035f * sinf(a1), 0.003f), fp(f, x, z, s, yt, -1),
                        color_scale(st->wall, 0.82f));
                }
                mesh_set_detail(m, old2);
            }
        }
    }
    // string courses between the floors
    old = mesh_set_detail(m, 1);
    int start = first_floor > 1 ? first_floor : 1;
    for (int fl = start; fl < st->floors; fl++) {
        float y = st->g + (fl - 1) * st->fh;
        fledge(m, f, x, z, -len / 2 - 0.012f, len / 2 + 0.012f, y - 0.014f, y + 0.006f, 0.014f, st->frame);
    }
    mesh_set_detail(m, old);
    if (balcony && first_floor <= 1 && st->floors > 1) {
        // maenianum: a wooden balcony on brackets, with a railing
        float y = st->g + 0.01f, d = 0.09f;
        float s0 = -len / 2 + 0.08f, s1 = len / 2 - 0.08f;
        color_t wood = color_vary(WOOD, seed + 7, 0.08f);
        fslab(m, f, x, z, s0, s1, y - 0.022f, y, d, color_scale(wood, 0.9f), color_scale(wood, 1.1f), 1);
        old = mesh_set_detail(m, 1);
        int roofed = st->rank >= 2 || rnd(seed, 8) < 0.5f;
        int brackets = (int) ((s1 - s0) / 0.6f) + 1;
        for (int i = 0; i < brackets; i++) {
            float s = s0 + 0.03f + (s1 - s0 - 0.06f) * i / (brackets > 1 ? brackets - 1 : 1);
            fslab(m, f, x, z, s - 0.008f, s + 0.008f, y - 0.075f, y - 0.022f, d * 0.8f, WOOD_DARK, WOOD_DARK, 1);
            vec3 p = fp(f, x, z, s, 0, d - 0.008f);
            post(m, p.x, p.z, y, roofed ? y + st->fh - 0.04f : y + 0.09f, 0.006f, WOOD_DARK);
        }
        fbox(m, f, x, z, s0, s1, y + 0.08f, y + 0.094f, d - 0.014f, d + 0.002f, wood, color_scale(wood, 1.1f));
        fquad(m, f, x, z, s0, s1, y + 0.025f, y + 0.07f, d - 0.006f, color_scale(wood, 0.8f));
        mesh_set_detail(m, old);
        if (roofed) {
            // a pent roof of tiles over the balcony
            float yt = y + st->fh - 0.02f;
            vec3 a = fp(f, x, z, s0 - 0.02f, yt, 0), b = fp(f, x, z, s1 + 0.02f, yt, 0);
            vec3 c = fp(f, x, z, s1 + 0.02f, yt - 0.05f, d + 0.015f), dd = fp(f, x, z, s0 - 0.02f, yt - 0.05f, d + 0.015f);
            vec3 mid = fp(f, x, z, (s0 + s1) / 2, yt - 0.03f, d / 2);
            mesh_quad_out(m, a, b, c, dd, v3(mid.x, mid.y - 1, mid.z), color_scale(st->roof, 0.95f));
            mesh_quad_out(m, a, b, c, dd, v3(mid.x, mid.y + 1, mid.z), color_scale(st->roof, 0.6f));
            old = mesh_set_detail(m, 1);
            vec3 c2 = v3(c.x, c.y - 0.018f, c.z), d2 = v3(dd.x, dd.y - 0.018f, dd.z);
            mesh_quad_out(m, dd, c, c2, d2, mid, color_scale(st->roof, 0.7f));
            mesh_set_detail(m, old);
        }
        // flowers on the balcony
        old = mesh_set_detail(m, 1);
        vec3 p = fp(f, x, z, s0 + 0.1f, y, d * 0.5f);
        potted_plant(m, p.x, p.z, y, 0.06f, LEAF, seed);
        mesh_set_detail(m, old);
    }
}

/** Light well: walls with windows, paving, a cistern head, a tree or pots and laundry */
static void light_well(mesh *m, float ix0, float iz0, float ix1, float iz1, float top, const insula_style *st,
    unsigned int seed)
{
    ring_walls(m, ix0, iz0, ix1, iz1, 0.05f, st->g, 1, st->lower);
    ring_walls(m, ix0, iz0, ix1, iz1, st->g, top, 1, st->wall);
    mesh_flat(m, ix0, iz0, ix1, iz1, 0.054f, color_vary(PAVING, seed, 0.04f));
    float cx = (ix0 + ix1) / 2, cz = (iz0 + iz1) / 2;
    // the inner faces: a wall at z = iz0 faces south, and so on
    int faces[4] = { FACE_SOUTH, FACE_WEST, FACE_NORTH, FACE_EAST };
    float wxs[4] = { cx, ix1, cx, ix0 }, wzs[4] = { iz0, cz, iz1, cz };
    for (int k = 0; k < 4; k++) {
        int f = faces[k];
        float len = (f == FACE_NORTH || f == FACE_SOUTH) ? ix1 - ix0 : iz1 - iz0;
        int n = (int) (len / 0.36f);
        if (n < 1) {
            n = 1;
        }
        for (int i = 0; i < n; i++) {
            float s = -len / 2 + len * (i + 0.5f) / n;
            vec3 p = fp(f, wxs[k], wzs[k], s, 0, 0);
            if (i == n / 2 && (k & 1) == 0) {
                door_at(m, f, p.x, p.z, 0.05f, 0.09f, 0.18f, st->frame, st->door, 0);
            } else {
                small_window(m, f, p.x, p.z, st->g * 0.45f, 0.055f, 0.07f, st->frame);
            }
            for (int fl = 1; fl < st->floors; fl++) {
                float y = st->g + (fl - 1) * st->fh + st->fh * 0.32f;
                if (((unsigned int) (i + fl + k) & 1) == 0 || n == 1) {
                    small_window(m, f, p.x, p.z, y, 0.065f, 0.1f, st->frame);
                }
            }
        }
    }
    // cistern head and greenery
    mesh_cylinder(m, cx, cz, 0.06f, 0.05f, 0.12f, 8, TRAVERTINE, color_scale(TRAVERTINE, 0.9f));
    disc(m, cx, cz, 0.124f, 0.045f, 8, 0x2a3a4a);
    float ox = (ix1 - ix0) * 0.3f, oz = (iz1 - iz0) * 0.3f;
    if (rnd(seed, 1) < 0.5f) {
        little_tree(m, cx - ox, cz + oz, 0.05f, 0.34f, 0.1f, LEAF, seed);
    } else {
        int old = mesh_set_detail(m, 1);
        potted_plant(m, cx - ox, cz + oz, 0.05f, 0.09f, LEAF, seed);
        potted_plant(m, cx + ox, cz - oz, 0.05f, 0.08f, LEAF_DARK, seed + 1);
        mesh_set_detail(m, old);
    }
    float ly = st->g + st->fh * 0.9f;
    laundry(m, v3(ix0, ly, cz + oz * 0.5f), v3(ix1, ly - 0.01f, cz + oz * 0.3f), seed);
}

/** Corner pilasters in the frame colour */
static void insula_quoins(mesh *m, float x0, float z0, float x1, float z1, float top, const insula_style *st)
{
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? x1 : x0, z = (i & 2) ? z1 : z0;
        mesh_box_c(m, x, z, 0.03f, 0.03f, 0.05f, top - 0.03f, color_scale(st->frame, 0.94f), st->frame);
    }
}

static void insula(mesh *m, int size, int level, unsigned int seed)
{
    insula_style st;
    insula_style_for(&st, level, seed);
    // a lane between neighbouring blocks, so a street of insulae reads as separate houses
    float e = size == 1 ? 0.11f : (size == 2 ? 0.13f : 0.08f);
    float x0 = INSET + e, z0 = INSET + e, x1 = size - INSET - e, z1 = size - INSET - e;
    if (size == 1 && st.floors > 2) {
        st.floors = 2;
    }
    // neighbours differ a little in height
    float tall = 0.92f + 0.16f * rnd(seed, 38);
    st.g *= tall;
    st.fh *= tall;
    float top = st.g + st.fh * (st.floors - 1);
    // which faces have the shops, the entrance and the balconies
    int shop_face = pick(seed, 30, 4);
    int shop_face2 = (shop_face + (rnd(seed, 31) < 0.5f ? 1 : 3)) & 3;
    int entrance_face = (shop_face + 2) & 3;
    int balcony_face = rnd(seed, 32) < 0.5f ? shop_face : shop_face2;
    int balcony2 = level >= HOUSE_LARGE_INSULA || (level == HOUSE_MEDIUM_INSULA && rnd(seed, 33) < 0.5f) ?
        (balcony_face + 2) & 3 : -1;
    color_t plinth = color_vary(STONE, seed + 34, 0.04f);
    mesh_box(m, x0 - 0.012f, 0, z0 - 0.012f, x1 + 0.012f, 0.05f, z1 + 0.012f, color_scale(plinth, 0.92f), plinth);
    margin_props(m, x0 - 0.012f, z0 - 0.012f, x1 + 0.012f, z1 + 0.012f, INSET + e - 0.012f, entrance_face, seed + 77);
    float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
    if (size >= 3) {
        // ring of apartments around a light well
        float ring = (x1 - x0) * 0.33f;
        float ix0 = x0 + ring, iz0 = z0 + ring, ix1 = x1 - ring, iz1 = z1 - ring;
        ring_walls(m, x0, z0, x1, z1, 0.05f, st.g, 0, st.lower);
        ring_walls(m, x0, z0, x1, z1, st.g, top, 0, st.wall);
        for (int f = 0; f < 4; f++) {
            float wx = f == FACE_EAST ? x1 : (f == FACE_WEST ? x0 : cx);
            float wz = f == FACE_SOUTH ? z1 : (f == FACE_NORTH ? z0 : cz);
            int kind = (f == shop_face || f == shop_face2) ? 0 : (f == entrance_face ? 2 : 1);
            insula_face(m, f, wx, wz, x1 - x0, 0, &st, kind, f == balcony_face || f == balcony2,
                seed + (unsigned int) f * 101u);
        }
        light_well(m, ix0, iz0, ix1, iz1, top, &st, seed);
        int old = mesh_set_detail(m, 1);
        for (int f = 0; f < 4; f++) {
            float wx = f == FACE_EAST ? x1 : (f == FACE_WEST ? x0 : cx);
            float wz = f == FACE_SOUTH ? z1 : (f == FACE_NORTH ? z0 : cz);
            fledge(m, f, wx, wz, -(x1 - x0) / 2 - 0.02f, (x1 - x0) / 2 + 0.02f, top - 0.05f, top - 0.02f, 0.02f,
                st.frame);
        }
        mesh_set_detail(m, old);
        insula_quoins(m, x0, z0, x1, z1, top, &st);
        ring_roof(m, x0, z0, x1, z1, ix0, iz0, ix1, iz1, top, ring * 0.27f, 0.06f, st.roof);
        return;
    }
    // a solid block, sometimes with a lower front part
    int stepped = size >= 2 && st.floors >= 3 && rnd(seed, 35) < 0.5f;
    float zm = stepped ? z0 + (z1 - z0) * 0.55f : z1;
    float back_top = top;
    mesh_box(m, x0, 0.05f, z0, x1, st.g, zm, st.lower, st.lower);
    mesh_box(m, x0, st.g, z0, x1, back_top, zm, st.wall, st.wall);
    int old;
    if (stepped) {
        insula_style low = st;
        low.floors = st.floors - 1;
        float low_top = low.g + low.fh * (low.floors - 1);
        mesh_box(m, x0, 0.05f, zm, x1, st.g, z1, st.lower, st.lower);
        mesh_box(m, x0, st.g, zm, x1, low_top, z1, st.wall, st.wall);
        float len_z = z1 - zm;
        // front part
        insula_face(m, FACE_SOUTH, cx, z1, x1 - x0, 0, &low, 0, 1, seed + 1);
        insula_face(m, FACE_EAST, x1, (zm + z1) / 2, len_z, 0, &low, shop_face & 1 ? 0 : 1, 0, seed + 2);
        insula_face(m, FACE_WEST, x0, (zm + z1) / 2, len_z, 0, &low, shop_face & 1 ? 1 : 0, 0, seed + 3);
        // back part
        insula_face(m, FACE_NORTH, cx, z0, x1 - x0, 0, &st, 2, 0, seed + 4);
        insula_face(m, FACE_EAST, x1, (z0 + zm) / 2, zm - z0, 0, &st, 1, 0, seed + 5);
        insula_face(m, FACE_WEST, x0, (z0 + zm) / 2, zm - z0, 0, &st, 1, 0, seed + 6);
        insula_face(m, FACE_SOUTH, cx, zm, x1 - x0, low.floors, &st, 1, 0, seed + 7);
        old = mesh_set_detail(m, 1);
        mesh_box(m, x0 - 0.016f, low_top - 0.05f, zm, x1 + 0.016f, low_top - 0.025f, z1 + 0.016f, st.frame, st.frame);
        mesh_box(m, x0 - 0.016f, top - 0.05f, z0 - 0.016f, x1 + 0.016f, top - 0.025f, zm, st.frame, st.frame);
        mesh_set_detail(m, old);
        shape_roof(m, x0, zm, x1, z1, low_top, 0.16f, SHAPE_ROOF_HIP, 0.055f, color_scale(st.roof, 0.96f), st.wall);
        shape_roof(m, x0, z0, x1, zm, top, 0.2f, SHAPE_ROOF_HIP, 0.055f, st.roof, st.wall);
        return;
    }
    for (int f = 0; f < 4; f++) {
        float wx = f == FACE_EAST ? x1 : (f == FACE_WEST ? x0 : cx);
        float wz = f == FACE_SOUTH ? z1 : (f == FACE_NORTH ? z0 : cz);
        int kind = (f == shop_face || f == shop_face2) ? 0 : (f == entrance_face ? 2 : 1);
        insula_face(m, f, wx, wz, x1 - x0, 0, &st, kind, f == balcony_face || f == balcony2,
            seed + (unsigned int) f * 101u);
    }
    old = mesh_set_detail(m, 1);
    mesh_box(m, x0 - 0.016f, top - 0.05f, z0 - 0.016f, x1 + 0.016f, top - 0.025f, z1 + 0.016f, st.frame, st.frame);
    mesh_set_detail(m, old);
    insula_quoins(m, x0, z0, x1, z1, top, &st);
    if (size >= 2 && rnd(seed, 36) < 0.5f) {
        // roof over the back, a roof terrace with a pergola and plants over the front
        int q = pick(seed, 37, 4);
        int start = m->count;
        float h = (x1 - x0) / 2;
        float zt = -h + 2 * h * 0.64f;
        shape_roof(m, -h, -h, h, zt, top, 0.2f, SHAPE_ROOF_HIP, 0.055f, st.roof, st.wall);
        mesh_box(m, -h - 0.012f, top - 0.03f, zt, h + 0.012f, top - 0.01f, h + 0.012f, st.frame,
            color_vary(PAVING, seed, 0.04f));
        shape_low_wall(m, -h - 0.012f, zt, h + 0.012f, h + 0.012f, top - 0.01f, 0.07f, 0.025f, st.frame);
        pergola(m, -h * 0.75f, zt + 0.1f, -h * 0.1f, h - 0.08f, top - 0.01f, 0.2f, seed);
        old = mesh_set_detail(m, 1);
        potted_plant(m, h * 0.7f, h - 0.08f, top - 0.01f, 0.09f, LEAF, seed);
        potted_plant(m, h * 0.45f, h - 0.08f, top - 0.01f, 0.07f, FLOWER_RED, seed + 1);
        potted_plant(m, h * 0.8f, zt + 0.12f, top - 0.01f, 0.08f, LEAF_DARK, seed + 2);
        mesh_box(m, h * 0.1f, top - 0.01f, zt + 0.06f, h * 0.5f, top + 0.035f, zt + 0.1f, WOOD,
            color_scale(WOOD, 1.1f));
        laundry(m, v3(-h * 0.05f, top + 0.15f, zt + 0.08f), v3(h * 0.85f, top + 0.14f, h - 0.03f), seed);
        post(m, h * 0.85f, h - 0.03f, top - 0.01f, top + 0.16f, 0.006f, WOOD_DARK);
        mesh_set_detail(m, old);
        place_since(m, start, q, 1, cx, cz);
        return;
    }
    // hipped or gabled, so the roofs of a row of houses do not run into one
    if (rnd(seed, 39) < 0.45f) {
        int along_x = rnd(seed, 40) < 0.5f;
        shape_roof(m, x0, z0, x1, z1, top, 0.1f + 0.06f * size, along_x ? SHAPE_ROOF_GABLE_X : SHAPE_ROOF_GABLE_Z,
            0.045f, st.roof, st.wall);
    } else {
        shape_roof(m, x0, z0, x1, z1, top, 0.1f + 0.06f * size, SHAPE_ROOF_HIP, 0.045f, st.roof, st.wall);
    }
}

// ---------------------------------------------------------------------------------------------
// Villas: a domus with an atrium, a peristyle garden, wings with tiled roofs and an entrance porch

/** Column with a base, a tapering shaft and a capital (44 triangles, half of them detail) */
static void column(mesh *m, float x, float z, float y0, float y1, float r, color_t c)
{
    float h = y1 - y0;
    float pr[] = { r, r * 0.84f };
    float ph[] = { h * 0.04f, h * 0.88f };
    shape_lathe(m, x, y0, z, pr, ph, 2, 6, c, 0);
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x, z, r * 1.3f, r * 1.3f, y0, y0 + h * 0.04f, color_scale(c, 0.92f), c);
    float er[] = { r * 0.84f, r * 1.25f };
    float eh[] = { h * 0.88f, h * 0.94f };
    shape_lathe(m, x, y0, z, er, eh, 2, 6, c, 0);
    mesh_set_detail(m, old);
    mesh_box_c(m, x, z, r * 1.35f, r * 1.35f, y0 + h * 0.94f, y1, color_scale(c, 0.92f), c);
}

/** Row of columns from (xa, za) to (xb, zb), ends included */
static void column_row(mesh *m, float xa, float za, float xb, float zb, int count, float y0, float y1, float r,
    color_t c)
{
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0.5f;
        column(m, xa + (xb - xa) * t, za + (zb - za) * t, y0, y1, r, c);
    }
}

/** Statue on a pedestal */
static void statue(mesh *m, float x, float z, float y, float h, color_t c, color_t base)
{
    mesh_box_c(m, x, z, h * 0.2f, h * 0.2f, y, y + h * 0.35f, color_scale(base, 0.92f), base);
    float y1 = y + h * 0.35f;
    int old = mesh_set_detail(m, 1);
    float r[] = { h * 0.13f, h * 0.1f, h * 0.12f, h * 0.05f };
    float hh[] = { 0, h * 0.3f, h * 0.48f, h * 0.56f };
    shape_lathe(m, x, y1, z, r, hh, 4, 6, c, 0);
    lump(m, x, y1 + h * 0.6f, z, h * 0.05f, h * 0.06f, h * 0.05f, c);
    mesh_box(m, x + h * 0.08f, y1 + h * 0.42f, z - h * 0.02f, x + h * 0.12f, y1 + h * 0.68f, z + h * 0.02f, c, c);
    mesh_set_detail(m, old);
}

/** Round fountain: a basin with a bowl on a stem and a jet of water */
static void fountain(mesh *m, float x, float z, float y, float r, color_t stone)
{
    mesh_cylinder(m, x, z, r, y, y + 0.05f, 8, color_scale(stone, 0.92f), stone);
    disc(m, x, z, y + 0.054f, r * 0.85f, 8, WATER);
    float sr[] = { r * 0.18f, r * 0.12f, r * 0.14f, r * 0.45f, r * 0.42f };
    float sh[] = { 0, 0.06f, 0.1f, 0.13f, 0.14f };
    shape_lathe(m, x, y + 0.05f, z, sr, sh, 5, 6, stone, 0);
    disc(m, x, z, y + 0.19f, r * 0.38f, 6, WATER);
    int old = mesh_set_detail(m, 1);
    mesh_cone(m, x, z, r * 0.08f, y + 0.19f, y + 0.27f, 5, 0x9cc4e0);
    mesh_set_detail(m, old);
}

/** Box hedge along x or z */
static void hedge(mesh *m, float x0, float z0, float x1, float z1, float h)
{
    mesh_box(m, x0, 0, z0, x1, h, z1, color_scale(LEAF_DARK, 0.9f), color_vary(LEAF_DARK, (unsigned int) (x0 * 100), 0.06f));
}

/** Formal garden: grass, paths crossing at a fountain, hedges, flower beds and trees */
static void formal_garden(mesh *m, float x0, float z0, float x1, float z1, int rank, unsigned int seed)
{
    float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
    float w = x1 - x0, d = z1 - z0;
    mesh_flat(m, x0, z0, x1, z1, 0.006f, color_vary(GRASS, seed, 0.05f));
    color_t path = color_vary(SAND, seed + 1, 0.04f);
    float pw = 0.05f;
    int old;
    if (rnd(seed, 60) < 0.5f && w > 0.5f && d > 0.5f) {
        // piscina: a pool in a marble rim in the middle, trees in the corners, flowers along the pool
        float px = fmaxf(w * 0.24f, 0.14f), pz = fmaxf(d * 0.2f, 0.12f);
        color_t rim = rank >= 2 ? MARBLE : TRAVERTINE;
        mesh_flat(m, cx - px - 0.06f, cz - pz - 0.06f, cx + px + 0.06f, cz + pz + 0.06f, 0.01f, path);
        mesh_box(m, cx - px, 0, cz - pz, cx + px, 0.045f, cz + pz, color_scale(rim, 0.9f), rim);
        mesh_flat(m, cx - px + 0.025f, cz - pz + 0.025f, cx + px - 0.025f, cz + pz - 0.025f, 0.047f, WATER);
        if (rank >= 2) {
            statue(m, cx, cz, 0.047f, 0.17f, MARBLE, rim);
        } else {
            old = mesh_set_detail(m, 1);
            mesh_cone(m, cx, cz, 0.012f, 0.047f, 0.14f, 5, 0x9cc4e0);
            mesh_set_detail(m, old);
        }
        old = mesh_set_detail(m, 1);
        crop_row(m, cx - px + 0.04f, cx + px - 0.04f, cz - pz - 0.1f, 0.025f, 0.035f, FLOWER_RED);
        crop_row(m, cx - px + 0.04f, cx + px - 0.04f, cz + pz + 0.1f, 0.025f, 0.035f,
            rank >= 2 ? FLOWER_YELLOW : FLOWER_RED);
        mesh_set_detail(m, old);
        for (int q = 0; q < 4; q++) {
            unsigned int qs = seed + (unsigned int) q * 17u;
            float tx = (q & 1) ? x1 - 0.2f : x0 + 0.2f, tz = (q & 2) ? z1 - 0.2f : z0 + 0.2f;
            if (rank >= 2 && ((q + (int) (seed & 1)) & 1)) {
                shape_cypress(m, tx, tz, 0, 0.36f + 0.06f * rnd(qs, 1), 0.06f, color_vary(LEAF_DARK, qs, 0.06f));
            } else {
                little_tree(m, tx, tz, 0, 0.3f + 0.06f * rnd(qs, 2), 0.11f, rnd(qs, 3) < 0.5f ? LEAF : 0x6a8a3a, qs);
            }
        }
        if (rank >= 3) {
            statue(m, x0 + 0.1f, cz, 0, 0.2f, MARBLE, MARBLE_SHADE);
            statue(m, x1 - 0.1f, cz, 0, 0.2f, MARBLE, MARBLE_SHADE);
        }
        return;
    }
    mesh_flat(m, x0, cz - pw, x1, cz + pw, 0.01f, path);
    mesh_flat(m, cx - pw, z0, cx + pw, z1, 0.012f, path);
    if (rank >= 3 && w > 1.2f) {
        // euripus: a long canal pool along the garden
        float px0 = x0 + w * 0.18f, px1 = x1 - w * 0.18f;
        mesh_box(m, px0, 0, cz - 0.09f, px1, 0.04f, cz + 0.09f, MARBLE_SHADE, MARBLE);
        mesh_flat(m, px0 + 0.025f, cz - 0.065f, px1 - 0.025f, cz + 0.065f, 0.042f, WATER);
        fountain(m, cx, cz, 0.04f, 0.07f, MARBLE);
    } else {
        fountain(m, cx, cz, 0, rank >= 1 ? 0.12f : 0.09f, rank >= 2 ? MARBLE : TRAVERTINE);
    }
    // hedges framing the four beds, flowers and trees in them
    float hx = w / 2 - 0.06f, hz = d / 2 - 0.06f;
    for (int q = 0; q < 4; q++) {
        float sx = (q & 1) ? 1.0f : -1.0f, sz = (q & 2) ? 1.0f : -1.0f;
        float bx0 = cx + sx * (pw + 0.03f), bx1 = cx + sx * hx;
        float bz0 = cz + sz * (pw + 0.03f), bz1 = cz + sz * hz;
        if (rank >= 3 && w > 1.2f) {
            bz0 = cz + sz * 0.12f;
        }
        float lx = fminf(bx0, bx1), hx2 = fmaxf(bx0, bx1), lz = fminf(bz0, bz1), hz2 = fmaxf(bz0, bz1);
        if (hx2 - lx < 0.12f || hz2 - lz < 0.12f) {
            continue;
        }
        unsigned int qs = seed + (unsigned int) q * 17u;
        hedge(m, lx, sz > 0 ? lz : hz2 - 0.03f, hx2, sz > 0 ? lz + 0.03f : hz2, 0.04f);
        hedge(m, sx > 0 ? lx : hx2 - 0.03f, lz, sx > 0 ? lx + 0.03f : hx2, hz2, 0.04f);
        float tx = (lx + hx2) / 2, tz = (lz + hz2) / 2;
        if ((q + (int) (seed & 1)) & 1) {
            if (rank >= 2) {
                shape_cypress(m, tx, tz, 0, 0.36f + 0.06f * rnd(qs, 1), 0.06f, color_vary(LEAF_DARK, qs, 0.06f));
            } else {
                little_tree(m, tx, tz, 0, 0.32f, 0.1f, LEAF, qs);
            }
        } else {
            little_tree(m, tx, tz, 0, 0.3f + 0.06f * rnd(qs, 2), 0.11f, rnd(qs, 3) < 0.5f ? LEAF : 0x6a8a3a, qs);
            old = mesh_set_detail(m, 1);
            crop_row(m, lx + 0.06f, hx2 - 0.06f, sz > 0 ? hz2 - 0.05f : lz + 0.05f, 0.02f, 0.035f,
                (q & 2) ? FLOWER_RED : FLOWER_YELLOW);
            mesh_set_detail(m, old);
        }
    }
    if (rank >= 2) {
        // statues where the paths meet the colonnade
        if (rank >= 3) {
            statue(m, x0 + 0.1f, cz, 0, 0.2f, MARBLE, MARBLE_SHADE);
            statue(m, x1 - 0.1f, cz, 0, 0.2f, MARBLE, MARBLE_SHADE);
        } else {
            statue(m, cx, z0 + 0.1f, 0, 0.2f, MARBLE, MARBLE_SHADE);
        }
    }
}

typedef struct {
    color_t wall;
    color_t trim;
    color_t roof;
    color_t plinth;
    color_t column;
    color_t door;
    color_t shutter;
    float h;    // top of the walls
} villa_style;

/** Block of rooms: stone plinth, plastered walls, cornice */
static void room_block(mesh *m, float x0, float z0, float x1, float z1, float h, const villa_style *st)
{
    mesh_box(m, x0 - 0.01f, 0, z0 - 0.01f, x1 + 0.01f, 0.06f, z1 + 0.01f, color_scale(st->plinth, 0.92f), st->plinth);
    mesh_box(m, x0, 0.06f, z0, x1, h, z1, st->wall, st->wall);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x0 - 0.014f, h - 0.045f, z0 - 0.014f, x1 + 0.014f, h - 0.02f, z1 + 0.014f, color_scale(st->trim, 0.95f),
        st->trim);
    mesh_set_detail(m, old);
}

/** Covered walk along a wall of the court: a pent roof from the wall down to a row of columns */
static void colonnade_walk(mesh *m, int f, float x, float z, float s0, float s1, float walk, float ytop, int count,
    float r, const villa_style *st, float floor_y, color_t dado)
{
    if (dado) {
        // painted lower zone of the wall behind the columns
        fquad(m, f, x, z, s0, s1, floor_y, floor_y + 0.12f, 0.003f, dado);
    }
    vec3 a = fp(f, x, z, s0, 0, walk), b = fp(f, x, z, s1, 0, walk);
    float yc = ytop - 0.1f;
    float inset = 0.06f;
    vec3 ca = fp(f, x, z, s0 + inset, 0, walk - 0.03f), cb = fp(f, x, z, s1 - inset, 0, walk - 0.03f);
    column_row(m, ca.x, ca.z, cb.x, cb.z, count, 0.02f, yc, r, st->column);
    // beam over the columns
    int old = mesh_set_detail(m, 0);
    fbox(m, f, x, z, s0 + inset - 0.03f, s1 - inset + 0.03f, yc, yc + 0.03f, walk - 0.055f, walk - 0.005f,
        color_scale(st->trim, 0.95f), st->trim);
    mesh_set_detail(m, old);
    // pent roof
    vec3 w0 = fp(f, x, z, s0, ytop, 0), w1 = fp(f, x, z, s1, ytop, 0);
    vec3 e1 = fp(f, x, z, s1, yc + 0.01f, walk + 0.03f), e0 = fp(f, x, z, s0, yc + 0.01f, walk + 0.03f);
    vec3 mid = fp(f, x, z, (s0 + s1) / 2, (ytop + yc) / 2, walk / 2);
    mesh_quad_out(m, w0, w1, e1, e0, v3(mid.x, mid.y - 1, mid.z), color_scale(st->roof, 0.97f));
    mesh_quad_out(m, w0, w1, e1, e0, v3(mid.x, mid.y + 1, mid.z), color_scale(st->roof, 0.6f));
    old = mesh_set_detail(m, 1);
    mesh_quad_out(m, e0, e1, v3(e1.x, e1.y - 0.02f, e1.z), v3(e0.x, e0.y - 0.02f, e0.z), mid, color_scale(st->roof, 0.7f));
    mesh_set_detail(m, old);
    (void) a;
    (void) b;
    // paving under the walk
    vec3 p0 = fp(f, x, z, s0, 0, 0), p1 = fp(f, x, z, s1, 0, walk);
    mesh_flat(m, fminf(p0.x, p1.x), fminf(p0.z, p1.z), fmaxf(p0.x, p1.x), fmaxf(p0.z, p1.z), 0.014f,
        color_vary(PAVING, 5, 0.03f));
}

/** Small windows high up along a wall */
static void wall_windows(mesh *m, int f, float x, float z, float len, float y, float spacing, color_t frame,
    color_t shutter)
{
    int n = (int) (len / spacing);
    for (int i = 0; i < n; i++) {
        float s = -len / 2 + len * (i + 0.5f) / n;
        vec3 p = fp(f, x, z, s, 0, 0);
        if (shutter) {
            window_at(m, f, p.x, p.z, y, 0.06f, 0.08f, frame, shutter);
        } else {
            small_window(m, f, p.x, p.z, y, 0.05f, 0.07f, frame);
        }
    }
}

/**
 * Gable roof with pediments at its ends: an entablature band, tiled slopes with eaves and a dark
 * tympanum in each pediment. Ridge along x (axis 0) or z (axis 1). Returns the top.
 */
static float pediment_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float rise, int axis,
    color_t roof, color_t stone)
{
    const float band = 0.05f;
    mesh_box(m, x0 - 0.008f, y, z0 - 0.008f, x1 + 0.008f, y + band, z1 + 0.008f, color_scale(stone, 0.9f), stone);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x0 - 0.02f, y + band - 0.014f, z0 - 0.02f, x1 + 0.02f, y + band, z1 + 0.02f, stone, stone);
    mesh_set_detail(m, old);
    float top = shape_roof(m, x0, z0, x1, z1, y + band, rise, axis ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.035f,
        roof, stone);
    old = mesh_set_detail(m, 1);
    float yb = y + band + 0.012f;
    for (int end = 0; end < 2; end++) {
        vec3 a, b, c, out;
        if (axis == 0) {
            float x = end ? x1 + 0.004f : x0 - 0.004f, zm = (z0 + z1) / 2, half = (z1 - z0) / 2 - 0.05f;
            a = v3(x, yb, zm - half);
            b = v3(x, yb, zm + half);
            c = v3(x, yb + rise * (half / ((z1 - z0) / 2)) - 0.02f, zm);
            out = v3(end ? x + 1 : x - 1, yb, zm);
        } else {
            float z = end ? z1 + 0.004f : z0 - 0.004f, xm = (x0 + x1) / 2, half = (x1 - x0) / 2 - 0.05f;
            a = v3(xm - half, yb, z);
            b = v3(xm + half, yb, z);
            c = v3(xm, yb + rise * (half / ((x1 - x0) / 2)) - 0.02f, z);
            out = v3(xm, yb, end ? z + 1 : z - 1);
        }
        mesh_tri_out(m, a, b, c, v3_add(c, v3_sub(c, out)), color_scale(stone, 0.78f));
    }
    mesh_set_detail(m, old);
    return top;
}

/** Gabled porch with columns in front of a door on the +z side: from the wall at z_wall out to z_out */
static void porch(mesh *m, float cx, float z_wall, float z_out, float half_w, float h, float r, int columns,
    const villa_style *st)
{
    float zc = z_out - r * 1.5f;
    if (columns >= 4) {
        column_row(m, cx - half_w + r * 1.5f, zc, cx + half_w - r * 1.5f, zc, 4, 0.06f, h, r, st->column);
    } else {
        column(m, cx - half_w + r * 1.5f, zc, 0.06f, h, r, st->column);
        column(m, cx + half_w - r * 1.5f, zc, 0.06f, h, r, st->column);
    }
    mesh_box(m, cx - half_w - 0.02f, 0, z_wall, cx + half_w + 0.02f, 0.06f, z_out, color_scale(st->plinth, 0.95f),
        st->plinth);
    mesh_box(m, cx - half_w, h, z_wall, cx + half_w, h + 0.04f, z_out, color_scale(st->trim, 0.92f), st->trim);
    pediment_roof(m, cx - half_w, z_wall, cx + half_w, z_out, h + 0.04f, 0.1f, 1, st->roof, st->trim);
}

static void villa_style_for(villa_style *st, int rank, unsigned int seed)
{
    st->wall = rank >= 3 ? color_vary(0xeee8da, seed, 0.02f) : plaster_color(seed, 40);
    st->trim = rank >= 2 ? color_vary(MARBLE, seed + 41, 0.02f) : color_vary(TRAVERTINE, seed + 41, 0.03f);
    st->roof = color_vary(TERRACOTTA, seed + 42, 0.05f);
    st->plinth = rank >= 2 ? color_vary(MARBLE_SHADE, seed + 43, 0.03f) : color_vary(STONE, seed + 43, 0.04f);
    st->column = rank >= 2 ? MARBLE : color_vary(0xebe5d6, seed + 44, 0.02f);
    st->door = color_vary(rnd(seed, 45) < 0.5f ? WOOD_DARK : 0x5a3a24, seed + 46, 0.1f);
    st->shutter = shutter_color(seed, 47);
    st->h = 0.4f + 0.02f * rank;
}

static void villa(mesh *m, int size, int level, unsigned int seed)
{
    const float INSET_V = 0.13f; // room around the walls, so neighbouring villas stay apart
    int rank = level - HOUSE_SMALL_VILLA;
    if (size < 2) {
        // squeezed onto one tile: a small house with an atrium roof
        casa_unit(m, 1, seed, 0);
        place_since(m, 0, 0, 1, 0.5f, 0.5f);
        return;
    }
    villa_style st;
    villa_style_for(&st, rank, seed);
    float x0 = INSET_V, z0 = INSET_V, x1 = size - INSET_V, z1 = size - INSET_V;
    margin_props(m, x0 - 0.01f, z0 - 0.01f, x1 + 0.01f, z1, INSET_V - 0.01f, FACE_SOUTH, seed + 77);
    float L = x1 - x0;
    float cx = size / 2.0f;
    float h = st.h;
    float fz = z1 - 0.17f;                    // front wall of the house
    float zg = z0 + L * (size >= 4 ? 0.58f : 0.55f);  // front of the garden
    float dr = size >= 4 ? 0.42f : 0.34f;    // depth of the rooms around the garden
    float walk = size >= 4 ? 0.17f : 0.14f;  // covered walk
    float cr = size >= 4 ? 0.026f : 0.022f;  // column radius
    int open_side = rank == 0 ? (rnd(seed, 48) < 0.5f ? FACE_EAST : FACE_WEST) : -1;
    // forecourt
    mesh_flat(m, x0, fz, x1, z1, 0.006f, color_vary(PAVING, seed, 0.04f));
    // ---- atrium house at the front
    float az0 = zg, az1 = fz;
    float ch = size >= 4 ? 0.24f : 0.17f;
    float acz = (az0 + az1) / 2;
    float ix0 = cx - ch * 1.2f, ix1 = cx + ch * 1.2f, iz0 = acz - ch, iz1 = acz + ch;
    float ah = h + 0.04f;
    mesh_box(m, x0 - 0.01f, 0, az0 - 0.01f, x1 + 0.01f, 0.06f, az1 + 0.01f, color_scale(st.plinth, 0.92f), st.plinth);
    ring_walls(m, x0, az0, x1, az1, 0.06f, ah, 0, st.wall);
    ring_walls(m, ix0, iz0, ix1, iz1, 0.06f, ah, 1, color_scale(st.wall, 0.95f));
    // impluvium
    mesh_flat(m, ix0, iz0, ix1, iz1, 0.064f, rank >= 2 ? 0xd8d2c4 : 0xb8ac94);
    float pw = ch * 0.55f;
    mesh_box(m, cx - pw * 1.2f, 0.064f, acz - pw, cx + pw * 1.2f, 0.085f, acz + pw, st.trim, st.trim);
    mesh_flat(m, cx - pw * 1.2f + 0.02f, acz - pw + 0.02f, cx + pw * 1.2f - 0.02f, acz + pw - 0.02f, 0.088f, WATER);
    int old = mesh_set_detail(m, 1);
    // the inner walls of the atrium get doors and a painted dado
    small_window(m, FACE_NORTH, cx, iz1, 0.08f, 0.09f, 0.2f, st.trim);
    small_window(m, FACE_SOUTH, cx, iz0, 0.08f, 0.12f, 0.24f, st.trim);
    mesh_set_detail(m, old);
    // cornice
    old = mesh_set_detail(m, 1);
    for (int f = 0; f < 4; f++) {
        float wx = f == FACE_EAST ? x1 : (f == FACE_WEST ? x0 : cx);
        float wz = f == FACE_SOUTH ? az1 : (f == FACE_NORTH ? az0 : acz);
        float len = (f == FACE_NORTH || f == FACE_SOUTH) ? L : az1 - az0;
        fledge(m, f, wx, wz, -len / 2 - 0.016f, len / 2 + 0.016f, ah - 0.05f, ah - 0.02f, 0.016f, st.trim);
    }
    mesh_set_detail(m, old);
    ring_roof(m, x0, az0, x1, az1, ix0, iz0, ix1, iz1, ah, size >= 4 ? 0.16f : 0.13f, 0.05f, st.roof);
    // front: door, windows, porch or benches, steps
    float porch_w = size >= 4 ? 0.26f : 0.2f;
    if (rank >= 1) {
        porch(m, cx, fz, z1 - 0.01f, porch_w, h - 0.04f, cr, rank >= 3 ? 4 : 2, &st);
    } else {
        mesh_box(m, cx - 0.16f, 0, fz, cx + 0.16f, 0.03f, fz + 0.06f, color_scale(st.plinth, 0.95f), st.plinth);
        old = mesh_set_detail(m, 1);
        fslab(m, FACE_SOUTH, cx, fz, -0.11f, -0.09f, 0.06f, 0.26f, 0.02f, st.trim, st.trim, 0);
        fslab(m, FACE_SOUTH, cx, fz, 0.09f, 0.11f, 0.06f, 0.26f, 0.02f, st.trim, st.trim, 0);
        mesh_set_detail(m, old);
        canopy(m, FACE_SOUTH, cx, fz, -0.14f, 0.14f, 0.32f, 0.1f, 0.04f, color_scale(st.roof, 0.95f));
    }
    shape_door(m, cx, fz, 0.06f, 0.11f, 0.21f, FACE_SOUTH, rank >= 2, st.trim, st.door);
    float side_len = (L / 2 - porch_w - 0.06f);
    wall_windows(m, FACE_SOUTH, cx - porch_w - 0.03f - side_len / 2, fz, side_len, 0.2f, 0.32f, st.trim, st.shutter);
    wall_windows(m, FACE_SOUTH, cx + porch_w + 0.03f + side_len / 2, fz, side_len, 0.2f, 0.32f, st.trim, st.shutter);
    wall_windows(m, FACE_EAST, x1, acz, az1 - az0, 0.22f, 0.36f, st.trim, st.shutter);
    wall_windows(m, FACE_WEST, x0, acz, az1 - az0, 0.22f, 0.36f, st.trim, st.shutter);
    // benches and planters by the door
    old = mesh_set_detail(m, 1);
    for (int side = -1; side <= 1; side += 2) {
        float bx = cx + side * (porch_w + 0.14f);
        mesh_box(m, bx - 0.08f, 0, fz + 0.02f, bx + 0.08f, 0.05f, fz + 0.06f, st.plinth, color_scale(st.plinth, 1.05f));
        potted_plant(m, cx + side * (L / 2 - 0.12f), z1 - 0.07f, 0.006f, 0.1f, LEAF, seed + (unsigned int) side);
    }
    mesh_set_detail(m, old);
    // ---- rooms around the peristyle
    float gx0 = x0 + dr, gx1 = x1 - dr, gz0 = z0 + dr, gz1 = zg;
    if (open_side == FACE_WEST) {
        gx0 = x0 + 0.05f;
    } else if (open_side == FACE_EAST) {
        gx1 = x1 - 0.05f;
    }
    room_block(m, x0, z0, x1, z0 + dr, h, &st);
    shape_roof(m, x0, z0, x1, z0 + dr, h, 0.15f, rnd(seed, 61) < 0.5f ? SHAPE_ROOF_HIP : SHAPE_ROOF_GABLE_X, 0.05f,
        st.roof, st.wall);
    wall_windows(m, FACE_NORTH, cx, z0, L, 0.22f, 0.4f, st.trim, st.shutter);
    for (int side = 0; side < 2; side++) {
        int f = side ? FACE_EAST : FACE_WEST;
        float wx0 = side ? x1 - dr : x0, wx1 = side ? x1 : x0 + dr;
        if (f == open_side) {
            // a garden wall instead of rooms
            float wx = side ? x1 - 0.05f : x0;
            mesh_box(m, wx, 0, z0 + dr, wx + 0.05f, 0.26f, zg, st.wall, st.trim);
            continue;
        }
        room_block(m, wx0, z0 + dr, wx1, zg, h - 0.04f, &st);
        shape_roof(m, wx0, z0 + dr, wx1, zg, h - 0.04f, 0.13f, SHAPE_ROOF_GABLE_Z, 0.05f, color_scale(st.roof, 0.97f),
            st.wall);
        wall_windows(m, f, side ? x1 : x0, (z0 + dr + zg) / 2, zg - z0 - dr, 0.22f, 0.4f, st.trim, st.shutter);
    }
    // a painted band along the foot of the outer walls, as on the pictures of the grander houses
    if (rank >= 1) {
        color_t band = rnd(seed, 51) < 0.6f ? 0x9a4634 : 0xa8783e;
        old = mesh_set_detail(m, 1);
        fquad(m, FACE_NORTH, cx, z0, -L / 2, L / 2, 0.06f, 0.14f, 0.003f, band);
        if (open_side != FACE_WEST) {
            fquad(m, FACE_WEST, x0, (z0 + az1) / 2, -(az1 - z0) / 2, (az1 - z0) / 2, 0.06f, 0.14f, 0.003f, band);
        }
        if (open_side != FACE_EAST) {
            fquad(m, FACE_EAST, x1, (z0 + az1) / 2, -(az1 - z0) / 2, (az1 - z0) / 2, 0.06f, 0.14f, 0.003f, band);
        }
        mesh_set_detail(m, old);
    }
    // west and east ends of the back block
    wall_windows(m, FACE_WEST, x0, z0 + dr / 2, dr, 0.24f, 0.3f, st.trim, 0);
    wall_windows(m, FACE_EAST, x1, z0 + dr / 2, dr, 0.24f, 0.3f, st.trim, 0);
    // covered walks with columns around the garden
    float walk_top = h - 0.085f;
    float sp = size >= 4 ? 0.48f : 0.4f;
    float gw = gx1 - gx0, gd = gz1 - gz0;
    int nx = (int) (gw / sp) + 1, nz = (int) (gd / sp) + 1;
    color_t dado = rank >= 1 ? (rnd(seed, 50) < 0.6f ? 0x8e3a2c : 0xb07a34) : 0;
    colonnade_walk(m, FACE_SOUTH, (gx0 + gx1) / 2, gz0, -gw / 2, gw / 2, walk, walk_top, nx, cr, &st, 0.06f, dado);
    if (rank >= 1) {
        colonnade_walk(m, FACE_NORTH, (gx0 + gx1) / 2, gz1, -gw / 2, gw / 2, walk, walk_top, nx, cr, &st, 0.06f, dado);
    }
    if (open_side != FACE_WEST && rank >= 1) {
        colonnade_walk(m, FACE_EAST, gx0, (gz0 + gz1) / 2, -(gd / 2 - walk), gd / 2 - walk, walk, walk_top, nz - 1, cr,
            &st, 0.06f, dado);
    }
    if (open_side != FACE_EAST && rank >= 1) {
        colonnade_walk(m, FACE_WEST, gx1, (gz0 + gz1) / 2, -(gd / 2 - walk), gd / 2 - walk, walk, walk_top, nz - 1, cr,
            &st, 0.06f, dado);
    }
    // doors from the walks into the rooms
    door_at(m, FACE_SOUTH, cx - gw * 0.25f, gz0, 0.06f, 0.09f, 0.19f, st.trim, st.door, 0);
    door_at(m, FACE_SOUTH, cx + gw * 0.25f, gz0, 0.06f, 0.09f, 0.19f, st.trim, st.door, 0);
    door_at(m, FACE_NORTH, cx, gz1, 0.06f, 0.1f, 0.2f, st.trim, st.door, 0);
    // the garden
    float inner = rank >= 1 ? walk : 0;
    formal_garden(m, gx0 + (open_side == FACE_WEST ? 0.02f : inner), gz0 + walk,
        gx1 - (open_side == FACE_EAST ? 0.02f : inner), gz1 - inner, rank, seed);
    // ---- a raised hall at the back of the garden: oecus with a pediment towards the garden
    float hall_h = h + 0.06f + 0.02f * rank;
    float hw = size >= 4 ? 0.34f : 0.26f;
    room_block(m, cx - hw, z0 + 0.02f, cx + hw, z0 + dr + 0.02f, hall_h, &st);
    pediment_roof(m, cx - hw, z0 + 0.02f, cx + hw, z0 + dr + 0.02f, hall_h, 0.14f + 0.02f * rank, 1, st.roof,
        st.trim);
    small_window(m, FACE_NORTH, cx, z0 + 0.02f, h, 0.07f, 0.09f, st.trim);
    if (rank >= 2) {
        // belvedere: a two-storey tower on a front corner with an open loggia
        int right = rnd(seed, 49) < 0.5f;
        float tx0 = right ? x1 - 0.56f : x0, tx1 = right ? x1 : x0 + 0.56f;
        float tz0 = az1 - 0.56f, tz1 = az1;
        float th = h + 0.27f + 0.03f * (rank - 2);
        room_block(m, tx0, tz0, tx1, tz1, th, &st);
        window_at(m, FACE_SOUTH, (tx0 + tx1) / 2, tz1, h + 0.04f, 0.07f, 0.11f, st.trim, st.shutter);
        window_at(m, right ? FACE_EAST : FACE_WEST, right ? tx1 : tx0, (tz0 + tz1) / 2, h + 0.04f, 0.07f, 0.11f, st.trim,
            st.shutter);
        window_at(m, FACE_NORTH, (tx0 + tx1) / 2, tz0, h + 0.04f, 0.07f, 0.11f, st.trim, st.shutter);
        window_at(m, right ? FACE_WEST : FACE_EAST, right ? tx0 : tx1, (tz0 + tz1) / 2, h + 0.04f, 0.07f, 0.11f, st.trim,
            st.shutter);
        shape_roof(m, tx0, tz0, tx1, tz1, th, 0.16f, SHAPE_ROOF_HIP, 0.05f, st.roof, st.wall);
    }
}

// ---------------------------------------------------------------------------------------------
// Palaces: a marble podium, a columned portico, wings around a grand peristyle with pools,
// statues and gardens, and a raised or domed hall for the top levels

/** Facade of a palace wing: pilasters with windows between them */
static void palace_facade(mesh *m, int f, float x, float z, float len, float y0, float h, int storeys,
    const villa_style *st)
{
    int n = (int) (len / 0.48f);
    if (n < 1) {
        n = 1;
    }
    float bw = len / n;
    const float dado_h = 0.11f;
    float fh = (h - y0) / storeys;
    const color_t dado = 0x9a4634;
    for (int i = 0; i < n; i++) {
        float s = -len / 2 + bw * (i + 0.5f);
        vec3 p = fp(f, x, z, s, 0, 0);
        for (int k = 0; k < storeys; k++) {
            float wy = y0 + fh * k + fh * 0.3f;
            if (k == 0 && wy < y0 + dado_h + 0.03f) {
                wy = y0 + dado_h + 0.03f;
            }
            window_at(m, f, p.x, p.z, wy, 0.075f, 0.13f, st->trim, k == storeys - 1 ? st->shutter : 0);
            // a little cornice over each window
            int old = mesh_set_detail(m, 1);
            fledge(m, f, p.x, p.z, -0.062f, 0.062f, wy + 0.143f, wy + 0.158f, 0.018f, st->trim);
            mesh_set_detail(m, old);
        }
    }
    int old = mesh_set_detail(m, 1);
    // painted base with darker panels and a moulding over it, as on the palace pictures
    fquad(m, f, x, z, -len / 2, len / 2, y0, y0 + dado_h, 0.003f, dado);
    for (int i = 0; i < n; i++) {
        float s = -len / 2 + bw * (i + 0.5f);
        fquad(m, f, x, z, s - bw / 2 + 0.045f, s + bw / 2 - 0.045f, y0 + 0.022f, y0 + dado_h - 0.022f, 0.005f,
            color_scale(dado, 0.78f));
    }
    fledge(m, f, x, z, -len / 2, len / 2, y0 + dado_h, y0 + dado_h + 0.014f, 0.01f, st->trim);
    // pilasters with a base and a capital
    for (int i = 0; i <= n; i++) {
        float s = -len / 2 + bw * i;
        fslab(m, f, x, z, s - 0.02f, s + 0.02f, y0, h - 0.05f, 0.014f, color_scale(st->trim, 0.94f), st->trim, 0);
        fslab(m, f, x, z, s - 0.027f, s + 0.027f, y0, y0 + 0.035f, 0.02f, color_scale(st->trim, 0.9f), st->trim, 0);
        fslab(m, f, x, z, s - 0.029f, s + 0.029f, h - 0.078f, h - 0.05f, 0.021f, color_scale(st->trim, 0.9f),
            st->trim, 0);
    }
    for (int k = 1; k < storeys; k++) {
        fledge(m, f, x, z, -len / 2, len / 2, y0 + fh * k - 0.012f, y0 + fh * k + 0.008f, 0.02f, st->trim);
    }
    mesh_set_detail(m, old);
}

/** Wing of rooms on the podium with a gabled roof */
static void palace_wing(mesh *m, float x0, float z0, float x1, float z1, float y0, float h, int axis, float rise,
    const villa_style *st)
{
    mesh_box(m, x0, y0, z0, x1, h, z1, st->wall, st->wall);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x0 - 0.016f, h - 0.05f, z0 - 0.016f, x1 + 0.016f, h - 0.02f, z1 + 0.016f, color_scale(st->trim, 0.95f),
        st->trim);
    mesh_set_detail(m, old);
    shape_roof(m, x0, z0, x1, z1, h, rise,
        axis == 2 ? SHAPE_ROOF_HIP : (axis ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X), 0.05f, st->roof, st->wall);
}

/** Domed rotunda: drum with pilasters and windows, a dome and a lantern */
static void rotunda(mesh *m, float cx, float cz, float r, float y0, float drum_h, color_t wall, color_t trim,
    color_t dome)
{
    const int seg = 12;
    mesh_cylinder(m, cx, cz, r, y0, y0 + drum_h, seg, wall, 0);
    float top = y0 + drum_h;
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < seg; i += 2) {
        float a = (float) (2 * M_PI * (i + 1) / seg);
        int f = 0;
        // nearest face direction for the window helper is not needed: windows as dark quads on the drum
        vec3 n = v3(cosf(a), 0, sinf(a));
        vec3 t = v3(-n.z, 0, n.x);
        vec3 c = v3(cx + n.x * (r * 0.97f + 0.004f), 0, cz + n.z * (r * 0.97f + 0.004f));
        float w = r * 0.14f, y = y0 + drum_h * 0.35f, hh = drum_h * 0.4f;
        mesh_quad_out(m, v3(c.x - t.x * w, y, c.z - t.z * w), v3(c.x + t.x * w, y, c.z + t.z * w),
            v3(c.x + t.x * w, y + hh, c.z + t.z * w), v3(c.x - t.x * w, y + hh, c.z - t.z * w), v3(cx, y, cz), OPENING);
        (void) f;
    }
    mesh_set_detail(m, old);
    // cornice ring and the dome
    mesh_cylinder(m, cx, cz, r * 1.06f, top - 0.03f, top, seg, color_scale(trim, 0.95f), trim);
    mesh_dome(m, cx, cz, r * 1.0f, top, r * 0.9f, seg, dome);
    float lr[] = { r * 0.18f, r * 0.18f, r * 0.22f, r * 0.05f };
    float lh[] = { 0, r * 0.16f, r * 0.18f, r * 0.34f };
    shape_lathe(m, cx, top + r * 0.86f, cz, lr, lh, 4, 6, trim, 0);
}

static void palace(mesh *m, int size, int level, unsigned int seed)
{
    const float INSET_V = 0.13f; // room around the walls, so neighbouring palaces stay apart
    int rank = level - HOUSE_SMALL_PALACE;
    if (size < 3) {
        villa(m, size, HOUSE_GRAND_VILLA, seed);
        return;
    }
    villa_style st;
    villa_style_for(&st, 3, seed);
    st.wall = color_vary(rank >= 2 ? 0xf0ebe0 : 0xeae2d0, seed, 0.02f);
    st.trim = color_vary(MARBLE, seed + 1, 0.015f);
    st.column = MARBLE;
    float x0 = INSET_V, z0 = INSET_V, x1 = size - INSET_V, z1 = size - INSET_V;
    margin_props(m, x0 - 0.01f, z0 - 0.01f, x1 + 0.01f, z1, INSET_V - 0.01f, FACE_SOUTH, seed + 77);
    float L = x1 - x0;
    float cx = size / 2.0f;
    const float P = 0.08f;                     // podium
    float dr = size >= 5 ? 0.66f : 0.5f;       // depth of the wings
    float front_gap = size >= 5 ? 0.3f : 0.26f; // room for the portico and the steps
    float fz = z1 - front_gap;                 // front wall
    float h = P + 0.44f;
    float walk = 0.2f;
    float cr = 0.03f;
    // podium with steps at the front
    mesh_box(m, x0, 0, z0, x1, P, z1, color_scale(MARBLE_SHADE, 0.9f), MARBLE_SHADE);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x0 - 0.01f, P - 0.02f, z0 - 0.01f, x1 + 0.01f, P, z1 + 0.01f, MARBLE, MARBLE);
    mesh_set_detail(m, old);
    // ---- the wings around the court
    float front_h = rank >= 1 ? P + 0.7f : h + 0.04f;
    int front_storeys = rank >= 1 ? 2 : 1;
    palace_wing(m, x0, fz - dr, x1, fz, P, front_h, 0, 0.17f, &st);
    palace_wing(m, x0, z0, x1, z0 + dr, P, h, rnd(seed, 62) < 0.5f ? 2 : 0, 0.16f, &st);
    palace_wing(m, x0, z0 + dr, x0 + dr, fz - dr, P, h - 0.04f, 1, 0.15f, &st);
    palace_wing(m, x1 - dr, z0 + dr, x1, fz - dr, P, h - 0.04f, 1, 0.15f, &st);
    // facades
    float pw = size >= 5 ? 0.62f : 0.46f;      // half width of the portico
    float side = (L / 2 - pw - 0.04f);
    palace_facade(m, FACE_SOUTH, cx - pw - 0.04f - side / 2, fz, side, P, front_h, front_storeys, &st);
    palace_facade(m, FACE_SOUTH, cx + pw + 0.04f + side / 2, fz, side, P, front_h, front_storeys, &st);
    palace_facade(m, FACE_NORTH, cx, z0, L, P, h, 1, &st);
    palace_facade(m, FACE_WEST, x0, (z0 + fz) / 2, fz - z0, P, h - 0.04f, 1, &st);
    palace_facade(m, FACE_EAST, x1, (z0 + fz) / 2, fz - z0, P, h - 0.04f, 1, &st);
    // ---- portico with a pediment and the steps
    int cols = size >= 5 ? 6 : 4;
    float zc = z1 - 0.08f;
    column_row(m, cx - pw + 0.05f, zc, cx + pw - 0.05f, zc, cols, P, front_h - 0.1f, 0.036f, st.column);
    mesh_box(m, cx - pw, front_h - 0.1f, fz, cx + pw, front_h - 0.06f, zc + 0.05f, color_scale(st.trim, 0.92f),
        st.trim);
    float ptop = pediment_roof(m, cx - pw, fz, cx + pw, zc + 0.05f, front_h - 0.06f, 0.2f, 1, st.roof, st.trim);
    shape_stairs(m, cx - pw + 0.02f, zc + 0.04f, cx + pw - 0.02f, z1 + 0.0f, 0, P, FACE_SOUTH, 3, MARBLE);
    shape_door(m, cx, fz, P, 0.14f, 0.28f, FACE_SOUTH, 1, st.trim, color_vary(BRONZE, seed, 0.05f));
    window_at(m, FACE_SOUTH, cx - pw * 0.55f, fz, P + 0.12f, 0.08f, 0.15f, st.trim, 0);
    window_at(m, FACE_SOUTH, cx + pw * 0.55f, fz, P + 0.12f, 0.08f, 0.15f, st.trim, 0);
    if (rank >= 3) {
        // gilded statues on the pediment
        old = mesh_set_detail(m, 1);
        statue(m, cx, zc + 0.02f, ptop - 0.03f, 0.18f, GOLD, st.trim);
        statue(m, cx - pw + 0.04f, zc + 0.02f, front_h + 0.0f, 0.15f, GOLD, st.trim);
        statue(m, cx + pw - 0.04f, zc + 0.02f, front_h + 0.0f, 0.15f, GOLD, st.trim);
        mesh_set_detail(m, old);
    }
    // ---- the court: colonnades all round, gardens and a long pool
    float gx0 = x0 + dr, gx1 = x1 - dr, gz0 = z0 + dr, gz1 = fz - dr;
    float dome_r = size >= 5 ? 0.56f : 0.48f;
    float dome_z = z0 + dome_r + 0.04f;
    float garden_z0 = rank >= 2 ? dome_z + dome_r + 0.24f : gz0 + walk;
    float gw = gx1 - gx0, gd = gz1 - gz0;
    float sp = size >= 5 ? 0.56f : 0.46f;
    int nx = (int) (gw / sp) + 1, nz = (int) (gd / sp) + 1;
    float walk_top = h - 0.09f;
    color_t dado = rnd(seed, 51) < 0.6f ? 0x8e3a2c : 0x2f4f6a;
    colonnade_walk(m, FACE_SOUTH, (gx0 + gx1) / 2, gz0, -gw / 2, gw / 2, walk, walk_top, nx, cr, &st, P, dado);
    colonnade_walk(m, FACE_NORTH, (gx0 + gx1) / 2, gz1, -gw / 2, gw / 2, walk, walk_top, nx, cr, &st, P, dado);
    colonnade_walk(m, FACE_EAST, gx0, (gz0 + gz1) / 2, -(gd / 2 - walk), gd / 2 - walk, walk, walk_top - 0.04f,
        nz - 1, cr, &st, P, dado);
    colonnade_walk(m, FACE_WEST, gx1, (gz0 + gz1) / 2, -(gd / 2 - walk), gd / 2 - walk, walk, walk_top - 0.04f,
        nz - 1, cr, &st, P, dado);
    // doors from the walks, windows of the upper storey above the court
    for (int i = -1; i <= 1; i += 2) {
        door_at(m, FACE_SOUTH, cx + i * gw * 0.3f, gz0, P, 0.1f, 0.22f, st.trim, st.door, 0);
        door_at(m, FACE_EAST, gx0, (gz0 + gz1) / 2 + i * gd * 0.25f, P, 0.1f, 0.22f, st.trim, st.door, 0);
        door_at(m, FACE_WEST, gx1, (gz0 + gz1) / 2 + i * gd * 0.25f, P, 0.1f, 0.22f, st.trim, st.door, 0);
    }
    door_at(m, FACE_NORTH, cx, gz1, P, 0.12f, 0.24f, st.trim, st.door, 0);
    if (front_storeys > 1) {
        palace_facade(m, FACE_NORTH, cx, gz1, gw + 0.2f, h, front_h, 1, &st);
    }
    // lift the garden onto the podium
    int start = m->count;
    formal_garden(m, gx0 + walk, garden_z0, gx1 - walk, gz1 - walk, 3, seed);
    for (int i = start; i < m->count; i++) {
        m->v[i].y += P;
    }
    if (rank >= 1) {
        old = mesh_set_detail(m, 1);
        statue(m, gx0 + walk + 0.12f, gz1 - walk - 0.12f, P, 0.22f, MARBLE, MARBLE_SHADE);
        statue(m, gx1 - walk - 0.12f, gz1 - walk - 0.12f, P, 0.22f, MARBLE, MARBLE_SHADE);
        mesh_set_detail(m, old);
    }
    // ---- the great hall at the back of the court
    if (rank >= 2) {
        // domed rotunda rising from the back wing into the court
        float r = dome_r;
        float rz = dome_z;
        float drum = 0.5f + 0.06f * (rank - 2);
        rotunda(m, cx, rz, r, P, drum, st.wall, st.trim, rank >= 3 ? GOLD : color_vary(0x8a9a9a, seed, 0.04f));
        // a pedimented porch towards the court
        float pz1 = rz + r + 0.2f;
        column_row(m, cx - r * 0.6f, pz1 - 0.05f, cx + r * 0.6f, pz1 - 0.05f, 4, P, h, cr, st.column);
        mesh_box(m, cx - r * 0.7f, P, rz + r * 0.5f, cx + r * 0.7f, P + 0.012f, pz1, MARBLE, MARBLE);
        pediment_roof(m, cx - r * 0.7f, rz + r * 0.5f, cx + r * 0.7f, pz1, h, 0.14f, 1, st.roof, st.trim);
    } else {
        // a tall basilica hall with a pediment facing the court
        float hw = size >= 5 ? 0.5f : 0.42f;
        float hh = P + 0.56f + 0.06f * rank;
        mesh_box(m, cx - hw, P, z0 + 0.02f, cx + hw, hh, z0 + dr + 0.16f, st.wall, st.wall);
        palace_facade(m, FACE_SOUTH, cx, z0 + dr + 0.16f, hw * 2, P, hh, 1, &st);
        pediment_roof(m, cx - hw, z0 + 0.02f, cx + hw, z0 + dr + 0.16f, hh, 0.2f, 1, st.roof, st.trim);
    }
    if (rank >= 3) {
        // corner pavilions
        float ps = size >= 5 ? 0.62f : 0.54f;
        for (int i = 0; i < 2; i++) {
            float px0 = i ? x1 - ps : x0, px1 = px0 + ps;
            float pz0 = fz - ps, pz1 = fz;
            float ph = front_h + 0.12f;
            mesh_box(m, px0, P, pz0, px1, ph, pz1, st.wall, st.wall);
            palace_facade(m, FACE_SOUTH, (px0 + px1) / 2, pz1, ps, P, ph, 2, &st);
            palace_facade(m, i ? FACE_EAST : FACE_WEST, i ? px1 : px0, (pz0 + pz1) / 2, ps, P, ph, 2, &st);
            old = mesh_set_detail(m, 1);
            mesh_box(m, px0 - 0.02f, ph - 0.05f, pz0 - 0.02f, px1 + 0.02f, ph - 0.02f, pz1 + 0.02f, st.trim, st.trim);
            mesh_set_detail(m, old);
            shape_roof(m, px0, pz0, px1, pz1, ph, 0.2f, SHAPE_ROOF_HIP, 0.05f, st.roof, st.wall);
        }
    }
}

// ---------------------------------------------------------------------------------------------

static void house(mesh *m, const building *b)
{
    int size = b->size > 0 ? b->size : 1;
    int level = b->subtype.house_level;
    unsigned int seed = hash((unsigned int) b->id * 7919u + 17u);
    if (b->house_population <= 0 && level == 0) {
        vacant_lot(m, size, seed);
        return;
    }
    if (level >= HOUSE_SMALL_PALACE) {
        palace(m, size, level, seed);
    } else if (level >= HOUSE_SMALL_VILLA) {
        villa(m, size, level, seed);
    } else if (level >= HOUSE_SMALL_INSULA) {
        insula(m, size, level, seed);
    } else {
        low_house(m, size, level, seed);
    }
}

int models_houses(mesh *out, const building *b)
{
    if (b->type >= BUILDING_HOUSE_SMALL_TENT && b->type <= BUILDING_HOUSE_LUXURY_PALACE) {
        house(out, b);
        return MODEL_ROTATABLE;
    }
    return -1;
}
