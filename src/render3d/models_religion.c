// Temples, oracle, statues, triumphal arch, forum, senate and governor's houses

#include "models_internal.h"

#define PI_F 3.14159265f

enum { GOD_CERES, GOD_NEPTUNE, GOD_MERCURY, GOD_MARS, GOD_VENUS };
enum { COL_TUSCAN, COL_DORIC, COL_IONIC, COL_CORINTHIAN };
enum { POSE_ORATOR, POSE_SPEAR, POSE_TRIDENT, POSE_CADUCEUS, POSE_TORCH, POSE_VENUS, POSE_VICTORY, POSE_PLAIN };

#define FIRE 0xe0782a
#define FLAME 0xf2c04a
#define BRONZE_DOOR 0x6e5233
#define PURPLE 0x6a2a8a
#define ROSE 0xd8607a

static const float FACE_X[4] = { 0, 1, 0, -1 };
static const float FACE_Z[4] = { -1, 0, 1, 0 };

// ---------------------------------------------------------------------------------------------
// Small geometric helpers

/** Square prism of half-width w from a to b (arms, spears, poles, legs) */
static void beam(mesh *m, vec3 a, vec3 b, float w, color_t c)
{
    vec3 d = v3_sub(b, a);
    float len = v3_length(d);
    if (len < 1e-5f) {
        return;
    }
    d = v3_scale(d, 1.0f / len);
    vec3 up = fabsf(d.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0);
    vec3 u = v3_scale(v3_normalize(v3_cross(d, up)), w);
    vec3 v = v3_scale(v3_normalize(v3_cross(d, u)), w);
    vec3 mid = v3_scale(v3_add(a, b), 0.5f);
    vec3 pa[4], pb[4];
    for (int i = 0; i < 4; i++) {
        float su = (i == 0 || i == 3) ? 1.0f : -1.0f;
        float sv = i < 2 ? 1.0f : -1.0f;
        vec3 o = v3_add(v3_scale(u, su), v3_scale(v, sv));
        pa[i] = v3_add(a, o);
        pb[i] = v3_add(b, o);
    }
    for (int i = 0; i < 4; i++) {
        mesh_quad_out(m, pa[i], pa[(i + 1) & 3], pb[(i + 1) & 3], pb[i], mid, c);
    }
    mesh_quad_out(m, pa[0], pa[1], pa[2], pa[3], mid, c);
    mesh_quad_out(m, pb[0], pb[1], pb[2], pb[3], mid, c);
}

/** Point on a wall that faces `face`: s along the wall, d out of it */
static vec3 wall_pt(float x, float z, int face, float s, float y, float d)
{
    float nx = FACE_X[face & 3], nz = FACE_Z[face & 3];
    return v3(x - nz * s + nx * d, y, z + nx * s + nz * d);
}

static void wall_box(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, float d0, float d1,
    color_t side, color_t top)
{
    vec3 a = wall_pt(x, z, face, s0, y0, d0);
    vec3 b = wall_pt(x, z, face, s1, y0, d1);
    mesh_box(m, fminf(a.x, b.x), y0, fminf(a.z, b.z), fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z), side, top);
}

static void wall_quad(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, float d, color_t c)
{
    vec3 inside = wall_pt(x, z, face, (s0 + s1) / 2, (y0 + y1) / 2, d - 1);
    mesh_quad_out(m, wall_pt(x, z, face, s0, y0, d), wall_pt(x, z, face, s1, y0, d),
        wall_pt(x, z, face, s1, y1, d), wall_pt(x, z, face, s0, y1, d), inside, c);
}

/** Cheap window: dark opening with sill and lintel (or arch) */
static void window(mesh *m, float x, float z, float y, float w, float h, int face, int arched, color_t frame)
{
    float hw = w / 2;
    float top = arched ? y + h - hw : y + h;
    wall_quad(m, x, z, face, -hw, hw, y, top, 0.004f, WINDOW);
    if (arched) {
        vec3 inside = wall_pt(x, z, face, 0, top, -1);
        vec3 c = wall_pt(x, z, face, 0, top, 0.004f);
        for (int i = 0; i < 4; i++) {
            float a0 = (float) (M_PI * i / 4), a1 = (float) (M_PI * (i + 1) / 4);
            mesh_tri_out(m, c, wall_pt(x, z, face, hw * cosf(a0), top + hw * sinf(a0), 0.004f),
                wall_pt(x, z, face, hw * cosf(a1), top + hw * sinf(a1), 0.004f), inside, WINDOW);
        }
    }
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(frame, 0.88f);
    wall_box(m, x, z, face, -hw - 0.012f, hw + 0.012f, y - 0.014f, y, 0, 0.018f, shade, frame);
    if (arched) {
        wall_box(m, x, z, face, -0.01f, 0.01f, y + h - 0.006f, y + h + 0.012f, 0, 0.012f, shade, frame);
    } else {
        wall_box(m, x, z, face, -hw - 0.01f, hw + 0.01f, y + h, y + h + 0.014f, 0, 0.012f, shade, frame);
    }
    mesh_set_detail(m, old);
}

/** Windows along the walls of a box (faces: FACES_* bits) */
static void box_windows(mesh *m, float x0, float z0, float x1, float z1, float y, float w, float h, float spacing,
    int faces, int arched, color_t frame)
{
    for (int face = 0; face < 4; face++) {
        if (!(faces & (1 << face))) {
            continue;
        }
        int along_x = face == FACE_NORTH || face == FACE_SOUTH;
        float len = along_x ? x1 - x0 : z1 - z0;
        int count = (int) (len / spacing);
        for (int i = 0; i < count; i++) {
            float t = (i + 0.5f) / count;
            float x = along_x ? x0 + len * t : (face == FACE_EAST ? x1 : x0);
            float z = along_x ? (face == FACE_SOUTH ? z1 : z0) : z0 + len * t;
            window(m, x, z, y, w, h, face, arched, frame);
        }
    }
}

static void door(mesh *m, float x, float z, float y, float w, float h, int face, color_t frame, color_t leaf)
{
    wall_quad(m, x, z, face, -w / 2, w / 2, y, y + h, 0.004f, leaf);
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(frame, 0.88f);
    wall_box(m, x, z, face, -w / 2 - 0.018f, -w / 2, y, y + h, 0, 0.016f, shade, frame);
    wall_box(m, x, z, face, w / 2, w / 2 + 0.018f, y, y + h, 0, 0.016f, shade, frame);
    wall_box(m, x, z, face, -w / 2 - 0.026f, w / 2 + 0.026f, y + h, y + h + 0.022f, 0, 0.022f, shade, frame);
    // the two leaves
    wall_box(m, x, z, face, -0.004f, 0.004f, y, y + h, 0.004f, 0.008f, color_scale(leaf, 0.7f), leaf);
    mesh_set_detail(m, old);
}

/** Vertical strips on the walls of a box (pilasters), detail */
static void pilasters(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, float spacing, int faces,
    color_t c)
{
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(c, 0.9f);
    for (int face = 0; face < 4; face++) {
        if (!(faces & (1 << face))) {
            continue;
        }
        int along_x = face == FACE_NORTH || face == FACE_SOUTH;
        float len = along_x ? x1 - x0 : z1 - z0;
        int count = (int) (len / spacing);
        if (count < 1) {
            count = 1;
        }
        for (int i = 0; i <= count; i++) {
            float t = (float) i / count;
            float x = along_x ? x0 + len * t : (face == FACE_EAST ? x1 : x0);
            float z = along_x ? (face == FACE_SOUTH ? z1 : z0) : z0 + len * t;
            wall_box(m, x, z, face, -0.018f, 0.018f, y0, y1, 0, 0.014f, shade, c);
            wall_box(m, x, z, face, -0.026f, 0.026f, y1 - 0.025f, y1, 0, 0.02f, shade, c);
        }
    }
    mesh_set_detail(m, old);
}

/** Classical column, cheaper than shape_column so whole colonnades fit the budget */
static void column(mesh *m, float x, float z, float y0, float y1, float r, int style, color_t c)
{
    float h = y1 - y0;
    int seg = r > 0.028f ? 8 : 6;
    color_t shade = color_scale(c, 0.9f);
    if (style == COL_TUSCAN) {
        float pr[] = { r * 1.22f, r, r * 0.86f, r * 1.12f };
        float ph[] = { 0, h * 0.05f, h * 0.88f, h * 0.93f };
        shape_lathe(m, x, y0, z, pr, ph, 4, seg, c, 0);
        mesh_box_c(m, x, z, r * 1.2f, r * 1.2f, y0 + h * 0.93f, y1, shade, c);
        return;
    }
    float b = h * 0.035f;
    mesh_box_c(m, x, z, r * 1.32f, r * 1.32f, y0, y0 + b, shade, c);
    int old;
    switch (style) {
        case COL_DORIC: {
            float pr[] = { r * 1.1f, r, r * 0.84f, r * 1.14f };
            float ph[] = { b, b + h * 0.02f, h * 0.87f, h * 0.93f };
            shape_lathe(m, x, y0, z, pr, ph, 4, seg, c, 0);
            mesh_box_c(m, x, z, r * 1.24f, r * 1.24f, y0 + h * 0.93f, y1, shade, c);
            break;
        }
        case COL_IONIC: {
            float pr[] = { r * 1.24f, r * 1.2f, r, r * 0.85f, r * 0.98f };
            float ph[] = { b, b + h * 0.02f, b + h * 0.045f, h * 0.87f, h * 0.9f };
            shape_lathe(m, x, y0, z, pr, ph, 5, seg, c, 0);
            mesh_box_c(m, x, z, r * 1.22f, r * 0.9f, y0 + h * 0.9f, y0 + h * 0.955f, shade, c);
            mesh_box_c(m, x, z, r * 1.16f, r * 1.16f, y0 + h * 0.955f, y1, shade, c);
            old = mesh_set_detail(m, 1);
            for (int side = -1; side <= 1; side += 2) {
                beam(m, v3(x + side * r * 1.18f, y0 + h * 0.915f, z - r * 0.92f),
                    v3(x + side * r * 1.18f, y0 + h * 0.915f, z + r * 0.92f), r * 0.3f, shade);
            }
            mesh_set_detail(m, old);
            break;
        }
        default: {
            float pr[] = { r * 1.24f, r * 1.2f, r, r * 0.85f, r * 0.93f, r * 1.04f, r * 1.3f };
            float ph[] = { b, b + h * 0.02f, b + h * 0.045f, h * 0.8f, h * 0.86f, h * 0.91f, h * 0.955f };
            shape_lathe(m, x, y0, z, pr, ph, 7, seg, c, 0);
            mesh_box_c(m, x, z, r * 1.34f, r * 1.34f, y0 + h * 0.955f, y1, shade, c);
            old = mesh_set_detail(m, 1);
            float lr[] = { r * 0.88f, r * 1.1f, r * 0.99f };
            float lh[] = { h * 0.8f, h * 0.85f, h * 0.87f };
            shape_lathe(m, x, y0, z, lr, lh, 3, seg, shade, 0);
            float ur[] = { r * 0.98f, r * 1.2f, r * 1.08f };
            float uh[] = { h * 0.86f, h * 0.905f, h * 0.925f };
            shape_lathe(m, x, y0, z, ur, uh, 3, seg, shade, 0);
            mesh_set_detail(m, old);
            break;
        }
    }
}

static void colonnade(mesh *m, float x0, float z0, float x1, float z1, int count, float y0, float y1, float r,
    int style, color_t c)
{
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0.5f;
        column(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, y0, y1, r, style, c);
    }
}

/** Base moulding, die and cap; returns the top */
static float pedestal(mesh *m, float cx, float cz, float y, float hw, float hd, float h, color_t c)
{
    color_t shade = color_scale(c, 0.88f);
    float mo = fminf(hw, hd) * 0.2f + 0.005f;
    mesh_box_c(m, cx, cz, hw + mo, hd + mo, y, y + h * 0.16f, shade, shade);
    mesh_box_c(m, cx, cz, hw, hd, y + h * 0.16f, y + h * 0.84f, c, c);
    mesh_box_c(m, cx, cz, hw + mo, hd + mo, y + h * 0.84f, y + h, shade, c);
    return y + h;
}

/** Podium: base moulding, die and crowning cornice */
static void podium(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c)
{
    color_t shade = color_scale(c, 0.86f);
    mesh_box(m, x0 - 0.022f, 0, z0 - 0.022f, x1 + 0.022f, h * 0.2f, z1 + 0.022f, shade, shade);
    mesh_box(m, x0, h * 0.2f, z0, x1, h - 0.03f, z1, c, c);
    mesh_box(m, x0 - 0.018f, h - 0.03f, z0 - 0.018f, x1 + 0.018f, h, z1 + 0.018f, shade, color_scale(c, 1.04f));
}

/** Stairs climbing towards -z from z1 to z0, with cheek walls ending in pedestals; returns the pedestal tops */
static float front_stairs(mesh *m, float x0, float x1, float z0, float z1, float h, int steps, float cheek, color_t c)
{
    shape_stairs(m, x0, z0, x1, z1, 0, h - 0.004f, FACE_SOUTH, steps, c);
    color_t shade = color_scale(c, 0.88f);
    mesh_box(m, x0 - cheek, 0, z0, x0, h, z1 - cheek * 1.4f, shade, c);
    mesh_box(m, x1, 0, z0, x1 + cheek, h, z1 - cheek * 1.4f, shade, c);
    float top = h + 0.04f;
    pedestal(m, x0 - cheek / 2, z1 - cheek * 1.4f, 0, cheek * 0.62f, cheek * 0.62f, top, c);
    pedestal(m, x1 + cheek / 2, z1 - cheek * 1.4f, 0, cheek * 0.62f, cheek * 0.62f, top, c);
    return top;
}

static void cypress(mesh *m, float x, float z, float height, unsigned int seed)
{
    float h = height * (0.9f + rnd(seed, 3) * 0.2f);
    shape_cypress(m, x, z, 0, h, h * 0.14f, color_vary(LEAF_DARK, seed, 0.08f));
}

static void flowers(mesh *m, float x, float z, float y, float r, color_t c, unsigned int seed, int count)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float a = rnd(seed, i) * 6.2832f, d = r * (0.3f + 0.7f * rnd(seed, i + 9));
        float fx = x + cosf(a) * d, fz = z + sinf(a) * d;
        mesh_box_c(m, fx, fz, 0.012f, 0.012f, y, y + 0.012f + rnd(seed, i + 17) * 0.01f,
            color_scale(c, 0.85f), color_vary(c, seed + (unsigned int) i, 0.1f));
    }
    mesh_set_detail(m, old);
}

static void bush(mesh *m, float x, float z, float r, color_t flower, unsigned int seed)
{
    shape_bush(m, x, z, 0, r, color_vary(LEAF, seed, 0.1f), seed);
    if (flower) {
        flowers(m, x, z, r * 1.05f, r * 0.8f, flower, seed, 5);
    }
}

// ---------------------------------------------------------------------------------------------
// Statues

