// Forts, towers, gatehouses, barracks and the military academy

#include "models_internal.h"

#include "figure/type.h"

// ---------------------------------------------------------------------------------------------
// Toolkit: cheap building parts (file-local)

#define OPENING 0x221c17
#define PLINTH 0x8a8378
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

/** Sloping slab roof over x0..x1, z0..z1, high on side `high` (a FACE_*), with thickness */
static void shed_roof(mesh *m, float x0, float z0, float x1, float z1, float y_high, float y_low, int high,
    color_t roof)
{
    float y[4]; // corners (x0,z0) (x1,z0) (x1,z1) (x0,z1)
    switch (high) {
        case FACE_NORTH: y[0] = y[1] = y_high; y[2] = y[3] = y_low; break;
        case FACE_SOUTH: y[0] = y[1] = y_low; y[2] = y[3] = y_high; break;
        case FACE_WEST: y[0] = y[3] = y_high; y[1] = y[2] = y_low; break;
        default: y[0] = y[3] = y_low; y[1] = y[2] = y_high; break;
    }
    const float t = 0.02f;
    vec3 c[4] = { v3(x0, y[0], z0), v3(x1, y[1], z0), v3(x1, y[2], z1), v3(x0, y[3], z1) };
    vec3 b[4];
    for (int i = 0; i < 4; i++) {
        b[i] = v3(c[i].x, c[i].y - t, c[i].z);
    }
    vec3 mid = v3((x0 + x1) / 2, (y_high + y_low) / 2 - t / 2, (z0 + z1) / 2);
    mesh_quad_out(m, c[0], c[1], c[2], c[3], v3(mid.x, mid.y - 1, mid.z), roof);
    mesh_quad_out(m, b[0], b[1], b[2], b[3], v3(mid.x, mid.y + 1, mid.z), color_scale(roof, 0.6f));
    color_t edge = color_scale(roof, 0.7f);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        mesh_quad_out(m, c[i], c[j], b[j], b[i], mid, edge);
    }
}

/** Entablature, cornice and a gable roof with pediments; returns the top */
static float pediment_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float band, float rise, int axis,
    color_t roof, color_t stone)
{
    color_t shade = color_scale(stone, 0.88f);
    box_faces(m, x0, y, z0, x1, y + band, z1, shade, stone, FACES_ALL);
    box_faces(m, x0 - 0.025f, y + band, z0 - 0.025f, x1 + 0.025f, y + band + 0.025f, z1 + 0.025f, stone, stone,
        FACES_ALL | TOP_FACE);
    int old = mesh_set_detail(m, 1);
    box_faces(m, x0 - 0.004f, y + band * 0.45f, z0 - 0.004f, x1 + 0.004f, y + band * 0.55f, z1 + 0.004f,
        color_scale(stone, 0.8f), stone, FACES_ALL);
    mesh_set_detail(m, old);
    float yb = y + band + 0.025f;
    float top = shape_roof(m, x0 - 0.01f, z0 - 0.01f, x1 + 0.01f, z1 + 0.01f, yb, rise,
        axis ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.03f, roof, stone);
    old = mesh_set_detail(m, 1);
    color_t dark = color_scale(stone, 0.78f);
    for (int end = 0; end < 2; end++) {
        float inset = 0.035f;
        vec3 a, b, c, out;
        if (axis == 0) {
            float x = end ? x1 + 0.004f : x0 - 0.004f, zm = (z0 + z1) / 2, half = (z1 - z0) / 2 - inset * 2;
            a = v3(x, yb + 0.012f, zm - half);
            b = v3(x, yb + 0.012f, zm + half);
            c = v3(x, yb + rise - inset * 1.5f, zm);
            out = v3(end ? x + 1 : x - 1, yb, zm);
        } else {
            float z = end ? z1 + 0.004f : z0 - 0.004f, xm = (x0 + x1) / 2, half = (x1 - x0) / 2 - inset * 2;
            a = v3(xm - half, yb + 0.012f, z);
            b = v3(xm + half, yb + 0.012f, z);
            c = v3(xm, yb + rise - inset * 1.5f, z);
            out = v3(xm, yb, end ? z + 1 : z - 1);
        }
        mesh_tri_out(m, a, b, c, v3_sub(v3_scale(c, 2), out), dark);
    }
    mesh_set_detail(m, old);
    return top;
}

/** Small seated or standing person (detail) */
static void person(mesh *m, float x, float z, float y, float h, color_t tunic)
{
    float pr[] = { h * 0.17f, h * 0.15f, h * 0.1f, h * 0.05f };
    float ph[] = { 0, h * 0.4f, h * 0.68f, h * 0.74f };
    shape_lathe(m, x, y, z, pr, ph, 4, 5, tunic, 0);
    float hr[] = { 0.0f, h * 0.085f, 0.0f };
    float hh[] = { 0.0f, h * 0.08f, h * 0.2f };
    shape_lathe(m, x, y + h * 0.72f, z, hr, hh, 3, 5, SKIN, 0);
}

// ---------------------------------------------------------------------------------------------
// Military parts

#define WALL_STONE 0x948d80
#define GROUND_EARTH 0xa48c64
#define TENT_LEATHER 0xb89a6a
#define HAY 0xd2b45a
#define LEATHER 0x8a5a32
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

/** Arrow slit on a wall: dark slot in a light stone surround */
static void slit(mesh *m, float x, float z, int face, float y, float h)
{
    wquad(m, x, z, face, -0.011f, 0.011f, y, y + h, 0.004f, OPENING);
    int old = mesh_set_detail(m, 1);
    wquad(m, x, z, face, -0.024f, 0.024f, y - 0.016f, y + h + 0.016f, 0.002f, 0xb4ac9c);
    mesh_set_detail(m, old);
}

/** Flag on a pole, the cloth towards +x */
static void flag(mesh *m, float x, float z, float y, float h, color_t cloth)
{
    beam(m, v3(x, y, z), v3(x, y + h, z), 0.006f, WOOD_DARK);
    float top = y + h - 0.01f, bottom = top - h * 0.3f, w = h * 0.4f;
    vec3 a = v3(x, bottom, z), b = v3(x + w * 0.5f, bottom - 0.01f, z + 0.015f), c = v3(x + w, bottom + 0.008f, z);
    vec3 d = v3(x + w, top, z), e = v3(x + w * 0.5f, top - 0.006f, z + 0.015f), f = v3(x, top, z);
    vec3 front = v3(x + w / 2, (top + bottom) / 2, z - 1), back = v3(x + w / 2, (top + bottom) / 2, z + 1);
    mesh_quad_out(m, a, b, e, f, back, cloth);
    mesh_quad_out(m, b, c, d, e, back, cloth);
    mesh_quad_out(m, a, b, e, f, front, color_scale(cloth, 0.8f));
    mesh_quad_out(m, b, c, d, e, front, color_scale(cloth, 0.8f));
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x, z, 0.01f, 0.01f, y + h, y + h + 0.02f, GOLD, GOLD);
    mesh_set_detail(m, old);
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

