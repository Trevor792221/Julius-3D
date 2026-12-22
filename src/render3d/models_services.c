// Health, education, prefecture, engineers, water supply, native buildings and ruins

#include "models_internal.h"
#include "models_person.h"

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

/** A band round a drum, from y0 to y1, with a flat top that ends at the drum's wall */
static void ledge(mesh *m, float cx, float cz, float outer, float inner, float y0, float y1, color_t c)
{
    float pr[] = { outer, outer, inner };
    float ph[] = { 0, y1 - y0, y1 - y0 };
    shape_lathe(m, cx, y0, cz, pr, ph, 3, 28, c, 0);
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
static void small_person(mesh *m, float x, float z, float y, float h, color_t tunic)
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

#define CHARRED 0x2c2622
#define SOOT 0x4e4740
#define EMBER 0xd0582a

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
 * Barber as the game draws it: a shop in the shape of an L round a little yard at the front corner.
 * Its tan roof rises to the two outer sides; the wing on the left is white with an arched niche,
 * the wing at the back ends in a wall of squared stone.
 */
static void barber(mesh *m, unsigned int seed)
{
    color_t plaster = color_vary(0xeee6d4, seed, 0.02f);
    color_t ashlar = MASONRY(color_vary(0xb8a878, seed + 1, 0.03f));
    color_t top = PATTERN_COLOR(PATTERN_SAND, color_vary(0xe0ac78, seed + 2, 0.03f));
    color_t trim = color_vary(0xb0a090, seed + 5, 0.03f);
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xc86a3c, seed + 3, 0.04f));
    const float y0 = 0.045f, low = 0.58f, high = 0.74f, ax = 0.46f, bz = 0.33f;
    paved_plot(m, 0.03f, 0.03f, 0.97f, 0.97f, seed + 4);
    vec3 in = v3(0.3f, 0.3f, 0.2f);
    // the walls: the outer sides, the ends of the two wings, the two sides of the yard
    mesh_quad_out(m, v3(0.08f, y0, 0.07f), v3(0.08f, y0, 0.84f), v3(0.08f, high, 0.84f), v3(0.08f, high, 0.07f), in, plaster);
    mesh_quad_out(m, v3(0.08f, y0, 0.07f), v3(0.81f, y0, 0.07f), v3(0.81f, high, 0.07f), v3(0.08f, high, 0.07f), in, plaster);
    mesh_quad_out(m, v3(0.08f, y0, 0.84f), v3(ax, y0, 0.84f), v3(ax, low, 0.84f), v3(0.08f, high, 0.84f), in, plaster);
    mesh_quad_out(m, v3(0.81f, y0, 0.07f), v3(0.81f, y0, bz), v3(0.81f, low, bz), v3(0.81f, high, 0.07f), in, ashlar);
    mesh_quad_out(m, v3(ax, y0, bz), v3(ax, y0, 0.84f), v3(ax, low, 0.84f), v3(ax, low, bz), in, plaster);
    mesh_quad_out(m, v3(ax, y0, bz), v3(0.62f, y0, bz), v3(0.62f, low, bz), v3(ax, low, bz), v3(0.6f, 0.3f, 0), plaster);
    mesh_quad_out(m, v3(0.62f, y0, bz), v3(0.81f, y0, bz), v3(0.81f, low, bz), v3(0.62f, low, bz), v3(0.6f, 0.3f, 0), ashlar);
    // the two slopes of the roof, which meet in a valley at the yard's corner
    const float t = 0.03f, o = 0.045f, hi = high + 0.03f, lo = low;
    vec3 c[6] = { v3(0.08f - o, hi, 0.07f - o), v3(0.81f + o, hi, 0.07f - o), v3(0.81f + o, lo, bz + o), v3(ax + o, lo, bz + o),
        v3(ax + o, lo, 0.84f + o), v3(0.08f - o, hi, 0.84f + o) };
    vec3 under = v3(0.4f, -3, 0.4f), over = v3(0.4f, 5, 0.4f), down = v3(0, -t, 0);
    mesh_quad_out(m, c[0], c[1], c[2], c[3], under, top);
    mesh_quad_out(m, c[0], c[3], c[4], c[5], under, top);
    mesh_quad_out(m, v3_add(c[0], down), v3_add(c[1], down), v3_add(c[2], down), v3_add(c[3], down), over, trim);
    mesh_quad_out(m, v3_add(c[0], down), v3_add(c[3], down), v3_add(c[4], down), v3_add(c[5], down), over, trim);
    for (int i = 0; i < 6; i++) {
        int j = (i + 1) % 6;
        vec3 inside = i == 2 ? v3(0.7f, 0.5f, 0) : (i == 3 ? v3(0, 0.5f, 0.6f) : in);
        mesh_quad_out(m, c[i], c[j], v3_add(c[j], down), v3_add(c[i], down), inside, trim);
        beam(m, c[i], c[j], 0.014f, trim);
    }
    // the arched niche in the white wing, with a red band round it
    door(m, 0.26f, 0.84f, y0, 0.22f, 0.34f, FACE_SOUTH, 1, 0xa8443a, color_scale(plaster, 0.72f));
    door(m, 0.26f, 0.842f, y0, 0.16f, 0.33f, FACE_SOUTH, 1, plaster, color_scale(plaster, 0.86f));
    // the shop's open front on the yard, under a tiled canopy, a white pillar at the corner
    door(m, ax, 0.56f, y0, 0.32f, 0.36f, FACE_EAST, 0, color_scale(plaster, 0.9f), OPENING);
    shed_roof(m, ax - 0.01f, bz + 0.01f, ax + 0.13f, 0.86f, y0 + 0.5f, y0 + 0.39f, FACE_WEST, roof);
    box_faces(m, ax + 0.06f, y0, 0.79f, ax + 0.11f, y0 + 0.41f, 0.84f, plaster, plaster, FACES_ALL);
    // a white cloth spread in the yard, a stone bench, a plant in the corner
    box_faces(m, 0.6f, y0, 0.5f, 0.82f, y0 + 0.015f, 0.84f, 0xe8e8e4, 0xf8f8f4, FACES_ALL | TOP_FACE);
    int old = mesh_set_detail(m, 1);
    box_faces(m, 0.62f, y0, bz + 0.01f, 0.8f, y0 + 0.11f, bz + 0.11f, 0xd8c898, 0xf0e4b8, FACES_ALL | TOP_FACE);
    amphora_lo(m, 0.7f, bz + 0.06f, y0 + 0.11f, 0.08f, 0xb07040);
    shrub(m, 0.54f, bz + 0.06f, y0, 0.06f, 0.24f, 0x2f5a3a);
    mesh_set_detail(m, old);
}

/** Part of a gable roof from z0 to z1 whose eaves are `half` from the ridge: tiles, undersides, eaves */
static void gable_strip(mesh *m, float xm, float half, float z0, float z1, float yr, float slope, color_t roof, color_t under)
{
    float ye = yr - half * slope;
    vec3 in = v3(xm, ye - 1, (z0 + z1) / 2);
    for (int side = -1; side <= 1; side += 2) {
        float xe = xm + side * half;
        mesh_quad_out(m, v3(xe, ye, z0), v3(xe, ye, z1), v3(xm, yr, z1), v3(xm, yr, z0), in, roof);
        mesh_quad_out(m, v3(xe, ye - 0.035f, z0), v3(xe, ye - 0.035f, z1), v3(xm, yr - 0.035f, z1), v3(xm, yr - 0.035f, z0),
            v3(xm, yr + 2, in.z), under);
        mesh_quad_out(m, v3(xe, ye - 0.035f, z0), v3(xe, ye - 0.035f, z1), v3(xe, ye, z1), v3(xe, ye, z0), in, under);
        for (int end = 0; end < 2; end++) {
            float z = end ? z1 : z0;
            mesh_quad_out(m, v3(xe, ye - 0.035f, z), v3(xm, yr - 0.035f, z), v3(xm, yr, z), v3(xe, ye, z),
                v3(xm, ye, (z0 + z1) / 2), under);
        }
    }
}

/** A side door of the hospital under a small tiled hood on brackets */
static void hooded_door(mesh *m, float x, float z, float y, int face, color_t stone, color_t roof)
{
    door(m, x, z, y, 0.17f, 0.36f, face, 1, stone, OPENING);
    vec3 a = wpt(x, z, face, -0.15f, y + 0.48f, 0), b = wpt(x, z, face, 0.15f, y + 0.48f, 0);
    vec3 c = wpt(x, z, face, 0.17f, y + 0.41f, 0.13f), d = wpt(x, z, face, -0.17f, y + 0.41f, 0.13f);
    vec3 in = wpt(x, z, face, 0, y, 0.05f), top = wpt(x, z, face, 0, y + 1, 0.05f);
    mesh_quad_out(m, a, b, c, d, in, roof);
    a.y -= 0.02f; b.y -= 0.02f; c.y -= 0.02f; d.y -= 0.02f;
    mesh_quad_out(m, a, b, c, d, top, WOOD_DARK);
    decor_beam(m, v3(c.x, c.y + 0.01f, c.z), v3(d.x, d.y + 0.01f, d.z), 0.011f, WOOD_DARK);
    for (int i = -1; i <= 1; i += 2) {
        decor_beam(m, wpt(x, z, face, i * 0.13f, y + 0.29f, 0), wpt(x, z, face, i * 0.13f, y + 0.41f, 0.11f), 0.009f, WOOD_DARK);
    }
}

/**
 * Hospital as the game draws it: it stands at an angle on its plot. A high cream hall under one great tiled roof, its
 * ends thicker than its middle, three open arches and a gilded pediment over the colonnade of the front wing, small
 * windows high in the long sides. The entrance is on the long side: a porch on two columns, a round white
 * terrace with a border of bricks round it, a hooded door on each side. A lower wing behind.
 */
static void hospital(mesh *m, unsigned int seed)
{
    color_t wall = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xefe2bd, seed, 0.03f));
    color_t stone = color_vary(0xf3ead0, seed + 1, 0.02f);
    color_t shade = color_scale(stone, 0.86f);
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xb9694e, seed + 2, 0.04f));
    color_t brick = PATTERN_COLOR(PATTERN_PAVING, color_vary(0xe2a688, seed + 3, 0.03f));
    color_t inside = color_scale(wall, 0.8f);
    const float turn = -0.236f, c = 1.5f, y0 = 0.04f;

    // cobbles on the street side, bricks with a white kerb round the building
    mesh_box(m, 0.02f, 0, 0.02f, 2.98f, 0.02f, 2.98f, shade, COBBLES(color_vary(0xb5ab92, seed + 4, 0.03f)));
    mesh_quad_out(m, v3(0.03f, 0.03f, 0.03f), v3(2.757f, 0.03f, 0.03f), v3(2.052f, 0.03f, 2.97f), v3(0.03f, 0.03f, 2.97f),
        v3(1, -1, 1), brick);
    decor_beam(m, v3(0.05f, 0.02f, 0.05f), v3(0.05f, 0.02f, 2.95f), 0.026f, stone);
    decor_beam(m, v3(0.05f, 0.02f, 2.95f), v3(2.05f, 0.02f, 2.95f), 0.026f, stone);
    decor_beam(m, v3(0.05f, 0.02f, 0.05f), v3(2.75f, 0.02f, 0.05f), 0.026f, stone);

    // all the rest is made straight and turned at the end
    const int first = m->count;
    const float x0 = 0.43f, x1 = 2.18f, z0 = 0.5f, z1 = 2.32f, xm = (x0 + x1) / 2, in = 0.17f, pier = 0.24f;
    const float cornice = 1.31f, eaves = 1.5f, ridge = 1.93f, slope = 0.42f, band = 0.66f;
    const float ex = x1 - in, wx = x0 + in, zc = c - 0.045f;
    // the round terrace of the entrance; the kerb leaves it on both sides
    for (int i = 0; i < 24; i++) {
        float a0 = PI_F * i / 24 - PI_F / 2, a1 = PI_F * (i + 1) / 24 - PI_F / 2, tx = 2.2f;
#define AT(a, r, y) v3(tx + cosf(a) * (r), (y), zc + sinf(a) * (r))
        vec3 under = v3(tx, -1, zc), centre = v3(tx, 0.034f, zc);
        mesh_tri_out(m, centre, AT(a0, 0.74f, 0.034f), AT(a1, 0.74f, 0.034f), under, brick);
        mesh_tri_out(m, v3(tx, 0.06f, zc), AT(a0, 0.45f, 0.06f), AT(a1, 0.45f, 0.06f), under, stone);
        mesh_quad_out(m, AT(a0, 0.45f, 0.03f), AT(a1, 0.45f, 0.03f), AT(a1, 0.45f, 0.06f), AT(a0, 0.45f, 0.06f), centre, shade);
        if (tx + cosf((a0 + a1) / 2) * 0.72f > 2.38f) {
            decor_beam(m, AT(a0, 0.715f, 0.022f), AT(a1, 0.715f, 0.022f), 0.026f, stone);
        }
#undef AT
    }
    box_faces(m, ex, 0.03f, zc - 0.45f, 2.2f, 0.06f, zc + 0.45f, shade, stone, FACES_ALL | TOP_FACE);
    decor_beam(m, v3(2.38f, 0.02f, zc + 0.69f), v3(2.38f, 0.02f, 2.84f), 0.026f, stone);
    decor_beam(m, v3(2.38f, 0.02f, zc - 0.69f), v3(2.38f, 0.02f, -0.1f), 0.026f, stone);

    // the hall: thick ends, the long walls between them set back
    decor_arcade(m, xm, z1, FACE_SOUTH, -0.7f, 0.7f, 0.6f, cornice, 3, 0.135f, 0.8f, 1.09f, 0.17f, wall, inside);
    for (int i = -1; i <= 1; i++) {
        // doors of the wards behind the open arches
        door(m, xm + i * 0.467f + 0.03f, z1 - 0.168f, 0.8f, 0.12f, 0.27f, FACE_SOUTH, 0, stone, OPENING);
    }
    box_faces(m, x0, y0, z1 - pier, x1, cornice, z1, wall, wall, FACES_EAST | FACES_WEST | FACES_NORTH);
    wquad(m, xm, z1, FACE_SOUTH, -(x1 - x0) / 2, -0.7f, y0, cornice, 0, wall);
    wquad(m, xm, z1, FACE_SOUTH, 0.7f, (x1 - x0) / 2, y0, cornice, 0, wall);
    box_faces(m, x0, y0, z0, x1, cornice, z0 + pier, wall, wall, FACES_ALL);
    box_faces(m, wx, y0, z0 + pier, ex, eaves + 0.05f, z1 - pier, wall, wall, FACES_EAST | FACES_WEST);
    for (int end = 0; end < 2; end++) {
        float a = end ? z1 - pier : z0, b = end ? z1 : z0 + pier, q = 0.03f;
        // plinth, string course and the cornice in three steps round each end
        box_faces(m, x0 - q, y0 - 0.02f, a - q, x1 + q, y0 + 0.06f, b + q, shade, stone, FACES_ALL | TOP_FACE);
        box_faces(m, x0 - q, band, a - q, x1 + q, band + 0.04f, b + (end ? -0.01f : q), shade, stone, FACES_ALL | TOP_FACE);
        box_faces(m, x0 - 0.015f, cornice, a - 0.015f, x1 + 0.015f, cornice + 0.04f, b + 0.015f, shade, stone, FACES_ALL | TOP_FACE);
        mesh_box(m, x0 - 0.045f, cornice + 0.04f, a - 0.045f, x1 + 0.045f, cornice + 0.085f, b + 0.045f, stone, stone);
        box_faces(m, x0 - 0.01f, cornice + 0.085f, a - 0.01f, x1 + 0.01f, eaves, b + 0.01f, shade, stone, FACES_ALL);
    }
    for (int side = 0; side < 2; side++) {
        int face = side ? FACE_EAST : FACE_WEST;
        float x = side ? ex : wx, s = (z1 - z0) / 2 - pier, zm = (z0 + z1) / 2;
        wbox(m, x, zm, face, -s, s, y0, y0 + 0.06f, 0, 0.03f, shade, stone);
        wbox(m, x, zm, face, -s, s, band, band + 0.04f, 0, 0.03f, shade, stone);
        wbox(m, x, zm, face, -s, s, eaves - 0.06f, eaves - 0.015f, 0, 0.025f, shade, stone);
        wbox(m, x, zm, face, -s, s, eaves - 0.015f, eaves + 0.045f, 0, 0.05f, shade, stone);
        for (int i = 0; i < 5; i++) {
            win(m, x, c + 0.33f - 0.19f * i, 0.95f, 0.085f, 0.1f, face, 0, wall, 0);
        }
    }
    // the roof: its ends reach out over the thick ends of the hall
    const float half = (x1 - x0) / 2 + 0.06f;
    color_t under = color_scale(0xb9694e, 0.5f);
    gable_strip(m, xm, half, z1 - pier - 0.05f, z1 + 0.06f, ridge, slope, roof, under);
    gable_strip(m, xm, half, z0 - 0.06f, z0 + pier + 0.05f, ridge, slope, roof, under);
    gable_strip(m, xm, half - in + 0.03f, z0 + pier + 0.05f, z1 - pier - 0.05f, ridge, slope, roof, under);
    decor_beam(m, v3(xm, ridge + 0.004f, z0 - 0.06f), v3(xm, ridge + 0.004f, z1 + 0.06f), 0.022f, roof);
    for (int end = 0; end < 2; end++) {
        // the pediments: a pale panel in a raking cornice, gilded carving on it
        float z = end ? z0 : z1, out = end ? -1 : 1, py = cornice + 0.085f, ph = (x1 - x0) / 2;
        float edge = ridge - ph * slope - 0.03f;
        int face = end ? FACE_NORTH : FACE_SOUTH;
        mesh_tri_out(m, v3(x0, edge, z + out * 0.011f), v3(x1, edge, z + out * 0.011f), v3(xm, ridge - 0.03f, z + out * 0.011f),
            v3(xm, py, z - out), stone);
        mesh_quad_out(m, v3(x0, py, z + out * 0.011f), v3(x1, py, z + out * 0.011f), v3(x1, edge, z + out * 0.011f),
            v3(x0, edge, z + out * 0.011f), v3(xm, py, z - out), stone);
        decor_beam(m, v3(x0 - 0.05f, edge - 0.03f, z + out * 0.03f), v3(xm, ridge - 0.06f, z + out * 0.03f), 0.03f, shade);
        decor_beam(m, v3(x1 + 0.05f, edge - 0.03f, z + out * 0.03f), v3(xm, ridge - 0.06f, z + out * 0.03f), 0.03f, shade);
        const color_t gold = 0xc98a22;
        int old = mesh_set_detail(m, 1);
        for (int side = -1; side <= 1; side += 2) {
            static const float SIZE[5] = { 0.12f, 0.1f, 0.078f, 0.056f, 0.036f };
            float s = 0.17f;
            for (int i = 0; i < 5; i++) {
                decor_tendril(m, xm, z, face, side * s, py + 0.03f + SIZE[i] * 1.1f, SIZE[i], side, i & 1 ? -1 : 1, 0.024f, gold);
                s += SIZE[i] * 1.85f;
            }
            // leaves over the vine
            float leaf[3][2] = { { side * 0.2f, py + 0.29f }, { side * 0.26f, py + 0.3f }, { side * 0.33f, py + 0.25f } };
            decor_ribbon(m, xm, z, face, (const float (*)[2]) leaf, 3, 0.022f, 0.024f, gold);
        }
        for (int i = -2; i <= 2; i++) {
            // a palmette in the middle
            float a = i * 0.42f, r = 0.25f - 0.025f * i * i;
            float petal[3][2] = { { 0, py + 0.05f }, { sinf(a) * r * 0.6f, py + 0.05f + cosf(a) * r * 0.6f },
                { sinf(a * 1.15f) * r, py + 0.05f + cosf(a * 1.15f) * r } };
            decor_ribbon(m, xm, z, face, (const float (*)[2]) petal, 3, 0.03f, 0.024f, gold);
        }
        mesh_set_detail(m, old);
        whalf_disc(m, xm, z, face, 0, py + 0.03f, 0.05f, 0.026f, 6, gold);
    }

    // the wing in front with its colonnade of arches
    const float wz = 2.76f, wa = 0.43f, wb = 2.13f, wt = 0.57f;
    decor_arcade(m, (wa + wb) / 2, wz, FACE_SOUTH, -(wb - wa) / 2, (wb - wa) / 2, y0, wt, 6, 0.092f, y0 + 0.035f, 0.38f, 0.16f, wall, inside);
    for (int i = 0; i < 6; i++) {
        float x = wa + (wb - wa) * (i + 0.5f) / 6 + 0.03f;
        if (i % 2 == 0) {
            door(m, x, wz - 0.158f, y0 + 0.035f, 0.1f, 0.3f, FACE_SOUTH, 0, stone, OPENING);
        }
    }
    box_faces(m, wa, y0, z1, wb, wt, wz, wall, wall, FACES_EAST | FACES_WEST);
    box_faces(m, wa - 0.03f, 0.02f, z1, wb + 0.03f, y0 + 0.03f, wz + 0.045f, shade, stone, FACES_ALL | TOP_FACE);
    shed_roof(m, wa - 0.03f, z1 - 0.01f, wb + 0.03f, wz + 0.04f, 0.79f, wt, FACE_NORTH, roof);
    for (int side = 0; side < 2; side++) {
        // the wing's end walls go up to its roof
        float x = side ? wb : wa;
        mesh_tri_out(m, v3(x, wt, wz), v3(x, wt, z1), v3(x, 0.77f, z1), v3(side ? x - 1 : x + 1, wt, z1), wall);
        win(m, x, (z1 + wz) / 2, 0.3f, 0.08f, 0.1f, side ? FACE_EAST : FACE_WEST, 0, wall, 0);
    }

    // the wing behind
    const float nx0 = 0.9f, nx1 = x1, nz = 0.2f, nt = 0.64f, nh = 1.05f;
    box_faces(m, nx0, y0, nz, nx1, nt, z0, wall, wall, FACES_ALL);
    box_faces(m, nx0 - 0.03f, 0.02f, nz - 0.03f, nx1 + 0.03f, y0 + 0.06f, z0, shade, stone, FACES_ALL | TOP_FACE);
    shed_roof(m, nx0 - 0.02f, nz - 0.03f, nx1 + 0.02f, z0 + 0.01f, nh, nt, FACE_SOUTH, roof);
    for (int side = 0; side < 2; side++) {
        float x = side ? nx1 : nx0;
        mesh_tri_out(m, v3(x, nt, nz), v3(x, nt, z0), v3(x, nh - 0.02f, z0), v3(side ? x - 1 : x + 1, nt, z0), wall);
        win(m, x, (nz + z0) / 2, 0.36f, 0.08f, 0.11f, side ? FACE_EAST : FACE_WEST, 0, wall, 0);
    }
    for (int i = 0; i < 4; i++) {
        win(m, nx0 + 0.17f + 0.31f * i, nz, 0.34f, 0.09f, 0.14f, FACE_NORTH, 0, wall, 0);
    }

    // the porch of the entrance and the hooded doors
    const float px = 2.22f, pt = 0.53f;
    door(m, ex, zc, y0 + 0.02f, 0.26f, 0.42f, FACE_EAST, 0, stone, OPENING);
    for (int side = -1; side <= 1; side += 2) {
        shape_column(m, px, zc + side * 0.23f, 0.06f, pt, 0.03f, COLUMN_DORIC, stone);
        wbox(m, ex, zc, FACE_EAST, side * 0.23f - 0.03f, side * 0.23f + 0.03f, y0, pt, 0, 0.03f, shade, stone);
        box_faces(m, ex, pt, zc + side * 0.23f - 0.03f, px + 0.035f, pt + 0.05f, zc + side * 0.23f + 0.03f, shade, stone, FACES_ALL);
        hooded_door(m, ex, zc + (side > 0 ? 0.47f : -0.5f), y0, FACE_EAST, stone, roof);
    }
    mesh_box(m, px - 0.03f, pt, zc - 0.26f, px + 0.035f, pt + 0.05f, zc + 0.26f, shade, stone);
    shape_roof(m, ex, zc - 0.26f, px + 0.035f, zc + 0.26f, pt + 0.05f, 0.14f, SHAPE_ROOF_GABLE_X, 0.045f, roof, stone);
    hooded_door(m, wx, c, y0, FACE_WEST, stone, roof);

    mesh_rotate(m, first, turn, c, c);
}

