// Forts, towers, gatehouses, barracks and the military academy

#include "models_internal.h"

#include "figure/type.h"

// ---------------------------------------------------------------------------------------------
// Toolkit: cheap building parts (file-local)

#define OPENING 0x221c17
#define PI_F 3.14159265f
#define TOP_FACE 16

/** Box with only the faces in `faces` (FACES_* bits, TOP_FACE for the top) */
static void box_faces(mesh *m, float x0, float y0, float z0, float x1, float y1, float z1, color_t side, color_t top,
    int faces)
{
    vec3 in = v3((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2);
    if (faces & TOP_FACE) {
        mesh_flat(m, x0, z0, x1, z1, y1, top);
    }
    if (faces & FACES_NORTH) {
        mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y1, z0), v3(x0, y1, z0), in, side);
    }
    if (faces & FACES_SOUTH) {
        mesh_quad_out(m, v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1), in, side);
    }
    if (faces & FACES_WEST) {
        mesh_quad_out(m, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), in, side);
    }
    if (faces & FACES_EAST) {
        mesh_quad_out(m, v3(x1, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x1, y1, z0), in, side);
    }
}

static vec3 face_n(int face)
{
    static const float NX[4] = { 0, 1, 0, -1 };
    static const float NZ[4] = { -1, 0, 1, 0 };
    return v3(NX[face & 3], 0, NZ[face & 3]);
}

/** Point on a wall: s along the wall, y up, d out of the wall */
static vec3 wpt(float x, float z, int face, float s, float y, float d)
{
    vec3 n = face_n(face);
    return v3(x - n.z * s + n.x * d, y, z + n.x * s + n.z * d);
}

/** Box standing out of a wall, without the face against the wall */
static void wbox(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, float d0, float d1,
    color_t side, color_t top)
{
    vec3 a = wpt(x, z, face, s0, y0, d0), b = wpt(x, z, face, s1, y0, d1);
    int faces = (FACES_ALL & ~(1 << ((face + 2) & 3))) | TOP_FACE;
    box_faces(m, fminf(a.x, b.x), y0, fminf(a.z, b.z), fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z), side, top, faces);
}

static void wquad(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, float d, color_t c)
{
    vec3 inside = wpt(x, z, face, (s0 + s1) / 2, (y0 + y1) / 2, d - 1);
    mesh_quad_out(m, wpt(x, z, face, s0, y0, d), wpt(x, z, face, s1, y0, d), wpt(x, z, face, s1, y1, d),
        wpt(x, z, face, s0, y1, d), inside, c);
}

/** Upper half disc on a wall */
static void whalf_disc(mesh *m, float x, float z, int face, float s, float y, float r, float d, int segments,
    color_t c)
{
    vec3 inside = wpt(x, z, face, s, y, d - 1);
    vec3 centre = wpt(x, z, face, s, y, d);
    for (int i = 0; i < segments; i++) {
        float a0 = PI_F * i / segments, a1 = PI_F * (i + 1) / segments;
        mesh_tri_out(m, centre, wpt(x, z, face, s + r * cosf(a0), y + r * sinf(a0), d),
            wpt(x, z, face, s + r * cosf(a1), y + r * sinf(a1), d), inside, c);
    }
}

/** Window: dark opening (x, z on the wall surface, y its bottom), sill, lintel and shutters as detail */
static void win(mesh *m, float x, float z, float y, float w, float h, int face, int arched, color_t frame,
    color_t shutter)
{
    float hw = w / 2;
    float rect_top = arched ? y + h - hw : y + h;
    wquad(m, x, z, face, -hw, hw, y, rect_top, 0.003f, OPENING);
    if (arched) {
        whalf_disc(m, x, z, face, 0, rect_top, hw, 0.003f, 4, OPENING);
    }
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(frame, 0.86f);
    wbox(m, x, z, face, -hw - 0.012f, hw + 0.012f, y - 0.014f, y, 0, 0.018f, shade, frame);
    if (arched) {
        wbox(m, x, z, face, -0.01f, 0.01f, y + h - 0.006f, y + h + 0.014f, 0, 0.01f, shade, frame);
    } else {
        wbox(m, x, z, face, -hw - 0.01f, hw + 0.01f, y + h, y + h + 0.016f, 0, 0.012f, shade, frame);
    }
    if (shutter) {
        color_t dark = color_scale(shutter, 0.8f);
        wbox(m, x, z, face, -hw - 0.004f - hw * 0.85f, -hw - 0.004f, y, rect_top, 0, 0.006f, dark, shutter);
        wbox(m, x, z, face, hw + 0.004f, hw + 0.004f + hw * 0.85f, y, rect_top, 0, 0.006f, dark, shutter);
    }
    mesh_set_detail(m, old);
}

/** Door with a frame and a step */
static void door(mesh *m, float x, float z, float y, float w, float h, int face, int arched, color_t frame,
    color_t leaf)
{
    float hw = w / 2;
    float rect_top = arched ? y + h - hw : y + h;
    wquad(m, x, z, face, -hw, hw, y, rect_top, 0.003f, leaf);
    if (arched) {
        whalf_disc(m, x, z, face, 0, rect_top, hw, 0.003f, 4, leaf);
    }
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(frame, 0.86f);
    wbox(m, x, z, face, -hw - 0.016f, -hw, y, rect_top, 0, 0.012f, shade, frame);
    wbox(m, x, z, face, hw, hw + 0.016f, y, rect_top, 0, 0.012f, shade, frame);
    if (!arched) {
        wbox(m, x, z, face, -hw - 0.02f, hw + 0.02f, y + h, y + h + 0.018f, 0, 0.016f, shade, frame);
    }
    wbox(m, x, z, face, -hw - 0.02f, hw + 0.02f, y, y + 0.014f, 0, 0.04f, shade, frame);
    mesh_set_detail(m, old);
}

