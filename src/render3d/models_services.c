// Health, education, prefecture, engineers, water supply, native buildings and ruins

#include "models_internal.h"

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

#define EARTH 0xa88f66
#define TILLED 0x977650
#define WATER_LIGHT 0x5d98c6
#define SPRAY 0xa8d0ea
#define CHARRED 0x2c2622
#define SOOT 0x4e4740
#define EMBER 0xd0582a
#define LEATHER 0x8a5a32
#define MAIZE 0x6a8a32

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

/** The paved plot most small buildings stand on in the game's pictures: a cream kerb round pink paving */
static void paved_plot(mesh *m, float x0, float z0, float x1, float z1, unsigned int seed)
{
    color_t kerb = color_vary(0xe0d4a4, seed, 0.03f);
    color_t pink = color_vary(0xc89a8c, seed + 1, 0.04f);
    box_faces(m, x0, 0, z0, x1, 0.04f, z1, color_scale(kerb, 0.88f), kerb, FACES_ALL | TOP_FACE);
    box_faces(m, x0 + 0.05f, 0.04f, z0 + 0.05f, x1 - 0.05f, 0.045f, z1 - 0.05f, pink, pink, FACES_ALL | TOP_FACE);
}

/**
 * Doctor as the game draws it: a little cream stone clinic, its gable with a carved pediment and
 * three arched openings to the south, a tiled porch on two columns on the east side.
 */
static void doctor(mesh *m, unsigned int seed)
{
    color_t stone = color_vary(0xd8cca2, seed, 0.03f);
    color_t roof = color_vary(0xa0503a, seed + 1, 0.05f);
    const float x0 = 0.14f, z0 = 0.12f, x1 = 0.74f, z1 = 0.86f, y0 = 0.045f, wh = 0.34f;
    paved_plot(m, 0.04f, 0.04f, 0.96f, 0.96f, seed + 2);
    box_faces(m, x0 - 0.03f, y0, z0 - 0.03f, x1 + 0.03f, y0 + 0.04f, z1 + 0.03f, color_scale(stone, 0.85f), stone,
        FACES_ALL | TOP_FACE);
    walls(m, x0, z0, x1, z1, y0 + 0.04f, wh - 0.04f, stone, color_scale(stone, 0.85f));
    // three arches between pilasters on the south front
    for (int i = 0; i < 3; i++) {
        float sx = (i - 1) * 0.18f;
        door(m, (x0 + x1) / 2 + sx, z1, y0 + 0.04f, 0.1f, 0.2f, FACE_SOUTH, 1, stone, OPENING);
    }
    for (int i = 0; i < 4; i++) {
        float sx = -0.27f + 0.18f * i;
        wbox(m, (x0 + x1) / 2, z1, FACE_SOUTH, sx - 0.02f, sx + 0.02f, y0 + 0.04f, y0 + wh, 0, 0.02f,
            color_scale(stone, 0.92f), stone);
    }
    pediment_roof(m, x0, z0, x1, z1, y0 + wh, 0.05f, 0.2f, 1, roof, stone);
    // the porch on the east side
    const float py = 0.3f;
    box_faces(m, x1, y0, 0.36f, 0.9f, y0 + 0.03f, 0.8f, color_scale(stone, 0.85f), stone, FACES_ALL | TOP_FACE);
    col(m, 0.86f, 0.42f, y0 + 0.03f, py, 0.018f, stone);
    col(m, 0.86f, 0.74f, y0 + 0.03f, py, 0.018f, stone);
    box_faces(m, x1, py, 0.39f, 0.9f, py + 0.03f, 0.77f, stone, stone, FACES_ALL | TOP_FACE);
    shed_roof(m, x1 - 0.01f, 0.36f, 0.93f, 0.8f, py + 0.12f, py + 0.04f, FACE_WEST, roof);
    door(m, x1, 0.58f, y0 + 0.03f, 0.1f, 0.18f, FACE_EAST, 0, stone, 0x6a4428);
    int old = mesh_set_detail(m, 1);
    wbox(m, (x0 + x1) / 2, z1 + 0.03f, FACE_SOUTH, -0.06f, 0.06f, y0 + wh + 0.1f, y0 + wh + 0.16f, 0, 0.006f,
        color_scale(stone, 0.8f), stone);
    mesh_set_detail(m, old);
}

/**
 * Barber as the game draws it: a flat-roofed L-shaped shop, a white arched wing and an ashlar wing
 * either side of a dark doorway under a tiled canopy, towels laid out in front.
 */
static void barber(mesh *m, unsigned int seed)
{
    color_t plaster = color_vary(0xece4d0, seed, 0.03f);
    color_t ashlar = color_vary(0xc4b48c, seed + 1, 0.04f);
    color_t top = color_vary(0xe0bc94, seed + 2, 0.04f);
    color_t roof = color_vary(0xb85a3a, seed + 3, 0.05f);
    const float y0 = 0.045f, h = 0.56f;
    paved_plot(m, 0.04f, 0.04f, 0.96f, 0.96f, seed + 4);
    // the back of the shop and its two wings
    box_faces(m, 0.12f, y0, 0.14f, 0.86f, y0 + h, 0.52f, plaster, top, FACES_ALL | TOP_FACE);
    box_faces(m, 0.12f, y0, 0.52f, 0.32f, y0 + h, 0.84f, plaster, top, FACES_ALL | TOP_FACE);
    box_faces(m, 0.62f, y0, 0.52f, 0.86f, y0 + h, 0.84f, ashlar, top, FACES_ALL | TOP_FACE);
    // parapets round the flat roofs
    box_faces(m, 0.11f, y0 + h, 0.13f, 0.87f, y0 + h + 0.035f, 0.17f, color_scale(top, 0.9f), top, FACES_ALL | TOP_FACE);
    box_faces(m, 0.83f, y0 + h, 0.13f, 0.87f, y0 + h + 0.035f, 0.85f, color_scale(top, 0.9f), top, FACES_ALL | TOP_FACE);
    box_faces(m, 0.61f, y0 + h, 0.81f, 0.87f, y0 + h + 0.035f, 0.85f, color_scale(top, 0.9f), top, FACES_ALL | TOP_FACE);
    box_faces(m, 0.11f, y0 + h, 0.13f, 0.15f, y0 + h + 0.035f, 0.85f, color_scale(top, 0.9f), top, FACES_ALL | TOP_FACE);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        // courses of the ashlar
        float y = y0 + 0.12f + 0.12f * i;
        box_faces(m, 0.615f, y, 0.515f, 0.865f, y + 0.008f, 0.845f, color_scale(ashlar, 0.8f), ashlar, FACES_ALL);
    }
    mesh_set_detail(m, old);
    // white arch on the west wing, the dark doorway under a tiled canopy
    door(m, 0.22f, 0.84f, y0, 0.12f, 0.3f, FACE_SOUTH, 1, plaster, color_scale(plaster, 0.78f));
    door(m, 0.47f, 0.52f, y0, 0.26f, 0.32f, FACE_SOUTH, 0, color_scale(plaster, 0.9f), OPENING);
    shed_roof(m, 0.32f, 0.52f, 0.62f, 0.72f, y0 + 0.44f, y0 + 0.36f, FACE_NORTH, roof);
    // towels and a stool in front
    box_faces(m, 0.34f, y0, 0.78f, 0.58f, y0 + 0.05f, 0.92f, 0xf0f0ea, 0xf8f8f2, FACES_ALL | TOP_FACE);
    old = mesh_set_detail(m, 1);
    shrub(m, 0.58f, 0.62f, y0, 0.04f, 0.1f, LEAF);
    mesh_box_c(m, 0.7f, 0.9f, 0.04f, 0.04f, y0, y0 + 0.08f, 0xd8c8a0, 0xe8dcc0);
    mesh_set_detail(m, old);
}

