// Health, education, prefecture, engineers, water supply, native buildings and ruins

#include "models_internal.h"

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

/** Flat disc facing up */
static void disc(mesh *m, float cx, float y, float cz, float r, int segments, color_t c)
{
    float pr[] = { r, 0 };
    float ph[] = { 0, 0 };
    shape_lathe(m, cx, y, cz, pr, ph, 2, segments, c, 0);
}

/** Small rounded shrub */
static void shrub(mesh *m, float x, float z, float y, float r, float h, color_t c)
{
    float pr[] = { r * 0.5f, r, r * 0.75f, 0 };
    float ph[] = { 0, h * 0.35f, h * 0.8f, h };
    shape_lathe(m, x, y, z, pr, ph, 4, 6, c, 0);
}

static void barrel_lo(mesh *m, float x, float z, float y, float r, float h, color_t c)
{
    float pr[] = { r * 0.86f, r, r * 0.86f };
    float ph[] = { 0, h * 0.5f, h };
    shape_lathe(m, x, y, z, pr, ph, 3, 6, c, 2);
}

static void amphora_lo(mesh *m, float x, float z, float y, float h, color_t c)
{
    float pr[] = { 0, h * 0.17f, h * 0.2f, h * 0.07f, h * 0.08f };
    float ph[] = { 0, h * 0.3f, h * 0.6f, h * 0.86f, h };
    shape_lathe(m, x, y, z, pr, ph, 5, 6, c, 0);
}

static void bucket(mesh *m, float x, float z, float y, float r, color_t c)
{
    float pr[] = { r * 0.8f, r };
    float ph[] = { 0, r * 1.5f };
    shape_lathe(m, x, y, z, pr, ph, 2, 6, c, 0);
    disc(m, x, y + r * 1.2f, z, r * 0.95f, 6, 0x4a78a0);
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
// Colours

#define DOCTOR_GREEN 0x4f8a36
#define BARBER_BLUE 0x3b5ba8
#define SHUTTER 0x5d6e3e
#define EARTH 0xa88f66
#define TILLED 0x977650
#define WATER_LIGHT 0x5d98c6
#define SPRAY 0xa8d0ea
#define CHARRED 0x2c2622
#define SOOT 0x4e4740
#define EMBER 0xd0582a
#define LEATHER 0x8a5a32
#define LOG_END 0xc89a64
#define STONE_BLOCK 0x948c7e
#define DOME 0x9a9a8e
#define MAIZE 0x6a8a32
#define PARCHMENT 0xe6d8a8

static color_t tunic(unsigned int seed, int i)
{
    static const color_t T[] = { 0xd8cfb8, 0xa85a3a, 0x5a6e9a, 0x8a9a5a, 0xc8a050, 0xe8e2d4 };
    return T[hash(seed + (unsigned int) i * 977u) % 6];
}

/** Four walls facing into a courtyard x0..x1, z0..z1 */
static void court_walls(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, color_t c)
{
    mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y1, z0), v3(x0, y1, z0), v3((x0 + x1) / 2, y0, z0 - 1), c);
    mesh_quad_out(m, v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1), v3((x0 + x1) / 2, y0, z1 + 1), c);
    mesh_quad_out(m, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), v3(x0 - 1, y0, (z0 + z1) / 2), c);
    mesh_quad_out(m, v3(x1, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x1, y1, z0), v3(x1 + 1, y0, (z0 + z1) / 2), c);
}

/** Wheel with its axle along x, centre (x, y, z) */
static void wheel_x(mesh *m, float x, float y, float z, float r, float thick, color_t c)
{
    hcyl(m, 0, x - thick / 2, x + thick / 2, y, z, r, 8, color_scale(c, 0.8f), c);
    int old = mesh_set_detail(m, 1);
    color_t dark = color_scale(c, 0.6f);
    float d = thick / 2 + 0.003f;
    for (int side = 0; side < 2; side++) {
        float xs = side ? x + d : x - d;
        beam(m, v3(xs, y - r * 0.8f, z), v3(xs, y + r * 0.8f, z), 0.005f, dark);
        beam(m, v3(xs, y, z - r * 0.8f), v3(xs, y, z + r * 0.8f), 0.005f, dark);
    }
    mesh_set_detail(m, old);
}

/** Totem pole of carved, painted blocks with thunderbird wings */
static void totem(mesh *m, float x, float z, float height, unsigned int seed)
{
    static const color_t PAINT[] = { 0xa83a2a, 0x2a2420, 0xe0d8c8, 0xc8963c, 0x3c8a8a };
    int blocks = 4;
    float y = 0;
    for (int i = 0; i < blocks; i++) {
        float h = height * (i == blocks - 1 ? 0.22f : 0.26f);
        float w = 0.034f + 0.01f * rnd(seed, i);
        color_t c = PAINT[(hash(seed + (unsigned int) i) + (unsigned int) i) % 5];
        mesh_box_c(m, x, z, w, w, y, y + h, color_scale(c, 0.9f), c);
        int old = mesh_set_detail(m, 1);
        // carved face: brow, eyes and mouth
        for (int f = 2; f < 4; f += 2) {
            vec3 n = face_n(f);
            float fx = x + n.x * w, fz = z + n.z * w;
            wbox(m, fx, fz, f, -w * 0.8f, w * 0.8f, y + h * 0.62f, y + h * 0.72f, 0, 0.012f, color_scale(c, 0.7f), c);
            wquad(m, fx, fz, f, -w * 0.6f, -w * 0.15f, y + h * 0.45f, y + h * 0.58f, 0.002f, 0xe8e0d0);
            wquad(m, fx, fz, f, w * 0.15f, w * 0.6f, y + h * 0.45f, y + h * 0.58f, 0.002f, 0xe8e0d0);
            wquad(m, fx, fz, f, -w * 0.5f, w * 0.5f, y + h * 0.15f, y + h * 0.28f, 0.002f, 0x1a1410);
        }
        mesh_set_detail(m, old);
        y += h;
    }
    // wings and beak
    float wy = height * 0.78f;
    color_t wing = PAINT[hash(seed + 11) % 5];
    mesh_box(m, x - height * 0.24f, wy, z - 0.008f, x + height * 0.24f, wy + height * 0.1f, z + 0.008f,
        color_scale(wing, 0.85f), wing);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x - height * 0.2f, wy - height * 0.04f, z - 0.006f, x - height * 0.06f, wy, z + 0.006f, 0xe0d8c8,
        0xe0d8c8);
    mesh_box(m, x + height * 0.06f, wy - height * 0.04f, z - 0.006f, x + height * 0.2f, wy, z + 0.006f, 0xe0d8c8,
        0xe0d8c8);
    beam(m, v3(x, height * 0.92f, z), v3(x, height * 0.9f, z + 0.07f), 0.012f, 0xc8963c);
    mesh_set_detail(m, old);
}

/** Ring of stones with embers and a cooking tripod */
static void fire_pit(mesh *m, float x, float z, float r, unsigned int seed)
{
    disc(m, x, 0.006f, z, r, 6, SOOT);
    for (int i = 0; i < 5; i++) {
        float a = 2 * PI_F * i / 5 + rnd(seed, i);
        float s = 0.014f + 0.008f * rnd(seed, i + 9);
        mesh_box_c(m, x + cosf(a) * r, z + sinf(a) * r, s, s, 0, s * 1.4f, ROCK, color_scale(ROCK, 1.1f));
    }
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x - 0.01f, z, 0.02f, 0.008f, 0.006f, 0.02f, EMBER, 0xe8782e);
    mesh_box_c(m, x + 0.012f, z + 0.01f, 0.008f, 0.018f, 0.006f, 0.018f, CHARRED, EMBER);
    vec3 top = v3(x, r * 2.4f, z);
    for (int i = 0; i < 3; i++) {
        float a = 2 * PI_F * i / 3 + 0.4f;
        beam(m, v3(x + cosf(a) * r * 1.1f, 0, z + sinf(a) * r * 1.1f), top, 0.005f, WOOD_DARK);
    }
    float pr[] = { r * 0.25f, r * 0.42f, r * 0.36f };
    float ph[] = { 0, r * 0.3f, r * 0.55f };
    shape_lathe(m, x, r * 0.9f, z, pr, ph, 3, 5, 0x2e2a28, 0);
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Health

static void doctor(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(0xeee8da, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.06f);
    const float x0 = 0.14f, z0 = 0.1f, x1 = 0.86f, z1 = 0.6f, wh = 0.34f;
    mesh_flat(m, 0.08f, z1, 0.92f, 0.94f, 0.004f, PAVING);
    walls(m, x0, z0, x1, z1, 0, wh, wall, PLINTH);
    shape_roof(m, x0, z0, x1, z1, wh, 0.18f, (seed >> 3) & 1 ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.04f,
        roof, wall);
    // porch: two columns under a tiled lean-to
    const float py = 0.24f;
    mesh_box(m, 0.22f, 0, z1, 0.78f, 0.03f, 0.9f, PLINTH, MARBLE_SHADE);
    col(m, 0.28f, 0.85f, 0.03f, py, 0.02f, MARBLE);
    col(m, 0.72f, 0.85f, 0.03f, py, 0.02f, MARBLE);
    mesh_box(m, 0.24f, py, 0.825f, 0.76f, py + 0.03f, 0.875f, wall, wall);
    shed_roof(m, 0.2f, z1, 0.8f, 0.92f, py + 0.07f, py + 0.04f, FACE_NORTH, roof);
    door(m, 0.5f, z1, 0.03f, 0.1f, 0.17f, FACE_SOUTH, 0, MARBLE, 0x6a4428);
    win(m, x0, 0.24f, 0.13f, 0.065f, 0.1f, FACE_WEST, 0, MARBLE, SHUTTER);
    win(m, x0, 0.46f, 0.13f, 0.065f, 0.1f, FACE_WEST, 0, MARBLE, SHUTTER);
    win(m, x1, 0.24f, 0.13f, 0.065f, 0.1f, FACE_EAST, 0, MARBLE, SHUTTER);
    win(m, x1, 0.46f, 0.13f, 0.065f, 0.1f, FACE_EAST, 0, MARBLE, SHUTTER);
    win(m, 0.33f, z0, 0.13f, 0.065f, 0.1f, FACE_NORTH, 0, MARBLE, SHUTTER);
    win(m, 0.67f, z0, 0.13f, 0.065f, 0.1f, FACE_NORTH, 0, MARBLE, SHUTTER);
    // herb planters by the porch
    for (int s = 0; s < 2; s++) {
        float px0 = s ? 0.81f : 0.08f;
        mesh_box(m, px0, 0, 0.66f, px0 + 0.11f, 0.05f, 0.92f, CLAY, 0x6a5034);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 3; i++) {
            color_t leaf = i == 1 ? 0x7f9a4a : color_vary(LEAF, seed + (unsigned int) (s * 3 + i), 0.12f);
            shrub(m, px0 + 0.055f, 0.71f + 0.08f * i, 0.05f, 0.035f, 0.07f + 0.02f * (i & 1), leaf);
        }
        mesh_set_detail(m, old);
    }
    int old = mesh_set_detail(m, 1);
    // green sign with the staff of Asclepius, a bench and a basin on the porch
    wbox(m, 0.5f, 0.875f, FACE_SOUTH, -0.07f, 0.07f, py - 0.045f, py, 0, 0.008f, DOCTOR_GREEN, DOCTOR_GREEN);
    wbox(m, 0.5f, 0.883f, FACE_SOUTH, -0.004f, 0.004f, py - 0.04f, py - 0.005f, 0, 0.004f, GOLD, GOLD);
    mesh_box(m, 0.25f, 0.03f, 0.64f, 0.4f, 0.075f, 0.69f, WOOD, WOOD);
    float br[] = { 0.012f, 0.012f, 0.035f, 0.03f };
    float bh[] = { 0, 0.07f, 0.1f, 0.1f };
    shape_lathe(m, 0.66f, 0.03f, 0.68f, br, bh, 4, 6, MARBLE_SHADE, 0);
    disc(m, 0.66f, 0.125f, 0.68f, 0.03f, 6, WATER_LIGHT);
    mesh_set_detail(m, old);
}