// The two bath houses: the plain one, and the one the game puts in good neighbourhoods. Their pools are sunk into
// the ground (model_has_own_ground); the water in them is a moving part, so a dry pool shows its white steps.
#define BATH_FLOOR 0.05f
#define BATH_X0 0.36f
#define BATH_X1 1.65f
#define BATH_Z0 0.42f
#define BATH_Z1 1.68f
#define BATH_WATER (-0.05f)
#define FANCY_X0 0.42f
#define FANCY_X1 1.62f
#define FANCY_Z0 0.42f
#define FANCY_Z1 1.68f
#define FANCY_CX 0.94f
#define FANCY_CZ 0.42f

/** Pool with white steps down on all sides, its rim at height y */
static void stepped_pool(mesh *m, float x0, float z0, float x1, float z1, float y, color_t white, color_t line)
{
    enum { STEPS = 4 };
    const float drop = 0.07f, run = 0.065f;
    for (int i = 0; i < STEPS; i++) {
        float a = run * i, b = run * (i + 1), top = y - drop * i, foot = top - drop;
        vec3 mid = v3((x0 + x1) / 2, foot, (z0 + z1) / 2);
        // the face of the step, seen from inside the pool, and the next tread with a dark line at its edge
        for (int side = 0; side < 4; side++) {
            vec3 p = side < 2 ? v3(x0 + a, 0, side ? z1 - a : z0 + a) : v3(side == 2 ? x0 + a : x1 - a, 0, z0 + a);
            vec3 q = side < 2 ? v3(x1 - a, 0, p.z) : v3(p.x, 0, z1 - a);
            vec3 r = side < 2 ? v3(x1 - b, 0, side ? z1 - b : z0 + b) : v3(side == 2 ? x0 + b : x1 - b, 0, z1 - b);
            vec3 s = side < 2 ? v3(x0 + b, 0, r.z) : v3(r.x, 0, z0 + b);
            vec3 away = v3(2 * p.x - mid.x, foot, 2 * p.z - mid.z);
            if (side < 2) {
                away.x = mid.x;
            } else {
                away.z = mid.z;
            }
            mesh_quad_out(m, v3(p.x, top, p.z), v3(q.x, top, q.z), v3(q.x, foot, q.z), v3(p.x, foot, p.z), away, color_scale(white, 0.8f));
            if (i < STEPS - 1) {
                vec3 e = v3_lerp(p, s, 0.2f), f = v3_lerp(q, r, 0.2f);
                mesh_quad_out(m, v3(p.x, foot, p.z), v3(q.x, foot, q.z), v3(f.x, foot, f.z), v3(e.x, foot, e.z), v3(mid.x, foot - 1, mid.z), line);
                mesh_quad_out(m, v3(e.x, foot, e.z), v3(f.x, foot, f.z), v3(r.x, foot, r.z), v3(s.x, foot, s.z), v3(mid.x, foot - 1, mid.z), white);
            }
        }
    }
    float in = run * (STEPS - 1);
    // small squares: from far away shadows are looked up at the corners only
    for (int i = 0; i < 6; i++) {
        for (int k = 0; k < 6; k++) {
            float w = (x1 - x0 - 2 * in) / 6, d = (z1 - z0 - 2 * in) / 6;
            mesh_flat(m, x0 + in + w * i, z0 + in + d * k, x0 + in + w * (i + 1), z0 + in + d * (k + 1), y - drop * STEPS, white);
        }
    }
}

/** Ground of a bath house round its pool, and the outside of the terrace it stands on */
static void bath_ground(mesh *m, float x0, float z0, float x1, float z1, float y, float edge, color_t floor, color_t side)
{
    const float e = 2 - edge;
    mesh_flat(m, edge, edge, e, z0, y, floor);
    mesh_flat(m, edge, z1, e, e, y, floor);
    mesh_flat(m, edge, z0, x0, z1, y, floor);
    mesh_flat(m, x1, z0, e, z1, y, floor);
    box_faces(m, edge, -0.01f, edge, e, y, e, side, side, FACES_ALL);
}

/** The strip of ground from the plot's edge to the terrace: the land has a hole where a bath house stands */
static void bath_edge(mesh *m, float edge, color_t c)
{
    const float in = edge + 0.005f;
    mesh_flat(m, 0, 0, 2, in, 0, c);
    mesh_flat(m, 0, 2 - in, 2, 2, 0, c);
    mesh_flat(m, 0, in, in, 2 - in, 0, c);
    mesh_flat(m, 2 - in, in, 2, 2 - in, 0, c);
}

/** Square pier with a white base and capital, as the plain bath house has them */
static void bath_pier(mesh *m, float x, float z, float y0, float y1, color_t stone, color_t white)
{
    color_t shade = color_scale(white, 0.86f);
    mesh_box_c(m, x, z, 0.085f, 0.085f, y0, y0 + 0.045f, shade, white);
    mesh_box_c(m, x, z, 0.066f, 0.066f, y0 + 0.045f, y0 + 0.07f, shade, white);
    float pr[] = { 0.056f, 0.05f, 0.046f, 0.05f }, ph[] = { 0, 0.03f, y1 - y0 - 0.16f, y1 - y0 - 0.12f };
    shape_lathe(m, x, y0 + 0.07f, z, pr, ph, 4, 8, stone, 0);
    mesh_box_c(m, x, z, 0.062f, 0.062f, y1 - 0.055f, y1 - 0.03f, shade, white);
    mesh_box_c(m, x, z, 0.08f, 0.08f, y1 - 0.03f, y1, shade, white);
}

/** Beam over piers from (x0, z0) to (x1, z1): white edges, a band of red tiles on top */
static void bath_beam(mesh *m, float x0, float z0, float x1, float z1, float y, color_t white, color_t red)
{
    color_t shade = color_scale(white, 0.86f);
    mesh_box(m, x0, y, z0, x1, y + 0.05f, z1, shade, white);
    mesh_box(m, x0 + 0.022f, y + 0.045f, z0 + 0.022f, x1 - 0.022f, y + 0.066f, z1 - 0.022f, color_scale(red, 0.8f), red);
}

/**
 * Bath house as the game draws it: a sunken pool with white steps, a statue on a round pedestal in the middle of it; round it
 * thick stone piers under a beam with red tiles, plants and flowers between them; in the north-east corner the
 * changing house under a tiled lean-to roof, a small portico before its door.
 */
static void bathhouse(mesh *m, unsigned int seed)
{
    color_t white = color_vary(0xf6f1e2, seed, 0.02f);
    color_t shade = color_scale(white, 0.86f);
    color_t stone = PATTERN_COLOR(PATTERN_ROCK, color_vary(0xa59d86, seed + 1, 0.04f));
    color_t red = PATTERN_COLOR(PATTERN_BRICK, color_vary(0xb4552c, seed + 2, 0.04f));
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xe07c50, seed + 3, 0.04f));
    color_t floor = PATTERN_COLOR(PATTERN_PAVING, color_vary(0xe3d6a4, seed + 4, 0.03f));
    color_t line = 0x4c4a46;
    const float y0 = BATH_FLOOR, beam_y = 0.41f;
    bath_edge(m, 0.015f, shade);
    bath_ground(m, BATH_X0, BATH_Z0, BATH_X1, BATH_Z1, y0, 0.015f, floor, shade);
    stepped_pool(m, BATH_X0, BATH_Z0, BATH_X1, BATH_Z1, y0, white, line);
    // a white rim with a yellow border round the pool
    static const float RIM[4][4] = { { BATH_X0 - 0.06f, BATH_Z0 - 0.06f, BATH_X1 + 0.06f, BATH_Z0 }, { BATH_X0 - 0.06f, BATH_Z1, BATH_X1 + 0.06f, BATH_Z1 + 0.06f },
        { BATH_X0 - 0.06f, BATH_Z0, BATH_X0, BATH_Z1 }, { BATH_X1, BATH_Z0, BATH_X1 + 0.06f, BATH_Z1 } };
    for (int i = 0; i < 4; i++) {
        mesh_box(m, RIM[i][0], y0, RIM[i][1], RIM[i][2], y0 + 0.018f, RIM[i][3], shade, white);
        mesh_flat(m, RIM[i][0] - 0.03f, RIM[i][1] - 0.03f, RIM[i][2] + 0.03f, RIM[i][3] + 0.03f, y0 + 0.004f, color_vary(0xd9b752, seed + 5, 0.04f));
    }
    // the statue in the pool
    float pr[] = { 0.15f, 0.15f, 0.12f, 0.09f, 0.085f, 0.09f, 0.125f, 0.13f, 0.1f, 0 };
    float ph[] = { 0, 0.21f, 0.23f, 0.25f, 0.28f, 0.36f, 0.38f, 0.41f, 0.42f, 0.42f };
    shape_lathe(m, 1.06f, y0 - 0.28f, 1.1f, pr, ph, 10, 14, white, 0);
    statue_figure(m, 1.06f, 1.1f, y0 + 0.14f, 0.86f, color_scale(white, 0.94f));

    // piers on all sides, the beam over them
    static const float AT[5] = { 0.12f, 0.555f, 0.99f, 1.425f, 1.86f };
    for (int i = 0; i < 5; i++) {
        bath_pier(m, AT[i], 1.88f, y0, beam_y, stone, white);
        if (i < 4) {
            bath_pier(m, 0.12f, AT[i], y0, beam_y, stone, white);
        }
        if (i > 0 && i < 4) {
            bath_pier(m, 1.88f, AT[i], y0, beam_y, stone, white);
        }
        if (i == 1) {
            bath_pier(m, AT[i], 0.12f, y0, beam_y, stone, white);
        }
    }
    bath_beam(m, 0.04f, 1.81f, 1.96f, 1.95f, beam_y, white, red);
    bath_beam(m, 0.05f, 0.05f, 0.19f, 1.83f, beam_y, white, red);
    bath_beam(m, 0.17f, 0.05f, 0.78f, 0.19f, beam_y, white, red);
    bath_beam(m, 1.81f, 0.4f, 1.95f, 1.83f, beam_y, white, red);

    // the changing house
    const float hx0 = 0.75f, hx1 = 1.93f, hz0 = 0.07f, hz1 = 0.36f, low = 0.4f, high = 0.5f;
    color_t plaster = PATTERN_COLOR(PATTERN_PLASTER, white);
    box_faces(m, hx0, y0, hz0, hx1, low, hz1, plaster, plaster, FACES_ALL);
    box_faces(m, hx0 - 0.012f, y0, hz0 - 0.012f, hx1 + 0.012f, y0 + 0.05f, hz1 + 0.012f, shade, white, FACES_ALL | TOP_FACE);
    box_faces(m, hx0, low, hz0, hx1, high - 0.01f, hz0 + 0.02f, plaster, plaster, FACES_NORTH);
    for (int side = 0; side < 2; side++) {
        float x = side ? hx1 : hx0;
        mesh_tri_out(m, v3(x, low, hz0), v3(x, low, hz1), v3(x, high - 0.01f, hz0), v3(side ? x - 1 : x + 1, low, hz0), plaster);
    }
    shed_roof(m, hx0 - 0.035f, hz0 - 0.035f, hx1 + 0.035f, hz1 + 0.06f, high + 0.01f, low - 0.005f, FACE_NORTH, roof);
    beam(m, v3(hx0 - 0.035f, high + 0.012f, hz0 - 0.03f), v3(hx1 + 0.035f, high + 0.012f, hz0 - 0.03f), 0.014f, roof);
    for (int i = 0; i < 4; i++) {
        win(m, 0.92f + 0.28f * i, hz0, 0.24f, 0.08f, 0.1f, FACE_NORTH, 1, white, 0);
    }
    win(m, hx1, 0.21f, 0.24f, 0.08f, 0.1f, FACE_EAST, 1, white, 0);
    win(m, 0.92f, hz1, 0.22f, 0.09f, 0.11f, FACE_SOUTH, 1, white, 0);
    win(m, 1.76f, hz1, 0.22f, 0.09f, 0.11f, FACE_SOUTH, 1, white, 0);
    // its portico: pilasters of red stone, a dark arched door, a gable; the steps go down into the pool
    const float px0 = 1.12f, px1 = 1.6f, pz = 0.62f, pm = (px0 + px1) / 2;
    color_t pilaster = PATTERN_COLOR(PATTERN_ROCK, 0xc98a5e);
    box_faces(m, px0, -0.24f, hz1, px1, y0, pz, shade, white, FACES_ALL | TOP_FACE);
    box_faces(m, pm - 0.15f, -0.24f, pz, pm + 0.15f, y0 - 0.06f, pz + 0.07f, shade, white, FACES_ALL | TOP_FACE);
    box_faces(m, pm - 0.15f, -0.24f, pz + 0.07f, pm + 0.15f, y0 - 0.12f, pz + 0.14f, shade, white, FACES_ALL | TOP_FACE);
    box_faces(m, px0 + 0.02f, y0, hz1, px1 - 0.02f, low, pz - 0.03f, plaster, plaster, FACES_ALL);
    door(m, pm, pz - 0.03f, y0, 0.19f, 0.31f, FACE_SOUTH, 1, white, OPENING);
    for (int side = -1; side <= 1; side += 2) {
        wbox(m, pm, pz - 0.03f, FACE_SOUTH, side * 0.18f - 0.045f, side * 0.18f + 0.045f, y0, low - 0.03f, 0, 0.035f, pilaster, pilaster);
        wbox(m, pm, pz - 0.03f, FACE_SOUTH, side * 0.18f - 0.055f, side * 0.18f + 0.055f, low - 0.05f, low - 0.02f, 0, 0.045f, shade, white);
    }
    box_faces(m, px0 - 0.01f, low - 0.02f, hz1, px1 + 0.01f, low + 0.015f, pz + 0.02f, shade, white, FACES_ALL);
    shape_roof(m, px0, hz1 - 0.24f, px1, pz + 0.01f, low + 0.015f, 0.18f, SHAPE_ROOF_GABLE_Z, 0.04f, color_scale(roof, 0.8f), white);

    // pots and flowers between the piers
    static const float POT[7][3] = { { 0.34f, 0.2f, 0.1f }, { 0.33f, 1.88f, 0.1f }, { 1.88f, 1.65f, 0.09f }, { 1.88f, 0.78f, 0.09f },
        { 0.12f, 0.77f, 0.07f }, { 0.12f, 1.2f, 0.07f }, { 0.12f, 1.64f, 0.07f } };
    for (int i = 0; i < 7; i++) {
        decor_potted_plant(m, POT[i][0], POT[i][1], y0, POT[i][2], seed + 10 + (unsigned int) i);
    }
    for (int i = 0; i < 3; i++) {
        // low white troughs with yellow flowers on the street side
        float x = AT[i + 1] + 0.217f;
        mesh_box_c(m, x, 1.89f, 0.1f, 0.045f, y0, y0 + 0.045f, shade, white);
        for (int k = 0; k < 9; k++) {
            float fx = x - 0.08f + 0.02f * k, fz = 1.89f + 0.03f * (rnd(seed + 30, i * 9 + k) - 0.5f);
            mesh_blob(m, fx, y0 + 0.055f + 0.015f * rnd(seed + 31, i * 9 + k), fz, 0.018f, 0.016f, 0.018f, k % 3 == 0 ? 0x4f8a34 : (k % 3 == 1 ? 0xf0dc62 : 0xfaf4d8));
        }
    }
}