/** Robed statue of height h, facing `face`, holding the attributes of `pose` */
static void statue_fig(mesh *m, float x, float z, float y, float h, color_t c, int pose, int face, color_t accent)
{
    float fx = FACE_X[face & 3], fz = FACE_Z[face & 3];
    float sx = -fz, sz = fx;
#define FP(fw, up, sd) v3(x + fx * (fw) * h + sx * (sd) * h, y + (up) * h, z + fz * (fw) * h + sz * (sd) * h)
    float w = pose == POSE_VENUS ? 0.86f : 1.0f;
    float rr[] = { h * 0.15f * w, h * 0.135f * w, h * 0.1f * w, h * 0.092f * w, h * 0.11f * w };
    float hh[] = { 0, h * 0.05f, h * 0.3f, h * 0.47f, h * 0.6f };
    shape_lathe(m, x, y, z, rr, hh, 5, 8, c, 0);
    float rs = h * 0.135f * w, rf = h * 0.08f;
    mesh_blob(m, x, y + h * 0.655f, z, fabsf(fx) * rf + fabsf(sx) * rs, h * 0.1f, fabsf(fz) * rf + fabsf(sz) * rs, c);
    mesh_blob(m, x + fx * h * 0.01f, y + h * 0.835f, z + fz * h * 0.01f, h * 0.058f, h * 0.074f, h * 0.058f, c);
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(c, 0.9f);
    float aw = h * 0.028f;
    vec3 rsh = FP(0, 0.7f, 0.125f * w), lsh = FP(0, 0.7f, -0.125f * w);
    vec3 re, rh, le, lh;
    switch (pose) {
        case POSE_SPEAR:
        case POSE_TRIDENT:
            re = FP(0.02f, 0.82f, 0.2f); rh = FP(0.03f, 0.93f, 0.2f);
            le = FP(0.04f, 0.52f, -0.17f); lh = FP(0.12f, 0.5f, -0.15f);
            break;
        case POSE_CADUCEUS:
            re = FP(0.07f, 0.58f, 0.16f); rh = FP(0.18f, 0.54f, 0.17f);
            le = FP(0.03f, 0.53f, -0.16f); lh = FP(0.11f, 0.6f, -0.14f);
            break;
        case POSE_TORCH:
            re = FP(0.02f, 0.82f, 0.19f); rh = FP(0.04f, 0.95f, 0.18f);
            le = FP(0.05f, 0.53f, -0.15f); lh = FP(0.13f, 0.58f, -0.08f);
            break;
        case POSE_VENUS:
            re = FP(0.05f, 0.55f, 0.14f); rh = FP(0.1f, 0.66f, 0.04f);
            le = FP(0.02f, 0.48f, -0.13f); lh = FP(0.07f, 0.37f, -0.09f);
            break;
        case POSE_VICTORY:
            re = FP(0.05f, 0.84f, 0.17f); rh = FP(0.08f, 0.99f, 0.15f);
            le = FP(0.03f, 0.52f, -0.15f); lh = FP(0.1f, 0.46f, -0.13f);
            break;
        case POSE_PLAIN:
            re = FP(0.0f, 0.5f, 0.15f); rh = FP(0.03f, 0.38f, 0.14f);
            le = FP(0.0f, 0.5f, -0.15f); lh = FP(0.03f, 0.38f, -0.14f);
            break;
        default: // orator
            re = FP(0.07f, 0.6f, 0.16f); rh = FP(0.2f, 0.75f, 0.17f);
            le = FP(0.02f, 0.5f, -0.15f); lh = FP(0.1f, 0.44f, -0.12f);
            break;
    }
    beam(m, rsh, re, aw, c);
    beam(m, re, rh, aw * 0.85f, c);
    beam(m, lsh, le, aw, c);
    beam(m, le, lh, aw * 0.85f, c);
    if (pose != POSE_VENUS && pose != POSE_PLAIN) {
        // fold of the toga over the left shoulder
        beam(m, FP(0.06f, 0.72f, -0.08f), FP(0.08f, 0.32f, -0.1f), h * 0.03f, shade);
    }
    switch (pose) {
        case POSE_SPEAR:
            beam(m, FP(0.03f, 0.0f, 0.2f), FP(0.03f, 1.22f, 0.2f), h * 0.011f, WOOD_DARK);
            beam(m, FP(0.03f, 1.22f, 0.2f), FP(0.03f, 1.33f, 0.2f), h * 0.02f, GOLD);
            mesh_blob(m, x + fx * h * 0.07f + sx * h * -0.21f, y + h * 0.46f, z + fz * h * 0.07f + sz * h * -0.21f,
                fabsf(fx) * h * 0.13f + fabsf(sx) * h * 0.026f, h * 0.13f, fabsf(fz) * h * 0.13f + fabsf(sz) * h * 0.026f,
                accent);
            // helmet with a crest
            mesh_blob(m, x, y + h * 0.87f, z, h * 0.066f, h * 0.05f, h * 0.066f, shade);
            beam(m, FP(-0.07f, 0.95f, 0), FP(0.06f, 0.95f, 0), h * 0.018f, accent);
            break;
        case POSE_TRIDENT:
            beam(m, FP(0.03f, 0.0f, 0.2f), FP(0.03f, 1.2f, 0.2f), h * 0.011f, GOLD);
            beam(m, FP(0.03f, 1.2f, 0.12f), FP(0.03f, 1.2f, 0.28f), h * 0.012f, GOLD);
            beam(m, FP(0.03f, 1.2f, 0.12f), FP(0.03f, 1.3f, 0.12f), h * 0.01f, GOLD);
            beam(m, FP(0.03f, 1.2f, 0.28f), FP(0.03f, 1.3f, 0.28f), h * 0.01f, GOLD);
            beam(m, FP(0.03f, 1.2f, 0.2f), FP(0.03f, 1.34f, 0.2f), h * 0.012f, GOLD);
            // beard
            mesh_blob(m, x + fx * h * 0.05f, y + h * 0.79f, z + fz * h * 0.05f, h * 0.04f, h * 0.045f, h * 0.04f, shade);
            break;
        case POSE_CADUCEUS: {
            vec3 s0 = FP(0.11f, 0.38f, -0.14f), s1 = FP(0.11f, 0.98f, -0.14f);
            beam(m, s0, s1, h * 0.01f, GOLD);
            mesh_blob(m, s1.x, s1.y, s1.z, h * 0.025f, h * 0.025f, h * 0.025f, GOLD);
            for (int side = -1; side <= 1; side += 2) {
                vec3 wt = FP(0.11f, 1.02f, -0.14f + side * 0.09f);
                vec3 wb = FP(0.11f, 0.92f, -0.14f + side * 0.03f);
                mesh_tri_out(m, s1, wt, wb, FP(0.0f, 0.95f, -0.14f), GOLD);
                mesh_tri_out(m, s1, wt, wb, FP(0.3f, 0.95f, -0.14f), GOLD);
            }
            // winged hat
            mesh_blob(m, x, y + h * 0.89f, z, h * 0.085f, h * 0.025f, h * 0.085f, shade);
            for (int side = -1; side <= 1; side += 2) {
                vec3 a = FP(0, 0.88f, side * 0.07f), b = FP(-0.06f, 0.98f, side * 0.1f), cc = FP(-0.08f, 0.88f, side * 0.08f);
                mesh_tri_out(m, a, b, cc, FP(0, 0.9f, side * 0.0f), accent);
                mesh_tri_out(m, a, b, cc, FP(0, 0.9f, side * 0.3f), accent);
            }
            mesh_blob(m, rh.x, rh.y - h * 0.04f, rh.z, h * 0.03f, h * 0.04f, h * 0.03f, GOLD);
            break;
        }
        case POSE_TORCH: {
            beam(m, FP(0.04f, 0.86f, 0.18f), FP(0.04f, 1.08f, 0.18f), h * 0.014f, WOOD_DARK);
            vec3 t = FP(0.04f, 1.08f, 0.18f);
            mesh_cone(m, t.x, t.z, h * 0.035f, t.y, t.y + h * 0.1f, 6, FIRE);
            float sr[] = { h * 0.035f, h * 0.022f, h * 0.05f, h * 0.03f, 0 };
            float sh[] = { 0, h * 0.1f, h * 0.2f, h * 0.25f, h * 0.27f };
            vec3 sb = FP(0.13f, 0.44f, -0.08f);
            shape_lathe(m, sb.x, sb.y, sb.z, sr, sh, 5, 6, GOLD, 1);
            // veil
            mesh_blob(m, x - fx * h * 0.01f, y + h * 0.85f, z - fz * h * 0.01f, h * 0.064f, h * 0.07f, h * 0.064f, shade);
            break;
        }
        case POSE_VENUS:
            mesh_blob(m, x - fx * h * 0.05f, y + h * 0.87f, z - fz * h * 0.05f, h * 0.035f, h * 0.035f, h * 0.035f, c);
            break;
        case POSE_VICTORY: {
            for (int side = -1; side <= 1; side += 2) {
                vec3 root = FP(-0.06f, 0.72f, side * 0.05f);
                vec3 tip = FP(-0.16f, 1.12f, side * 0.3f);
                vec3 low = FP(-0.14f, 0.42f, side * 0.2f);
                vec3 mid = FP(-0.2f, 0.85f, side * 0.33f);
                mesh_tri_out(m, root, tip, mid, FP(0.5f, 0.8f, 0), accent);
                mesh_tri_out(m, root, tip, mid, FP(-0.8f, 0.8f, 0), color_scale(accent, 0.85f));
                mesh_tri_out(m, root, mid, low, FP(0.5f, 0.7f, 0), accent);
                mesh_tri_out(m, root, mid, low, FP(-0.8f, 0.7f, 0), color_scale(accent, 0.85f));
            }
            mesh_blob(m, rh.x, rh.y + h * 0.04f, rh.z, h * 0.05f, h * 0.05f, h * 0.05f, GOLD);
            break;
        }
        default:
            break;
    }
    mesh_set_detail(m, old);
#undef FP
}

// ---------------------------------------------------------------------------------------------
// Temples

static int god_of(int type)
{
    switch (type) {
        case BUILDING_SMALL_TEMPLE_CERES: case BUILDING_LARGE_TEMPLE_CERES: return GOD_CERES;
        case BUILDING_SMALL_TEMPLE_NEPTUNE: case BUILDING_LARGE_TEMPLE_NEPTUNE: return GOD_NEPTUNE;
        case BUILDING_SMALL_TEMPLE_MERCURY: case BUILDING_LARGE_TEMPLE_MERCURY: return GOD_MERCURY;
        case BUILDING_SMALL_TEMPLE_MARS: case BUILDING_LARGE_TEMPLE_MARS: return GOD_MARS;
        default: return GOD_VENUS;
    }
}

static int god_pose(int god)
{
    static const int POSES[5] = { POSE_TORCH, POSE_TRIDENT, POSE_CADUCEUS, POSE_SPEAR, POSE_VENUS };
    return POSES[god];
}

static void altar(mesh *m, float cx, float cz, float s, color_t accent)
{
    float hw = s / 2, hd = s * 0.32f, h = s * 0.5f;
    mesh_box_c(m, cx, cz, hw + 0.025f, hd + 0.025f, 0, 0.022f, MARBLE_SHADE, MARBLE_SHADE);
    mesh_box_c(m, cx, cz, hw, hd, 0.022f, h, MARBLE, MARBLE);
    mesh_box_c(m, cx, cz, hw + 0.012f, hd + 0.012f, h, h + 0.022f, MARBLE_SHADE, MARBLE);
    int old = mesh_set_detail(m, 1);
    float top = h + 0.022f;
    for (int side = -1; side <= 1; side += 2) {
        beam(m, v3(cx + side * (hw - 0.01f), top + 0.01f, cz - hd), v3(cx + side * (hw - 0.01f), top + 0.01f, cz + hd),
            0.012f, MARBLE_SHADE);
    }
    // garland swags on the front and back
    for (int side = -1; side <= 1; side += 2) {
        float z = cz + side * (hd + 0.006f);
        beam(m, v3(cx - hw * 0.8f, h * 0.8f, z), v3(cx, h * 0.55f, z), 0.008f, accent);
        beam(m, v3(cx, h * 0.55f, z), v3(cx + hw * 0.8f, h * 0.8f, z), 0.008f, accent);
    }
    float br[] = { s * 0.1f, s * 0.16f, s * 0.15f };
    float bh[] = { 0, s * 0.05f, s * 0.07f };
    shape_lathe(m, cx, top, cz, br, bh, 3, 6, BRONZE, 2);
    mesh_cone(m, cx, cz, s * 0.12f, top + s * 0.06f, top + s * 0.26f, 6, FIRE);
    mesh_cone(m, cx, cz, s * 0.06f, top + s * 0.06f, top + s * 0.34f, 6, FLAME);
    mesh_set_detail(m, old);
}

static void acroterion(mesh *m, float x, float y, float z, float s, color_t c)
{
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x, z, s * 0.5f, s * 0.5f, y, y + s * 0.35f, MARBLE_SHADE, MARBLE);
    mesh_cone(m, x, z, s * 0.45f, y + s * 0.35f, y + s * 1.4f, 6, c);
    mesh_set_detail(m, old);
}

static void wheat_sheaf(mesh *m, float x, float z, float s)
{
    float r[] = { s * 0.3f, s * 0.2f, s * 0.36f, s * 0.24f, 0 };
    float h[] = { 0, s * 0.45f, s * 0.82f, s * 1.0f, s * 1.05f };
    shape_lathe(m, x, 0, z, r, h, 5, 6, color_vary(0xd8b64a, (unsigned int) (x * 100), 0.08f), 0);
    float br[] = { s * 0.215f, s * 0.215f };
    float bh[] = { s * 0.4f, s * 0.48f };
    shape_lathe(m, x, 0, z, br, bh, 2, 6, 0x9a7a3a, 0);
}

static void dolphin(mesh *m, float x, float z, float y, float s, int face, color_t c)
{
    float fx = FACE_X[face & 3], fz = FACE_Z[face & 3];
#define DP(fw, up) v3(x + fx * (fw) * s, y + (up) * s, z + fz * (fw) * s)
    vec3 p[5] = { DP(0.12f, 0.02f), DP(0.0f, 0.3f), DP(-0.06f, 0.6f), DP(0.0f, 0.85f), DP(0.12f, 1.0f) };
    float w[4] = { 0.07f, 0.09f, 0.07f, 0.04f };
    for (int i = 0; i < 4; i++) {
        beam(m, p[i], p[i + 1], w[i] * s, c);
    }
    vec3 sx = v3(-fz * 0.14f * s, 0, fx * 0.14f * s);
    vec3 t = p[4];
    vec3 tip = DP(0.2f, 1.08f);
    mesh_tri_out(m, t, v3_add(tip, sx), v3_sub(tip, sx), DP(0.1f, 0.0f), c);
    mesh_tri_out(m, t, v3_add(tip, sx), v3_sub(tip, sx), DP(0.3f, 2.0f), c);
#undef DP
}

static void fountain_basin(mesh *m, float cx, float cz, float r, float h, color_t rim)
{
    float pr[] = { r, r * 1.04f, r * 1.04f, r * 0.9f };
    float ph[] = { 0, h * 0.1f, h, h };
    shape_lathe(m, cx, 0, cz, pr, ph, 4, 12, rim, 0);
    mesh_cylinder(m, cx, cz, r * 0.9f, h * 0.5f, h * 0.75f, 12, WATER, WATER);
}

static void trophy(mesh *m, float x, float z, float s, color_t accent)
{
    beam(m, v3(x, 0, z), v3(x, s * 1.1f, z), s * 0.025f, WOOD_DARK);
    beam(m, v3(x - s * 0.32f, s * 0.82f, z), v3(x + s * 0.32f, s * 0.82f, z), s * 0.022f, WOOD_DARK);
    mesh_box_c(m, x, z, s * 0.12f, s * 0.07f, s * 0.5f, s * 0.85f, BRONZE, BRONZE);
    mesh_blob(m, x, s * 0.96f, z, s * 0.08f, s * 0.09f, s * 0.08f, BRONZE);
    beam(m, v3(x, s * 1.04f, z - s * 0.1f), v3(x, s * 1.04f, z + s * 0.1f), s * 0.025f, accent);
    for (int side = -1; side <= 1; side += 2) {
        mesh_blob(m, x + side * s * 0.33f, s * 0.7f, z + 0.01f, s * 0.13f, s * 0.15f, s * 0.03f, accent);
        beam(m, v3(x + side * s * 0.45f, 0, z + s * 0.25f), v3(x - side * s * 0.15f, s * 1.0f, z - s * 0.1f),
            s * 0.012f, WOOD_DARK);
    }
    mesh_box_c(m, x, z, s * 0.1f, s * 0.035f, s * 0.38f, s * 0.5f, accent, accent);
}

static void herm(mesh *m, float x, float z, float s)
{
    mesh_box_c(m, x, z, s * 0.07f, s * 0.06f, 0, s * 0.06f, MARBLE_SHADE, MARBLE_SHADE);
    mesh_box_c(m, x, z, s * 0.045f, s * 0.04f, s * 0.06f, s * 0.62f, MARBLE, MARBLE);
    mesh_box_c(m, x, z, s * 0.065f, s * 0.05f, s * 0.62f, s * 0.7f, MARBLE, MARBLE);
    mesh_blob(m, x, s * 0.79f, z, s * 0.05f, s * 0.065f, s * 0.05f, MARBLE);
}