static void barber(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER_WARM, seed, 0.05f);
    color_t roof = color_vary(TERRACOTTA, seed + 3, 0.06f);
    const float x0 = 0.12f, z0 = 0.1f, x1 = 0.88f, z1 = 0.6f, wh = 0.36f;
    mesh_flat(m, 0.08f, z1, 0.92f, 0.94f, 0.004f, PAVING);
    walls(m, x0, z0, x1, z1, 0, wh, wall, PLINTH);
    shape_roof(m, x0, z0, x1, z1, wh, 0.17f, (seed >> 2) & 1 ? SHAPE_ROOF_HIP : SHAPE_ROOF_GABLE_X, 0.04f, roof,
        wall);
    // shop front: wide opening over a counter, and the door
    wquad(m, 0.37f, z1, FACE_SOUTH, -0.17f, 0.17f, 0.05f, 0.25f, 0.003f, OPENING);
    mesh_box(m, 0.19f, 0, z1, 0.55f, 0.09f, z1 + 0.05f, WOOD, WOOD_DARK);
    door(m, 0.72f, z1, 0, 0.09f, 0.18f, FACE_SOUTH, 0, WOOD, WOOD_DARK);
    win(m, x0, 0.35f, 0.14f, 0.065f, 0.1f, FACE_WEST, 0, PLASTER, WOOD);
    win(m, x1, 0.35f, 0.14f, 0.065f, 0.1f, FACE_EAST, 0, PLASTER, WOOD);
    win(m, 0.33f, z0, 0.14f, 0.065f, 0.1f, FACE_NORTH, 0, PLASTER, WOOD);
    win(m, 0.67f, z0, 0.14f, 0.065f, 0.1f, FACE_NORTH, 0, PLASTER, WOOD);
    // striped awning on two posts
    color_t stripe = (seed >> 5) & 1 ? 0xf0ece0 : CANVAS;
    shape_awning(m, x0 + 0.02f, z1, x1 - 0.02f, z1, 0.31f, 0.22f, 0.07f, FACE_SOUTH, BARBER_BLUE, stripe);
    mesh_box_c(m, x0 + 0.04f, z1 + 0.21f, 0.01f, 0.01f, 0, 0.24f, WOOD_DARK, WOOD_DARK);
    mesh_box_c(m, x1 - 0.04f, z1 + 0.21f, 0.01f, 0.01f, 0, 0.24f, WOOD_DARK, WOOD_DARK);
    int old = mesh_set_detail(m, 1);
    // jambs and a sign board over the shop opening
    wbox(m, 0.37f, z1, FACE_SOUTH, -0.19f, -0.17f, 0.05f, 0.25f, 0, 0.012f, WOOD_DARK, WOOD);
    wbox(m, 0.37f, z1, FACE_SOUTH, 0.17f, 0.19f, 0.05f, 0.25f, 0, 0.012f, WOOD_DARK, WOOD);
    wbox(m, 0.37f, z1, FACE_SOUTH, -0.2f, 0.2f, 0.25f, 0.27f, 0, 0.014f, WOOD_DARK, WOOD);
    // the barber's chair with a customer, the barber, a basin and a stool
    mesh_box(m, 0.3f, 0, 0.72f, 0.38f, 0.07f, 0.79f, WOOD, WOOD);
    mesh_box(m, 0.3f, 0.07f, 0.775f, 0.38f, 0.16f, 0.79f, WOOD_DARK, WOOD);
    person(m, 0.34f, 0.75f, 0.06f, 0.15f, 0xe8e2d4);
    person(m, 0.45f, 0.74f, 0, 0.2f, tunic(seed, 1));
    float br[] = { 0.01f, 0.01f, 0.035f, 0.03f };
    float bh[] = { 0, 0.09f, 0.12f, 0.12f };
    shape_lathe(m, 0.62f, 0, 0.72f, br, bh, 4, 6, BRONZE, 0);
    disc(m, 0.62f, 0.115f, 0.72f, 0.03f, 6, WATER_LIGHT);
    barrel_lo(m, 0.22f, 0.78f, 0, 0.025f, 0.06f, WOOD);
    shrub(m, 0.82f, 0.86f, 0, 0.04f, 0.09f, LEAF);
    mesh_set_detail(m, old);
}

/**
 * Square ring roof around a courtyard: outer slopes from the eaves at half_out up to the ridge at
 * half_ridge, inner slopes down to half_in (all around the centre cx, cz)
 */
static void ring_roof(mesh *m, float cx, float cz, float half_out, float half_ridge, float half_in, float y_out,
    float y_ridge, float y_in, color_t roof)
{
    const float t = 0.022f;
    color_t under = color_scale(roof, 0.6f);
    for (int f = 0; f < 4; f++) {
        vec3 n = face_n(f);
        vec3 tg = v3(-n.z, 0, n.x);
        float hs[3] = { half_out, half_ridge, half_in };
        float ys[3] = { y_out, y_ridge, y_in };
        vec3 p[3][2];
        for (int k = 0; k < 3; k++) {
            for (int e = 0; e < 2; e++) {
                float s = e ? hs[k] : -hs[k];
                p[k][e] = v3(cx + n.x * hs[k] + tg.x * s, ys[k], cz + n.z * hs[k] + tg.z * s);
            }
        }
        for (int slope = 0; slope < 2; slope++) {
            vec3 a = p[slope][0], b = p[slope][1], c = p[slope + 1][1], d = p[slope + 1][0];
            float dir = slope ? -1.0f : 1.0f;
            vec3 mid = v3_scale(v3_add(v3_add(a, b), v3_add(c, d)), 0.25f);
            vec3 below = v3(mid.x - n.x * dir, mid.y - 1, mid.z - n.z * dir);
            mesh_quad_out(m, a, b, c, d, below, roof);
            vec3 ta = v3(a.x, a.y - t, a.z), tb = v3(b.x, b.y - t, b.z), tc = v3(c.x, c.y - t, c.z),
                td = v3(d.x, d.y - t, d.z);
            mesh_quad_out(m, ta, tb, tc, td, v3(mid.x + n.x * dir, mid.y + 1, mid.z + n.z * dir), under);
        }
        // fascias of the outer and inner eaves
        mesh_quad_out(m, p[0][0], p[0][1], v3(p[0][1].x, y_out - t, p[0][1].z), v3(p[0][0].x, y_out - t, p[0][0].z),
            v3(cx, y_out, cz), under);
        mesh_quad_out(m, p[2][0], p[2][1], v3(p[2][1].x, y_in - t, p[2][1].z), v3(p[2][0].x, y_in - t, p[2][0].z),
            v3(cx + n.x * 5, y_in, cz + n.z * 5), under);
        int old = mesh_set_detail(m, 1);
        vec3 r0 = p[1][0], r1 = p[1][1];
        mesh_box(m, fminf(r0.x, r1.x) - 0.018f, y_ridge - 0.01f, fminf(r0.z, r1.z) - 0.018f,
            fmaxf(r0.x, r1.x) + 0.018f, y_ridge + 0.018f, fmaxf(r0.z, r1.z) + 0.018f, color_scale(roof, 0.82f),
            color_scale(roof, 0.82f));
        mesh_set_detail(m, old);
    }
}