/** A side of the fancy bath house: blue granite columns on stone bases, white arches, a parapet with a coping of tiles */
static void bath_arcade(mesh *m, float x, float z, int face, float half, int bays, color_t white, color_t blue, color_t stone)
{
    const float y0 = 0.07f, spring = 0.43f, top = 0.62f, parapet = 0.87f, d = 0.026f;
    color_t shade = color_scale(white, 0.86f), tile = PATTERN_COLOR(PATTERN_BRICK, 0xb8664a);
    float bay = half * 2 / bays, r = bay / 2 - 0.05f;
    for (int i = 0; i <= bays; i++) {
        vec3 p = wpt(x, z, face, -half + bay * i, 0, 0);
        mesh_box_c(m, p.x, p.z, 0.085f, 0.085f, y0, y0 + 0.06f, stone, stone);
        mesh_box_c(m, p.x, p.z, 0.068f, 0.068f, y0 + 0.06f, y0 + 0.1f, shade, white);
        float pr[] = { 0.055f, 0.047f, 0.041f, 0.047f }, ph[] = { 0, 0.02f, top - y0 - 0.15f, top - y0 - 0.13f };
        shape_lathe(m, p.x, y0 + 0.1f, p.z, pr, ph, 4, 10, blue, 0);
        mesh_box_c(m, p.x, p.z, 0.06f, 0.06f, top - 0.03f, top, shade, white);
        mesh_box_c(m, p.x, p.z, 0.066f, 0.066f, top, parapet + 0.02f, stone, stone);
    }
    for (int i = 0; i < bays; i++) {
        // the arch: both faces and its soffit
        enum { ARC = 8 };
        float c = -half + bay * (i + 0.5f), x0 = c - bay / 2, x1 = c + bay / 2;
        for (int side = -1; side <= 1; side += 2) {
            vec3 in = wpt(x, z, face, c, top, -side);
            float o = side * d;
            mesh_quad_out(m, wpt(x, z, face, x0, spring, o), wpt(x, z, face, c - r, spring, o), wpt(x, z, face, c - r, top, o), wpt(x, z, face, x0, top, o), in, white);
            mesh_quad_out(m, wpt(x, z, face, x1, spring, o), wpt(x, z, face, c + r, spring, o), wpt(x, z, face, c + r, top, o), wpt(x, z, face, x1, top, o), in, white);
            for (int k = 0; k < ARC; k++) {
                float a0 = PI_F * k / ARC, a1 = PI_F * (k + 1) / ARC, h = top - spring - 0.025f;
                float sa = c + r * cosf(a0), sb = c + r * cosf(a1), ya = spring + h * sinf(a0), yb = spring + h * sinf(a1);
                mesh_quad_out(m, wpt(x, z, face, sa, ya, o), wpt(x, z, face, sb, yb, o), wpt(x, z, face, sb, top, o), wpt(x, z, face, sa, top, o), in, white);
                if (side > 0) {
                    mesh_quad_out(m, wpt(x, z, face, sa, ya, -d), wpt(x, z, face, sb, yb, -d), wpt(x, z, face, sb, yb, d), wpt(x, z, face, sa, ya, d),
                        wpt(x, z, face, c, 5, 0), shade);
                }
            }
        }
    }
    // string course, parapet with sunken panels, coping
    vec3 a = wpt(x, z, face, -half, 0, 0), b = wpt(x, z, face, half, 0, 0);
    float lx = fminf(a.x, b.x), ux = fmaxf(a.x, b.x), lz = fminf(a.z, b.z), uz = fmaxf(a.z, b.z);
    int along_x = ux - lx > uz - lz;
#define COURSE(w, ya, yb, cs, ct) mesh_box(m, lx - (along_x ? 0 : (w)), ya, lz - (along_x ? (w) : 0), ux + (along_x ? 0 : (w)), yb, uz + (along_x ? (w) : 0), cs, ct)
    COURSE(0.065f, top, top + 0.035f, shade, white);
    COURSE(0.045f, top + 0.035f, parapet, stone, stone);
    COURSE(0.06f, parapet - 0.02f, parapet, shade, white);
    COURSE(0.045f, parapet, parapet + 0.014f, tile, tile);
#undef COURSE
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < bays; i++) {
        float c = -half + bay * (i + 0.5f), w = bay / 2 - 0.09f;
        for (int side = 0; side < 2; side++) {
            wbox(m, x, z, side ? (face + 2) & 3 : face, (side ? -c : c) - w, (side ? -c : c) + w, top + 0.06f, parapet - 0.045f, 0.045f, 0.052f, white, white);
        }
    }
    int tiles = (int) (half * 2 / 0.075f);
    for (int i = 0; i <= tiles; i++) {
        vec3 p = wpt(x, z, face, -half + half * 2 * i / tiles, 0, 0);
        mesh_box_c(m, p.x, p.z, along_x ? 0.026f : 0.05f, along_x ? 0.05f : 0.026f, parapet + 0.01f, parapet + 0.032f, tile, tile);
    }
    mesh_set_detail(m, old);
}

/**
 * The bath house of good neighbourhoods as the game draws it: arcades of blue granite columns under a stone parapet
 * on three sides, a low wall and white steps on the fourth, a pool; out of it at the back rises a round tower with
 * columns about it, stone lions at its foot, flowers along its rim and a statue in the basin on top.
 */
static void fancy_bathhouse(mesh *m, unsigned int seed)
{
    color_t white = color_vary(0xf6f2e8, seed, 0.02f);
    color_t shade = color_scale(white, 0.86f);
    color_t stone = PATTERN_COLOR(PATTERN_ROCK, color_vary(0xc9bfa8, seed + 1, 0.03f));
    color_t blue = PATTERN_COLOR(PATTERN_MARBLE, color_vary(0x3f6276, seed + 2, 0.04f));
    color_t line = 0x4c4a46;
    const float y0 = 0.07f, n = 0.13f;
    // two white steps, a floor of yellow and blue mosaic
    static const float HOLE[4] = { FANCY_X0, FANCY_Z0, FANCY_X1, FANCY_Z1 };
    bath_edge(m, 0.01f, shade);
    bath_ground(m, HOLE[0], HOLE[1], HOLE[2], HOLE[3], 0.025f, 0.01f, white, shade);
    bath_ground(m, HOLE[0], HOLE[1], HOLE[2], HOLE[3], 0.048f, 0.045f, white, line);
    bath_ground(m, HOLE[0], HOLE[1], HOLE[2], HOLE[3], y0, 0.08f, color_vary(0xe9ddb0, seed + 3, 0.03f), shade);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 30; i++) {
        for (int k = 0; k < 30; k++) {
            float x = 0.1f + 0.06f * i, z = 0.1f + 0.06f * k;
            if ((x + 0.06f > HOLE[0] - 0.03f && x < HOLE[2] + 0.03f && z + 0.06f > HOLE[1] - 0.03f && z < HOLE[3] + 0.03f) || (i + k) % 2) {
                continue;
            }
            static const color_t TILE[4] = { 0xd9b04a, 0x5a82b0, 0xe6cf8a, 0xc98a52 };
            mesh_flat(m, x + 0.006f, z + 0.006f, x + 0.054f, z + 0.054f, y0 + 0.003f, TILE[hash(seed + (unsigned int) (i / 2 * 7 + k / 2 * 13)) & 3]);
        }
    }
    mesh_set_detail(m, old);
    stepped_pool(m, HOLE[0], HOLE[1], HOLE[2], HOLE[3], y0, white, line);
    for (int i = 0; i < 4; i++) {
        float ax = i == 3 ? HOLE[2] : HOLE[0] - 0.05f, bx = i == 2 ? HOLE[0] : HOLE[2] + 0.05f;
        float az = i == 0 ? HOLE[1] - 0.05f : (i == 1 ? HOLE[3] : HOLE[1]), bz = i == 0 ? HOLE[1] : (i == 1 ? HOLE[3] + 0.05f : HOLE[3]);
        mesh_box(m, ax, y0, az, bx, y0 + 0.018f, bz, shade, white);
    }

    // arcades in the south, west and north; a low wall with pots in the east
    bath_arcade(m, (0.17f + 1.75f) / 2, 1.87f, FACE_SOUTH, 0.79f, 4, white, blue, stone);
    bath_arcade(m, 0.17f, (n + 1.87f) / 2, FACE_WEST, (1.87f - n) / 2, 4, white, blue, stone);
    bath_arcade(m, (0.17f + 1.75f) / 2, n, FACE_NORTH, 0.79f, 4, white, blue, stone);
    mesh_box(m, 1.71f, y0, n + 0.08f, 1.79f, y0 + 0.11f, 1.79f, stone, stone);
    mesh_box(m, 1.695f, y0 + 0.11f, n + 0.08f, 1.805f, y0 + 0.135f, 1.79f, 0xb8664a, PATTERN_COLOR(PATTERN_BRICK, 0xc47a5c));
    for (int i = 1; i < 4; i++) {
        mesh_box_c(m, 1.75f, 0.13f + 0.435f * i, 0.055f, 0.055f, y0, y0 + 0.17f, shade, white);
    }

    // the tower: a drum with columns round it on a broad foot, a disc with flowers, a golden basin with a statue
    const float cx = FANCY_CX, cz = FANCY_CZ, disc_y = 0.64f;
    float fr[] = { 0.4f, 0.4f, 0.36f, 0.36f, 0.3f, 0.27f, 0.27f }, fh[] = { -0.24f, 0.09f, 0.1f, 0.14f, 0.15f, 0.18f, disc_y };
    shape_lathe(m, cx, 0, cz, fr, fh, 7, 24, PATTERN_COLOR(PATTERN_STONE, color_scale(white, 0.9f)), 0);
    for (int i = 0; i < 12; i++) {
        float a = 2 * PI_F * i / 12;
        shape_column(m, cx + 0.29f * cosf(a), cz + 0.29f * sinf(a), 0.15f, disc_y, 0.036f, COLUMN_DORIC, white);
        if (i & 1) {
            // niches between them
            float b = a + PI_F / 12;
            int first = m->count;
            wquad(m, cx, cz + 0.272f, FACE_SOUTH, -0.03f, 0.03f, 0.24f, 0.45f, 0.002f, OPENING);
            whalf_disc(m, cx, cz + 0.272f, FACE_SOUTH, 0, 0.45f, 0.03f, 0.002f, 5, OPENING);
            mesh_rotate(m, first, PI_F / 2 - b, cx, cz);
        }
    }
    float dr[] = { 0.29f, 0.34f, 0.375f, 0.375f, 0.35f, 0.24f, 0.24f, 0.2f, 0.2f, 0 };
    float dh[] = { 0, 0.02f, 0.045f, 0.09f, 0.1f, 0.1f, 0.14f, 0.14f, 0.11f, 0.11f };
    shape_lathe(m, cx, disc_y, cz, dr, dh, 10, 28, white, 0);
    // the basin: rings of gold and blue mosaic
    static const color_t RING[4] = { 0xc7a540, 0x5f86a8, 0xd8c060, 0x7f9a4a };
    for (int i = 0; i < 4; i++) {
        for (int k = 0; k < 20; k++) {
            shape_sector_block(m, cx, cz, 0.05f * i, 0.05f * (i + 1), 2 * PI_F * k / 20, 2 * PI_F * (k + 1) / 20, disc_y + 0.1f, disc_y + 0.118f,
                0x6a5a30, color_vary(RING[i], seed + (unsigned int) (i * 20 + k), 0.12f));
        }
    }
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 14; i++) {
        float a = 2 * PI_F * i / 14, fx = cx + 0.295f * cosf(a), fz = cz + 0.295f * sinf(a);
        mesh_blob(m, fx, disc_y + 0.115f, fz, 0.034f, 0.024f, 0.034f, 0x3f7a34);
        mesh_blob(m, fx, disc_y + 0.135f, fz, 0.027f, 0.022f, 0.027f, i % 3 ? 0xb23a2c : 0xd8604a);
    }
    mesh_set_detail(m, old);
    mesh_box_c(m, cx, cz, 0.06f, 0.06f, disc_y + 0.1f, disc_y + 0.17f, shade, white);
    statue_figure(m, cx, cz, disc_y + 0.17f, 1.15f, color_scale(white, 0.95f));
    // stone lions at its foot, facing the pool
    for (int i = 0; i < 5; i++) {
        float a = PI_F * (0.1f + 0.2f * i), dx = cosf(a), dz = sinf(a), lx = cx + dx * 0.43f, lz = cz + dz * 0.43f;
        vec3 side = v3(-dz, 0, dx);
        color_t mane = color_scale(white, 0.84f);
        mesh_box_c(m, lx, lz, 0.065f, 0.065f, -0.22f, 0.07f, shade, white);
        mesh_box_c(m, lx, lz, 0.074f, 0.074f, 0.05f, 0.075f, shade, white);
        // sitting: haunches, a raised chest, forelegs, a maned head with ears and a muzzle
        mesh_blob(m, lx - dx * 0.035f, 0.115f, lz - dz * 0.035f, 0.052f, 0.045f, 0.052f, white);
        mesh_blob(m, lx + dx * 0.005f, 0.155f, lz + dz * 0.005f, 0.04f, 0.06f, 0.04f, white);
        mesh_blob(m, lx + dx * 0.014f, 0.21f, lz + dz * 0.014f, 0.05f, 0.052f, 0.05f, mane);
        mesh_blob(m, lx + dx * 0.045f, 0.212f, lz + dz * 0.045f, 0.031f, 0.033f, 0.031f, white);
        mesh_blob(m, lx + dx * 0.075f, 0.2f, lz + dz * 0.075f, 0.018f, 0.015f, 0.018f, white);
        for (int k = -1; k <= 1; k += 2) {
            vec3 o = v3(lx + side.x * 0.024f * k, 0, lz + side.z * 0.024f * k);
            beam(m, v3(o.x + dx * 0.03f, 0.16f, o.z + dz * 0.03f), v3(o.x + dx * 0.045f, 0.075f, o.z + dz * 0.045f), 0.011f, white);
            mesh_blob(m, o.x + dx * 0.055f, 0.082f, o.z + dz * 0.055f, 0.016f, 0.01f, 0.016f, white);
            mesh_blob(m, o.x + side.x * 0.006f * k + dx * 0.025f, 0.252f, o.z + side.z * 0.006f * k + dz * 0.025f, 0.011f, 0.014f, 0.011f, white);
        }
    }

    static const float POT[8][3] = { { 0.33f, 0.29f, 0.1f }, { 0.76f, 1.88f, 0.08f }, { 1.17f, 1.88f, 0.08f }, { 1.6f, 0.25f, 0.08f },
        { 1.88f, 1.02f, 0.09f }, { 1.88f, 1.55f, 0.07f }, { 1.67f, 1.45f, 0.06f }, { 1.67f, 0.95f, 0.06f } };
    for (int i = 0; i < 8; i++) {
        decor_potted_plant(m, POT[i][0], POT[i][1], POT[i][0] > 1.8f ? 0.07f : y0, POT[i][2], seed + 10 + (unsigned int) i);
    }
}

// ---------------------------------------------------------------------------------------------
// Education

/**
 * School as the game draws it: a two storey marble block on a high plinth with a terrace and a set-back
 * third storey on top, a wing under a tiled roof edged with antefixes on the west, a lavender porch with
 * an arch and a great scroll on its roof in the corner between them, a walled flower bed in front.
 */