/**
 * Hospital as the game draws it: a tall plastered hall with a pedimented gable to the south, a lower
 * colonnaded wing under a lean-to roof along its south side, and on the east side two rows of small
 * windows, tall corner pilasters and an entrance porch over a half-round paved forecourt.
 */
static void hospital(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(0xe6dcc2, seed, 0.03f);
    color_t stone = color_vary(0xd8ccaa, seed + 1, 0.03f);
    color_t roof = color_vary(0xa8543c, seed + 2, 0.05f);
    const float y0 = 0.045f, x0 = 0.8f, z0 = 0.25f, x1 = 2.4f, z1 = 2.1f, wh = 1.22f;
    paved_plot(m, 0.04f, 0.04f, 2.96f, 2.96f, seed + 3);
    // the hall
    walls(m, x0, z0, x1, z1, y0, wh, wall, stone);
    pediment_roof(m, x0 - 0.02f, z0 - 0.02f, x1 + 0.02f, z1 + 0.02f, y0 + wh, 0.09f, 0.42f, 1, roof, stone);
    for (int row = 0; row < 2; row++) {
        float y = y0 + 0.5f + 0.45f * row;
        for (int i = 0; i < 5; i++) {
            float z = z0 + 0.25f + 0.3f * i;
            if (row == 0 && i == 2) {
                continue; // the porch
            }
            wquad(m, x1, z, FACE_EAST, -0.04f, 0.04f, y, y + 0.09f, 0.003f, OPENING);
        }
        win(m, x0 + 0.4f + 0.45f * row, z1, y0 + 0.6f + 0.1f * row, 0.12f, 0.28f, FACE_SOUTH, 1, stone, OPENING);
    }
    for (int i = 0; i < 2; i++) {
        float z = i ? z1 - 0.06f : z0 + 0.06f;
        col(m, x1 + 0.05f, z, y0, y0 + wh, 0.05f, stone);
    }
    // the colonnaded wing on the south side
    const float wz0 = z1, wz1 = 2.7f, wx0 = 0.35f, wx1 = 1.95f, wy = 0.62f;
    box_faces(m, wx0, y0, wz0, wx1, y0 + wy, wz1 - 0.14f, wall, wall, FACES_ALL);
    for (int i = 0; i < 7; i++) {
        float x = wx0 + 0.06f + (wx1 - wx0 - 0.12f) * i / 6;
        col(m, x, wz1 - 0.05f, y0, y0 + wy - 0.05f, 0.035f, stone);
        if (i < 6) {
            door(m, x + (wx1 - wx0 - 0.12f) / 12, wz1 - 0.14f, y0, 0.12f, 0.4f, FACE_SOUTH, 1, wall, OPENING);
        }
    }
    box_faces(m, wx0, y0 + wy - 0.05f, wz1 - 0.1f, wx1, y0 + wy, wz1, stone, stone, FACES_ALL);
    box_faces(m, wx0, y0 + wy - 0.05f, wz0, wx0 + 0.06f, y0 + wy, wz1, stone, stone, FACES_ALL);
    shed_roof(m, wx0 - 0.04f, wz0 - 0.05f, wx1 + 0.04f, wz1 + 0.06f, y0 + wy + 0.28f, y0 + wy, FACE_NORTH, roof);
    // the entrance porch and its half-round forecourt on the east side
    const float pc = 1.15f, py = 0.62f;
    float fr[] = { 0.5f, 0.5f };
    float fh[] = { 0, 0.03f };
    int first = m->count;
    shape_lathe(m, x1, y0, pc, fr, fh, 2, 16, color_vary(0xe8dcbc, seed + 4, 0.03f), 2);
    // keep the half in front of the wall
    for (int i = first; i < m->count; i++) {
        if (m->v[i].x < x1) {
            m->v[i].x = x1;
        }
    }
    col(m, x1 + 0.28f, pc - 0.2f, y0 + 0.03f, py, 0.03f, stone);
    col(m, x1 + 0.28f, pc + 0.2f, y0 + 0.03f, py, 0.03f, stone);
    box_faces(m, x1, py, pc - 0.26f, x1 + 0.33f, py + 0.05f, pc + 0.26f, stone, stone, FACES_ALL | TOP_FACE);
    shape_roof(m, x1, pc - 0.28f, x1 + 0.36f, pc + 0.28f, py + 0.05f, 0.14f, SHAPE_ROOF_GABLE_X, 0.02f, roof, stone);
    door(m, x1, pc, y0, 0.2f, 0.42f, FACE_EAST, 1, stone, 0x5a3a24);
}

/**
 * Bathhouse as the game draws it: an open-air pool with a statue fountain in the middle, ringed by
 * columns under a red-brown beam, a small tiled bath building in the back corner, shrubs.
 */