static void hospital(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(0xeee8da, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    const float X0 = 0.12f, X1 = 2.88f, I0 = 0.82f, I1 = 2.18f, C0 = 0.98f, C1 = 2.02f;
    const float base = 0.04f, top = 0.5f;
    mesh_box(m, INSET, 0, INSET, 3 - INSET, base, 3 - INSET, PLINTH, MARBLE_SHADE);
    // outer walls and the walls around the courtyard
    walls(m, X0, X0, X1, X1, base, top - base, wall, PLINTH);
    court_walls(m, I0, I0, I1, I1, base, top - 0.04f, color_scale(wall, 0.95f));
    // courtyard garden: grass, paths, herb beds, a basin and a tree
    mesh_flat(m, I0, I0, I1, I1, base + 0.005f, GRASS);
    mesh_flat(m, 1.42f, I0, 1.58f, I1, base + 0.01f, PAVING);
    mesh_flat(m, I0, 1.42f, I1, 1.58f, base + 0.01f, PAVING);
    float br[] = { 0.15f, 0.15f, 0.13f, 0.13f };
    float bh[] = { 0, 0.06f, 0.06f, 0.04f };
    shape_lathe(m, 1.5f, base, 1.5f, br, bh, 4, 10, MARBLE, 0);
    disc(m, 1.5f, base + 0.045f, 1.5f, 0.13f, 10, WATER_LIGHT);
    // colonnade around the courtyard under the inner slopes of the roof
    for (int f = 0; f < 4; f++) {
        for (int i = 0; i < 3; i++) {
            float t = C0 + (C1 - C0) * i / 3.0f;
            float x = f == 0 ? t : (f == 1 ? C1 : (f == 2 ? C1 - (t - C0) : C0));
            float z = f == 0 ? C0 : (f == 1 ? t : (f == 2 ? C1 : C1 - (t - C0)));
            col(m, x, z, base, 0.385f, 0.026f, MARBLE);
        }
    }
    shape_low_wall(m, C0 - 0.035f, C0 - 0.035f, C1 + 0.035f, C1 + 0.035f, 0.385f, 0.03f, 0.07f, MARBLE);
    ring_roof(m, 1.5f, 1.5f, 1.5f - X0 + 0.045f, 1.03f, 0.5f + 0.04f, top - 0.03f, top + 0.26f, 0.43f, roof);
    // entrance: temple front with engaged columns and a pediment
    pediment_roof(m, 1.08f, 2.3f, 1.92f, X1 + 0.03f, top, 0.06f, 0.2f, 1, roof, MARBLE);
    for (int i = 0; i < 4; i++) {
        col(m, 1.14f + 0.24f * i, X1 + 0.02f, base, top, 0.03f, MARBLE);
    }
    door(m, 1.5f, X1, base, 0.14f, 0.26f, FACE_SOUTH, 1, MARBLE, 0x5a3a22);
    // windows all around, and doors from the colonnade into the wards
    for (int i = 0; i < 5; i++) {
        float t = X0 + (X1 - X0) * (i + 0.5f) / 5;
        win(m, t, X0, base + 0.16f, 0.07f, 0.14f, FACE_NORTH, 0, MARBLE, 0);
        win(m, X0, t, base + 0.16f, 0.07f, 0.14f, FACE_WEST, 0, MARBLE, 0);
        win(m, X1, t, base + 0.16f, 0.07f, 0.14f, FACE_EAST, 0, MARBLE, 0);
        if (i != 2) {
            win(m, t, X1, base + 0.16f, 0.07f, 0.14f, FACE_SOUTH, 0, MARBLE, 0);
        }
    }
    for (int f = 0; f < 4; f++) {
        float s = (I1 - I0) / 2;
        vec3 n = face_n(f);
        // the inner walls face into the courtyard: the opposite way of their side of the ring
        door(m, 1.5f + n.x * s, 1.5f + n.z * s, base, 0.09f, 0.18f, (f + 2) & 3, 0, MARBLE, 0x5a3a22);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? 1.78f : 1.22f, z = i & 2 ? 1.78f : 1.22f;
        mesh_flat(m, x - 0.1f, z - 0.1f, x + 0.1f, z + 0.1f, base + 0.008f, 0x6a5034);
        shrub(m, x, z, base, 0.07f, 0.1f, i & 1 ? 0x7f9a4a : color_vary(LEAF, seed + (unsigned int) i, 0.15f));
    }
    // green banners by the entrance
    wbox(m, 1.0f, X1, FACE_SOUTH, -0.035f, 0.035f, 0.2f, 0.42f, 0, 0.006f, DOCTOR_GREEN, DOCTOR_GREEN);
    wbox(m, 2.0f, X1, FACE_SOUTH, -0.035f, 0.035f, 0.2f, 0.42f, 0, 0.006f, DOCTOR_GREEN, DOCTOR_GREEN);
    mesh_set_detail(m, old);
}

static void bathhouse(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(0xe8dcc0, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 4, 0.05f);
    const float base = 0.04f;
    mesh_box(m, INSET, 0, INSET, 2 - INSET, base, 2 - INSET, PLINTH, MARBLE_SHADE);
    // frigidarium wing with a gabled front
    walls(m, 0.12f, 0.12f, 0.74f, 1.0f, base, 0.44f, wall, PLINTH);
    shape_roof(m, 0.12f, 0.12f, 0.74f, 1.0f, base + 0.44f, 0.17f, SHAPE_ROOF_GABLE_Z, 0.035f, roof, wall);
    door(m, 0.43f, 1.0f, base, 0.11f, 0.2f, FACE_SOUTH, 1, MARBLE, 0x5a3a22);
    win(m, 0.12f, 0.36f, base + 0.2f, 0.07f, 0.13f, FACE_WEST, 1, MARBLE, 0);
    win(m, 0.12f, 0.76f, base + 0.2f, 0.07f, 0.13f, FACE_WEST, 1, MARBLE, 0);
    win(m, 0.43f, 0.12f, base + 0.2f, 0.07f, 0.13f, FACE_NORTH, 1, MARBLE, 0);
    // caldarium: flat roof, drum and dome, big lunette windows
    walls(m, 0.74f, 0.12f, 1.88f, 1.0f, base, 0.46f, wall, PLINTH);
    shape_roof(m, 0.74f, 0.12f, 1.88f, 1.0f, base + 0.46f, 0, SHAPE_ROOF_FLAT, 0.02f, color_scale(wall, 0.85f),
        wall);
    const float dx = 1.31f, dz = 0.56f;
    mesh_cylinder(m, dx, dz, 0.31f, base + 0.48f, base + 0.58f, 10, wall, 0);
    mesh_dome(m, dx, dz, 0.3f, base + 0.58f, 0.23f, 10, DOME);
    float lr[] = { 0.06f, 0.06f, 0.075f, 0.0f };
    float lh[] = { 0, 0.035f, 0.045f, 0.075f };
    shape_lathe(m, dx, base + 0.79f, dz, lr, lh, 4, 6, MARBLE, 0);
    for (int i = 0; i < 2; i++) {
        float t = i ? 1.6f : 1.02f;
        whalf_disc(m, t, 1.0f, FACE_SOUTH, 0, base + 0.26f, 0.12f, 0.003f, 6, OPENING);
        whalf_disc(m, 1.88f, i ? 0.75f : 0.37f, FACE_EAST, 0, base + 0.26f, 0.11f, 0.003f, 6, OPENING);
        win(m, t, 0.12f, base + 0.16f, 0.08f, 0.16f, FACE_NORTH, 1, MARBLE, 0);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 2; i++) {
        float t = i ? 1.6f : 1.02f;
        float z = i ? 0.75f : 0.37f;
        wbox(m, t, 1.0f, FACE_SOUTH, -0.006f, 0.006f, base + 0.26f, base + 0.38f, 0, 0.006f, MARBLE_SHADE, MARBLE);
        wbox(m, 1.88f, z, FACE_EAST, -0.006f, 0.006f, base + 0.26f, base + 0.37f, 0, 0.006f, MARBLE_SHADE, MARBLE);
    }
    // drum cornice
    float cr[] = { 0.33f, 0.33f };
    float ch[] = { 0, 0.02f };
    shape_lathe(m, dx, base + 0.57f, dz, cr, ch, 2, 10, MARBLE, 0);
    mesh_set_detail(m, old);
    // furnace chimney with steam
    mesh_box_c(m, 1.76f, 0.24f, 0.045f, 0.045f, base + 0.46f, base + 0.7f, color_vary(CLAY, seed, 0.05f), CHARRED);
    old = mesh_set_detail(m, 1);
    float sr[] = { 0.03f, 0.06f, 0.05f, 0.0f };
    float sh[] = { 0, 0.04f, 0.09f, 0.12f };
    shape_lathe(m, 1.76f, base + 0.71f, 0.23f, sr, sh, 4, 6, 0xe0e0dc, 0);
    mesh_set_detail(m, old);
    // palaestra: pool, colonnade on the west side, furnace and firewood on the east
    shape_pool(m, 0.42f, 1.16f, 1.34f, 1.74f, base, 0.05f, MARBLE, 0x4a8cc0);
    for (int i = 0; i < 3; i++) {
        col(m, 0.26f, 1.14f + 0.33f * i, base, base + 0.3f, 0.022f, MARBLE);
    }
    mesh_box(m, 0.23f, base + 0.3f, 1.08f, 0.29f, base + 0.33f, 1.88f, MARBLE_SHADE, MARBLE);
    shed_roof(m, INSET + 0.02f, 1.0f, 0.31f, 1.9f, base + 0.4f, base + 0.34f, FACE_WEST, roof);
    walls(m, 1.52f, 1.08f, 1.88f, 1.4f, base, 0.2f, color_vary(MUDBRICK, seed, 0.05f), PLINTH);
    shape_roof(m, 1.52f, 1.08f, 1.88f, 1.4f, base + 0.2f, 0.1f, SHAPE_ROOF_GABLE_X, 0.025f, roof, MUDBRICK);
    wquad(m, 1.7f, 1.4f, FACE_SOUTH, -0.04f, 0.04f, base, base + 0.08f, 0.003f, 0x7a2e18);
    whalf_disc(m, 1.7f, 1.4f, FACE_SOUTH, 0, base + 0.08f, 0.04f, 0.003f, 4, 0x7a2e18);
    for (int i = 0; i < 2; i++) {
        hcyl(m, 0, 1.55f, 1.86f, base + 0.035f, 1.6f + 0.07f * i, 0.033f, 5, WOOD, LOG_END);
    }
    hcyl(m, 0, 1.56f, 1.85f, base + 0.095f, 1.635f, 0.033f, 5, WOOD, LOG_END);
    // low wall along the street with an opening
    mesh_box(m, 0.31f, base, 1.88f, 0.8f, base + 0.09f, 1.93f, wall, MARBLE);
    mesh_box(m, 1.1f, base, 1.88f, 1.93f, base + 0.09f, 1.93f, wall, MARBLE);
}

// ---------------------------------------------------------------------------------------------
// Education

static void school(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER, seed, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 6, 0.06f);
    const float x0 = 0.1f, z0 = 0.1f, x1 = 1.16f, z1 = 1.9f, wh = 0.36f;
    mesh_flat(m, x1, INSET, 2 - INSET, 2 - INSET, 0.004f, SAND);
    walls(m, x0, z0, x1, z1, 0, wh, wall, PLINTH);
    shape_roof(m, x0, z0, x1, z1, wh, 0.2f, SHAPE_ROOF_GABLE_Z, 0.04f, roof, wall);
    for (int i = 0; i < 4; i++) {
        win(m, x0, 0.35f + 0.4f * i, 0.13f, 0.07f, 0.11f, FACE_WEST, 0, PLASTER_WARM, WOOD);
    }
    win(m, 0.4f, z0, 0.13f, 0.07f, 0.11f, FACE_NORTH, 0, PLASTER_WARM, 0);
    win(m, 0.86f, z0, 0.13f, 0.07f, 0.11f, FACE_NORTH, 0, PLASTER_WARM, 0);
    win(m, 0.4f, z1, 0.13f, 0.07f, 0.11f, FACE_SOUTH, 0, PLASTER_WARM, 0);
    door(m, 0.8f, z1, 0, 0.1f, 0.18f, FACE_SOUTH, 0, PLASTER_WARM, WOOD_DARK);
    door(m, x1, 0.75f, 0, 0.1f, 0.18f, FACE_EAST, 0, PLASTER_WARM, WOOD_DARK);
    win(m, x1, 1.55f, 0.13f, 0.07f, 0.11f, FACE_EAST, 0, PLASTER_WARM, WOOD);
    // pergola classroom on the yard side
    for (int i = 0; i < 4; i++) {
        mesh_box_c(m, 1.56f, 0.2f + 0.33f * i, 0.018f, 0.018f, 0, 0.26f, WOOD, WOOD);
    }
    mesh_box(m, 1.53f, 0.26f, 0.16f, 1.59f, 0.29f, 1.24f, WOOD_DARK, WOOD);
    shed_roof(m, x1, 0.14f, 1.64f, 1.26f, wh - 0.02f, 0.27f, FACE_WEST, roof);
    // yard fence, a shade tree and a sundial
    mesh_box(m, 1.93f - 0.02f, 0, 1.3f, 1.93f, 0.1f, 1.93f, WOOD, WOOD);
    mesh_box(m, x1 + 0.1f, 0, 1.91f, 1.91f, 0.1f, 1.93f, WOOD, WOOD);
    float tr[] = { 0.025f, 0.018f };
    float th[] = { 0, 0.22f };
    shape_lathe(m, 1.62f, 0, 1.62f, tr, th, 2, 5, WOOD_DARK, 0);
    float cr[] = { 0.06f, 0.17f, 0.16f, 0.09f, 0.0f };
    float ch[] = { 0, 0.06f, 0.14f, 0.2f, 0.23f };
    shape_lathe(m, 1.62f, 0.17f, 1.62f, cr, ch, 5, 8, color_vary(LEAF, seed, 0.1f), 0);
    int old = mesh_set_detail(m, 1);
    float sr[] = { 0.03f, 0.022f, 0.022f, 0.04f };
    float sh[] = { 0, 0.02f, 0.09f, 0.1f };
    shape_lathe(m, 1.36f, 0, 1.72f, sr, sh, 4, 6, MARBLE_SHADE, 2);
    // the master's chair, a board, benches with pupils
    mesh_box(m, 1.3f, 0, 0.2f, 1.38f, 0.07f, 0.27f, WOOD, WOOD);
    mesh_box(m, 1.3f, 0.07f, 0.2f, 1.38f, 0.2f, 0.215f, WOOD_DARK, WOOD);
    person(m, 1.34f, 0.24f, 0.05f, 0.19f, 0xe8e2d4);
    mesh_box(m, 1.44f, 0.06f, 0.2f, 1.5f, 0.2f, 0.21f, 0x3e3a30, 0x3e3a30);
    for (int r = 0; r < 3; r++) {
        float z = 0.52f + 0.22f * r;
        mesh_box(m, 1.22f, 0, z - 0.02f, 1.5f, 0.045f, z + 0.02f, WOOD, WOOD);
        for (int k = 0; k < 2; k++) {
            if (r != 1 || k == 0) {
                person(m, 1.29f + 0.13f * k + 0.03f * r, z, 0.04f, 0.13f, tunic(seed, r * 2 + k));
            }
        }
    }
    mesh_set_detail(m, old);
}