static void school(mesh *m, unsigned int seed)
{
    color_t marble = PATTERN_COLOR(PATTERN_MARBLE, color_vary(0xecebe4, seed, 0.02f));
    color_t shade = color_scale(marble, 0.84f);
    color_t plaster = color_vary(0xf4f2ea, seed + 3, 0.01f);
    color_t lavender = color_vary(0xd2d0e6, seed + 4, 0.02f);
    color_t gold = color_vary(0xd0a83c, seed + 5, 0.03f);
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xc0582f, seed + 1, 0.04f));
    const float y0 = 0.045f;
    paved_plot(m, 0.02f, 0.02f, 1.98f, 1.98f, seed + 2);

    // the main block: a plinth, the ground floor with arches between pilasters, a low floor above it
    const float x0 = 1.05f, x1 = 1.9f, z0 = 0.14f, z1 = 1.54f, yp = 0.17f, ya = 0.58f, yb = 0.87f, yt = 0.92f;
    box_faces(m, x0, y0, z0 - 0.05f, x1 + 0.05f, yp - 0.03f, z1 + 0.05f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0, yp - 0.03f, z0 - 0.03f, x1 + 0.03f, yp, z1 + 0.03f, marble, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0, yp, z0, x1, yb, z1, marble, marble, FACES_ALL);
    box_faces(m, x0 - 0.02f, ya, z0 - 0.035f, x1 + 0.035f, ya + 0.022f, z1 + 0.035f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0 - 0.02f, ya + 0.022f, z0 - 0.05f, x1 + 0.05f, ya + 0.045f, z1 + 0.05f, marble, marble, FACES_ALL | TOP_FACE);
    for (int face = 0; face < 3; face++) {
        int end = face != FACE_EAST;
        float x = end ? (x0 + x1) / 2 : x1, z = end ? (face == FACE_SOUTH ? z1 : z0) : (z0 + z1) / 2;
        float half = end ? (x1 - x0) / 2 : (z1 - z0) / 2;
        int bays = end ? 2 : 3;
        float bay = (half * 2 - 0.1f) / bays;
        for (int i = 0; i <= bays; i++) {
            // pilasters with a foot and a capital
            float s = -half + 0.05f + bay * i;
            wbox(m, x, z, face, s - 0.036f, s + 0.036f, yp, ya, 0, 0.022f, marble, marble);
            wbox(m, x, z, face, s - 0.046f, s + 0.046f, yp, yp + 0.035f, 0, 0.032f, shade, marble);
            wbox(m, x, z, face, s - 0.046f, s + 0.046f, ya - 0.035f, ya, 0, 0.032f, marble, marble);
        }
        for (int i = 0; i < bays; i++) {
            float s = -half + 0.05f + bay * (i + 0.5f), w = end ? 0.1f : 0.105f, spring = yp + 0.19f;
            // blind niches to the south, windows on the other sides
            color_t c = face == FACE_SOUTH ? plaster : OPENING;
            wquad(m, x, z, face, s - w, s + w, yp + 0.02f, spring, 0.004f, c);
            whalf_disc(m, x, z, face, s, spring, w, 0.004f, 8, c);
            decor_arch_frame(m, x, z, face, s, yp, spring, w + 0.012f, 0.026f, 0.014f, shade);
            wbox(m, x, z, face, s - 0.016f, s + 0.016f, spring + w, spring + w + 0.05f, 0, 0.022f, marble, marble);
            vec3 p = wpt(x, z, face, s, 0, 0);
            win(m, p.x, p.z, ya + 0.12f, 0.055f, 0.1f, face, 0, marble, 0);
        }
    }
    // the terrace with its parapet and two turquoise bowls of flowers
    box_faces(m, x0 - 0.05f, yb, z0 - 0.05f, x1 + 0.05f, yb + 0.03f, z1 + 0.05f, shade, marble, FACES_ALL);
    box_faces(m, x0 - 0.075f, yb + 0.03f, z0 - 0.075f, x1 + 0.075f, yt, z1 + 0.075f, marble, marble, FACES_ALL | TOP_FACE);
    shape_low_wall(m, x0 - 0.05f, z0 - 0.05f, x1 + 0.05f, z1 + 0.05f, yt, 0.075f, 0.05f, marble);
    for (int i = 0; i < 2; i++) {
        float x = x0 + 0.17f + 0.5f * i, z = 1.31f;
        float pr[] = { 0.05f, 0.05f, 0.1f, 0.125f, 0.115f, 0.1f, 0 };
        float ph[] = { 0, 0.02f, 0.05f, 0.085f, 0.085f, 0.07f, 0.07f };
        shape_lathe(m, x, yt, z, pr, ph, 7, 14, 0x3aa0a0, 0);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 9; k++) {
            float a = 2.4f * k, r = 0.026f * sqrtf((float) k);
            mesh_blob(m, x + cosf(a) * r, yt + 0.09f, z + sinf(a) * r, 0.022f, 0.025f, 0.022f, k % 3 ? 0x2f6a34 : 0xe08a34);
        }
        mesh_set_detail(m, old);
    }
    // the top storey, set back; a wide arched window of three lights to the south, a flat roof with a rim
    const float ux0 = 1.0f, ux1 = 1.77f, uz0 = 0.3f, uz1 = 1.08f, yu = 1.2f;
    walls(m, ux0, uz0, ux1, uz1, yt, yu - yt, marble, shade);
    const float ws = (ux0 + ux1) / 2, wy = yt + 0.1f;
    wquad(m, ws, uz1, FACE_SOUTH, -0.16f, 0.16f, wy - 0.05f, wy + 0.01f, 0.004f, OPENING);
    whalf_disc(m, ws, uz1, FACE_SOUTH, 0, wy + 0.01f, 0.16f, 0.004f, 10, OPENING);
    decor_arch_frame(m, ws, uz1, FACE_SOUTH, 0, wy - 0.05f, wy + 0.01f, 0.17f, 0.024f, 0.014f, shade);
    for (int i = -1; i <= 1; i += 2) {
        wbox(m, ws, uz1, FACE_SOUTH, i * 0.055f - 0.016f, i * 0.055f + 0.016f, wy - 0.05f, wy + 0.15f, 0, 0.014f, plaster, plaster);
    }
    wbox(m, ws, uz1, FACE_SOUTH, -0.2f, 0.2f, wy - 0.065f, wy - 0.045f, 0, 0.026f, shade, marble);
    for (int i = 0; i < 2; i++) {
        float z = uz0 + 0.22f + 0.34f * i, x = ux0 + 0.24f + 0.3f * i;
        win(m, ux1, z, yt + 0.09f, 0.06f, 0.12f, FACE_EAST, 0, marble, 0);
        win(m, ux0, z, yt + 0.09f, 0.06f, 0.12f, FACE_WEST, 0, marble, 0);
        win(m, x, uz0, yt + 0.09f, 0.06f, 0.12f, FACE_NORTH, 0, marble, 0);
    }
    box_faces(m, ux0 - 0.035f, yu, uz0 - 0.035f, ux1 + 0.035f, yu + 0.025f, uz1 + 0.035f, shade, marble, FACES_ALL);
    box_faces(m, ux0 - 0.06f, yu + 0.025f, uz0 - 0.06f, ux1 + 0.06f, yu + 0.05f, uz1 + 0.06f, marble, marble, FACES_ALL | TOP_FACE);
    mesh_flat(m, ux0 - 0.06f, uz0 - 0.06f, ux1 + 0.06f, uz1 + 0.06f, yu + 0.001f, shade);
    shape_low_wall(m, ux0 - 0.03f, uz0 - 0.03f, ux1 + 0.03f, uz1 + 0.03f, yu + 0.05f, 0.07f, 0.045f, marble);
    int old = mesh_set_detail(m, 1);
    // slabs of the roof: some lie a little higher
    for (int i = 0; i < 9; i++) {
        if (rnd(seed + 11, i) < 0.55f) {
            float x = ux0 + 0.06f + 0.22f * (i % 3), z = uz0 + 0.06f + 0.225f * (i / 3);
            box_faces(m, x, yu + 0.05f, z, x + 0.2f, yu + 0.06f + 0.008f * rnd(seed + 12, i), z + 0.2f, shade, marble, FACES_ALL | TOP_FACE);
        }
    }
    mesh_set_detail(m, old);

    // the wing on the west under a low hipped roof
    const float wx0 = 0.08f, wx1 = x0, wz0 = 0.2f, wz1 = 1.8f, yw = 0.58f;
    walls(m, wx0, wz0, 0.53f, wz1, y0, yw - y0, plaster, shade); // it leaves room for the porch
    walls(m, 0.5f, wz0, wx1, 1.48f, y0, yw - y0, plaster, shade);
    box_faces(m, wx0 - 0.03f, yw - 0.03f, wz0 - 0.03f, wx1, yw, wz1 + 0.03f, shade, marble, FACES_NORTH | FACES_SOUTH | FACES_WEST | TOP_FACE);
    mesh_flat(m, wx0 - 0.03f, wz0 - 0.03f, wx1, wz1 + 0.03f, yw - 0.031f, shade);
    // the roof leans against the block: slopes to the west, the south and the north
    const float rl = wx0 - 0.055f, rn = wz0 - 0.055f, rs = wz1 + 0.055f, yh = yw + 0.24f, run = 0.62f;
    vec3 sw = v3(rl, yw, rs), nw = v3(rl, yw, rn), se = v3(wx1, yw, rs), ne = v3(wx1, yw, rn);
    vec3 ts = v3(wx1, yh, rs - run), tn = v3(wx1, yh, rn + run), low = v3(0.8f, 0, 1);
    mesh_quad_out(m, nw, sw, ts, tn, low, roof);
    mesh_tri_out(m, sw, se, ts, low, roof);
    mesh_tri_out(m, nw, ne, tn, low, roof);
    beam(m, sw, ts, 0.018f, color_scale(roof, 1.08f));
    beam(m, nw, tn, 0.018f, color_scale(roof, 1.08f));
    // white antefixes all along the eaves
    for (int i = 0; i < 34; i++) {
        float s = rn + (rs - rn) * i / 33;
        mesh_box(m, rl - 0.012f, yw - 0.012f, s - 0.014f, rl + 0.02f, yw + 0.045f, s + 0.014f, marble, marble);
        float x = rl + (wx1 - rl) * i / 33;
        if ((i & 1) && i < 32) {
            mesh_box(m, x - 0.014f, yw - 0.012f, rs - 0.02f, x + 0.014f, yw + 0.045f, rs + 0.012f, marble, marble);
            mesh_box(m, x - 0.014f, yw - 0.012f, rn - 0.012f, x + 0.014f, yw + 0.045f, rn + 0.02f, marble, marble);
        }
    }
    // a great inscription on the front, two stone benches under it
    wbox(m, 0.29f, wz1, FACE_SOUTH, -0.175f, 0.175f, 0.25f, 0.5f, 0, 0.02f, shade, marble);
    wquad(m, 0.29f, wz1, FACE_SOUTH, -0.15f, 0.15f, 0.272f, 0.478f, 0.022f, plaster);
    old = mesh_set_detail(m, 1);
    decor_writing(m, 0.29f, wz1, FACE_SOUTH, -0.135f, 0.135f, 0.285f, 0.465f, 4, 0.026f, 0.025f, 0x6a7096, seed);
    mesh_set_detail(m, old);
    for (int i = 0; i < 2; i++) {
        float x = i ? 0.29f : 0.07f, w = i ? 0.2f : 0.13f;
        box_faces(m, x + 0.015f, y0, 1.82f, x + w - 0.015f, y0 + 0.07f, 1.91f, shade, marble, FACES_ALL);
        mesh_box(m, x, y0 + 0.07f, 1.81f, x + w, y0 + 0.1f, 1.925f, marble, marble);
    }
    for (int i = 0; i < 4; i++) {
        win(m, wx0, wz0 + 0.24f + 0.37f * i, y0 + 0.2f, 0.12f, 0.2f, FACE_WEST, 1, marble, 0);
        if (i < 2) {
            win(m, 0.36f + 0.4f * i, wz0, y0 + 0.2f, 0.12f, 0.2f, FACE_NORTH, 1, marble, 0);
        }
    }

    // the porch in the corner: a deep arch, a gilded band, carvings above it, the great scroll on its roof
    const float px0 = 0.53f, px1 = 1.08f, pz0 = 1.34f, pz1 = 1.88f, pt = 0.66f, pm = (px0 + px1) / 2, open = 0.12f;
    shape_arcade(m, px0, (pz0 + pz1) / 2, px1, (pz0 + pz1) / 2, y0, 0.4f - y0, pz1 - pz0, 1, 1 - open * 2 / (px1 - px0), lavender);
    door(m, pm, 1.49f, y0, 0.19f, 0.27f, FACE_SOUTH, 1, lavender, OPENING);
    box_faces(m, px0, y0, pz0, px1, 0.4f, 1.49f, lavender, lavender, FACES_SOUTH);
    box_faces(m, px0, 0.4f, pz0, px1, pt, pz1, lavender, lavender, FACES_ALL);
    decor_arch_frame(m, pm, pz1, FACE_SOUTH, 0, y0, 0.4f - open - fmaxf(0.03f, (0.4f - y0) * 0.12f), open + 0.012f, 0.026f, 0.01f, marble);
    for (int face = 1; face < 4; face++) {
        float x = face == FACE_SOUTH ? pm : (face == FACE_EAST ? px1 : px0), z = face == FACE_SOUTH ? pz1 : (pz0 + pz1) / 2;
        float half = face == FACE_SOUTH ? (px1 - px0) / 2 : (pz1 - pz0) / 2;
        wbox(m, x, z, face, -half - 0.014f, half + 0.014f, 0.4f, 0.425f, 0, 0.018f, gold, gold);
        decor_carved_band(m, x, z, face, -half + 0.03f, half - 0.03f, 0.465f, pt - 0.04f, color_scale(lavender, 0.8f), color_scale(lavender, 1.08f));
    }
    box_faces(m, px0 - 0.03f, pt, pz0, px1 + 0.03f, pt + 0.02f, pz1 + 0.03f, shade, marble, FACES_ALL);
    mesh_box(m, px0 - 0.055f, pt + 0.02f, pz0, px1 + 0.055f, pt + 0.05f, pz1 + 0.055f, marble, marble);
    box_faces(m, px0 + 0.02f, pt + 0.05f, pz0 + 0.02f, px1 - 0.02f, pt + 0.075f, pz1 - 0.05f, shade, marble, FACES_ALL | TOP_FACE);
    decor_scroll(m, pm - 0.03f, pt + 0.07f, 1.6f, 0.38f, 0.4f, gold);

    // the flower bed: a low carved wall, earth, ferns and a small palm; a stone ball and a potted plant beside it
    const float bx0 = 1.14f, bx1 = 1.9f, bz0 = 1.6f, bz1 = 1.87f, bh = 0.17f;
    color_t cream = color_vary(0xeee6c8, seed + 6, 0.02f);
    box_faces(m, bx0, y0, bz0, bx1, bh, bz1, cream, cream, FACES_ALL);
    mesh_flat(m, bx0, bz0, bx1, bz1, bh - 0.02f, 0x4a3826);
    shape_low_wall(m, bx0 - 0.012f, bz0 - 0.012f, bx1 + 0.012f, bz1 + 0.012f, bh - 0.02f, 0.035f, 0.045f, marble);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float s = -0.34f + 0.085f * i;
        wquad(m, (bx0 + bx1) / 2, bz1, FACE_SOUTH, s - 0.03f, s + 0.03f, y0 + 0.025f, y0 + 0.075f, 0.004f, color_scale(cream, 0.72f));
    }
    for (int i = 0; i < 12; i++) {
        float x = bx0 + 0.09f + 0.052f * i, z = bz0 + 0.08f + 0.11f * rnd(seed + 20, i);
        if (i % 3 == 2) {
            mesh_blob(m, x, bh + 0.03f, z, 0.022f, 0.022f, 0.022f, i % 2 ? 0xd8483c : 0xe8c85a);
        }
        for (int k = 0; k < 6; k++) {
            float a = 1.047f * k + i, l = 0.075f + 0.05f * rnd(seed + 21 + i, k), h = 0.07f + 0.07f * rnd(seed + 40 + i, k);
            vec3 root = v3(x, bh - 0.02f, z), mid = v3(x + cosf(a) * l * 0.6f, bh + h, z + sinf(a) * l * 0.6f);
            vec3 tip = v3(x + cosf(a) * l * 1.25f, bh + h * 0.6f, z + sinf(a) * l * 1.25f), side = v3(-sinf(a) * 0.016f, 0, cosf(a) * 0.016f);
            color_t leaf = color_scale(0x3a7a32, 0.8f + 0.4f * rnd(seed + 60 + i, k));
            vec3 below = v3(x, bh - 1, z);
            mesh_tri_out(m, root, v3_add(mid, side), v3_sub(mid, side), below, leaf);
            mesh_tri_out(m, v3_add(mid, side), v3_sub(mid, side), tip, below, leaf);
        }
    }
    mesh_set_detail(m, old);
    shape_palm(m, 1.36f, 1.7f, bh - 0.02f, 0.36f, 0x34782e, 0x6a5236, seed + 7);
    float br[] = { 0, 0.05f, 0.07f, 0.05f, 0 };
    float bhh[] = { 0, 0.02f, 0.07f, 0.12f, 0.14f };
    shape_lathe(m, 1.17f, bh + 0.01f, 1.63f, br, bhh, 5, 10, 0xa8aaa6, 0);
    float vr[] = { 0.035f, 0.055f, 0.07f, 0.055f, 0.068f, 0.05f };
    float vh[] = { 0, 0.03f, 0.08f, 0.12f, 0.135f, 0.13f };
    shape_lathe(m, 1.06f, y0, 1.9f, vr, vh, 6, 10, marble, 2);
    shape_bush(m, 1.06f, 1.9f, y0 + 0.12f, 0.07f, 0x3f7c34, seed + 8);
}

typedef struct {
    color_t marble, shade, panel, relief, gold, roof;
} academy_stone;

#define ACADEMY_WALL 0.46f

/** A length of the wall round the court: x, z the middle of its outer foot; carved outside, plain inside */
static void academy_wall(mesh *m, float x, float z, int face, float s0, float s1, const academy_stone *c)
{
    const float y0 = 0.045f, t = 0.13f;
    wbox(m, x, z, face, s0, s1, y0, ACADEMY_WALL, -t, 0, c->marble, c->marble);
    wquad(m, x, z, (face + 2) & 3, -s1, -s0, y0, ACADEMY_WALL, t, c->shade);
    wbox(m, x, z, face, s0 - 0.02f, s1 + 0.02f, y0, y0 + 0.07f, -0.02f, 0.022f, c->shade, c->marble);
    decor_carved_band(m, x, z, face, s0 + 0.03f, s1 - 0.03f, y0 + 0.11f, ACADEMY_WALL - 0.06f, c->panel, c->relief);
    // the coping stands out on both sides
    vec3 a = wpt(x, z, face, s0 - 0.02f, 0, -t - 0.02f), b = wpt(x, z, face, s1 + 0.02f, 0, 0.024f);
    box_faces(m, fminf(a.x, b.x), ACADEMY_WALL - 0.012f, fminf(a.z, b.z), fmaxf(a.x, b.x), ACADEMY_WALL + 0.034f, fmaxf(a.z, b.z),
        color_scale(c->marble, 0.94f), c->marble, FACES_ALL | TOP_FACE);
}