/** Column with a flared base, tapering shaft, echinus and abacus */
static void col(mesh *m, float x, float z, float y0, float y1, float r, color_t c)
{
    float h = y1 - y0;
    float pr[] = { r * 1.3f, r * 1.02f, r * 0.86f, r * 1.22f };
    float ph[] = { 0, h * 0.06f, h * 0.88f, h * 0.94f };
    shape_lathe(m, x, y0, z, pr, ph, 4, 6, c, 0);
    mesh_box_c(m, x, z, r * 1.35f, r * 1.35f, y0 + h * 0.94f, y1, color_scale(c, 0.92f), c);
}

/** Plastered walls with a stone plinth (no top: a roof covers it) and a cornice band as detail */
static void walls(mesh *m, float x0, float z0, float x1, float z1, float y0, float h, color_t wall, color_t plinth)
{
    box_faces(m, x0, y0, z0, x1, y0 + h, z1, wall, wall, FACES_ALL);
    box_faces(m, x0 - 0.008f, y0, z0 - 0.008f, x1 + 0.008f, y0 + 0.05f, z1 + 0.008f, plinth, plinth, FACES_ALL);
    int old = mesh_set_detail(m, 1);
    box_faces(m, x0 - 0.01f, y0 + h - 0.03f, z0 - 0.01f, x1 + 0.01f, y0 + h - 0.008f, z1 + 0.01f,
        color_scale(wall, 0.9f), wall, FACES_ALL);
    mesh_set_detail(m, old);
}

/** Square-section beam from a to b */
static void beam(mesh *m, vec3 a, vec3 b, float w, color_t c)
{
    vec3 d = v3_normalize(v3_sub(b, a));
    vec3 up = fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
    vec3 u = v3_scale(v3_normalize(v3_cross(d, up)), w);
    vec3 v = v3_scale(v3_normalize(v3_cross(u, d)), w);
    vec3 mid = v3_scale(v3_add(a, b), 0.5f);
    vec3 pa[4] = { v3_add(a, v3_add(u, v)), v3_add(a, v3_sub(u, v)), v3_sub(a, v3_add(u, v)), v3_sub(a, v3_sub(u, v)) };
    vec3 pb[4] = { v3_add(b, v3_add(u, v)), v3_add(b, v3_sub(u, v)), v3_sub(b, v3_add(u, v)), v3_sub(b, v3_sub(u, v)) };
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        mesh_quad_out(m, pa[i], pa[j], pb[j], pb[i], mid, c);
    }
    mesh_quad_out(m, pb[0], pb[1], pb[2], pb[3], mid, c);
}

/** Horizontal cylinder along x (axis 0) or z (axis 1) from a0 to a1, centre height cy, centre cw across */
static void hcyl(mesh *m, int axis, float a0, float a1, float cy, float cw, float r, int segments, color_t side,
    color_t cap)
{
#define HP(a, y, w) (axis ? v3((w), (y), (a)) : v3((a), (y), (w)))
    for (int i = 0; i < segments; i++) {
        float t0 = 2 * PI_F * i / segments, t1 = 2 * PI_F * (i + 1) / segments;
        float y0 = cosf(t0) * r, w0 = sinf(t0) * r, y1 = cosf(t1) * r, w1 = sinf(t1) * r;
        vec3 n0 = HP(0, cosf(t0), sinf(t0)), n1 = HP(0, cosf(t1), sinf(t1));
        mesh_quad_smooth(m, HP(a0, cy + y0, cw + w0), HP(a1, cy + y0, cw + w0), HP(a1, cy + y1, cw + w1),
            HP(a0, cy + y1, cw + w1), n0, n0, n1, n1, side);
        if (cap) {
            mesh_tri_out(m, HP(a0, cy, cw), HP(a0, cy + y0, cw + w0), HP(a0, cy + y1, cw + w1), HP(a0 + 1, cy, cw), cap);
            mesh_tri_out(m, HP(a1, cy, cw), HP(a1, cy + y0, cw + w0), HP(a1, cy + y1, cw + w1), HP(a1 - 1, cy, cw), cap);
        }
    }
#undef HP
}

// ---------------------------------------------------------------------------------------------
// Military parts

#define LEGION_RED 0xa82e2a
#define JAVELIN_BLUE 0x3e5a9a
#define MOUNTED_GREEN 0x4a7a3a

enum {
    FORT_LEGION,
    FORT_JAVELIN,
    FORT_MOUNTED
};

/** Row of merlons centred on the line (x0, z0)-(x1, z1), along x or z */
static void merlons(mesh *m, float x0, float z0, float x1, float z1, float y, float h, float w, float t, color_t c)
{
    int along_x = fabsf(x1 - x0) >= fabsf(z1 - z0);
    float len = along_x ? fabsf(x1 - x0) : fabsf(z1 - z0);
    int n = (int) (len / (w * 2.1f));
    if (n < 1) {
        n = 1;
    }
    color_t side = color_scale(c, 0.92f);
    for (int i = 0; i < n; i++) {
        float t0 = (i + 0.5f) / n;
        float cx = x0 + (x1 - x0) * t0, cz = z0 + (z1 - z0) * t0;
        float hx = along_x ? w / 2 : t / 2, hz = along_x ? t / 2 : w / 2;
        box_faces(m, cx - hx, y, cz - hz, cx + hx, y + h, cz + hz, side, c, FACES_ALL | TOP_FACE);
    }
}

/**
 * Arched passage through a wall: the opening spans a0..a1 along x (axis 0) or z (axis 1), the
 * faces of the wall are at w0 and w1 across it
 */