static void academy(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(0xece6d8, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA_DARK, seed + 8, 0.05f);
    const float base = 0.04f, top = 0.62f;
    mesh_box(m, INSET, 0, INSET, 3 - INSET, base, 3 - INSET, PLINTH, PAVING);
    // main lecture hall with a hipped roof
    walls(m, 0.2f, 0.14f, 2.8f, 1.06f, base, top - base, wall, PLINTH);
    shape_roof(m, 0.2f, 0.14f, 2.8f, 1.06f, top, 0.26f, SHAPE_ROOF_HIP, 0.04f, roof, wall);
    for (int i = 0; i < 4; i++) {
        win(m, 0.5f + 0.667f * i, 0.14f, base + 0.2f, 0.08f, 0.2f, FACE_NORTH, 1, MARBLE, 0);
    }
    for (int i = 0; i < 2; i++) {
        win(m, 0.2f, 0.4f + 0.4f * i, base + 0.2f, 0.08f, 0.2f, FACE_WEST, 1, MARBLE, 0);
        win(m, 2.8f, 0.4f + 0.4f * i, base + 0.2f, 0.08f, 0.2f, FACE_EAST, 1, MARBLE, 0);
    }
    // pedimented porch and colonnades along the front
    mesh_box(m, 1.0f, base, 1.06f, 2.0f, base + 0.04f, 1.5f, MARBLE_SHADE, MARBLE);
    for (int i = 0; i < 4; i++) {
        col(m, 1.1f + 0.267f * i, 1.44f, base + 0.04f, top, 0.034f, MARBLE);
    }
    pediment_roof(m, 1.02f, 1.0f, 1.98f, 1.48f, top, 0.07f, 0.2f, 1, roof, MARBLE);
    door(m, 1.5f, 1.06f, base + 0.04f, 0.14f, 0.3f, FACE_SOUTH, 1, MARBLE, BRONZE);
    for (int side = 0; side < 2; side++) {
        float a = side ? 2.0f : 0.2f, b = side ? 2.8f : 1.0f;
        for (int i = 0; i < 2; i++) {
            col(m, a + (b - a) * (i ? 0.72f : 0.28f), 1.28f, base, top - 0.12f, 0.026f, MARBLE);
        }
        mesh_box(m, a + 0.02f, top - 0.12f, 1.25f, b - 0.02f, top - 0.09f, 1.31f, MARBLE_SHADE, MARBLE);
        shed_roof(m, a, 1.04f, b, 1.33f, top - 0.04f, top - 0.09f, FACE_NORTH, roof);
        win(m, (a + b) / 2, 1.06f, base + 0.14f, 0.08f, 0.2f, FACE_SOUTH, 1, MARBLE, 0);
    }
    // side wings
    for (int side = 0; side < 2; side++) {
        float a = side ? 2.48f : 0.12f, b = side ? 2.88f : 0.52f;
        walls(m, a, 1.44f, b, 2.7f, base, 0.32f, wall, PLINTH);
        shape_roof(m, a, 1.44f, b, 2.7f, base + 0.32f, 0.15f, SHAPE_ROOF_GABLE_Z, 0.035f, roof, wall);
        int inner = side ? FACE_WEST : FACE_EAST, outer = side ? FACE_EAST : FACE_WEST;
        float xi = side ? a : b, xo = side ? b : a;
        door(m, xi, 2.07f, base, 0.09f, 0.18f, inner, 0, MARBLE, WOOD_DARK);
        win(m, xi, 1.7f, base + 0.12f, 0.07f, 0.12f, inner, 0, MARBLE, SHUTTER);
        win(m, xi, 2.44f, base + 0.12f, 0.07f, 0.12f, inner, 0, MARBLE, SHUTTER);
        win(m, xo, 2.07f, base + 0.12f, 0.07f, 0.12f, outer, 0, MARBLE, 0);
    }
    // front wall and a gateway
    mesh_box(m, 0.52f, base, 2.84f, 1.32f, base + 0.14f, 2.92f, wall, MARBLE);
    mesh_box(m, 1.68f, base, 2.84f, 2.48f, base + 0.14f, 2.92f, wall, MARBLE);
    mesh_box_c(m, 1.32f, 2.88f, 0.05f, 0.05f, base, base + 0.34f, MARBLE_SHADE, MARBLE);
    mesh_box_c(m, 1.68f, 2.88f, 0.05f, 0.05f, base, base + 0.34f, MARBLE_SHADE, MARBLE);
    mesh_box(m, 1.24f, base + 0.34f, 2.82f, 1.76f, base + 0.39f, 2.94f, MARBLE_SHADE, MARBLE);
    shape_roof(m, 1.26f, 2.83f, 1.74f, 2.93f, base + 0.39f, 0.06f, SHAPE_ROOF_GABLE_X, 0.01f, roof, MARBLE);
    // courtyard: exedra of benches around a philosopher's statue, cypresses
    mesh_box_c(m, 1.5f, 1.9f, 0.05f, 0.05f, base, base + 0.12f, MARBLE_SHADE, MARBLE);
    shape_statue_figure(m, 1.5f, 1.9f, base + 0.12f, 0.2f, MARBLE);
    for (int i = 0; i < 5; i++) {
        float a0 = 0.25f + (PI_F - 0.5f) * i / 5, a1 = 0.25f + (PI_F - 0.5f) * (i + 1) / 5;
        vec3 p0 = v3(1.5f + cosf(a0) * 0.48f, base + 0.03f, 1.9f + sinf(a0) * 0.48f);
        vec3 p1 = v3(1.5f + cosf(a1) * 0.48f, base + 0.03f, 1.9f + sinf(a1) * 0.48f);
        beam(m, p0, p1, 0.03f, MARBLE_SHADE);
    }
    shape_cypress(m, 0.75f, 2.6f, base, 0.42f, 0.07f, LEAF_DARK);
    shape_cypress(m, 2.25f, 2.6f, base, 0.42f, 0.07f, LEAF_DARK);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        float a = 0.7f + 0.85f * i;
        person(m, 1.5f + cosf(a) * 0.48f, 1.9f + sinf(a) * 0.48f, base + 0.04f, 0.14f, tunic(seed, i));
    }
    mesh_set_detail(m, old);
}

static void library(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(0xece6d8, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 10, 0.05f);
    const float base = 0.1f, top = 0.58f;
    mesh_box(m, 0.1f, 0, 0.08f, 1.9f, base, 1.72f, PLINTH, MARBLE_SHADE);
    shape_stairs(m, 0.55f, 1.72f, 1.45f, 1.94f, 0, base, FACE_SOUTH, 3, MARBLE_SHADE);
    // cella
    walls(m, 0.22f, 0.16f, 1.78f, 1.22f, base, top - base, wall, PLINTH);
    for (int i = 0; i < 2; i++) {
        win(m, 0.22f, 0.42f + 0.4f * i, base + 0.12f, 0.07f, 0.2f, FACE_WEST, 1, MARBLE, 0);
        win(m, 1.78f, 0.42f + 0.4f * i, base + 0.12f, 0.07f, 0.2f, FACE_EAST, 1, MARBLE, 0);
    }
    win(m, 0.65f, 0.16f, base + 0.12f, 0.07f, 0.2f, FACE_NORTH, 1, MARBLE, 0);
    win(m, 1.35f, 0.16f, base + 0.12f, 0.07f, 0.2f, FACE_NORTH, 1, MARBLE, 0);
    // portico
    for (int i = 0; i < 4; i++) {
        col(m, 0.3f + 0.4667f * i, 1.62f, base, top, 0.034f, MARBLE);
    }
    col(m, 0.3f, 1.36f, base, top, 0.034f, MARBLE);
    col(m, 1.7f, 1.36f, base, top, 0.034f, MARBLE);
    pediment_roof(m, 0.2f, 0.12f, 1.8f, 1.68f, top, 0.07f, 0.2f, 1, roof, MARBLE);
    door(m, 1.0f, 1.22f, base, 0.16f, 0.28f, FACE_SOUTH, 0, MARBLE, BRONZE);
    // scroll niches on both sides of the door
    for (int side = 0; side < 2; side++) {
        float cx = side ? 1.45f : 0.55f;
        wquad(m, cx, 1.22f, FACE_SOUTH, -0.17f, 0.17f, base + 0.05f, base + 0.36f, 0.003f, 0x3a2c20);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 2; k++) {
            float sx = cx + (k ? 0.18f : -0.18f);
            wbox(m, sx, 1.22f, FACE_SOUTH, -0.012f, 0.012f, base + 0.04f, base + 0.38f, 0, 0.02f, MARBLE_SHADE, MARBLE);
        }
        for (int r = 0; r < 3; r++) {
            float y = base + 0.05f + 0.1f * r;
            wbox(m, cx, 1.22f, FACE_SOUTH, -0.17f, 0.17f, y, y + 0.012f, 0, 0.022f, WOOD_DARK, WOOD);
            for (int k = 0; k < 5; k++) {
                float sx = cx - 0.13f + 0.065f * k;
                float sy = y + 0.015f + 0.008f * rnd(seed, side * 20 + r * 5 + k);
                wquad(m, sx, 1.22f, FACE_SOUTH, -0.022f, 0.022f, sy, sy + 0.042f, 0.012f,
                    k & 1 ? PARCHMENT : 0xd8c890);
            }
        }
        wbox(m, cx, 1.22f, FACE_SOUTH, -0.19f, 0.19f, base + 0.36f, base + 0.39f, 0, 0.022f, MARBLE_SHADE, MARBLE);
        mesh_set_detail(m, old);
    }
    // statues on pedestals by the stairs, benches under the portico
    mesh_box_c(m, 0.36f, 1.83f, 0.045f, 0.045f, 0, 0.14f, MARBLE_SHADE, MARBLE);
    mesh_box_c(m, 1.64f, 1.83f, 0.045f, 0.045f, 0, 0.14f, MARBLE_SHADE, MARBLE);
    int old = mesh_set_detail(m, 1);
    person(m, 0.36f, 1.83f, 0.14f, 0.18f, MARBLE);
    person(m, 1.64f, 1.83f, 0.14f, 0.18f, MARBLE);
    mesh_box(m, 0.42f, base, 1.3f, 0.7f, base + 0.05f, 1.35f, MARBLE_SHADE, MARBLE);
    person(m, 0.52f, 1.33f, base + 0.04f, 0.14f, tunic(seed, 3));
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Prefecture, engineers and mission