/** The gatehouse, front to the south, round (cx, cz); it is turned a little afterwards */
static void academy_gate(mesh *m, float cx, float cz, const academy_stone *c)
{
    const float hx = 0.5f, hz = 0.29f, y0 = 0.045f, y1 = 0.72f, y2 = 0.97f, open = 0.15f;
    shape_arcade(m, cx - hx, cz, cx + hx, cz, y0, y1 - y0, hz * 2, 1, 1 - open * 2 / (hx * 2), c->marble);
    walls(m, cx - hx, cz - hz, cx + hx, cz + hz, y1, y2 - y1, c->marble, c->shade);
    for (int face = 0; face < 4; face++) {
        int front = (face & 1) == 0;
        float half = front ? hx : hz;
        vec3 n = face_n(face);
        float x = cx + n.x * hx, z = cz + n.z * hz;
        decor_carved_band(m, x, z, face, -half + 0.03f, half - 0.03f, y1 + 0.05f, y2 - 0.035f, c->panel, c->relief);
        // two gilded bands: under the carving, and where the arch springs
        wbox(m, x, z, face, -half - 0.012f, half + 0.012f, y1, y1 + 0.026f, 0, 0.018f, c->gold, c->gold);
        if (front) {
            wbox(m, x, z, face, -half - 0.012f, -open - 0.02f, 0.44f, 0.464f, 0, 0.018f, c->gold, c->gold);
            wbox(m, x, z, face, open + 0.02f, half + 0.012f, 0.44f, 0.464f, 0, 0.018f, c->gold, c->gold);
        } else {
            wbox(m, x, z, face, -half - 0.012f, half + 0.012f, 0.44f, 0.464f, 0, 0.018f, c->gold, c->gold);
        }
        wbox(m, x, z, face, -half, front ? -open - 0.03f : half, y0, y0 + 0.06f, 0, 0.016f, c->shade, c->marble);
        if (front) {
            wbox(m, x, z, face, open + 0.03f, half, y0, y0 + 0.06f, 0, 0.016f, c->shade, c->marble);
            float spring = y1 - open - fmaxf(0.03f, (y1 - y0) * 0.12f);
            decor_arch_frame(m, x, z, face, 0, y0, spring, open + 0.012f, 0.03f, 0.008f, c->shade);
            int old = mesh_set_detail(m, 1);
            wbox(m, x, z, face, -0.025f, 0.025f, spring + open - 0.005f, y1, 0, 0.02f, c->marble, c->marble);
            mesh_set_detail(m, old);
        }
    }
    // gilded chests with a dark band on both sides of the arch
    for (int i = 0; i < 2; i++) {
        float x = cx + (i ? 0.29f : -0.31f), z = cz + hz + 0.02f;
        box_faces(m, x - 0.07f, y0, z, x + 0.07f, y0 + 0.05f, z + 0.09f, c->gold, color_scale(c->gold, 1.12f), FACES_ALL | TOP_FACE);
        box_faces(m, x - 0.062f, y0 + 0.05f, z, x + 0.062f, y0 + 0.09f, z + 0.08f, 0x2c2620, 0x2c2620, FACES_ALL);
        box_faces(m, x - 0.07f, y0 + 0.09f, z, x + 0.07f, y0 + 0.14f, z + 0.09f, c->gold, color_scale(c->gold, 1.12f), FACES_ALL | TOP_FACE);
    }
    // the roof: two thin slabs, a step in the middle, the statue on a round base
    box_faces(m, cx - hx - 0.035f, y2, cz - hz - 0.035f, cx + hx + 0.035f, y2 + 0.022f, cz + hz + 0.035f, c->shade, c->marble, FACES_ALL);
    mesh_box(m, cx - hx - 0.065f, y2 + 0.022f, cz - hz - 0.065f, cx + hx + 0.065f, y2 + 0.06f, cz + hz + 0.065f, c->marble, c->marble);
    const float yr = y2 + 0.06f, sx = cx - 0.1f, sz = cz - 0.02f;
    box_faces(m, sx - 0.27f, yr, sz - 0.19f, sx + 0.27f, yr + 0.03f, sz + 0.19f, c->shade, c->marble, FACES_ALL | TOP_FACE);
    box_faces(m, sx - 0.22f, yr + 0.03f, sz - 0.14f, sx + 0.22f, yr + 0.055f, sz + 0.14f, c->shade, c->marble, FACES_ALL | TOP_FACE);
    float pr[] = { 0.095f, 0.095f, 0.066f, 0.062f, 0.08f, 0.08f };
    float ph[] = { 0, 0.025f, 0.04f, 0.085f, 0.095f, 0.11f };
    shape_lathe(m, sx, yr + 0.055f, sz, pr, ph, 6, 12, c->marble, 2);
    // a scholar in a toga who holds out a gilded scroll
    person p = person_statue(PERSON_TOGA, HEAD_CURLS, c->marble);
    p.beard = 1;
    p.hand_l = v3(0.24f, 0.64f, -0.12f);
    p.hand_r = v3(0.24f, 0.64f, 0.12f);
    person_joints j = person_build(m, sx, yr + 0.165f, sz, 0.5f, 0, &p);
    float hy = (j.hand_l.y + j.hand_r.y) / 2 + 0.012f, hz2 = (j.hand_l.z + j.hand_r.z) / 2;
    float hx0 = fminf(j.hand_l.x, j.hand_r.x) - 0.02f, hx1 = fmaxf(j.hand_l.x, j.hand_r.x) + 0.02f;
    beam(m, v3(hx0, hy, hz2 + 0.012f), v3(hx1, hy, hz2 + 0.012f), 0.014f, 0xe0b048);
    beam(m, v3(hx0, hy + 0.03f, hz2 - 0.018f), v3(hx1, hy + 0.03f, hz2 - 0.018f), 0.014f, 0xe0b048);
}

/**
 * Academy as the game draws it: a low wall with carved tendrils round a paved court, a gatehouse set a
 * little askew in its front with a deep arch, gilded bands and a scholar on the roof. Behind it, up a wide
 * flight of steps, the lecture hall: tall columns on carved blocks, rows of columns along its sides under
 * a gilded ledge with small windows above it, a low roof edged with marble and a great scroll on the gable.
 * Four cypresses along the west side, a sundial at the front corner.
 */
static void academy(mesh *m, unsigned int seed)
{
    academy_stone c;
    c.marble = PATTERN_COLOR(PATTERN_MARBLE, color_vary(0xefede6, seed, 0.02f));
    c.shade = color_scale(c.marble, 0.84f);
    c.panel = color_vary(0x7c8c90, seed + 1, 0.03f);
    c.relief = color_vary(0xc6d2d2, seed + 1, 0.02f);
    c.gold = color_vary(0xc89a34, seed + 3, 0.03f);
    c.roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xc0582f, seed + 2, 0.04f));
    const float yf = 0.045f;
    // the plot: cobbles at the rim, marble slabs at the foot of the walls, a dark floor in the court
    box_faces(m, 0.02f, 0, 0.02f, 2.98f, 0.02f, 2.98f, 0x9a9470, COBBLES(color_vary(0xb4ae88, seed + 4, 0.03f)), FACES_ALL | TOP_FACE);
    box_faces(m, 0.1f, 0.02f, 0.06f, 2.94f, yf, 2.76f, c.shade, c.marble, FACES_ALL | TOP_FACE);
    mesh_flat(m, 0.29f, 0.25f, 2.71f, 2.53f, yf + 0.004f, PATTERN_COLOR(PATTERN_PAVING, color_vary(0x8c8a84, seed + 5, 0.03f)));
    mesh_flat(m, 0.32f, 0.28f, 0.74f, 2.42f, yf + 0.008f, PATTERN_COLOR(PATTERN_GRASS, color_vary(0x5c7c38, seed + 6, 0.04f)));

    // the wall: straight on three sides; in the front it leads out to the gatehouse on the left
    const float wx0 = 0.16f, wx1 = 2.84f, wz0 = 0.12f, wz1 = 2.66f;
    academy_wall(m, wx0, (wz0 + wz1) / 2, FACE_WEST, -(wz1 - wz0) / 2, (wz1 - wz0) / 2, &c);
    academy_wall(m, wx1, (wz0 + wz1) / 2, FACE_EAST, -(wz1 - wz0) / 2, (wz1 - wz0) / 2, &c);
    academy_wall(m, (wx0 + wx1) / 2, wz0, FACE_NORTH, -(wx1 - wx0) / 2 + 0.13f, (wx1 - wx0) / 2 - 0.13f, &c);
    academy_wall(m, 2.45f, wz1, FACE_SOUTH, -0.39f, 0.26f, &c);
    int first = m->count;
    academy_wall(m, 0.78f, wz1, FACE_SOUTH, -0.4f, 0.6f, &c);
    mesh_rotate(m, first, -0.16f, wx0, wz1);
    // slabs under the gate and a way through it
    first = m->count;
    box_faces(m, 1.12f, 0.02f, 2.16f, 2.28f, yf + 0.006f, 2.88f, c.shade, c.marble, FACES_ALL | TOP_FACE);
    academy_gate(m, 1.7f, 2.5f, &c);
    mesh_rotate(m, first, 0.17f, 1.7f, 2.5f);
    decor_sundial(m, 2.56f, 2.82f, 0.02f, 0.125f, c.marble);

    // the platform of the hall and its steps
    const float hx0 = 0.9f, hx1 = 2.62f, hz0 = 0.27f, hz1 = 1.54f, yp = 0.34f;
    box_faces(m, hx0 - 0.03f, yf, hz0 - 0.01f, hx1 + 0.03f, yp - 0.12f, hz1, c.shade, c.marble, FACES_ALL | TOP_FACE);
    box_faces(m, hx0, yp - 0.12f, hz0, hx1, yp - 0.03f, hz1, c.marble, c.marble, FACES_ALL);
    box_faces(m, hx0 - 0.018f, yp - 0.03f, hz0 - 0.01f, hx1 + 0.018f, yp, hz1 + 0.01f, c.marble, c.marble, FACES_ALL | TOP_FACE);
    shape_stairs(m, hx0 - 0.03f, hz1 + 0.01f, hx1 + 0.03f, 1.94f, yf, yp, FACE_SOUTH, 6, c.marble);

    // the hall itself: a lower floor behind its columns, the ledge, an upper floor with small windows
    const float x0 = 1.05f, x1 = 2.47f, z0 = 0.4f, z1 = 1.08f, yl = 0.84f, yc = 1.36f, xm = (x0 + x1) / 2;
    walls(m, x0, z0, x1, z1, yp, yc - yp, c.marble, c.shade);
    box_faces(m, x0 - 0.13f, yl, z0 - 0.12f, x1 + 0.13f, yl + 0.03f, z1 + 0.04f, c.shade, c.marble, FACES_NORTH | FACES_EAST | FACES_WEST | TOP_FACE);
    mesh_flat(m, x0 - 0.13f, z0 - 0.12f, x1 + 0.13f, z1 + 0.04f, yl, color_scale(c.shade, 0.7f));
    box_faces(m, x0 - 0.15f, yl + 0.03f, z0 - 0.14f, x1 + 0.15f, yl + 0.062f, z1 + 0.05f, c.gold, c.marble,
        FACES_NORTH | FACES_EAST | FACES_WEST | TOP_FACE);
    for (int side = 0; side < 2; side++) {
        float x = side ? x1 : x0, out = side ? 1.0f : -1.0f;
        int face = side ? FACE_EAST : FACE_WEST;
        for (int i = 0; i < 6; i++) {
            float z = z0 - 0.06f + (z1 - z0 + 0.06f) * i / 5;
            shape_column(m, x + out * 0.08f, z, yp, yl, 0.036f, COLUMN_DORIC, c.marble);
            if (i < 5) {
                float zw = z0 + 0.07f + (z1 - z0 - 0.14f) * i / 4;
                win(m, x, zw, yl + 0.16f, 0.06f, 0.16f, face, 1, c.marble, 0);
            }
        }
        wbox(m, x, (z0 + z1) / 2, face, -(z1 - z0) / 2 - 0.02f, (z1 - z0) / 2, yc - 0.12f, yc - 0.09f, 0, 0.02f, c.shade, c.marble);
    }
    for (int i = 1; i < 7; i++) {
        float x = x0 - 0.08f + (x1 - x0 + 0.16f) * i / 7;
        shape_column(m, x, z0 - 0.06f, yp, yl, 0.036f, COLUMN_DORIC, c.marble);
    }
    for (int i = 0; i < 6; i++) {
        win(m, x0 + 0.13f + (x1 - x0 - 0.26f) * i / 5, z0, yl + 0.16f, 0.06f, 0.16f, FACE_NORTH, 1, c.marble, 0);
    }
    wbox(m, xm, z0, FACE_NORTH, -(x1 - x0) / 2, (x1 - x0) / 2, yc - 0.12f, yc - 0.09f, 0, 0.02f, c.shade, c.marble);

    // the wall behind the front columns: pilasters, a marble ledge at both sides of the door, a window over it
    door(m, xm, z1, yp, 0.3f, 0.5f, FACE_SOUTH, 0, c.marble, OPENING);
    wbox(m, xm, z1, FACE_SOUTH, -0.21f, 0.21f, yp + 0.52f, yp + 0.56f, 0, 0.05f, c.shade, c.marble);
    win(m, xm, z1, yp + 0.63f, 0.12f, 0.2f, FACE_SOUTH, 1, c.marble, 0);
    for (int side = -1; side <= 1; side += 2) {
        float s = side * 0.47f;
        wbox(m, xm, z1, FACE_SOUTH, s - 0.24f, s + 0.24f, yl, yl + 0.045f, 0, 0.06f, c.shade, c.marble);
        for (int i = 0; i < 3; i++) {
            float q = s + (i - 1) * 0.21f;
            wbox(m, xm, z1, FACE_SOUTH, q - 0.028f, q + 0.028f, yp, yl, 0, 0.03f, c.marble, c.marble);
        }
        win(m, xm + side * 0.365f, z1, yp + 0.12f, 0.09f, 0.26f, FACE_SOUTH, 0, c.marble, 0);
        win(m, xm + side * 0.365f, z1, yl + 0.13f, 0.08f, 0.2f, FACE_SOUTH, 1, c.marble, 0);
    }

    // four tall columns, each on a carved block
    static const float COLUMNS[4] = { -0.7f, -0.3f, 0.3f, 0.7f };
    for (int i = 0; i < 4; i++) {
        float x = xm + COLUMNS[i], z = 1.38f, half = 0.12f, yb = yp + 0.18f;
        box_faces(m, x - half, yp, z - half, x + half, yb - 0.025f, z + half, c.panel, c.panel, FACES_ALL);
        box_faces(m, x - half - 0.014f, yp, z - half - 0.014f, x + half + 0.014f, yp + 0.025f, z + half + 0.014f, c.shade, c.marble,
            FACES_ALL | TOP_FACE);
        box_faces(m, x - half - 0.014f, yb - 0.025f, z - half - 0.014f, x + half + 0.014f, yb, z + half + 0.014f, c.relief, c.marble,
            FACES_ALL | TOP_FACE);
        int old = mesh_set_detail(m, 1);
        for (int f = 0; f < 4; f++) {
            vec3 n = face_n(f);
            float fx = x + n.x * half, fz = z + n.z * half, r = 0.044f;
            decor_tendril(m, fx, fz, f, -r * 1.15f, yp + 0.09f, r, 1, 1, 0.006f, c.relief);
            decor_tendril(m, fx, fz, f, r * 1.15f, yp + 0.09f, r, -1, 1, 0.006f, c.relief);
        }
        mesh_set_detail(m, old);
        shape_column(m, x, z, yb, yc, 0.062f, COLUMN_CORINTHIAN, c.marble);
    }

    // the roof: a low gable edged with marble all round, carvings in its ends
    const float rx0 = xm - 0.82f, rx1 = xm + 0.82f, rz0 = 0.36f, rz1 = 1.5f, rise = 0.33f, ye = yc + 0.1f;
    mesh_quad_out(m, v3(rx0, yc, rz0), v3(rx1, yc, rz0), v3(rx1, yc, rz1), v3(rx0, yc, rz1), v3(xm, yc + 1, 1), c.shade);
    float top = pediment_roof(m, rx0, rz0, rx1, rz1, yc, 0.075f, rise, 1, c.roof, c.marble);
    const float ox = 0.05f, oz = 0.036f, w = 0.032f, slope = rise / (rx1 - rx0) * 2;
    vec3 left0 = v3(rx0 - ox, ye - ox * slope + 0.012f, rz0 - oz), left1 = v3(left0.x, left0.y, rz1 + oz);
    vec3 right0 = v3(rx1 + ox, left0.y, rz0 - oz), right1 = v3(right0.x, left0.y, rz1 + oz);
    vec3 ridge0 = v3(xm, top - 0.002f, rz0 - oz), ridge1 = v3(xm, top - 0.002f, rz1 + oz);
    beam(m, left0, left1, w, c.marble);
    beam(m, right0, right1, w, c.marble);
    beam(m, left0, ridge0, w, c.marble);
    beam(m, right0, ridge0, w, c.marble);
    beam(m, left1, ridge1, w, c.marble);
    beam(m, right1, ridge1, w, c.marble);
    for (int i = 0; i < 4; i++) {
        vec3 p = i & 1 ? (i & 2 ? right1 : right0) : (i & 2 ? left1 : left0);
        mesh_box_c(m, p.x, p.z, w * 1.15f, w * 1.15f, p.y - w * 1.2f, p.y + w * 1.2f, c.marble, c.marble);
    }
    for (int end = 0; end < 2; end++) {
        int face = end ? FACE_NORTH : FACE_SOUTH;
        float z = end ? rz0 - 0.014f : rz1 + 0.014f, y = ye + 0.02f;
        vec3 in = wpt(xm, z, face, 0, y, -1);
        mesh_tri_out(m, wpt(xm, z, face, -0.66f, y, 0.002f), wpt(xm, z, face, 0.66f, y, 0.002f), wpt(xm, z, face, 0, y + 0.265f, 0.002f),
            in, c.panel);
        int old = mesh_set_detail(m, 1);
        decor_tendril(m, xm, z, face, 0, y + 0.115f, 0.075f, 1, 1, 0.007f, c.relief);
        for (int side = -1; side <= 1; side += 2) {
            decor_tendril(m, xm, z, face, side * 0.165f, y + 0.08f, 0.06f, (float) side, 1, 0.007f, c.relief);
            decor_tendril(m, xm, z, face, side * 0.3f, y + 0.06f, 0.045f, (float) side, 1, 0.007f, c.relief);
            decor_tendril(m, xm, z, face, side * 0.41f, y + 0.045f, 0.032f, (float) side, 1, 0.007f, c.relief);
        }
        mesh_set_detail(m, old);
    }
    decor_scroll(m, xm - 0.02f, top - 0.05f, rz1 + 0.01f, 0.38f, 0.36f, c.gold);
    // a palmette on the ridge at the back
    mesh_box_c(m, xm, rz0, 0.05f, 0.04f, top - 0.02f, top + 0.05f, c.shade, c.marble);
    for (int i = -1; i <= 1; i++) {
        mesh_blob(m, xm + i * 0.035f, top + 0.085f - 0.02f * fabsf((float) i), rz0, 0.024f, 0.05f, 0.022f, c.marble);
    }

    // cypresses along the west side
    for (int i = 0; i < 4; i++) {
        float x = 0.52f + 0.03f * (i & 1), z = 0.42f + 0.56f * i, h = 1.22f + 0.1f * rnd(seed, i);
        color_t leaf = color_vary(0x2c5522, seed + 7 + i, 0.06f);
        shape_cypress(m, x, z, yf, h, 0.15f, leaf);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 14; k++) {
            float a = 2.4f * k + i, q = (k + 0.5f) / 14, r = 0.115f * (q < 0.35f ? 0.75f + q * 0.7f : 1.25f - q * 0.9f);
            mesh_blob(m, x + cosf(a) * r, yf + h * (0.12f + 0.76f * q), z + sinf(a) * r, 0.05f, 0.085f, 0.05f,
                color_scale(leaf, 0.88f + 0.3f * rnd(seed + i, k)));
        }
        mesh_set_detail(m, old);
    }
}

/**
 * Library as the game draws it: a white marble hall on a podium inside a low wall. A temple porch at
 * the top of the stairs, a balcony over it with a tiled aedicule at each end, a wide slab of a roof,
 * a round colonnade with a statue on it at the side, ivy on the corner, a great scroll at the front.
 */
