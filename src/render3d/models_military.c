// Forts, towers, gatehouses, barracks and the military academy

#include "models_internal.h"
#include "models_person.h"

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
static void standard(mesh *m, float x, float z, float h, int kind, color_t cloth, float t)
{
    beam(m, v3(x, 0.6f, z), v3(x, h, z), 0.014f, WOOD_DARK);
    // vexillum on a crossbar
    float vy = h - 0.12f;
    beam(m, v3(x - 0.1f, vy, z), v3(x + 0.1f, vy, z), 0.01f, GOLD);
    models_cloth(m, v3(x - 0.085f, vy, z + 0.012f), v3(x + 0.085f, vy, z + 0.012f), v3(0, -0.25f, 0), v3(0.1f, 0, 1), 0.03f, t, cloth, GOLD);
    int old;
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
            float w = 0.024f - 0.006f * i, wave = 0.02f * sinf(2 * PI_F * (0.3f * i - t));
            color_t c = i & 1 ? 0xb03a2e : MOUNTED_GREEN;
            beam(m, v3(tx + 0.06f * i, h + 0.025f - 0.02f * i, z), v3(tx + 0.06f * (i + 1), h + 0.01f - 0.025f * i, z + wave),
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
    color_t stone = color_vary(0xd4c8a4, seed, 0.03f);
    color_t course = color_scale(stone, 0.82f);
    color_t roof = color_vary(0xa83a28, seed + 2, 0.05f);
    color_t timber = color_vary(0x5a3a22, seed + 3, 0.05f);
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
    // stairs up to the walk
    shape_stairs(m, 1.25f, a + t, 1.55f, 1.0f, 0.62f, h, FACE_SOUTH, 4, course);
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
    // the deck lies behind the parapet, a little below its top
    shape_low_wall(m, x0, z0, x1, z1, h - 0.12f, 0.22f, 0.12f, stone);
    mesh_flat(m, x0 + 0.12f, z0 + 0.12f, x1 - 0.12f, z1 - 0.12f, h - 0.1f, BOARDS(color_vary(0x9c8050, seed + 1, 0.05f)));
    for (int side = 0; side < 4; side++) {
        int along_x = side < 2, far = side & 1;
        float a0 = along_x ? x0 : z0, a1 = along_x ? x1 : z1;
        float c = along_x ? (far ? z1 : z0) : (far ? x1 : x0);
        c += far ? -0.07f : 0.07f;
        int n = (int) ((a1 - a0) / 0.36f + 0.5f);
        for (int i = along_x ? 0 : 1; i < (along_x ? n + 1 : n); i++) {
            float a = a0 + 0.075f + (a1 - a0 - 0.15f) * i / n;
            float x = along_x ? a : c, z = along_x ? c : a;
            mesh_box_c(m, x, z, 0.075f, 0.075f, h + 0.1f, h + 0.23f, stone, cap);
            int old = mesh_set_detail(m, 1);
            mesh_box_c(m, x, z, 0.083f, 0.083f, h + 0.215f, h + 0.24f, color_scale(cap, 0.92f), cap);
            mesh_set_detail(m, old);
        }
    }
}

/** Arrow window as the game paints it: a pale stone frame with a round top round a dark opening */
static void slit(mesh *m, float x, float z, float y, int face)
{
    const float hw = 0.055f, h = 0.2f;
    color_t frame = 0xd8dccc;
    int old = mesh_set_detail(m, 1);
    wquad(m, x, z, face, -hw - 0.022f, hw + 0.022f, y - 0.01f, y + h, 0.004f, frame);
    whalf_disc(m, x, z, face, 0, y + h, hw + 0.022f, 0.004f, 5, frame);
    mesh_set_detail(m, old);
    wquad(m, x, z, face, -hw, hw, y, y + h, 0.007f, OPENING);
    whalf_disc(m, x, z, face, 0, y + h, hw, 0.007f, 5, OPENING);
}

/**
 * Gatehouse as the game draws it: a block of rough squared stone a little shallower than its plot,
 * two arched passages through it (along z) that fill the foot of both fronts, faced with yellow
 * stone, yellow pillars up the corners of the fronts, arrow windows over the arches, a plank deck
 * behind white-capped merlons, cobbles on the ground.
 */
static void gatehouse(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    color_t stone = MASONRY(color_vary(0xb8ad90, seed, 0.03f));
    color_t yellow = MASONRY(color_vary(0xc4b06a, seed + 1, 0.03f));
    color_t inside = MASONRY(0x6e6656);
    const float x0 = 0.05f, x1 = 1.95f, z0 = 0.46f, z1 = 1.72f, h = 1.42f, ys = 0.38f, yt = 0.78f;
    static const float PIERS[6] = { 0.05f, 0.19f, 0.88f, 1.12f, 1.81f, 1.95f };
    mesh_flat(m, 0, 0, 2, 2, 0.004f, COBBLES(color_vary(0x948b80, seed + 2, 0.03f)));
    for (int i = 0; i < 6; i += 2) {
        box_faces(m, PIERS[i], 0, z0, PIERS[i + 1], yt, z1, stone, stone, FACES_ALL);
        // yellow facing of the piers, down to the ground
        for (int side = 0; side < 2; side++) {
            float z = side ? z1 : z0 - 0.035f;
            box_faces(m, PIERS[i], 0, z, PIERS[i + 1], yt, z + 0.035f, yellow, yellow, FACES_ALL);
        }
    }
    for (int i = 1; i < 5; i += 2) {
        arch_bridge(m, PIERS[i], PIERS[i + 1], z0, z1, ys, yt, 0, inside);
        arch_bridge(m, PIERS[i], PIERS[i + 1], z1, z1 + 0.035f, ys, yt, 0, yellow);
        arch_bridge(m, PIERS[i], PIERS[i + 1], z0 - 0.035f, z0, ys, yt, 0, yellow);
    }
    box_faces(m, x0, yt, z0, x1, h - 0.12f, z1, stone, stone, FACES_ALL);
    // the corner pillars stand out of the fronts and rise to the merlons
    for (int k = 0; k < 4; k++) {
        float x = (k & 1) ? x1 - 0.045f : x0 + 0.045f, z = (k & 2) ? z1 + 0.01f : z0 - 0.01f;
        mesh_box_c(m, x, z, 0.075f, 0.055f, 0, h + 0.25f, yellow, 0xe8e0cc);
    }
    for (int i = 0; i < 2; i++) {
        float x = i ? 1.42f : 0.58f;
        slit(m, x, z1, 0.94f, FACE_SOUTH);
        slit(m, x, z0, 0.94f, FACE_NORTH);
    }
    tower_top(m, x0, z0, x1, z1, h, stone, seed);
}

/**
 * Tower as the game draws it: a tall cube of rough squared stone on its whole footprint, one arrow
 * window in the middle of each side, a plank deck behind white-capped merlons on top.
 */
static void tower(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    color_t stone = MASONRY(color_vary(0xb8ad90, seed, 0.03f));
    const float x0 = 0.03f, x1 = 1.97f, h = 1.36f;
    box_faces(m, x0, 0, x0, x1, h - 0.12f, x1, stone, stone, FACES_ALL);
    slit(m, 0.88f, x1, 0.78f, FACE_SOUTH);
    slit(m, x1, 0.8f, 0.78f, FACE_EAST);
    slit(m, x0, 0.9f, 0.78f, FACE_WEST);
    slit(m, 1.1f, x0, 0.78f, FACE_NORTH);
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

/** Height of the hall's vaulted roof above its eaves at x: a shallow curve between x0 and x1 */
static float vault(float x, float x0, float x1, float rise)
{
    float t = (x - x0) / (x1 - x0) * 2 - 1;
    return rise * (1 - t * t);
}

/** A wing of the military academy: white walls over a red dado, a tiled gable roof; `court` is the side with the doors */
static void academy_wing(mesh *m, float x0, float z0, float x1, float z1, float eaves, float rise, int court, color_t white, color_t red,
    color_t roof)
{
    const float y0 = 0.035f, dado = y0 + eaves * 0.47f;
    color_t shade = color_scale(white, 0.86f);
    box_faces(m, x0, y0, z0, x1, eaves, z1, white, white, FACES_ALL);
    box_faces(m, x0 - 0.008f, y0, z0 - 0.008f, x1 + 0.008f, dado, z1 + 0.008f, red, red, FACES_ALL | TOP_FACE);
    shape_roof(m, x0, z0, x1, z1, eaves, rise, SHAPE_ROOF_GABLE_Z, 0.055f, roof, white);
    float xm = (x0 + x1) / 2, zm = (z0 + z1) / 2, half = (z1 - z0) / 2;
    int old = mesh_set_detail(m, 1);
    for (int side = 0; side < 2; side++) {
        int face = side ? FACE_EAST : FACE_WEST;
        float x = side ? x1 : x0;
        for (int i = 0; i < 5; i++) {
            // piers from the ground to the eaves
            float s = -half + 0.03f + (half * 2 - 0.06f) * i / 4;
            wbox(m, x, zm, face, s - 0.03f, s + 0.03f, y0, eaves - 0.01f, 0, 0.02f, shade, white);
        }
        // ends of the rafters under the eaves
        for (int i = 0; i < 16; i++) {
            float s = -half + 0.05f + (half * 2 - 0.1f) * i / 15;
            wbox(m, x, zm, face, s - 0.01f, s + 0.01f, eaves - 0.03f, eaves - 0.012f, 0, 0.045f, WOOD_DARK, WOOD_DARK);
        }
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < 4; i++) {
        float s = -half + 0.03f + (half * 2 - 0.06f) * (i + 0.5f) / 4;
        for (int side = 0; side < 2; side++) {
            int face = side ? FACE_EAST : FACE_WEST;
            vec3 p = wpt(side ? x1 : x0, zm, face, s, 0, 0);
            if (face == court && (i & 1) == 0) {
                door(m, p.x, p.z, y0, 0.12f, eaves * 0.66f, face, 0, white, OPENING);
            } else {
                win(m, p.x, p.z, dado + 0.04f, 0.09f, eaves - dado - 0.1f, face, 0, white, 0);
            }
        }
    }
    // two little openings high in each gable
    for (int i = -1; i <= 1; i += 2) {
        wquad(m, xm + i * 0.035f, z1, FACE_SOUTH, -0.016f, 0.016f, eaves - 0.02f, eaves + rise * 0.4f, 0.004f, OPENING);
        wquad(m, xm + i * 0.035f, z0, FACE_NORTH, -0.016f, 0.016f, eaves - 0.02f, eaves + rise * 0.4f, 0.004f, OPENING);
    }
}

/** A statue in a short cloak on a moulded pedestal */
static void pedestal_statue(mesh *m, float x, float z, float y, int armed, color_t stone)
{
    color_t shade = color_scale(stone, 0.86f);
    mesh_box_c(m, x, z, 0.145f, 0.145f, y, y + 0.05f, shade, stone);
    mesh_box_c(m, x, z, 0.125f, 0.125f, y + 0.05f, y + 0.08f, stone, stone);
    mesh_box_c(m, x, z, 0.105f, 0.105f, y + 0.08f, y + 0.27f, stone, stone);
    mesh_box_c(m, x, z, 0.125f, 0.125f, y + 0.27f, y + 0.295f, shade, stone);
    mesh_box_c(m, x, z, 0.145f, 0.145f, y + 0.295f, y + 0.33f, stone, stone);
    mesh_box_c(m, x, z, 0.075f, 0.075f, y + 0.33f, y + 0.36f, shade, stone);
    for (int f = 0; f < 4; f++) {
        vec3 n = face_n(f);
        wquad(m, x + n.x * 0.105f, z + n.z * 0.105f, f, -0.07f, 0.07f, y + 0.11f, y + 0.24f, 0.004f, color_scale(stone, 0.78f));
    }
    person p = person_statue(PERSON_ARMOUR, HEAD_CREST, stone);
    p.cape = 1;
    p.hand_r = armed ? v3(0.16f, 0.98f, 0.18f) : v3(0.3f, 0.72f, 0.12f);
    person_joints j = person_build(m, x, y + 0.36f, z, 0.43f, 0, &p);
    if (armed) {
        decor_beam(m, v3(j.hand_r.x, y + 0.36f, j.hand_r.z), v3(j.hand_r.x, j.hand_r.y + 0.12f, j.hand_r.z), 0.007f, stone);
        mesh_cone(m, j.hand_r.x, j.hand_r.z, 0.016f, j.hand_r.y + 0.12f, j.hand_r.y + 0.19f, 6, stone);
    }
}

/**
 * Military academy as the game draws it: a tall white hall under a vaulted tiled roof edged with white, a row
 * of little openings under the curve of its front, five tall windows of blue glass in each side. In front of it
 * a round porch under half a cone of tiles, its door framed with bossed stones. A low red-and-white wing on each
 * side, pink paving with a path between two statues, a sundial, cypresses behind.
 */
static void military_academy(mesh *m, unsigned int seed)
{
    color_t white = color_vary(0xf0ede6, seed, 0.02f);
    color_t shade = color_scale(white, 0.86f);
    color_t red = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xa3222a, seed + 1, 0.04f));
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xc4602f, seed + 2, 0.04f));
    color_t paving = color_vary(0xdc9488, seed + 3, 0.03f);
    color_t lavender = color_vary(0xc4c3dc, seed + 4, 0.02f);
    const float y0 = 0.035f;
    box_faces(m, 0.02f, 0, 0.02f, 2.98f, 0.03f, 2.98f, color_scale(white, 0.8f), white, FACES_ALL | TOP_FACE);
    mesh_flat(m, 0.09f, 0.09f, 1.4f, 2.91f, y0, paving);
    mesh_flat(m, 1.98f, 0.09f, 2.91f, 2.91f, y0, paving);
    mesh_flat(m, 1.4f, 0.09f, 1.98f, 2.3f, y0, paving);
    mesh_flat(m, 1.46f, 2.25f, 1.92f, 2.98f, y0 + 0.002f, PATTERN_COLOR(PATTERN_SAND, color_vary(0xbdb98a, seed + 5, 0.03f)));

    // the hall and its roof
    const float x0 = 1.1f, x1 = 2.33f, z0 = 0.2f, z1 = 1.93f, eaves = 1.0f, rise = 0.24f;
    walls(m, x0, z0, x1, z1, y0, eaves - y0, white, shade);
    enum { ARC = 10 };
    const float rx0 = x0 - 0.05f, rx1 = x1 + 0.05f, rz0 = z0 - 0.05f, rz1 = z1 + 0.05f, xm = (x0 + x1) / 2;
    for (int i = 0; i < ARC; i++) {
        float a = rx0 + (rx1 - rx0) * i / ARC, b = rx0 + (rx1 - rx0) * (i + 1) / ARC;
        float ya = eaves + vault(a, rx0, rx1, rise), yb = eaves + vault(b, rx0, rx1, rise);
        mesh_quad_out(m, v3(a, ya, rz0), v3(b, yb, rz0), v3(b, yb, rz1), v3(a, ya, rz1), v3(xm, 0, 1), roof);
        mesh_quad_out(m, v3(a, ya - 0.03f, rz0), v3(b, yb - 0.03f, rz0), v3(b, yb - 0.03f, rz1), v3(a, ya - 0.03f, rz1), v3(xm, 9, 1), shade);
        for (int end = 0; end < 2; end++) {
            // the front and the back wall up to the roof, and the white rim along its curve
            float z = end ? z0 : z1, zr = end ? rz0 : rz1;
            float wa = fmaxf(a, x0), wb = fminf(b, x1);
            mesh_quad_out(m, v3(wa, eaves, z), v3(wb, eaves, z), v3(wb, eaves + vault(wb, rx0, rx1, rise) - 0.02f, z),
                v3(wa, eaves + vault(wa, rx0, rx1, rise) - 0.02f, z), v3(xm, eaves, 1), white);
            decor_beam(m, v3(a, ya - 0.004f, zr), v3(b, yb - 0.004f, zr), 0.024f, white);
        }
    }
    for (int side = 0; side < 2; side++) {
        float x = side ? rx1 : rx0;
        decor_beam(m, v3(x, eaves - 0.004f, rz0 - 0.02f), v3(x, eaves - 0.004f, rz1 + 0.02f), 0.026f, white);
    }
    for (int end = 0; end < 2; end++) {
        int face = end ? FACE_NORTH : FACE_SOUTH;
        float z = end ? z0 : z1;
        for (int i = 0; i < 11; i++) {
            // the row of little openings follows the curve
            float s = -0.53f + 0.106f * i, y = eaves + vault(xm + s, rx0, rx1, rise);
            wquad(m, xm, z, face, s - 0.02f, s + 0.02f, y - 0.2f, y - 0.06f, 0.004f, 0x34302c);
            wbox(m, xm, z, face, s + 0.032f, s + 0.074f, y - 0.2f, y - 0.05f, 0, 0.016f, white, white);
            wbox(m, xm, z, face, s - 0.053f, s + 0.053f, y - 0.235f, y - 0.205f, 0, 0.024f, shade, white);
        }
        for (int side = -1; side <= 1; side += 2) {
            // pilasters at the corners
            float s = side * ((x1 - x0) / 2 - 0.045f);
            wbox(m, xm, z, face, s - 0.055f, s + 0.055f, y0, eaves - 0.03f, 0, 0.035f, white, white);
            wbox(m, xm, z, face, s - 0.07f, s + 0.07f, y0, y0 + 0.13f, 0, 0.055f, shade, white);
            wbox(m, xm, z, face, s - 0.07f, s + 0.07f, eaves - 0.1f, eaves - 0.05f, 0, 0.05f, shade, white);
        }
    }
    for (int side = 0; side < 2; side++) {
        float x = side ? x1 : x0, zm = (z0 + z1) / 2, half = (z1 - z0) / 2;
        int face = side ? FACE_EAST : FACE_WEST;
        for (int i = 0; i < 5; i++) {
            float s = -half + 0.19f + (half * 2 - 0.38f) * i / 4;
            decor_lattice_window(m, x, zm, face, s, 0.43f, 0.215f, 0.42f, shade);
        }
        for (int i = 0; i < 6; i++) {
            float s = -half + 0.03f + (half * 2 - 0.06f) * i / 5;
            wbox(m, x, zm, face, s - 0.03f, s + 0.03f, y0, eaves - 0.03f, 0, 0.018f, shade, white);
        }
        wbox(m, x, zm, face, -half, half, 0.36f, 0.385f, 0, 0.024f, shade, white);
    }
    decor_lattice_window(m, xm - 0.3f, z0, FACE_NORTH, 0, 0.3f, 0.24f, 0.42f, shade);
    decor_lattice_window(m, xm + 0.3f, z0, FACE_NORTH, 0, 0.3f, 0.24f, 0.42f, shade);
    door(m, xm, z0, y0, 0.2f, 0.4f, FACE_NORTH, 1, white, OPENING);

    // the round porch: wall, frieze, half a cone of tiles
    const float cx = 1.75f, cz = z1, r = 0.47f, yf = 0.68f, yr = 0.84f, rr = 0.56f;
    half_drum(m, cx, cz, r, y0, yf, 18, lavender);
    half_drum(m, cx, cz, r + 0.03f, y0, y0 + 0.07f, 18, white);
    half_drum(m, cx, cz, r + 0.03f, yf, yr - 0.03f, 18, color_scale(lavender, 0.86f));
    for (int i = 0; i < 18; i++) {
        float a0 = PI_F * i / 18, a1 = PI_F * (i + 1) / 18;
        vec3 d0 = v3(cosf(a0), 0, sinf(a0)), d1 = v3(cosf(a1), 0, sinf(a1)), c = v3(cx, 0, cz);
#define RING(d, q, y) v3(c.x + (d).x * (q), (y), c.z + (d).z * (q))
        // the undersides of the frieze and the eaves, the white rim, the tiles
        mesh_quad_out(m, RING(d0, r, yf), RING(d1, r, yf), RING(d1, r + 0.03f, yf), RING(d0, r + 0.03f, yf), v3(cx, 9, cz), shade);
        mesh_quad_out(m, RING(d0, r, yr - 0.03f), RING(d1, r, yr - 0.03f), RING(d1, rr, yr - 0.03f), RING(d0, rr, yr - 0.03f), v3(cx, 9, cz), shade);
        mesh_quad_out(m, RING(d0, rr, yr - 0.03f), RING(d1, rr, yr - 0.03f), RING(d1, rr, yr + 0.02f), RING(d0, rr, yr + 0.02f), c, white);
        mesh_quad_out(m, RING(d0, rr, yr + 0.02f), RING(d1, rr, yr + 0.02f), RING(d1, rr - 0.04f, yr + 0.02f), RING(d0, rr - 0.04f, yr + 0.02f), c, white);
        mesh_tri_out(m, RING(d0, rr - 0.03f, yr + 0.018f), RING(d1, rr - 0.03f, yr + 0.018f), v3(cx, 1.06f, cz), c, roof);
        int old = mesh_set_detail(m, 1);
        decor_beam(m, RING(d0, rr - 0.04f, yr + 0.02f), v3(cx + d0.x * 0.04f, 1.05f, cz + d0.z * 0.04f), 0.009f, color_scale(roof, 1.1f));
        mesh_set_detail(m, old);
    }
    // the parts of its wall are made facing south and turned to their place
    static const float WINDOWS[2] = { 1.16f, -1.16f };
    static const float COLUMNS[6] = { 1.5f, 0.8f, 0.5f, -0.5f, -0.8f, -1.5f };
    for (int i = 0; i < 2; i++) {
        int first = m->count;
        decor_lattice_window(m, cx, cz + r + 0.004f, FACE_SOUTH, 0, 0.3f, 0.2f, 0.34f, white);
        wbox(m, cx, cz + r, FACE_SOUTH, -0.13f, 0.13f, 0.25f, 0.28f, -0.03f, 0.035f, white, white);
        mesh_rotate(m, first, WINDOWS[i], cx, cz);
    }
    for (int i = 0; i < 6; i++) {
        float a = COLUMNS[i], q = r + 0.035f;
        shape_column(m, cx + sinf(a) * q, cz + cosf(a) * q, y0 + 0.06f, yf, 0.036f, COLUMN_DORIC, white);
        mesh_box_c(m, cx + sinf(a) * q, cz + cosf(a) * q, 0.055f, 0.055f, y0, y0 + 0.06f, shade, white);
    }
    // the door, its jambs of bossed stones
    const float zd = cz + r + 0.02f;
    box_faces(m, cx - 0.16f, y0, cz + r - 0.1f, cx + 0.16f, yf - 0.02f, zd, white, white, FACES_ALL);
    door(m, cx, zd, y0, 0.17f, 0.5f, FACE_SOUTH, 1, white, OPENING);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float y = y0 + 0.01f + 0.053f * i, d = i & 1 ? 0.022f : 0.032f;
        wbox(m, cx, zd, FACE_SOUTH, -0.155f, -0.1f, y, y + 0.044f, 0, d, white, white);
        wbox(m, cx, zd, FACE_SOUTH, 0.1f, 0.155f, y, y + 0.044f, 0, d, white, white);
    }
    decor_arch_frame(m, cx, zd, FACE_SOUTH, 0, y0 + 0.415f, y0 + 0.415f, 0.115f, 0.05f, 0.02f, white);
    mesh_set_detail(m, old);
    box_faces(m, cx - 0.2f, y0, zd, cx + 0.2f, y0 + 0.025f, zd + 0.1f, shade, white, FACES_ALL | TOP_FACE);

    // the wings, and the passage that joins the western one to the hall
    academy_wing(m, 0.28f, 1.24f, 0.95f, 2.76f, 0.42f, 0.24f, FACE_EAST, white, red, roof);
    academy_wing(m, 2.43f, 0.16f, 2.88f, 1.58f, 0.35f, 0.14f, FACE_EAST, white, red, roof);
    box_faces(m, 0.9f, y0, 1.42f, x0, 0.42f, 1.86f, white, white, FACES_SOUTH | FACES_NORTH);
    box_faces(m, 0.9f, y0, 1.412f, x0, 0.23f, 1.868f, red, red, FACES_SOUTH | FACES_NORTH | TOP_FACE);
    shape_roof(m, 0.72f, 1.42f, x0, 1.86f, 0.42f, 0.17f, SHAPE_ROOF_GABLE_X, 0.04f, roof, white);
    door(m, 0.6f, 2.76f, y0, 0.15f, 0.27f, FACE_SOUTH, 0, white, 0xb9a883);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        wquad(m, 0.6f, 2.76f, FACE_SOUTH, -0.045f + 0.045f * i - 0.003f, -0.045f + 0.045f * i + 0.003f, y0 + 0.02f, y0 + 0.26f, 0.006f, 0x7d6d4c);
    }
    mesh_set_detail(m, old);

    // statues on both sides of the path, kerbs along it, a sundial, a fern in a pot, a bench by the wall
    for (int side = 0; side < 2; side++) {
        float x = side ? 1.92f : 1.4f;
        box_faces(m, x, 0.03f, 2.42f, x + 0.06f, y0 + 0.03f, 2.97f, shade, white, FACES_ALL | TOP_FACE);
        pedestal_statue(m, side ? 2.14f : 1.22f, 2.76f, y0, side, white);
    }
    decor_sundial(m, 2.72f, 2.1f, y0, 0.16f, white);
    float vr[] = { 0.035f, 0.055f, 0.06f, 0.07f, 0.05f };
    float vh[] = { 0, 0.03f, 0.08f, 0.09f, 0.085f };
    shape_lathe(m, 2.46f, y0, 2.2f, vr, vh, 5, 10, 0xd9b765, 2);
    shape_bush(m, 2.46f, 2.2f, y0 + 0.09f, 0.085f, 0x3f7c34, seed + 8);
    box_faces(m, 2.37f, y0 + 0.07f, 1.64f, 2.62f, y0 + 0.1f, 1.76f, shade, white, FACES_ALL | TOP_FACE);
    box_faces(m, 2.39f, y0, 1.66f, 2.43f, y0 + 0.07f, 1.74f, shade, white, FACES_ALL);
    box_faces(m, 2.56f, y0, 1.66f, 2.6f, y0 + 0.07f, 1.74f, shade, white, FACES_ALL);
    for (int i = 0; i < 2; i++) {
        float x = i ? 0.72f : 0.38f, z = i ? 0.72f : 1.0f, h = i ? 1.25f : 1.4f;
        color_t leaf = color_vary(0x2c5522, seed + 9 + i, 0.06f);
        shape_cypress(m, x, z, y0, h, 0.16f, leaf);
        old = mesh_set_detail(m, 1);
        for (int k = 0; k < 14; k++) {
            float a = 2.4f * k + i, q = (k + 0.5f) / 14, rad = 0.12f * (q < 0.35f ? 0.75f + q * 0.7f : 1.25f - q * 0.9f);
            mesh_blob(m, x + cosf(a) * rad, y0 + h * (0.12f + 0.76f * q), z + sinf(a) * rad, 0.055f, 0.09f, 0.055f,
                color_scale(leaf, 0.88f + 0.3f * rnd(seed + i, k)));
        }
        mesh_set_detail(m, old);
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

void models_military_moving(mesh *out, const building *b, int state, float t)
{
    (void) state;
    // the standard of the troops in the yard
    standard(out, 1.9f, 1.5f, 1.42f, fort_kind(b), LEGION_RED, t);
}