static void shell(mesh *m, float cx, float cz, float y, float r, int face, color_t c)
{
    float fx = FACE_X[face & 3], fz = FACE_Z[face & 3];
    float sx = -fz, sz = fx;
    vec3 base = v3(cx, y, cz);
    const int n = 8;
    vec3 front = v3(cx + fx, y + r * 0.5f, cz + fz), back = v3(cx - fx, y + r * 0.5f, cz - fz);
    for (int i = 0; i < n; i++) {
        float a0 = (float) (M_PI * i / n), a1 = (float) (M_PI * (i + 1) / n);
        float r0 = r * ((i & 1) ? 0.92f : 1.0f), r1 = r * ((i & 1) ? 1.0f : 0.92f);
        vec3 p0 = v3(cx + sx * r0 * cosf(a0) - fx * 0.02f * sinf(a0), y + r0 * sinf(a0), cz + sz * r0 * cosf(a0) - fz * 0.02f * sinf(a0));
        vec3 p1 = v3(cx + sx * r1 * cosf(a1) - fx * 0.02f * sinf(a1), y + r1 * sinf(a1), cz + sz * r1 * cosf(a1) - fz * 0.02f * sinf(a1));
        color_t col = (i & 1) ? color_scale(c, 0.9f) : c;
        mesh_tri_out(m, base, p0, p1, back, col);
        mesh_tri_out(m, base, p0, p1, front, color_scale(col, 0.85f));
    }
}

/** The attributes of the god in a small yard area centred at (x, z), facing +z */
static void god_yard(mesh *m, int god, float x, float z, float s, color_t accent, unsigned int seed, int mirror)
{
    int old = mesh_set_detail(m, 1);
    switch (god) {
        case GOD_CERES:
            wheat_sheaf(m, x - 0.07f * s, z - 0.05f * s, 0.16f * s);
            wheat_sheaf(m, x + 0.06f * s, z - 0.08f * s, 0.15f * s);
            wheat_sheaf(m, x + 0.0f * s, z + 0.08f * s, 0.17f * s);
            // basket of fruit
            {
                float r[] = { 0.035f * s, 0.05f * s, 0.05f * s };
                float h[] = { 0, 0.045f * s, 0.05f * s };
                float bx = x + mirror * 0.12f * s, bz = z + 0.1f * s;
                shape_lathe(m, bx, 0, bz, r, h, 3, 6, 0x9a7a3a, 2);
                mesh_blob(m, bx, 0.055f * s, bz, 0.04f * s, 0.02f * s, 0.04f * s, 0xd0702e);
            }
            break;
        case GOD_NEPTUNE:
            fountain_basin(m, x, z, 0.15f * s, 0.06f * s, MARBLE_SHADE);
            mesh_cylinder(m, x, z, 0.03f * s, 0.03f * s, 0.12f * s, 6, MARBLE, MARBLE);
            dolphin(m, x, z, 0.12f * s, 0.16f * s, FACE_SOUTH, color_vary(0x5f8fa8, seed, 0.05f));
            mesh_cone(m, x + 0.03f * s, z + 0.02f * s, 0.012f * s, 0.12f * s, 0.16f * s, 6, 0x9cc4e0);
            break;
        case GOD_MERCURY:
            herm(m, x - mirror * 0.06f * s, z - 0.04f * s, 0.42f * s);
            shape_sack(m, x + mirror * 0.08f * s, z + 0.06f * s, 0, 0.09f * s, CANVAS);
            shape_sack(m, x + mirror * 0.14f * s, z - 0.02f * s, 0, 0.08f * s, color_vary(CANVAS, seed, 0.1f));
            shape_amphora(m, x + mirror * 0.02f * s, z + 0.12f * s, 0, 0.13f * s, CLAY);
            break;
        case GOD_MARS:
            trophy(m, x, z, 0.36f * s, accent);
            break;
        default:
            bush(m, x - 0.08f * s, z - 0.05f * s, 0.075f * s, ROSE, seed);
            bush(m, x + 0.09f * s, z - 0.02f * s, 0.065f * s, 0xe8a0b4, seed + 5);
            shell(m, x, z + 0.08f * s, 0.0f, 0.12f * s, FACE_SOUTH, 0xf0dcd0);
            mesh_cylinder(m, x, z + 0.12f * s, 0.06f * s, 0, 0.025f * s, 8, MARBLE_SHADE, WATER);
            break;
    }
    mesh_set_detail(m, old);
}

/** Lean-to colonnaded portico: back wall on the side opposite `open`, columns along the open side */
static void stoa_wing(mesh *m, float x0, float z0, float x1, float z1, int open, float h, float col_r, int cols,
    color_t wall, color_t roof)
{
    float t = 0.045f;
    float rise = 0.09f;
    int along_x = open == FACE_NORTH || open == FACE_SOUTH;
    // back wall
    float bx0 = x0, bz0 = z0, bx1 = x1, bz1 = z1;
    float cx0, cz0, cx1, cz1; // column line
    float inset = col_r * 1.6f;
    switch (open) {
        case FACE_SOUTH: bz1 = z0 + t; cx0 = x0 + inset; cx1 = x1 - inset; cz0 = cz1 = z1 - inset; break;
        case FACE_NORTH: bz0 = z1 - t; cx0 = x0 + inset; cx1 = x1 - inset; cz0 = cz1 = z0 + inset; break;
        case FACE_EAST: bx1 = x0 + t; cz0 = z0 + inset; cz1 = z1 - inset; cx0 = cx1 = x1 - inset; break;
        default: bx0 = x1 - t; cz0 = z0 + inset; cz1 = z1 - inset; cx0 = cx1 = x0 + inset; break;
    }
    mesh_box(m, bx0, 0, bz0, bx1, h + rise, bz1, wall, wall);
    float ch = h - 0.035f;
    colonnade(m, cx0, cz0, cx1, cz1, cols, 0.012f, ch, col_r, COL_TUSCAN, MARBLE);
    // architrave over the columns
    float a = col_r * 1.3f;
    mesh_box(m, fminf(cx0, cx1) - a, ch, fminf(cz0, cz1) - a, fmaxf(cx0, cx1) + a, h, fmaxf(cz0, cz1) + a,
        MARBLE_SHADE, MARBLE);
    // floor
    mesh_flat(m, x0, z0, x1, z1, 0.012f, MARBLE_SHADE);
    // sloping roof from the wall top down over the columns
    float o = 0.035f;
    vec3 p[4], q[4];
    if (along_x) {
        float zb = open == FACE_SOUTH ? z0 - 0.005f : z1 + 0.005f;
        float zf = open == FACE_SOUTH ? z1 + o * 0.6f : z0 - o * 0.6f;
        p[0] = v3(x0, h + rise + 0.02f, zb); p[1] = v3(x1, h + rise + 0.02f, zb);
        p[2] = v3(x1, h - 0.005f, zf); p[3] = v3(x0, h - 0.005f, zf);
    } else {
        float xb = open == FACE_EAST ? x0 - 0.005f : x1 + 0.005f;
        float xf = open == FACE_EAST ? x1 + o * 0.6f : x0 - o * 0.6f;
        p[0] = v3(xb, h + rise + 0.02f, z0); p[1] = v3(xb, h + rise + 0.02f, z1);
        p[2] = v3(xf, h - 0.005f, z1); p[3] = v3(xf, h - 0.005f, z0);
    }
    vec3 mid = v3_scale(v3_add(v3_add(p[0], p[1]), v3_add(p[2], p[3])), 0.25f);
    mesh_quad_out(m, p[0], p[1], p[2], p[3], v3_add(mid, v3(0, -1, 0)), roof);
    for (int i = 0; i < 4; i++) {
        q[i] = v3_add(p[i], v3(0, -0.02f, 0));
    }
    mesh_quad_out(m, q[0], q[1], q[2], q[3], v3_add(mid, v3(0, 1, 0)), color_scale(roof, 0.6f));
    // end triangles that close the slope
    for (int end = 0; end < 2; end++) {
        vec3 a0 = end ? p[1] : p[0], a1 = end ? p[2] : p[3];
        vec3 base = v3(a0.x, h - 0.005f, a0.z);
        vec3 out = along_x ? v3(end ? a0.x + 1 : a0.x - 1, h, a0.z) : v3(a0.x, h, end ? a0.z + 1 : a0.z - 1);
        vec3 in = v3_add(base, v3_sub(base, out));
        mesh_tri_out(m, a0, a1, base, in, wall);
        (void) out;
    }
    int old = mesh_set_detail(m, 1);
    // fascia along the low edge
    mesh_quad_out(m, p[2], p[3], q[3], q[2], mid, color_scale(roof, 0.7f));
    mesh_set_detail(m, old);
}

/**
 * Shrine of a small temple, facing south: a stepped podium, a tall cella with two columns between
 * the side walls of its porch, a gabled roof with a pediment (rounded for Venus), stairs in front.
 * (cx, cz) is the middle of the cella's front.
 */
static void shrine(mesh *m, float cx, float cz, float width, float depth, color_t wall, color_t roof, int rounded)
{
    color_t shade = color_scale(wall, 0.88f);
    float x0 = cx - width / 2, x1 = cx + width / 2, z0 = cz - depth, z1 = cz;
    const float y_pod = 0.3f, y_top = 1.02f, y_ent = 1.12f, ridge = 1.4f;
    // podium in two steps
    mesh_box(m, x0 - 0.12f, 0.04f, z0 - 0.12f, x1 + 0.12f, 0.16f, z1 + 0.02f, shade, wall);
    mesh_box(m, x0 - 0.05f, 0.16f, z0 - 0.05f, x1 + 0.05f, y_pod, z1, shade, wall);
    shape_stairs(m, x0 + 0.04f, z1, x1 - 0.04f, z1 + 0.3f, 0.04f, y_pod, FACE_SOUTH, 5, wall);
    // the cella behind the porch, the porch's side walls, two columns
    float zp = z1 - depth * 0.36f; // front wall of the cella
    mesh_box(m, x0, y_pod, z0, x1, y_top, zp, wall, wall);
    mesh_box(m, x0, y_pod, zp, x0 + 0.08f, y_top, z1 - 0.02f, wall, wall);
    mesh_box(m, x1 - 0.08f, y_pod, zp, x1, y_top, z1 - 0.02f, wall, wall);
    wall_quad(m, cx, zp, FACE_SOUTH, -width * 0.22f, width * 0.22f, y_pod, y_top - 0.2f, 0.004f, 0x262220);
    for (int i = 0; i < 2; i++) {
        column(m, cx + (i ? 1 : -1) * width * 0.18f, z1 - 0.06f, y_pod, y_top, 0.045f, COL_IONIC, wall);
    }
    // entablature and roof with its pediment over the porch
    mesh_box(m, x0 - 0.02f, y_top, z0 - 0.02f, x1 + 0.02f, y_ent, z1 + 0.01f, shade, wall);
    if (!rounded) {
        shape_roof(m, x0 - 0.03f, z0 - 0.03f, x1 + 0.03f, z1 + 0.04f, y_ent, ridge - y_ent, SHAPE_ROOF_GABLE_Z, 0.03f,
            roof, wall);
    } else {
        // a vaulted roof, its curved end over the porch
        const int n = 7;
        float hw = width / 2 + 0.03f;
        for (int i = 0; i < n; i++) {
            float a0 = PI_F * i / n, a1 = PI_F * (i + 1) / n;
            float xa = cx - cosf(a0) * hw, xb = cx - cosf(a1) * hw;
            float ya = y_ent + sinf(a0) * (ridge - y_ent - 0.05f), yb = y_ent + sinf(a1) * (ridge - y_ent - 0.05f);
            vec3 inside = v3(cx, y_ent, (z0 + z1) / 2);
            mesh_quad_out(m, v3(xa, ya, z0 - 0.03f), v3(xb, yb, z0 - 0.03f), v3(xb, yb, z1 + 0.04f),
                v3(xa, ya, z1 + 0.04f), inside, roof);
            mesh_tri_out(m, v3(cx, y_ent, z1 + 0.035f), v3(xa, ya, z1 + 0.035f), v3(xb, yb, z1 + 0.035f),
                v3(cx, y_ent, z0), wall);
            mesh_tri_out(m, v3(cx, y_ent, z0 - 0.025f), v3(xa, ya, z0 - 0.025f), v3(xb, yb, z0 - 0.025f),
                v3(cx, y_ent, z1), wall);
        }
    }
    int old = mesh_set_detail(m, 1);
    acroterion(m, cx, ridge, z1 + 0.04f, 0.05f, GOLD);
    mesh_set_detail(m, old);
}

/** Pedestal block for a small temple's sign: a relief on its south face */
static void sign_block(mesh *m, float cx, float cz, float hw, float hd, float h, color_t stone)
{
    color_t shade = color_scale(stone, 0.88f);
    mesh_box_c(m, cx, cz, hw + 0.02f, hd + 0.02f, 0.04f, 0.08f, shade, shade);
    mesh_box_c(m, cx, cz, hw, hd, 0.08f, h - 0.03f, stone, stone);
    mesh_box_c(m, cx, cz, hw + 0.015f, hd + 0.015f, h - 0.03f, h, shade, stone);
}

/**
 * Small temple as the game draws it: a little shrine on a round pink-paved yard, with the god's sign
 * beside it (Ceres' sheaf, Neptune's ship, Mercury's coin carved on a block; Mars and Venus as tall
 * statues).
 */
static void small_temple(mesh *m, int god, unsigned int seed)
{
    static const color_t ROOFS[5] = { 0x3c6a4c, 0x4a5a8c, 0xd8a432, 0x4c4c54, 0xc4442e };
    color_t marble = color_vary(god == GOD_MARS ? 0xd8b4a4 : (god == GOD_NEPTUNE ? 0xdce2e6 : 0xdcd8cc), seed, 0.02f);
    color_t roof = color_vary(ROOFS[god], seed + 1, 0.04f);
    // gravel round the yard, the pink brick paving with rounded corners
    mesh_box(m, 0.03f, 0, 0.03f, 1.97f, 0.03f, 1.97f, 0x8a8070, color_vary(0xa49a84, seed + 2, 0.03f));
    color_t brick = color_vary(0xc0806a, seed + 3, 0.04f);
    mesh_box(m, 0.22f, 0.03f, 0.1f, 1.78f, 0.04f, 1.9f, brick, brick);
    mesh_box(m, 0.1f, 0.03f, 0.22f, 1.9f, 0.04f, 1.78f, brick, brick);
    int first = m->count;
    switch (god) {
        case GOD_CERES:
            shrine(m, 0.65f, 1.14f, 0.66f, 0.76f, marble, roof, 0);
            sign_block(m, 1.48f, 1.25f, 0.2f, 0.17f, 0.38f, color_vary(0xe8e4d8, seed + 4, 0.02f));
            wall_quad(m, 1.48f, 1.42f, FACE_SOUTH, -0.1f, 0.1f, 0.14f, 0.3f, 0.004f, 0x4a8a3a);
            break;
        case GOD_NEPTUNE:
            shrine(m, 1.05f, 1.02f, 0.66f, 0.72f, marble, roof, 0);
            sign_block(m, 0.98f, 1.68f, 0.2f, 0.17f, 0.4f, color_vary(0xc8dce6, seed + 4, 0.02f));
            wall_quad(m, 0.98f, 1.85f, FACE_SOUTH, -0.13f, 0.13f, 0.12f, 0.3f, 0.004f, 0x6a4a32);
            break;
        case GOD_MERCURY:
            shrine(m, 1.3f, 1.02f, 0.62f, 0.72f, marble, roof, 0);
            sign_block(m, 0.72f, 1.5f, 0.22f, 0.17f, 0.42f, color_vary(0xe4dccc, seed + 4, 0.02f));
            {
                float pr[] = { 0.12f, 0.12f, 0.1f };
                float ph[] = { 0, 0.012f, 0.02f };
                int t0 = m->count;
                shape_lathe(m, 0.0f, 0, 0.0f, pr, ph, 3, 12, 0xc07a2a, 2);
                // stand the coin up on the block's south face
                for (int i = t0; i < m->count; i++) {
                    r3d_vertex *v = &m->v[i];
                    float y = v->y, z = v->z;
                    v->x += 0.72f;
                    v->y = 0.25f - z;
                    v->z = 1.672f + y;
                    vec3 n = m->vertex_normals[i];
                    m->vertex_normals[i] = v3(n.x, -n.z, n.y);
                }
                for (int t = t0 / 3; t < m->count / 3; t++) {
                    vec3 n = m->normals[t];
                    m->normals[t] = v3(n.x, -n.z, n.y);
                }
            }
            break;
        case GOD_MARS:
            shrine(m, 0.68f, 0.7f, 0.66f, 0.74f, marble, roof, 0);
            mesh_turn(m, first, 1, 0.68f, 0.7f);
            pedestal(m, 1.62f, 1.1f, 0.04f, 0.2f, 0.2f, 0.32f, color_vary(0xd8b4a4, seed + 4, 0.02f));
            statue_fig(m, 1.62f, 1.1f, 0.36f, 1.35f, MARBLE, POSE_SPEAR, 2, MARBLE_SHADE);
            // the big shield held in front of him
            mesh_box(m, 1.5f, 0.42f, 1.24f, 1.74f, 0.98f, 1.28f, MARBLE_SHADE, MARBLE);
            mesh_box(m, 1.6f, 0.62f, 1.28f, 1.64f, 0.78f, 1.3f, MARBLE_SHADE, MARBLE_SHADE);
            break;
        default:
            shrine(m, 0.78f, 1.0f, 0.64f, 0.7f, marble, roof, 1);
            pedestal(m, 1.58f, 1.1f, 0.04f, 0.18f, 0.18f, 0.3f, marble);
            statue_fig(m, 1.58f, 1.1f, 0.34f, 1.05f, MARBLE, POSE_VENUS, 3, MARBLE_SHADE);
            break;
    }
}