static void bathhouse(mesh *m, unsigned int seed)
{
    color_t stone = color_vary(0xe2d8bc, seed, 0.03f);
    color_t beam_c = color_vary(0xa85a3a, seed + 1, 0.05f);
    color_t roof = color_vary(0xc0603e, seed + 2, 0.05f);
    const float y0 = 0.05f, cy = 0.32f;
    box_faces(m, 0.04f, 0, 0.04f, 1.96f, y0, 1.96f, color_scale(stone, 0.85f), stone, FACES_ALL | TOP_FACE);
    // the pool: a white rim round blue water
    box_faces(m, 0.26f, y0, 0.3f, 1.62f, y0 + 0.05f, 1.72f, stone, 0xf0ece0, FACES_ALL | TOP_FACE);
    box_faces(m, 0.33f, y0 + 0.05f, 0.37f, 1.55f, y0 + 0.052f, 1.65f, 0x3a8ad8, 0x4a9ae8, TOP_FACE);
    float pr[] = { 0.12f, 0.12f, 0.05f, 0.05f, 0.09f };
    float ph[] = { 0, 0.06f, 0.08f, 0.22f, 0.25f };
    shape_lathe(m, 0.94f, y0 + 0.05f, 1.0f, pr, ph, 5, 10, 0xe8e4d8, 2);
    statue_figure(m, 0.94f, 1.0f, y0 + 0.3f, 0.9f, 0xe8e4d8);
    // columns on three sides under a beam
    for (int i = 0; i < 7; i++) {
        float t = 0.14f + 1.68f * i / 6;
        col(m, t, 1.86f, y0, y0 + cy, 0.03f, stone);
        col(m, 0.14f, t, y0, y0 + cy, 0.03f, stone);
        if (t < 1.25f) {
            col(m, t, 0.14f, y0, y0 + cy, 0.03f, stone);
        }
        if (t > 0.85f) {
            col(m, 1.86f, t, y0, y0 + cy, 0.03f, stone);
        }
    }
    box_faces(m, 0.1f, y0 + cy, 1.82f, 1.9f, y0 + cy + 0.07f, 1.9f, beam_c, beam_c, FACES_ALL | TOP_FACE);
    box_faces(m, 0.1f, y0 + cy, 0.1f, 0.18f, y0 + cy + 0.07f, 1.82f, beam_c, beam_c, FACES_ALL | TOP_FACE);
    box_faces(m, 0.18f, y0 + cy, 0.1f, 1.3f, y0 + cy + 0.07f, 0.18f, beam_c, beam_c, FACES_ALL | TOP_FACE);
    box_faces(m, 1.82f, y0 + cy, 0.8f, 1.9f, y0 + cy + 0.07f, 1.82f, beam_c, beam_c, FACES_ALL | TOP_FACE);
    // the bath building in the north-east corner
    walls(m, 1.4f, 0.12f, 1.88f, 0.7f, y0, 0.4f, stone, color_scale(stone, 0.85f));
    door(m, 1.64f, 0.7f, y0, 0.16f, 0.3f, FACE_SOUTH, 1, color_scale(stone, 1.05f), OPENING);
    shape_roof(m, 1.37f, 0.09f, 1.91f, 0.73f, y0 + 0.4f, 0.2f, SHAPE_ROOF_GABLE_Z, 0.03f, roof, stone);
    // shrubs in the corners
    int old = mesh_set_detail(m, 1);
    shrub(m, 0.2f, 0.2f, y0, 0.07f, 0.14f, LEAF);
    shrub(m, 1.22f, 0.22f, y0, 0.07f, 0.16f, LEAF_DARK);
    shrub(m, 0.2f, 1.8f, y0, 0.06f, 0.12f, LEAF);
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Education

/**
 * School as the game draws it: white marble, a two-storey block on the east with arches below, a
 * balcony and a flat roof terrace, and a lower west wing under a red-tiled roof, plants in front.
 */
static void school(mesh *m, unsigned int seed)
{
    color_t marble = color_vary(0xeae8e0, seed, 0.02f);
    color_t shade = color_scale(marble, 0.86f);
    color_t roof = color_vary(0xb85a3c, seed + 1, 0.05f);
    const float y0 = 0.045f;
    paved_plot(m, 0.04f, 0.04f, 1.96f, 1.96f, seed + 2);
    // the east block: two floors, a terrace on top
    walls(m, 1.0f, 0.2f, 1.86f, 1.72f, y0, 0.5f, marble, shade);
    for (int i = 0; i < 3; i++) {
        door(m, 1.86f, 0.5f + 0.42f * i, y0, 0.18f, 0.34f, FACE_EAST, 1, marble, OPENING);
        win(m, 1.86f, 0.5f + 0.42f * i, y0 + 0.62f, 0.1f, 0.16f, FACE_EAST, 1, marble, OPENING);
    }
    door(m, 1.43f, 1.72f, y0, 0.2f, 0.34f, FACE_SOUTH, 1, marble, OPENING);
    box_faces(m, 0.98f, y0 + 0.5f, 0.18f, 1.88f, y0 + 0.56f, 1.74f, shade, marble, FACES_ALL);
    walls(m, 1.04f, 0.24f, 1.82f, 1.5f, y0 + 0.56f, 0.4f, marble, shade);
    win(m, 1.43f, 1.5f, y0 + 0.64f, 0.14f, 0.2f, FACE_SOUTH, 1, marble, OPENING);
    // balcony on the south of the upper floor
    box_faces(m, 1.04f, y0 + 0.56f, 1.5f, 1.82f, y0 + 0.66f, 1.72f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, 1.0f, y0 + 0.96f, 0.2f, 1.86f, y0 + 1.02f, 1.54f, shade, marble, FACES_ALL | TOP_FACE);
    int old = mesh_set_detail(m, 1);
    box_faces(m, 1.2f, y0 + 1.02f, 0.4f, 1.5f, y0 + 1.12f, 0.8f, shade, marble, FACES_ALL | TOP_FACE);
    mesh_set_detail(m, old);
    // the west wing under a tiled roof
    walls(m, 0.14f, 0.5f, 1.0f, 1.72f, y0, 0.44f, marble, shade);
    door(m, 0.57f, 1.72f, y0, 0.16f, 0.3f, FACE_SOUTH, 0, marble, OPENING);
    win(m, 0.3f, 1.72f, y0 + 0.16f, 0.12f, 0.14f, FACE_SOUTH, 0, marble, OPENING);
    win(m, 0.84f, 1.72f, y0 + 0.16f, 0.12f, 0.14f, FACE_SOUTH, 0, marble, OPENING);
    shape_roof(m, 0.1f, 0.46f, 1.0f, 1.76f, y0 + 0.44f, 0.24f, SHAPE_ROOF_GABLE_Z, 0.03f, roof, marble);
    // plants and a bench in front
    old = mesh_set_detail(m, 1);
    shrub(m, 0.9f, 1.84f, y0, 0.07f, 0.16f, LEAF_DARK);
    shrub(m, 1.05f, 1.86f, y0, 0.06f, 0.2f, LEAF);
    mesh_box(m, 0.3f, y0, 1.8f, 0.62f, y0 + 0.06f, 1.88f, shade, marble);
    mesh_set_detail(m, old);
}

/**
 * Academy as the game draws it: a raised marble court with carved friezes round its walls, a
 * temple-fronted lecture hall with four columns and a tiled roof at the back, a gatehouse with a
 * statue on its roof at the front corner, cypresses behind the walls.
 */
static void academy(mesh *m, unsigned int seed)
{
    color_t marble = color_vary(0xe6e4dc, seed, 0.02f);
    color_t shade = color_scale(marble, 0.84f);
    color_t frieze = color_vary(0x9a9a94, seed + 1, 0.03f);
    color_t roof = color_vary(0xb85a3c, seed + 2, 0.05f);
    const float yp = 0.22f, yc = 1.42f;
    box_faces(m, 0.04f, 0, 0.04f, 2.96f, 0.04f, 2.96f, color_scale(marble, 0.8f), color_vary(0xd8ceb4, seed + 3, 0.03f),
        FACES_ALL | TOP_FACE);
    // the court's walls with a frieze, the court raised behind them
    box_faces(m, 0.14f, 0.04f, 0.14f, 2.86f, yp, 2.86f, marble, color_scale(marble, 0.96f), FACES_ALL | TOP_FACE);
    const float yw = yp + 0.3f;
    box_faces(m, 0.12f, 0.04f, 2.68f, 2.88f, yw, 2.88f, marble, marble, FACES_ALL | TOP_FACE);
    box_faces(m, 2.68f, 0.04f, 0.12f, 2.88f, yw, 2.88f, marble, marble, FACES_ALL | TOP_FACE);
    box_faces(m, 0.12f, 0.04f, 0.12f, 2.88f, yw, 0.24f, marble, marble, FACES_ALL | TOP_FACE);
    box_faces(m, 0.115f, 0.16f, 2.675f, 2.885f, 0.36f, 2.885f, frieze, frieze, FACES_ALL);
    box_faces(m, 2.675f, 0.16f, 0.115f, 2.885f, 0.36f, 2.885f, frieze, frieze, FACES_ALL);
    box_faces(m, 0.1f, yw, 2.66f, 2.9f, yw + 0.03f, 2.9f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, 2.66f, yw, 0.1f, 2.9f, yw + 0.03f, 2.9f, shade, marble, FACES_ALL | TOP_FACE);
    // the lecture hall: a podium, the cella, four columns on the south front, a pedimented roof
    const float x0 = 0.95f, x1 = 2.55f, z0 = 0.3f, z1 = 2.0f, yh = yp + 0.16f;
    box_faces(m, x0 - 0.06f, yp, z0 - 0.06f, x1 + 0.06f, yh, z1, shade, marble, FACES_ALL | TOP_FACE);
    shape_stairs(m, x0 + 0.2f, z1, x1 - 0.2f, z1 + 0.22f, yp, yh, FACE_SOUTH, 3, marble);
    walls(m, x0 + 0.06f, z0, x1 - 0.06f, z1 - 0.46f, yh, yc - yh, marble, shade);
    door(m, (x0 + x1) / 2, z1 - 0.46f, yh, 0.3f, 0.55f, FACE_SOUTH, 0, marble, OPENING);
    for (int i = 0; i < 4; i++) {
        col(m, x0 + 0.12f + (x1 - x0 - 0.24f) * i / 3, z1 - 0.1f, yh, yc, 0.06f, marble);
        col(m, x1 - 0.1f, z0 + 0.15f + 0.3f * i, yh, yc, 0.045f, marble);
    }
    box_faces(m, x0 + 0.02f, yc - 0.1f, z0, x1 + 0.02f, yc - 0.06f, z1, 0xc8a040, 0xc8a040, FACES_ALL);
    pediment_roof(m, x0, z0, x1, z1, yc, 0.09f, 0.5f, 1, roof, marble);
    // the gatehouse at the front corner, a statue on its roof
    walls(m, 0.18f, 1.55f, 1.25f, 2.86f, 0.04f, 0.82f, marble, shade);
    box_faces(m, 0.175f, 0.5f, 1.545f, 1.255f, 0.68f, 2.865f, frieze, frieze, FACES_ALL);
    door(m, 0.6f, 2.86f, 0.04f, 0.34f, 0.46f, FACE_SOUTH, 1, marble, OPENING);
    door(m, 1.25f, 2.25f, 0.04f, 0.3f, 0.42f, FACE_EAST, 1, marble, OPENING);
    box_faces(m, 0.15f, 0.86f, 1.52f, 1.28f, 0.94f, 2.89f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, 0.6f, 0.94f, 2.06f, 0.8f, 1.04f, 2.26f, shade, marble, FACES_ALL | TOP_FACE);
    statue_figure(m, 0.7f, 2.16f, 1.04f, 1.25f, marble);
    for (int i = 0; i < 2; i++) {
        box_faces(m, 0.3f + 0.6f * i, 0.04f, 2.9f, 0.42f + 0.6f * i, 0.16f, 2.98f, 0xb08a30, 0xd8b048, FACES_ALL | TOP_FACE);
    }
    // cypresses behind the walls on the west
    for (int i = 0; i < 4; i++) {
        float x = 0.32f + 0.18f * (i & 1) + 0.12f * (i >> 1), z = 0.35f + 0.33f * i;
        shape_cypress(m, x, z, yp, 1.0f + 0.15f * (i & 1), 0.12f, color_vary(LEAF_DARK, seed + 5 + i, 0.08f));
    }
    // the sunken court in front of the hall
    box_faces(m, 1.35f, yp - 0.1f, 2.22f, 2.6f, yp + 0.005f, 2.6f, frieze, color_vary(0x4a4a46, seed + 6, 0.05f), TOP_FACE);
}

/**
 * Library as the game draws it: a two-storey white marble house of books on a raised floor, broad
 * stairs up to a pedimented porch, small tiled gables over the upper windows, a flat roof, a
 * half-round colonnade on the east and scrolls laid out by the stairs.
 */
static void library(mesh *m, unsigned int seed)
{
    color_t marble = color_vary(0xeceae2, seed, 0.02f);
    color_t shade = color_scale(marble, 0.84f);
    color_t roof = color_vary(0xc0603e, seed + 1, 0.05f);
    const float yf = 0.42f, x0 = 0.22f, z0 = 0.2f, x1 = 1.48f, z1 = 1.36f;
    paved_plot(m, 0.04f, 0.04f, 1.96f, 1.96f, seed + 2);
    box_faces(m, 0.14f, 0.045f, 0.14f, 1.86f, yf, 1.5f, shade, marble, FACES_ALL | TOP_FACE);
    shape_stairs(m, 0.52f, 1.5f, 1.18f, 1.92f, 0.045f, yf, FACE_SOUTH, 6, marble);
    // two floors
    walls(m, x0, z0, x1, z1, yf, 0.55f, marble, shade);
    box_faces(m, x0 - 0.03f, yf + 0.55f, z0 - 0.03f, x1 + 0.03f, yf + 0.61f, z1 + 0.03f, shade, marble, FACES_ALL);
    walls(m, x0, z0, x1, z1, yf + 0.61f, 0.5f, marble, shade);
    box_faces(m, x0 - 0.04f, yf + 1.11f, z0 - 0.04f, x1 + 0.04f, yf + 1.19f, z1 + 0.04f, shade, marble,
        FACES_ALL | TOP_FACE);
    for (int i = 0; i < 4; i++) {
        float t = i / 3.0f;
        box_faces(m, x0 - 0.02f + (x1 - x0 - 0.06f) * t, yf, z1, x0 + 0.04f + (x1 - x0 - 0.06f) * t, yf + 1.11f, z1 + 0.025f,
            marble, marble, FACES_ALL);
        box_faces(m, x1, yf, z0 - 0.02f + (z1 - z0 - 0.06f) * t, x1 + 0.025f, yf + 1.11f, z0 + 0.04f + (z1 - z0 - 0.06f) * t,
            marble, marble, FACES_ALL);
    }
    // the balustrade round the roof terrace
    box_faces(m, x0, yf + 1.19f, z1 - 0.05f, x1, yf + 1.3f, z1, marble, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x1 - 0.05f, yf + 1.19f, z0, x1, yf + 1.3f, z1, marble, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0, yf + 1.19f, z0, x1, yf + 1.3f, z0 + 0.05f, marble, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0, yf + 1.19f, z0, x0 + 0.05f, yf + 1.3f, z1, marble, marble, FACES_ALL | TOP_FACE);
    // the porch and its pediment on the south
    door(m, 0.85f, z1, yf, 0.22f, 0.4f, FACE_SOUTH, 0, marble, OPENING);
    col(m, 0.64f, z1 + 0.12f, yf, yf + 0.5f, 0.032f, marble);
    col(m, 1.06f, z1 + 0.12f, yf, yf + 0.5f, 0.032f, marble);
    pediment_roof(m, 0.58f, z1 - 0.02f, 1.12f, z1 + 0.18f, yf + 0.5f, 0.05f, 0.16f, 1, roof, marble);
    // tiled gables over the upper windows
    for (int i = 0; i < 2; i++) {
        float x = i ? 1.25f : 0.42f;
        win(m, x, z1, yf + 0.72f, 0.14f, 0.24f, FACE_SOUTH, 1, marble, OPENING);
        shape_roof(m, x - 0.13f, z1 - 0.1f, x + 0.13f, z1 + 0.07f, yf + 1.0f, 0.1f, SHAPE_ROOF_GABLE_Z, 0.02f,
            roof, marble);
        win(m, x, z1, yf + 0.14f, 0.13f, 0.26f, FACE_SOUTH, 0, marble, OPENING);
        win(m, x1, 0.45f + 0.5f * i, yf + 0.72f, 0.13f, 0.24f, FACE_EAST, 1, marble, OPENING);
        shape_roof(m, x1 - 0.1f, 0.32f + 0.5f * i, x1 + 0.07f, 0.58f + 0.5f * i, yf + 1.0f, 0.1f, SHAPE_ROOF_GABLE_X,
            0.02f, roof, marble);
        win(m, x1, 0.45f + 0.5f * i, yf + 0.14f, 0.13f, 0.26f, FACE_EAST, 0, marble, OPENING);
    }
    // the half-round colonnade on the east side
    for (int i = 0; i < 5; i++) {
        float a = -PI_F / 2 + PI_F * i / 4;
        col(m, x1 + cosf(a) * 0.28f, 0.95f + sinf(a) * 0.3f, yf, yf + 0.5f, 0.025f, marble);
    }
    float rr[] = { 0.34f, 0.34f };
    float rh[] = { 0, 0.06f };
    int first = m->count;
    shape_lathe(m, x1, yf + 0.5f, 0.95f, rr, rh, 2, 12, marble, 2);
    for (int i = first; i < m->count; i++) {
        if (m->v[i].x < x1) {
            m->v[i].x = x1;
        }
    }
    // scrolls on a table by the stairs, ivy on the wall
    int old = mesh_set_detail(m, 1);
    box_faces(m, 0.18f, 0.045f, 1.6f, 0.46f, 0.2f, 1.84f, color_vary(0xc8a878, seed + 3, 0.04f), 0xe8dcb8,
        FACES_ALL | TOP_FACE);
    hcyl(m, 0, 0.22f, 0.42f, 0.23f, 1.68f, 0.025f, 6, 0xf0e8d0, 0xd8c8a0);
    hcyl(m, 0, 0.22f, 0.42f, 0.23f, 1.77f, 0.025f, 6, 0xf0e8d0, 0xd8c8a0);
    wquad(m, 1.3f, z1 + 0.14f, FACE_SOUTH, -0.08f, 0.08f, 0.045f, yf + 0.6f, 0.004f, 0x3a6a2a);
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Prefecture, engineers and mission

/**
 * Prefecture as the game draws it: a small dark timber watch house with a hipped tiled roof, an open
 * front with the prefects' gear, a red banner on a tall pole, on a paved plot.
 */
static void prefecture(mesh *m, unsigned int seed)
{
    color_t timber = color_vary(0x7a5a3c, seed, 0.04f);
    color_t roof = color_vary(0xb0603a, seed + 1, 0.05f);
    const float y0 = 0.045f;
    paved_plot(m, 0.04f, 0.04f, 0.96f, 0.96f, seed + 2);
    box_faces(m, 0.28f, y0, 0.24f, 0.78f, y0 + 0.36f, 0.74f, timber, timber, FACES_ALL);
    door(m, 0.53f, 0.74f, y0, 0.24f, 0.26f, FACE_SOUTH, 1, color_scale(timber, 1.2f), OPENING);
    shape_roof(m, 0.24f, 0.2f, 0.82f, 0.78f, y0 + 0.36f, 0.2f, SHAPE_ROOF_HIP, 0.04f, roof, roof);
    int old = mesh_set_detail(m, 1);
    // buckets and axes in the doorway
    bucket(m, 0.47f, 0.7f, y0, 0.03f, 0x8a6a42);
    bucket(m, 0.59f, 0.7f, y0, 0.03f, 0x8a6a42);
    beam(m, v3(0.52f, y0, 0.71f), v3(0.54f, y0 + 0.18f, 0.7f), 0.012f, WOOD_DARK);
    mesh_set_detail(m, old);
    // a post in front, the banner pole behind the roof
    beam(m, v3(0.62f, y0, 0.9f), v3(0.62f, y0 + 0.28f, 0.9f), 0.025f, 0x3a3028);
    shape_flag(m, 0.42f, 0.4f, y0 + 0.4f, 0.75f, WOOD_DARK, 0xc02a20);
}

/**
 * Engineer's post as the game draws it: a square cream stone office with columns along its south
 * and east fronts, a flat roof with a red-tiled cornice, steps up on the south side and a blue flag.
 */
static void engineers_post(mesh *m, unsigned int seed)
{
    color_t stone = color_vary(0xdccfaa, seed, 0.03f);
    color_t top = color_vary(0xe8dcc0, seed + 1, 0.03f);
    color_t tile = color_vary(0xb0503a, seed + 2, 0.05f);
    const float y0 = 0.045f, x0 = 0.14f, z0 = 0.12f, x1 = 0.86f, z1 = 0.78f, yc = 0.46f;
    paved_plot(m, 0.04f, 0.04f, 0.96f, 0.96f, seed + 3);
    box_faces(m, x0 - 0.04f, y0, z0 - 0.04f, x1 + 0.04f, y0 + 0.07f, z1 + 0.04f, color_scale(stone, 0.85f), stone,
        FACES_ALL | TOP_FACE);
    shape_stairs(m, 0.24f, z1 + 0.04f, 0.46f, 0.94f, y0, y0 + 0.07f, FACE_SOUTH, 3, stone);
    // the office behind the columns
    walls(m, x0 + 0.06f, z0, x1 - 0.06f, z1 - 0.06f, y0 + 0.07f, yc - y0 - 0.07f, color_scale(stone, 0.92f), stone);
    door(m, 0.4f, z1 - 0.06f, y0 + 0.07f, 0.12f, 0.26f, FACE_SOUTH, 1, stone, OPENING);
    for (int i = 0; i < 5; i++) {
        float t = (float) i / 4;
        col(m, x0 + 0.02f + (x1 - x0 - 0.04f) * t, z1 - 0.02f, y0 + 0.07f, yc, 0.022f, stone);
        if (i < 4) {
            col(m, x1 - 0.02f, z0 + 0.02f + (z1 - z0 - 0.04f) * t, y0 + 0.07f, yc, 0.022f, stone);
        }
    }
    // entablature, the red cornice and the flat roof
    box_faces(m, x0, yc, z0, x1, yc + 0.07f, z1, color_scale(stone, 0.9f), stone, FACES_ALL);
    box_faces(m, x0 - 0.025f, yc + 0.07f, z0 - 0.025f, x1 + 0.025f, yc + 0.1f, z1 + 0.025f, tile, top,
        FACES_ALL | TOP_FACE);
    int old = mesh_set_detail(m, 1);
    box_faces(m, x0 + 0.05f, yc + 0.1f, z0 + 0.05f, x1 - 0.05f, yc + 0.12f, z1 - 0.05f, color_scale(top, 0.9f),
        color_scale(top, 0.96f), FACES_ALL | TOP_FACE);
    mesh_set_detail(m, old);
    shape_flag(m, 0.3f, 0.3f, yc + 0.1f, 0.5f, WOOD_DARK, 0x2a44c8);
}

/** Whitewashed wall with a pink lattice on both faces and merlons along the top (the mission's enclosure) */
static void lattice_wall(mesh *m, float x0, float z0, float x1, float z1, float h, color_t white, color_t stone,
    color_t lattice)
{
    int along_x = x1 - x0 > z1 - z0;
    mesh_box(m, x0, 0, z0, x1, h, z1, stone, white);
    mesh_box(m, x0 - 0.01f, h - 0.03f, z0 - 0.01f, x1 + 0.01f, h, z1 + 0.01f, white, white);
    float len = along_x ? x1 - x0 : z1 - z0;
    int n = (int) (len / 0.12f);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < n; i++) {
        float a = (along_x ? x0 : z0) + len * (i + 0.5f) / n;
        float c = along_x ? (z0 + z1) / 2 : (x0 + x1) / 2;
        float half = (along_x ? z1 - z0 : x1 - x0) / 2;
        int faces[2] = { along_x ? FACE_SOUTH : FACE_EAST, along_x ? FACE_NORTH : FACE_WEST };
        for (int f = 0; f < 2; f++) {
            float fx = along_x ? a : c + (f ? -half : half), fz = along_x ? c + (f ? -half : half) : a;
            for (int r = 0; r < 2; r++) {
                float y = 0.08f + r * (h - 0.16f) / 2;
                wquad(m, fx, fz, faces[f], -0.035f, 0.035f, y, y + (h - 0.2f) / 2 - 0.02f, 0.003f, lattice);
            }
        }
        // merlon
        float mx = along_x ? a : (x0 + x1) / 2, mz = along_x ? (z0 + z1) / 2 : a;
        mesh_box_c(m, mx, mz, along_x ? 0.03f : (x1 - x0) / 2 + 0.01f, along_x ? (z1 - z0) / 2 + 0.01f : 0.03f, h,
            h + 0.06f, white, white);
    }
    mesh_set_detail(m, old);
}

static void mission_post(mesh *m, unsigned int seed)
{
    // as the game draws it: a white house with a red terrace roof and a little white lantern room, arches on
    // its front, inside crenellated walls with a pink lattice; a table with a pink cloth in the side yard
    color_t white = color_vary(0xeee8dc, seed, 0.02f);
    color_t stone = color_vary(0xa8a49c, seed + 1, 0.03f);
    color_t lattice = color_vary(0xb87a74, seed + 2, 0.04f);
    color_t terrace = color_vary(0xb4583a, seed + 3, 0.04f);
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.004f, color_vary(0xd8c898, seed + 4, 0.03f));
    // the house and its terrace
    const float x0 = 0.42f, z0 = 0.22f, x1 = 1.5f, z1 = 1.42f, h = 0.74f;
    mesh_box(m, x0, 0, z0, x1, h, z1, white, white);
    mesh_box(m, x0 + 0.04f, h, z0 + 0.04f, x1 - 0.04f, h + 0.005f, z1 - 0.04f, terrace, terrace);
    shape_low_wall(m, x0, z0, x1, z1, h, 0.05f, 0.035f, white);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= 8; i++) {
        float t = (float) i / 8;
        mesh_box_c(m, x0 + (x1 - x0) * t, z1 - 0.018f, 0.025f, 0.02f, h + 0.05f, h + 0.1f, white, white);
        mesh_box_c(m, x1 - 0.018f, z0 + (z1 - z0) * t, 0.02f, 0.025f, h + 0.05f, h + 0.1f, white, white);
        mesh_box_c(m, x0 + 0.018f, z0 + (z1 - z0) * t, 0.02f, 0.025f, h + 0.05f, h + 0.1f, white, white);
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < 3; i++) {
        win(m, x0 + 0.25f + 0.29f * i, z1, 0.12f, 0.22f, 0.42f, FACE_SOUTH, 1, white, 0);
    }
    win(m, x1, 0.8f, 0.12f, 0.22f, 0.42f, FACE_EAST, 1, white, 0);
    win(m, x1, 0.45f, 0.3f, 0.12f, 0.2f, FACE_EAST, 1, white, 0);
    // the lantern room with its latticed arch
    const float lx0 = 0.8f, lz0 = 0.5f, lx1 = 1.38f, lz1 = 1.08f;
    mesh_box(m, lx0, h, lz0, lx1, h + 0.52f, lz1, white, white);
    mesh_box(m, lx0 - 0.03f, h + 0.52f, lz0 - 0.03f, lx1 + 0.03f, h + 0.57f, lz1 + 0.03f, white, white);
    win(m, (lx0 + lx1) / 2, lz1, h + 0.1f, 0.34f, 0.32f, FACE_SOUTH, 1, white, 0);
    win(m, lx1, (lz0 + lz1) / 2, h + 0.14f, 0.2f, 0.26f, FACE_EAST, 1, white, 0);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float x = (lx0 + lx1) / 2 - 0.13f + 0.065f * i;
        mesh_box(m, x - 0.006f, h + 0.1f, lz1, x + 0.006f, h + 0.37f, lz1 + 0.01f, white, white);
    }
    mesh_box(m, (lx0 + lx1) / 2 - 0.17f, h + 0.22f, lz1, (lx0 + lx1) / 2 + 0.17f, h + 0.232f, lz1 + 0.01f, white, white);
    mesh_set_detail(m, old);
    // the enclosure: walls on every side, a gate in the front and the side yard open to the east
    const float wh = 0.42f;
    lattice_wall(m, 0.08f, 0.08f, 0.16f, 1.92f, wh, white, stone, lattice);
    lattice_wall(m, 0.16f, 0.08f, 1.92f, 0.16f, wh, white, stone, lattice);
    lattice_wall(m, 0.16f, 1.84f, 0.9f, 1.92f, wh, white, stone, lattice);
    lattice_wall(m, 1.22f, 1.84f, 1.92f, 1.92f, wh, white, stone, lattice);
    lattice_wall(m, 1.84f, 1.0f, 1.92f, 1.84f, wh, white, stone, lattice);
    for (int k = 0; k < 2; k++) {
        float x = k ? 1.22f : 0.9f;
        mesh_box_c(m, x, 1.88f, 0.05f, 0.06f, 0, wh + 0.14f, white, white);
    }
    // the table with its pink cloth, a potted shrub by the door
    mesh_box(m, 1.62f, 0.15f, 0.3f, 1.96f, 0.19f, 0.62f, color_vary(0xe0a0a0, seed + 5, 0.04f), color_vary(0xe8b0aa, seed + 5, 0.04f));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        mesh_box_c(m, i & 1 ? 1.92f : 1.66f, i & 2 ? 0.58f : 0.34f, 0.012f, 0.012f, 0, 0.15f, WOOD_DARK, WOOD);
    }
    amphora_lo(m, 1.7f, 0.45f, 0.19f, 0.1f, CLAY);
    mesh_set_detail(m, old);
    mesh_box_c(m, 1.06f, 1.64f, 0.04f, 0.04f, 0, 0.07f, CLAY, CLAY);
    shrub(m, 1.06f, 1.64f, 0.07f, 0.06f, 0.09f, color_vary(LEAF, seed + 6, 0.08f));
    person(m, 1.7f, 0.8f, 0, 0.2f, 0x8a6a4a);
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