static void prefecture(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER, seed, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 5, 0.05f);
    mesh_flat(m, INSET, INSET, 1 - INSET, 1 - INSET, 0.004f, PAVING);
    walls(m, 0.1f, 0.12f, 0.64f, 0.62f, 0, 0.34f, wall, PLINTH);
    shape_roof(m, 0.1f, 0.12f, 0.64f, 0.62f, 0.34f, 0.16f, SHAPE_ROOF_GABLE_Z, 0.035f, roof, wall);
    // watch tower
    walls(m, 0.6f, 0.1f, 0.9f, 0.42f, 0, 0.5f, wall, PLINTH);
    shape_roof(m, 0.6f, 0.1f, 0.9f, 0.42f, 0.5f, 0.13f, SHAPE_ROOF_HIP, 0.035f, roof, wall);
    win(m, 0.75f, 0.42f, 0.38f, 0.05f, 0.08f, FACE_SOUTH, 1, PLASTER_WARM, 0);
    win(m, 0.9f, 0.26f, 0.38f, 0.05f, 0.08f, FACE_EAST, 1, PLASTER_WARM, 0);
    win(m, 0.75f, 0.1f, 0.38f, 0.05f, 0.08f, FACE_NORTH, 1, PLASTER_WARM, 0);
    win(m, 0.6f, 0.26f, 0.38f, 0.05f, 0.08f, FACE_WEST, 1, PLASTER_WARM, 0);
    win(m, 0.9f, 0.26f, 0.14f, 0.055f, 0.09f, FACE_EAST, 0, PLASTER_WARM, RED_CLOTH);
    door(m, 0.32f, 0.62f, 0, 0.1f, 0.19f, FACE_SOUTH, 1, STONE, 0x7a2a22);
    win(m, 0.1f, 0.26f, 0.13f, 0.06f, 0.1f, FACE_WEST, 0, PLASTER_WARM, RED_CLOTH);
    win(m, 0.1f, 0.48f, 0.13f, 0.06f, 0.1f, FACE_WEST, 0, PLASTER_WARM, RED_CLOTH);
    win(m, 0.3f, 0.12f, 0.13f, 0.06f, 0.1f, FACE_NORTH, 0, PLASTER_WARM, RED_CLOTH);
    int old = mesh_set_detail(m, 1);
    box_faces(m, 0.592f, 0.33f, 0.092f, 0.908f, 0.35f, 0.428f, RED_CLOTH, RED_CLOTH, FACES_ALL);
    mesh_set_detail(m, old);
    // water cart: a barrel on two wheels
    wheel_x(m, 0.655f, 0.075f, 0.68f, 0.075f, 0.016f, WOOD);
    wheel_x(m, 0.885f, 0.075f, 0.68f, 0.075f, 0.016f, WOOD);
    mesh_box(m, 0.67f, 0.09f, 0.56f, 0.87f, 0.115f, 0.82f, WOOD_DARK, WOOD);
    hcyl(m, 1, 0.58f, 0.8f, 0.2f, 0.77f, 0.08f, 8, WOOD, WOOD_DARK);
    old = mesh_set_detail(m, 1);
    hcyl(m, 1, 0.62f, 0.635f, 0.2f, 0.77f, 0.084f, 8, IRON, 0);
    hcyl(m, 1, 0.745f, 0.76f, 0.2f, 0.77f, 0.084f, 8, IRON, 0);
    beam(m, v3(0.71f, 0.1f, 0.82f), v3(0.71f, 0.035f, 0.93f), 0.008f, WOOD);
    beam(m, v3(0.83f, 0.1f, 0.82f), v3(0.83f, 0.035f, 0.93f), 0.008f, WOOD);
    beam(m, v3(0.64f, 0.075f, 0.68f), v3(0.9f, 0.075f, 0.68f), 0.008f, WOOD_DARK);
    // fire buckets and a ladder
    for (int i = 0; i < 4; i++) {
        bucket(m, 0.14f + 0.08f * i, 0.74f, 0, 0.026f, LEATHER);
    }
    mesh_box(m, 0.1f, 0.0f, 0.8f, 0.46f, 0.02f, 0.84f, WOOD_DARK, WOOD);
    beam(m, v3(0.48f, 0, 0.75f), v3(0.48f, 0.33f, 0.635f), 0.007f, WOOD);
    beam(m, v3(0.58f, 0, 0.75f), v3(0.58f, 0.33f, 0.635f), 0.007f, WOOD);
    for (int i = 1; i < 5; i++) {
        float t = i / 5.0f;
        beam(m, v3(0.48f, 0.33f * t, 0.75f - 0.115f * t), v3(0.58f, 0.33f * t, 0.75f - 0.115f * t), 0.005f, WOOD);
    }
    mesh_set_detail(m, old);
    shape_flag(m, 0.12f, 0.9f, 0, 0.62f, WOOD_DARK, RED_CLOTH);
}

static void engineers_post(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER_WARM, seed, 0.05f);
    color_t roof = color_vary(TERRACOTTA_DARK, seed + 7, 0.05f);
    mesh_flat(m, INSET, INSET, 1 - INSET, 1 - INSET, 0.004f, EARTH);
    walls(m, 0.1f, 0.36f, 0.6f, 0.9f, 0, 0.34f, wall, PLINTH);
    shape_roof(m, 0.1f, 0.36f, 0.6f, 0.9f, 0.34f, 0.16f, SHAPE_ROOF_GABLE_Z, 0.035f, roof, wall);
    door(m, 0.6f, 0.64f, 0, 0.1f, 0.18f, FACE_EAST, 0, WOOD, WOOD_DARK);
    win(m, 0.1f, 0.5f, 0.13f, 0.065f, 0.1f, FACE_WEST, 0, WOOD, WOOD);
    win(m, 0.1f, 0.76f, 0.13f, 0.065f, 0.1f, FACE_WEST, 0, WOOD, WOOD);
    win(m, 0.35f, 0.9f, 0.13f, 0.065f, 0.1f, FACE_SOUTH, 0, WOOD, WOOD);
    win(m, 0.35f, 0.36f, 0.13f, 0.065f, 0.1f, FACE_NORTH, 0, WOOD, WOOD);
    // treadwheel crane
    wheel_x(m, 0.78f, 0.14f, 0.2f, 0.13f, 0.06f, WOOD);
    vec3 apex = v3(0.78f, 0.7f, 0.2f);
    beam(m, v3(0.66f, 0, 0.12f), apex, 0.013f, WOOD);
    beam(m, v3(0.9f, 0, 0.12f), apex, 0.013f, WOOD);
    beam(m, v3(0.78f, 0, 0.07f), apex, 0.011f, WOOD_DARK);
    vec3 tip = v3(0.8f, 0.76f, 0.56f);
    beam(m, v3(0.78f, 0.62f, 0.17f), tip, 0.012f, WOOD);
    int old = mesh_set_detail(m, 1);
    beam(m, tip, v3(0.8f, 0.3f, 0.56f), 0.003f, 0xc8b488);
    beam(m, apex, tip, 0.003f, 0xc8b488);
    mesh_box_c(m, 0.8f, 0.56f, 0.012f, 0.012f, 0.73f, 0.76f, IRON, IRON);
    mesh_set_detail(m, old);
    mesh_box_c(m, 0.8f, 0.56f, 0.035f, 0.035f, 0.24f, 0.3f, color_scale(STONE_BLOCK, 1.1f), SANDSTONE);
    // timber stack and cut stone
    for (int i = 0; i < 3; i++) {
        hcyl(m, 1, 0.62f, 0.92f, 0.036f, 0.69f + 0.08f * i, 0.036f, 6, WOOD, LOG_END);
    }
    hcyl(m, 1, 0.63f, 0.91f, 0.1f, 0.73f, 0.036f, 6, WOOD, LOG_END);
    hcyl(m, 1, 0.64f, 0.9f, 0.1f, 0.81f, 0.036f, 6, WOOD, LOG_END);
    mesh_box(m, 0.12f, 0, 0.1f, 0.24f, 0.07f, 0.2f, STONE_BLOCK, SANDSTONE);
    mesh_box(m, 0.26f, 0, 0.12f, 0.36f, 0.06f, 0.22f, STONE_BLOCK, SANDSTONE);
    mesh_box(m, 0.14f, 0.07f, 0.12f, 0.23f, 0.13f, 0.19f, STONE_BLOCK, SANDSTONE);
    // workbench with tools, and a groma for surveying
    mesh_box(m, 0.38f, 0, 0.24f, 0.56f, 0.07f, 0.31f, WOOD_DARK, WOOD);
    old = mesh_set_detail(m, 1);
    mesh_box(m, 0.4f, 0.07f, 0.26f, 0.48f, 0.075f, 0.28f, IRON, IRON);
    mesh_box(m, 0.5f, 0.07f, 0.26f, 0.52f, 0.09f, 0.29f, WOOD, WOOD);
    beam(m, v3(0.5f, 0, 0.13f), v3(0.5f, 0.26f, 0.13f), 0.006f, WOOD_DARK);
    beam(m, v3(0.44f, 0.26f, 0.13f), v3(0.56f, 0.26f, 0.13f), 0.004f, WOOD_DARK);
    beam(m, v3(0.5f, 0.26f, 0.07f), v3(0.5f, 0.26f, 0.19f), 0.004f, WOOD_DARK);
    for (int i = 0; i < 4; i++) {
        float px = 0.5f + (i == 0 ? -0.06f : (i == 1 ? 0.06f : 0.0f));
        float pz = 0.13f + (i == 2 ? -0.06f : (i == 3 ? 0.06f : 0.0f));
        beam(m, v3(px, 0.26f, pz), v3(px, 0.17f, pz), 0.002f, 0x2a2420);
        mesh_box_c(m, px, pz, 0.006f, 0.006f, 0.15f, 0.17f, IRON, IRON);
    }
    person(m, 0.45f, 0.18f, 0, 0.2f, 0x8a6a3e);
    mesh_set_detail(m, old);
}

static void mission_post(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(MUDBRICK, seed, 0.05f);
    color_t roof = color_vary(TERRACOTTA, seed + 9, 0.05f);
    const float x0 = 0.2f, z0 = 0.2f, x1 = 1.56f, z1 = 1.15f, wh = 0.36f;
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.004f, EARTH);
    walls(m, x0, z0, x1, z1, 0, wh, wall, PLINTH);
    shape_roof(m, x0, z0, x1, z1, wh, 0.22f, SHAPE_ROOF_GABLE_X, 0.04f, roof, wall);
    door(m, 0.88f, z1, 0, 0.11f, 0.19f, FACE_SOUTH, 0, WOOD_DARK, WOOD);
    win(m, 0.45f, z1, 0.14f, 0.07f, 0.1f, FACE_SOUTH, 0, WOOD, 0);
    win(m, 1.3f, z1, 0.14f, 0.07f, 0.1f, FACE_SOUTH, 0, WOOD, 0);
    for (int i = 0; i < 3; i++) {
        win(m, 0.45f + 0.42f * i, z0, 0.14f, 0.07f, 0.1f, FACE_NORTH, 0, WOOD, 0);
    }
    win(m, x0, 0.68f, 0.14f, 0.07f, 0.1f, FACE_WEST, 0, WOOD, 0);
    win(m, x1, 0.68f, 0.14f, 0.07f, 0.1f, FACE_EAST, 0, WOOD, 0);
    // timber framing
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float x = x0 + 0.01f + (x1 - x0 - 0.02f) * i / 4;
        wbox(m, x, z1, FACE_SOUTH, -0.012f, 0.012f, 0.05f, wh, 0, 0.008f, WOOD_DARK, WOOD_DARK);
        wbox(m, x, z0, FACE_NORTH, -0.012f, 0.012f, 0.05f, wh, 0, 0.008f, WOOD_DARK, WOOD_DARK);
    }
    wbox(m, (x0 + x1) / 2, z1, FACE_SOUTH, -(x1 - x0) / 2, (x1 - x0) / 2, 0.29f, 0.31f, 0, 0.009f, WOOD_DARK,
        WOOD_DARK);
    wbox(m, (x0 + x1) / 2, z0, FACE_NORTH, -(x1 - x0) / 2, (x1 - x0) / 2, 0.29f, 0.31f, 0, 0.009f, WOOD_DARK,
        WOOD_DARK);
    mesh_set_detail(m, old);
    // veranda with trade goods
    for (int i = 0; i < 4; i++) {
        mesh_box_c(m, 0.26f + 0.4f * i, 1.42f, 0.016f, 0.016f, 0, 0.27f, WOOD, WOOD);
    }
    shed_roof(m, x0, z1, x1, 1.46f, wh - 0.03f, 0.27f, FACE_NORTH, roof);
    mesh_box(m, 0.3f, 0, 1.22f, 0.7f, 0.08f, 1.34f, WOOD, WOOD);
    old = mesh_set_detail(m, 1);
    hcyl(m, 0, 0.33f, 0.45f, 0.1f, 1.27f, 0.02f, 6, 0x3e5a9a, 0x324a80);
    hcyl(m, 0, 0.47f, 0.6f, 0.1f, 1.29f, 0.02f, 6, RED_CLOTH, 0x8a2a2a);
    amphora_lo(m, 0.64f, 1.27f, 0.08f, 0.1f, CLAY);
    mesh_box_c(m, 1.12f, 1.28f, 0.045f, 0.045f, 0, 0.09f, WOOD_DARK, WOOD);
    mesh_box_c(m, 1.23f, 1.3f, 0.04f, 0.04f, 0, 0.08f, WOOD_DARK, WOOD);
    amphora_lo(m, 1.38f, 1.3f, 0, 0.12f, CLAY);
    amphora_lo(m, 1.45f, 1.27f, 0, 0.11f, color_scale(CLAY, 0.9f));
    person(m, 0.5f, 1.4f, 0, 0.2f, 0xa83232);
    mesh_set_detail(m, old);
    // wooden watchtower
    const float tx0 = 1.66f, tz0 = 0.14f, tx1 = 1.9f, tz1 = 0.38f;
    for (int i = 0; i < 4; i++) {
        mesh_box_c(m, i & 1 ? tx1 - 0.015f : tx0 + 0.015f, i & 2 ? tz1 - 0.015f : tz0 + 0.015f, 0.015f, 0.015f, 0,
            0.6f, WOOD, WOOD);
    }
    mesh_box(m, tx0 - 0.02f, 0.4f, tz0 - 0.02f, tx1 + 0.02f, 0.43f, tz1 + 0.02f, WOOD_DARK, WOOD);
    shape_low_wall(m, tx0 - 0.02f, tz0 - 0.02f, tx1 + 0.02f, tz1 + 0.02f, 0.43f, 0.07f, 0.015f, WOOD);
    shape_roof(m, tx0, tz0, tx1, tz1, 0.6f, 0.1f, SHAPE_ROOF_HIP, 0.03f, THATCH, WOOD);
    old = mesh_set_detail(m, 1);
    beam(m, v3(tx0 + 0.015f, 0.05f, tz1), v3(tx1 - 0.015f, 0.38f, tz1), 0.006f, WOOD_DARK);
    beam(m, v3(tx0 + 0.015f, 0.38f, tz1), v3(tx1 - 0.015f, 0.05f, tz1), 0.006f, WOOD_DARK);
    mesh_set_detail(m, old);
    // fence and banner
    mesh_box(m, 1.9f, 0, 0.5f, 1.93f, 0.12f, 1.93f, WOOD, WOOD_DARK);
    mesh_box(m, 1.15f, 0, 1.9f, 1.9f, 0.12f, 1.93f, WOOD, WOOD_DARK);
    mesh_box(m, INSET + 0.01f, 0, 1.9f, 0.7f, 0.12f, 1.93f, WOOD, WOOD_DARK);
    shape_flag(m, 1.4f, 1.72f, 0, 0.7f, WOOD_DARK, RED_CLOTH);
}