/** Square tower with a hipped roof: stone with arrow slits, or timber on posts */
static void fort_tower(mesh *m, float x0, float z0, float x1, float z1, float h, int wooden, color_t stone,
    color_t roof)
{
    if (wooden) {
        float p = 0.018f;
        for (int i = 0; i < 4; i++) {
            float x = i & 1 ? x1 - p : x0 + p, z = i & 2 ? z1 - p : z0 + p;
            mesh_box_c(m, x, z, p, p, 0, h, WOOD_DARK, WOOD);
        }
        float py = h * 0.62f;
        box_faces(m, x0 - 0.02f, py, z0 - 0.02f, x1 + 0.02f, py + 0.03f, z1 + 0.02f, WOOD_DARK, WOOD,
            FACES_ALL | TOP_FACE);
        shape_low_wall(m, x0 - 0.02f, z0 - 0.02f, x1 + 0.02f, z1 + 0.02f, py + 0.03f, 0.08f, 0.014f, WOOD);
        shape_roof(m, x0, z0, x1, z1, h, 0.13f, SHAPE_ROOF_HIP, 0.035f, THATCH, WOOD);
        int old = mesh_set_detail(m, 1);
        for (int f = 0; f < 4; f++) {
            vec3 a = f & 1 ? v3(f == 1 ? x1 : x0, 0.03f, z0 + p) : v3(x0 + p, 0.03f, f == 0 ? z0 : z1);
            vec3 b = f & 1 ? v3(a.x, py, z1 - p) : v3(x1 - p, py, a.z);
            beam(m, a, b, 0.006f, WOOD_DARK);
        }
        mesh_set_detail(m, old);
        return;
    }
    box_faces(m, x0, 0, z0, x1, h, z1, stone, stone, FACES_ALL);
    box_faces(m, x0 - 0.01f, 0, z0 - 0.01f, x1 + 0.01f, 0.06f, z1 + 0.01f, PLINTH, PLINTH, FACES_ALL);
    float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
    for (int f = 0; f < 4; f++) {
        vec3 n = face_n(f);
        float fx = f & 1 ? (n.x > 0 ? x1 : x0) : cx, fz = f & 1 ? cz : (n.z > 0 ? z1 : z0);
        slit(m, fx, fz, f, h * 0.35f, 0.09f);
        win(m, fx, fz, h * 0.68f, 0.05f, 0.09f, f, 1, 0xb8b0a0, 0);
    }
    int old = mesh_set_detail(m, 1);
    box_faces(m, x0 - 0.012f, h - 0.035f, z0 - 0.012f, x1 + 0.012f, h - 0.012f, z1 + 0.012f,
        color_scale(stone, 1.08f), stone, FACES_ALL);
    mesh_set_detail(m, old);
    shape_roof(m, x0, z0, x1, z1, h, 0.16f, SHAPE_ROOF_HIP, 0.04f, roof, stone);
}