/**
 * Reservoir as the game draws it: a round drum of rough yellow stone on a broad foot, a ring of
 * deep arches between buttresses below, a banded upper wall, and a parapet with dark stone knobs
 * round the open water at the top.
 */
static void reservoir(mesh *m, unsigned int seed)
{
    const float cx = 1.5f, cz = 1.5f, r = 1.36f, top = 0.95f;
    color_t stone = color_vary(0xb4aa78, seed, 0.03f);
    color_t dark = color_scale(stone, 0.7f);
    color_t light = color_scale(stone, 1.1f);
    color_t arch = 0x2e2a20;
    mesh_flat(m, 0.06f, 0.06f, 2.94f, 2.94f, 0.004f, color_vary(0x6e8a3c, seed + 1, 0.04f));
    // the foot and the arcade with buttresses
    mesh_cylinder(m, cx, cz, r + 0.12f, 0, 0.12f, 28, dark, light);
    mesh_cylinder(m, cx, cz, r, 0.12f, 0.6f, 28, stone, 0);
    const int bays = 12;
    for (int i = 0; i < bays; i++) {
        float a = 2 * PI_F * (i + 0.5f) / bays;
        shape_drum_arch(m, cx, cz, r + 0.004f, a, 0.36f, 0.12f, 0.36f, arch);
        float b = 2 * PI_F * i / bays;
        shape_sector_block(m, cx, cz, r - 0.02f, r + 0.16f, b - 0.06f, b + 0.06f, 0.12f, 0.52f, light, light);
        shape_sector_block(m, cx, cz, r - 0.02f, r + 0.09f, b - 0.06f, b + 0.06f, 0.5f, 0.6f, stone, light);
    }
    // a cornice, the banded upper wall, another cornice
    mesh_cylinder(m, cx, cz, r + 0.06f, 0.6f, 0.66f, 28, light, light);
    mesh_cylinder(m, cx, cz, r - 0.02f, 0.66f, top - 0.1f, 28, stone, 0);
    int old = mesh_set_detail(m, 1);
    mesh_cylinder(m, cx, cz, r - 0.01f, 0.74f, 0.76f, 28, dark, 0);
    for (int i = 0; i < bays; i++) {
        shape_drum_arch(m, cx, cz, r - 0.015f, 2 * PI_F * (i + 0.5f) / bays, 0.08f, 0.78f, 0.84f, arch);
    }
    mesh_set_detail(m, old);
    mesh_cylinder(m, cx, cz, r + 0.04f, top - 0.1f, top - 0.04f, 28, light, light);
    // the parapet ring and the water
    float pr[] = { r + 0.02f, r + 0.02f, r - 0.14f, r - 0.14f };
    float ph[] = { 0, 0.12f, 0.12f, 0.02f };
    shape_lathe(m, cx, top - 0.04f, cz, pr, ph, 4, 28, light, 0);
    disc(m, cx, top - 0.02f, cz, r - 0.13f, 28, 0x3c5ab0);
    old = mesh_set_detail(m, 1);
    disc(m, cx, top - 0.015f, cz, r - 0.5f, 20, 0x4a68bc);
    mesh_set_detail(m, old);
    for (int i = 0; i < 10; i++) {
        float a = 2 * PI_F * i / 10 + 0.3f;
        mesh_blob(m, cx + cosf(a) * (r - 0.06f), top + 0.12f, cz + sinf(a) * (r - 0.06f), 0.06f, 0.05f, 0.06f,
            0x46464e);
    }
}