static void temple(mesh *m, int size, int god, color_t accent, int large, unsigned int seed)
{
    float S = (float) size;
    color_t marble = color_vary(MARBLE, seed, 0.025f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    color_t pave = color_vary(MARBLE_SHADE, seed + 2, 0.03f);
    float px0, px1, pz0, pz1, ph, sx0, sx1, sz1, col_r, col_h, roof_h, cella_z1;
    int cols, steps, style;
    if (large) {
        px0 = 0.62f; px1 = 2.38f; pz0 = 0.5f; pz1 = 2.2f; ph = 0.26f;
        sx0 = 0.86f; sx1 = 2.14f; sz1 = 2.56f; steps = 8;
        col_r = 0.046f; col_h = 0.6f; roof_h = 0.36f; cols = 6; style = COL_CORINTHIAN;
        cella_z1 = 1.38f;
    } else {
        px0 = 0.26f; px1 = 1.74f; pz0 = 0.14f; pz1 = 1.4f; ph = 0.2f;
        sx0 = 0.52f; sx1 = 1.48f; sz1 = 1.72f; steps = 7;
        col_r = 0.042f; col_h = 0.44f; roof_h = 0.27f; cols = 4; style = COL_IONIC;
        cella_z1 = 0.9f;
    }
    // paved court
    mesh_flat(m, INSET, INSET, S - INSET, S - INSET, 0.006f, pave);
    podium(m, px0, pz0, px1, pz1, ph, marble);
    float ped_top = front_stairs(m, sx0, sx1, pz1, sz1, ph, steps, large ? 0.07f : 0.06f, marble);
    float cheek = large ? 0.07f : 0.06f;
    float ped_z = sz1 - cheek * 1.4f;
    // columns of the pronaos
    float inset = col_r * 1.8f;
    float cx0 = px0 + inset, cx1 = px1 - inset, cz = pz1 - inset;
    float top = ph + col_h;
    colonnade(m, cx0, cz, cx1, cz, cols, ph, top, col_r, style, marble);
    float spacing = (cx1 - cx0) / (cols - 1);
    int side_cols = large ? 2 : 1;
    for (int i = 1; i <= side_cols; i++) {
        column(m, cx0, cz - spacing * i, ph, top, col_r, style, marble);
        column(m, cx1, cz - spacing * i, ph, top, col_r, style, marble);
    }
    // cella with pilasters
    float wx0 = cx0 + col_r * 1.2f, wx1 = cx1 - col_r * 1.2f;
    float wz0 = pz0 + 0.07f;
    mesh_box(m, wx0, ph, wz0, wx1, top, cella_z1, marble, marble);
    pilasters(m, wx0, wz0, wx1, cella_z1, ph, top, large ? 0.33f : 0.32f, FACES_EAST | FACES_WEST | FACES_NORTH,
        marble);
    door(m, (wx0 + wx1) / 2, cella_z1, ph, large ? 0.22f : 0.16f, col_h * 0.62f, FACE_SOUTH, MARBLE_SHADE,
        color_mix(BRONZE_DOOR, accent, 0.2f));
    // ceiling of the porch
    float rx0 = cx0 - col_r * 1.4f, rx1 = cx1 + col_r * 1.4f, rz0 = pz0 + 0.05f, rz1 = cz + col_r * 1.4f;
    mesh_quad_out(m, v3(rx0, top - 0.002f, cella_z1), v3(rx1, top - 0.002f, cella_z1), v3(rx1, top - 0.002f, rz1),
        v3(rx0, top - 0.002f, rz1), v3((rx0 + rx1) / 2, top + 1, (cella_z1 + rz1) / 2), color_scale(marble, 0.8f));
    // entablature, pediments and tiled roof
    float ridge = shape_temple_roof(m, rx0, rz0, rx1, rz1, top, roof_h, 1, roof, marble);
    float band = roof_h * 0.4f;
    float yb = top + band + 0.025f;
    float rise = roof_h - band;
    float xm = (rx0 + rx1) / 2;
    // frieze and pediment fields painted in the god's colour (behind the triglyphs and the wreath)
    {
        float fy0 = top + band * 0.47f, fy1 = top + band * 0.98f;
        float e = 0.0012f;
        vec3 c0 = v3(xm, fy0, (rz0 + rz1) / 2);
        color_t fc = color_mix(accent, marble, 0.15f);
        float qx0 = rx0 + 0.005f - e, qx1 = rx1 - 0.005f + e, qz0 = rz0 + 0.005f - e, qz1 = rz1 - 0.005f + e;
        mesh_quad_out(m, v3(qx0, fy0, qz1), v3(qx1, fy0, qz1), v3(qx1, fy1, qz1), v3(qx0, fy1, qz1), c0, fc);
        mesh_quad_out(m, v3(qx0, fy0, qz0), v3(qx1, fy0, qz0), v3(qx1, fy1, qz0), v3(qx0, fy1, qz0), c0, fc);
        mesh_quad_out(m, v3(qx0, fy0, qz0), v3(qx0, fy0, qz1), v3(qx0, fy1, qz1), v3(qx0, fy1, qz0), c0, fc);
        mesh_quad_out(m, v3(qx1, fy0, qz0), v3(qx1, fy0, qz1), v3(qx1, fy1, qz1), v3(qx1, fy1, qz0), c0, fc);
        float half = (rx1 - rx0) / 2 - 0.07f;
        for (int end = 0; end < 2; end++) {
            float z = end ? rz1 + 0.029f : rz0 - 0.029f;
            vec3 pa = v3(xm - half, yb + 0.02f, z), pb = v3(xm + half, yb + 0.02f, z);
            vec3 pc = v3(xm, yb + rise - 0.058f, z);
            mesh_tri_out(m, pa, pb, pc, v3(xm, yb, end ? z - 1 : z + 1), color_scale(fc, 0.85f));
        }
    }
    int old = mesh_set_detail(m, 1);
    // emblem in the tympanum: gilded wreath
    float er = rise * 0.28f;
    mesh_blob(m, xm, yb + rise * 0.36f, rz1 + 0.032f, er, er, 0.008f, GOLD);
    mesh_blob(m, xm, yb + rise * 0.36f, rz0 - 0.032f, er, er, 0.008f, GOLD);
    mesh_set_detail(m, old);
    // acroteria
    float as = large ? 0.07f : 0.055f;
    for (int end = 0; end < 2; end++) {
        float z = end ? rz1 + 0.035f : rz0 - 0.035f;
        acroterion(m, xm, ridge - 0.02f, z, as, GOLD);
        acroterion(m, rx0 - 0.02f, yb - 0.005f, z, as * 0.8f, accent);
        acroterion(m, rx1 + 0.02f, yb - 0.005f, z, as * 0.8f, accent);
    }
    // statues of the god on the stair pedestals
    int pose = god_pose(god);
    color_t statue = god == GOD_MARS || god == GOD_NEPTUNE ? BRONZE : MARBLE;
    float fh = large ? 0.3f : 0.24f;
    statue_fig(m, sx0 - cheek / 2, ped_z, ped_top, fh, statue, pose, FACE_SOUTH, accent);
    statue_fig(m, sx1 + cheek / 2, ped_z, ped_top, fh, statue, pose, FACE_SOUTH, accent);
    // altar in front of the stairs
    float az = large ? 2.74f : 1.84f;
    altar(m, S / 2, az, large ? 0.26f : 0.2f, accent);
    if (!large) {
        god_yard(m, god, 0.24f, 1.7f, 1.15f, accent, seed, 1);
        god_yard(m, god, S - 0.24f, 1.7f, 1.15f, accent, seed + 3, -1);
        for (int i = 0; i < 4; i++) {
            float x = (i & 1) ? S - 0.15f : 0.15f;
            float z = (i & 2) ? 1.05f : 0.35f;
            if (rnd(seed, i) < 0.75f) {
                cypress(m, x, z, 0.42f, seed + (unsigned int) i);
            } else {
                bush(m, x, z, 0.07f, god == GOD_VENUS ? ROSE : 0, seed + (unsigned int) i);
            }
        }
        return;
    }
    // temenos: colonnaded porticoes on three sides
    color_t wall = color_vary(PLASTER, seed + 4, 0.03f);
    float sh = 0.32f;
    stoa_wing(m, INSET, INSET, 0.36f, S - INSET, FACE_EAST, sh, 0.022f, 9, wall, roof);
    stoa_wing(m, S - 0.36f, INSET, S - INSET, S - INSET, FACE_WEST, sh, 0.022f, 9, wall, roof);
    stoa_wing(m, 0.36f, INSET, S - 0.36f, 0.36f, FACE_SOUTH, sh, 0.022f, 8, wall, roof);
    // outer faces of the portico walls
    pilasters(m, INSET, INSET, S - INSET, S - INSET, 0.0f, sh + 0.08f, 0.36f, FACES_EAST | FACES_WEST | FACES_NORTH,
        wall);
    old = mesh_set_detail(m, 1);
    float cy = sh + 0.075f;
    mesh_box(m, INSET - 0.012f, cy, INSET - 0.012f, S - INSET + 0.012f, cy + 0.02f, INSET, MARBLE_SHADE, MARBLE);
    mesh_box(m, INSET - 0.012f, cy, INSET, INSET, cy + 0.02f, S - INSET, MARBLE_SHADE, MARBLE);
    mesh_box(m, S - INSET, cy, INSET, S - INSET + 0.012f, cy + 0.02f, S - INSET, MARBLE_SHADE, MARBLE);
    mesh_set_detail(m, old);
    // closed front ends of the side porticoes
    mesh_box(m, INSET, 0, S - INSET - 0.05f, 0.36f, sh + 0.04f, S - INSET, wall, wall);
    mesh_box(m, S - 0.36f, 0, S - INSET - 0.05f, S - INSET, sh + 0.04f, S - INSET, wall, wall);
    // front: low wall with a gate between pillars bearing the god's banners
    color_t lw = MARBLE_SHADE;
    mesh_box(m, 0.36f, 0, S - INSET - 0.05f, 1.1f, 0.13f, S - INSET, lw, marble);
    mesh_box(m, 1.9f, 0, S - INSET - 0.05f, S - 0.36f, 0.13f, S - INSET, lw, marble);
    for (int side = 0; side < 2; side++) {
        float x = side ? 1.92f : 1.08f;
        float pt = pedestal(m, x, S - INSET - 0.035f, 0, 0.04f, 0.035f, 0.3f, marble);
        old = mesh_set_detail(m, 1);
        shape_amphora(m, x, S - INSET - 0.035f, pt, 0.09f, BRONZE);
        mesh_set_detail(m, old);
        banner(m, side ? 2.06f : 0.82f, S - INSET - 0.09f, 0, 0.62f, accent);
    }
    // the god's attributes in the front court, beside the altar
    god_yard(m, god, 0.62f, 2.62f, 1.3f, accent, seed, 1);
    god_yard(m, god, S - 0.62f, 2.62f, 1.3f, accent, seed + 3, -1);
    // planted strips along the temple
    for (int i = 0; i < 3; i++) {
        float z = 0.75f + i * 0.55f;
        if (god == GOD_VENUS || god == GOD_CERES) {
            bush(m, 0.49f, z, 0.06f, god == GOD_VENUS ? ROSE : FLOWER_YELLOW, seed + (unsigned int) i);
            bush(m, S - 0.49f, z, 0.06f, god == GOD_VENUS ? ROSE : FLOWER_YELLOW, seed + 7u + (unsigned int) i);
        } else {
            cypress(m, 0.49f, z, 0.46f, seed + (unsigned int) i);
            cypress(m, S - 0.49f, z, 0.46f, seed + 7u + (unsigned int) i);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Oracle

/** Stone column with a bowl of fire on top */
static void torch_column(mesh *m, float x, float z, float h, color_t stone)
{
    mesh_box_c(m, x, z, 0.07f, 0.07f, 0, 0.06f, color_scale(stone, 0.85f), stone);
    mesh_cylinder(m, x, z, 0.05f, 0.06f, h, 8, stone, stone);
    float br[] = { 0.04f, 0.09f, 0.1f, 0.0f };
    float bh[] = { 0, 0.06f, 0.08f, 0.08f };
    shape_lathe(m, x, h, z, br, bh, 4, 8, color_scale(stone, 0.8f), 0);
    mesh_cone(m, x, z, 0.08f, h + 0.07f, h + 0.26f, 6, FLAME);
    mesh_cone(m, x + 0.02f, z, 0.04f, h + 0.07f, h + 0.32f, 5, color_scale(FLAME, 1.15f));
}

static void oracle(mesh *m, unsigned int seed)
{
    // as the game draws it: a round drum of brown stone with arched openings between grey piers,
    // a thick rim and a golden dome, on round steps; torches burn on columns at the front
    const float c = 1.0f;
    color_t stone = color_vary(0x9a8c7c, seed, 0.03f);
    color_t pier = color_vary(0x7c8890, seed + 1, 0.03f);
    color_t cream = color_vary(0xd8ccb0, seed + 2, 0.02f);
    mesh_box(m, 0.04f, 0, 0.04f, 1.96f, 0.02f, 1.96f, color_vary(0xc89c88, seed + 3, 0.03f), color_vary(0xc89c88, seed + 3, 0.03f));
    float pr[] = { 0.92f, 0.92f, 0.83f, 0.83f, 0.74f, 0.74f, 0.66f };
    float ph[] = { 0.02f, 0.07f, 0.07f, 0.12f, 0.12f, 0.17f, 0.17f };
    shape_lathe(m, c, 0, c, pr, ph, 7, 24, cream, 0);
    const float r = 0.6f, y0 = 0.17f, y1 = 0.84f;
    mesh_cylinder(m, c, c, r, y0, y1, 20, stone, 0);
    const int bays = 8;
    for (int i = 0; i < bays; i++) {
        float a = 2 * PI_F * (i + 0.5f) / bays;
        shape_drum_arch(m, c, c, r + 0.004f, a, 0.22f, y0, y0 + 0.36f, 0x2a2622);
        float b = 2 * PI_F * i / bays;
        shape_sector_block(m, c, c, r - 0.02f, r + 0.05f, b - 0.09f, b + 0.09f, y0, y1 - 0.08f, pier, pier);
        // arch rings
        float ca = cosf(a), sa = sinf(a);
        vec3 t = v3(-sa, 0, ca), o = v3(c + ca * (r + 0.02f), 0, c + sa * (r + 0.02f));
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 6; k++) {
            float b0 = PI_F * k / 6, b1 = PI_F * (k + 1) / 6, hw = 0.125f;
            beam(m, v3(o.x + t.x * hw * cosf(b0), y0 + 0.36f + hw * sinf(b0), o.z + t.z * hw * cosf(b0)),
                v3(o.x + t.x * hw * cosf(b1), y0 + 0.36f + hw * sinf(b1), o.z + t.z * hw * cosf(b1)), 0.03f, pier);
        }
        mesh_set_detail(m, old);
    }
    // the thick rounded rim and the golden dome
    float rr[] = { r, r + 0.07f, r + 0.1f, r + 0.08f, r - 0.04f };
    float rh[] = { 0, 0.03f, 0.08f, 0.14f, 0.16f };
    shape_lathe(m, c, y1 - 0.08f, c, rr, rh, 5, 24, cream, 2);
    float dr[] = { 0.56f, 0.54f, 0.48f, 0.38f, 0.24f, 0.08f, 0.0f };
    float dh[] = { 0, 0.12f, 0.27f, 0.42f, 0.54f, 0.6f, 0.61f };
    shape_lathe(m, c, y1 - 0.01f, c, dr, dh, 7, 20, color_vary(0xc89a34, seed + 4, 0.03f), 1);
    // torches and bushes at the front
    torch_column(m, 0.3f, 1.78f, 0.62f, pier);
    torch_column(m, 1.32f, 1.82f, 0.62f, pier);
    bush(m, 0.28f, 1.36f, 0.12f, 0, seed + 5);
    bush(m, 1.66f, 1.66f, 0.12f, 0, seed + 6);
}

// ---------------------------------------------------------------------------------------------
// Statues

/** Marble bust: shoulders and chest with a draped toga, neck and head with curly hair */
static void bust(mesh *m, float x, float z, float y, float s, color_t c)
{
    color_t shade = color_scale(c, 0.85f);
    mesh_box_c(m, x, z, s * 0.16f, s * 0.12f, y, y + s * 0.08f, shade, c);
    mesh_blob(m, x, y + s * 0.26f, z, s * 0.34f, s * 0.2f, s * 0.2f, c);
    mesh_blob(m, x - s * 0.08f, y + s * 0.3f, z + s * 0.1f, s * 0.2f, s * 0.12f, s * 0.08f, shade);
    mesh_cylinder(m, x, z, s * 0.08f, y + s * 0.38f, y + s * 0.5f, 8, c, c);
    mesh_blob(m, x, y + s * 0.62f, z + s * 0.01f, s * 0.13f, s * 0.16f, s * 0.14f, c);
    mesh_blob(m, x, y + s * 0.69f, z - s * 0.03f, s * 0.14f, s * 0.11f, s * 0.13f, shade);
    int old = mesh_set_detail(m, 1);
    mesh_blob(m, x, y + s * 0.6f, z + s * 0.14f, s * 0.025f, s * 0.04f, s * 0.03f, c);
    mesh_set_detail(m, old);
}

/** Bed raised in a stone kerb, grass inside */
static void garden_bed(mesh *m, float x0, float z0, float x1, float z1, color_t kerb, unsigned int seed)
{
    mesh_box(m, x0, 0, z0, x1, 0.06f, z1, kerb, kerb);
    mesh_box(m, x0 + 0.04f, 0.06f, z0 + 0.04f, x1 - 0.04f, 0.075f, z1 - 0.04f, color_vary(0x4a6e2a, seed, 0.05f),
        color_vary(GRASS, seed, 0.05f));
}

static void statue(mesh *m, int size, unsigned int seed)
{
    float S = (float) size;
    color_t marble = color_vary(0xd8d0bc, seed, 0.02f);
    color_t shade = color_scale(marble, 0.86f);
    if (size == 1) {
        // as the game draws it: a big bust on a pedestal inside a round grass bed edged in tile
        mesh_box(m, 0.04f, 0, 0.04f, 0.96f, 0.03f, 0.96f, color_vary(0xcfc3a0, seed, 0.03f), color_vary(0xd8ccaa, seed, 0.03f));
        float rr[] = { 0.42f, 0.42f, 0.36f, 0.36f };
        float rh[] = { 0.03f, 0.08f, 0.08f, 0.03f };
        shape_lathe(m, 0.5f, 0, 0.5f, rr, rh, 4, 20, color_vary(0xa86048, seed + 1, 0.04f), 0);
        mesh_cylinder(m, 0.5f, 0.5f, 0.36f, 0.03f, 0.06f, 20, color_vary(GRASS, seed, 0.05f), color_vary(GRASS, seed, 0.05f));
        float top = pedestal(m, 0.5f, 0.5f, 0.03f, 0.17f, 0.17f, 0.5f, marble);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 3; k++) {
            mesh_box_c(m, 0.5f, 0.5f, 0.1f, 0.174f, 0.24f + k * 0.07f, 0.26f + k * 0.07f, shade, shade);
            mesh_box_c(m, 0.5f, 0.5f, 0.174f, 0.1f, 0.24f + k * 0.07f, 0.26f + k * 0.07f, shade, shade);
        }
        mesh_set_detail(m, old);
        bust(m, 0.5f, 0.5f, top, 0.7f, marble);
        return;
    }
    if (size == 2) {
        // a sandy garden square: the statue on a tall pedestal at the north-west, cypresses in beds to
        // the north and south-west, two flower beds to the east and south
        mesh_box(m, 0.04f, 0, 0.04f, 1.96f, 0.02f, 1.96f, color_vary(0xc8a084, seed, 0.03f), color_vary(0xc8a084, seed, 0.03f));
        mesh_box(m, 0.1f, 0.02f, 0.1f, 1.9f, 0.03f, 1.9f, color_vary(0xe0d0a8, seed + 1, 0.03f), color_vary(0xe0d0a8, seed + 1, 0.03f));
        color_t kerb = color_vary(0xc0b498, seed + 2, 0.03f);
        // the pedestal on two steps
        mesh_box_c(m, 0.32f, 0.78f, 0.26f, 0.26f, 0.03f, 0.08f, shade, marble);
        mesh_box_c(m, 0.32f, 0.78f, 0.22f, 0.22f, 0.08f, 0.13f, shade, marble);
        float top = pedestal(m, 0.32f, 0.78f, 0.13f, 0.15f, 0.15f, 0.48f, marble);
        int old = mesh_set_detail(m, 1);
        mesh_box_c(m, 0.32f, 0.78f, 0.1f, 0.154f, 0.26f, 0.48f, color_scale(marble, 0.7f), color_scale(marble, 0.7f));
        mesh_box_c(m, 0.32f, 0.78f, 0.154f, 0.1f, 0.26f, 0.48f, color_scale(marble, 0.7f), color_scale(marble, 0.7f));
        mesh_set_detail(m, old);
        statue_fig(m, 0.32f, 0.78f, top, 0.5f, marble, POSE_ORATOR, FACE_SOUTH, marble);
        // cypress beds
        garden_bed(m, 0.62f, 0.1f, 1.3f, 0.62f, kerb, seed + 3);
        cypress(m, 0.82f, 0.28f, 0.8f, seed + 4);
        cypress(m, 1.06f, 0.26f, 0.76f, seed + 5);
        bush(m, 1.14f, 0.48f, 0.1f, 0, seed + 6);
        bush(m, 0.76f, 0.5f, 0.09f, 0, seed + 7);
        garden_bed(m, 0.1f, 1.18f, 0.92f, 1.9f, kerb, seed + 8);
        cypress(m, 0.26f, 1.4f, 0.8f, seed + 9);
        cypress(m, 0.5f, 1.34f, 0.72f, seed + 10);
        bush(m, 0.7f, 1.6f, 0.11f, 0, seed + 11);
        bush(m, 0.42f, 1.7f, 0.1f, 0, seed + 12);
        // flower beds of many colours
        static const color_t COLS[4] = { FLOWER_RED, FLOWER_YELLOW, ROSE, 0x8a4ac8 };
        for (int k = 0; k < 2; k++) {
            float bx = k ? 1.36f : 1.12f, bz = k ? 0.6f : 1.36f;
            garden_bed(m, bx, bz, bx + 0.5f, bz + 0.5f, kerb, seed + 13 + (unsigned int) k);
            for (int c = 0; c < 4; c++) {
                flowers(m, bx + 0.25f, bz + 0.25f, 0.075f, 0.2f, COLS[c], seed + 20 + (unsigned int) (k * 4 + c), 16);
            }
        }
        return;
    }
    // large: a tall pedestal in a round pool on a cross of red brick, two statues of soldiers on
    // plinths to the south, cypresses at the north and east, rough stone ground round it
    mesh_box(m, 0.04f, 0, 0.04f, S - 0.04f, 0.02f, S - 0.04f, color_vary(0x8e8472, seed, 0.03f), color_vary(0x9a8e7a, seed, 0.03f));
    color_t brick = color_vary(0xc07a5a, seed + 1, 0.04f);
    color_t edge = color_vary(0xc4b89c, seed + 2, 0.03f);
    mesh_box(m, 0.15f, 0.02f, 1.1f, 2.85f, 0.035f, 1.9f, edge, brick);
    mesh_box(m, 1.1f, 0.02f, 0.15f, 1.9f, 0.035f, 2.85f, edge, brick);
    int old = mesh_set_detail(m, 1);
    for (int i = 1; i < 12; i++) {
        float t = 0.15f + 2.7f * i / 12;
        mesh_quad(m, v3(t - 0.004f, 0.037f, 1.1f), v3(t - 0.004f, 0.037f, 1.9f), v3(t + 0.004f, 0.037f, 1.9f),
            v3(t + 0.004f, 0.037f, 1.1f), color_scale(brick, 0.85f));
    }
    mesh_set_detail(m, old);
    // the pool
    float pr[] = { 0.8f, 0.8f, 0.72f, 0.72f };
    float ph[] = { 0.035f, 0.16f, 0.16f, 0.06f };
    shape_lathe(m, 1.5f, 0, 1.5f, pr, ph, 4, 24, marble, 0);
    mesh_cylinder(m, 1.5f, 1.5f, 0.72f, 0.035f, 0.11f, 24, color_vary(0x3a9aa8, seed + 3, 0.04f),
        color_vary(0x3a9aa8, seed + 3, 0.04f));
    // the pedestal: base, a tall die with a carved head on each face, cornice and a low cap
    mesh_box_c(m, 1.5f, 1.5f, 0.34f, 0.34f, 0.0f, 0.2f, shade, marble);
    mesh_box_c(m, 1.5f, 1.5f, 0.28f, 0.28f, 0.2f, 0.86f, marble, marble);
    mesh_box_c(m, 1.5f, 1.5f, 0.32f, 0.32f, 0.86f, 0.94f, shade, marble);
    mesh_pyramid(m, 1.2f, 1.2f, 1.8f, 1.8f, 0.94f, 0.12f, color_scale(marble, 1.03f));
    old = mesh_set_detail(m, 1);
    for (int k = 0; k < 4; k++) {
        float fx = FACE_X[k], fz = FACE_Z[k];
        float px = 1.5f + fx * 0.285f, pz = 1.5f + fz * 0.285f;
        mesh_box_c(m, px, pz, fabsf(fz) * 0.2f + 0.006f, fabsf(fx) * 0.2f + 0.006f, 0.36f, 0.76f,
            color_scale(marble, 0.84f), marble);
        mesh_blob(m, px + fx * 0.01f, 0.58f, pz + fz * 0.01f, fabsf(fz) * 0.08f + 0.02f, 0.1f, fabsf(fx) * 0.08f + 0.02f,
            color_scale(marble, 0.92f));
    }
    mesh_set_detail(m, old);
    // two soldiers on plinths
    for (int k = 0; k < 2; k++) {
        float x = k ? 2.05f : 0.62f, z = k ? 2.55f : 2.5f;
        mesh_box_c(m, x, z, 0.22f, 0.22f, 0.0f, 0.3f, marble, color_scale(marble, 1.03f));
        mesh_box_c(m, x, z, 0.24f, 0.24f, 0.26f, 0.3f, shade, marble);
        statue_fig(m, x, z, 0.3f, 0.58f, marble, POSE_SPEAR, FACE_SOUTH, marble);
    }
    // cypresses
    cypress(m, 0.32f, 0.66f, 0.95f, seed + 5);
    cypress(m, 0.5f, 0.42f, 1.0f, seed + 6);
    cypress(m, 0.78f, 0.22f, 0.95f, seed + 7);
    cypress(m, 2.5f, 0.6f, 0.9f, seed + 8);
    cypress(m, 2.62f, 0.78f, 0.85f, seed + 9);
}

// ---------------------------------------------------------------------------------------------
// Triumphal arch (passage along z)

/** Wall over a round-arched opening xa..xb (passage along z), from the springing ys up to ytop */
static void arched_span(mesh *m, float xa, float xb, float ys, float ytop, float z0, float z1, color_t c,
    color_t soffit)
{
    const int segments = 8;
    float r = (xb - xa) / 2, cx = (xa + xb) / 2;
    float zm = (z0 + z1) / 2;
    for (int i = 0; i < segments; i++) {
        float a0 = (float) (M_PI - M_PI * i / segments), a1 = (float) (M_PI - M_PI * (i + 1) / segments);
        float sa = cx + r * cosf(a0), sb = cx + r * cosf(a1);
        float ya = ys + r * sinf(a0), yb = ys + r * sinf(a1);
        for (int side = 0; side < 2; side++) {
            float z = side ? z1 : z0;
            vec3 in = v3(cx, (ys + ytop) / 2, side ? z - 1 : z + 1);
            mesh_quad_out(m, v3(sa, ya, z), v3(sb, yb, z), v3(sb, ytop, z), v3(sa, ytop, z), in, c);
        }
        float am = (a0 + a1) / 2;
        vec3 out = v3(cx + (r + 1) * cosf(am), ys + (r + 1) * sinf(am), zm);
        mesh_quad_out(m, v3(sa, ya, z0), v3(sb, yb, z0), v3(sb, yb, z1), v3(sa, ya, z1), out, soffit);
    }
    // end faces
    mesh_quad_out(m, v3(xa, ys, z0), v3(xa, ys, z1), v3(xa, ytop, z1), v3(xa, ytop, z0), v3(cx, ytop, zm), c);
    mesh_quad_out(m, v3(xb, ys, z0), v3(xb, ys, z1), v3(xb, ytop, z1), v3(xb, ytop, z0), v3(cx, ytop, zm), c);
    mesh_flat(m, xa, z0, xb, z1, ytop, c);
}

static void triumphal_arch(mesh *m, unsigned int seed)
{
    // as the game draws it: one deep block of weathered marble with a single tall arch, columns
    // beside the arch, a plain attic with blocks at its corners
    color_t marble = color_vary(0xd6cdb8, seed, 0.02f);
    color_t shade = color_scale(marble, 0.86f);
    color_t soffit = color_scale(marble, 0.62f);
    color_t base = color_vary(0x9a9282, seed + 1, 0.03f);
    const float x0 = 0.45f, x1 = 2.55f, z0 = 0.55f, z1 = 2.45f;
    const float xa = 0.86f, xb = 2.14f, ys = 0.86f, top = 1.8f, attic = 2.1f;
    mesh_flat(m, 0.06f, 0.06f, 2.94f, 2.94f, 0.004f, color_vary(PAVING, seed, 0.04f));
    // the piers on a dark plinth
    for (int k = 0; k < 2; k++) {
        float pa = k ? xb : x0, pb = k ? x1 : xa;
        mesh_box(m, pa - 0.02f, 0, z0 - 0.02f, pb + 0.02f, 0.22f, z1 + 0.02f, base, base);
        mesh_box(m, pa - 0.03f, 0.22f, z0 - 0.03f, pb + 0.03f, 0.26f, z1 + 0.03f, shade, marble);
        mesh_box(m, pa, 0.26f, z0, pb, top, z1, marble, marble);
    }
    // the arch and the vault through the block
    arched_span(m, xa, xb, ys, top, z0, z1, marble, soffit);
    mesh_box(m, xa - 0.001f, 0.0f, z0 + 0.02f, xb + 0.001f, 0.004f, z1 - 0.02f, PAVING, color_vary(PAVING, seed + 2, 0.05f));
    int old = mesh_set_detail(m, 1);
    // coffers in the vault
    for (int i = 1; i < 5; i++) {
        float z = z0 + (z1 - z0) * i / 5;
        for (int j = 0; j < 8; j++) {
            float a0 = (float) (M_PI * j / 8), a1 = (float) (M_PI * (j + 1) / 8);
            float r = (xb - xa) / 2 - 0.005f, cx = (xa + xb) / 2;
            beam(m, v3(cx + r * cosf(a0), ys + r * sinf(a0), z), v3(cx + r * cosf(a1), ys + r * sinf(a1), z), 0.018f,
                shade);
        }
    }
    mesh_set_detail(m, old);
    // on both arch faces: archivolt, keystone, imposts and pairs of engaged columns
    for (int side = 0; side < 2; side++) {
        float z = side ? z1 : z0;
        float d = side ? 1.0f : -1.0f;
        float r = (xb - xa) / 2, cx = (xa + xb) / 2;
        for (int i = 0; i < 8; i++) {
            float a0 = (float) (M_PI * i / 8), a1 = (float) (M_PI * (i + 1) / 8);
            beam(m, v3(cx + (r + 0.035f) * cosf(a0), ys + (r + 0.035f) * sinf(a0), z + d * 0.01f),
                v3(cx + (r + 0.035f) * cosf(a1), ys + (r + 0.035f) * sinf(a1), z + d * 0.01f), 0.03f, shade);
        }
        mesh_box(m, cx - 0.05f, ys + r - 0.01f, fminf(z, z + d * 0.03f), cx + 0.05f, ys + r + 0.12f,
            fmaxf(z, z + d * 0.03f), shade, marble);
        mesh_box(m, xa - 0.04f, ys - 0.05f, fminf(z, z + d * 0.02f), xa + 0.005f, ys, fmaxf(z, z + d * 0.02f), shade, marble);
        mesh_box(m, xb - 0.005f, ys - 0.05f, fminf(z, z + d * 0.02f), xb + 0.04f, ys, fmaxf(z, z + d * 0.02f), shade, marble);
        static const float CX[4] = { 0.56f, 0.76f, 2.24f, 2.44f };
        for (int i = 0; i < 4; i++) {
            float zc = z + d * 0.055f;
            pedestal(m, CX[i], zc, 0.0f, 0.06f, 0.05f, 0.3f, base);
            column(m, CX[i], zc, 0.3f, top - 0.18f, 0.04f, COL_CORINTHIAN, marble);
            mesh_box_c(m, CX[i], zc, 0.06f, 0.05f, top - 0.18f, top, marble, marble);
        }
    }
    // relief panels on the ends of the block
    old = mesh_set_detail(m, 1);
    for (int k = 0; k < 2; k++) {
        float x = k ? x1 : x0, d = k ? 1.0f : -1.0f;
        mesh_box(m, fminf(x, x + d * 0.012f), 0.45f, z0 + 0.35f, fmaxf(x, x + d * 0.012f), 1.1f, z1 - 0.35f,
            color_scale(marble, 0.9f), marble);
        for (int f = 0; f < 3; f++) {
            mesh_blob(m, x + d * 0.016f, 0.72f, z0 + 0.6f + f * 0.35f, 0.01f, 0.16f, 0.05f, color_scale(marble, 0.8f));
        }
    }
    mesh_set_detail(m, old);
    // entablature, cornice, the attic and its corner blocks
    mesh_box(m, x0 - 0.02f, top - 0.14f, z0 - 0.09f, x1 + 0.02f, top, z1 + 0.09f, marble, marble);
    shape_cornice(m, x0 - 0.02f, z0 - 0.09f, x1 + 0.02f, z1 + 0.09f, top - 0.04f, 0.05f, 0.03f, shade);
    mesh_box(m, x0 + 0.02f, top + 0.01f, z0 - 0.02f, x1 - 0.02f, attic, z1 + 0.02f, marble, color_scale(marble, 1.04f));
    shape_cornice(m, x0 + 0.02f, z0 - 0.02f, x1 - 0.02f, z1 + 0.02f, attic - 0.05f, 0.05f, 0.03f, shade);
    for (int k = 0; k < 4; k++) {
        float cx = (k & 1) ? x1 - 0.1f : x0 + 0.1f, cz = (k & 2) ? z1 - 0.06f : z0 + 0.06f;
        mesh_box_c(m, cx, cz, 0.09f, 0.09f, attic, attic + 0.06f, shade, marble);
    }
    old = mesh_set_detail(m, 1);
    for (int side = 0; side < 2; side++) {
        float z = side ? z1 + 0.02f : z0 - 0.02f, d = side ? 1.0f : -1.0f;
        mesh_box(m, 0.9f, top + 0.06f, fminf(z, z + d * 0.014f), 2.1f, attic - 0.08f, fmaxf(z, z + d * 0.014f),
            shade, marble);
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Governor's house, villa and palace

/**
 * Roof around a courtyard: outer eaves on the rectangle o*, inner eaves on i*, ridge half way.
 * The inner eaves hang lower (y_in) over the columns of the peristyle.
 */
static void ring_roof(mesh *m, float ox0, float oz0, float ox1, float oz1, float ix0, float iz0, float ix1, float iz1,
    float y_out, float y_ridge, float y_in, color_t roof)
{
    float rx0 = (ox0 + ix0) / 2, rz0 = (oz0 + iz0) / 2, rx1 = (ox1 + ix1) / 2, rz1 = (oz1 + iz1) / 2;
    vec3 O[4] = { v3(ox0, y_out, oz0), v3(ox1, y_out, oz0), v3(ox1, y_out, oz1), v3(ox0, y_out, oz1) };
    vec3 R[4] = { v3(rx0, y_ridge, rz0), v3(rx1, y_ridge, rz0), v3(rx1, y_ridge, rz1), v3(rx0, y_ridge, rz1) };
    vec3 I[4] = { v3(ix0, y_in, iz0), v3(ix1, y_in, iz0), v3(ix1, y_in, iz1), v3(ix0, y_in, iz1) };
    color_t under = color_scale(roof, 0.6f);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        vec3 rm = v3_scale(v3_add(R[i], R[j]), 0.5f);
        vec3 below = v3_add(rm, v3(0, -1, 0));
        mesh_quad_out(m, O[i], O[j], R[j], R[i], below, roof);
        mesh_quad_out(m, R[i], R[j], I[j], I[i], below, roof);
        // underside of the inner eaves, seen from the courtyard
        vec3 Ii = v3_add(I[i], v3(0, -0.015f, 0)), Ij = v3_add(I[j], v3(0, -0.015f, 0));
        vec3 Ri = v3_add(R[i], v3(0, -0.04f, 0)), Rj = v3_add(R[j], v3(0, -0.04f, 0));
        mesh_quad_out(m, Ri, Rj, Ij, Ii, v3_add(rm, v3(0, 1, 0)), under);
    }
    int old = mesh_set_detail(m, 1);
    color_t ridge = color_scale(roof, 0.82f);
    mesh_box(m, rx0 - 0.015f, y_ridge - 0.008f, rz0 - 0.015f, rx1 + 0.015f, y_ridge + 0.014f, rz0 + 0.015f, ridge, ridge);
    mesh_box(m, rx0 - 0.015f, y_ridge - 0.008f, rz1 - 0.015f, rx1 + 0.015f, y_ridge + 0.014f, rz1 + 0.015f, ridge, ridge);
    mesh_box(m, rx0 - 0.015f, y_ridge - 0.008f, rz0, rx0 + 0.015f, y_ridge + 0.014f, rz1, ridge, ridge);
    mesh_box(m, rx1 - 0.015f, y_ridge - 0.008f, rz0, rx1 + 0.015f, y_ridge + 0.014f, rz1, ridge, ridge);
    mesh_set_detail(m, old);
}

/** Small temple front (columns and pediment) on a wall facing +z, centred on x */
static void portico(mesh *m, float x, float z_wall, float y, float width, float depth, float col_h, int cols,
    float col_r, color_t marble, color_t roof, int style)
{
    float x0 = x - width / 2, x1 = x + width / 2;
    float zc = z_wall + depth - col_r * 1.4f;
    colonnade(m, x0 + col_r * 1.4f, zc, x1 - col_r * 1.4f, zc, cols, y, y + col_h, col_r, style, marble);
    mesh_quad_out(m, v3(x0, y + col_h - 0.002f, z_wall), v3(x1, y + col_h - 0.002f, z_wall),
        v3(x1, y + col_h - 0.002f, z_wall + depth), v3(x0, y + col_h - 0.002f, z_wall + depth),
        v3(x, y + col_h + 1, z_wall + depth / 2), color_scale(marble, 0.8f));
    shape_temple_roof(m, x0, z_wall - 0.03f, x1, z_wall + depth, y + col_h, fminf(0.2f, width * 0.3f), 1, roof, marble);
}

static void garden_tree(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(LEAF, seed, 0.1f);
    beam(m, v3(x, 0, z), v3(x + (rnd(seed, 1) - 0.5f) * 0.03f, 0.2f * s, z), 0.016f * s, WOOD_DARK);
    mesh_blob(m, x, 0.25f * s, z, 0.12f * s, 0.09f * s, 0.12f * s, leaf);
    int old = mesh_set_detail(m, 1);
    float a = rnd(seed, 2) * 6.28f;
    mesh_blob(m, x + cosf(a) * 0.06f * s, 0.3f * s, z + sinf(a) * 0.06f * s, 0.08f * s, 0.07f * s, 0.08f * s,
        color_scale(leaf, 1.1f));
    mesh_set_detail(m, old);
}

/** Clipped conical shrub for formal gardens */
static void topiary(mesh *m, float x, float z, float h, unsigned int seed)
{
    color_t leaf = color_vary(LEAF_DARK, seed, 0.08f);
    mesh_box_c(m, x, z, 0.02f, 0.02f, 0, 0.04f, CLAY, CLAY);
    mesh_cone(m, x, z, h * 0.28f, 0.04f, h, 6, leaf);
}

/** Small rounded shrub with a few flowers */
static void shrub(mesh *m, float x, float z, float y, float r, color_t flower, unsigned int seed)
{
    mesh_blob(m, x, y + r * 0.7f, z, r, r * 0.75f, r, color_vary(LEAF, seed, 0.1f));
    if (flower) {
        flowers(m, x, z, y + r * 1.25f, r * 0.6f, flower, seed, 3);
    }
}

static void domus(mesh *m, int size, int level, unsigned int seed)
{
    float S = (float) size;
    color_t wall = color_vary(level ? PLASTER : PLASTER_WARM, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    color_t marble = MARBLE;
    color_t socle = STONE;
    float ox0, oz0, ox1, oz1, ix0, iz0, ix1, iz1, wh, spacing;
    switch (level) {
        case 0:
            ox0 = 0.12f; oz0 = 0.12f; ox1 = 2.38f; oz1 = 2.0f;
            ix0 = 0.68f; iz0 = 0.64f; ix1 = 1.82f; iz1 = 1.48f; wh = 0.44f; spacing = 0.3f;
            break;
        case 1:
            ox0 = 0.12f; oz0 = 0.12f; ox1 = 2.95f; oz1 = 2.6f;
            ix0 = 0.74f; iz0 = 0.8f; ix1 = 2.33f; iz1 = 2.0f; wh = 0.44f; spacing = 0.34f;
            break;
        default:
            ox0 = 0.15f; oz0 = 0.15f; ox1 = 3.75f; oz1 = 3.2f;
            ix0 = 0.82f; iz0 = 0.92f; ix1 = 3.08f; iz1 = 2.55f; wh = 0.46f; spacing = 0.42f;
            break;
    }
    // grounds
    mesh_flat(m, INSET, INSET, S - INSET, S - INSET, 0.005f, color_vary(GRASS, seed + 2, 0.04f));
    // wings around the courtyard
    mesh_box(m, ox0 - 0.012f, 0, oz0 - 0.012f, ox1 + 0.012f, 0.06f, oz1 + 0.012f, socle, socle);
    mesh_box(m, ox0, 0.06f, oz0, ox1, wh, iz0, wall, wall);
    mesh_box(m, ox0, 0.06f, iz1, ox1, wh, oz1, wall, wall);
    mesh_box(m, ox0, 0.06f, iz0, ix0, wh, iz1, wall, wall);
    mesh_box(m, ix1, 0.06f, iz0, ox1, wh, iz1, wall, wall);
    // courtyard: peristyle garden
    float pin = 0.12f; // depth of the covered walk
    float px0 = ix0 + pin, pz0 = iz0 + pin, px1 = ix1 - pin, pz1 = iz1 - pin;
    mesh_flat(m, ix0, iz0, ix1, iz1, 0.04f, MARBLE_SHADE);
    mesh_box(m, px0, 0.0f, pz0, px1, 0.06f, pz1, MARBLE_SHADE, color_vary(GRASS, seed + 3, 0.05f));
    float ye = wh - 0.1f;
    int nx = (int) ((px1 - px0) / spacing) + 1, nz = (int) ((pz1 - pz0) / spacing) + 1;
    color_t colc = level ? marble : color_vary(PLASTER, seed, 0.02f);
    for (int i = 0; i < nx; i++) {
        float x = px0 + (px1 - px0) * i / (nx - 1);
        for (int side = 0; side < 2; side++) {
            float z = side ? pz1 : pz0;
            if (level) {
                column(m, x, z, 0.06f, ye, 0.02f, COL_TUSCAN, colc);
            } else {
                mesh_box_c(m, x, z, 0.022f, 0.022f, 0.06f, ye, color_scale(colc, 0.92f), colc);
            }
        }
    }
    for (int i = 1; i < nz - 1; i++) {
        float z = pz0 + (pz1 - pz0) * i / (nz - 1);
        for (int side = 0; side < 2; side++) {
            float x = side ? px1 : px0;
            if (level) {
                column(m, x, z, 0.06f, ye, 0.02f, COL_TUSCAN, colc);
            } else {
                mesh_box_c(m, x, z, 0.022f, 0.022f, 0.06f, ye, color_scale(colc, 0.92f), colc);
            }
        }
    }
    shape_low_wall(m, px0 - 0.025f, pz0 - 0.025f, px1 + 0.025f, pz1 + 0.025f, ye, 0.03f, 0.05f, colc);
    ring_roof(m, ox0 - 0.04f, oz0 - 0.04f, ox1 + 0.04f, oz1 + 0.04f, px0 - 0.03f, pz0 - 0.03f, px1 + 0.03f, pz1 + 0.03f,
        wh - 0.015f, wh + 0.22f, ye + 0.025f, roof);
    // doors onto the walk
    float gx = (px0 + px1) / 2, gz = (pz0 + pz1) / 2;
    door(m, gx, iz1, 0.04f, 0.08f, 0.18f, FACE_NORTH, marble, WOOD_DARK);
    if (level == 0) {
        door(m, gx, iz0, 0.04f, 0.08f, 0.18f, FACE_SOUTH, marble, WOOD_DARK);
    }
    // pool and fountain in the garden
    float pw2 = level == 2 ? 0.3f : 0.18f;
    shape_pool(m, gx - pw2, gz - 0.12f, gx + pw2, gz + 0.12f, 0.06f, 0.04f, marble, WATER);
    int old = mesh_set_detail(m, 1);
    mesh_cylinder(m, gx, gz, 0.02f, 0.06f, 0.16f, 6, marble, marble);
    mesh_cone(m, gx, gz, 0.03f, 0.16f, 0.2f, 6, 0x9cc4e0);
    mesh_set_detail(m, old);
    for (int i = 0; i < 4; i += level ? 3 : 1) {
        float bx = (i & 1) ? px1 - 0.09f : px0 + 0.09f, bz = (i & 2) ? pz1 - 0.09f : pz0 + 0.09f;
        shrub(m, bx, bz, 0.06f, 0.055f, (i & 1) ? ROSE : FLOWER_YELLOW, seed + (unsigned int) i);
    }
    // outer windows
    float wsp = level ? 0.5f : 0.42f;
    box_windows(m, ox0, oz0, ox1, oz1, 0.2f, 0.06f, 0.11f, wsp, FACES_EAST | FACES_WEST | FACES_NORTH, 0,
        MARBLE_SHADE);
    // the front: windows either side of the entrance portico
    float ex = (ox0 + ox1) / 2;
    float pw = level == 2 ? 0.95f : 0.72f;
    int nf = (int) ((ox1 - ox0) / wsp);
    for (int i = 0; i < nf; i++) {
        float x = ox0 + (ox1 - ox0) * (i + 0.5f) / nf;
        if (fabsf(x - ex) > pw / 2 + 0.06f) {
            window(m, x, oz1, 0.2f, 0.06f, 0.11f, FACE_SOUTH, 0, MARBLE_SHADE);
        }
    }
    float steps_h = 0.06f;
    shape_stairs(m, ex - pw / 2, oz1, ex + pw / 2, oz1 + 0.34f, 0, steps_h, FACE_SOUTH, 2, MARBLE_SHADE);
    door(m, ex, oz1, steps_h, 0.12f, 0.24f, FACE_SOUTH, marble, BRONZE_DOOR);
    portico(m, ex, oz1, steps_h, pw, 0.3f, wh - steps_h + 0.02f, 4, 0.03f, marble, roof,
        level == 2 ? COL_IONIC : COL_DORIC);
    banner(m, ex - pw / 2 - 0.06f, oz1 + 0.3f, 0, 0.62f + 0.06f * level, PURPLE);
    banner(m, ex + pw / 2 + 0.06f, oz1 + 0.3f, 0, 0.62f + 0.06f * level, PURPLE);
    // upper storey on the rear wing for the villa and palace
    if (level >= 1) {
        float th = level == 2 ? 0.8f : 0.74f;
        float tz1 = iz0 - 0.02f;
        mesh_box(m, ox0 + 0.04f, wh - 0.05f, oz0 + 0.04f, ox1 - 0.04f, th, tz1, wall, wall);
        box_windows(m, ox0 + 0.04f, oz0 + 0.04f, ox1 - 0.04f, tz1, wh + 0.07f, 0.06f, 0.13f, 0.45f,
            FACES_NORTH | FACES_SOUTH, 0, MARBLE_SHADE);
        old = mesh_set_detail(m, 1);
        shape_cornice(m, ox0 + 0.04f, oz0 + 0.04f, ox1 - 0.04f, tz1, th - 0.03f, 0.03f, 0.015f, MARBLE_SHADE);
        mesh_set_detail(m, old);
        shape_roof(m, ox0 + 0.04f, oz0 + 0.04f, ox1 - 0.04f, tz1, th, 0.2f, SHAPE_ROOF_HIP, 0.05f, roof, wall);
        if (level == 2) {
            // pedimented hall front facing the courtyard
            portico(m, (ox0 + ox1) / 2, tz1, 0.04f, 1.0f, pin + 0.06f, th - 0.04f, 4, 0.034f, marble, roof,
                COL_TUSCAN);
        }
    }
    // gardens around the house
    float gx0 = ox1 + 0.1f;
    if (S - INSET - gx0 > 0.3f) {
        float gw = S - INSET - gx0;
        // long pool lined with trees
        float pz_0 = 0.3f, pz_1 = level == 0 ? oz1 - 0.2f : oz1 - 0.3f;
        shape_pool(m, gx0 + gw * 0.3f, pz_0, gx0 + gw * 0.7f, pz_1, 0, 0.05f, MARBLE_SHADE, WATER);
        int trees = 3;
        for (int i = 0; i < trees; i++) {
            float z = pz_0 + (pz_1 - pz_0) * (i + 0.5f) / trees;
            if (level == 0) {
                garden_tree(m, gx0 + gw * 0.12f, z, 1.0f, seed + (unsigned int) i);
                shrub(m, gx0 + gw * 0.86f, z, 0, 0.06f, FLOWER_RED, seed + 20u + (unsigned int) i);
            } else {
                cypress(m, gx0 + gw * 0.12f, z, 0.48f, seed + (unsigned int) i);
                topiary(m, gx0 + gw * 0.88f, z, 0.2f, seed + 9u + (unsigned int) i);
            }
        }
    }
    float fz0 = oz1 + 0.36f;
    if (S - INSET - fz0 > 0.3f) {
        float fz1 = S - INSET;
        float fzc = (fz0 + fz1) / 2;
        // gravel path to the door, hedged beds, a fountain and statues
        mesh_flat(m, ex - 0.12f, oz1, ex + 0.12f, fz1, 0.009f, color_vary(SAND, seed, 0.03f));
        if (level >= 1) {
            mesh_flat(m, INSET, fzc - 0.1f, S - INSET, fzc + 0.1f, 0.009f, color_vary(SAND, seed, 0.03f));
            fountain_basin(m, ex, fzc, 0.24f + 0.04f * level, 0.07f, MARBLE_SHADE);
            if (level == 2) {
                statue_fig(m, ex, fzc, 0.06f, 0.24f, BRONZE, POSE_ORATOR, FACE_SOUTH, GOLD);
            } else {
                mesh_cylinder(m, ex, fzc, 0.025f, 0.03f, 0.14f, 6, marble, marble);
                old = mesh_set_detail(m, 1);
                mesh_cone(m, ex, fzc, 0.05f, 0.14f, 0.2f, 6, 0x9cc4e0);
                mesh_set_detail(m, old);
            }
            for (int k = 0; k < 2; k++) {
                float x0 = k ? ex + 0.45f : INSET + 0.1f, x1 = k ? S - INSET - 0.1f : ex - 0.45f;
                float z0 = fz0 + 0.04f, z1 = fz1 - 0.04f;
                if (z1 - z0 < 0.1f || x1 - x0 < 0.1f) {
                    continue;
                }
                // one bed each side, crossed by the path
                shape_low_wall(m, x0, z0, x1, fzc - 0.12f, 0, 0.05f, 0.035f, color_vary(LEAF_DARK, seed, 0.05f));
                shape_low_wall(m, x0, fzc + 0.12f, x1, z1, 0, 0.05f, 0.035f, color_vary(LEAF_DARK, seed, 0.05f));
                flowers(m, (x0 + x1) / 2, (z0 + fzc) / 2, 0.006f, fminf(x1 - x0, fzc - z0) * 0.35f,
                    k ? ROSE : FLOWER_YELLOW, seed + (unsigned int) k, 3);
                flowers(m, (x0 + x1) / 2, (fzc + z1) / 2, 0.006f, fminf(x1 - x0, z1 - fzc) * 0.35f,
                    k ? FLOWER_RED : ROSE, seed + 5u + (unsigned int) k, 3);
                // clipped shrubs along the path
                for (int t = 0; t < 2; t++) {
                    float tx = x0 + (x1 - x0) * (t + 0.5f) / 2;
                    topiary(m, tx, fzc - 0.16f, 0.2f, seed + (unsigned int) (t + k * 3));
                    topiary(m, tx, fzc + 0.16f, 0.2f, seed + 7u + (unsigned int) (t + k * 3));
                }
            }
        } else {
            for (int k = 0; k < 2; k++) {
                float x = k ? ex + 0.55f : ex - 0.55f;
                garden_tree(m, x, fzc, 1.1f, seed + 30u + (unsigned int) k);
                shrub(m, x + (k ? 0.3f : -0.3f), fzc, 0, 0.07f, ROSE, seed + 40u + (unsigned int) k);
            }
        }
    }
    // flag of the governor
    banner(m, S - INSET - 0.12f, S - INSET - 0.12f, 0, 0.8f + 0.1f * level, PURPLE);
}

// ---------------------------------------------------------------------------------------------
// Senate

/** Low white balustrade with openwork panels from (x0, z0) to (x1, z1), along x or z */
static void balustrade(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c)
{
    float hx = fabsf(x1 - x0) > 0.01f ? 0 : 0.03f, hz = hx > 0 ? 0 : 0.03f;
    float lx = fminf(x0, x1), ux = fmaxf(x0, x1), lz = fminf(z0, z1), uz = fmaxf(z0, z1);
    mesh_box(m, lx - hx, 0, lz - hz, ux + hx, 0.05f, uz + hz, color_scale(c, 0.9f), c);
    mesh_box(m, lx - hx - 0.01f, h - 0.04f, lz - hz - 0.01f, ux + hx + 0.01f, h, uz + hz + 0.01f, color_scale(c, 0.9f), c);
    float len = (ux - lx) + (uz - lz);
    int n = (int) (len / 0.07f);
    for (int i = 0; i <= n; i++) {
        float t = (float) i / (n ? n : 1);
        float x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t;
        mesh_box_c(m, x, z, 0.012f, 0.012f, 0.05f, h - 0.04f, color_scale(c, 0.85f), c);
    }
}

/** White house block with a tiled roof: walls h high, roof of `type` rising `rise` */
static void palace_block(mesh *m, float x0, float z0, float x1, float z1, float h, shape_roof_type type, float rise,
    color_t wall, color_t roof)
{
    mesh_box(m, x0 - 0.02f, 0, z0 - 0.02f, x1 + 0.02f, 0.06f, z1 + 0.02f, color_scale(wall, 0.85f), wall);
    mesh_box(m, x0, 0.06f, z0, x1, h, z1, wall, wall);
    shape_roof(m, x0, z0, x1, z1, h, rise, type, 0.06f, roof, wall);
}

static void governors_palace(mesh *m, unsigned int seed)
{
    // as the game draws it: a tall white main house across the north with a round porch of columns
    // under a balcony, a long west wing with a glazed gallery on the court, a smaller east wing, a
    // pool and statues in the court, white balustrades with a gate, pink paving round the outside
    color_t wall = color_vary(0xece6d8, seed, 0.02f);
    color_t roof = color_vary(0xc4643e, seed + 1, 0.04f);
    color_t pink = color_vary(0xd49a92, seed + 2, 0.03f);
    color_t glass = color_vary(0x3e5a5e, seed + 3, 0.04f);
    mesh_box(m, 0.04f, 0, 0.04f, 4.96f, 0.02f, 4.96f, color_vary(0xd8c89c, seed + 4, 0.03f), color_vary(0xd8c89c, seed + 4, 0.03f));
    mesh_box(m, 0.1f, 0.02f, 0.1f, 4.9f, 0.03f, 4.9f, pink, pink);
    // the court: paving, lawn and the pool
    mesh_box(m, 1.15f, 0.02f, 1.5f, 4.6f, 0.035f, 4.1f, color_vary(0xd8ccb0, seed + 5, 0.03f), color_vary(0xd8ccb0, seed + 5, 0.03f));
    mesh_box(m, 2.3f, 0.02f, 2.75f, 4.5f, 0.045f, 4.0f, color_vary(0x5a7a32, seed + 6, 0.04f), color_vary(GRASS, seed + 6, 0.05f));
    mesh_box(m, 1.3f, 0.02f, 1.95f, 2.1f, 0.12f, 3.5f, wall, wall);
    mesh_box(m, 1.36f, 0.06f, 2.01f, 2.04f, 0.125f, 3.44f, color_vary(0x5a8ac8, seed + 7, 0.04f), color_vary(0x6a9ad8, seed + 7, 0.04f));
    // the west wing with its glazed gallery facing the court and an arched door at the south end
    palace_block(m, 0.3f, 0.55f, 1.12f, 4.0f, 0.66f, SHAPE_ROOF_GABLE_Z, 0.36f, wall, roof);
    mesh_box(m, 1.12f, 0.08f, 0.9f, 1.13f, 0.6f, 3.9f, glass, glass);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= 10; i++) {
        float z = 0.9f + 3.0f * i / 10;
        mesh_box_c(m, 1.14f, z, 0.015f, 0.025f, 0.08f, 0.62f, wall, wall);
    }
    mesh_set_detail(m, old);
    shape_door(m, 0.6f, 4.0f, 0.06f, 0.18f, 0.32f, FACE_SOUTH, 1, wall, 0x8a2a22);
    shape_window(m, 0.95f, 4.0f, 0.36f, 0.07f, 0.1f, FACE_SOUTH, 0, wall, 0);
    // the main house: two tall storeys, the roof along x
    palace_block(m, 1.12f, 0.15f, 3.62f, 1.45f, 1.12f, SHAPE_ROOF_GABLE_X, 0.5f, wall, roof);
    shape_windows_box(m, 1.12f, 0.15f, 3.62f, 1.45f, 0.25f, 2, 0.45f, 0.45f, FACES_SOUTH | FACES_EAST, wall, 0);
    // its curved gable over the porch
    mesh_box(m, 2.0f, 1.12f, 1.43f, 2.9f, 1.42f, 1.47f, wall, wall);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        float a0 = PI_F * i / 6, a1 = PI_F * (i + 1) / 6;
        beam(m, v3(2.45f - 0.45f * cosf(a0), 1.3f + 0.14f * sinf(a0), 1.475f),
            v3(2.45f - 0.45f * cosf(a1), 1.3f + 0.14f * sinf(a1), 1.475f), 0.04f, wall);
    }
    mesh_set_detail(m, old);
    // the round porch: steps, columns, the balcony with plants on top
    const float pcx = 2.45f, pcz = 1.45f;
    for (int k = 0; k < 3; k++) {
        shape_sector_block(m, pcx, pcz, 0.0f, 0.95f - 0.12f * k, 0.0f, PI_F, 0.0f, 0.05f + 0.05f * k, wall, wall);
    }
    for (int i = 0; i < 5; i++) {
        float a = PI_F * (0.1f + 0.8f * i / 4);
        column(m, pcx + 0.52f * cosf(a), pcz + 0.52f * sinf(a), 0.15f, 0.82f, 0.05f, COL_IONIC, wall);
    }
    shape_sector_block(m, pcx, pcz, 0.0f, 0.6f, 0.0f, PI_F, 0.82f, 0.9f, color_scale(wall, 0.9f), wall);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i <= 12; i++) {
        float a = PI_F * i / 12;
        mesh_box_c(m, pcx + 0.57f * cosf(a), pcz + 0.57f * sinf(a), 0.012f, 0.012f, 0.9f, 1.0f, wall, wall);
    }
    bush(m, pcx - 0.25f, pcz + 0.2f, 0.07f, 0, seed + 8);
    bush(m, pcx + 0.25f, pcz + 0.2f, 0.07f, 0, seed + 9);
    mesh_set_detail(m, old);
    // the east wing, its gable to the south with an arched door
    palace_block(m, 3.62f, 0.75f, 4.82f, 2.7f, 0.82f, SHAPE_ROOF_GABLE_Z, 0.42f, wall, roof);
    shape_door(m, 4.0f, 2.7f, 0.06f, 0.26f, 0.42f, FACE_SOUTH, 1, wall, 0x6a4a32);
    shape_window(m, 4.45f, 2.7f, 0.5f, 0.09f, 0.12f, FACE_SOUTH, 0, wall, 0);
    shape_windows_box(m, 3.62f, 0.75f, 4.82f, 2.7f, 0.45f, 1, 0.4f, 0.35f, FACES_EAST, wall, 0);
    // balustrades and the gate with statues on round pedestals
    balustrade(m, 1.12f, 4.12f, 2.35f, 4.12f, 0.26f, wall);
    balustrade(m, 3.15f, 4.12f, 4.66f, 4.12f, 0.26f, wall);
    balustrade(m, 4.66f, 2.7f, 4.66f, 4.12f, 0.26f, wall);
    for (int k = 0; k < 2; k++) {
        float x = k ? 3.05f : 2.45f;
        mesh_cylinder(m, x, 4.12f, 0.13f, 0.02f, 0.48f, 12, wall, wall);
        mesh_cylinder(m, x, 4.12f, 0.15f, 0.48f, 0.53f, 12, color_scale(wall, 0.9f), wall);
        statue_fig(m, x, 4.12f, 0.53f, 0.42f, wall, POSE_ORATOR, FACE_SOUTH, wall);
    }
    // statues by the pool, trees and potted plants
    statue_fig(m, 2.2f, 2.0f, 0.04f, 0.4f, wall, POSE_VENUS, FACE_SOUTH, wall);
    cypress(m, 3.3f, 2.9f, 0.8f, seed + 10);
    cypress(m, 3.05f, 3.6f, 0.6f, seed + 11);
    bush(m, 3.8f, 3.4f, 0.16f, 0, seed + 12);
    bush(m, 2.7f, 3.0f, 0.14f, 0, seed + 13);
    bush(m, 4.2f, 2.9f, 0.12f, ROSE, seed + 14);
    for (int i = 0; i < 4; i++) {
        float z = 4.3f + 0.17f * i, x = 0.55f + 0.18f * i;
        float pr[] = { 0.035f, 0.05f, 0.045f };
        float ph[] = { 0.03f, 0.1f, 0.11f };
        shape_lathe(m, x, 0, z, pr, ph, 3, 6, CLAY, 2);
        bush(m, x, z, 0.05f, 0, seed + 20 + (unsigned int) i);
    }
}

static void senate(mesh *m, unsigned int seed)
{
    // as the game draws it: a temple on a tall podium with a peristyle of white columns, a tiled
    // gable roof and a red pediment facing east; stairs on the south and east, a low terrace on the
    // west, bronze standards on a marble forecourt along the east, a bed of cypresses at the south-west
    color_t marble = color_vary(0xe4e0d8, seed, 0.02f);
    color_t shade = color_scale(marble, 0.86f);
    color_t pale = color_vary(0xd6e2e4, seed + 1, 0.02f);
    color_t roof = color_vary(0xc0603e, seed + 2, 0.04f);
    color_t cella = color_vary(0x98a8b0, seed + 3, 0.03f);
    mesh_box(m, 0.04f, 0, 0.04f, 4.96f, 0.02f, 4.96f, color_vary(0xa89c86, seed + 4, 0.03f), color_vary(0xb4a890, seed + 4, 0.03f));
    // marble forecourt along the east and the south
    mesh_box(m, 3.7f, 0.02f, 1.0f, 4.9f, 0.05f, 4.9f, shade, pale);
    mesh_box(m, 1.0f, 0.02f, 3.95f, 3.7f, 0.05f, 4.9f, shade, pale);
    int old = mesh_set_detail(m, 1);
    for (int i = 1; i < 6; i++) {
        float z = 1.0f + 3.9f * i / 6;
        mesh_box(m, 3.7f, 0.05f, z - 0.01f, 4.9f, 0.054f, z + 0.01f, color_scale(pale, 0.8f), color_scale(pale, 0.8f));
    }
    mesh_set_detail(m, old);
    // the low terrace on the west with its steps
    mesh_box(m, 0.32f, 0, 1.1f, 0.7f, 0.26f, 3.6f, shade, pale);
    shape_stairs(m, 0.1f, 1.4f, 0.32f, 2.2f, 0.0f, 0.26f, FACE_WEST, 4, marble);
    // the podium with a moulded foot and cornice
    const float px0 = 0.62f, px1 = 3.5f, pz0 = 0.8f, pz1 = 3.1f, ph = 0.56f;
    mesh_box(m, px0 - 0.05f, 0, pz0 - 0.05f, px1 + 0.05f, 0.08f, pz1 + 0.05f, shade, shade);
    mesh_box(m, px0, 0.08f, pz0, px1, ph - 0.05f, pz1, marble, marble);
    mesh_box(m, px0 - 0.04f, ph - 0.05f, pz0 - 0.04f, px1 + 0.04f, ph, pz1 + 0.04f, shade, marble);
    // stairs up the podium: a broad flight on the south, a narrower one on the east
    shape_stairs(m, 1.2f, pz1, 2.3f, 3.95f, 0.04f, ph, FACE_SOUTH, 8, marble);
    shape_stairs(m, px1, 0.9f, 4.1f, 1.7f, 0.04f, ph, FACE_EAST, 7, marble);
    // the cella and the ring of columns
    const float cx0 = px0 + 0.3f, cx1 = px1 - 0.45f, cz0 = pz0 + 0.3f, cz1 = pz1 - 0.3f;
    const float ct = ph + 1.12f;
    mesh_box(m, cx0, ph, cz0, cx1, ct, cz1, cella, cella);
    shape_door(m, cx1, (cz0 + cz1) / 2, ph, 0.36f, 0.62f, FACE_EAST, 0, shade, 0x3a4a52);
    const int nx = 9, nz = 6;
    for (int i = 0; i < nx; i++) {
        float x = px0 + 0.12f + (px1 - px0 - 0.24f) * i / (nx - 1);
        column(m, x, pz0 + 0.12f, ph, ct, 0.07f, COL_IONIC, marble);
        column(m, x, pz1 - 0.12f, ph, ct, 0.07f, COL_IONIC, marble);
    }
    for (int i = 1; i < nz - 1; i++) {
        float z = pz0 + 0.12f + (pz1 - pz0 - 0.24f) * i / (nz - 1);
        column(m, px0 + 0.12f, z, ph, ct, 0.07f, COL_IONIC, marble);
        column(m, px1 - 0.12f, z, ph, ct, 0.07f, COL_IONIC, marble);
    }
    // entablature with its blue and red bands
    const float ex0 = px0 + 0.02f, ex1 = px1 - 0.02f, ez0 = pz0 + 0.02f, ez1 = pz1 - 0.02f;
    mesh_box(m, ex0, ct, ez0, ex1, ct + 0.06f, ez1, shade, marble);
    mesh_box(m, ex0 - 0.005f, ct + 0.06f, ez0 - 0.005f, ex1 + 0.005f, ct + 0.09f, ez1 + 0.005f, 0x4a6aa0, marble);
    mesh_box(m, ex0, ct + 0.09f, ez0, ex1, ct + 0.12f, ez1, 0xa8302a, marble);
    mesh_box(m, ex0 - 0.03f, ct + 0.12f, ez0 - 0.03f, ex1 + 0.03f, ct + 0.17f, ez1 + 0.03f, shade, marble);
    // the gable roof along x with a red pediment on the east front
    const float ry = ct + 0.17f, rise = 0.6f;
    shape_roof(m, ex0, ez0, ex1, ez1, ry, rise, SHAPE_ROOF_GABLE_X, 0.06f, roof, marble);
    float zm = (ez0 + ez1) / 2;
    mesh_tri_out(m, v3(ex1 + 0.004f, ry + 0.03f, ez0 + 0.12f), v3(ex1 + 0.004f, ry + 0.03f, ez1 - 0.12f),
        v3(ex1 + 0.004f, ry + rise - 0.08f, zm), v3(ex1 - 1, ry + 0.2f, zm), 0xb8241c);
    old = mesh_set_detail(m, 1);
    mesh_blob(m, ex1 + 0.01f, ry + 0.2f, zm, 0.01f, 0.1f, 0.18f, GOLD);
    for (int k = 0; k < 2; k++) {
        float z = k ? ez1 + 0.04f : ez0 - 0.04f;
        statue_fig(m, ex1 + 0.04f, z, ry, 0.16f, BRONZE, POSE_PLAIN, FACE_EAST, BRONZE);
    }
    statue_fig(m, ex1 + 0.02f, zm, ry + rise, 0.18f, BRONZE, POSE_PLAIN, FACE_EAST, BRONZE);
    mesh_set_detail(m, old);
    // bronze standards on the forecourt
    for (int i = 0; i < 4; i++) {
        float z = 1.55f + 0.95f * i, x = 4.2f;
        mesh_box_c(m, x, z, 0.1f, 0.1f, 0.05f, 0.2f, shade, marble);
        beam(m, v3(x, 0.2f, z), v3(x, 1.35f, z), 0.03f, 0x8a6a3a);
        beam(m, v3(x, 1.32f, z - 0.14f), v3(x, 1.32f, z + 0.14f), 0.025f, 0x8a6a3a);
        mesh_blob(m, x, 1.4f, z, 0.03f, 0.05f, 0.03f, GOLD);
    }
    // the cypress bed
    float br[] = { 0.36f, 0.36f, 0.32f, 0.32f };
    float bh[] = { 0.02f, 0.07f, 0.07f, 0.02f };
    shape_lathe(m, 0.95f, 0, 4.35f, br, bh, 4, 16, 0xa85a44, 0);
    mesh_cylinder(m, 0.95f, 4.35f, 0.32f, 0.02f, 0.06f, 16, color_vary(GRASS, seed, 0.05f), color_vary(GRASS, seed, 0.05f));
    cypress(m, 0.85f, 4.3f, 0.9f, seed + 5);
    cypress(m, 1.08f, 4.42f, 0.8f, seed + 6);
}

// ---------------------------------------------------------------------------------------------
// Forum

/** Freestanding white arch on two thin piers from (x0, z0) to (x1, z1) */
static void open_arch(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c)
{
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    float tx = (x1 - x0) / len, tz = (z1 - z0) / len, r = len / 2 - 0.03f;
    mesh_box_c(m, x0 + tx * 0.03f, z0 + tz * 0.03f, 0.025f, 0.025f, 0, h, color_scale(c, 0.9f), c);
    mesh_box_c(m, x1 - tx * 0.03f, z1 - tz * 0.03f, 0.025f, 0.025f, 0, h, color_scale(c, 0.9f), c);
    float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
    for (int i = 0; i < 6; i++) {
        float a0 = PI_F * i / 6, a1 = PI_F * (i + 1) / 6;
        beam(m, v3(cx - tx * r * cosf(a0), h + r * sinf(a0), cz - tz * r * cosf(a0)),
            v3(cx - tx * r * cosf(a1), h + r * sinf(a1), cz - tz * r * cosf(a1)), 0.035f, c);
    }
}

/** Market table with goods on it, under a cloth canopy if canopy is not 0 */
static void forum_stall(mesh *m, float x, float z, float hw, float hd, color_t canopy, unsigned int seed)
{
    color_t wood = color_vary(WOOD, seed, 0.05f);
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 4; k++) {
        float px = x + ((k & 1) ? hw - 0.02f : -hw + 0.02f), pz = z + ((k & 2) ? hd - 0.02f : -hd + 0.02f);
        beam(m, v3(px, 0.02f, pz), v3(px, canopy ? 0.25f : 0.08f, pz), 0.016f, WOOD_DARK);
    }
    mesh_set_detail(m, old);
    mesh_box_c(m, x, z, hw, hd, 0.08f, 0.1f, WOOD_DARK, wood);
    static const color_t GOODS[5] = { 0x8a3a8a, 0x3a7a4a, 0x3a5aa8, 0xc8a03a, 0xa83a2a };
    int n = (int) (hw * 2 / 0.08f);
    for (int i = 0; i < n; i++) {
        float gx = x - hw + 0.05f + (2 * hw - 0.1f) * i / (n > 1 ? n - 1 : 1);
        mesh_box_c(m, gx, z, 0.025f, hd * 0.6f, 0.1f, 0.125f, GOODS[(seed + (unsigned int) i) % 5],
            color_scale(GOODS[(seed + (unsigned int) i) % 5], 1.15f));
    }
    if (canopy) {
        mesh_box_c(m, x, z, hw + 0.02f, hd + 0.02f, 0.25f, 0.265f, color_scale(canopy, 0.85f), canopy);
    }
}