/** Roman tent: low walls and a ridge roof, door at the +z end (ridge_z) or +x end */
static void tent(mesh *m, float cx, float cz, float w, float d, float h, int ridge_z, color_t cloth)
{
    float hw = (ridge_z ? w : d) / 2, hd = (ridge_z ? d : w) / 2;
    float wall = h * 0.3f;
    box_faces(m, cx - hw, 0, cz - hd, cx + hw, wall, cz + hd, color_scale(cloth, 0.88f), cloth, FACES_ALL);
    mesh_gable_roof(m, cx - hw - 0.012f * ridge_z, cz - hd - 0.012f * (1 - ridge_z), cx + hw + 0.012f * ridge_z,
        cz + hd + 0.012f * (1 - ridge_z), wall, h - wall, ridge_z ? 1 : 0, cloth, color_scale(cloth, 0.93f));
    int old = mesh_set_detail(m, 1);
    vec3 a, b, c, out;
    if (ridge_z) {
        float z = cz + hd + 0.003f;
        a = v3(cx - hw * 0.4f, 0, z); b = v3(cx + hw * 0.4f, 0, z); c = v3(cx, h * 0.75f, z);
        out = v3(cx, 0, z + 1);
        beam(m, v3(cx, h, cz - hd), v3(cx, 0, cz - hd - 0.06f), 0.003f, 0xc8b488);
        beam(m, v3(cx, h, cz + hd), v3(cx, 0, cz + hd + 0.06f), 0.003f, 0xc8b488);
    } else {
        float x = cx + hw + 0.003f;
        a = v3(x, 0, cz - hd * 0.4f); b = v3(x, 0, cz + hd * 0.4f); c = v3(x, h * 0.75f, cz);
        out = v3(x + 1, 0, cz);
        beam(m, v3(cx - hw, h, cz), v3(cx - hw - 0.06f, 0, cz), 0.003f, 0xc8b488);
        beam(m, v3(cx + hw, h, cz), v3(cx + hw + 0.06f, 0, cz), 0.003f, 0xc8b488);
    }
    mesh_tri_out(m, a, b, c, v3_sub(v3_scale(c, 2), out), 0x3a2c20);
    mesh_set_detail(m, old);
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

/** Rack of spears and shields leaning on it */
static void weapon_rack(mesh *m, float x0, float x1, float z, color_t shield)
{
    int old = mesh_set_detail(m, 1);
    beam(m, v3(x0, 0, z), v3(x0, 0.14f, z), 0.006f, WOOD_DARK);
    beam(m, v3(x1, 0, z), v3(x1, 0.14f, z), 0.006f, WOOD_DARK);
    beam(m, v3(x0, 0.13f, z), v3(x1, 0.13f, z), 0.005f, WOOD_DARK);
    int n = (int) ((x1 - x0) / 0.07f);
    for (int i = 0; i < n; i++) {
        float x = x0 + 0.035f + 0.07f * i;
        beam(m, v3(x, 0, z + 0.05f), v3(x, 0.22f, z - 0.01f), 0.003f, WOOD);
        mesh_pyramid(m, x - 0.005f, z - 0.016f, x + 0.005f, z - 0.006f, 0.215f, 0.04f, IRON);
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < 2; i++) {
        float x = x0 + (x1 - x0) * (i ? 0.72f : 0.28f);
        mesh_box(m, x - 0.032f, 0, z - 0.03f, x + 0.032f, 0.11f, z - 0.018f, color_scale(shield, 0.85f), shield);
        old = mesh_set_detail(m, 1);
        mesh_box_c(m, x, z - 0.034f, 0.01f, 0.004f, 0.045f, 0.065f, GOLD, GOLD);
        mesh_set_detail(m, old);
    }
}

/** Wooden post with a straw dummy */
static void dummy(mesh *m, float x, float z, int straw)
{
    beam(m, v3(x, 0, z), v3(x, straw ? 0.2f : 0.17f, z), 0.014f, WOOD);
    if (straw) {
        int old = mesh_set_detail(m, 1);
        mesh_box_c(m, x, z, 0.028f, 0.022f, 0.09f, 0.17f, HAY, color_scale(HAY, 1.1f));
        beam(m, v3(x - 0.06f, 0.15f, z), v3(x + 0.06f, 0.15f, z), 0.006f, WOOD);
        mesh_box_c(m, x, z, 0.016f, 0.016f, 0.17f, 0.21f, HAY, color_scale(HAY, 1.1f));
        mesh_box(m, x - 0.03f, 0.08f, z + 0.026f, x + 0.03f, 0.16f, z + 0.034f, LEGION_RED, LEGION_RED);
        mesh_set_detail(m, old);
    }
}

/** Archery target facing -x */
static void target(mesh *m, float x, float z)
{
    beam(m, v3(x + 0.03f, 0, z - 0.05f), v3(x, 0.16f, z), 0.006f, WOOD_DARK);
    beam(m, v3(x + 0.03f, 0, z + 0.05f), v3(x, 0.16f, z), 0.006f, WOOD_DARK);
    hcyl(m, 0, x - 0.012f, x, 0.13f, z, 0.07f, 8, HAY, 0xd8c8a0);
    int old = mesh_set_detail(m, 1);
    wquad(m, x - 0.012f, z, FACE_WEST, -0.045f, 0.045f, 0.085f, 0.175f, 0.002f, LEGION_RED);
    wquad(m, x - 0.012f, z, FACE_WEST, -0.018f, 0.018f, 0.112f, 0.148f, 0.004f, GOLD);
    mesh_set_detail(m, old);
}

/** Simple horse standing along x (detail) */
static void horse(mesh *m, float x, float z, color_t coat)
{
    int old = mesh_set_detail(m, 1);
    mesh_blob(m, x, 0.13f, z, 0.07f, 0.035f, 0.03f, coat);
    for (int i = 0; i < 4; i++) {
        float lx = x + (i & 1 ? 0.045f : -0.045f), lz = z + (i & 2 ? 0.015f : -0.015f);
        beam(m, v3(lx, 0, lz), v3(lx, 0.12f, lz), 0.007f, color_scale(coat, 0.8f));
    }
    beam(m, v3(x + 0.05f, 0.14f, z), v3(x + 0.09f, 0.2f, z), 0.014f, coat);
    beam(m, v3(x + 0.09f, 0.2f, z), v3(x + 0.12f, 0.17f, z), 0.011f, coat);
    beam(m, v3(x - 0.065f, 0.14f, z), v3(x - 0.09f, 0.07f, z), 0.006f, 0x2a2420);
    mesh_set_detail(m, old);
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

/** Stretch of fort wall: stone with merlons on the outer edge, or a palisade of pointed stakes */
static void fort_wall(mesh *m, float x0, float z0, float x1, float z1, int outer, int wooden, color_t stone)
{
    const float h = 0.3f;
    int along_x = (x1 - x0) > (z1 - z0);
    if (wooden) {
        box_faces(m, x0, 0, z0, x1, h, z1, color_scale(WOOD, 0.95f), WOOD_DARK, FACES_ALL | TOP_FACE);
        int old = mesh_set_detail(m, 1);
        float len = along_x ? x1 - x0 : z1 - z0;
        int n = (int) (len / 0.055f);
        float tw = (along_x ? z1 - z0 : x1 - x0) / 2;
        for (int i = 0; i < n; i++) {
            float t = (i + 0.5f) / n;
            float cx = along_x ? x0 + len * t : (x0 + x1) / 2, cz = along_x ? (z0 + z1) / 2 : z0 + len * t;
            float hx = along_x ? 0.0275f : tw, hz = along_x ? tw : 0.0275f;
            mesh_pyramid(m, cx - hx, cz - hz, cx + hx, cz + hz, h, 0.05f, WOOD);
        }
        // walkway on the inside
        vec3 n_out = face_n(outer);
        float ix0 = x0 - n_out.x * 0.05f, iz0 = z0 - n_out.z * 0.05f, ix1 = x1 - n_out.x * 0.05f, iz1 = z1 - n_out.z * 0.05f;
        box_faces(m, fminf(ix0, x0), 0.17f, fminf(iz0, z0), fmaxf(ix1, x1), 0.19f, fmaxf(iz1, z1), WOOD_DARK, WOOD,
            FACES_ALL | TOP_FACE);
        mesh_set_detail(m, old);
        return;
    }
    box_faces(m, x0, 0, z0, x1, h, z1, stone, color_scale(stone, 1.05f), FACES_ALL | TOP_FACE);
    vec3 n = face_n(outer);
    float t = 0.035f;
    float mx0 = n.x > 0 ? x1 - t / 2 : (n.x < 0 ? x0 + t / 2 : x0), mx1 = n.x > 0 ? x1 - t / 2 : (n.x < 0 ? x0 + t / 2 : x1);
    float mz0 = n.z > 0 ? z1 - t / 2 : (n.z < 0 ? z0 + t / 2 : z0), mz1 = n.z > 0 ? z1 - t / 2 : (n.z < 0 ? z0 + t / 2 : z1);
    merlons(m, mx0, mz0, mx1, mz1, h, 0.07f, 0.06f, t, color_scale(stone, 1.05f));
    int old = mesh_set_detail(m, 1);
    float px = fabsf(n.x) * 0.008f, pz = fabsf(n.z) * 0.008f;
    box_faces(m, x0 - px, 0, z0 - pz, x1 + px, 0.05f, z1 + pz, PLINTH, PLINTH, FACES_ALL);
    mesh_set_detail(m, old);
}

static void principia(mesh *m, color_t wall, color_t roof)
{
    mesh_box(m, 0.3f, 0, 0.74f, 1.24f, 0.04f, 2.26f, PLINTH, PAVING);
    walls(m, 0.34f, 0.78f, 1.2f, 2.22f, 0.04f, 0.34f, wall, PLINTH);
    shape_roof(m, 0.34f, 0.78f, 1.2f, 2.22f, 0.38f, 0.2f, SHAPE_ROOF_HIP, 0.035f, roof, wall);
    mesh_box(m, 1.2f, 0, 1.16f, 1.56f, 0.04f, 1.84f, PLINTH, MARBLE_SHADE);
    for (int i = 0; i < 4; i++) {
        col(m, 1.5f, 1.22f + 0.187f * i, 0.04f, 0.38f, 0.024f, MARBLE);
    }
    pediment_roof(m, 1.16f, 1.18f, 1.54f, 1.82f, 0.38f, 0.05f, 0.14f, 0, roof, MARBLE);
    door(m, 1.2f, 1.5f, 0.04f, 0.12f, 0.22f, FACE_EAST, 1, MARBLE, BRONZE);
    for (int i = 0; i < 3; i++) {
        float t = 1.02f + 0.48f * i;
        win(m, 0.34f, t, 0.17f, 0.06f, 0.13f, FACE_WEST, 1, MARBLE, 0);
        win(m, 0.47f + 0.3f * i, 0.78f, 0.17f, 0.06f, 0.13f, FACE_NORTH, 1, MARBLE, 0);
        win(m, 0.47f + 0.3f * i, 2.22f, 0.17f, 0.06f, 0.13f, FACE_SOUTH, 1, MARBLE, 0);
    }
}

/** Long barrack block of the legionaries, doors on the side that faces `door_face` */
static void barrack_row(mesh *m, float x0, float z0, float x1, float z1, int door_face, color_t wall, color_t roof)
{
    walls(m, x0, z0, x1, z1, 0, 0.24f, wall, PLINTH);
    shape_roof(m, x0, z0, x1, z1, 0.24f, 0.12f, SHAPE_ROOF_GABLE_X, 0.03f, roof, wall);
    int n = (int) ((x1 - x0) / 0.25f);
    float zd = door_face == FACE_SOUTH ? z1 : z0, zw = door_face == FACE_SOUTH ? z0 : z1;
    int wface = door_face == FACE_SOUTH ? FACE_NORTH : FACE_SOUTH;
    for (int i = 0; i < n; i++) {
        float x = x0 + (x1 - x0) * (i + 0.5f) / n;
        wquad(m, x, zd, door_face, -0.035f, 0.035f, 0, 0.15f, 0.003f, WOOD_DARK);
        int old = mesh_set_detail(m, 1);
        wbox(m, x, zd, door_face, -0.045f, 0.045f, 0.15f, 0.165f, 0, 0.012f, WOOD_DARK, WOOD);
        mesh_set_detail(m, old);
        if (i & 1) {
            win(m, x, zw, 0.11f, 0.05f, 0.07f, wface, 0, PLASTER_WARM, 0);
        }
    }
}

static void horreum(mesh *m, float x0, float z0, float x1, float z1, color_t wall, color_t roof)
{
    mesh_box(m, x0 - 0.02f, 0, z0 - 0.02f, x1 + 0.02f, 0.07f, z1 + 0.02f, PLINTH, PLINTH);
    walls(m, x0, z0, x1, z1, 0.07f, 0.24f, wall, PLINTH);
    shape_roof(m, x0, z0, x1, z1, 0.31f, 0.12f, SHAPE_ROOF_GABLE_X, 0.03f, roof, wall);
    int n = 4;
    for (int i = 0; i <= n; i++) {
        float x = x0 + 0.02f + (x1 - x0 - 0.04f) * i / n;
        wbox(m, x, z0, FACE_NORTH, -0.018f, 0.018f, 0.07f, 0.27f, 0, 0.03f, color_scale(wall, 0.9f), wall);
        wbox(m, x, z1, FACE_SOUTH, -0.018f, 0.018f, 0.07f, 0.27f, 0, 0.03f, color_scale(wall, 0.9f), wall);
    }
    for (int i = 0; i < n; i++) {
        float x = x0 + 0.02f + (x1 - x0 - 0.04f) * (i + 0.5f) / n;
        wquad(m, x, z1, FACE_SOUTH, -0.012f, 0.012f, 0.2f, 0.26f, 0.003f, OPENING);
    }
    door(m, x1, (z0 + z1) / 2, 0.07f, 0.08f, 0.15f, FACE_EAST, 0, WOOD, WOOD_DARK);
}

static void fabrica(mesh *m, float x0, float z0, float x1, float z1, color_t wall, color_t roof, unsigned int seed)
{
    walls(m, x0, z0, x1, z1, 0, 0.26f, wall, PLINTH);
    shape_roof(m, x0, z0, x1, z1, 0.26f, 0.12f, SHAPE_ROOF_GABLE_X, 0.03f, roof, wall);
    wquad(m, (x0 + x1) / 2, z0, FACE_NORTH, -0.08f, 0.08f, 0, 0.16f, 0.003f, OPENING);
    win(m, x0 + 0.12f, z0, 0.1f, 0.05f, 0.08f, FACE_NORTH, 0, PLASTER_WARM, 0);
    win(m, x1 - 0.12f, z0, 0.1f, 0.05f, 0.08f, FACE_NORTH, 0, PLASTER_WARM, 0);
    mesh_box_c(m, x1 - 0.1f, (z0 + z1) / 2, 0.035f, 0.035f, 0.3f, 0.5f, color_vary(CLAY, seed, 0.05f), 0x2a2420);
    int old = mesh_set_detail(m, 1);
    float sr[] = { 0.025f, 0.05f, 0.04f, 0.0f };
    float sh[] = { 0, 0.035f, 0.08f, 0.1f };
    shape_lathe(m, x1 - 0.1f, 0.51f, (z0 + z1) / 2, sr, sh, 4, 6, 0x8a8682, 0);
    mesh_box(m, x0 + 0.1f, 0, z0 - 0.1f, x0 + 0.18f, 0.06f, z0 - 0.05f, IRON, 0x4a4a50);
    mesh_set_detail(m, old);
}

static void fort_main(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    int kind = fort_kind(b);
    int wooden = kind == FORT_JAVELIN;
    color_t stone = color_vary(WALL_STONE, seed, 0.03f);
    color_t wall = color_vary(PLASTER, seed + 1, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    color_t shield = kind == FORT_JAVELIN ? JAVELIN_BLUE : (kind == FORT_MOUNTED ? MOUNTED_GREEN : LEGION_RED);
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.006f, GROUND_EARTH);
    // walls, corner towers and the gate towards the parade ground in the east
    const float a = INSET, t = 0.1f, c = 0.34f;
    fort_wall(m, a + c, a, 3 - a - c, a + t, FACE_NORTH, wooden, stone);
    fort_wall(m, a + c, 3 - a - t, 3 - a - c, 3 - a, FACE_SOUTH, wooden, stone);
    fort_wall(m, a, a + c, a + t, 3 - a - c, FACE_WEST, wooden, stone);
    fort_wall(m, 3 - a - t, a + c, 3 - a, 0.86f, FACE_EAST, wooden, stone);
    fort_wall(m, 3 - a - t, 2.14f, 3 - a, 3 - a - c, FACE_EAST, wooden, stone);
    float th = wooden ? 0.5f : 0.46f;
    fort_tower(m, a, a, a + c, a + c, th, wooden, stone, roof);
    fort_tower(m, 3 - a - c, a, 3 - a, a + c, th, wooden, stone, roof);
    fort_tower(m, a, 3 - a - c, a + c, 3 - a, th, wooden, stone, roof);
    fort_tower(m, 3 - a - c, 3 - a - c, 3 - a, 3 - a, th, wooden, stone, roof);
    fort_tower(m, 2.58f, 0.84f, 3 - a, 1.2f, th + 0.08f, wooden, stone, roof);
    fort_tower(m, 2.58f, 1.8f, 3 - a, 2.16f, th + 0.08f, wooden, stone, roof);
    if (wooden) {
        box_faces(m, 2.74f, 0.38f, 1.2f, 2.94f, 0.42f, 1.8f, WOOD_DARK, WOOD, FACES_ALL | TOP_FACE);
        shape_low_wall(m, 2.74f, 1.2f, 2.94f, 1.8f, 0.42f, 0.07f, 0.014f, WOOD);
    } else {
        arch_bridge(m, 1.2f, 1.8f, 2.76f, 2.94f, 0.16f, 0.48f, 1, stone);
        merlons(m, 2.92f, 1.2f, 2.92f, 1.8f, 0.48f, 0.07f, 0.06f, 0.035f, color_scale(stone, 1.05f));
        merlons(m, 2.78f, 1.2f, 2.78f, 1.8f, 0.48f, 0.07f, 0.06f, 0.035f, color_scale(stone, 1.05f));
    }
    // open gates
    mesh_box(m, 2.6f, 0, 1.2f, 2.76f, 0.3f, 1.225f, WOOD_DARK, WOOD);
    mesh_box(m, 2.6f, 0, 1.775f, 2.76f, 0.3f, 1.8f, WOOD_DARK, WOOD);
    mesh_flat(m, 2.3f, 1.25f, 2.94f, 1.75f, 0.01f, PAVING);
    // headquarters
    principia(m, wall, roof);
    // the troops' quarters
    if (kind == FORT_LEGION) {
        barrack_row(m, 0.98f, 0.24f, 2.48f, 0.56f, FACE_SOUTH, wall, roof);
        barrack_row(m, 0.98f, 2.44f, 2.48f, 2.76f, FACE_NORTH, wall, roof);
    } else if (kind == FORT_JAVELIN) {
        for (int row = 0; row < 2; row++) {
            for (int i = 0; i < 6; i++) {
                float x = 1.02f + 0.26f * i;
                tent(m, x, row ? 2.5f : 0.34f, 0.19f, 0.26f, 0.2f, 1, color_vary(TENT_LEATHER, seed + (unsigned int) i, 0.06f));
                if (i < 5) {
                    tent(m, x + 0.06f, row ? 2.12f : 0.68f, 0.17f, 0.22f, 0.18f, 1,
                        color_vary(TENT_LEATHER, seed + (unsigned int) (i + 9), 0.06f));
                }
            }
        }
    } else {
        // stables: open sheds with horses, troughs in front
        for (int row = 0; row < 2; row++) {
            float zb = row ? 2.76f : 0.24f, zf = row ? 2.38f : 0.62f;
            int face = row ? FACE_NORTH : FACE_SOUTH;
            box_faces(m, 0.98f, 0, fminf(zb, zb + (row ? -0.05f : 0.05f)), 2.48f, 0.26f,
                fmaxf(zb, zb + (row ? -0.05f : 0.05f)), wall, wall, FACES_ALL | TOP_FACE);
            for (int i = 0; i < 6; i++) {
                mesh_box_c(m, 1.0f + 0.296f * i, zf, 0.015f, 0.015f, 0, 0.22f, WOOD, WOOD);
            }
            shed_roof(m, 0.94f, fminf(zb, zf) - 0.02f, 2.52f, fmaxf(zb, zf) + 0.02f, 0.32f, 0.22f,
                row ? FACE_SOUTH : FACE_NORTH, roof);
            mesh_box(m, 1.1f, 0, row ? zf - 0.12f : zf + 0.08f, 2.36f, 0.05f, row ? zf - 0.08f : zf + 0.12f, WOOD_DARK,
                0x4a78a0);
            for (int i = 0; i < 3; i++) {
                horse(m, 1.2f + 0.5f * i, (zb + zf) / 2, i == 1 ? 0x3a2a20 : 0x7a5032);
            }
            (void) face;
        }
    }
    // granary and workshop, or supply stacks and a haystack
    if (kind == FORT_MOUNTED) {
        float hr[] = { 0.2f, 0.2f, 0.14f, 0.0f };
        float hh[] = { 0, 0.14f, 0.26f, 0.32f };
        shape_lathe(m, 0.6f, 0, 0.44f, hr, hh, 4, 10, HAY, 0);
        for (int i = 0; i < 3; i++) {
            mesh_box(m, 0.3f + 0.15f * i, 0, 2.48f, 0.42f + 0.15f * i, 0.08f, 2.6f, color_scale(HAY, 0.92f), HAY);
        }
        mesh_box(m, 0.36f, 0.08f, 2.5f, 0.48f, 0.16f, 2.6f, color_scale(HAY, 0.92f), HAY);
    } else if (kind == FORT_JAVELIN) {
        for (int i = 0; i < 4; i++) {
            shape_crate(m, 0.32f + 0.12f * (i & 1), 0.3f + 0.12f * (i >> 1), 0, 0.1f, WOOD);
            shape_sack(m, 0.4f + 0.1f * i, 2.6f, 0, 0.09f, CANVAS);
        }
        weapon_rack(m, 0.3f, 0.8f, 2.4f, shield);
    } else {
        horreum(m, 0.24f, 0.24f, 0.86f, 0.6f, wall, roof);
        fabrica(m, 0.24f, 2.42f, 0.86f, 2.76f, wall, roof, seed);
    }
    // standards, altar and weapon racks in the courtyard before the headquarters
    standard(m, 1.78f, 1.36f, 0.86f, kind, shield);
    standard(m, 1.78f, 1.64f, 0.8f, kind == FORT_LEGION ? FORT_JAVELIN : kind, shield);
    mesh_box_c(m, 1.9f, 1.5f, 0.045f, 0.035f, 0, 0.09f, MARBLE_SHADE, MARBLE);
    if (kind != FORT_MOUNTED) {
        weapon_rack(m, 1.7f, 2.2f, 0.84f, shield);
        weapon_rack(m, 1.7f, 2.2f, 2.2f, shield);
    } else {
        weapon_rack(m, 1.7f, 2.2f, 0.9f, shield);
    }
}

static void fort_ground(mesh *m, const building *b)
{
    int size = b->size > 0 ? b->size : 4;
    int kind = FORT_LEGION;
    if (b->prev_part_building_id > 0) {
        kind = fort_kind(building_get(b->prev_part_building_id));
    }
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    float s = (float) size;
    mesh_flat(m, INSET, INSET, s - INSET, s - INSET, 0.012f, 0x9a8460);
    // tents along the north edge
    color_t cloth = kind == FORT_JAVELIN ? 0xc8b48a : TENT_LEATHER;
    int tents = (int) (s / 0.55f);
    for (int i = 0; i < tents; i++) {
        float x = 0.35f + (s - 0.7f) * i / (tents > 1 ? tents - 1 : 1);
        tent(m, x, 0.32f, 0.24f, 0.32f, 0.24f, 1, color_vary(cloth, seed + (unsigned int) i, 0.06f));
        if (i < tents - 1) {
            int old = mesh_set_detail(m, 1);
            float sx = x + (s - 0.7f) / (tents > 1 ? tents - 1 : 1) / 2;
            for (int k = 0; k < 3; k++) {
                float ang = 2 * PI_F * k / 3;
                beam(m, v3(sx + cosf(ang) * 0.05f, 0, 0.3f + sinf(ang) * 0.05f), v3(sx, 0.24f, 0.3f), 0.004f, WOOD);
            }
            mesh_set_detail(m, old);
        }
    }
    // tribunal with standards on the east edge
    float tz = s / 2;
    color_t banner_cloth = kind == FORT_JAVELIN ? JAVELIN_BLUE : (kind == FORT_MOUNTED ? MOUNTED_GREEN : LEGION_RED);
    mesh_box(m, s - 0.5f, 0, tz - 0.42f, s - 0.1f, 0.08f, tz + 0.42f, color_scale(WALL_STONE, 0.95f), PAVING);
    shape_stairs(m, s - 0.64f, tz - 0.2f, s - 0.5f, tz + 0.2f, 0, 0.08f, FACE_WEST, 2, WALL_STONE);
    flag(m, s - 0.42f, tz - 0.36f, 0.08f, 0.2f, banner_cloth);
    flag(m, s - 0.42f, tz + 0.36f, 0.08f, 0.2f, banner_cloth);
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, s - 0.26f, tz, 0.035f, 0.03f, 0.08f, 0.14f, GOLD, 0x8a2a2a);
    person(m, s - 0.3f, tz, 0.08f, 0.2f, banner_cloth);
    mesh_set_detail(m, old);
    // training posts along the south edge and racks in the west corners
    int posts = (int) (s / 0.55f);
    for (int i = 0; i < posts; i++) {
        float x = 0.4f + (s - 0.8f) * i / (posts > 1 ? posts - 1 : 1);
        dummy(m, x, s - 0.25f, i & 1);
    }
    weapon_rack(m, 0.15f, 0.55f, s - 0.7f, banner_cloth);
    // corner stones
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? s - INSET - 0.05f : INSET + 0.05f, z = i & 2 ? s - INSET - 0.05f : INSET + 0.05f;
        mesh_box_c(m, x, z, 0.04f, 0.04f, 0, 0.08f, WALL_STONE, color_scale(WALL_STONE, 1.1f));
    }
}