static void arch_bridge(mesh *m, float a0, float a1, float w0, float w1, float y_spring, float y_top, int axis,
    color_t c)
{
#define AB(s, y, w) (axis ? v3((w), (y), (s)) : v3((s), (y), (w)))
    float cs = (a0 + a1) / 2, r = (a1 - a0) / 2, wm = (w0 + w1) / 2;
    color_t inner = color_scale(c, 0.75f);
    const int segments = 6;
    for (int i = 0; i < segments; i++) {
        float t0 = PI_F * i / segments, t1 = PI_F * (i + 1) / segments;
        float sa = cs + r * cosf(t0), sb = cs + r * cosf(t1);
        float ya = y_spring + r * sinf(t0), yb = y_spring + r * sinf(t1);
        for (int side = 0; side < 2; side++) {
            float w = side ? w1 : w0;
            mesh_quad_out(m, AB(sa, ya, w), AB(sb, yb, w), AB(sb, y_top, w), AB(sa, y_top, w),
                AB(cs, ya, side ? w - 1 : w + 1), c);
        }
        float tm = (t0 + t1) / 2;
        mesh_quad_out(m, AB(sa, ya, w0), AB(sb, yb, w0), AB(sb, yb, w1), AB(sa, ya, w1),
            AB(cs + (r + 1) * cosf(tm), y_spring + (r + 1) * sinf(tm), wm), inner);
    }
    vec3 p0 = AB(a0, y_top, w0), p1 = AB(a1, y_top, w1);
    mesh_flat(m, fminf(p0.x, p1.x), fminf(p0.z, p1.z), fmaxf(p0.x, p1.x), fmaxf(p0.z, p1.z), y_top, c);
    int old = mesh_set_detail(m, 1);
    // keystones on both faces
    for (int side = 0; side < 2; side++) {
        float w = side ? w1 : w0;
        int face = axis ? (side ? FACE_EAST : FACE_WEST) : (side ? FACE_SOUTH : FACE_NORTH);
        vec3 k = AB(cs, 0, w);
        wbox(m, k.x, k.z, face, -0.025f, 0.025f, y_spring + r - 0.01f, y_spring + r + 0.05f, 0, 0.012f,
            color_scale(c, 1.08f), color_scale(c, 1.12f));
    }
    mesh_set_detail(m, old);
#undef AB
}