static void library(mesh *m, unsigned int seed)
{
    color_t marble = PATTERN_COLOR(PATTERN_MARBLE, color_vary(0xf0eee8, seed, 0.02f));
    color_t shade = color_scale(marble, 0.84f);
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xc0603a, seed + 1, 0.05f));
    const float yf = 0.3f, y1 = 0.96f, y2 = 1.62f, x0 = 0.2f, x1 = 1.5f, z0 = 0.12f, zu = 0.84f, zb = 1.14f;
    paved_plot(m, 0.03f, 0.03f, 1.97f, 1.97f, seed + 2);
    // the wall round the plot, open at the stairs
    static const float RING[5][4] = { { 0.05f, 0.05f, 1.95f, 0.1f }, { 0.05f, 0.1f, 0.1f, 1.95f }, { 1.9f, 0.1f, 1.95f, 1.95f },
        { 0.1f, 1.9f, 0.4f, 1.95f }, { 1.24f, 1.9f, 1.9f, 1.95f } };
    for (int i = 0; i < 5; i++) {
        const float *w = RING[i];
        box_faces(m, w[0], 0.045f, w[1], w[2], 0.16f, w[3], shade, marble, FACES_ALL);
        box_faces(m, w[0] - 0.012f, 0.16f, w[1] - 0.012f, w[2] + 0.012f, 0.185f, w[3] + 0.012f, shade, marble, FACES_ALL | TOP_FACE);
    }
    box_faces(m, x0 - 0.06f, 0.045f, z0 - 0.04f, x1 + 0.06f, yf, zb + 0.18f, shade, marble, FACES_ALL | TOP_FACE);
    shape_stairs(m, 0.42f, zb + 0.18f, 1.22f, 1.93f, 0.045f, yf, FACE_SOUTH, 8, marble);
    // the ground floor and its cornice, which carries the balcony
    walls(m, x0, z0, x1, zb, yf, y1 - yf, marble, shade);
    box_faces(m, x0 - 0.03f, y1, z0 - 0.03f, x1 + 0.03f, y1 + 0.04f, zb + 0.03f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0 - 0.05f, y1 + 0.04f, z0 - 0.05f, x1 + 0.05f, y1 + 0.07f, zb + 0.05f, shade, marble, FACES_ALL | TOP_FACE);
    // the upper floor stands back behind the balcony; bands and the slab of the roof with its rim
    walls(m, x0, z0, x1, zu, y1 + 0.07f, y2 - y1 - 0.07f, marble, shade);
    box_faces(m, x0 - 0.02f, y2 - 0.16f, z0 - 0.02f, x1 + 0.02f, y2 - 0.13f, zu + 0.02f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0 - 0.04f, y2, z0 - 0.04f, x1 + 0.04f, y2 + 0.05f, zu + 0.08f, shade, marble, FACES_ALL);
    box_faces(m, x0 - 0.07f, y2 + 0.05f, z0 - 0.07f, x1 + 0.07f, y2 + 0.11f, zu + 0.11f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0 - 0.07f, y2 + 0.11f, z0 - 0.07f, x1 + 0.07f, y2 + 0.14f, z0 - 0.03f, shade, marble, FACES_ALL | TOP_FACE);
    box_faces(m, x0 - 0.07f, y2 + 0.11f, z0 - 0.03f, x0 - 0.03f, y2 + 0.14f, zu + 0.11f, shade, marble, FACES_ALL | TOP_FACE);
    shape_statue_figure(m, x0, zu + 0.04f, y2 + 0.11f, 0.24f, marble);
    // an aedicule at each end of the balcony, balusters between them
    for (int i = 0; i < 2; i++) {
        float a = i ? x1 - 0.4f : x0, b = a + 0.4f, y = y1 + 0.07f, h = 0.4f;
        walls(m, a + 0.02f, zu, b - 0.02f, zb - 0.08f, y, h, marble, shade);
        wquad(m, (a + b) / 2, zb - 0.08f, FACE_SOUTH, -0.07f, 0.07f, y, y + h - 0.06f, 0.004f, OPENING);
        for (int k = 0; k < 4; k++) {
            col(m, a + 0.05f + 0.1f * k, zb - 0.02f, y, y + h, 0.02f, marble);
        }
        pediment_roof(m, a, zu, b, zb + 0.02f, y + h, 0.04f, 0.13f, 1, roof, marble);
    }
    box_faces(m, x0 + 0.4f, y1 + 0.17f, zb - 0.02f, x1 - 0.4f, y1 + 0.2f, zb + 0.02f, shade, marble, FACES_ALL | TOP_FACE);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float x = x0 + 0.44f + i * 0.0525f;
        box_faces(m, x - 0.01f, y1 + 0.07f, zb - 0.01f, x + 0.01f, y1 + 0.17f, zb + 0.01f, marble, marble, FACES_ALL);
    }
    mesh_set_detail(m, old);
    win(m, 0.85f, zu, y1 + 0.13f, 0.12f, 0.26f, FACE_SOUTH, 1, marble, OPENING);
    // the porch: its walls, two pairs of columns, the pediment
    door(m, 0.72f, zb, yf, 0.2f, 0.38f, FACE_SOUTH, 0, marble, OPENING);
    static const float PX[4] = { 0.45f, 0.55f, 0.89f, 0.99f };
    for (int i = 0; i < 4; i++) {
        col(m, PX[i], zb + 0.13f, yf, yf + 0.46f, 0.026f, marble);
    }
    pediment_roof(m, 0.4f, zb - 0.02f, 1.04f, zb + 0.17f, yf + 0.46f, 0.05f, 0.15f, 1, roof, marble);
    win(m, 0.3f, zb, yf + 0.14f, 0.1f, 0.26f, FACE_SOUTH, 0, marble, OPENING);
    win(m, 1.2f, zb, yf + 0.14f, 0.1f, 0.26f, FACE_SOUTH, 0, marble, OPENING);
    // the sides: pilasters and windows on both floors
    for (int side = 0; side < 2; side++) {
        float x = side ? x1 : x0;
        int face = side ? FACE_EAST : FACE_WEST;
        for (int k = 0; k < 4; k++) {
            float z = z0 + 0.03f + (zu - z0 - 0.06f) * k / 3;
            wbox(m, x, z, face, -0.03f, 0.03f, y1 + 0.07f, y2 - 0.16f, 0, 0.02f, marble, marble);
            if (k < 3) {
                win(m, x, z + 0.11f, y1 + 0.14f, 0.09f, 0.24f, face, 0, marble, OPENING);
                if (!side) {
                    win(m, x, z + 0.11f, yf + 0.14f, 0.09f, 0.26f, face, 0, marble, OPENING);
                }
            }
        }
        if (!side) {
            wbox(m, x, zb - 0.03f, face, -0.03f, 0.03f, yf, y1, 0, 0.02f, marble, marble);
        }
    }
    for (int i = 0; i < 3; i++) {
        win(m, 0.4f + 0.42f * i, z0, yf + 0.14f, 0.1f, 0.26f, FACE_NORTH, 0, marble, OPENING);
        win(m, 0.4f + 0.42f * i, z0, y1 + 0.14f, 0.1f, 0.24f, FACE_NORTH, 0, marble, OPENING);
    }
    // the round colonnade at the side with a statue on its roof
    const float pz = 0.5f, pr = 0.3f;
    shape_sector_block(m, x1, pz, 0.01f, pr + 0.05f, -PI_F / 2, 0, 0.045f, yf, shade, marble);
    shape_sector_block(m, x1, pz, 0.01f, pr + 0.05f, 0, PI_F / 2, 0.045f, yf, shade, marble);
    for (int i = 0; i < 6; i++) {
        float a = -PI_F / 2 + 0.12f + (PI_F - 0.24f) * i / 5;
        col(m, x1 + cosf(a) * pr, pz + sinf(a) * pr, yf, yf + 0.42f, 0.026f, marble);
    }
    for (int i = 0; i < 8; i++) {
        float a = -PI_F / 2 + PI_F * i / 8, b = a + PI_F / 8;
        shape_sector_block(m, x1, pz, 0.01f, pr + 0.05f, a, b, yf + 0.42f, yf + 0.5f, shade, marble);
    }
    wquad(m, x1, pz, FACE_EAST, -0.1f, 0.1f, yf, yf + 0.36f, 0.004f, OPENING);
    box_faces(m, x1 + 0.1f, yf + 0.5f, pz - 0.06f, x1 + 0.22f, yf + 0.56f, pz + 0.06f, shade, marble, FACES_ALL | TOP_FACE);
    shape_statue_figure(m, x1 + 0.16f, pz, yf + 0.56f, 0.4f, marble);
    // ivy up the front corner, from a bed with shrubs
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 16; i++) {
        float y = 0.1f + 0.05f * i, u = rnd(seed, i + 60) * 0.12f;
        mesh_blob(m, x1 + 0.02f - (i & 1 ? u : 0), y, zb + 0.02f - (i & 1 ? 0 : u), 0.045f, 0.05f, 0.045f,
            color_vary(0x2c5a22, seed + (unsigned int) i, 0.12f));
    }
    for (int i = 0; i < 4; i++) {
        shrub(m, 1.42f + 0.12f * i, 1.52f + 0.1f * (i & 1), 0.045f, 0.05f, 0.09f, color_vary(LEAF, seed + 70 + (unsigned int) i, 0.1f));
    }
    mesh_set_detail(m, old);
    // the great scroll, unrolled on a stand
    int first = m->count;
    color_t paper = color_vary(0xf0dca4, seed + 3, 0.02f);
    box_faces(m, 0.0f, 0.045f, 1.52f, 0.5f, 0.13f, 1.68f, 0x3a3430, 0x4a423c, FACES_ALL | TOP_FACE);
    box_faces(m, 0.03f, 0.16f, 1.58f, 0.47f, 0.52f, 1.61f, paper, paper, FACES_ALL);
    hcyl(m, 0, 0.0f, 0.5f, 0.17f, 1.62f, 0.05f, 8, paper, color_scale(paper, 0.7f));
    hcyl(m, 0, 0.0f, 0.5f, 0.54f, 1.6f, 0.05f, 8, paper, color_scale(paper, 0.7f));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        wquad(m, 0.25f, 1.61f, FACE_SOUTH, -0.18f, 0.17f - 0.05f * (i & 1), 0.25f + 0.045f * i, 0.265f + 0.045f * i, 0.004f, 0x3a2c1c);
    }
    mesh_set_detail(m, old);
    mesh_rotate(m, first, PI_F / 4, 0.25f, 1.6f);
}

// ---------------------------------------------------------------------------------------------
// Prefecture, engineers and mission

/**
 * Prefecture as the game draws it: a small dark timber watch house with a hipped tiled roof, an open
 * front with the prefects' gear, a red banner on a tall pole, on a paved plot.
 */
static void prefecture(mesh *m, unsigned int seed)
{
    color_t wood = color_vary(0xb08c60, seed, 0.04f);
    color_t dark = color_vary(0x5a4430, seed + 1, 0.04f);
    color_t roof = color_vary(0xc0683c, seed + 2, 0.05f);
    const float x0 = 0.18f, x1 = 0.72f, z0 = 0.1f, z1 = 0.52f, h = 0.32f;
    // pale kerb, pink forecourt
    mesh_flat(m, 0, 0, 1, 1, 0.004f, color_vary(0xe8e0b8, seed + 3, 0.03f));
    mesh_flat(m, 0.12f, 0.08f, 0.86f, 0.86f, 0.007f, PATTERN_COLOR(PATTERN_PAVING, color_vary(0xe8a8a0, seed + 4, 0.03f)));
    // the hut: closed on three sides, a wide round arch to the south under a barrel roof
    box_faces(m, x0, 0, z0, x1, h, z1, wood, wood, FACES_SOUTH);
    box_faces(m, x0, 0, z0, x1, h, z1, dark, dark, FACES_NORTH | FACES_EAST | FACES_WEST);
    const float xm = (x0 + x1) / 2;
    const int n = 8;
    float px = 0, py = 0;
    for (int i = 0; i <= n; i++) {
        float a = PI_F * (1 - (float) i / n);
        float x = xm + cosf(a) * ((x1 - x0) / 2 + 0.05f), y = h - 0.02f + sinf(a) * 0.15f;
        if (i) {
            vec3 in = v3(xm, 0, 0.3f);
            mesh_quad_out(m, v3(px, py, z0 - 0.05f), v3(x, y, z0 - 0.05f), v3(x, y, z1 + 0.06f), v3(px, py, z1 + 0.06f), in, roof);
            mesh_quad_out(m, v3(px, py - 0.03f, z0 - 0.05f), v3(x, y - 0.03f, z0 - 0.05f), v3(x, y - 0.03f, z1 + 0.06f),
                v3(px, py - 0.03f, z1 + 0.06f), v3(xm, 5, 0.3f), color_scale(roof, 0.5f));
            for (int side = 0; side < 2; side++) {
                float z = side ? z1 + 0.06f : z0 - 0.05f, zw = side ? z1 : z0;
                vec3 back = v3(xm, py, side ? z - 1 : z + 1);
                mesh_quad_out(m, v3(px, py - 0.03f, z), v3(x, y - 0.03f, z), v3(x, y, z), v3(px, py, z), back,
                    color_scale(roof, 1.15f));
                mesh_tri_out(m, v3(xm, h - 0.03f, zw), v3(px, py - 0.02f, zw), v3(x, y - 0.02f, zw), back, side ? wood : dark);
            }
        }
        px = x;
        py = y;
    }
    // the arch: pale voussoirs round a dark opening, a pale pier at each side
    wquad(m, xm, z1, FACE_SOUTH, -0.2f, 0.2f, 0, 0.2f, 0.004f, 0xe8dcc4);
    whalf_disc(m, xm, z1, FACE_SOUTH, 0, 0.2f, 0.2f, 0.004f, 8, 0xe8dcc4);
    wquad(m, xm, z1, FACE_SOUTH, -0.16f, 0.16f, 0, 0.2f, 0.008f, OPENING);
    whalf_disc(m, xm, z1, FACE_SOUTH, 0, 0.2f, 0.16f, 0.008f, 8, OPENING);
    for (int i = 0; i < 4; i++) {
        mesh_box_c(m, (i & 1) ? x1 - 0.015f : x0 + 0.015f, (i & 2) ? z1 : z0, 0.022f, 0.022f, 0, h, color_scale(wood, 0.8f), wood);
    }
    int old = mesh_set_detail(m, 1);
    // fire buckets and ladders in the doorway, a bench and jars beside it
    bucket(m, xm - 0.09f, z1 + 0.05f, 0, 0.03f, 0xc8a840);
    bucket(m, xm + 0.08f, z1 + 0.04f, 0, 0.03f, 0xc8a840);
    beam(m, v3(xm - 0.02f, 0, z1 + 0.06f), v3(xm + 0.01f, 0.27f, z1 + 0.012f), 0.012f, WOOD);
    beam(m, v3(xm + 0.04f, 0, z1 + 0.06f), v3(xm + 0.06f, 0.27f, z1 + 0.012f), 0.012f, WOOD);
    mesh_box(m, 0.06f, 0.05f, 0.42f, 0.13f, 0.075f, 0.68f, WOOD_DARK, 0x8a5048);
    amphora_lo(m, 0.1f, 0.34f, 0, 0.14f, 0x8a4a38);
    win(m, x1, 0.28f, 0.16f, 0.1f, 0.1f, FACE_EAST, 0, wood, 0);
    mesh_set_detail(m, old);
    // a lamp post in front
    beam(m, v3(0.76f, 0, 0.78f), v3(0.76f, 0.3f, 0.78f), 0.026f, 0x2c2a2a);
    mesh_box_c(m, 0.76f, 0.78f, 0.03f, 0.03f, 0.3f, 0.36f, 0xd8dcec, 0xf0f0f8);
    // the red banner of the vigiles on a cross bar over the roof
    const float fx = 0.38f, fz = 0.4f, top = 0.84f;
    beam(m, v3(fx, h + 0.1f, fz), v3(fx, top + 0.05f, fz), 0.016f, 0xc8a070);
    beam(m, v3(fx - 0.15f, top, fz), v3(fx + 0.15f, top, fz), 0.02f, 0xc8a070);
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
    // the pole of the blue flag
    beam(m, v3(0.3f, yc + 0.1f, 0.3f), v3(0.3f, yc + 0.62f, 0.3f), 0.018f, WOOD_DARK);
    mesh_blob(m, 0.3f, yc + 0.63f, 0.3f, 0.018f, 0.018f, 0.018f, 0xd9b23c);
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
    small_person(m, 1.7f, 0.8f, 0, 0.2f, 0x8a6a4a);
}

// ---------------------------------------------------------------------------------------------
// Natives

/** Pale field stones scattered in the grass */
static void field_stones(mesh *m, float x, float z, float spread, int count, unsigned int seed)
{
    for (int i = 0; i < count; i++) {
        float r = 0.022f + 0.035f * rnd(seed, i * 3);
        mesh_blob(m, x + (rnd(seed, i * 3 + 1) - 0.5f) * spread, r * 0.5f, z + (rnd(seed, i * 3 + 2) - 0.5f) * spread,
            r * 1.2f, r * 0.9f, r, color_vary(i & 1 ? 0xe8e4d0 : 0xd8d098, seed + (unsigned int) i, 0.06f));
    }
}

/**
 * Native hut as the game draws it: a small round hut of dark upright poles under a low dome of
 * weathered thatch with a tuft on top, on grass, with trodden earth and pale stones round it.
 */