// ---------------------------------------------------------------------------------------------
// Gatehouse and tower

static void gatehouse(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    color_t stone = color_vary(WALL_STONE, seed, 0.03f);
    color_t light = color_scale(stone, 1.1f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    const float h = 0.9f;
    // two towers on both sides of the passage, which runs along z
    for (int side = 0; side < 2; side++) {
        float x0 = side ? 1.38f : 0.08f, x1 = side ? 1.92f : 0.62f;
        const float z0 = 0.14f, z1 = 1.86f;
        int outer = side ? FACE_EAST : FACE_WEST, inner = side ? FACE_WEST : FACE_EAST;
        float xo = side ? x1 : x0, xi = side ? x0 : x1, xc = (x0 + x1) / 2;
        box_faces(m, x0, 0, z0, x1, h, z1, stone, stone, FACES_ALL);
        box_faces(m, x0 - 0.015f, 0, z0 - 0.015f, x1 + 0.015f, 0.08f, z1 + 0.015f, PLINTH, PLINTH, FACES_ALL);
        box_faces(m, x0 - 0.01f, 0.44f, z0 - 0.01f, x1 + 0.01f, 0.465f, z1 + 0.01f, light, light, FACES_ALL);
        // parapet with merlons on the outer sides, floor
        box_faces(m, x0 - 0.03f, h, z0 - 0.03f, x1 + 0.03f, h + 0.05f, z1 + 0.03f, light, light, FACES_ALL);
        mesh_flat(m, x0 - 0.03f, z0 - 0.03f, x1 + 0.03f, z1 + 0.03f, h + 0.05f, PAVING);
        float mo = side ? x1 : x0;
        merlons(m, mo, z0 - 0.01f, mo, z1 + 0.01f, h + 0.05f, 0.08f, 0.1f, 0.05f, light);
        merlons(m, x0, z0 - 0.005f, x1, z0 - 0.005f, h + 0.05f, 0.08f, 0.1f, 0.05f, light);
        merlons(m, x0, z1 + 0.005f, x1, z1 + 0.005f, h + 0.05f, 0.08f, 0.1f, 0.05f, light);
        // arrow slits and windows
        slit(m, xo, 0.5f, outer, 0.2f, 0.11f);
        slit(m, xo, 1.5f, outer, 0.2f, 0.11f);
        slit(m, xo, 0.75f, outer, 0.58f, 0.11f);
        slit(m, xo, 1.25f, outer, 0.58f, 0.11f);
        slit(m, xi, 0.3f, inner, 0.58f, 0.1f);
        slit(m, xi, 1.7f, inner, 0.58f, 0.1f);
        win(m, xc, z0, 0.58f, 0.07f, 0.14f, FACE_NORTH, 1, light, 0);
        win(m, xc, z1, 0.58f, 0.07f, 0.14f, FACE_SOUTH, 1, light, 0);
        slit(m, xc, z0, FACE_NORTH, 0.2f, 0.11f);
        slit(m, xc, z1, FACE_SOUTH, 0.2f, 0.11f);
        // small roofed lookout on the platform, with a banner
        float py = h + 0.05f;
        for (int i = 0; i < 4; i++) {
            mesh_box_c(m, xc + (i & 1 ? 0.13f : -0.13f), (i & 2 ? 1.22f : 0.78f), 0.016f, 0.016f, py, py + 0.18f,
                light, light);
        }
        shape_roof(m, xc - 0.15f, 0.76f, xc + 0.15f, 1.24f, py + 0.18f, 0.13f, SHAPE_ROOF_HIP, 0.04f, roof, stone);
        flag(m, xc - 0.07f, side ? 1.62f : 0.38f, py, 0.36f, RED_CLOTH);
    }
    // arch over the passage carrying the wall walk
    arch_bridge(m, 0.62f, 1.38f, 0.6f, 1.4f, 0.32f, 0.76f, 0, stone);
    merlons(m, 0.62f, 0.62f, 1.38f, 0.62f, 0.76f, 0.08f, 0.08f, 0.04f, light);
    merlons(m, 0.62f, 1.38f, 1.38f, 1.38f, 0.76f, 0.08f, 0.08f, 0.04f, light);
    // gates opened against the towers
    mesh_box(m, 0.62f, 0, 0.62f, 0.645f, 0.4f, 0.98f, WOOD_DARK, WOOD);
    mesh_box(m, 1.355f, 0, 0.62f, 1.38f, 0.4f, 0.98f, WOOD_DARK, WOOD);
}

static void tower(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    color_t stone = color_vary(WALL_STONE, seed, 0.03f);
    color_t light = color_scale(stone, 1.1f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    const float x0 = 0.12f, x1 = 1.88f, h = 1.04f;
    box_faces(m, x0 - 0.06f, 0, x0 - 0.06f, x1 + 0.06f, 0.07f, x1 + 0.06f, PLINTH, PLINTH, FACES_ALL | TOP_FACE);
    box_faces(m, x0 - 0.03f, 0.07f, x0 - 0.03f, x1 + 0.03f, 0.14f, x1 + 0.03f, stone, stone, FACES_ALL | TOP_FACE);
    box_faces(m, x0, 0.14f, x0, x1, h, x1, stone, stone, FACES_ALL);
    box_faces(m, x0 - 0.01f, 0.5f, x0 - 0.01f, x1 + 0.01f, 0.525f, x1 + 0.01f, light, light, FACES_ALL);
    for (int f = 0; f < 4; f++) {
        vec3 n = face_n(f);
        float fx = 1.0f + n.x * (x1 - 1.0f), fz = 1.0f + n.z * (x1 - 1.0f);
        for (int i = 0; i < 2; i++) {
            float sx = fx - n.z * (i ? 0.45f : -0.45f), sz = fz + n.x * (i ? 0.45f : -0.45f);
            slit(m, sx, sz, f, 0.26f, 0.12f);
        }
        for (int i = 0; i < 3; i++) {
            float o = -0.55f + 0.55f * i;
            slit(m, fx - n.z * o, fz + n.x * o, f, 0.66f, 0.12f);
        }
    }
    door(m, 1.0f, x1, 0.14f, 0.12f, 0.22f, FACE_SOUTH, 1, light, WOOD_DARK);
    int old = mesh_set_detail(m, 1);
    // quoins and corbels under the parapet
    for (int i = 0; i < 4; i++) {
        float cx = i & 1 ? x1 : x0, cz = i & 2 ? x1 : x0;
        for (int k = 0; k < 3; k++) {
            float y = 0.2f + 0.28f * k;
            float w = k & 1 ? 0.06f : 0.1f;
            float bx0 = cx > 1 ? cx - w : cx - 0.006f, bx1 = cx > 1 ? cx + 0.006f : cx + w;
            float bz0 = cz > 1 ? cz - (0.16f - w) : cz - 0.006f, bz1 = cz > 1 ? cz + 0.006f : cz + (0.16f - w);
            box_faces(m, bx0, y, bz0, bx1, y + 0.1f, bz1, light, light,
                (cx > 1 ? FACES_EAST : FACES_WEST) | (cz > 1 ? FACES_SOUTH : FACES_NORTH) | TOP_FACE);
        }
    }
    for (int f = 0; f < 4; f++) {
        vec3 n = face_n(f);
        float fx = 1.0f + n.x * (x1 - 1.0f), fz = 1.0f + n.z * (x1 - 1.0f);
        for (int i = 0; i < 3; i++) {
            float o = -0.6f + 0.6f * i;
            wbox(m, fx - n.z * o, fz + n.x * o, f, -0.025f, 0.025f, h - 0.06f, h, 0, 0.04f, light, light);
        }
    }
    mesh_set_detail(m, old);
    // overhanging parapet with merlons, platform
    shape_low_wall(m, x0 - 0.04f, x0 - 0.04f, x1 + 0.04f, x1 + 0.04f, h, 0.06f, 0.1f, light);
    mesh_flat(m, x0 + 0.06f, x0 + 0.06f, x1 - 0.06f, x1 - 0.06f, h + 0.01f, PAVING);
    merlons(m, x0 - 0.01f, x0 + 0.0f, x0 - 0.01f, x1 - 0.0f, h + 0.06f, 0.08f, 0.1f, 0.06f, light);
    merlons(m, x1 + 0.01f, x0 + 0.0f, x1 + 0.01f, x1 - 0.0f, h + 0.06f, 0.08f, 0.1f, 0.06f, light);
    merlons(m, x0 + 0.1f, x0 - 0.01f, x1 - 0.1f, x0 - 0.01f, h + 0.06f, 0.08f, 0.1f, 0.06f, light);
    merlons(m, x0 + 0.1f, x1 + 0.01f, x1 - 0.1f, x1 + 0.01f, h + 0.06f, 0.08f, 0.1f, 0.06f, light);
    // guard room with a tiled roof, banner and a ballista
    const float g0 = 1.2f, g1 = 1.68f, py = h + 0.01f;
    box_faces(m, g0, py, g0, g1, py + 0.24f, g1, stone, stone, FACES_ALL);
    shape_roof(m, g0, g0, g1, g1, py + 0.24f, 0.14f, SHAPE_ROOF_HIP, 0.04f, roof, stone);
    door(m, g0, 1.44f, py, 0.08f, 0.16f, FACE_WEST, 1, light, WOOD_DARK);
    win(m, 1.44f, g0, py + 0.08f, 0.05f, 0.08f, FACE_NORTH, 1, light, 0);
    flag(m, 0.4f, 0.4f, py, 0.5f, RED_CLOTH);
    old = mesh_set_detail(m, 1);
    mesh_box_c(m, 0.75f, 0.85f, 0.03f, 0.03f, py, py + 0.1f, WOOD_DARK, WOOD);
    beam(m, v3(0.65f, py + 0.12f, 0.75f), v3(0.86f, py + 0.12f, 0.96f), 0.012f, WOOD);
    beam(m, v3(0.76f, py + 0.12f, 0.6f), v3(0.82f, py + 0.13f, 0.82f), 0.01f, WOOD_DARK);
    beam(m, v3(0.82f, py + 0.13f, 0.82f), v3(0.97f, py + 0.12f, 0.75f), 0.01f, WOOD_DARK);
    beam(m, v3(0.76f, py + 0.12f, 0.6f), v3(0.97f, py + 0.12f, 0.75f), 0.003f, 0xc8b488);
    person(m, 0.55f, 0.95f, py, 0.2f, LEGION_RED);
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Military academy and barracks

static void military_academy(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER, seed, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    const float base = 0.04f;
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.006f, SAND);
    // hall of the officers along the north, two storeys
    mesh_box(m, 0.08f, 0, 0.08f, 2.92f, base, 1.12f, PLINTH, PAVING);
    walls(m, 0.12f, 0.12f, 2.88f, 0.86f, base, 0.54f, wall, PLINTH);
    shape_roof(m, 0.12f, 0.12f, 2.88f, 0.86f, base + 0.54f, 0.24f, SHAPE_ROOF_GABLE_X, 0.04f, roof, wall);
    for (int i = 0; i < 5; i++) {
        float x = 0.4f + 0.55f * i;
        win(m, x, 0.12f, base + 0.08f, 0.06f, 0.12f, FACE_NORTH, 0, PLASTER_WARM, 0);
        win(m, x, 0.12f, base + 0.34f, 0.06f, 0.12f, FACE_NORTH, 1, PLASTER_WARM, 0);
        win(m, x + 0.27f, 0.86f, base + 0.34f, 0.06f, 0.12f, FACE_SOUTH, 1, PLASTER_WARM, 0);
    }
    win(m, 2.88f, 0.49f, base + 0.08f, 0.06f, 0.12f, FACE_EAST, 0, PLASTER_WARM, 0);
    win(m, 2.88f, 0.49f, base + 0.34f, 0.06f, 0.12f, FACE_EAST, 1, PLASTER_WARM, 0);
    door(m, 1.5f, 0.86f, base, 0.12f, 0.22f, FACE_SOUTH, 1, MARBLE, WOOD_DARK);
    // colonnade along the yard
    for (int i = 0; i < 6; i++) {
        col(m, 0.98f + 0.37f * i, 1.06f, base, base + 0.3f, 0.024f, MARBLE);
    }
    mesh_box(m, 0.92f, base + 0.3f, 1.03f, 2.88f, base + 0.33f, 1.09f, MARBLE_SHADE, MARBLE);
    shed_roof(m, 0.86f, 0.86f, 2.9f, 1.12f, base + 0.4f, base + 0.34f, FACE_NORTH, roof);
    // west wing
    walls(m, 0.12f, 0.86f, 0.84f, 2.5f, 0, 0.42f, wall, PLINTH);
    shape_roof(m, 0.12f, 0.86f, 0.84f, 2.5f, 0.42f, 0.2f, SHAPE_ROOF_GABLE_Z, 0.04f, roof, wall);
    door(m, 0.84f, 1.9f, 0, 0.1f, 0.19f, FACE_EAST, 0, MARBLE, WOOD_DARK);
    win(m, 0.84f, 1.4f, 0.14f, 0.06f, 0.12f, FACE_EAST, 0, PLASTER_WARM, 0);
    win(m, 0.84f, 2.25f, 0.14f, 0.06f, 0.12f, FACE_EAST, 0, PLASTER_WARM, 0);
    win(m, 0.12f, 1.3f, 0.14f, 0.06f, 0.12f, FACE_WEST, 0, PLASTER_WARM, 0);
    win(m, 0.12f, 2.05f, 0.14f, 0.06f, 0.12f, FACE_WEST, 0, PLASTER_WARM, 0);
    win(m, 0.48f, 2.5f, 0.14f, 0.06f, 0.12f, FACE_SOUTH, 0, PLASTER_WARM, 0);
    // training yard: posts, dummies, targets, a vaulting horse and racks
    for (int r = 0; r < 2; r++) {
        for (int i = 0; i < 4; i++) {
            dummy(m, 1.15f + 0.3f * i, 1.5f + 0.4f * r, (i + r) & 1);
        }
    }
    target(m, 2.75f, 1.55f);
    target(m, 2.75f, 2.0f);
    mesh_box(m, 1.3f, 0.1f, 2.43f, 1.6f, 0.15f, 2.53f, LEATHER, color_scale(LEATHER, 1.1f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        beam(m, v3(1.33f + 0.24f * (i & 1), 0, 2.45f + 0.06f * (i >> 1)), v3(1.33f + 0.24f * (i & 1), 0.1f,
            2.45f + 0.06f * (i >> 1)), 0.008f, WOOD_DARK);
    }
    person(m, 1.62f, 1.72f, 0, 0.2f, LEGION_RED);
    person(m, 2.3f, 1.8f, 0, 0.2f, 0xb0a080);
    mesh_set_detail(m, old);
    weapon_rack(m, 1.9f, 2.4f, 1.32f, LEGION_RED);
    // wall around the yard with a gate and banners
    mesh_box(m, 0.84f, 0, 2.84f, 2.0f, 0.16f, 2.92f, wall, PLASTER_WARM);
    mesh_box(m, 2.84f, 0, 1.12f, 2.92f, 0.16f, 2.3f, wall, PLASTER_WARM);
    mesh_box_c(m, 2.04f, 2.88f, 0.05f, 0.05f, 0, 0.3f, PLINTH, PLASTER_WARM);
    mesh_box_c(m, 2.88f, 2.34f, 0.05f, 0.05f, 0, 0.3f, PLINTH, PLASTER_WARM);
    flag(m, 2.04f, 2.88f, 0.3f, 0.42f, RED_CLOTH);
    flag(m, 2.6f, 2.34f, 0, 0.62f, RED_CLOTH);
    int old2 = mesh_set_detail(m, 1);
    wbox(m, 2.92f, 2.34f, FACE_EAST, -0.03f, 0.03f, 0.1f, 0.28f, 0, 0.006f, RED_CLOTH, RED_CLOTH);
    mesh_set_detail(m, old2);
}

static void barracks(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER_WARM, seed, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.006f, GROUND_EARTH);
    // north and west blocks
    walls(m, 0.1f, 0.1f, 2.9f, 0.82f, 0, 0.42f, wall, PLINTH);
    shape_roof(m, 0.1f, 0.1f, 2.9f, 0.82f, 0.42f, 0.24f, SHAPE_ROOF_GABLE_X, 0.04f, roof, wall);
    walls(m, 0.1f, 0.82f, 0.82f, 2.9f, 0, 0.42f, wall, PLINTH);
    shape_roof(m, 0.1f, 0.82f, 0.82f, 2.9f, 0.42f, 0.24f, SHAPE_ROOF_GABLE_Z, 0.04f, roof, wall);
    for (int i = 0; i < 6; i++) {
        win(m, 0.33f + 0.45f * i, 0.1f, 0.18f, 0.06f, 0.1f, FACE_NORTH, 0, PLASTER, 0);
        win(m, 0.1f, 0.33f + 0.45f * i, 0.18f, 0.06f, 0.1f, FACE_WEST, 0, PLASTER, 0);
    }
    win(m, 2.9f, 0.46f, 0.18f, 0.06f, 0.1f, FACE_EAST, 0, PLASTER, WOOD);
    win(m, 0.46f, 2.9f, 0.18f, 0.06f, 0.1f, FACE_SOUTH, 0, PLASTER, WOOD);
    // verandas on wooden posts with doors to the rooms
    for (int i = 0; i < 5; i++) {
        float t = 1.08f + 0.43f * i;
        mesh_box_c(m, t, 1.03f, 0.016f, 0.016f, 0, 0.3f, WOOD, WOOD);
        mesh_box_c(m, 1.03f, t, 0.016f, 0.016f, 0, 0.3f, WOOD, WOOD);
        if (i < 4) {
            float d = t + 0.215f;
            wquad(m, d, 0.82f, FACE_SOUTH, -0.04f, 0.04f, 0, 0.17f, 0.003f, WOOD_DARK);
            wquad(m, 0.82f, d, FACE_EAST, -0.04f, 0.04f, 0, 0.17f, 0.003f, WOOD_DARK);
            int old = mesh_set_detail(m, 1);
            wbox(m, d, 0.82f, FACE_SOUTH, -0.05f, 0.05f, 0.17f, 0.186f, 0, 0.012f, WOOD_DARK, WOOD);
            wbox(m, 0.82f, d, FACE_EAST, -0.05f, 0.05f, 0.17f, 0.186f, 0, 0.012f, WOOD_DARK, WOOD);
            mesh_set_detail(m, old);
        }
    }
    shed_roof(m, 0.82f, 0.82f, 2.9f, 1.06f, 0.39f, 0.31f, FACE_NORTH, roof);
    shed_roof(m, 0.82f, 1.06f, 1.06f, 2.9f, 0.39f, 0.31f, FACE_WEST, roof);
    // yard: well and trough, racks, supplies, a hearth with a cauldron
    float wr[] = { 0.1f, 0.1f, 0.075f, 0.075f };
    float wh[] = { 0, 0.12f, 0.12f, 0.06f };
    shape_lathe(m, 1.75f, 0, 1.75f, wr, wh, 4, 8, WALL_STONE, 0);
    mesh_flat(m, 1.68f, 1.68f, 1.82f, 1.82f, 0.07f, 0x1e2a3a);
    shape_pool(m, 1.9f, 1.68f, 2.3f, 1.82f, 0, 0.07f, WALL_STONE, WATER);
    weapon_rack(m, 1.3f, 1.9f, 1.28f, LEGION_RED);
    weapon_rack(m, 2.1f, 2.7f, 1.28f, LEGION_RED);
    mesh_box_c(m, 1.3f, 2.6f, 0.05f, 0.05f, 0, 0.1f, WOOD_DARK, WOOD);
    mesh_box_c(m, 1.42f, 2.64f, 0.045f, 0.045f, 0, 0.09f, WOOD_DARK, WOOD);
    mesh_box_c(m, 1.33f, 2.62f, 0.04f, 0.04f, 0.1f, 0.18f, WOOD_DARK, WOOD);
    shape_sack(m, 1.56f, 2.66f, 0, 0.09f, CANVAS);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float ang = 2 * PI_F * i / 5;
        mesh_box_c(m, 2.3f + cosf(ang) * 0.07f, 2.3f + sinf(ang) * 0.07f, 0.018f, 0.018f, 0, 0.03f, ROCK, ROCK);
    }
    float cr[] = { 0.03f, 0.05f, 0.045f };
    float ch[] = { 0, 0.04f, 0.07f };
    shape_lathe(m, 2.3f, 0.03f, 2.3f, cr, ch, 3, 6, 0x2e2a28, 0);
    person(m, 2.0f, 2.2f, 0, 0.2f, LEGION_RED);
    person(m, 1.5f, 1.5f, 0, 0.2f, LEGION_RED);
    mesh_set_detail(m, old);
    // wall with a gate and a sentry box
    mesh_box(m, 1.06f, 0, 2.86f, 2.3f, 0.18f, 2.94f, wall, PLASTER);
    mesh_box(m, 2.86f, 0, 1.06f, 2.94f, 0.18f, 2.3f, wall, PLASTER);
    walls(m, 2.62f, 2.62f, 2.9f, 2.9f, 0, 0.26f, wall, PLINTH);
    shape_roof(m, 2.62f, 2.62f, 2.9f, 2.9f, 0.26f, 0.1f, SHAPE_ROOF_HIP, 0.03f, roof, wall);
    door(m, 2.62f, 2.76f, 0, 0.08f, 0.17f, FACE_WEST, 0, WOOD, WOOD_DARK);
    flag(m, 2.4f, 2.8f, 0, 0.66f, RED_CLOTH);
}

// ---------------------------------------------------------------------------------------------

/** Quarter turns for a gate or arch so that its passage runs along the road through it */
static int passage_turns(const building *b)
{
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
        case BUILDING_MILITARY_ACADEMY: military_academy(out, seed); return MODEL_ROTATABLE;
        case BUILDING_BARRACKS: barracks(out, seed); return MODEL_ROTATABLE;
        default:
            return -1;
    }
}

int models_passage_turns(const building *b)
{
    return passage_turns(b);
}