// ---------------------------------------------------------------------------------------------
// Natives

/** Round hut: battered mud wall, conical thatch with eaves, door facing +z */
static void round_hut(mesh *m, float cx, float cz, float r, float roof_top, int segments, color_t mud,
    color_t thatch, color_t band)
{
    float s = r / 0.27f;
    float wall_top = 0.22f * s;
    float wr[] = { r + 0.012f * s, r, r - 0.006f * s };
    float wh[] = { 0, wall_top * 0.5f, wall_top };
    shape_lathe(m, cx, 0, cz, wr, wh, 3, segments, mud, 0);
    float rr[] = { r - 0.012f * s, r + 0.09f * s, r + 0.072f * s, r * 0.6f, r * 0.2f, 0.0f };
    float rh[] = { wall_top + 0.02f * s, wall_top - 0.03f * s, wall_top - 0.005f * s,
        wall_top + (roof_top - wall_top) * 0.5f, wall_top + (roof_top - wall_top) * 0.88f, roof_top };
    shape_lathe(m, cx, 0, cz, rr, rh, 6, segments, thatch, 0);
    int old = mesh_set_detail(m, 1);
    // painted band and the bindings of the thatch
    float br[] = { r + 0.004f * s, r + 0.002f * s };
    float bh[] = { wall_top * 0.55f, wall_top * 0.75f };
    shape_lathe(m, cx, 0, cz, br, bh, 2, segments, band, 0);
    float y0 = wall_top + (roof_top - wall_top) * 0.3f;
    float t0 = 0.3f / 0.5f;
    float r0 = r + 0.072f * s + (r * 0.6f - r - 0.072f * s) * t0 + 0.008f * s;
    float kr[] = { r0, r0 - 0.03f * s };
    float kh[] = { 0, 0.03f * s * (roof_top - wall_top) / (r * 0.47f) };
    shape_lathe(m, cx, y0, cz, kr, kh, 2, segments, color_scale(thatch, 0.7f), 0);
    // top knot
    float nr[] = { r * 0.2f, r * 0.1f, 0.0f };
    float nh[] = { 0, 0.05f * s, 0.07f * s };
    shape_lathe(m, cx, roof_top - 0.03f * s, cz, nr, nh, 3, 6, color_scale(thatch, 0.75f), 0);
    mesh_set_detail(m, old);
    // door on the face that looks towards +z
    float d = r * cosf(PI_F / segments) + 0.004f;
    if ((segments / 2) % 2 == 1) {
        d = r + 0.004f; // a vertex points to +z: the door stands just out of it
    }
    float dh = wall_top * 0.8f;
    wquad(m, cx, cz + d, FACE_SOUTH, -0.045f * s, 0.045f * s, 0.0f, dh, 0, OPENING);
    old = mesh_set_detail(m, 1);
    wbox(m, cx, cz + d, FACE_SOUTH, -0.06f * s, -0.045f * s, 0, dh, 0, 0.012f, WOOD_DARK, WOOD);
    wbox(m, cx, cz + d, FACE_SOUTH, 0.045f * s, 0.06f * s, 0, dh, 0, 0.012f, WOOD_DARK, WOOD);
    wbox(m, cx, cz + d, FACE_SOUTH, -0.065f * s, 0.065f * s, dh, dh + 0.015f * s, 0, 0.014f, WOOD_DARK, WOOD);
    hcyl(m, 0, cx - 0.045f * s, cx + 0.045f * s, dh - 0.012f * s, cz + d + 0.012f, 0.011f * s, 5, LEATHER, 0);
    mesh_set_detail(m, old);
}

static void native_hut(mesh *m, unsigned int seed)
{
    color_t mud = color_vary(MUDBRICK, seed, 0.06f);
    color_t thatch = color_vary(THATCH, seed + 1, 0.06f);
    static const color_t BANDS[] = { 0xa83a2a, 0x2a2420, 0xc8963c, 0xe0d8c8 };
    mesh_flat(m, 0.08f, 0.08f, 0.92f, 0.92f, 0.004f, EARTH);
    round_hut(m, 0.44f, 0.44f, 0.27f, 0.66f, 10, mud, thatch, BANDS[hash(seed) % 4]);
    totem(m, 0.84f, 0.15f, 0.5f, seed);
    fire_pit(m, 0.82f, 0.8f, 0.055f, seed);
    if (seed & 4) {
        // drying rack with a hide
        beam(m, v3(0.1f, 0, 0.88f), v3(0.1f, 0.2f, 0.88f), 0.008f, WOOD);
        beam(m, v3(0.4f, 0, 0.88f), v3(0.4f, 0.2f, 0.88f), 0.008f, WOOD);
        beam(m, v3(0.09f, 0.19f, 0.88f), v3(0.41f, 0.19f, 0.88f), 0.006f, WOOD);
        mesh_box(m, 0.15f, 0.06f, 0.877f, 0.35f, 0.185f, 0.883f, 0xb08a5a, 0xb08a5a);
    } else {
        // small granary on stilts
        for (int i = 0; i < 4; i++) {
            mesh_box_c(m, 0.13f + 0.1f * (i & 1), 0.8f + 0.1f * (i >> 1), 0.008f, 0.008f, 0, 0.08f, WOOD, WOOD);
        }
        mesh_cylinder(m, 0.18f, 0.85f, 0.075f, 0.08f, 0.2f, 8, color_vary(0xa88a5a, seed, 0.05f), 0);
        mesh_cone(m, 0.18f, 0.85f, 0.1f, 0.19f, 0.3f, 8, thatch);
    }
    int old = mesh_set_detail(m, 1);
    float pr[] = { 0.03f, 0.04f, 0.025f, 0.03f };
    float ph[] = { 0, 0.04f, 0.08f, 0.09f };
    shape_lathe(m, 0.66f, 0, 0.9f, pr, ph, 4, 6, CLAY, 0);
    mesh_set_detail(m, old);
}

static void native_meeting(mesh *m, unsigned int seed)
{
    color_t mud = color_vary(MUDBRICK, seed, 0.05f);
    color_t thatch = color_vary(THATCH, seed + 1, 0.05f);
    const float cx = 1.0f, cz = 0.92f, r = 0.58f;
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.004f, EARTH);
    // wall
    float wr[] = { r + 0.025f, r, r - 0.01f };
    float wh[] = { 0, 0.15f, 0.3f };
    shape_lathe(m, cx, 0, cz, wr, wh, 3, 14, mud, 0);
    // two tiers of thatch
    float lr[] = { r - 0.02f, r + 0.14f, r + 0.12f, 0.36f };
    float lh[] = { 0.33f, 0.25f, 0.29f, 0.72f };
    shape_lathe(m, cx, 0, cz, lr, lh, 4, 14, thatch, 0);
    float ur[] = { 0.34f, 0.52f, 0.5f, 0.22f, 0.07f, 0.0f };
    float uh[] = { 0.7f, 0.62f, 0.66f, 0.96f, 1.1f, 1.14f };
    shape_lathe(m, cx, 0, cz, ur, uh, 6, 14, color_scale(thatch, 1.05f), 0);
    int old = mesh_set_detail(m, 1);
    float br[] = { r + 0.012f, r + 0.008f };
    float bh[] = { 0.12f, 0.18f };
    shape_lathe(m, cx, 0, cz, br, bh, 2, 14, 0xa83a2a, 0);
    mesh_set_detail(m, old);
    // poles out of the smoke hole
    for (int i = 0; i < 4; i++) {
        float a = PI_F / 4 + PI_F / 2 * i;
        beam(m, v3(cx + cosf(a) * 0.1f, 0.98f, cz + sinf(a) * 0.1f), v3(cx - cosf(a) * 0.06f, 1.27f,
            cz - sinf(a) * 0.06f), 0.012f, WOOD_DARK);
    }
    // entrance passage with its own thatch roof
    walls(m, 0.86f, cz + r - 0.08f, 1.14f, 1.74f, 0, 0.22f, mud, color_scale(mud, 0.8f));
    shape_roof(m, 0.86f, cz + r - 0.08f, 1.14f, 1.74f, 0.22f, 0.11f, SHAPE_ROOF_GABLE_Z, 0.035f, thatch, mud);
    door(m, 1.0f, 1.74f, 0, 0.12f, 0.17f, FACE_SOUTH, 0, WOOD_DARK, OPENING);
    // totems by the entrance and behind the lodge
    totem(m, 0.55f, 1.74f, 0.78f, seed);
    totem(m, 1.45f, 1.74f, 0.78f, seed + 5);
    fire_pit(m, 1.62f, 1.4f, 0.08f, seed);
    // drums and a hide on a frame
    float dr[] = { 0.05f, 0.055f, 0.05f };
    float dh[] = { 0, 0.04f, 0.09f };
    shape_lathe(m, 0.3f, 0, 1.5f, dr, dh, 3, 6, 0x8a5a32, 0);
    old = mesh_set_detail(m, 1);
    disc(m, 0.3f, 0.09f, 1.5f, 0.05f, 6, 0xd8c8a0);
    beam(m, v3(0.16f, 0, 0.35f), v3(0.16f, 0.32f, 0.35f), 0.009f, WOOD);
    beam(m, v3(0.16f, 0, 0.7f), v3(0.16f, 0.32f, 0.7f), 0.009f, WOOD);
    beam(m, v3(0.16f, 0.3f, 0.34f), v3(0.16f, 0.3f, 0.71f), 0.007f, WOOD);
    mesh_box(m, 0.157f, 0.1f, 0.4f, 0.163f, 0.29f, 0.65f, 0xb08a5a, 0xb08a5a);
    mesh_set_detail(m, old);
}