/**
 * Fountain as the game draws it: a square stone basin full of water, and a bronze figure on a
 * pedestal in the back corner pouring water into it.
 */
static void fountain(mesh *m, unsigned int seed)
{
    color_t stone = color_vary(0xa09078, seed, 0.03f);
    color_t rim = color_scale(stone, 1.12f);
    color_t bronze = color_vary(0xc8a070, seed + 1, 0.04f);
    const float a = 0.14f, b = 0.86f, h = 0.26f, t = 0.07f;
    box_faces(m, a - 0.03f, 0, a - 0.03f, b + 0.03f, 0.03f, b + 0.03f, color_scale(stone, 0.8f), stone,
        FACES_ALL | TOP_FACE);
    box_faces(m, a, 0.03f, a, b, h, a + t, stone, rim, FACES_ALL | TOP_FACE);
    box_faces(m, a, 0.03f, b - t, b, h, b, stone, rim, FACES_ALL | TOP_FACE);
    box_faces(m, a, 0.03f, a + t, a + t, h, b - t, stone, rim, FACES_ALL | TOP_FACE);
    box_faces(m, b - t, 0.03f, a + t, b, h, b - t, stone, rim, FACES_ALL | TOP_FACE);
    mesh_flat(m, a + t, a + t, b - t, b - t, h - 0.04f, WATER_LIGHT);
    int old = mesh_set_detail(m, 1);
    mesh_box(m, a - 0.005f, 0.11f, a - 0.005f, b + 0.005f, 0.125f, b + 0.005f, color_scale(stone, 0.85f),
        color_scale(stone, 0.85f));
    mesh_flat(m, 0.32f, 0.38f, 0.52f, 0.62f, h - 0.035f, SPRAY);
    mesh_set_detail(m, old);
    // the pedestal and the figure in the north-east corner
    mesh_box_c(m, 0.75f, 0.25f, 0.1f, 0.1f, h, h + 0.08f, rim, rim);
    statue_figure(m, 0.75f, 0.25f, h + 0.08f, 1.2f, bronze);
    old = mesh_set_detail(m, 1);
    mesh_blob(m, 0.67f, h + 0.3f, 0.31f, 0.04f, 0.05f, 0.04f, color_scale(bronze, 0.9f));
    beam(m, v3(0.64f, h + 0.3f, 0.34f), v3(0.56f, h + 0.18f, 0.42f), 0.012f, SPRAY);
    beam(m, v3(0.56f, h + 0.18f, 0.42f), v3(0.5f, h - 0.03f, 0.48f), 0.015f, SPRAY);
    mesh_set_detail(m, old);
}