static void native_hut(mesh *m, unsigned int seed)
{
    color_t thatch = PATTERN_COLOR(PATTERN_THATCH, color_vary(0xb09084, seed, 0.05f));
    color_t pole = PATTERN_COLOR(PATTERN_WOOD, color_vary(0x6a5248, seed + 1, 0.06f));
    const float cx = 0.52f, cz = 0.44f, r = 0.205f, eave = 0.22f;
    mesh_flat(m, 0, 0, 1, 1, 0.004f, 0x6a8a30);
    disc(m, cx, 0.007f, cz + 0.04f, 0.38f, 12, PATTERN_COLOR(PATTERN_SAND, 0xb0a868));
    mesh_cylinder(m, cx, cz, r - 0.012f, 0, eave, 14, color_scale(pole, 0.6f), pole);
    // the poles of the wall, but for the doorway to the south-east
    const int n = 20;
    for (int i = 0; i < n; i++) {
        float a = 2 * PI_F * i / n;
        if (a > 0.45f && a < 1.1f) {
            continue;
        }
        float x = cx + cosf(a) * r, z = cz + sinf(a) * r;
        beam(m, v3(x, 0, z), v3(x, eave + 0.02f, z), 0.03f, color_vary(pole, seed + 10u + (unsigned int) i, 0.14f));
    }
    float da = 0.78f;
    vec3 dc = v3(cx + cosf(da) * (r - 0.004f), 0, cz + sinf(da) * (r - 0.004f));
    vec3 t = v3(-sinf(da) * 0.07f, 0, cosf(da) * 0.07f), up = v3(0, 0.22f, 0);
    mesh_quad_out(m, v3_sub(dc, t), v3_add(dc, t), v3_add(v3_add(dc, t), up), v3_add(v3_sub(dc, t), up), v3(cx, 0.1f, cz), OPENING);
    // the dome of thatch, its ragged eave, the smoke hole's tuft
    float pr[] = { r - 0.03f, r + 0.07f, r + 0.065f, r + 0.01f, r * 0.72f, r * 0.3f, 0.03f };
    float ph[] = { eave - 0.01f, eave - 0.05f, eave - 0.01f, eave + 0.09f, eave + 0.17f, eave + 0.215f, eave + 0.225f };
    shape_lathe(m, cx, 0, cz, pr, ph, 7, 14, thatch, 0);
    mesh_cylinder(m, cx, cz, 0.03f, eave + 0.2f, eave + 0.28f, 6, color_scale(thatch, 1.15f), color_scale(thatch, 1.2f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 14; i++) {
        float a = 2 * PI_F * (i + 0.3f * rnd(seed, i)) / 14;
        beam(m, v3(cx + cosf(a) * 0.05f, eave + 0.225f, cz + sinf(a) * 0.05f),
            v3(cx + cosf(a) * (r + 0.075f), eave - 0.055f + 0.02f * rnd(seed, i + 30), cz + sinf(a) * (r + 0.075f)) , 0.007f,
            color_scale(thatch, 0.75f));
    }
    mesh_set_detail(m, old);
    field_stones(m, 0.14f, 0.72f, 0.24f, 6, seed + 3);
    field_stones(m, 0.66f, 0.84f, 0.22f, 5, seed + 4);
    field_stones(m, 0.88f, 0.22f, 0.2f, 4, seed + 5);
    old = mesh_set_detail(m, 1);
    beam(m, v3(0.2f, 0.02f, 0.56f), v3(0.36f, 0.02f, 0.68f), 0.025f, WOOD_DARK);
    beam(m, v3(0.22f, 0.045f, 0.55f), v3(0.35f, 0.045f, 0.7f), 0.022f, WOOD);
    mesh_set_detail(m, old);
}

/** Timber hut of the natives: walls of upright planks, a gable roof of long grey boards */
static void plank_hut(mesh *m, float x0, float z0, float x1, float z1, float h, float rise, int along_z, unsigned int seed)
{
    color_t wall = PATTERN_COLOR(PATTERN_WOOD, color_vary(0x6e5850, seed, 0.06f));
    color_t roof = PATTERN_COLOR(PATTERN_WOOD, color_vary(0xa88c80, seed + 1, 0.05f));
    box_faces(m, x0, 0, z0, x1, h, z1, wall, wall, FACES_ALL);
    shape_roof(m, x0, z0, x1, z1, h, rise, along_z ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.045f, roof, wall);
    int old = mesh_set_detail(m, 1);
    // posts at the corners and along the walls, the crossed gable boards
    for (int i = 0; i < 8; i++) {
        float t = (float) (i & 3) / 3;
        mesh_box_c(m, x0 + (x1 - x0) * t, i & 4 ? z1 : z0, 0.014f, 0.014f, 0, h, color_scale(wall, 0.75f), wall);
        mesh_box_c(m, i & 4 ? x1 : x0, z0 + (z1 - z0) * t, 0.014f, 0.014f, 0, h, color_scale(wall, 0.75f), wall);
    }
    float mid = along_z ? (x0 + x1) / 2 : (z0 + z1) / 2, half = (along_z ? x1 - x0 : z1 - z0) / 2 + 0.045f;
    for (int end = 0; end < 2; end++) {
        float e = along_z ? (end ? z1 + 0.05f : z0 - 0.05f) : (end ? x1 + 0.05f : x0 - 0.05f);
        for (int s = -1; s <= 1; s += 2) {
            vec3 a = along_z ? v3(mid + s * half, h - 0.02f, e) : v3(e, h - 0.02f, mid + s * half);
            vec3 b = along_z ? v3(mid - s * 0.03f, h + rise + 0.05f, e) : v3(e, h + rise + 0.05f, mid - s * 0.03f);
            beam(m, a, b, 0.022f, color_scale(roof, 1.12f));
        }
    }
    mesh_set_detail(m, old);
}

/** Low wattle fence from (x0, z0) to (x1, z1) */
static void wattle(mesh *m, float x0, float z0, float x1, float z1, color_t c)
{
    int old = mesh_set_detail(m, 1);
    int n = (int) (sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0)) / 0.09f) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float) i / n;
        beam(m, v3(x0 + (x1 - x0) * t, 0, z0 + (z1 - z0) * t), v3(x0 + (x1 - x0) * t, 0.12f, z0 + (z1 - z0) * t), 0.018f,
            color_scale(c, 0.8f));
    }
    for (int k = 0; k < 3; k++) {
        beam(m, v3(x0, 0.03f + 0.035f * k, z0), v3(x1, 0.03f + 0.035f * k, z1), 0.02f, color_vary(c, (unsigned int) k, 0.1f));
    }
    mesh_set_detail(m, old);
}

/**
 * Native meeting place as the game draws it: three timber huts with roofs of grey boards round a
 * yard of pale trodden sand with a fire in it, a low wattle fence towards the front, on grass.
 */
static void native_meeting(mesh *m, unsigned int seed)
{
    color_t twig = color_vary(0x8a6e60, seed, 0.05f);
    color_t sand = PATTERN_COLOR(PATTERN_SAND, color_vary(0xe0cc98, seed + 1, 0.04f));
    mesh_flat(m, 0, 0, 2, 2, 0.004f, 0x5c7c28);
    disc(m, 1.12f, 0.007f, 1.0f, 0.44f, 14, sand);
    disc(m, 1.42f, 0.0075f, 1.36f, 0.26f, 12, color_scale(sand, 0.94f));
    disc(m, 0.86f, 0.007f, 1.55f, 0.2f, 10, color_scale(sand, 0.85f));
    plank_hut(m, 0.26f, 0.24f, 0.8f, 0.78f, 0.32f, 0.2f, 1, seed + 2);
    plank_hut(m, 0.5f, 1.02f, 0.93f, 1.48f, 0.22f, 0.17f, 1, seed + 3);
    plank_hut(m, 1.08f, 0.16f, 1.62f, 0.78f, 0.24f, 0.17f, 0, seed + 4);
    win(m, 0.8f, 0.5f, 0, 0.16f, 0.22f, FACE_EAST, 0, WOOD_DARK, 0);
    win(m, 0.93f, 1.25f, 0, 0.14f, 0.17f, FACE_EAST, 0, WOOD_DARK, 0);
    win(m, 0.71f, 1.48f, 0, 0.14f, 0.17f, FACE_SOUTH, 0, WOOD_DARK, 0);
    win(m, 1.3f, 0.78f, 0, 0.16f, 0.18f, FACE_SOUTH, 0, WOOD_DARK, 0);
    wattle(m, 0.52f, 1.6f, 1.0f, 1.62f, twig);
    wattle(m, 1.0f, 1.62f, 1.16f, 1.5f, twig);
    wattle(m, 1.72f, 0.7f, 1.7f, 1.1f, twig);
    wattle(m, 1.7f, 1.1f, 1.46f, 1.24f, twig);
    fire_pit(m, 1.22f, 0.98f, 0.075f, seed);
    field_stones(m, 1.68f, 1.5f, 0.3f, 6, seed + 5);
    field_stones(m, 0.9f, 1.7f, 0.2f, 4, seed + 6);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        amphora_lo(m, 1.0f + 0.07f * i, 1.18f + 0.03f * (i & 1), 0, 0.09f, i & 1 ? 0xb06a48 : 0xe8dcc4);
    }
    small_person(m, 1.05f, 0.9f, 0, 0.2f, 0xc83028);
    small_person(m, 1.35f, 1.08f, 0, 0.2f, 0xa08058);
    mesh_set_detail(m, old);
}

/** Native field as the game draws it: dark ploughed earth in furrows, a few pale shoots and stones */
static void native_crops(mesh *m, unsigned int seed)
{
    color_t soil = PATTERN_COLOR(PATTERN_ROCK, color_vary(0x5e4630, seed, 0.05f));
    mesh_flat(m, 0, 0, 1, 1, 0.004f, soil);
    const int rows = 7;
    for (int r = 0; r < rows; r++) {
        float z0 = 0.015f + 0.97f * r / rows, z1 = 0.015f + 0.97f * (r + 0.86f) / rows;
        color_t ridge = color_vary(soil, seed + (unsigned int) r, 0.12f);
        mesh_gable_roof(m, 0.01f, z0, 0.99f, z1, 0.004f, 0.035f, 0, ridge, ridge);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 6; i++) {
            float x = 0.08f + 0.165f * (i + 0.6f * (rnd(seed, r * 12 + i) - 0.5f)), z = (z0 + z1) / 2;
            float pick = rnd(seed, r * 31 + i * 7);
            if (pick < 0.3f) {
                mesh_blob(m, x, 0.036f, z + 0.02f, 0.016f, 0.01f, 0.014f, 0xb09a78);
            } else if (pick > 0.62f) {
                mesh_cone(m, x, z, 0.012f, 0.03f, 0.075f, 4, pick > 0.85f ? 0xa8a050 : 0x6e8a30);
            } else {
                mesh_blob(m, x, 0.034f, z, 0.026f, 0.012f, 0.016f, color_scale(soil, 0.75f));
            }
        }
        mesh_set_detail(m, old);
    }
}

// ---------------------------------------------------------------------------------------------
// Water supply

/**
 * Reservoir as the game draws it: a round drum of rough yellow stone on a broad foot, a square block
 * in the middle of each side where an aqueduct can arrive, a ring of
 * deep arches between buttresses below, a banded upper wall, and a parapet with dark stone knobs
 * round the open water at the top.
 */
static void reservoir(mesh *m, unsigned int seed)
{
    const float cx = 1.5f, cz = 1.5f, r = 1.36f, top = MODEL_RESERVOIR_RIM - 0.08f;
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
    // (rings, not lids: the inside is open down to the floor)
    ledge(m, cx, cz, r + 0.06f, r - 0.02f, 0.6f, 0.66f, light);
    mesh_cylinder(m, cx, cz, r - 0.02f, 0.66f, top - 0.1f, 28, stone, 0);
    int old = mesh_set_detail(m, 1);
    mesh_cylinder(m, cx, cz, r - 0.01f, 0.74f, 0.76f, 28, dark, 0);
    for (int i = 0; i < bays; i++) {
        shape_drum_arch(m, cx, cz, r - 0.015f, 2 * PI_F * (i + 0.5f) / bays, 0.08f, 0.78f, 0.84f, arch);
    }
    mesh_set_detail(m, old);
    ledge(m, cx, cz, r + 0.04f, r - 0.02f, top - 0.1f, top - 0.04f, light);
    // the parapet ring and the water
    float pr[] = { r + 0.02f, r + 0.02f, r - 0.14f, r - 0.14f };
    float ph[] = { 0, 0.12f, 0.12f, 0.02f };
    shape_lathe(m, cx, top - 0.04f, cz, pr, ph, 4, 28, light, 0);
    // the deep well inside, darker towards its floor: what is seen without water (which is a moving part)
    const float floor = 0.13f, deep = top - 0.02f - floor;
    disc(m, cx, floor, cz, r - 0.13f, 28, PATTERN_COLOR(PATTERN_MASONRY, color_scale(stone, 0.3f)));
    const int courses = 4;
    for (int i = 0; i < courses; i++) {
        float wr[] = { r - 0.14f, r - 0.14f };
        float wh[] = { deep / courses + (i == courses - 1 ? 0.03f : 0), 0 }; // downwards: it faces the middle
        shape_lathe(m, cx, floor + deep * i / courses, cz, wr, wh, 2, 28,
            PATTERN_COLOR(PATTERN_MASONRY, color_scale(stone, 0.36f + 0.12f * i)), 0);
    }
    // the blocks of the inlets, from the edge of the land to the inner side of the rim
    for (int i = 0; i < 4; i++) {
        // only their tops reach over the rim; below, they end inside its wall
        const float half = 0.2f, near = 0.003f, far = MODEL_RESERVOIR_INLET, wall = far - 0.026f, base = half + 0.03f;
        const float lip = MODEL_RESERVOIR_RIM - 0.1f;
        const float lo = cx - half, hi = cx + half, blo = cx - base, bhi = cx + base;
        color_t rough = PATTERN_COLOR(PATTERN_MASONRY, color_scale(stone, 1.04f));
        if (i & 1) {
            float x0 = i == 1 ? 3 - wall : near, x1 = i == 1 ? 3 - near : wall;
            mesh_box(m, x0, 0, lo, x1, lip, hi, rough, light);
            mesh_box(m, i == 1 ? 3 - far : near, lip, lo, i == 1 ? 3 - near : far, MODEL_RESERVOIR_RIM, hi, rough, light);
            mesh_box(m, x0, 0, blo, x1, 0.14f, bhi, dark, light);
        } else {
            float z0 = i == 2 ? 3 - wall : near, z1 = i == 2 ? 3 - near : wall;
            mesh_box(m, lo, 0, z0, hi, lip, z1, rough, light);
            mesh_box(m, lo, lip, i == 2 ? 3 - far : near, hi, MODEL_RESERVOIR_RIM, i == 2 ? 3 - near : far, rough, light);
            mesh_box(m, blo, 0, z0, bhi, 0.14f, z1, dark, light);
        }
    }
    // three iron knobs between each two inlets
    for (int i = 0; i < 12; i++) {
        float a = PI_F / 4 + PI_F / 2 * (i / 3) + 0.4f * (i % 3 - 1);
        mesh_blob(m, cx + cosf(a) * (r - 0.06f), top + 0.12f, cz + sinf(a) * (r - 0.06f), 0.06f, 0.05f, 0.06f,
            0x46464e);
    }
}

/**
 * Fountain as the game draws it: a square stone basin full of water, and a bronze figure on a
 * pedestal in the back corner pouring water into it.
 */
/** The four fountains of the game; their water is a moving part */
static void fountain(mesh *m, int kind, unsigned int seed)
{
    color_t stone = color_vary(0xa09078, seed, 0.03f);
    color_t rim = color_scale(stone, 1.15f);
    if (kind == 3) {
        // a great round bowl on a pale foot
        color_t bowl = color_vary(0xa09482, seed, 0.03f);
        mesh_box(m, 0.03f, 0, 0.03f, 0.97f, 0.02f, 0.97f, 0xb0a898, PATTERN_COLOR(PATTERN_PAVING, 0xc8c0b0));
        float fr[] = { 0.33f, 0.33f, 0.3f, 0.26f, 0.28f };
        float fh[] = { 0.02f, 0.05f, 0.07f, 0.14f, 0.2f };
        shape_lathe(m, 0.5f, 0, 0.5f, fr, fh, 5, 24, 0xdcd8cc, 0);
        float pr[] = { 0.26f, 0.4f, 0.46f, 0.47f, 0.45f, 0.41f, 0.375f, 0.36f, 0.35f };
        float ph[] = { 0.17f, 0.21f, 0.27f, 0.32f, 0.37f, 0.39f, 0.375f, 0.33f, 0.24f };
        shape_lathe(m, 0.5f, 0, 0.5f, pr, ph, 9, 28, bowl, 0);
        disc(m, 0.5f, 0.24f, 0.5f, 0.36f, 24, color_scale(bowl, 0.7f));
        float nr[] = { 0.07f, 0.055f, 0.06f, 0.03f };
        float nh[] = { 0.24f, 0.34f, 0.4f, 0.42f };
        shape_lathe(m, 0.5f, 0, 0.5f, nr, nh, 4, 12, 0xd0ccc4, 2);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 12; i++) {
            // blue studs round the foot
            float a = 2 * PI_F * i / 12;
            mesh_blob(m, 0.5f + 0.3f * cosf(a), 0.1f, 0.5f + 0.3f * sinf(a), 0.02f, 0.02f, 0.02f, 0x4a5aa8);
        }
        mesh_set_detail(m, old);
        return;
    }
    if (kind == 0) {
        // a low round basin in a paved square, jets on a stone in the middle
        mesh_box(m, 0.02f, 0, 0.02f, 0.98f, 0.02f, 0.98f, color_scale(stone, 0.85f), PATTERN_COLOR(PATTERN_PAVING, color_vary(0xa49a86, seed + 1, 0.03f)));
        float pr[] = { 0.45f, 0.45f, 0.43f, 0.38f, 0.37f, 0.37f };
        float ph[] = { 0.02f, 0.08f, 0.1f, 0.1f, 0.08f, 0.03f };
        shape_lathe(m, 0.5f, 0, 0.5f, pr, ph, 6, 28, rim, 0);
        disc(m, 0.5f, 0.03f, 0.5f, 0.375f, 24, color_scale(stone, 0.7f));
        float cr[] = { 0.12f, 0.12f, 0.09f, 0.1f, 0.07f };
        float ch[] = { 0.03f, 0.1f, 0.13f, 0.19f, 0.21f };
        shape_lathe(m, 0.5f, 0, 0.5f, cr, ch, 5, 14, 0x9a9690, 0);
        disc(m, 0.5f, 0.21f, 0.5f, 0.072f, 12, 0xe0c0bc);
        return;
    }
    if (kind == 1) {
        // a square basin of brick-like stones with a pale rim, a lion's head at the back
        const float x0 = 0.13f, x1 = 0.87f, z0 = 0.17f, z1 = 0.85f, h = 0.27f, t = 0.075f;
        color_t wall = PATTERN_COLOR(PATTERN_MASONRY, color_vary(0x98906a, seed, 0.03f)), top = color_vary(0xc8b09a, seed + 1, 0.03f);
        mesh_box(m, 0.03f, 0, 0.03f, 0.97f, 0.02f, 0.97f, color_scale(stone, 0.8f), stone);
        for (int i = 0; i < 4; i++) {
            float ax = i == 3 ? x1 - t : x0, bx = i == 2 ? x0 + t : x1, az = i == 1 ? z1 - t : z0, bz = i == 0 ? z0 + t : z1;
            mesh_box(m, ax, 0.02f, az, bx, h, bz, wall, wall);
            mesh_box(m, ax - 0.012f, h, az - 0.012f, bx + 0.012f, h + 0.035f, bz + 0.012f, color_scale(top, 0.9f), top);
        }
        mesh_flat(m, x0 + t, z0 + t, x1 - t, z1 - t, 0.12f, color_scale(stone, 0.6f));
        // the lion on its block: mane, face, muzzle, ears
        color_t cream = color_vary(0xe8c890, seed + 2, 0.03f), mane = color_scale(cream, 0.82f);
        const float lx = 0.5f, lz = z0 + 0.04f, ly = h + 0.035f;
        mesh_box_c(m, lx, lz - 0.01f, 0.1f, 0.05f, ly, ly + 0.06f, mane, cream);
        person_ball(m, v3(lx, ly + 0.15f, lz - 0.005f), 0.1f, 0.115f, 0.06f, 12, 8, mane, mane);
        person_ball(m, v3(lx, ly + 0.155f, lz + 0.035f), 0.066f, 0.078f, 0.05f, 10, 7, cream, cream);
        person_ball(m, v3(lx, ly + 0.125f, lz + 0.08f), 0.036f, 0.032f, 0.035f, 9, 6, color_scale(cream, 1.08f), cream);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 12; k++) {
            float a = 2 * PI_F * k / 12;
            person_ball(m, v3(lx + 0.085f * cosf(a), ly + 0.15f + 0.1f * sinf(a), lz + 0.02f), 0.028f, 0.032f, 0.025f, 6, 4, mane, color_scale(mane, 0.85f));
        }
        for (int k = -1; k <= 1; k += 2) {
            person_ball(m, v3(lx + k * 0.028f, ly + 0.175f, lz + 0.078f), 0.011f, 0.011f, 0.008f, 6, 4, 0x3a2a1c, 0x3a2a1c);
            person_ball(m, v3(lx + k * 0.06f, ly + 0.23f, lz + 0.03f), 0.02f, 0.024f, 0.014f, 6, 4, cream, mane);
        }
        person_ball(m, v3(lx, ly + 0.1f, lz + 0.1f), 0.018f, 0.014f, 0.016f, 6, 4, 0x4a2a20, 0x4a2a20);
        mesh_set_detail(m, old);
        return;
    }
    // a half-round basin of pale blocks, a smaller one above it at the back with a pillar and a spout
    color_t cream = color_vary(0xe0b880, seed, 0.03f), edge = color_vary(0xf0d0a0, seed + 1, 0.02f);
    mesh_box(m, 0.03f, 0, 0.03f, 0.97f, 0.02f, 0.97f, color_scale(stone, 0.8f), stone);
    const int n = 14;
    for (int part = 0; part < 2; part++) {
        // each a wall that follows a horseshoe: straight at the back, round at the front
        const float cx = 0.5f, back = 0.12f, cz = part ? 0.2f : 0.46f, r = part ? 0.2f : 0.42f, w = part ? 0.045f : 0.08f;
        const float y0 = part ? 0.2f : 0.02f, y1 = part ? 0.42f : 0.27f;
        vec3 po = v3(cx + r, 0, back), pi = v3(cx + r - w, 0, back + w);
        for (int i = 0; i <= n + 2; i++) {
            float a = PI_F * (i - 1) / n;
            int last = i == n + 2;
            vec3 o = last ? v3(cx - r, 0, back) : v3(cx + r * cosf(a), 0, cz + r * sinf(a));
            vec3 q = last ? v3(cx - r + w, 0, back + w) : v3(cx + (r - w) * cosf(a), 0, cz + (r - w) * sinf(a));
            if (i == 0) {
                continue;
            }
            if (i == 1) {
                o = v3(cx + r, 0, cz);
                q = v3(cx + r - w, 0, cz);
            }
            color_t c = (i & 1) ? cream : color_scale(cream, 0.9f);
            vec3 in = v3(cx, 0.2f, cz);
            mesh_quad_out(m, v3(po.x, y0, po.z), v3(o.x, y0, o.z), v3(o.x, y1, o.z), v3(po.x, y1, po.z), in, c);
            mesh_quad_out(m, v3(pi.x, y0, pi.z), v3(q.x, y0, q.z), v3(q.x, y1, q.z), v3(pi.x, y1, pi.z),
                v3(2 * po.x - in.x, 0.2f, 2 * po.z - in.z), color_scale(cream, 0.8f));
            mesh_quad_out(m, v3(po.x, y1, po.z), v3(o.x, y1, o.z), v3(q.x, y1, q.z), v3(pi.x, y1, pi.z), v3(po.x, 0, po.z), edge);
            po = o;
            pi = q;
        }
        mesh_box(m, cx - r, y0, back, cx + r, y1, back + w, cream, edge);
        if (part) {
            mesh_box(m, cx - r + 0.02f, 0.02f, back + 0.02f, cx + r - 0.02f, y0 + 0.03f, cz + 0.13f, color_scale(cream, 0.85f), cream);
        }
        mesh_flat(m, cx - r + w, back + w, cx + r - w, cz + (r - w) * 0.7f, part ? 0.3f : 0.1f, color_scale(cream, 0.6f));
    }
    // the pillar with its cap
    mesh_box_c(m, 0.5f, 0.15f, 0.07f, 0.05f, 0.42f, 0.66f, cream, edge);
    mesh_box_c(m, 0.5f, 0.15f, 0.085f, 0.065f, 0.66f, 0.69f, edge, edge);
    mesh_cone(m, 0.5f, 0.15f, 0.06f, 0.69f, 0.75f, 4, cream);
    beam(m, v3(0.5f, 0.58f, 0.18f), v3(0.5f, 0.575f, 0.25f), 0.03f, 0x9a6a3a);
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
        case BUILDING_BATHHOUSE:
            if (models_fancy_bathhouse(b)) {
                fancy_bathhouse(out, seed);
            } else {
                bathhouse(out, seed);
            }
            return MODEL_FIXED;
        case BUILDING_BARBER: barber(out, seed); return MODEL_FIXED;
        case BUILDING_SCHOOL: school(out, seed); return MODEL_FIXED;
        case BUILDING_ACADEMY: academy(out, seed); return MODEL_FIXED;
        case BUILDING_LIBRARY: library(out, seed); return MODEL_FIXED;
        case BUILDING_PREFECTURE: prefecture(out, seed); return MODEL_FIXED;
        case BUILDING_ENGINEERS_POST: engineers_post(out, seed); return MODEL_FIXED;
        case BUILDING_MISSION_POST: mission_post(out, seed); return MODEL_FIXED;
        case BUILDING_NATIVE_HUT: native_hut(out, seed); return MODEL_FIXED;
        case BUILDING_NATIVE_MEETING: native_meeting(out, seed); return MODEL_FIXED;
        case BUILDING_NATIVE_CROPS: native_crops(out, seed); return MODEL_FIXED;
        case BUILDING_RESERVOIR: reservoir(out, seed); return MODEL_FIXED;
        case BUILDING_FOUNTAIN: fountain(out, models_fountain_kind(b), seed); return MODEL_FIXED;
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