static void native_crops(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0.04f, 0.04f, 0.96f, 0.96f, 0.006f, TILLED);
    for (int r = 0; r < 4; r++) {
        float z = 0.16f + 0.225f * r;
        mesh_gable_roof(m, 0.08f, z - 0.075f, 0.92f, z + 0.075f, 0.006f, 0.045f, 0,
            color_vary(TILLED, seed + (unsigned int) r, 0.06f), color_scale(TILLED, 0.85f));
        if (r & 1) {
            // squash and beans between the maize rows
            for (int i = 0; i < 4; i++) {
                float x = 0.16f + 0.2f * i + 0.05f * rnd(seed, r * 10 + i);
                float pr[] = { 0.025f, 0.035f, 0.02f, 0.0f };
                float ph[] = { 0, 0.02f, 0.04f, 0.045f };
                shape_lathe(m, x, 0.045f, z + 0.02f * (rnd(seed, i + 40) - 0.5f), pr, ph, 4, 5,
                    i & 1 ? 0xd88a2e : 0xc8a03a, 0);
                int old = mesh_set_detail(m, 1);
                mesh_quad_out(m, v3(x - 0.06f, 0.05f, z - 0.03f), v3(x + 0.02f, 0.06f, z - 0.05f),
                    v3(x + 0.05f, 0.05f, z + 0.03f), v3(x - 0.03f, 0.055f, z + 0.05f), v3(x, 0, z), 0x5f8a34);
                mesh_set_detail(m, old);
            }
        } else {
            for (int i = 0; i < 6; i++) {
                float x = 0.13f + 0.145f * i + 0.03f * (rnd(seed, r * 10 + i) - 0.5f);
                float zz = z + 0.03f * (rnd(seed, r * 10 + i + 5) - 0.5f);
                float h = 0.11f + 0.025f * rnd(seed, r * 10 + i + 9);
                mesh_cone(m, x, zz, 0.012f, 0.04f, h, 4, MAIZE);
                int old = mesh_set_detail(m, 1);
                for (int k = 0; k < 2; k++) {
                    float a = k * 2.2f + rnd(seed, i + r * 7) * 3.0f;
                    vec3 base = v3(x, 0.05f + 0.04f * k, zz);
                    vec3 tip = v3(x + cosf(a) * 0.06f, 0.08f + 0.04f * k, zz + sinf(a) * 0.06f);
                    vec3 side = v3(-sinf(a) * 0.01f, 0, cosf(a) * 0.01f);
                    mesh_tri_out(m, v3_add(base, side), v3_sub(base, side), tip, v3(x, -1, zz), 0x7a9a3c);
                    mesh_tri_out(m, v3_add(base, side), v3_sub(base, side), tip, v3(x, 1, zz), 0x5a7a2c);
                }
                mesh_box_c(m, x + 0.012f, zz, 0.008f, 0.008f, h * 0.55f, h * 0.55f + 0.035f, 0xd8b04a, 0xe0c060);
                mesh_cone(m, x, zz, 0.01f, h - 0.005f, h + 0.015f, 3, 0xc8a85a);
                mesh_set_detail(m, old);
            }
        }
    }
    // a scarecrow pole
    int old = mesh_set_detail(m, 1);
    beam(m, v3(0.9f, 0, 0.9f), v3(0.9f, 0.17f, 0.9f), 0.006f, WOOD);
    beam(m, v3(0.85f, 0.14f, 0.9f), v3(0.95f, 0.14f, 0.9f), 0.005f, WOOD);
    mesh_box_c(m, 0.9f, 0.9f, 0.02f, 0.015f, 0.08f, 0.15f, 0xb08a5a, 0xb08a5a);
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Water supply

static void reservoir(mesh *m, unsigned int seed)
{
    color_t stone = color_vary(0x968e80, seed, 0.03f);
    color_t recess = color_scale(stone, 0.72f);
    color_t light = color_scale(stone, 1.12f);
    const float a = 0.12f, b = 2.88f, top = 0.52f;
    box_faces(m, INSET, 0, INSET, 3 - INSET, 0.06f, 3 - INSET, PLINTH, PLINTH, FACES_ALL | TOP_FACE);
    box_faces(m, a, 0.06f, a, b, top, b, stone, stone, FACES_ALL);
    // blind arcades: pilasters and arched recesses on every side
    const int bays = 5;
    float bay = (b - a) / bays;
    for (int f = 0; f < 4; f++) {
        vec3 n = face_n(f);
        float fx = 1.5f + n.x * (b - 1.5f), fz = 1.5f + n.z * (b - 1.5f);
        for (int i = 0; i < bays; i++) {
            float s = -1.38f + bay * (i + 0.5f);
            wquad(m, fx, fz, f, s - 0.14f, s + 0.14f, 0.08f, 0.29f, 0.002f, recess);
            whalf_disc(m, fx, fz, f, s, 0.29f, 0.14f, 0.002f, 6, recess);
            int old = mesh_set_detail(m, 1);
            wbox(m, fx, fz, f, s - 0.016f, s + 0.016f, 0.41f, 0.45f, 0, 0.02f, light, light);
            wbox(m, fx, fz, f, s - 0.16f, s + 0.16f, 0.06f, 0.09f, 0, 0.012f, light, light);
            mesh_set_detail(m, old);
        }
        for (int i = 1; i < bays; i++) {
            float s = -1.38f + bay * i;
            wbox(m, fx, fz, f, s - 0.04f, s + 0.04f, 0.06f, 0.44f, 0, 0.025f, color_scale(stone, 0.95f), light);
        }
    }
    box_faces(m, a - 0.03f, 0.44f, a - 0.03f, b + 0.03f, 0.48f, b + 0.03f, light, light, FACES_ALL);
    // parapet and the water inside
    shape_low_wall(m, a - 0.02f, a - 0.02f, b + 0.02f, b + 0.02f, top, 0.075f, 0.12f, light);
    mesh_flat(m, a + 0.1f, a + 0.1f, b - 0.1f, b - 0.1f, top + 0.045f, WATER);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float x = 0.5f + 2.0f * rnd(seed, i), z = 0.5f + 2.0f * rnd(seed, i + 7);
        mesh_flat(m, x - 0.12f, z - 0.015f, x + 0.12f, z + 0.015f, top + 0.05f, 0x6a9ccc);
    }
    mesh_set_detail(m, old);
    // corner piers with caps
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? 3 - INSET - 0.15f : INSET + 0.15f;
        float z = i & 2 ? 3 - INSET - 0.15f : INSET + 0.15f;
        mesh_box_c(m, x, z, 0.15f, 0.15f, 0.0f, 0.62f, color_scale(stone, 0.96f), light);
        mesh_box_c(m, x, z, 0.17f, 0.17f, 0.62f, 0.66f, light, light);
        mesh_pyramid(m, x - 0.15f, z - 0.15f, x + 0.15f, z + 0.15f, 0.66f, 0.08f, stone);
    }
    // inlets in the middle of the sides and a fountain in the middle
    for (int f = 0; f < 4; f++) {
        vec3 n = face_n(f);
        float fx = 1.5f + n.x * (b - 1.5f), fz = 1.5f + n.z * (b - 1.5f);
        wbox(m, fx, fz, f, -0.14f, 0.14f, top - 0.04f, top + 0.1f, -0.1f, 0.09f, light, light);
        old = mesh_set_detail(m, 1);
        float ix0 = fminf(1.5f + n.x * 1.3f, 1.5f + n.x * 1.5f) - fabsf(n.z) * 0.08f;
        float ix1 = fmaxf(1.5f + n.x * 1.3f, 1.5f + n.x * 1.5f) + fabsf(n.z) * 0.08f;
        float iz0 = fminf(1.5f + n.z * 1.3f, 1.5f + n.z * 1.5f) - fabsf(n.x) * 0.08f;
        float iz1 = fmaxf(1.5f + n.z * 1.3f, 1.5f + n.z * 1.5f) + fabsf(n.x) * 0.08f;
        mesh_flat(m, ix0, iz0, ix1, iz1, top + 0.104f, WATER);
        wquad(m, 1.5f + n.x * 1.27f, 1.5f + n.z * 1.27f, (f + 2) & 3, -0.08f, 0.08f, top + 0.045f, top + 0.104f,
            0.004f, SPRAY);
        mesh_set_detail(m, old);
    }
    float pr[] = { 0.2f, 0.2f, 0.14f, 0.14f, 0.07f, 0.06f, 0.15f, 0.16f, 0.13f };
    float ph[] = { 0, 0.06f, 0.06f, 0.1f, 0.12f, 0.2f, 0.25f, 0.27f, 0.27f };
    shape_lathe(m, 1.5f, top, 1.5f, pr, ph, 9, 10, light, 0);
    disc(m, 1.5f, top + 0.265f, 1.5f, 0.13f, 10, WATER_LIGHT);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float ang = PI_F / 4 + PI_F / 2 * i;
        vec3 p0 = v3(1.5f + cosf(ang) * 0.16f, top + 0.27f, 1.5f + sinf(ang) * 0.16f);
        vec3 p1 = v3(1.5f + cosf(ang) * 0.24f, top + 0.12f, 1.5f + sinf(ang) * 0.24f);
        vec3 p2 = v3(1.5f + cosf(ang) * 0.27f, top + 0.05f, 1.5f + sinf(ang) * 0.27f);
        beam(m, p0, p1, 0.012f, SPRAY);
        beam(m, p1, p2, 0.012f, SPRAY);
    }
    mesh_set_detail(m, old);
}

static void fountain(mesh *m, unsigned int seed)
{
    color_t marble = color_vary(MARBLE, seed, 0.02f);
    mesh_box(m, 0.08f, 0, 0.08f, 0.92f, 0.02f, 0.92f, PLINTH, PAVING);
    mesh_box(m, 0.12f, 0.02f, 0.12f, 0.88f, 0.035f, 0.88f, MARBLE_SHADE, MARBLE_SHADE);
    // moulded basin
    float br[] = { 0.36f, 0.372f, 0.35f, 0.35f, 0.38f, 0.38f, 0.335f, 0.335f };
    float bh[] = { 0, 0.015f, 0.03f, 0.1f, 0.115f, 0.135f, 0.135f, 0.1f };
    shape_lathe(m, 0.5f, 0.035f, 0.5f, br, bh, 8, 12, marble, 0);
    disc(m, 0.5f, 0.145f, 0.5f, 0.336f, 12, WATER_LIGHT);
    // pedestal, upper bowl and a bronze statue pouring water
    float pr[] = { 0.075f, 0.08f, 0.055f, 0.045f, 0.05f, 0.035f, 0.03f, 0.13f, 0.145f, 0.125f };
    float ph[] = { 0, 0.012f, 0.035f, 0.13f, 0.15f, 0.165f, 0.18f, 0.22f, 0.235f, 0.235f };
    shape_lathe(m, 0.5f, 0.13f, 0.5f, pr, ph, 10, 10, marble, 0);
    disc(m, 0.5f, 0.36f, 0.5f, 0.126f, 10, WATER_LIGHT);
    float sr[] = { 0.035f, 0.035f };
    float sh[] = { 0, 0.04f };
    shape_lathe(m, 0.5f, 0.34f, 0.5f, sr, sh, 2, 6, marble, 2);
    shape_statue_figure(m, 0.5f, 0.5f, 0.38f, 0.2f, MARBLE);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float ang = PI_F / 4 + PI_F / 2 * i;
        vec3 p0 = v3(0.5f + cosf(ang) * 0.14f, 0.365f, 0.5f + sinf(ang) * 0.14f);
        vec3 p1 = v3(0.5f + cosf(ang) * 0.2f, 0.27f, 0.5f + sinf(ang) * 0.2f);
        vec3 p2 = v3(0.5f + cosf(ang) * 0.23f, 0.15f, 0.5f + sinf(ang) * 0.23f);
        beam(m, p0, p1, 0.007f, SPRAY);
        beam(m, p1, p2, 0.007f, SPRAY);
        // lion-head spouts on the rim
        float sa = PI_F / 2 * i;
        vec3 q = v3(0.5f + cosf(sa) * 0.355f, 0.17f, 0.5f + sinf(sa) * 0.355f);
        mesh_box_c(m, q.x, q.z, 0.016f, 0.016f, 0.165f, 0.195f, MARBLE_SHADE, MARBLE);
        beam(m, v3(0.5f + cosf(sa) * 0.335f, 0.18f, 0.5f + sinf(sa) * 0.335f),
            v3(0.5f + cosf(sa) * 0.27f, 0.145f, 0.5f + sinf(sa) * 0.27f), 0.006f, SPRAY);
    }
    beam(m, v3(0.5f + 0.03f, 0.575f, 0.5f), v3(0.5f + 0.07f, 0.37f, 0.5f), 0.006f, SPRAY);
    mesh_set_detail(m, old);
}