static void forum(mesh *m, unsigned int seed)
{
    // as the game draws it: an open paved square with a mosaic, white arches along the north and
    // west sides, a red column with a golden eagle, two statues and market stalls
    color_t paving = color_vary(0xdccdb0, seed, 0.03f);
    color_t white = color_vary(0xe6ded0, seed + 1, 0.02f);
    mesh_box(m, 0.04f, 0, 0.04f, 1.96f, 0.025f, 1.96f, color_scale(paving, 0.85f), paving);
    // the mosaic: an eight-pointed star round a grey roundel
    const float mx = 1.04f, mz = 1.26f, y = 0.027f;
    vec3 center = v3(mx, y, mz);
    color_t pink = color_vary(0xc89c8c, seed + 2, 0.03f), grey = color_vary(0x8c9c98, seed + 3, 0.03f);
    for (int i = 0; i < 16; i++) {
        float a0 = 2 * PI_F * i / 16, a1 = 2 * PI_F * (i + 1) / 16;
        float r0 = (i & 1) ? 0.36f : 0.56f, r1 = (i & 1) ? 0.56f : 0.36f;
        mesh_tri_out(m, center, v3(mx + r0 * cosf(a0), y, mz + r0 * sinf(a0)), v3(mx + r1 * cosf(a1), y, mz + r1 * sinf(a1)),
            v3(mx, y - 1, mz), pink);
    }
    for (int i = 0; i < 16; i++) {
        float a0 = 2 * PI_F * i / 16, a1 = 2 * PI_F * (i + 1) / 16;
        mesh_tri_out(m, v3(mx, y + 0.002f, mz), v3(mx + 0.24f * cosf(a0), y + 0.002f, mz + 0.24f * sinf(a0)),
            v3(mx + 0.24f * cosf(a1), y + 0.002f, mz + 0.24f * sinf(a1)), v3(mx, y - 1, mz), grey);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float a = PI_F * i / 4;
        mesh_box_c(m, mx, mz, fabsf(cosf(a)) * 0.12f + 0.015f, fabsf(sinf(a)) * 0.12f + 0.015f, y + 0.002f, y + 0.004f,
            white, white);
    }
    mesh_set_detail(m, old);
    // the arches
    for (int i = 0; i < 4; i++) {
        open_arch(m, 0.12f, 1.82f - 0.42f * i, 0.12f, 1.82f - 0.42f * (i + 1), 0.36f, white);
        open_arch(m, 0.16f + 0.42f * i, 0.12f, 0.16f + 0.42f * (i + 1), 0.12f, 0.36f, white);
    }
    // the column with the eagle
    const float cx = 0.42f, cz = 0.68f;
    color_t bronze = color_vary(0x9a6a32, seed + 4, 0.04f);
    mesh_box_c(m, cx, cz, 0.13f, 0.13f, 0.025f, 0.1f, color_scale(bronze, 0.8f), bronze);
    mesh_box_c(m, cx, cz, 0.1f, 0.1f, 0.1f, 0.24f, bronze, bronze);
    mesh_cylinder(m, cx, cz, 0.055f, 0.24f, 1.4f, 10, color_vary(0xa8281e, seed + 5, 0.04f), 0);
    for (int k = 0; k < 4; k++) {
        mesh_cylinder(m, cx, cz, 0.062f, 0.4f + k * 0.28f, 0.43f + k * 0.28f, 10, GOLD, GOLD);
    }
    mesh_box_c(m, cx, cz, 0.08f, 0.08f, 1.4f, 1.46f, GOLD, GOLD);
    mesh_blob(m, cx, 1.55f, cz, 0.05f, 0.09f, 0.05f, GOLD);
    mesh_blob(m, cx, 1.67f, cz + 0.01f, 0.03f, 0.035f, 0.03f, GOLD);
    for (int sd = -1; sd <= 1; sd += 2) {
        vec3 root = v3(cx, 1.58f, cz);
        vec3 tip = v3(cx + sd * 0.2f, 1.78f, cz - 0.03f);
        vec3 back = v3(cx + sd * 0.14f, 1.56f, cz + 0.02f);
        mesh_tri_out(m, root, tip, back, v3(cx, 1.6f, cz + 1), GOLD);
        mesh_tri_out(m, root, tip, back, v3(cx, 1.6f, cz - 1), color_scale(GOLD, 0.85f));
    }
    // statues on plinths
    mesh_box_c(m, 0.14f, 1.74f, 0.1f, 0.1f, 0.025f, 0.16f, white, white);
    statue_fig(m, 0.14f, 1.74f, 0.16f, 0.42f, white, POSE_SPEAR, FACE_EAST, white);
    mesh_box_c(m, 1.42f, 0.28f, 0.1f, 0.1f, 0.025f, 0.16f, white, white);
    statue_fig(m, 1.42f, 0.28f, 0.16f, 0.42f, white, POSE_ORATOR, FACE_SOUTH, white);
    // market stalls
    forum_stall(m, 0.9f, 0.34f, 0.26f, 0.08f, 0, seed + 6);
    forum_stall(m, 1.68f, 0.5f, 0.08f, 0.26f, 0, seed + 7);
    forum_stall(m, 0.32f, 1.1f, 0.1f, 0.12f, 0xf0ece0, seed + 8);
    forum_stall(m, 1.06f, 0.6f, 0.12f, 0.1f, 0x9ad0d8, seed + 9);
    forum_stall(m, 1.62f, 1.06f, 0.12f, 0.1f, 0xd8a0a8, seed + 10);
    forum_stall(m, 1.52f, 1.64f, 0.12f, 0.1f, 0xf0ece0, seed + 11);
    forum_stall(m, 1.82f, 1.5f, 0.06f, 0.2f, 0, seed + 12);
}