/** Legion standard: aquila, signum with discs and a hand, or draco */
static void standard(mesh *m, float x, float z, float h, int kind, color_t cloth)
{
    beam(m, v3(x, 0, z), v3(x, h, z), 0.008f, WOOD_DARK);
    // vexillum on a crossbar
    float vy = h - 0.12f;
    beam(m, v3(x - 0.07f, vy, z), v3(x + 0.07f, vy, z), 0.006f, GOLD);
    mesh_box(m, x - 0.06f, vy - 0.2f, z - 0.004f, x + 0.06f, vy - 0.006f, z + 0.004f, color_scale(cloth, 0.85f), cloth);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x - 0.062f, vy - 0.215f, z - 0.005f, x + 0.062f, vy - 0.2f, z + 0.005f, GOLD, GOLD);
    mesh_box(m, x - 0.02f, vy - 0.13f, z - 0.006f, x + 0.02f, vy - 0.07f, z + 0.006f, GOLD, GOLD);
    mesh_set_detail(m, old);
    if (kind == FORT_LEGION) {
        // golden eagle with raised wings on a wreath
        mesh_blob(m, x, h + 0.03f, z, 0.022f, 0.028f, 0.018f, GOLD);
        beam(m, v3(x, h + 0.04f, z), v3(x - 0.06f, h + 0.1f, z), 0.008f, GOLD);
        beam(m, v3(x, h + 0.04f, z), v3(x + 0.06f, h + 0.1f, z), 0.008f, GOLD);
        old = mesh_set_detail(m, 1);
        beam(m, v3(x, h + 0.05f, z), v3(x, h + 0.075f, z + 0.03f), 0.008f, GOLD);
        hcyl(m, 1, z - 0.006f, z + 0.006f, h, x, 0.025f, 6, GOLD, 0);
        mesh_set_detail(m, old);
    } else if (kind == FORT_JAVELIN) {
        // signum: silver discs and an open hand
        for (int i = 0; i < 4; i++) {
            hcyl(m, 1, z - 0.005f, z + 0.005f, h - 0.26f - 0.065f * i, x, 0.026f, 6, 0xd0d0d4, 0xe0e0e4);
        }
        mesh_box(m, x - 0.018f, h, z - 0.006f, x + 0.018f, h + 0.05f, z + 0.006f, 0xd0d0d4, 0xe0e0e4);
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 3; i++) {
            mesh_box(m, x - 0.016f + 0.012f * i, h + 0.05f, z - 0.004f, x - 0.008f + 0.012f * i, h + 0.075f,
                z + 0.004f, 0xd0d0d4, 0xe0e0e4);
        }
        mesh_set_detail(m, old);
    } else {
        // draco: dragon head with a cloth tail in the wind
        mesh_blob(m, x + 0.02f, h + 0.03f, z, 0.035f, 0.022f, 0.02f, 0xd0d0d4);
        mesh_cone(m, x + 0.05f, z, 0.012f, h + 0.02f, h + 0.05f, 4, 0xb03a2e);
        float tx = x + 0.04f;
        for (int i = 0; i < 3; i++) {
            float w = 0.024f - 0.006f * i;
            color_t c = i & 1 ? 0xb03a2e : MOUNTED_GREEN;
            beam(m, v3(tx + 0.06f * i, h + 0.025f - 0.02f * i, z), v3(tx + 0.06f * (i + 1), h + 0.01f - 0.025f * i, z),
                w, c);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Forts

static int fort_kind(const building *b)
{
    int figure = b->type == BUILDING_FORT ? b->subtype.fort_figure_type : 0;
    if (b->type == BUILDING_FORT_JAVELIN || figure == FIGURE_FORT_JAVELIN) {
        return FORT_JAVELIN;
    }
    if (b->type == BUILDING_FORT_MOUNTED || figure == FIGURE_FORT_MOUNTED) {
        return FORT_MOUNTED;
    }
    return FORT_LEGION;
}

/**
 * Fort as the game draws it (the same picture for every kind of soldier): a tall keep of rough
 * light stone with merlons, gateways in its south and east walls, and two galleries under red
 * tiled roofs on posts along the walk inside the north and the south walls, stairs up to them.
 */
static void fort_main(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    int kind = fort_kind(b);
    color_t stone = color_vary(0xd4c8a4, seed, 0.03f);
    color_t course = color_scale(stone, 0.82f);
    color_t roof = color_vary(0xa83a28, seed + 2, 0.05f);
    color_t timber = color_vary(0x5a3a22, seed + 3, 0.05f);
    color_t cloth = kind == FORT_JAVELIN ? JAVELIN_BLUE : (kind == FORT_MOUNTED ? MOUNTED_GREEN : LEGION_RED);
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.006f, color_vary(0x6e8a3a, seed + 4, 0.04f));
    const float a = 0.2f, b1 = 2.8f, t = 0.3f, h = 1.0f;
    // the four walls, the yard inside dark
    box_faces(m, a, 0, a, b1, h, a + t, stone, stone, FACES_ALL | TOP_FACE);
    box_faces(m, a, 0, b1 - t, b1, h, b1, stone, stone, FACES_ALL | TOP_FACE);
    box_faces(m, a, 0, a + t, a + t, h, b1 - t, stone, stone, FACES_ALL | TOP_FACE);
    box_faces(m, b1 - t, 0, a + t, b1, h, b1 - t, stone, stone, FACES_ALL | TOP_FACE);
    mesh_flat(m, a + t, a + t, b1 - t, b1 - t, 0.62f, color_vary(0x6a6052, seed + 5, 0.04f));
    int old = mesh_set_detail(m, 1);
    for (int k = 1; k < 6; k++) {
        float y = h * k / 6;
        box_faces(m, a - 0.004f, y - 0.01f, b1 - 0.004f, b1 + 0.004f, y, b1 + 0.004f, course, course, FACES_SOUTH);
        box_faces(m, b1 - 0.004f, y - 0.01f, a - 0.004f, b1 + 0.004f, y, b1 + 0.004f, course, course, FACES_EAST);
    }
    mesh_set_detail(m, old);
    merlons(m, a + 0.03f, b1 - 0.03f, b1 - 0.03f, b1 - 0.03f, h, 0.1f, 0.12f, 0.06f, stone);
    merlons(m, b1 - 0.03f, a + 0.03f, b1 - 0.03f, b1 - 0.03f, h, 0.1f, 0.12f, 0.06f, stone);
    merlons(m, a + 0.03f, a + 0.03f, a + 0.03f, b1 - 0.03f, h, 0.1f, 0.12f, 0.06f, stone);
    merlons(m, a + 0.03f, a + 0.03f, b1 - 0.03f, a + 0.03f, h, 0.1f, 0.12f, 0.06f, stone);
    // the gateways
    door(m, 0.75f, b1, 0, 0.3f, 0.5f, FACE_SOUTH, 1, course, OPENING);
    door(m, b1, 1.85f, 0, 0.3f, 0.5f, FACE_EAST, 1, course, OPENING);
    // the two galleries: posts on the inner edge of the walk, a roof sloping out over the wall
    for (int g = 0; g < 2; g++) {
        float x0 = g ? 0.95f : 0.15f, x1 = g ? 2.85f : 2.05f;
        float zo = g ? 0.12f : 2.88f, zi = g ? a + t + 0.12f : b1 - t - 0.12f;
        int n = 5;
        for (int i = 0; i <= n; i++) {
            float x = x0 + 0.08f + (x1 - x0 - 0.16f) * i / n;
            beam(m, v3(x, h, zi), v3(x, h + 0.42f, zi), 0.022f, timber);
        }
        beam(m, v3(x0, h + 0.42f, zi), v3(x1, h + 0.42f, zi), 0.02f, timber);
        float zr = (zo + zi) / 2;
        vec3 r0 = v3(x0, h + 0.38f, zo), r1 = v3(x1, h + 0.38f, zo), r2 = v3(x1, h + 0.62f, zr), r3 = v3(x0, h + 0.62f, zr);
        vec3 r4 = v3(x1, h + 0.38f, zi + (zi - zr) * 0.4f), r5 = v3(x0, h + 0.38f, zi + (zi - zr) * 0.4f);
        mesh_quad_out(m, r0, r1, r2, r3, v3(1.5f, 0, zr), roof);
        mesh_quad_out(m, r3, r2, r4, r5, v3(1.5f, 0, zr), roof);
        mesh_tri_out(m, r0, r3, r5, v3(x1 + 1, h, zr), color_scale(roof, 0.8f));
        mesh_tri_out(m, r1, r2, r4, v3(x0 - 1, h, zr), color_scale(roof, 0.8f));
    }
    // stairs up to the walk, the standard in the yard
    shape_stairs(m, 1.25f, a + t, 1.55f, 1.0f, 0.62f, h, FACE_SOUTH, 4, course);
    standard(m, 1.9f, 1.5f, 0.62f + 0.6f, kind, cloth);
}

/** Parade ground of a fort as the game draws it: worn earth in the grass, a dashed white border */
static void fort_ground(mesh *m, const building *b)
{
    int size = b->size > 0 ? b->size : 4;
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    float s = (float) size;
    mesh_flat(m, INSET, INSET, s - INSET, s - INSET, 0.006f, color_vary(0x6e8a3a, seed, 0.04f));
    mesh_flat(m, 0.35f, 0.3f, s - 0.3f, s - 0.4f, 0.01f, color_vary(0xb8a078, seed + 1, 0.04f));
    mesh_flat(m, 0.9f, 0.8f, s - 0.8f, s - 1.0f, 0.014f, color_vary(0xd0b8a0, seed + 2, 0.04f));
    int n = size * 5;
    for (int i = 0; i < n; i += 2) {
        float u0 = INSET + (s - 2 * INSET) * i / n, u1 = INSET + (s - 2 * INSET) * (i + 1) / n;
        mesh_flat(m, u0, INSET, u1, INSET + 0.04f, 0.018f, 0xf0ece0);
        mesh_flat(m, u0, s - INSET - 0.04f, u1, s - INSET, 0.018f, 0xf0ece0);
        mesh_flat(m, INSET, u0, INSET + 0.04f, u1, 0.018f, 0xf0ece0);
        mesh_flat(m, s - INSET - 0.04f, u0, s - INSET, u1, 0.018f, 0xf0ece0);
    }
}

// ---------------------------------------------------------------------------------------------
// Gatehouse and tower

/** The plank deck and merlons on top of a tower or gatehouse block x0..x1, z0..z1 at height h */
static void tower_top(mesh *m, float x0, float z0, float x1, float z1, float h, color_t stone, unsigned int seed)
{
    color_t cap = color_vary(0xe8e0cc, seed, 0.03f);
    color_t plank = color_vary(0x9a7a4a, seed + 1, 0.05f);
    shape_low_wall(m, x0, z0, x1, z1, h, 0.1f, 0.14f, stone);
    mesh_flat(m, x0 + 0.12f, z0 + 0.12f, x1 - 0.12f, z1 - 0.12f, h + 0.02f, plank);
    int old = mesh_set_detail(m, 1);
    for (int i = 1; i < 10; i++) {
        float x = x0 + 0.12f + (x1 - x0 - 0.24f) * i / 10;
        mesh_flat(m, x - 0.008f, z0 + 0.12f, x + 0.008f, z1 - 0.12f, h + 0.022f, color_scale(plank, 0.7f));
    }
    mesh_set_detail(m, old);
    merlons(m, x0 + 0.07f, z0 + 0.07f, x0 + 0.07f, z1 - 0.07f, h + 0.1f, 0.12f, 0.14f, 0.12f, stone);
    merlons(m, x1 - 0.07f, z0 + 0.07f, x1 - 0.07f, z1 - 0.07f, h + 0.1f, 0.12f, 0.14f, 0.12f, stone);
    merlons(m, x0 + 0.2f, z0 + 0.07f, x1 - 0.2f, z0 + 0.07f, h + 0.1f, 0.12f, 0.14f, 0.12f, stone);
    merlons(m, x0 + 0.2f, z1 - 0.07f, x1 - 0.2f, z1 - 0.07f, h + 0.1f, 0.12f, 0.14f, 0.12f, stone);
    old = mesh_set_detail(m, 1);
    merlons(m, x0 + 0.07f, z0 + 0.07f, x0 + 0.07f, z1 - 0.07f, h + 0.22f, 0.025f, 0.14f, 0.13f, cap);
    merlons(m, x1 - 0.07f, z0 + 0.07f, x1 - 0.07f, z1 - 0.07f, h + 0.22f, 0.025f, 0.14f, 0.13f, cap);
    merlons(m, x0 + 0.2f, z0 + 0.07f, x1 - 0.2f, z0 + 0.07f, h + 0.22f, 0.025f, 0.14f, 0.13f, cap);
    merlons(m, x0 + 0.2f, z1 - 0.07f, x1 - 0.2f, z1 - 0.07f, h + 0.22f, 0.025f, 0.14f, 0.13f, cap);
    mesh_set_detail(m, old);
}

/** Courses of stone drawn on the south and east faces of a block */
static void stone_courses(mesh *m, float x0, float z0, float x1, float z1, float h, int rows, color_t c)
{
    int old = mesh_set_detail(m, 1);
    for (int k = 1; k < rows; k++) {
        float y = h * k / rows;
        box_faces(m, x0 - 0.004f, y - 0.01f, z1 - 0.004f, x1 + 0.004f, y, z1 + 0.004f, c, c, FACES_SOUTH);
        box_faces(m, x1 - 0.004f, y - 0.01f, z0 - 0.004f, x1 + 0.004f, y, z1 + 0.004f, c, c, FACES_EAST);
        box_faces(m, x0 - 0.004f, y - 0.01f, z0 - 0.004f, x1 + 0.004f, y, z0 + 0.004f, c, c, FACES_NORTH);
        box_faces(m, x0 - 0.004f, y - 0.01f, z0 - 0.004f, x0 + 0.004f, y, z1 + 0.004f, c, c, FACES_WEST);
    }
    mesh_set_detail(m, old);
}

/**
 * Gatehouse as the game draws it: a tall square block of rough stone with two arched passages
 * through it (along z), windows over them, a plank deck behind white-capped merlons on top.
 */
static void gatehouse(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    color_t stone = color_vary(0xb8a682, seed, 0.03f);
    color_t course = color_scale(stone, 0.8f);
    const float x0 = 0.06f, x1 = 1.94f, z0 = 0.1f, z1 = 1.9f, h = 1.5f, ys = 0.42f, yt = 0.8f;
    static const float PIERS[4] = { 0.06f, 0.5f, 1.5f, 1.94f };
    box_faces(m, PIERS[0], 0, z0, PIERS[1], yt, z1, stone, stone, FACES_ALL);
    box_faces(m, 0.9f, 0, z0, 1.1f, yt, z1, stone, stone, FACES_ALL);
    box_faces(m, PIERS[2], 0, z0, PIERS[3], yt, z1, stone, stone, FACES_ALL);
    arch_bridge(m, PIERS[1], 0.9f, z0, z1, ys, yt, 0, stone);
    arch_bridge(m, 1.1f, PIERS[2], z0, z1, ys, yt, 0, stone);
    box_faces(m, x0, yt, z0, x1, h, z1, stone, stone, FACES_ALL);
    stone_courses(m, x0, z0, x1, z1, h, 8, course);
    mesh_flat(m, PIERS[1], z0, 0.9f, z1, 0.004f, color_vary(0x8a8070, seed + 2, 0.04f));
    mesh_flat(m, 1.1f, z0, PIERS[2], z1, 0.004f, color_vary(0x8a8070, seed + 2, 0.04f));
    for (int i = 0; i < 2; i++) {
        float x = i ? 1.3f : 0.7f;
        win(m, x, z1, 1.0f, 0.12f, 0.2f, FACE_SOUTH, 1, color_scale(stone, 1.1f), 0x2a3a4a);
        win(m, x, z0, 1.0f, 0.12f, 0.2f, FACE_NORTH, 1, color_scale(stone, 1.1f), 0x2a3a4a);
        win(m, x1, i ? 1.3f : 0.7f, 1.0f, 0.12f, 0.2f, FACE_EAST, 1, color_scale(stone, 1.1f), 0x2a3a4a);
        win(m, x0, i ? 1.3f : 0.7f, 1.0f, 0.12f, 0.2f, FACE_WEST, 1, color_scale(stone, 1.1f), 0x2a3a4a);
    }
    tower_top(m, x0, z0, x1, z1, h, stone, seed);
}

/**
 * Tower as the game draws it: a tall cube of rough stone on its whole footprint, a few small
 * windows, a plank deck behind white-capped merlons on top.
 */
static void tower(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    color_t stone = color_vary(0xb8a682, seed, 0.03f);
    color_t course = color_scale(stone, 0.8f);
    const float x0 = 0.06f, x1 = 1.94f, h = 1.55f;
    box_faces(m, x0, 0, x0, x1, h, x1, stone, stone, FACES_ALL);
    stone_courses(m, x0, x0, x1, x1, h, 9, course);
    win(m, 0.6f, x1, 0.7f, 0.1f, 0.16f, FACE_SOUTH, 1, color_scale(stone, 1.1f), OPENING);
    win(m, x1, 1.3f, 0.7f, 0.1f, 0.16f, FACE_EAST, 1, color_scale(stone, 1.1f), OPENING);
    win(m, x0, 0.7f, 0.7f, 0.1f, 0.16f, FACE_WEST, 1, color_scale(stone, 1.1f), OPENING);
    win(m, 1.4f, x0, 0.7f, 0.1f, 0.16f, FACE_NORTH, 1, color_scale(stone, 1.1f), OPENING);
    door(m, 1.0f, x1, 0, 0.16f, 0.3f, FACE_SOUTH, 1, color_scale(stone, 1.1f), WOOD_DARK);
    tower_top(m, x0, x0, x1, x1, h, stone, seed);
}

// ---------------------------------------------------------------------------------------------
// Military academy and barracks

/** Half of a round wall (the side towards +z) round (cx, cz), radius r, from y0 to y1 */
static void half_drum(mesh *m, float cx, float cz, float r, float y0, float y1, int segs, color_t c)
{
    for (int i = 0; i < segs; i++) {
        float a0 = PI_F * i / segs, a1 = PI_F * (i + 1) / segs;
        vec3 p0 = v3(cx + cosf(a0) * r, y0, cz + sinf(a0) * r), p1 = v3(cx + cosf(a1) * r, y0, cz + sinf(a1) * r);
        mesh_quad_out(m, p0, p1, v3(p1.x, y1, p1.z), v3(p0.x, y1, p0.z), v3(cx, (y0 + y1) / 2, cz), c);
    }
}

/** Half cone over half_drum: from radius r at y up to the point at y + rise over (cx, cz) */
static void half_cone(mesh *m, float cx, float cz, float r, float y, float rise, int segs, color_t c)
{
    vec3 apex = v3(cx, y + rise, cz);
    for (int i = 0; i < segs; i++) {
        float a0 = PI_F * i / segs, a1 = PI_F * (i + 1) / segs;
        vec3 p0 = v3(cx + cosf(a0) * r, y, cz + sinf(a0) * r), p1 = v3(cx + cosf(a1) * r, y, cz + sinf(a1) * r);
        mesh_tri_out(m, p0, p1, apex, v3(cx, y - 1, cz), c);
    }
}

/**
 * Military academy as the game draws it: a tall white hall with arched windows and a tiled roof
 * that is rounded at its south end over a columned half-round porch, a low red-and-white wing on
 * each side under tiled roofs, pink paving with statues on pedestals, cypresses behind.
 */
static void military_academy(mesh *m, unsigned int seed)
{
    color_t white = color_vary(0xeeeae2, seed, 0.02f);
    color_t red = color_vary(0xa8282a, seed + 1, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    color_t paving = color_vary(0xd8968c, seed + 3, 0.04f);
    box_faces(m, 0.04f, 0, 0.04f, 2.96f, 0.03f, 2.96f, color_scale(white, 0.8f), white, FACES_ALL | TOP_FACE);
    box_faces(m, 0.12f, 0.03f, 0.12f, 2.88f, 0.035f, 2.88f, paving, paving, TOP_FACE);
    // the hall, its rounded south end and the porch
    const float hx0 = 0.95f, hx1 = 2.05f, hz0 = 0.3f, hz1 = 1.7f, hh = 0.86f;
    const float cx = (hx0 + hx1) / 2, r = (hx1 - hx0) / 2;
    walls(m, hx0, hz0, hx1, hz1, 0.035f, hh - 0.035f, white, color_scale(white, 0.85f));
    half_drum(m, cx, hz1, r - 0.12f, 0.035f, hh, 10, white);
    box_faces(m, hx0 - 0.03f, hh - 0.05f, hz0 - 0.03f, hx1 + 0.03f, hh, hz1, color_scale(white, 0.9f), white, FACES_ALL);
    for (int i = 0; i < 4; i++) {
        float z = 0.5f + 0.33f * i;
        win(m, hx1, z, 0.36f, 0.16f, 0.36f, FACE_EAST, 1, white, 0x3a4a6a);
        win(m, hx0, z, 0.36f, 0.16f, 0.36f, FACE_WEST, 1, white, 0x3a4a6a);
    }
    shape_roof(m, hx0 - 0.05f, hz0 - 0.05f, hx1 + 0.05f, hz1, hh, 0.32f, SHAPE_ROOF_GABLE_Z, 0.0f, roof, white);
    half_cone(m, cx, hz1, r - 0.07f, hh, 0.32f, 10, roof);
    // the porch: columns in a half circle round the apse, a tiled lean-to roof round it
    const float pr = r + 0.06f, ph = 0.5f;
    for (int i = 0; i <= 6; i++) {
        float a = PI_F * i / 6;
        col(m, cx + cosf(a) * pr, hz1 + sinf(a) * pr, 0.035f, ph, 0.035f, white);
    }
    half_drum(m, cx, hz1, pr + 0.03f, ph, ph + 0.06f, 12, white);
    for (int i = 0; i < 12; i++) {
        float a0 = PI_F * i / 12, a1 = PI_F * (i + 1) / 12;
        vec3 o0 = v3(cx + cosf(a0) * (pr + 0.07f), ph + 0.06f, hz1 + sinf(a0) * (pr + 0.07f));
        vec3 o1 = v3(cx + cosf(a1) * (pr + 0.07f), ph + 0.06f, hz1 + sinf(a1) * (pr + 0.07f));
        vec3 i0 = v3(cx + cosf(a0) * (r - 0.12f), ph + 0.2f, hz1 + sinf(a0) * (r - 0.12f));
        vec3 i1 = v3(cx + cosf(a1) * (r - 0.12f), ph + 0.2f, hz1 + sinf(a1) * (r - 0.12f));
        mesh_quad_out(m, o0, o1, i1, i0, v3(cx, 0, hz1), roof);
    }
    door(m, cx, hz1 + r - 0.13f, 0.035f, 0.22f, 0.36f, FACE_SOUTH, 1, white, OPENING);
    // the wings: white walls over a red dado, tiled roofs
    for (int side = 0; side < 2; side++) {
        float x0 = side ? 2.2f : 0.14f, x1 = side ? 2.86f : 0.82f;
        float z0 = side ? 0.9f : 0.35f, z1 = side ? 2.55f : 2.0f;
        box_faces(m, x0, 0.035f, z0, x1, 0.44f, z1, white, white, FACES_ALL);
        box_faces(m, x0 - 0.005f, 0.035f, z0 - 0.005f, x1 + 0.005f, 0.2f, z1 + 0.005f, red, red, FACES_ALL);
        shape_roof(m, x0 - 0.05f, z0 - 0.05f, x1 + 0.05f, z1 + 0.05f, 0.44f, 0.2f,
            SHAPE_ROOF_GABLE_Z, 0.0f, roof, white);
        for (int i = 0; i < 3; i++) {
            float z = z0 + (z1 - z0) * (i + 0.5f) / 3;
            win(m, side ? x1 : x0, z, 0.24f, 0.08f, 0.12f, side ? FACE_EAST : FACE_WEST, 0, white, OPENING);
        }
        door(m, (x0 + x1) / 2, z1, 0.035f, 0.14f, 0.3f, FACE_SOUTH, 0, white, OPENING);
    }
    // statues on pedestals in front, a basin, cypresses behind
    box_faces(m, 0.5f, 0.035f, 2.1f, 0.68f, 0.22f, 2.28f, white, white, FACES_ALL | TOP_FACE);
    col(m, 0.59f, 2.19f, 0.22f, 0.62f, 0.035f, white);
    statue_figure(m, 0.59f, 2.19f, 0.62f, 0.8f, white);
    box_faces(m, 0.96f, 0.035f, 2.55f, 1.2f, 0.26f, 2.79f, white, white, FACES_ALL | TOP_FACE);
    statue_figure(m, 1.08f, 2.67f, 0.26f, 1.0f, white);
    float br[] = { 0.1f, 0.14f, 0.15f, 0.13f };
    float bh[] = { 0, 0.04f, 0.08f, 0.08f };
    shape_lathe(m, 1.75f, 0.035f, 2.55f, br, bh, 4, 10, color_vary(0xe8d8b0, seed + 4, 0.03f), 1);
    for (int i = 0; i < 2; i++) {
        shape_cypress(m, 1.05f + 0.3f * i, 0.2f, 0.035f, 1.25f + 0.1f * i, 0.13f, color_vary(0x2e5a2a, seed + 5 + i, 0.08f));
    }
}

/** A run of pointed stakes from (x0, z0) to (x1, z1) */
static void stakes(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c)
{
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    int n = (int) (len / 0.07f);
    float dx = (x1 - x0) / len, dz = (z1 - z0) / len;
    const float w = 0.03f;
    mesh_box(m, fminf(x0, x1) - w * fabsf(dz) - 0.01f, 0, fminf(z0, z1) - w * fabsf(dx) - 0.01f,
        fmaxf(x0, x1) + w * fabsf(dz) + 0.01f, h * 0.85f, fmaxf(z0, z1) + w * fabsf(dx) + 0.01f, c, color_scale(c, 1.1f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= n; i++) {
        float t = len * i / n, x = x0 + dx * t, z = z0 + dz * t;
        color_t k = color_scale(c, (i & 1) ? 0.85f : 1.05f);
        mesh_box_c(m, x, z, w * 0.6f, w * 0.6f, h * 0.85f, h, k, k);
    }
    beam(m, v3(x0, h * 0.6f, z0), v3(x1, h * 0.6f, z1), 0.012f, color_scale(c, 0.7f));
    mesh_set_detail(m, old);
}

/** A thatched hut: white walls over a red dado, a straw roof with its ridge along x or z */
static void hut(mesh *m, float x0, float z0, float x1, float z1, float h, int ridge_z, color_t white, color_t red,
    color_t thatch)
{
    box_faces(m, x0, 0, z0, x1, h, z1, white, white, FACES_ALL);
    box_faces(m, x0 - 0.005f, 0, z0 - 0.005f, x1 + 0.005f, h * 0.45f, z1 + 0.005f, red, red, FACES_ALL);
    shape_roof(m, x0 - 0.06f, z0 - 0.06f, x1 + 0.06f, z1 + 0.06f, h, 0.3f,
        ridge_z ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.0f, thatch, white);
}

/**
 * Barracks as the game draws it: on grass, a long thatched hall with its door in the south gable,
 * a lower thatched block with a wing towards the yard, a timber watch tower at the south-west on a
 * heap of stones, palisades of stakes round a sandy drill yard, shields and spears by the doors.
 */
static void barracks(mesh *m, unsigned int seed)
{
    color_t white = color_vary(0xe0dcd4, seed, 0.02f);
    color_t red = color_vary(0xb02a2a, seed + 1, 0.04f);
    color_t thatch = color_vary(0xc8b46a, seed + 2, 0.05f);
    color_t timber = color_vary(0x6a4a2c, seed + 3, 0.05f);
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.004f, color_vary(0x6e8a3a, seed + 4, 0.04f));
    mesh_flat(m, 0.7f, 1.0f, 2.6f, 2.7f, 0.006f, color_vary(0xd8c088, seed + 5, 0.04f));
    // the long hall along z, the lower block along x with a wing to the south
    hut(m, 0.55f, 0.12f, 1.2f, 1.6f, 0.62f, 1, white, red, thatch);
    door(m, 0.88f, 1.6f, 0, 0.16f, 0.3f, FACE_SOUTH, 0, timber, OPENING);
    hut(m, 1.45f, 0.75f, 2.85f, 1.3f, 0.46f, 0, white, red, thatch);
    hut(m, 1.45f, 1.3f, 1.85f, 1.75f, 0.42f, 1, white, red, thatch);
    for (int i = 0; i < 3; i++) {
        win(m, 1.2f, 0.4f + 0.4f * i, 0.36f, 0.07f, 0.1f, FACE_EAST, 0, white, OPENING);
        win(m, 2.0f + 0.35f * i, 1.3f, 0.26f, 0.07f, 0.1f, FACE_SOUTH, 0, white, OPENING);
    }
    door(m, 1.65f, 1.75f, 0, 0.14f, 0.28f, FACE_SOUTH, 0, timber, OPENING);
    // the watch tower on its stones
    for (int i = 0; i < 6; i++) {
        mesh_blob(m, 0.95f + 0.12f * (i % 3), 0.06f, 1.75f + 0.1f * (i / 3), 0.09f, 0.07f, 0.08f,
            color_vary(0xc8c0b0, seed + 6 + i, 0.06f));
    }
    const float tx0 = 0.12f, tz0 = 1.75f, tx1 = 0.72f, tz1 = 2.35f, th = 0.9f;
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? tx1 : tx0, z = (i & 2) ? tz1 : tz0;
        mesh_box_c(m, x, z, 0.035f, 0.035f, 0, th, timber, timber);
    }
    for (int k = 0; k < 3; k++) {
        float y = 0.2f + 0.3f * k;
        beam(m, v3(tx0, y, tz1), v3(tx1, y + 0.25f, tz1), 0.018f, timber);
        beam(m, v3(tx1, y, tz0), v3(tx1, y + 0.25f, tz1), 0.018f, timber);
    }
    mesh_box(m, tx0 - 0.04f, th - 0.04f, tz0 - 0.04f, tx1 + 0.04f, th, tz1 + 0.04f, timber, color_scale(timber, 1.2f));
    stakes(m, tx0, tz1 + 0.04f, tx1, tz1 + 0.04f, th + 0.14f, timber);
    stakes(m, tx1 + 0.04f, tz0, tx1 + 0.04f, tz1, th + 0.14f, timber);
    mesh_box_c(m, (tx0 + tx1) / 2, (tz0 + tz1) / 2, 0.025f, 0.025f, th, th + 0.25f, white, white);
    // palisades along the south-west and the east
    stakes(m, 0.12f, 2.5f, 1.35f, 2.85f, 0.36f, timber);
    stakes(m, 2.88f, 1.4f, 2.88f, 2.6f, 0.36f, timber);
    stakes(m, 2.3f, 2.6f, 2.88f, 2.6f, 0.36f, timber);
    // shields and spears by the block
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        mesh_box(m, 2.0f + 0.12f * i, 0.04f, 1.31f, 2.09f + 0.12f * i, 0.26f, 1.34f, LEGION_RED, 0xd8a040);
        beam(m, v3(2.45f + 0.06f * i, 0, 1.35f), v3(2.5f + 0.06f * i, 0.42f, 1.32f), 0.006f, WOOD);
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------

/** Quarter turns for a gate or arch so that its passage runs along the road through it */
static int passage_turns(const building *b)
{
    // the game keeps the way of the road: orientation 1 is a road along y (our z), 2 along x
    if ((b->type == BUILDING_GATEHOUSE || b->type == BUILDING_TRIUMPHAL_ARCH) &&
        (b->subtype.orientation == 1 || b->subtype.orientation == 2)) {
        return b->subtype.orientation - 1;
    }
    int size = b->size;
    for (int i = 0; i < size; i++) {
        if (map_terrain_is(map_grid_offset(b->x - 1, b->y + i), TERRAIN_ROAD) ||
            map_terrain_is(map_grid_offset(b->x + size, b->y + i), TERRAIN_ROAD)) {
            return 1;
        }
    }
    return 0;
}

int models_military(mesh *out, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 747796405u + 2891336453u;
    switch (b->type) {
        case BUILDING_FORT_LEGIONARIES:
        case BUILDING_FORT_JAVELIN:
        case BUILDING_FORT_MOUNTED:
        case BUILDING_FORT:
            fort_main(out, b);
            return MODEL_FIXED;
        case BUILDING_FORT_GROUND: fort_ground(out, b); return MODEL_FIXED;
        case BUILDING_GATEHOUSE: gatehouse(out, b); return MODEL_FIXED_TURNS + passage_turns(b);
        case BUILDING_TOWER: tower(out, b); return MODEL_FIXED;
        case BUILDING_MILITARY_ACADEMY: military_academy(out, seed); return MODEL_FIXED;
        case BUILDING_BARRACKS: barracks(out, seed); return MODEL_FIXED;
        default:
            return -1;
    }
}

int models_passage_turns(const building *b)
{
    return passage_turns(b);
}