static void well(mesh *m, unsigned int seed)
{
    color_t stone = color_vary(0xb0a898, seed, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.06f);
    mesh_box(m, 0.18f, 0, 0.18f, 0.82f, 0.03f, 0.82f, PLINTH, PAVING);
    float wr[] = { 0.18f, 0.18f, 0.165f, 0.165f, 0.19f, 0.19f, 0.14f, 0.14f };
    float wh[] = { 0, 0.02f, 0.035f, 0.17f, 0.18f, 0.205f, 0.205f, 0.1f };
    shape_lathe(m, 0.5f, 0.03f, 0.5f, wr, wh, 8, 10, stone, 0);
    disc(m, 0.5f, 0.14f, 0.5f, 0.142f, 10, 0x1e2a3a);
    // posts, windlass, rope and bucket
    mesh_box_c(m, 0.3f, 0.5f, 0.022f, 0.022f, 0.03f, 0.44f, WOOD, WOOD);
    mesh_box_c(m, 0.7f, 0.5f, 0.022f, 0.022f, 0.03f, 0.44f, WOOD, WOOD);
    hcyl(m, 0, 0.32f, 0.68f, 0.34f, 0.5f, 0.022f, 6, WOOD, WOOD_DARK);
    shape_roof(m, 0.24f, 0.36f, 0.76f, 0.64f, 0.44f, 0.1f, SHAPE_ROOF_GABLE_X, 0.03f, roof, WOOD);
    int old = mesh_set_detail(m, 1);
    hcyl(m, 0, 0.45f, 0.55f, 0.34f, 0.5f, 0.027f, 6, 0xb8a070, 0);
    beam(m, v3(0.72f, 0.34f, 0.5f), v3(0.76f, 0.34f, 0.5f), 0.006f, WOOD_DARK);
    beam(m, v3(0.76f, 0.34f, 0.5f), v3(0.76f, 0.28f, 0.5f), 0.006f, WOOD_DARK);
    beam(m, v3(0.76f, 0.28f, 0.5f), v3(0.79f, 0.28f, 0.5f), 0.008f, WOOD);
    beam(m, v3(0.5f, 0.318f, 0.5f + 0.02f), v3(0.5f, 0.26f, 0.5f + 0.02f), 0.003f, 0xb8a070);
    bucket(m, 0.5f, 0.52f, 0.21f, 0.03f, WOOD);
    bucket(m, 0.3f, 0.72f, 0.03f, 0.03f, WOOD);
    amphora_lo(m, 0.22f, 0.25f, 0, 0.13f, CLAY);
    mesh_set_detail(m, old);
    shape_pool(m, 0.6f, 0.74f, 0.9f, 0.88f, 0, 0.07f, stone, WATER);
}

// ---------------------------------------------------------------------------------------------
// Ruins

static void burning_ruin(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    mesh_flat(m, 0.03f, 0.03f, 0.97f, 0.97f, 0.008f, CHARRED);
    // broken walls, blackened by smoke
    for (int f = 0; f < 4; f++) {
        vec3 n = face_n(f);
        float fx = 0.5f + n.x * 0.38f, fz = 0.5f + n.z * 0.38f;
        float s = -0.38f;
        for (int k = 0; s < 0.38f && k < 5; k++) {
            float len = 0.1f + 0.14f * rnd(seed, f * 10 + k);
            float s1 = fminf(s + len, 0.38f);
            float h = rnd(seed, f * 10 + k + 5) < 0.3f ? 0 : 0.04f + 0.2f * rnd(seed, f * 10 + k + 7);
            if (h > 0) {
                wbox(m, fx, fz, f, s, s1, 0, h, -0.06f, 0, SOOT, CHARRED);
            }
            s = s1;
        }
    }
    // fallen beams, ash heaps, embers and broken roof tiles
    for (int i = 0; i < 3; i++) {
        float x = 0.25f + 0.5f * rnd(seed, i + 30), z = 0.25f + 0.5f * rnd(seed, i + 33);
        float a = rnd(seed, i + 36) * 6.28f;
        beam(m, v3(x - cosf(a) * 0.2f, 0.02f, z - sinf(a) * 0.2f), v3(x + cosf(a) * 0.2f, 0.06f + 0.08f * rnd(seed, i),
            z + sinf(a) * 0.2f), 0.018f, 0x231d19);
    }
    for (int i = 0; i < 2; i++) {
        float x = 0.3f + 0.4f * rnd(seed, i + 40), z = 0.3f + 0.4f * rnd(seed, i + 42);
        float pr[] = { 0.12f, 0.08f, 0.0f };
        float ph[] = { 0, 0.04f, 0.06f };
        shape_lathe(m, x, 0.008f, z, pr, ph, 3, 6, i ? 0x5a5450 : 0x6a625a, 0);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 8; i++) {
        float x = 0.15f + 0.7f * rnd(seed, i + 50), z = 0.15f + 0.7f * rnd(seed, i + 60);
        if (i < 4) {
            mesh_box_c(m, x, z, 0.015f, 0.01f, 0.008f, 0.02f, EMBER, 0xe8782e);
        } else {
            mesh_box_c(m, x, z, 0.025f, 0.018f, 0.008f, 0.016f, TERRACOTTA_DARK, TERRACOTTA);
        }
    }
    mesh_set_detail(m, old);
}

static void rubble_building(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    int size = b->size > 0 ? b->size : 1;
    if (size > 5) {
        size = 5;
    }
    float n = (float) size;
    mesh_flat(m, 0.04f, 0.04f, n - 0.04f, n - 0.04f, 0.004f, 0x948e84);
    for (int tx = 0; tx < size; tx++) {
        for (int tz = 0; tz < size; tz++) {
            unsigned int s = seed * 131u + (unsigned int) (tx * 7 + tz * 13);
            int mounds = size >= 4 ? 1 : 2;
            for (int k = 0; k < mounds; k++) {
                float r = 0.18f + 0.14f * rnd(s, k * 5 + 1);
                float h = 0.05f + 0.07f * rnd(s, k * 5 + 2);
                float cx = tx + 0.5f + 0.36f * (rnd(s, k * 5 + 3) - 0.5f);
                float cz = tz + 0.5f + 0.36f * (rnd(s, k * 5 + 4) - 0.5f);
                float pr[] = { r, r * 0.6f, r * 0.2f, 0.0f };
                float ph[] = { 0, h * 0.55f, h * 0.95f, h };
                shape_lathe(m, cx, 0, cz, pr, ph, 4, 5, color_vary(k ? 0xa89a88 : 0x9a948a, s + (unsigned int) k, 0.06f),
                    0);
            }
            for (int i = 0; i < 4; i++) {
                float x = tx + 0.15f + 0.7f * rnd(s, i + 10), z = tz + 0.15f + 0.7f * rnd(s, i + 20);
                float a = 0.03f + 0.035f * rnd(s, i + 30);
                float ang = rnd(s, i + 35) * 6.28f;
                color_t c = i == 0 ? color_vary(PLASTER, s + 1, 0.08f) : color_vary(STONE, s + (unsigned int) i, 0.1f);
                beam(m, v3(x - cosf(ang) * a, a * 0.7f, z - sinf(ang) * a),
                    v3(x + cosf(ang) * a, a * (0.5f + rnd(s, i + 40)), z + sinf(ang) * a), a * 0.7f, c);
            }
            int old = mesh_set_detail(m, 1);
            for (int i = 0; i < 3; i++) {
                float x = tx + 0.12f + 0.76f * rnd(s, i + 50), z = tz + 0.12f + 0.76f * rnd(s, i + 60);
                mesh_box_c(m, x, z, 0.03f, 0.02f, 0, 0.012f, TERRACOTTA_DARK, TERRACOTTA);
            }
            if (rnd(s, 70) < 0.4f) {
                float x = tx + 0.2f + 0.6f * rnd(s, 71), z = tz + 0.2f + 0.6f * rnd(s, 72);
                float ang = rnd(s, 73) * 6.28f;
                beam(m, v3(x - cosf(ang) * 0.18f, 0.01f, z - sinf(ang) * 0.18f),
                    v3(x + cosf(ang) * 0.18f, 0.09f, z + sinf(ang) * 0.18f), 0.014f, WOOD_DARK);
            }
            mesh_set_detail(m, old);
        }
    }
    // a broken wall stub or column drum
    float x = 0.3f + (n - 0.6f) * rnd(seed, 80);
    if (seed & 1) {
        mesh_box(m, x - 0.15f, 0, 0.12f, x + 0.12f, 0.12f + 0.08f * rnd(seed, 81), 0.2f, color_vary(PLASTER, seed, 0.06f),
            STONE);
    } else {
        hcyl(m, 0, x - 0.12f, x + 0.12f, 0.06f, 0.25f, 0.06f, 8, MARBLE_SHADE, MARBLE);
    }
}

// ---------------------------------------------------------------------------------------------

int models_services(mesh *out, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 747796405u + 12345u;
    switch (b->type) {
        case BUILDING_DOCTOR: doctor(out, seed); return MODEL_ROTATABLE;
        case BUILDING_HOSPITAL: hospital(out, seed); return MODEL_ROTATABLE;
        case BUILDING_BATHHOUSE: bathhouse(out, seed); return MODEL_ROTATABLE;
        case BUILDING_BARBER: barber(out, seed); return MODEL_ROTATABLE;
        case BUILDING_SCHOOL: school(out, seed); return MODEL_ROTATABLE;
        case BUILDING_ACADEMY: academy(out, seed); return MODEL_ROTATABLE;
        case BUILDING_LIBRARY: library(out, seed); return MODEL_ROTATABLE;
        case BUILDING_PREFECTURE: prefecture(out, seed); return MODEL_ROTATABLE;
        case BUILDING_ENGINEERS_POST: engineers_post(out, seed); return MODEL_ROTATABLE;
        case BUILDING_MISSION_POST: mission_post(out, seed); return MODEL_ROTATABLE;
        case BUILDING_NATIVE_HUT: native_hut(out, seed); return MODEL_ROTATABLE;
        case BUILDING_NATIVE_MEETING: native_meeting(out, seed); return MODEL_ROTATABLE;
        case BUILDING_NATIVE_CROPS: native_crops(out, seed); return MODEL_ROTATABLE;
        case BUILDING_RESERVOIR: reservoir(out, seed); return MODEL_ROTATABLE;
        case BUILDING_FOUNTAIN: fountain(out, seed); return MODEL_ROTATABLE;
        case BUILDING_WELL: well(out, seed); return MODEL_ROTATABLE;
        case BUILDING_BURNING_RUIN: burning_ruin(out, b); return MODEL_ROTATABLE;
        default:
            if (b->state == BUILDING_STATE_RUBBLE) {
                rubble_building(out, b);
                return MODEL_ROTATABLE;
            }
            return -1;
    }
}