int models_religion(mesh *out, const building *b)
{
    int size = b->size > 0 ? b->size : 1;
    unsigned int seed = hash((unsigned int) b->id * 7u + 3u);
    switch (b->type) {
        case BUILDING_SMALL_STATUE: statue(out, 1, seed); return MODEL_FIXED;
        case BUILDING_MEDIUM_STATUE: statue(out, 2, seed); return MODEL_FIXED;
        case BUILDING_LARGE_STATUE: statue(out, 3, seed); return MODEL_FIXED;
        case BUILDING_TRIUMPHAL_ARCH:
            triumphal_arch(out, seed);
            return MODEL_FIXED_TURNS + models_passage_turns(b);
        case BUILDING_SMALL_TEMPLE_CERES: case BUILDING_SMALL_TEMPLE_NEPTUNE:
        case BUILDING_SMALL_TEMPLE_MERCURY: case BUILDING_SMALL_TEMPLE_MARS:
        case BUILDING_SMALL_TEMPLE_VENUS:
            small_temple(out, god_of(b->type), seed);
            return MODEL_FIXED;
        case BUILDING_LARGE_TEMPLE_CERES: case BUILDING_LARGE_TEMPLE_NEPTUNE:
        case BUILDING_LARGE_TEMPLE_MERCURY: case BUILDING_LARGE_TEMPLE_MARS:
        case BUILDING_LARGE_TEMPLE_VENUS:
            temple(out, size, god_of(b->type), god_color(b->type), 1, seed);
            return MODEL_ROTATABLE;
        case BUILDING_ORACLE: oracle(out, seed); return MODEL_FIXED;
        case BUILDING_GOVERNORS_HOUSE: domus(out, size, 0, seed); return MODEL_ROTATABLE;
        case BUILDING_GOVERNORS_VILLA: domus(out, size, 1, seed); return MODEL_ROTATABLE;
        case BUILDING_GOVERNORS_PALACE: governors_palace(out, seed); return MODEL_FIXED;
        case BUILDING_SENATE_1_UNUSED:
        case BUILDING_SENATE:
            senate(out, seed); return MODEL_FIXED;
        case BUILDING_FORUM:
        case BUILDING_FORUM_2_UNUSED:
            forum(out, seed); return MODEL_FIXED;
        default:
            return -1;
    }
}