// ---------------------------------------------------------------------------------------------
// Moving parts

/** A drop of water: eight triangles, there are many of them */
static void drop(mesh *m, float x, float y, float z, float rx, float ry, float rz, color_t c)
{
    const vec3 top = v3(x, y + ry, z), low = v3(x, y - ry, z), mid = v3(x, y, z);
    const vec3 q[4] = { v3(x + rx, y, z), v3(x, y, z + rz), v3(x - rx, y, z), v3(x, y, z - rz) };
    for (int i = 0; i < 4; i++) {
        mesh_tri_out(m, q[i], q[(i + 1) & 3], top, mid, c);
        mesh_tri_out(m, q[i], q[(i + 1) & 3], low, mid, c);
    }
}

/** Drops that fly up from a to height rise above it and fall to b, spread over the way */
static void water_arc(mesh *m, vec3 a, vec3 b, float rise, int drops, float width, float t, unsigned int seed, color_t c)
{
    // a thread of water with drops leaving it
    vec3 p[9];
    float r[9];
    for (int i = 0; i < 9; i++) {
        float f = i / 8.0f;
        p[i] = v3_add(a, v3_scale(v3_sub(b, a), f));
        p[i].y += 4 * rise * f * (1 - f);
        r[i] = width * (0.5f + 0.28f * sinf(2 * PI_F * (f * 3.5f - t) + (float) seed)) * (1 - 0.3f * f);
    }
    person_tube(m, p, r, 9, 6, c);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < drops * 3; i++) {
        float f = rnd(seed, i) + t;
        f -= floorf(f);
        float side = width * 3.2f * (rnd(seed + 1, i) - 0.5f) * (0.4f + f), side2 = width * 3.2f * (rnd(seed + 2, i) - 0.5f) * (0.4f + f);
        vec3 q = v3_add(a, v3_scale(v3_sub(b, a), f));
        float s = width * (0.35f + 0.4f * rnd(seed + 3, i));
        drop(m, q.x + side, q.y + 4 * rise * f * (1 - f) + width * 0.8f, q.z + side2, s, s * 1.4f, s, i & 1 ? 0xf0f8ff : 0xb8dcf8);
    }
    mesh_set_detail(m, old);
}

/** White foam where water falls */
static void splash(mesh *m, float x, float y, float z, float r, float t, unsigned int seed)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float f = rnd(seed, i) + t, a = 2 * PI_F * rnd(seed + 5, i);
        f -= floorf(f);
        float s = r * 0.24f * (1 - 0.6f * f), up = r * 0.9f * f * (1 - f) * 2;
        drop(m, x + r * f * cosf(a), y + up, z + r * f * sinf(a), s, s * 0.7f, s, i % 3 ? 0xf4faff : 0xa8d0f4);
    }
    mesh_set_detail(m, old);
}

static void fountain_moving(mesh *m, int kind, float t)
{
    const color_t deep = 0x4468c8, light = 0x6c98e6, jet = 0x6ab0ec;
    if (kind == 3) {
        models_pool(m, 0.5f, 0.335f, 0.5f, 0.362f, 6, 20, t, deep, light);
        // a tall white plume, wider below
        for (int i = 0; i < 7; i++) {
            float a = 2 * PI_F * i / 7 + 0.2f, rise = 0.36f + 0.09f * rnd(3u, i) + 0.02f * sinf(2 * PI_F * (t + i * 0.3f)), d = 0.15f + 0.05f * (i & 1);
            water_arc(m, v3(0.5f + 0.02f * cosf(a), 0.41f, 0.5f + 0.02f * sinf(a)), v3(0.5f + d * cosf(a), 0.34f, 0.5f + d * sinf(a)),
                rise, 6, 0.013f, t + rnd(8u, i), 20u + (unsigned int) i * 7u, i & 1 ? 0xdce8f8 : 0xf4f8ff);
            splash(m, 0.5f + d * cosf(a), 0.34f, 0.5f + d * sinf(a), 0.05f, t + rnd(9u, i), 90u + (unsigned int) i);
        }
        const vec3 core[4] = { v3(0.5f, 0.41f, 0.5f), v3(0.5f, 0.62f, 0.5f), v3(0.5f, 0.8f, 0.5f), v3(0.5f, 0.92f + 0.03f * sinf(2 * PI_F * t), 0.5f) };
        const float cr[4] = { 0.022f, 0.036f, 0.034f, 0.008f };
        person_tube(m, core, cr, 4, 7, 0xf4f8ff);
        for (int i = 0; i < 16; i++) {
            float f = rnd(33u, i) + t, a = 2 * PI_F * rnd(34u, i);
            f -= floorf(f);
            float r = 0.03f + 0.06f * f;
            drop(m, 0.5f + r * cosf(a), 0.92f - 0.45f * f * f, 0.5f + r * sinf(a), 0.013f, 0.02f, 0.013f, i & 1 ? 0xffffff : 0xc8dcf4);
        }
    } else if (kind == 0) {
        models_pool(m, 0.5f, 0.075f, 0.5f, 0.372f, 6, 20, t, deep, light);
        for (int i = 0; i < 5; i++) {
            float a = 2 * PI_F * i / 5 + 0.5f, rise = 0.2f + 0.05f * sinf(2 * PI_F * (t + i * 0.37f)) + (i == 0 ? 0.08f : 0);
            vec3 to = v3(0.5f + 0.25f * cosf(a), 0.08f, 0.5f + 0.25f * sinf(a));
            water_arc(m, v3(0.5f + 0.04f * cosf(a), 0.21f, 0.5f + 0.04f * sinf(a)), to, rise, 6, 0.016f, t + 0.2f * i, 40u + (unsigned int) i * 5u, jet);
            splash(m, to.x, 0.08f, to.z, 0.06f, t + 0.13f * i, 60u + (unsigned int) i);
        }
        const vec3 core[3] = { v3(0.5f, 0.21f, 0.5f), v3(0.5f, 0.4f, 0.5f), v3(0.5f, 0.5f + 0.04f * sinf(2 * PI_F * t), 0.5f) };
        const float cr[3] = { 0.02f, 0.035f, 0.012f };
        person_tube(m, core, cr, 3, 7, 0x9accf8);
    } else if (kind == 1) {
        // the basin is full to under its rim
        const float x0 = 0.205f, x1 = 0.795f, z0 = 0.245f, z1 = 0.775f;
        for (int i = 0; i < 8; i++) {
            for (int k = 0; k < 7; k++) {
                float ax = x0 + (x1 - x0) * i / 8, az = z0 + (z1 - z0) * k / 7, d = sqrtf((i - 3.5f) * (i - 3.5f) + (k - 3) * (k - 3));
                float w = sinf(2 * PI_F * (d * 0.35f - t)) + 0.6f * sinf(2 * PI_F * t + i * 1.9f + k * 2.3f);
                mesh_flat(m, ax, az, ax + (x1 - x0) / 8, az + (z1 - z0) / 7, 0.245f, w > 0.95f ? light : (w > 0 ? 0x5078d4 : deep));
            }
        }
        water_arc(m, v3(0.5f, 0.405f, 0.32f), v3(0.5f, 0.25f, 0.53f), 0.03f, 10, 0.022f, t, 71u, jet);
        splash(m, 0.5f, 0.25f, 0.54f, 0.13f, t, 72u);
        splash(m, 0.5f, 0.25f, 0.54f, 0.09f, t + 0.5f, 73u);
    } else {
        const float cx = 0.5f;
        for (int part = 0; part < 2; part++) {
            // the horseshoe of water, in strips from the back to the round front
            const float cz = part ? 0.2f : 0.46f, r = part ? 0.158f : 0.345f, y = part ? 0.395f : 0.235f, back = part ? 0.16f : 0.19f;
            const int strips = part ? 6 : 12;
            for (int i = 0; i < strips; i++) {
                float a0 = -r + 2 * r * i / strips, a1 = -r + 2 * r * (i + 1) / strips;
                float e0 = cz + sqrtf(fmaxf(0, r * r - a0 * a0)), e1 = cz + sqrtf(fmaxf(0, r * r - a1 * a1));
                for (int k = 0; k < 5; k++) {
                    float f0 = k / 5.0f, f1 = (k + 1) / 5.0f, w = sinf(2 * PI_F * (k * 0.3f - t) + i * 0.7f) + 0.6f * sinf(2 * PI_F * t + i * 2.1f);
                    mesh_quad_out(m, v3(cx + a0, y, back + (e0 - back) * f0), v3(cx + a1, y, back + (e1 - back) * f0), v3(cx + a1, y, back + (e1 - back) * f1),
                        v3(cx + a0, y, back + (e0 - back) * f1), v3(cx, 0, cz), w > 0.95f ? light : (w > 0 ? 0x5078d4 : deep));
                }
            }
        }
        water_arc(m, v3(cx, 0.57f, 0.25f), v3(cx, 0.4f, 0.32f), 0.01f, 5, 0.015f, t, 81u, jet);
        // over the edge of the upper basin into the lower one
        const vec3 fall[4] = { v3(cx, 0.425f, 0.36f), v3(cx, 0.42f, 0.42f), v3(cx, 0.35f, 0.455f), v3(cx, 0.235f, 0.47f) };
        for (int k = -1; k <= 1; k++) {
            vec3 q[4];
            float qr[4];
            for (int i = 0; i < 4; i++) {
                q[i] = v3(fall[i].x + 0.035f * k, fall[i].y, fall[i].z - 0.008f * k * k);
                qr[i] = 0.02f + 0.005f * sinf(2 * PI_F * (i * 0.4f - t) + k);
            }
            person_tube(m, q, qr, 4, 6, k ? jet : 0x9accf8);
        }
        splash(m, cx, 0.24f, 0.5f, 0.12f, t, 82u);
        splash(m, cx, 0.24f, 0.5f, 0.09f, t + 0.45f, 83u);
    }
}

/** Water of a pool from (x0, z0) to (x1, z1): small waves that go round, over one moment of the movement */
static void bath_water(mesh *m, float x0, float z0, float x1, float z1, float y, float t)
{
    const int n = 14;
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < n; k++) {
            float x = x0 + (x1 - x0) * i / n, z = z0 + (z1 - z0) * k / n;
            float d = sqrtf((x - 0.98f) * (x - 0.98f) + (z - 1.0f) * (z - 1.0f));
            float w = sinf(2 * PI_F * (d * 4.0f - t)) + 0.8f * sinf(2 * PI_F * t + i * 2.3f + k * 1.7f);
            // deeper towards the middle
            int edge = i < 2 || k < 2 || i > n - 3 || k > n - 3;
            color_t c = w > 1.1f ? 0x7cc6fc : (w > 0 ? 0x62b2f6 : 0x5aa8f0);
            mesh_flat(m, x, z, x + (x1 - x0) / n, z + (z1 - z0) / n, y, edge ? color_scale(c, 0.9f) : c);
        }
    }
}

/** The water of a bath house; in the fancy one jets from the lions' mouths too */
static void bathhouse_moving(mesh *m, int fancy, float t)
{
    const float in = 0.115f;
    if (!fancy) {
        bath_water(m, BATH_X0 + in - 0.05f, BATH_Z0 + in - 0.05f, BATH_X1 - in + 0.05f, BATH_Z1 - in + 0.05f, BATH_WATER, t);
        return;
    }
    const float y = -0.03f;
    bath_water(m, FANCY_X0 + in - 0.05f, FANCY_Z0 + in - 0.05f, FANCY_X1 - in + 0.05f, FANCY_Z1 - in + 0.05f, y, t);
    for (int i = 0; i < 5; i++) {
        float a = PI_F * (0.1f + 0.2f * i), dx = cosf(a), dz = sinf(a);
        float ax = FANCY_CX + dx * 0.51f, az = FANCY_CZ + dz * 0.51f, bx = FANCY_CX + dx * 0.62f, bz = FANCY_CZ + dz * 0.62f;
        water_arc(m, v3(ax, 0.195f, az), v3(bx, y, bz), 0.02f, 5, 0.011f, t, 91u + (unsigned int) i, 0xd8efff);
        splash(m, bx, y, bz, 0.06f, t + 0.2f * i, 97u + (unsigned int) i);
    }
}

void models_services_moving(mesh *out, const building *b, int state, float t)
{
    const int working = state & MODEL_WORKING;
    switch (b->type) {
        case BUILDING_PREFECTURE:
            // the red banner of the vigiles
            models_cloth(out, v3(0.25f, 0.84f, 0.412f), v3(0.51f, 0.84f, 0.412f), v3(0, -0.28f, 0), v3(0.1f, 0, 1),
                working ? 0.045f : 0.012f, t, 0xe81c14, 0xc01410);
            break;
        case BUILDING_ENGINEERS_POST:
            models_cloth(out, v3(0.3f, 1.06f, 0.3f), v3(0.3f, 0.86f, 0.3f), working ? v3(0.32f, -0.01f, 0.04f) : v3(0.1f, -0.16f, 0.02f),
                v3(-0.1f, 0, 1), working ? 0.045f : 0.03f, t, 0x2a48d8, 0x2038b0);
            break;
        case BUILDING_RESERVOIR:
            if (working) {
                models_pool(out, 1.5f, MODEL_RESERVOIR_WATER, 1.5f, 1.235f, 11, 36, t, 0x3c5ab0, 0x5878cc);
            }
            break;
        case BUILDING_FOUNTAIN:
            if (working) {
                fountain_moving(out, (state >> 1) & 3, t);
            }
            break;
        case BUILDING_BATHHOUSE:
            if (working) {
                bathhouse_moving(out, (state >> 1) & 1, t);
            }
            break;
        default:
            break;
    }
}