/**
 * Well as the game draws it: a square plastered curb with a dark water hole, a post at each corner
 * holding a tiled hip roof, a windlass under it and buckets by the curb.
 */
static void well(mesh *m, unsigned int seed)
{
    color_t plaster = color_vary(0xe0d6bc, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.06f);
    color_t post_c = color_vary(0xd8d0bc, seed + 3, 0.03f);
    mesh_flat(m, 0.1f, 0.1f, 0.9f, 0.9f, 0.006f, color_vary(0xc8bca0, seed + 4, 0.04f));
    box_faces(m, 0.27f, 0.006f, 0.27f, 0.73f, 0.3f, 0.73f, plaster, color_scale(plaster, 0.95f), FACES_ALL | TOP_FACE);
    box_faces(m, 0.26f, 0.006f, 0.26f, 0.74f, 0.06f, 0.74f, color_scale(plaster, 0.8f), plaster, FACES_ALL);
    mesh_flat(m, 0.34f, 0.34f, 0.66f, 0.66f, 0.302f, 0x1e2a3a);
    int old = mesh_set_detail(m, 1);
    mesh_flat(m, 0.38f, 0.38f, 0.62f, 0.62f, 0.303f, 0x2c4a6a);
    wquad(m, 0.5f, 0.73f, FACE_SOUTH, -0.18f, -0.02f, 0.02f, 0.16f, 0.003f, 0x8a8a5a);
    mesh_set_detail(m, old);
    // corner posts and the roof
    for (int i = 0; i < 4; i++) {
        float x = i & 1 ? 0.7f : 0.3f, z = i & 2 ? 0.7f : 0.3f;
        mesh_box_c(m, x, z, 0.03f, 0.03f, 0.3f, 0.64f, post_c, post_c);
    }
    mesh_box(m, 0.25f, 0.62f, 0.25f, 0.75f, 0.66f, 0.75f, WOOD, WOOD);
    shape_roof(m, 0.2f, 0.2f, 0.8f, 0.8f, 0.66f, 0.21f, SHAPE_ROOF_HIP, 0.0f, roof, roof);
    // the windlass with its rope and bucket
    hcyl(m, 0, 0.3f, 0.7f, 0.52f, 0.5f, 0.022f, 6, WOOD, WOOD_DARK);
    old = mesh_set_detail(m, 1);
    beam(m, v3(0.5f, 0.5f, 0.5f), v3(0.5f, 0.4f, 0.5f), 0.004f, 0xb8a070);
    bucket(m, 0.5f, 0.5f, 0.34f, 0.03f, WOOD);
    beam(m, v3(0.7f, 0.52f, 0.5f), v3(0.76f, 0.52f, 0.5f), 0.006f, WOOD_DARK);
    beam(m, v3(0.76f, 0.52f, 0.5f), v3(0.76f, 0.46f, 0.5f), 0.006f, WOOD_DARK);
    // buckets by the curb, grass in the corners
    bucket(m, 0.17f, 0.72f, 0.006f, 0.045f, WOOD);
    bucket(m, 0.24f, 0.84f, 0.006f, 0.045f, WOOD);
    mesh_flat(m, 0.55f, 0.76f, 0.85f, 0.88f, 0.008f, 0x6e8a3c);
    mesh_set_detail(m, old);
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
        case BUILDING_DOCTOR: doctor(out, seed); return MODEL_FIXED;
        case BUILDING_HOSPITAL: hospital(out, seed); return MODEL_FIXED;
        case BUILDING_BATHHOUSE: bathhouse(out, seed); return MODEL_FIXED;
        case BUILDING_BARBER: barber(out, seed); return MODEL_FIXED;
        case BUILDING_SCHOOL: school(out, seed); return MODEL_FIXED;
        case BUILDING_ACADEMY: academy(out, seed); return MODEL_FIXED;
        case BUILDING_LIBRARY: library(out, seed); return MODEL_FIXED;
        case BUILDING_PREFECTURE: prefecture(out, seed); return MODEL_FIXED;
        case BUILDING_ENGINEERS_POST: engineers_post(out, seed); return MODEL_FIXED;
        case BUILDING_MISSION_POST: mission_post(out, seed); return MODEL_FIXED;
        case BUILDING_NATIVE_HUT: native_hut(out, seed); return MODEL_ROTATABLE;
        case BUILDING_NATIVE_MEETING: native_meeting(out, seed); return MODEL_ROTATABLE;
        case BUILDING_NATIVE_CROPS: native_crops(out, seed); return MODEL_ROTATABLE;
        case BUILDING_RESERVOIR: reservoir(out, seed); return MODEL_FIXED;
        case BUILDING_FOUNTAIN: fountain(out, seed); return MODEL_FIXED;
        case BUILDING_WELL: well(out, seed); return MODEL_FIXED;
        case BUILDING_BURNING_RUIN: burning_ruin(out, b); return MODEL_ROTATABLE;
        default:
            if (b->state == BUILDING_STATE_RUBBLE) {
                rubble_building(out, b);
                return MODEL_ROTATABLE;
            }
            return -1;
    }
}
