// Temples, oracle, statues, triumphal arch, forum, senate and governor's houses

#include "models_internal.h"
#include "models_person.h"

#define PI_F 3.14159265f

enum { GOD_CERES, GOD_NEPTUNE, GOD_MERCURY, GOD_MARS, GOD_VENUS };
enum { COL_TUSCAN, COL_DORIC, COL_IONIC, COL_CORINTHIAN };
enum { POSE_ORATOR, POSE_SPEAR, POSE_TRIDENT, POSE_CADUCEUS, POSE_TORCH, POSE_VENUS, POSE_VICTORY, POSE_PLAIN };

#define FIRE 0xe0782a
#define BRONZE_DOOR 0x6e5233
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

/** Statue of height h, facing `face`, with the clothes and attributes of `pose` */
static void statue_fig(mesh *m, float x, float z, float y, float h, color_t c, int pose, int face, color_t accent)
{
    const float heading = person_heading(face);
#define FP(fw, up, sd) person_point(x, y, z, h, heading, v3(fw, up, sd))
    person_dress dress = PERSON_TOGA;
    person_head head = HEAD_CURLS;
    switch (pose) {
        case POSE_SPEAR: dress = PERSON_ARMOUR; head = HEAD_CREST; break;
        case POSE_TRIDENT: dress = PERSON_NYMPH; break;
        case POSE_CADUCEUS: dress = PERSON_LOIN; head = HEAD_CAP; break;
        case POSE_TORCH: dress = PERSON_ROBE; head = HEAD_VEIL; break;
        case POSE_VENUS: dress = PERSON_NYMPH; head = HEAD_BUN; break;
        case POSE_VICTORY: dress = PERSON_ROBE; head = HEAD_BUN; break;
        default: break;
    }
    int stone = accent == MARBLE_SHADE || accent == c;
    color_t gold = stone ? color_scale(c, 0.94f) : GOLD, wood = stone ? color_scale(c, 0.9f) : WOOD_DARK;
    person p = person_statue(dress, head, c);
    p.coarse = h < 0.3f;
    p.trim = stone ? c : accent;
    switch (pose) {
        case POSE_SPEAR:
            p.hand_r = v3(0.04f, 0.93f, 0.23f);
            p.hand_l = v3(0.11f, 0.52f, -0.19f);
            p.cape = 1;
            p.look = 0.3f;
            break;
        case POSE_TRIDENT:
            p.hand_r = v3(0.04f, 0.93f, 0.23f);
            p.hand_l = v3(0.02f, 0.5f, -0.17f);
            p.beard = 1;
            break;
        case POSE_CADUCEUS:
            p.hand_r = v3(0.2f, 0.54f, 0.15f);
            p.hand_l = v3(0.12f, 0.6f, -0.14f);
            p.foot_l = v3(-0.12f, 0.0f, -0.06f);
            p.cape = 1;
            break;
        case POSE_TORCH:
            p.hand_r = v3(0.05f, 1.0f, 0.18f);
            p.hand_l = v3(0.15f, 0.6f, -0.08f);
            break;
        case POSE_VENUS:
            p.hand_r = v3(0.11f, 0.7f, 0.02f);
            p.hand_l = v3(0.1f, 0.45f, -0.07f);
            p.tilt = 0.08f;
            p.look = -0.35f;
            break;
        case POSE_VICTORY:
            p.hand_r = v3(0.09f, 1.02f, 0.16f);
            p.hand_l = v3(0.1f, 0.5f, -0.15f);
            break;
        case POSE_PLAIN:
            p.hand_l = v3(0.04f, 0.47f, -0.17f);
            break;
        default: // orator
            p.hand_r = v3(0.24f, 0.8f, 0.2f);
            p.look = 0.25f;
            break;
    }
    person_joints j = person_build(m, x, y, z, h, heading, &p);
    int old = mesh_set_detail(m, 1);
    vec3 ahead = v3_sub(FP(1, 0, 0), FP(0, 0, 0));
    switch (pose) {
        case POSE_SPEAR:
            beam(m, FP(0.04f, 0.0f, 0.24f), FP(0.04f, 1.22f, 0.24f), h * 0.012f, wood);
            shape_lathe(m, FP(0.04f, 0, 0.24f).x, y + 1.2f * h, FP(0.04f, 0, 0.24f).z,
                (float[]) { h * 0.012f, h * 0.03f, h * 0.02f, 0 }, (float[]) { 0, h * 0.03f, h * 0.07f, h * 0.14f }, 4, 5, gold, 0);
            person_shield(m, FP(0.16f, 0.45f, -0.21f), v3_add(ahead, v3_scale(v3_sub(FP(0, 0, -1), FP(0, 0, 0)), 0.5f)), h * 0.17f,
                h * 0.17f, 0, stone ? color_scale(c, 0.95f) : accent, gold, gold);
            break;
        case POSE_TRIDENT:
            beam(m, FP(0.04f, 0.0f, 0.24f), FP(0.04f, 1.2f, 0.24f), h * 0.013f, gold);
            beam(m, FP(0.04f, 1.18f, 0.16f), FP(0.04f, 1.18f, 0.32f), h * 0.013f, gold);
            for (int i = -1; i <= 1; i++) {
                beam(m, FP(0.04f, 1.18f, 0.24f + i * 0.08f), FP(0.04f, i ? 1.3f : 1.34f, 0.24f + i * 0.08f), h * 0.012f, gold);
            }
            break;
        case POSE_CADUCEUS: {
            vec3 l = v3(0.13f, 0, -0.14f);
            vec3 top = FP(l.x, 0.98f, l.z);
            beam(m, FP(l.x, 0.4f, l.z), top, h * 0.011f, gold);
            mesh_blob(m, top.x, top.y, top.z, h * 0.025f, h * 0.025f, h * 0.025f, gold);
            // two snakes wound round the staff
            for (int s = 0; s < 2; s++) {
                vec3 last = FP(l.x, 0.66f, l.z);
                for (int i = 1; i <= 8; i++) {
                    float a = i * 1.3f + s * PI_F, r = 0.012f + 0.005f * i;
                    vec3 next = FP(l.x + r * sinf(a), 0.66f + 0.03f * i, l.z + r * cosf(a));
                    beam(m, last, next, h * 0.007f, gold);
                    last = next;
                }
            }
            for (int side = -1; side <= 1; side += 2) {
                vec3 tip = FP(l.x, 1.03f, l.z + side * 0.1f), low = FP(l.x, 0.93f, l.z + side * 0.04f);
                mesh_tri_out(m, top, tip, low, FP(0, 0.95f, l.z), gold);
                mesh_tri_out(m, top, tip, low, FP(0.3f, 0.95f, l.z), gold);
                // winged hat
                vec3 a = FP(0.01f, 0.93f, side * 0.055f), b = FP(-0.05f, 1.05f, side * 0.1f), d = FP(-0.08f, 0.92f, side * 0.075f);
                mesh_tri_out(m, a, b, d, FP(0, 0.95f, 0), accent);
                mesh_tri_out(m, a, b, d, FP(0, 0.95f, side * 0.3f), accent);
                // winged sandals
                vec3 f = side > 0 ? p.foot_r : p.foot_l;
                a = FP(f.x, f.y + 0.05f, f.z + side * 0.02f);
                b = FP(f.x - 0.08f, f.y + 0.12f, f.z + side * 0.05f);
                d = FP(f.x - 0.05f, f.y + 0.03f, f.z + side * 0.03f);
                mesh_tri_out(m, a, b, d, FP(0, 0.05f, 0), accent);
                mesh_tri_out(m, a, b, d, FP(0, 0.05f, side * 0.4f), accent);
            }
            mesh_blob(m, j.hand_r.x, j.hand_r.y - h * 0.04f, j.hand_r.z, h * 0.034f, h * 0.045f, h * 0.034f, gold);
            break;
        }
        case POSE_TORCH: {
            vec3 t = j.hand_r;
            beam(m, v3(t.x, t.y - h * 0.08f, t.z), v3(t.x, t.y + h * 0.1f, t.z), h * 0.017f, wood);
            mesh_cone(m, t.x, t.z, h * 0.04f, t.y + h * 0.1f, t.y + h * 0.22f, 6, stone ? c : FIRE);
            // horn of plenty: a curved horn with fruit in its mouth
            vec3 last = FP(0.12f, 0.42f, -0.02f);
            for (int i = 1; i <= 5; i++) {
                vec3 next = FP(0.12f + 0.02f * i, 0.42f + 0.05f * i, -0.02f - 0.028f * i);
                beam(m, last, next, h * (0.01f + 0.009f * i), gold);
                last = next;
            }
            for (int i = 0; i < 5; i++) {
                float a = 2 * PI_F * i / 5;
                mesh_blob(m, last.x + h * 0.03f * cosf(a), last.y + h * 0.03f, last.z + h * 0.03f * sinf(a), h * 0.024f,
                    h * 0.024f, h * 0.024f, stone ? c : (i & 1 ? 0xa83a4a : 0x7a9a3a));
            }
            break;
        }
        case POSE_VICTORY:
            // wings of three rows of feathers
            for (int side = -1; side <= 1; side += 2) {
                for (int i = 0; i < 6; i++) {
                    float t = i / 5.0f;
                    vec3 root = FP(-0.07f, 0.76f - 0.03f * i, side * 0.04f);
                    vec3 tip = FP(-0.2f + 0.05f * t, 1.2f - 0.72f * t, side * (0.34f - 0.12f * t));
                    vec3 low = FP(-0.17f + 0.03f * t, 1.02f - 0.66f * t, side * (0.28f - 0.12f * t));
                    color_t f = color_scale(accent, i & 1 ? 0.88f : 1.04f);
                    mesh_tri_out(m, root, tip, low, FP(0.6f, 0.8f, 0), f);
                    mesh_tri_out(m, root, tip, low, FP(-1.0f, 0.8f, 0), color_scale(f, 0.85f));
                }
            }
            // laurel wreath in the raised hand
            for (int i = 0; i < 10; i++) {
                float a = 2 * PI_F * i / 10, b = 2 * PI_F * (i + 1) / 10;
                vec3 up = v3(0, h * 0.06f, 0), sd = v3_scale(v3_sub(FP(0, 0, 1), FP(0, 0, 0)), 0.06f);
                vec3 mid = v3_add(j.hand_r, v3(0, h * 0.07f, 0));
                beam(m, v3_add(mid, v3_add(v3_scale(up, sinf(a)), v3_scale(sd, cosf(a)))),
                    v3_add(mid, v3_add(v3_scale(up, sinf(b)), v3_scale(sd, cosf(b)))), h * 0.012f, gold);
            }
            break;
        case POSE_ORATOR: {
            // a scroll in the left hand
            vec3 l = j.hand_l, d = v3_scale(ahead, 0.07f);
            beam(m, v3_sub(l, d), v3_add(l, d), h * 0.016f, color_scale(c, 1.05f));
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

static void acroterion(mesh *m, float x, float y, float z, float s, color_t c)
{
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x, z, s * 0.5f, s * 0.5f, y, y + s * 0.35f, MARBLE_SHADE, MARBLE);
    mesh_cone(m, x, z, s * 0.45f, y + s * 0.35f, y + s * 1.4f, 6, c);
    mesh_set_detail(m, old);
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

static void herm(mesh *m, float x, float z, float s)
{
    mesh_box_c(m, x, z, s * 0.07f, s * 0.06f, 0, s * 0.06f, MARBLE_SHADE, MARBLE_SHADE);
    mesh_box_c(m, x, z, s * 0.045f, s * 0.04f, s * 0.06f, s * 0.62f, MARBLE, MARBLE);
    mesh_box_c(m, x, z, s * 0.065f, s * 0.05f, s * 0.62f, s * 0.7f, MARBLE, MARBLE);
    mesh_blob(m, x, s * 0.79f, z, s * 0.05f, s * 0.065f, s * 0.05f, MARBLE);
}

/**
 * A small temple's shrine: four columns across the front with their middle at (fx, fz), the cella
 * `depth` behind them, stairs between two blocks before them. Built facing +z, then turned by
 * `angle`. With an apse the back is round.
 */
static void shrine(mesh *m, float fx, float fz, float angle, float width, float depth, color_t wall, color_t cella,
    color_t roof, int apse)
{
    int first = m->count;
    color_t shade = color_scale(wall, 0.88f);
    const float hw = width / 2, y_pod = 0.3f, y_top = 1.12f, y_ent = 1.19f, ridge = 1.4f, reach = 0.36f;
    float back = fz - depth, body = apse ? back + hw * 0.6f : back;
    // podium with a moulding at its foot and its top, the stairs and the blocks beside them
    mesh_box(m, fx - hw - 0.1f, 0.04f, body - 0.1f, fx + hw + 0.1f, 0.12f, fz + 0.06f, shade, wall);
    mesh_box(m, fx - hw - 0.06f, 0.12f, body - 0.06f, fx + hw + 0.06f, y_pod - 0.05f, fz + 0.04f, shade, wall);
    mesh_box(m, fx - hw - 0.09f, y_pod - 0.05f, body - 0.09f, fx + hw + 0.09f, y_pod, fz + 0.07f, shade, wall);
    for (int side = 0; side < 2; side++) {
        float x = side ? fx + hw - 0.03f : fx - hw - 0.09f;
        mesh_box(m, x, 0.04f, fz + 0.07f, x + 0.12f, y_pod - 0.1f, fz + reach, shade, wall);
        mesh_box(m, x - 0.01f, y_pod - 0.1f, fz + 0.07f, x + 0.13f, y_pod - 0.06f, fz + reach + 0.01f, shade, wall);
    }
    shape_stairs(m, fx - hw + 0.03f, fz + 0.07f, fx + hw - 0.03f, fz + reach, 0.04f, y_pod, FACE_SOUTH, 6, wall);
    // the cella behind the porch, a tall dark doorway
    float zp = fz - depth * 0.3f;
    mesh_box(m, fx - hw, y_pod, body, fx + hw, y_top, zp, cella, wall);
    wall_quad(m, fx, zp, FACE_SOUTH, -hw * 0.42f, hw * 0.42f, y_pod, y_top - 0.12f, 0.004f, 0x201c1a);
    wall_box(m, fx, zp, FACE_SOUTH, -hw * 0.5f, hw * 0.5f, y_top - 0.12f, y_top - 0.08f, 0, 0.02f, wall, wall);
    static const float CX[4] = { -0.88f, -0.42f, 0.42f, 0.88f };
    for (int i = 0; i < 4; i++) {
        column(m, fx + CX[i] * hw, fz - 0.03f, y_pod, y_top, 0.036f, COL_IONIC, wall);
    }
    for (int side = 0; side < 2; side++) {
        // the pilasters at the corners of the cella
        float x = side ? fx + hw - 0.05f : fx - hw - 0.008f;
        mesh_box(m, x, y_pod, zp - 0.05f, x + 0.058f, y_top, zp + 0.008f, wall, wall);
    }
    // entablature, tiled roof with pale edges
    mesh_box(m, fx - hw - 0.02f, y_top, body - 0.02f, fx + hw + 0.02f, y_ent, fz + 0.02f, shade, wall);
    shape_roof(m, fx - hw - 0.03f, body - 0.03f, fx + hw + 0.03f, fz + 0.03f, y_ent, ridge - y_ent, SHAPE_ROOF_GABLE_Z,
        0.03f, roof, color_scale(wall, 0.8f));
    if (apse) {
        // half a drum with half a cone on it
        const int n = 8;
        vec3 in = v3(fx, y_ent, body);
        for (int i = 0; i < n; i++) {
            float a0 = PI_F + PI_F * i / n, a1 = PI_F + PI_F * (i + 1) / n;
            float xa = fx + cosf(a0) * hw, za = body + sinf(a0) * hw * 0.6f;
            float xb = fx + cosf(a1) * hw, zb = body + sinf(a1) * hw * 0.6f;
            mesh_quad_out(m, v3(xa, 0.04f, za), v3(xb, 0.04f, zb), v3(xb, y_top, zb), v3(xa, y_top, za), in, cella);
            float ea = fx + cosf(a0) * (hw + 0.05f), fa = body + sinf(a0) * (hw * 0.6f + 0.05f);
            float eb = fx + cosf(a1) * (hw + 0.05f), fb = body + sinf(a1) * (hw * 0.6f + 0.05f);
            mesh_quad_out(m, v3(ea, y_top, fa), v3(eb, y_top, fb), v3(eb, y_ent, fb), v3(ea, y_ent, fa), in, wall);
            mesh_tri_out(m, v3(ea, y_ent, fa), v3(eb, y_ent, fb), v3(fx, ridge, body), v3(fx, 0, body + 0.2f), roof);
        }
    }
    float zb = body - 0.05f, zf = fz + 0.055f, ex = hw + 0.055f;
    for (int side = 0; side < 2; side++) {
        float s = side ? 1 : -1;
        beam(m, v3(fx + s * ex, y_ent, zf), v3(fx, ridge + 0.015f, zf), 0.022f, wall);
        if (!apse) {
            beam(m, v3(fx + s * ex, y_ent, zb), v3(fx, ridge + 0.015f, zb), 0.022f, wall);
        }
        beam(m, v3(fx + s * ex, y_ent, zb), v3(fx + s * ex, y_ent, zf), 0.016f, wall);
    }
    beam(m, v3(fx, ridge + 0.01f, zb), v3(fx, ridge + 0.01f, zf), 0.016f, wall);
    int old = mesh_set_detail(m, 1);
    acroterion(m, fx, ridge + 0.02f, zf, 0.06f, GOLD);
    mesh_set_detail(m, old);
    mesh_rotate(m, first, angle, fx, fz);
}

/** Mirrors the triangles from `first` on left to right about the plane x = px */
static void mirror_x(mesh *m, int first, float px)
{
    for (int i = first; i < m->count; i++) {
        m->v[i].x = 2 * px - m->v[i].x;
        m->vertex_normals[i].x = -m->vertex_normals[i].x;
    }
    for (int t = first / 3; t < m->count / 3; t++) {
        m->normals[t].x = -m->normals[t].x;
        r3d_vertex v = m->v[t * 3 + 1]; // keeps the outside outside
        m->v[t * 3 + 1] = m->v[t * 3 + 2];
        m->v[t * 3 + 2] = v;
        vec3 n = m->vertex_normals[t * 3 + 1];
        m->vertex_normals[t * 3 + 1] = m->vertex_normals[t * 3 + 2];
        m->vertex_normals[t * 3 + 2] = n;
    }
}

/** Flat disc on the south side of a block */
static void sign_disc(mesh *m, float cx, float cy, float z, float r, color_t c)
{
    const int n = 14;
    for (int i = 0; i < n; i++) {
        float a0 = 2 * PI_F * i / n, a1 = 2 * PI_F * (i + 1) / n;
        mesh_tri_out(m, v3(cx, cy, z), v3(cx + cosf(a0) * r, cy + sinf(a0) * r, z), v3(cx + cosf(a1) * r, cy + sinf(a1) * r, z),
            v3(cx, cy, z - 1), c);
    }
}

/**
 * The block in front of a small temple, its front face with the god's emblem at (cx, zf): a sprig
 * for Ceres, a ship for Neptune, a coin for Mercury
 */
static void sign_block(mesh *m, float cx, float zf, float angle, float w, float d, float h, color_t stone, int god)
{
    int first = m->count;
    color_t shade = color_scale(stone, 0.86f);
    const float hw = w / 2, z0 = zf - d;
    mesh_box(m, cx - hw - 0.03f, 0.04f, z0 - 0.03f, cx + hw + 0.03f, 0.14f, zf + 0.03f, shade, stone);
    mesh_box(m, cx - hw, 0.14f, z0, cx + hw, h - 0.07f, zf, stone, stone);
    mesh_box(m, cx - hw - 0.035f, h - 0.07f, z0 - 0.035f, cx + hw + 0.035f, h, zf + 0.035f, shade, color_scale(stone, 1.06f));
    float y = (0.14f + h - 0.07f) / 2, z = zf + 0.012f;
    if (god == GOD_CERES) {
        const color_t green = 0x3f7a1e;
        beam(m, v3(cx - 0.16f, y - 0.14f, z), v3(cx + 0.02f, y + 0.04f, z), 0.01f, 0x4a6a2a);
        for (int i = 0; i < 2; i++) {
            // two leaves
            float lx = i ? cx - 0.08f : cx + 0.02f, ly = i ? y - 0.05f : y + 0.02f, s = i ? 0.6f : 1.0f;
            vec3 a = v3(lx, ly, z), b = v3(lx + 0.09f * s, ly - 0.03f * s, z), c = v3(lx + 0.2f * s, ly + 0.09f * s, z),
                 e = v3(lx + 0.07f * s, ly + 0.08f * s, z);
            mesh_quad_out(m, a, b, c, e, v3(lx, ly, z - 1), green);
        }
        sign_disc(m, cx - 0.06f, y + 0.08f, z, 0.035f, 0x2a2420);
    } else if (god == GOD_NEPTUNE) {
        const color_t hull = 0x7a4426;
        for (int i = 0; i < 6; i++) {
            // a hull like a sickle
            float t0 = i / 6.0f * 2 - 1, t1 = (i + 1) / 6.0f * 2 - 1;
            float b0 = y - 0.14f + 0.13f * t0 * t0, b1 = y - 0.14f + 0.13f * t1 * t1;
            float w0 = 0.07f * (1 - t0 * t0) + 0.02f, w1 = 0.07f * (1 - t1 * t1) + 0.02f;
            mesh_quad_out(m, v3(cx + t0 * 0.21f, b0, z), v3(cx + t1 * 0.21f, b1, z), v3(cx + t1 * 0.21f, b1 + w1, z),
                v3(cx + t0 * 0.21f, b0 + w0, z), v3(cx, y, z - 1), hull);
        }
        beam(m, v3(cx - 0.02f, y - 0.08f, z), v3(cx - 0.02f, y + 0.16f, z), 0.012f, hull);
        mesh_tri_out(m, v3(cx, y + 0.15f, z), v3(cx + 0.13f, y - 0.01f, z), v3(cx, y - 0.01f, z), v3(cx, y, z - 1), 0xf0f4f4);
    } else {
        sign_disc(m, cx, y, z, 0.22f, 0x8a4a14);
        sign_disc(m, cx, y, z + 0.004f, 0.195f, 0xc87a22);
        // a head in profile
        sign_disc(m, cx + 0.01f, y + 0.05f, z + 0.008f, 0.07f, 0x7a4214);
        wall_quad(m, cx, z + 0.008f, FACE_SOUTH, -0.04f, 0.05f, y - 0.11f, y + 0.02f, 0, 0x7a4214);
    }
    mesh_rotate(m, first, angle, cx, zf);
}

/**
 * Small temple as the game draws it: a little shrine on a pink-paved yard with gravel round it, and
 * the god's sign before it: Ceres' sprig, Neptune's ship and Mercury's coin on a block, Mars with
 * his shield and Venus as tall statues.
 */
static void small_temple(mesh *m, int god, unsigned int seed)
{
    static const color_t ROOFS[5] = { 0x2c5a3a, 0x465a88, 0xdc9a24, 0x46464e, 0xc8402c };
    static const color_t WALLS[5] = { 0xe4dec8, 0xe0e6ea, 0xe8dcc0, 0xe6c8b8, 0xdcd4d0 };
    static const color_t CELLAS[5] = { 0xa89e8a, 0x747a80, 0x6e6450, 0xd8b4a4, 0xaca4a2 };
    color_t marble = color_vary(WALLS[god], seed, 0.02f);
    color_t cella = color_vary(CELLAS[god], seed + 5, 0.03f);
    cella = god == GOD_MARS ? PATTERN_COLOR(PATTERN_MARBLE, cella) : PATTERN_COLOR(PATTERN_ROCK, cella);
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(ROOFS[god], seed + 1, 0.04f));
    color_t gravel = COBBLES(color_vary(0xa89c80, seed + 2, 0.03f));
    color_t brick = COBBLES(color_vary(0xd88e6c, seed + 3, 0.03f));
    mesh_box(m, 0.03f, 0, 0.03f, 1.97f, 0.03f, 1.97f, gravel, gravel);
    if (god == GOD_CERES || god == GOD_VENUS) {
        // a round yard with a kerb
        mesh_cylinder(m, 1, 1, 0.94f, 0, 0.036f, 24, 0xc8bc98, 0xc8bc98);
        mesh_cylinder(m, 1, 1, 0.9f, 0, 0.04f, 24, brick, brick);
    } else {
        mesh_box(m, 0.2f, 0.03f, 0.08f, 1.8f, 0.04f, 1.92f, brick, brick);
        mesh_box(m, 0.08f, 0.03f, 0.2f, 1.92f, 0.04f, 1.8f, brick, brick);
    }
    color_t white = PATTERN_COLOR(PATTERN_MARBLE, 0xf0ece6);
    switch (god) {
        case GOD_CERES:
            shrine(m, 0.85f, 0.88f, 1.01f, 0.7f, 0.76f, marble, cella, roof, 0);
            sign_block(m, 1.68f, 1.33f, 1.01f, 0.58f, 0.3f, 0.6f, color_vary(0xe0dac4, seed + 4, 0.02f), god);
            break;
        case GOD_NEPTUNE:
            shrine(m, 0.98f, 0.86f, 0.195f, 0.7f, 0.72f, marble, cella, roof, 0);
            sign_block(m, 1.14f, 1.8f, 0.2f, 0.56f, 0.32f, 0.62f, color_vary(0xc4dce8, seed + 4, 0.02f), god);
            break;
        case GOD_MERCURY:
            shrine(m, 1.06f, 0.82f, 0.02f, 0.68f, 0.72f, marble, cella, roof, 0);
            sign_block(m, 0.93f, 1.9f, 0, 0.54f, 0.42f, 0.66f, color_vary(0xe4d8bc, seed + 4, 0.02f), god);
            break;
        case GOD_MARS: {
            shrine(m, 0.8f, 0.95f, PI_F / 2, 0.72f, 0.7f, marble, cella, roof, 0);
            pedestal(m, 1.6f, 0.86f, 0.04f, 0.26f, 0.25f, 0.3f, marble);
            int first = m->count;
            statue_fig(m, 1.62f, 0.82f, 0.34f, 1.4f, white, POSE_SPEAR, 2, MARBLE_SHADE);
            mirror_x(m, first, 1.62f); // the picture has the spear in his left hand
            // his tall curved shield stands before him
            for (int i = 0; i < 4; i++) {
                float t0 = i / 4.0f * 2 - 1, t1 = (i + 1) / 4.0f * 2 - 1;
                vec3 a = v3(1.48f + t0 * 0.17f, 0.36f, 1.05f - 0.08f * t0 * t0);
                vec3 b = v3(1.48f + t1 * 0.17f, 0.36f, 1.05f - 0.08f * t1 * t1);
                vec3 a1 = v3(a.x, 1.18f, a.z), b1 = v3(b.x, 1.18f, b.z);
                mesh_quad_out(m, a, b, b1, a1, v3(1.48f, 0.7f, 0), white);
                mesh_quad_out(m, a, b, b1, a1, v3(1.48f, 0.7f, 3), MARBLE_SHADE);
            }
            mesh_blob(m, 1.48f, 0.78f, 1.05f, 0.05f, 0.07f, 0.03f, MARBLE_SHADE);
            break;
        }
        default:
            shrine(m, 0.84f, 0.98f, 1.167f, 0.7f, 0.74f, marble, cella, roof, 1);
            pedestal(m, 1.54f, 0.92f, 0.04f, 0.23f, 0.23f, 0.32f, marble);
            statue_fig(m, 1.54f, 0.92f, 0.36f, 1.38f, white, POSE_VENUS, 2, MARBLE_SHADE);
            break;
    }
}


// ---------------------------------------------------------------------------------------------
// Large temples, as the game draws them: a temple high on its podium, a grand stair and each god's
// own terrace. Ceres, Neptune and Venus face the south-east corner (built facing +z, then turned
// 45 degrees); Mercury and Mars face south.

#define LT_C 1.5f

/** Temple facing +z: cella, columns all round, entablature, gable roof with pediment and acroteria */
static void lt_temple(mesh *m, float cx, float zf, float depth, float hw, float floor, float col_h, int cols,
    color_t stone, color_t roof, color_t band)
{
    float zb = zf - depth, top = floor + col_h;
    color_t shade = color_scale(stone, 0.86f);
    mesh_box(m, cx - hw + 0.12f, floor, zb + 0.1f, cx + hw - 0.12f, top, zf - 0.3f, shade, stone);
    wall_quad(m, cx, zf - 0.3f, 2, -0.1f, 0.1f, floor, floor + col_h * 0.62f, 0.004f, BRONZE_DOOR);
    float r = hw * 0.075f;
    for (int i = 0; i < cols; i++) {
        float x = cx - hw + 0.06f + (2 * hw - 0.12f) * i / (cols - 1);
        column(m, x, zf - 0.06f, floor, top, r, COL_IONIC, stone);
    }
    int side = (int) (depth / 0.26f);
    for (int i = 1; i <= side; i++) {
        float z = zf - 0.06f - (depth - 0.12f) * i / side;
        column(m, cx - hw + 0.06f, z, floor, top, r, COL_IONIC, stone);
        column(m, cx + hw - 0.06f, z, floor, top, r, COL_IONIC, stone);
    }
    mesh_box(m, cx - hw, top, zb, cx + hw, top + 0.06f, zf, shade, stone);
    mesh_box(m, cx - hw - 0.01f, top + 0.06f, zb - 0.01f, cx + hw + 0.01f, top + 0.11f, zf + 0.01f, band, stone);
    float ridge = hw * 0.48f;
    mesh_gable_roof(m, cx - hw - 0.04f, zb - 0.04f, cx + hw + 0.04f, zf + 0.04f, top + 0.11f, ridge, 1, roof, MARBLE);
    // the pediment's frame
    int old = mesh_set_detail(m, 1);
    vec3 apex = v3(cx, top + 0.11f + ridge, zf + 0.045f);
    beam(m, v3(cx - hw - 0.04f, top + 0.12f, zf + 0.045f), apex, 0.03f, MARBLE);
    beam(m, v3(cx + hw + 0.04f, top + 0.12f, zf + 0.045f), apex, 0.03f, MARBLE);
    mesh_set_detail(m, old);
    acroterion(m, cx, top + 0.11f + ridge, zf + 0.02f, 0.08f, GOLD);
    acroterion(m, cx, top + 0.11f + ridge, zb - 0.02f, 0.08f, GOLD);
    for (int k = 0; k < 4; k++) {
        acroterion(m, (k & 1) ? cx + hw : cx - hw, top + 0.11f, (k & 2) ? zb : zf, 0.06f, GOLD);
    }
}

/** A block with a moulded top and a relief disc on its front (+z) face */
static void lt_block(mesh *m, float x0, float z0, float x1, float z1, float h, color_t stone, color_t relief)
{
    color_t shade = color_scale(stone, 0.88f);
    mesh_box(m, x0, 0, z0, x1, h, z1, shade, stone);
    mesh_box(m, x0 - 0.02f, h - 0.05f, z0 - 0.02f, x1 + 0.02f, h, z1 + 0.02f, shade, stone);
    if (relief) {
        float cx = (x0 + x1) / 2, r = fminf(x1 - x0, h) * 0.3f;
        int old = mesh_set_detail(m, 1);
        vec3 c = v3(cx, h * 0.5f, z1 + 0.006f);
        for (int i = 0; i < 10; i++) {
            float a0 = 2 * PI_F * i / 10, a1 = 2 * PI_F * (i + 1) / 10;
            mesh_tri_out(m, c, v3(cx + cosf(a0) * r, h * 0.5f + sinf(a0) * r, z1 + 0.006f),
                v3(cx + cosf(a1) * r, h * 0.5f + sinf(a1) * r, z1 + 0.006f), v3(cx, h * 0.5f, z1 - 1), relief);
        }
        mesh_set_detail(m, old);
    }
}

/** Basin of water raised to y: a round kerb with water inside */
static void lt_pool(mesh *m, float cx, float cz, float y, float r, float h, color_t rim)
{
    float pr[] = { r, r, r * 0.86f, r * 0.86f };
    float ph[] = { 0, h, h, h - 0.04f };
    shape_lathe(m, cx, y, cz, pr, ph, 4, 14, rim, 0);
    mesh_cylinder(m, cx, cz, r * 0.86f, y, y + h - 0.04f, 14, 0x5a8aa8, 0x6a9ec0);
}

/** Round raised terrace with a stone wall, its top grass (or paving) */
static void lt_round_terrace(mesh *m, float cx, float cz, float r, float y0, float y1, color_t wall, color_t top)
{
    float pr[] = { r, r, r + 0.03f, r + 0.03f };
    float ph[] = { 0, y1 - y0 - 0.04f, y1 - y0 - 0.04f, y1 - y0 };
    shape_lathe(m, cx, y0, cz, pr, ph, 4, 20, wall, 0);
    float in[] = { r - 0.02f, 0 };
    float ih[] = { y1 - y0 - 0.01f, y1 - y0 - 0.01f };
    shape_lathe(m, cx, y0, cz, in, ih, 2, 20, top, 0);
}

enum { LT_BLOCK_CENTRE, LT_BLOCK_LEFT, LT_ONE_FLIGHT };

/** The temple, its podium and the stairs down to the corner: a block with flights either side (Ceres), a block
 * beside one wide flight (Neptune) or one long flight (Venus) */
static void lt_core(mesh *m, color_t stone, color_t roof, color_t band, color_t relief, int cols, int stairs)
{
    const float c = LT_C, floor = 1.0f, landing = 0.68f;
    color_t shade = color_scale(stone, 0.88f);
    podium(m, c - 0.66f, c - 1.18f, c + 0.66f, c + 0.2f, floor, stone);
    lt_temple(m, c, c + 0.12f, 1.22f, 0.56f, floor, 0.66f, cols, stone, roof, band);
    if (stairs == LT_ONE_FLIGHT) {
        shape_stairs(m, c - 0.32f, c + 0.2f, c + 0.32f, c + 1.26f, 0, floor, FACE_SOUTH, 14, stone);
        for (int s = -1; s <= 1; s += 2) {
            float x = c + s * 0.36f;
            beam(m, v3(x, floor + 0.06f, c + 0.2f), v3(x, 0.08f, c + 1.26f), 0.045f, shade);
        }
        return;
    }
    // landing and the upper flight to the temple
    mesh_box(m, c - 0.66f, 0, c + 0.2f, c + 0.66f, landing, c + 0.62f, shade, stone);
    shape_stairs(m, c - 0.34f, c + 0.2f, c + 0.34f, c + 0.6f, landing, floor, FACE_SOUTH, 5, stone);
    float lamp_x = 0.5f;
    if (stairs == LT_BLOCK_LEFT) {
        lt_block(m, c - 0.64f, c + 0.62f, c - 0.18f, c + 1.06f, landing + 0.04f, stone, relief);
        shape_stairs(m, c - 0.18f, c + 0.62f, c + 0.64f, c + 1.26f, 0, landing, FACE_SOUTH, 8, stone);
        mesh_box(m, c + 0.62f, 0, c + 0.62f, c + 0.7f, landing + 0.08f, c + 1.26f, shade, stone);
        lamp_x = 0.3f;
    } else {
        // the front block and the two flights down either side of it
        lt_block(m, c - 0.32f, c + 0.62f, c + 0.32f, c + 1.08f, landing + 0.04f, stone, relief);
        shape_stairs(m, c - 0.64f, c + 0.62f, c - 0.32f, c + 1.24f, 0, landing, FACE_SOUTH, 8, stone);
        shape_stairs(m, c + 0.32f, c + 0.62f, c + 0.64f, c + 1.24f, 0, landing, FACE_SOUTH, 8, stone);
        for (int s = -1; s <= 1; s += 2) {
            mesh_box(m, c + s * 0.66f - 0.04f, 0, c + 0.62f, c + s * 0.66f + 0.04f, landing + 0.08f, c + 1.24f,
                shade, stone);
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        pedestal(m, c + s * lamp_x, c + 0.58f, landing, 0.05f, 0.05f, 0.12f, stone);
        int old = mesh_set_detail(m, 1);
        mesh_cone(m, c + s * lamp_x, c + 0.58f, 0.04f, landing + 0.12f, landing + 0.22f, 5, FIRE);
        mesh_set_detail(m, old);
    }
}

static void lt_ground(mesh *m, color_t paving)
{
    mesh_flat(m, 0.01f, 0.01f, 2.99f, 2.99f, 0.006f, 0xc8b890);
    mesh_flat(m, 0.12f, 0.12f, 2.88f, 2.88f, 0.008f, paving);
}

static void lt_fruit_tree(mesh *m, float x, float z, float y, float s, unsigned int seed)
{
    beam(m, v3(x, y, z), v3(x, y + 0.38f * s, z), 0.035f * s, WOOD_DARK);
    mesh_blob(m, x, y + 0.62f * s, z, 0.3f * s, 0.3f * s, 0.3f * s, color_vary(0x2e5e2a, seed, 0.06f));
    mesh_blob(m, x + 0.12f * s, y + 0.5f * s, z + 0.1f * s, 0.2f * s, 0.18f * s, 0.2f * s, color_vary(0x3a6a2e, seed + 1, 0.06f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float a = 2 * PI_F * i / 9 + rnd(seed, i), rr = 0.28f * s;
        mesh_blob(m, x + cosf(a) * rr, y + (0.5f + 0.25f * rnd(seed, 10 + i)) * s, z + sinf(a) * rr, 0.03f, 0.03f, 0.03f, 0xc8281e);
    }
    mesh_set_detail(m, old);
}

static void large_temple_ceres(mesh *m, unsigned int seed)
{
    const float c = LT_C;
    lt_round_terrace(m, c, c - 0.45f, 1.18f, 0, 0.36f, 0xd8ccb4, 0x5a7a34);
    lt_core(m, MARBLE, 0x2e5a40, 0x3a6a4a, 0x3a7a3a, 4, LT_BLOCK_CENTRE);
    lt_fruit_tree(m, c - 1.0f, c - 0.75f, 0.36f, 1.25f, seed + 1);
    lt_fruit_tree(m, c + 0.85f, c - 0.75f, 0.36f, 1.25f, seed + 2);
    lt_fruit_tree(m, c - 0.82f, c + 0.25f, 0.36f, 1.0f, seed + 3);
    lt_fruit_tree(m, c + 0.95f, c + 0.15f, 0.36f, 1.05f, seed + 4);
    // round flower beds on the paving
    for (int s = -1; s <= 1; s += 2) {
        float x = c + s * 1.05f, z = c + 0.95f;
        mesh_cylinder(m, x, z, 0.26f, 0, 0.04f, 12, 0xd8ccb4, 0xd8ccb4);
        mesh_cylinder(m, x, z, 0.22f, 0, 0.045f, 12, 0x4e7a2e, 0x4e7a2e);
    }
}

static void large_temple_neptune(mesh *m, unsigned int seed)
{
    const float c = LT_C;
    color_t stone = 0xdce4e8;
    lt_round_terrace(m, c, c - 0.45f, 1.18f, 0, 0.46f, stone, 0xc8d0d4);
    lt_core(m, stone, 0x3a4a8a, 0x2a4aa0, 0x8a5a32, 4, LT_BLOCK_LEFT);
    // curved pools at the foot and on the terrace, dolphins leaping by them
    for (int s = -1; s <= 1; s += 2) {
        lt_pool(m, c + s * 1.05f, c + 0.72f, 0, 0.42f, 0.22f, stone);
        lt_pool(m, c + s * 0.95f, c - 0.25f, 0.46f, 0.36f, 0.16f, stone);
        pedestal(m, c + s * 0.8f, c - 0.75f, 0.46f, 0.06f, 0.06f, 0.18f, stone);
        dolphin(m, c + s * 0.8f, c - 0.75f, 0.64f, 0.32f, 2, 0x8a5a3a);
    }
    (void) seed;
}

static void large_temple_venus(mesh *m, unsigned int seed)
{
    const float c = LT_C;
    color_t stone = 0xe0cfc4;
    lt_round_terrace(m, c, c - 0.3f, 1.4f, 0, 0.3f, stone, 0x4e7a2e);
    lt_round_terrace(m, c, c - 0.55f, 1.0f, 0.3f, 0.62f, stone, 0x4e7a2e);
    lt_core(m, MARBLE, 0xc84a3a, 0xd88a8a, 0xd87890, 4, LT_ONE_FLIGHT);
    static const color_t FLOWER[3] = { 0x9a3ab0, 0xe05a8a, 0xf0e060 };
    for (int i = 0; i < 10; i++) {
        float a = PI_F * (0.15f + 0.07f * i) + (i >= 5 ? PI_F * 0.35f : 0);
        flowers(m, c + cosf(a) * 1.2f, c - 0.3f + sinf(a) * 1.2f, 0.3f, 0.14f, FLOWER[i % 3], seed + i, 10);
        flowers(m, c + cosf(a + 3.4f) * 0.82f, c - 0.55f + sinf(a + 3.4f) * 0.82f, 0.62f, 0.13f, FLOWER[(i + 1) % 3],
            seed + 20 + i, 10);
    }
    lt_block(m, c + 0.4f, c + 0.42f, c + 0.84f, c + 0.86f, 0.55f, stone, 0);
    statue_fig(m, c + 0.62f, c + 0.64f, 0.55f, 1.3f, MARBLE, POSE_VENUS, 2, 0xd87890);
}

/** Square terraces stepping up from (x0, z1) towards (x1, z0), grass on top with stone kerbs */
static void lt_tier(mesh *m, float x0, float z0, float x1, float z1, float h, color_t stone, color_t top)
{
    mesh_box(m, x0, 0, z0, x1, h, z1, color_scale(stone, 0.88f), stone);
    mesh_flat(m, x0 + 0.06f, z0 + 0.06f, x1 - 0.06f, z1 - 0.06f, h + 0.004f, top);
}

static void large_temple_mercury(mesh *m, unsigned int seed)
{
    color_t stone = 0xe0d4b8, grass = 0x5a8a34;
    lt_ground(m, 0xd8ccb0);
    lt_tier(m, 0.06f, 0.06f, 2.94f, 2.94f, 0.18f, stone, grass);
    lt_tier(m, 0.5f, 0.06f, 2.38f, 1.9f, 0.42f, stone, grass);
    lt_tier(m, 2.38f, 0.06f, 2.94f, 2.5f, 0.42f, stone, grass);
    lt_tier(m, 1.25f, 0.1f, 2.9f, 1.95f, 0.66f, stone, grass);
    const float cx = 2.05f, floor = 0.84f;
    podium(m, cx - 0.62f, 0.18f, cx + 0.62f, 1.7f, floor, stone);
    lt_temple(m, cx, 1.62f, 1.36f, 0.54f, floor, 0.72f, 4, stone, 0xd89a30, 0xc88a2a);
    shape_stairs(m, cx - 0.32f, 1.7f, cx + 0.32f, 2.94f, 0, floor, FACE_SOUTH, 10, stone);
    lt_block(m, 0.42f, 1.98f, 1.06f, 2.62f, 0.95f, stone, 0xc8902a);
    // cypresses on the terraces
    static const float CX[10] = { 2.75f, 2.75f, 2.75f, 2.75f, 2.4f, 2.7f, 0.72f, 0.72f, 1.05f, 1.42f };
    static const float CZ[10] = { 0.35f, 0.8f, 1.25f, 1.7f, 2.3f, 2.3f, 0.4f, 0.9f, 0.3f, 0.32f };
    static const float CY[10] = { 0.66f, 0.66f, 0.66f, 0.66f, 0.42f, 0.42f, 0.42f, 0.42f, 0.42f, 0.66f };
    for (int i = 0; i < 10; i++) {
        float h = 0.55f + 0.15f * rnd(seed, i);
        shape_cypress(m, CX[i], CZ[i], CY[i], h, h * 0.14f, color_vary(LEAF_DARK, seed + i, 0.08f));
    }
    herm(m, 1.15f, 1.3f, 0.5f);
}

static void large_temple_mars(mesh *m, unsigned int seed)
{
    color_t stone = 0xd8bcb0;
    lt_ground(m, 0xc88a78);
    lt_tier(m, 0.08f, 0.08f, 2.92f, 2.5f, 0.26f, stone, 0xd0b4a8);
    mesh_box(m, 0.2f, 0, 0.1f, 2.1f, 0.58f, 1.56f, color_scale(stone, 0.88f), stone);
    const float cx = 1.1f, floor = 0.58f;
    lt_temple(m, cx, 1.42f, 1.22f, 0.82f, floor, 0.72f, 6, stone, 0x4a5262, 0x8a2a2a);
    shape_stairs(m, 1.25f, 1.56f, 1.95f, 2.2f, 0.26f, floor, FACE_SOUTH, 5, stone);
    shape_stairs(m, 1.25f, 2.5f, 1.95f, 2.94f, 0, 0.26f, FACE_SOUTH, 3, stone);
    // the garden of bushes on the west
    mesh_flat(m, 0.2f, 1.66f, 1.12f, 2.42f, 0.27f, 0x4e7a2e);
    for (int i = 0; i < 6; i++) {
        float x = 0.35f + 0.3f * (i % 3), z = 1.85f + 0.32f * (i / 3);
        mesh_blob(m, x, 0.34f, z, 0.1f, 0.08f, 0.1f, color_vary(0x2e6a26, seed + i, 0.08f));
    }
    // Mars himself on a great pedestal
    float top = pedestal(m, 2.3f, 1.75f, 0.26f, 0.26f, 0.26f, 0.5f, stone);
    statue_fig(m, 2.3f, 1.75f, top, 1.4f, 0xe8e4dc, POSE_SPEAR, 2, 0x8a2a2a);
    // red standards on poles
    static const float BX[2] = { 0.5f, 2.2f }, BZ[2] = { 1.75f, 0.75f }, BY[2] = { 0.26f, 0.58f };
    for (int i = 0; i < 2; i++) {
        beam(m, v3(BX[i], BY[i], BZ[i]), v3(BX[i], BY[i] + 1.0f, BZ[i]), 0.025f, WOOD_DARK);
        mesh_box(m, BX[i] + 0.02f, BY[i] + 0.62f, BZ[i] - 0.005f, BX[i] + 0.2f, BY[i] + 0.92f, BZ[i] + 0.005f, 0xb82a22, 0xb82a22);
        beam(m, v3(BX[i] - 0.02f, BY[i] + 0.94f, BZ[i]), v3(BX[i] + 0.24f, BY[i] + 0.94f, BZ[i]), 0.02f, GOLD);
    }
}

static void large_temple(mesh *m, int god, unsigned int seed)
{
    if (god == GOD_MERCURY) {
        large_temple_mercury(m, seed);
        return;
    }
    if (god == GOD_MARS) {
        large_temple_mars(m, seed);
        return;
    }
    lt_ground(m, god == GOD_NEPTUNE ? 0xc89a88 : 0xc88a78);
    int first = m->count;
    switch (god) {
        case GOD_CERES: large_temple_ceres(m, seed); break;
        case GOD_NEPTUNE: large_temple_neptune(m, seed); break;
        default: large_temple_venus(m, seed); break;
    }
    mesh_rotate(m, first, PI_F / 4, LT_C, LT_C); // front (+z) to the south-east corner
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

/** Marble bust: shoulders in a folded toga cut off below the chest, a big head with curly hair */
static void bust(mesh *m, float x, float z, float y, float s, color_t c)
{
    // built looking along +z, in units of its height, then turned to the corner that faces the player
    const int first = m->count;
    const color_t hair = color_scale(c, 0.9f), dark = color_scale(c, 0.55f), cloth = color_scale(c, 0.96f);
#define BP(px, py, pz) v3(x + (px) * s, y + (py) * s, z + (pz) * s)
#define BALL(px, py, pz, rx, ry, rz, n, k, top, low) person_ball(m, BP(px, py, pz), (rx) * s, (ry) * s, (rz) * s, n, k, top, low)
    float fr[] = { 0.17f, 0.17f, 0.12f, 0.12f, 0.2f };
    float fh[] = { 0, 0.035f, 0.05f, 0.07f, 0.12f };
    for (int i = 0; i < 5; i++) {
        fr[i] *= s;
        fh[i] *= s;
    }
    shape_lathe(m, x, y, z, fr, fh, 5, 18, c, 0);
    // chest and shoulders
    BALL(0, 0.24f, 0, 0.33f, 0.2f, 0.2f, 18, 9, c, color_scale(c, 0.85f));
    for (int k = -1; k <= 1; k += 2) {
        BALL(k * 0.235f, 0.28f, -0.01f, 0.13f, 0.12f, 0.135f, 12, 7, k < 0 ? cloth : c, color_scale(c, 0.85f));
    }
    const vec3 neck[3] = { BP(0, 0.34f, -0.01f), BP(0, 0.44f, 0.0f), BP(0, 0.5f, 0.01f) };
    const float nr[3] = { 0.13f * s, 0.095f * s, 0.095f * s };
    person_tube(m, neck, nr, 3, 12, c);
    // the toga: a thick roll from the left shoulder across the breast, folds under it, and over the back
    for (int back = 0; back < 2; back++) {
        for (int k = 0; k < 6; k++) {
            vec3 q[8];
            float qr[8];
            for (int i = 0; i < 8; i++) {
                float f = i / 7.0f, px = -0.29f + 0.57f * f, py = 0.41f - 0.05f * k - (0.1f + 0.01f * k) * f - 0.07f * sinf(PI_F * f);
                float e = 1 - 0.8f * (px / 0.33f) * (px / 0.33f) - 0.6f * ((py - 0.24f) / 0.2f) * ((py - 0.24f) / 0.2f);
                float depth = 0.03f + 0.175f * sqrtf(fmaxf(0, e));
                q[i] = BP(px, py, back ? -depth : depth);
                qr[i] = s * (k == 0 ? 0.045f : 0.03f) * (0.75f + 0.5f * sinf(PI_F * f));
            }
            person_tube(m, q, qr, 8, 6, k & 1 ? color_scale(cloth, 0.9f) : cloth);
        }
    }
    const float hy = -0.09f; // how far the head is drawn down between the shoulders
    // the head: skull, jaw, ears
    BALL(0, hy + 0.76f, 0.01f, 0.145f, 0.2f, 0.165f, 18, 12, c, c);
    BALL(0, hy + 0.65f, 0.045f, 0.11f, 0.095f, 0.115f, 14, 8, c, color_scale(c, 0.9f));
    int old = mesh_set_detail(m, 1);
    for (int k = -1; k <= 1; k += 2) {
        BALL(k * 0.147f, hy + 0.75f, -0.005f, 0.018f, 0.045f, 0.03f, 7, 5, c, c);
        // eyes deep under the brows
        BALL(k * 0.058f, hy + 0.775f, 0.142f, 0.034f, 0.024f, 0.022f, 9, 5, dark, color_scale(c, 0.75f));
        BALL(k * 0.057f, hy + 0.772f, 0.15f, 0.022f, 0.016f, 0.018f, 8, 5, c, c);
        const vec3 brow[3] = { BP(k * 0.018f, hy + 0.803f, 0.172f), BP(k * 0.06f, hy + 0.818f, 0.165f), BP(k * 0.112f, hy + 0.798f, 0.125f) };
        const float br[3] = { 0.012f * s, 0.017f * s, 0.009f * s };
        person_tube(m, brow, br, 3, 6, c);
        BALL(k * 0.068f, hy + 0.7f, 0.125f, 0.042f, 0.036f, 0.034f, 9, 5, color_scale(c, 1.04f), c);
        BALL(k * 0.018f, hy + 0.695f, 0.19f, 0.015f, 0.013f, 0.016f, 6, 4, c, dark);
    }
    const vec3 nose[3] = { BP(0, hy + 0.8f, 0.168f), BP(0, hy + 0.745f, 0.192f), BP(0, hy + 0.7f, 0.208f) };
    const float ns[3] = { 0.013f * s, 0.016f * s, 0.022f * s };
    person_tube(m, nose, ns, 3, 7, c);
    BALL(0, hy + 0.647f, 0.158f, 0.045f, 0.009f, 0.014f, 9, 4, dark, dark); // the mouth
    BALL(0, hy + 0.632f, 0.158f, 0.034f, 0.011f, 0.016f, 8, 4, c, c);
    // a short curled beard round the jaw
    for (int i = 0; i < 26; i++) {
        float a = PI_F * (0.02f + 0.96f * (i % 13) / 12.0f), low = i < 13 ? 0 : 0.045f;
        float rx = 0.128f - low * 0.7f, rz = 0.155f - low * 0.5f;
        float side = fabsf(cosf(a));
        BALL(rx * cosf(a), hy + 0.6f + 0.1f * side * side - low, 0.01f + rz * sinf(a), 0.027f, 0.027f, 0.027f, 6, 4, hair, color_scale(c, 0.68f));
    }
    // curls in rows from the brow over the crown to the nape
    BALL(0, hy + 0.8f, -0.025f, 0.158f, 0.18f, 0.172f, 16, 10, hair, color_scale(c, 0.78f));
    for (int row = 0; row < 5; row++) {
        float el = 0.32f + 0.27f * row;
        int n = 18 - 3 * row;
        for (int i = 0; i < n; i++) {
            float a = 2 * PI_F * (i + 0.5f * (row & 1)) / n, cy = sinf(el), cr = cosf(el);
            if (row == 0 && sinf(a) > 0.45f) {
                continue; // the forehead
            }
            float jitter = 0.03f + 0.007f * ((i * 7 + row * 3) % 4) / 3;
            BALL(0.158f * cr * cosf(a), hy + 0.8f + 0.17f * cy, -0.02f + 0.172f * cr * sinf(a), jitter, jitter, jitter, 6, 4, hair, color_scale(c, 0.7f));
        }
    }
    mesh_set_detail(m, old);
#undef BALL
#undef BP
    mesh_rotate(m, first, PI_F / 4, x, z);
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
    color_t marble = color_vary(0xece0c6, seed, 0.02f);
    color_t shade = color_scale(marble, 0.86f);
    if (size == 1) {
        // as the game draws it: a big bust on a pedestal inside a round grass bed edged in tile
        mesh_box(m, 0.04f, 0, 0.04f, 0.96f, 0.03f, 0.96f, color_vary(0xcfc3a0, seed, 0.03f), color_vary(0xd8ccaa, seed, 0.03f));
        float rr[] = { 0.42f, 0.42f, 0.36f, 0.36f };
        float rh[] = { 0.03f, 0.08f, 0.08f, 0.03f };
        shape_lathe(m, 0.5f, 0, 0.5f, rr, rh, 4, 20, color_vary(0xa86048, seed + 1, 0.04f), 0);
        mesh_cylinder(m, 0.5f, 0.5f, 0.36f, 0.03f, 0.06f, 20, color_vary(GRASS, seed, 0.05f), color_vary(GRASS, seed, 0.05f));
        float top = pedestal(m, 0.5f, 0.5f, 0.03f, 0.19f, 0.19f, 0.44f, marble);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 3; k++) {
            mesh_box_c(m, 0.5f, 0.5f, 0.11f, 0.194f, 0.21f + k * 0.07f, 0.23f + k * 0.07f, shade, shade);
            mesh_box_c(m, 0.5f, 0.5f, 0.194f, 0.11f, 0.21f + k * 0.07f, 0.23f + k * 0.07f, shade, shade);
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

/** Steps of a plinth round x0..x1, z0..z1, widest at the ground: up to `h` */
static void stepped_plinth(mesh *m, float x0, float z0, float x1, float z1, float h, color_t c, color_t top)
{
    // out from the wall, and the height of each tier's top as a part of h
    static const float OUT[5] = { 0.13f, 0.1f, 0.06f, 0.1f, 0.07f };
    static const float UP[5] = { 0.18f, 0.32f, 0.8f, 0.9f, 1.0f };
    float y = 0;
    for (int i = 0; i < 5; i++) {
        mesh_box(m, x0 - OUT[i], y, z0 - OUT[i], x1 + OUT[i], h * UP[i], z1 + OUT[i], c, top);
        y = h * UP[i];
    }
}

/** Fluted strip on a wall facing along x (axis 0) or z (axis 1): `count` upright ribs */
static void ribs(mesh *m, float c, float dir, int axis, float a0, float a1, float y0, float y1, int count, color_t color)
{
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float a = a0 + (a1 - a0) * (i + 0.5f) / count, w = (a1 - a0) / count * 0.28f;
        float c0 = fminf(c, c + dir * 0.012f), c1 = fmaxf(c, c + dir * 0.012f);
        if (axis) {
            mesh_box(m, a - w, y0, c0, a + w, y1, c1, color, color);
        } else {
            mesh_box(m, c0, y0, a - w, c1, y1, a + w, color, color);
        }
    }
    mesh_set_detail(m, old);
}

/**
 * Triumphal arch as the game draws it: a long marble block about half as deep as its plot, one tall
 * arch (along z) between two piers on stepped plinths, Corinthian columns in pairs by the arch, fluted
 * dado, an attic that steps out over the columns, a pale roof slab with a block at each corner,
 * a cobbled street with kerbs through it.
 */
static void triumphal_arch(mesh *m, unsigned int seed)
{
    color_t marble = color_vary(0xcfc7b2, seed, 0.02f);
    color_t light = color_vary(0xece4d0, seed + 1, 0.02f);
    color_t shade = color_scale(marble, 0.84f);
    color_t base = color_vary(0xa79f8d, seed + 2, 0.03f);
    const float x0 = 0.27f, x1 = 2.79f, xa = 1.02f, xb = 2.04f, z0 = 0.9f, z1 = 2.1f;
    const float yp = 0.52f, ys = 1.2f, ye = 1.8f, yc = 1.98f, top = 2.24f;
    mesh_flat(m, 0, 0, 3, 3, 0.004f, COBBLES(color_vary(0xa89f8c, seed + 3, 0.03f)));
    mesh_flat(m, xa + 0.02f, 0, xb - 0.02f, 3, 0.007f, COBBLES(color_vary(0x9a9488, seed + 4, 0.03f)));
    mesh_box(m, xa + 0.02f, 0, 0, xa + 0.05f, 0.015f, 3, 0x8a8270, 0x9a927e);
    mesh_box(m, xb - 0.05f, 0, 0, xb - 0.02f, 0.015f, 3, 0x8a8270, 0x9a927e);
    for (int k = 0; k < 2; k++) {
        float pa = k ? xb : x0, pb = k ? x1 : xa;
        // the plinth leaves the way through the arch free
        stepped_plinth(m, k ? pa + 0.1f : pa, z0, k ? pb : pb - 0.1f, z1, yp, base, light);
        mesh_box(m, pa, yp, z0, pb, ye, z1, marble, marble);
        // the outer end: a fluted dado, a moulding, a plain panel in a frame
        float x = k ? x1 : x0, d = k ? 1.0f : -1.0f;
        ribs(m, x, d, 0, z0 + 0.1f, z1 - 0.1f, yp + 0.02f, yp + 0.22f, 14, marble);
        mesh_box(m, x - 0.03f, yp + 0.22f, z0 - 0.02f, x + 0.03f, yp + 0.27f, z1 + 0.02f, shade, light);
        int old = mesh_set_detail(m, 1);
        mesh_quad_out(m, v3(x + d * 0.004f, yp + 0.34f, z0 + 0.16f), v3(x + d * 0.004f, yp + 0.34f, z1 - 0.16f),
            v3(x + d * 0.004f, ye - 0.1f, z1 - 0.16f), v3(x + d * 0.004f, ye - 0.1f, z0 + 0.16f), v3(x - d, 1, 1.5f),
            PATTERN_COLOR(PATTERN_PLASTER, color_scale(marble, 1.07f)));
        mesh_set_detail(m, old);
        // fluted walls inside the passage, and the impost the vault springs from
        ribs(m, k ? xb : xa, k ? -1.0f : 1.0f, 0, z0 + 0.06f, z1 - 0.06f, yp + 0.05f, ys - 0.12f, 16, marble);
        mesh_box(m, (k ? xb : xa) - 0.03f, ys - 0.07f, z0 - 0.03f, (k ? xb : xa) + 0.03f, ys, z1 + 0.03f, shade, light);
    }
    arched_span(m, xa, xb, ys, ye, z0, z1, marble, color_scale(marble, 0.7f));
    int old = mesh_set_detail(m, 1);
    const float r = (xb - xa) / 2, cx = (xa + xb) / 2;
    for (int i = 1; i < 6; i++) {
        float z = z0 + (z1 - z0) * i / 6; // coffers in the vault
        for (int j = 0; j < 8; j++) {
            float a0 = (float) (M_PI * j / 8), a1 = (float) (M_PI * (j + 1) / 8);
            beam(m, v3(cx + r * cosf(a0), ys + r * sinf(a0), z), v3(cx + r * cosf(a1), ys + r * sinf(a1), z), 0.018f, shade);
        }
    }
    mesh_set_detail(m, old);
    for (int side = 0; side < 2; side++) {
        float z = side ? z1 : z0, d = side ? 1.0f : -1.0f;
        // two mouldings round the arch, the keystone
        for (int ring = 0; ring < 2; ring++) {
            float rr = r + 0.03f + ring * 0.055f;
            for (int i = 0; i < 12; i++) {
                float a0 = (float) (M_PI * i / 12), a1 = (float) (M_PI * (i + 1) / 12);
                beam(m, v3(cx + rr * cosf(a0), ys + rr * sinf(a0), z + d * 0.012f),
                    v3(cx + rr * cosf(a1), ys + rr * sinf(a1), z + d * 0.012f), ring ? 0.022f : 0.036f, ring ? shade : light);
            }
        }
        mesh_box(m, cx - 0.05f, ys + r - 0.01f, fminf(z, z + d * 0.05f), cx + 0.05f, ye, fmaxf(z, z + d * 0.05f), shade, light);
        // a pair of columns on each pier, on pedestals of their own
        for (int k = 0; k < 2; k++) {
            float ca = k ? xb + 0.2f : x0 + 0.08f, cb = k ? x1 - 0.08f : xa - 0.2f, zc = z + d * 0.08f;
            column(m, ca, zc, yp + 0.02f, ye, 0.055f, COL_CORINTHIAN, marble);
            column(m, cb, zc, yp + 0.02f, ye, 0.055f, COL_CORINTHIAN, marble);
            ribs(m, z, d, 1, fminf(ca, cb) + 0.08f, fmaxf(ca, cb) - 0.08f, yp + 0.02f, yp + 0.24f, 5, marble);
            // the entablature and the attic step out over the pair
            mesh_box(m, ca - 0.09f, ye, fminf(z, z + d * 0.16f), cb + 0.09f, yc, fmaxf(z, z + d * 0.16f), marble, light);
            mesh_box(m, ca - 0.12f, yc - 0.05f, fminf(z, z + d * 0.19f), cb + 0.12f, yc, fmaxf(z, z + d * 0.19f), light, light);
        }
        // relief beside the arch
        old = mesh_set_detail(m, 1);
        for (int k = 0; k < 2; k++) {
            mesh_blob(m, k ? xb - 0.03f : xa + 0.03f, ys + r * 0.92f, z + d * 0.004f, 0.07f, 0.09f, 0.016f, shade);
        }
        mesh_set_detail(m, old);
    }
    // entablature, attic with sunk panels, cornice and the roof slab
    mesh_box(m, x0 - 0.02f, ye, z0 - 0.03f, x1 + 0.02f, yc, z1 + 0.03f, marble, light);
    shape_cornice(m, x0 - 0.02f, z0 - 0.03f, x1 + 0.02f, z1 + 0.03f, yc - 0.05f, 0.05f, 0.05f, light);
    mesh_box(m, x0, yc, z0 - 0.02f, x1, top, z1 + 0.02f, marble, light);
    old = mesh_set_detail(m, 1);
    for (int side = 0; side < 2; side++) {
        float z = side ? z1 + 0.02f : z0 - 0.02f, d = side ? 1.0f : -1.0f;
        mesh_box(m, x0 + 0.26f, yc + 0.05f, fminf(z, z + d * 0.012f), x1 - 0.26f, top - 0.06f, fmaxf(z, z + d * 0.012f),
            color_scale(marble, 0.9f), shade);
        float x = side ? x1 : x0;
        mesh_box(m, fminf(x, x + d * 0.012f), yc + 0.05f, z0 + 0.2f, fmaxf(x, x + d * 0.012f), top - 0.06f, z1 - 0.2f,
            color_scale(marble, 0.9f), shade);
    }
    mesh_set_detail(m, old);
    for (int k = 0; k < 4; k++) {
        float bx0 = (k & 1) ? x1 - 0.2f : x0 - 0.05f, bz0 = (k & 2) ? z1 - 0.12f : z0 - 0.08f;
        mesh_box(m, bx0, yc, bz0, bx0 + 0.25f, top, bz0 + 0.2f, marble, light);
        mesh_box(m, bx0 - 0.03f, top, bz0 - 0.03f, bx0 + 0.28f, top + 0.1f, bz0 + 0.23f, light, light);
    }
    shape_cornice(m, x0, z0 - 0.02f, x1, z1 + 0.02f, top - 0.03f, 0.08f, 0.05f, light);
    mesh_box(m, x0 - 0.03f, top, z0 - 0.05f, x1 + 0.03f, top + 0.07f, z1 + 0.05f, light,
        PATTERN_COLOR(PATTERN_PLASTER, color_scale(light, 1.03f)));
}

// ---------------------------------------------------------------------------------------------
// Governor's house, villa and palace

/** Small rounded shrub with a few flowers */
static void shrub(mesh *m, float x, float z, float y, float r, color_t flower, unsigned int seed)
{
    mesh_blob(m, x, y + r * 0.7f, z, r, r * 0.75f, r, color_vary(LEAF, seed, 0.1f));
    if (flower) {
        flowers(m, x, z, y + r * 1.25f, r * 0.6f, flower, seed, 3);
    }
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

/** Single-slope tiled roof over x0..x1 x z0..z1, `y_high` along the `high` side, falling to y_low */
static void pent_roof(mesh *m, float x0, float z0, float x1, float z1, float y_high, float y_low, int high,
    color_t roof, color_t wall)
{
    float y[4]; // corners (x0,z0) (x1,z0) (x1,z1) (x0,z1)
    switch (high) {
        case FACE_NORTH: y[0] = y[1] = y_high; y[2] = y[3] = y_low; break;
        case FACE_SOUTH: y[0] = y[1] = y_low; y[2] = y[3] = y_high; break;
        case FACE_WEST: y[0] = y[3] = y_high; y[1] = y[2] = y_low; break;
        default: y[0] = y[3] = y_low; y[1] = y[2] = y_high; break;
    }
    vec3 c[4] = { v3(x0, y[0], z0), v3(x1, y[1], z0), v3(x1, y[2], z1), v3(x0, y[3], z1) };
    vec3 f[4] = { v3(x0, y_low, z0), v3(x1, y_low, z0), v3(x1, y_low, z1), v3(x0, y_low, z1) };
    vec3 mid = v3((x0 + x1) / 2, (y_high + y_low) / 2 - 0.5f, (z0 + z1) / 2);
    mesh_quad_out(m, c[0], c[1], c[2], c[3], v3(mid.x, y_low - 1, mid.z), roof);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        if (c[i].y > y_low + 0.001f || c[j].y > y_low + 0.001f) {
            if (c[i].y > y_low + 0.001f && c[j].y > y_low + 0.001f) {
                mesh_quad_out(m, f[i], f[j], c[j], c[i], mid, wall);
            } else {
                mesh_tri_out(m, f[i], f[j], c[i].y > c[j].y ? c[i] : c[j], mid, wall);
            }
        }
    }
}

/** Half-round porch of columns opening from the wall behind it: steps, columns, a flat roof with a mosaic or a
 * planted balcony; `a0` is where the half circle starts (it runs half a turn on from there) */
static void round_porch(mesh *m, float cx, float cz, float a0, float r, float col_h, int steps, color_t wall,
    color_t top, unsigned int seed)
{
    for (int k = 0; k < steps; k++) {
        shape_sector_block(m, cx, cz, 0, r + 0.12f * (steps - k), a0, a0 + PI_F, 0, 0.05f * (k + 1), wall, wall);
    }
    float base = 0.05f * steps;
    shape_sector_block(m, cx, cz, 0, r + 0.02f, a0, a0 + PI_F, 0, base + 0.02f, wall, wall);
    for (int i = 0; i < 5; i++) {
        float a = a0 + PI_F * (0.1f + 0.8f * i / 4);
        column(m, cx + (r - 0.06f) * cosf(a), cz + (r - 0.06f) * sinf(a), base, col_h, 0.045f, COL_IONIC, wall);
    }
    shape_sector_block(m, cx, cz, 0, r + 0.03f, a0, a0 + PI_F, col_h, col_h + 0.08f, color_scale(wall, 0.92f), wall);
    shape_sector_block(m, cx, cz, 0, r - 0.06f, a0, a0 + PI_F, col_h + 0.08f, col_h + 0.085f, top, top);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= 10; i++) {
        float a = a0 + PI_F * i / 10;
        mesh_box_c(m, cx + r * cosf(a), cz + r * sinf(a), 0.014f, 0.014f, col_h + 0.08f, col_h + 0.16f, wall, wall);
    }
    shape_sector_block(m, cx, cz, r - 0.03f, r + 0.03f, a0, a0 + PI_F, col_h + 0.16f, col_h + 0.18f, wall, wall);
    mesh_set_detail(m, old);
    (void) seed;
}

/** Bushy dark conifer, as the game's gardens have */
static void garden_pine(mesh *m, float x, float z, float y, float h, unsigned int seed)
{
    color_t leaf = PATTERN_COLOR(PATTERN_FOLIAGE, color_vary(0x34642a, seed, 0.08f));
    const float wide = fminf(h * 0.24f, 0.19f);
    beam(m, v3(x, y, z), v3(x, y + h * 0.2f, z), 0.025f, WOOD_DARK);
    // a column of foliage, widest low down, with tufts that stick out all round
    float pr[] = { 0.3f * wide, 0.85f * wide, 0.95f * wide, 0.8f * wide, 0.55f * wide, 0.25f * wide, 0 };
    float ph[] = { 0.1f * h, 0.18f * h, 0.36f * h, 0.56f * h, 0.76f * h, 0.92f * h, h };
    shape_lathe(m, x, y, z, pr, ph, 7, 9, color_scale(leaf, 0.8f), 1);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 26; i++) {
        float t = (i + 0.5f) / 26, a = 2.4f * i, r = wide * (t < 0.3f ? 0.85f : 1.12f - 0.95f * t) * (0.75f + 0.3f * rnd(seed, i));
        float tuft = wide * (0.42f - 0.2f * t) * (0.8f + 0.5f * rnd(seed, i + 30));
        mesh_blob(m, x + r * cosf(a), y + h * (0.13f + 0.8f * t), z + r * sinf(a), tuft, tuft * 1.5f, tuft,
            color_scale(leaf, 0.75f + 0.5f * rnd(seed, i + 60)));
    }
    mesh_set_detail(m, old);
}

static void urn(mesh *m, float x, float z, float y, float h, color_t c)
{
    float pr[] = { 0.3f, 0.5f, 0.35f, 0.5f, 0.45f };
    float ph[] = { 0, 0.4f, 0.7f, 0.9f, 1.0f };
    float r[5], hh[5];
    for (int i = 0; i < 5; i++) {
        r[i] = pr[i] * h * 0.6f;
        hh[i] = ph[i] * h;
    }
    shape_lathe(m, x, y, z, r, hh, 5, 8, c, 2);
}

/** Pierced white balustrade from a to b on a solid plinth: panels of crossed bars between posts under a heavy rail */
static void pierced_balustrade(mesh *m, vec3 a, vec3 b, float plinth, float top, int panels, color_t c)
{
    vec3 d = v3_sub(b, a);
    float len = v3_length(d);
    d = v3_scale(d, 1 / len);
    vec3 n = v3(-d.z, 0, d.x);
    color_t shade = color_scale(c, 0.86f);
#define ON(s, y) v3(a.x + d.x * (s), (y), a.z + d.z * (s))
    int along_x = fabsf(d.x) > fabsf(d.z);
    float lx = fminf(a.x, b.x), ux = fmaxf(a.x, b.x), lz = fminf(a.z, b.z), uz = fmaxf(a.z, b.z);
#define COURSE(half, y0, y1) mesh_box(m, lx - (along_x ? 0 : (half)), y0, lz - (along_x ? (half) : 0), \
        ux + (along_x ? 0 : (half)), y1, uz + (along_x ? (half) : 0), shade, c)
    COURSE(0.05f, 0, plinth - 0.03f);
    COURSE(0.07f, plinth - 0.03f, plinth);
    COURSE(0.045f, top - 0.055f, top);
#undef COURSE
    float y0 = plinth, y1 = top - 0.055f, w = len / panels;
    for (int i = 0; i <= panels; i++) {
        vec3 p = ON(w * i, 0);
        mesh_box_c(m, p.x, p.z, 0.055f, 0.055f, plinth, top + 0.015f, shade, c);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < panels; i++) {
        float s0 = w * i + 0.055f, s1 = w * (i + 1) - 0.055f, h = y1 - y0;
        int count = (int) ((s1 - s0 + h) / 0.085f);
        for (int k = 1; k < count; k++) {
            float s = s0 - h + (s1 - s0 + h) * k / count;
            // a bar that rises to the right and its mirror image, cut off at the posts
            float ya = y0 + (s < s0 ? s0 - s : 0), yb = y0 + (s + h > s1 ? s1 - s : h);
            float sa = s < s0 ? s0 : s, sb = s + h > s1 ? s1 : s + h;
            for (int mirror = 0; mirror < 2; mirror++) {
                float p0 = mirror ? s0 + s1 - sa : sa, p1 = mirror ? s0 + s1 - sb : sb;
                vec3 p = ON(p0, ya - 0.012f), q = ON(p1, yb - 0.012f), r = ON(p1, yb + 0.012f), t = ON(p0, ya + 0.012f);
                mesh_quad_out(m, p, q, r, t, v3_sub(p, n), c);
                mesh_quad_out(m, p, q, r, t, v3_add(p, n), shade);
            }
        }
    }
    mesh_set_detail(m, old);
#undef ON
}

/** Low arched window in two halves of leaded blue glass, w wide and h high */
static void lunette(mesh *m, float x, float z, int face, float y, float w, float h, color_t frame)
{
    enum { ARC = 12 };
    float a = w / 2, foot = h * 0.35f, b = h - foot, rim[ARC + 3][2];
    rim[0][0] = a;
    rim[ARC + 2][0] = -a;
    rim[0][1] = rim[ARC + 2][1] = y;
    for (int i = 0; i <= ARC; i++) {
        float t = PI_F * i / ARC;
        rim[i + 1][0] = a * cosf(t);
        rim[i + 1][1] = y + foot + b * sinf(t);
    }
    vec3 c = wall_pt(x, z, face, 0, y, 0.005f);
    for (int i = 0; i < ARC + 2; i++) {
        mesh_tri_out(m, c, wall_pt(x, z, face, rim[i][0], rim[i][1], 0.005f), wall_pt(x, z, face, rim[i + 1][0], rim[i + 1][1], 0.005f),
            wall_pt(x, z, face, 0, y, -1), WINDOW_GLASS);
    }
    int old = mesh_set_detail(m, 1);
    for (int k = -7; k <= 7; k++) {
        // leads: slanting both ways, as far as the glass goes
        for (int dir = -1; dir <= 1; dir += 2) {
            float s0 = k * w / 8, first = -1, last = -1;
            for (int i = 0; i <= 24; i++) {
                float t = h * i / 24, s = s0 + dir * t * 0.8f, q = t > foot ? 1 - (t - foot) * (t - foot) / (b * b) : 1;
                if (q > 0 && fabsf(s) <= a * sqrtf(q)) {
                    first = first < 0 ? t : first;
                    last = t;
                }
            }
            if (last > first) {
                const float lead[2][2] = { { s0 + dir * first * 0.8f, y + first }, { s0 + dir * last * 0.8f, y + last } };
                decor_ribbon(m, x, z, face, lead, 2, 0.011f, 0.009f, 0xe9e8e4);
            }
        }
    }
    mesh_set_detail(m, old);
    decor_ribbon(m, x, z, face, (const float (*)[2]) rim, ARC + 3, 0.035f, 0.016f, frame);
    wall_box(m, x, z, face, -0.035f, 0.035f, y, y + h, 0, 0.02f, color_scale(frame, 0.86f), frame);
    wall_box(m, x, z, face, -a - 0.03f, a + 0.03f, y - 0.03f, y, 0, 0.035f, color_scale(frame, 0.86f), frame);
}

/** Clay pot with a spiky green plant */
static void potted_agave(mesh *m, float x, float z, float y, float s, unsigned int seed)
{
    float pr[] = { 0.4f * s, 0.62f * s, 0.66f * s, 0.74f * s, 0.55f * s };
    float ph[] = { 0, 0.3f * s, 0.62f * s, 0.72f * s, 0.68f * s };
    shape_lathe(m, x, y, z, pr, ph, 5, 9, 0xd99c62, 2);
    for (int i = 0; i < 11; i++) {
        float a = 2.4f * i, lean = 0.35f + 0.5f * rnd(seed, i), r = s * 0.1f;
        vec3 foot = v3(x + cosf(a) * r, y + 0.66f * s, z + sinf(a) * r);
        vec3 tip = v3(x + cosf(a) * s * 1.3f * lean, y + (1.9f - 0.8f * lean) * s, z + sinf(a) * s * 1.3f * lean);
        vec3 side = v3(-sinf(a) * s * 0.13f, 0, cosf(a) * s * 0.13f);
        color_t leaf = color_scale(0x3a8a5a, 0.8f + 0.4f * rnd(seed, i + 20));
        mesh_tri_out(m, v3_sub(foot, side), v3_add(foot, side), tip, v3(x, y, z), leaf);
        mesh_tri_out(m, v3_sub(foot, side), v3_add(foot, side), tip, v3(foot.x * 2 - x, y + 3 * s, foot.z * 2 - z), leaf);
    }
}

/**
 * Governor's palace as the game draws it: a great white house with its gable to the court, a round porch of
 * columns on a flight of round steps, a planted balcony over it under a curved moulding and a lunette of leaded glass; a lower wing to
 * the east with an arched hall; a long two-storeyed gallery in the west that turns the corner to the house, before it a
 * pool with a fountain. The court is closed by pierced white balustrades with a gate between two statues on
 * round pedestals.
 */
static void governors_palace(mesh *m, unsigned int seed)
{
    color_t wall = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xf6f2e6, seed, 0.02f));
    color_t white = color_vary(0xf7f4ec, seed + 1, 0.02f);
    color_t shade = color_scale(white, 0.86f);
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xcf6f34, seed + 2, 0.03f));
    color_t pink = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xe28f82, seed + 3, 0.03f));
    color_t sand = PATTERN_COLOR(PATTERN_SAND, color_vary(0xd6d092, seed + 4, 0.03f));
    color_t lawn = PATTERN_COLOR(PATTERN_GRASS, color_vary(0x74902c, seed + 5, 0.04f));
    const float g = 0.03f;

    // sand round the outside, a white kerb, pink paving; a sandy path to the gate
    mesh_box(m, 0.01f, 0, 0.01f, 4.99f, 0.012f, 4.99f, sand, sand);
    mesh_box(m, 0.14f, 0, 0.14f, 4.985f, 0.026f, 4.86f, shade, white);
    mesh_flat(m, 0.17f, 0.17f, 4.96f, 4.83f, g, pink);
    mesh_flat(m, 2.62f, 4.1f, 3.14f, 4.86f, g + 0.003f, sand);
    // lawns behind the houses
    mesh_flat(m, 0.3f, 0.22f, 1.5f, 0.88f, g + 0.004f, lawn);
    mesh_flat(m, 3.9f, 0.22f, 4.86f, 0.52f, g + 0.004f, lawn);

    // the west gallery and its return to the house: walls, a roof that slopes to the court and turns the corner
    const float gx0 = 0.25f, gx1 = 0.88f, gz0 = 0.95f, gz1 = 1.48f, gs = 4.5f, low = 0.79f, high = 1.1f, hx = 1.56f;
    mesh_box(m, gx0 - 0.02f, 0, gz0 - 0.02f, gx1 + 0.03f, 0.08f, gs + 0.02f, shade, white);
    mesh_box(m, gx0, 0.08f, gz0, gx1, low, gs, wall, wall);
    mesh_box(m, gx1, 0, gz0 - 0.02f, hx, 0.08f, gz1 + 0.03f, shade, white);
    mesh_box(m, gx1, 0.08f, gz0, hx, low, gz1, wall, wall);
    mesh_quad_out(m, v3(gx0, low, gz0), v3(gx0, low, gs), v3(gx0, high - 0.03f, gs), v3(gx0, high - 0.03f, gz0), v3(1, 1, 2), wall);
    mesh_quad_out(m, v3(gx0, low, gz0), v3(hx, low, gz0), v3(hx, high - 0.03f, gz0), v3(gx0, high - 0.03f, gz0), v3(1, 1, 2), wall);
    mesh_tri_out(m, v3(gx0, low, gs), v3(gx1, low, gs), v3(gx0, high - 0.03f, gs), v3(0.5f, 0.8f, 2), wall);
    const float o = 0.06f, rx0 = gx0 - 0.03f, rx1 = gx1 + o, rz0 = gz0 - 0.03f, rz1 = gz1 + o, rs = gs + 0.05f;
    vec3 below = v3(0.6f, -2, 2), above = v3(0.6f, 5, 2);
    for (int under = 0; under < 2; under++) {
        float t = under ? 0.028f : 0;
        vec3 side = under ? above : below;
        color_t c = under ? color_scale(0xcf6f34, 0.55f) : roof;
        mesh_quad_out(m, v3(rx0, high - t, rs), v3(rx1, low - t, rs), v3(rx1, low - t, rz1), v3(rx0, high - t, rz0), side, c);
        mesh_quad_out(m, v3(rx0, high - t, rz0), v3(rx1, low - t, rz1), v3(hx, low - t, rz1), v3(hx, high - t, rz0), side, c);
    }
    color_t edge = color_scale(0xcf6f34, 0.7f);
    beam(m, v3(rx0, high, rz0), v3(rx0, high, rs), 0.018f, roof);
    beam(m, v3(rx0, high, rz0), v3(hx, high, rz0), 0.018f, roof);
    beam(m, v3(rx0, high, rz0), v3(rx1, low, rz1), 0.016f, roof);
    beam(m, v3(rx1, low - 0.014f, rz1), v3(rx1, low - 0.014f, rs), 0.014f, edge);
    beam(m, v3(rx1, low - 0.014f, rz1), v3(hx, low - 0.014f, rz1), 0.014f, edge);
    beam(m, v3(rx0, high - 0.014f, rs), v3(rx1, low - 0.014f, rs), 0.014f, edge);
    // its bays: dark windows above, green shutters below, a doorway in the middle and one by the corner
    const float zm = (gz1 + gs) / 2, half = (gs - gz1) / 2;
    enum { BAYS = 8 };
    for (int i = 0; i <= BAYS; i++) {
        float s = -half + 0.03f + (half * 2 - 0.06f) * i / BAYS;
        wall_box(m, gx1, zm, FACE_EAST, s - 0.038f, s + 0.038f, 0.08f, low - 0.02f, 0, 0.035f, shade, white);
        wall_box(m, gx1, zm, FACE_EAST, s - 0.05f, s + 0.05f, low - 0.07f, low - 0.02f, 0, 0.05f, shade, white);
        if (i == BAYS) {
            break;
        }
        s += (half * 2 - 0.06f) / BAYS / 2;
        wall_quad(m, gx1, zm, FACE_EAST, s - 0.1f, s + 0.1f, 0.5f, low - 0.06f, 0.004f, WINDOW_GLASS);
        wall_box(m, gx1, zm, FACE_EAST, s - 0.006f, s + 0.006f, 0.5f, low - 0.06f, 0, 0.01f, white, white);
        wall_box(m, gx1, zm, FACE_EAST, s - 0.14f, s + 0.14f, 0.45f, 0.48f, 0, 0.03f, shade, white);
        if (i == 0 || i == 3) {
            wall_quad(m, gx1, zm, FACE_EAST, s - 0.1f, s + 0.1f, 0.08f, 0.43f, 0.004f, WINDOW);
        } else {
            wall_quad(m, gx1, zm, FACE_EAST, s - 0.1f, s + 0.1f, 0.13f, 0.42f, 0.004f, 0x2f7d66);
            for (int k = 1; k < 7; k++) {
                wall_box(m, gx1, zm, FACE_EAST, s - 0.09f, s + 0.09f, 0.13f + 0.041f * k, 0.14f + 0.041f * k, 0, 0.01f, 0x276a56, 0x3a917a);
            }
            wall_box(m, gx1, zm, FACE_EAST, s - 0.008f, s + 0.008f, 0.13f, 0.42f, 0, 0.012f, 0x276a56, 0x276a56);
        }
    }
    for (int i = 0; i < 2; i++) {
        float x = 1.06f + 0.32f * i;
        window(m, x, gz1, 0.5f, 0.13f, 0.2f, FACE_SOUTH, 0, white);
        wall_quad(m, x, gz1, FACE_SOUTH, -0.08f, 0.08f, 0.12f, 0.42f, 0.004f, 0x58bfa4);
        wall_box(m, x, gz1, FACE_SOUTH, -0.006f, 0.006f, 0.12f, 0.42f, 0, 0.01f, 0x3a917a, 0x3a917a);
        wall_box(m, x + 0.16f, gz1, FACE_SOUTH, -0.03f, 0.03f, 0.08f, low - 0.02f, 0, 0.03f, shade, white);
    }
    // its other sides
    for (int i = 0; i < 9; i++) {
        window(m, gx0, 1.25f + 0.38f * i, 0.62f, 0.09f, 0.14f, FACE_WEST, 1, white);
        if (i % 3 != 1) {
            window(m, gx0, 1.25f + 0.38f * i, 0.22f, 0.09f, 0.14f, FACE_WEST, 1, white);
        }
    }
    for (int i = 0; i < 3; i++) {
        window(m, 0.5f + 0.38f * i, gz0, 0.6f, 0.09f, 0.14f, FACE_NORTH, 1, white);
    }
    window(m, 0.56f, gs, 0.62f, 0.08f, 0.14f, FACE_SOUTH, 1, white);
    decor_arch_frame(m, 0.5f, gs, FACE_SOUTH, 0, g, 0.21f, 0.09f, 0.055f, 0.03f, 0xa8402c);
    window(m, 0.5f, gs + 0.004f, g, 0.18f, 0.27f, FACE_SOUTH, 1, 0xa8402c);

    // the great house
    const float x0 = hx, x1 = 3.83f, z0 = 0.35f, z1 = 1.9f, eave = 1.52f, rise = 0.37f, xm = (x0 + x1) / 2;
    mesh_box(m, x0, 0, z0, x1, eave, z1, wall, wall);
    mesh_box(m, x0 - 0.025f, 0, z0 - 0.025f, x1 + 0.025f, 0.09f, z1 + 0.025f, shade, white);
    shape_roof(m, x0, z0, x1, z1, eave, rise, SHAPE_ROOF_GABLE_Z, 0.07f, roof, wall);
    for (int side = -1; side <= 1; side += 2) {
        wall_box(m, xm, z1, FACE_SOUTH, side * 1.09f - 0.04f, side * 1.09f + 0.04f, 0.09f, eave - 0.02f, 0, 0.022f, shade, white);
        window(m, xm + side * 0.88f, z1, 1.3f, 0.09f, 0.16f, FACE_SOUTH, 1, white);
        window(m, xm + side * 0.88f, z1, 0.72f, 0.09f, 0.16f, FACE_SOUTH, 1, white);
    }
    // the moulding: high over the middle, down on both sides, a scroll at each end
    enum { WAVE = 28 };
    float wave[WAVE + 1][2];
    for (int i = 0; i <= WAVE; i++) {
        float s = -1.04f + 2.08f * i / WAVE, q = fabsf(s);
        wave[i][0] = s;
        wave[i][1] = q < 0.62f ? 1.58f + 0.12f * cosf(q / 0.62f * PI_F) : 1.46f + 0.05f * (1 - cosf((q - 0.62f) / 0.42f * PI_F));
    }
    decor_ribbon(m, xm, z1, FACE_SOUTH, (const float (*)[2]) wave, WAVE + 1, 0.05f, 0.03f, white);
    for (int i = 0; i <= WAVE; i++) {
        wave[i][1] -= 0.036f;
    }
    decor_ribbon(m, xm, z1, FACE_SOUTH, (const float (*)[2]) wave, WAVE + 1, 0.02f, 0.018f, color_scale(white, 0.6f));
    lunette(m, xm + 0.02f, z1, FACE_SOUTH, 1.2f, 0.78f, 0.36f, white);
    for (int row = 0; row < 2; row++) {
        for (int i = 0; i < 4; i++) {
            window(m, 1.95f + 0.5f * i, z0, 0.42f + 0.6f * row, 0.12f, 0.2f, FACE_NORTH, 1, white);
        }
        window(m, x0, 0.65f, 0.42f + 0.6f * row, 0.12f, 0.2f, FACE_WEST, 1, white);
    }
    window(m, x0, 1.22f, 1.2f, 0.12f, 0.2f, FACE_WEST, 1, white);
    // the round steps, the porch, its doors in the shade
    const float px = 2.72f, pz = z1, floor = 0.27f, cap = 1.06f;
    for (int k = 0; k < 6; k++) {
        shape_sector_block(m, px, pz, 0, 1.07f - 0.085f * k, 0, PI_F, 0, floor * (k + 1) / 6, shade, white);
    }
    wall_box(m, px, z1, FACE_SOUTH, -0.5f, 0.5f, floor, cap, 0, 0.012f, color_scale(white, 0.72f), white);
    for (int i = -1; i <= 1; i++) {
        float h = i ? 0.4f : 0.56f;
        window(m, px + i * 0.31f, z1 + 0.014f, floor, i ? 0.13f : 0.24f, h, FACE_SOUTH, 1, white);
        decor_arch_frame(m, px + i * 0.31f, z1 + 0.012f, FACE_SOUTH, 0, floor, floor + h - (i ? 0.065f : 0.12f), i ? 0.072f : 0.13f, 0.03f, 0.02f, white);
    }
    for (int i = 0; i < 5; i++) {
        float a = PI_F * (0.09f + 0.82f * i / 4);
        column(m, px + 0.48f * cosf(a), pz + 0.48f * sinf(a), floor, cap, 0.05f, COL_IONIC, white);
    }
    // the balcony: a thick parapet with panels, pots with plants
    shape_sector_block(m, px, pz, 0, 0.58f, 0, PI_F, cap, cap + 0.06f, shade, white);
    shape_sector_block(m, px, pz, 0, 0.62f, 0, PI_F, cap + 0.06f, cap + 0.09f, shade, white);
    shape_sector_block(m, px, pz, 0.53f, 0.585f, 0, PI_F, cap + 0.09f, cap + 0.2f, shade, white);
    shape_sector_block(m, px, pz, 0.51f, 0.61f, 0, PI_F, cap + 0.2f, cap + 0.235f, shade, white);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= 8; i++) {
        float a = PI_F * i / 8;
        shape_sector_block(m, px, pz, 0.58f, 0.605f, a - 0.05f, a + 0.05f, cap + 0.09f, cap + 0.2f, shade, white);
    }
    mesh_set_detail(m, old);
    potted_agave(m, px - 0.25f, pz + 0.2f, cap + 0.09f, 0.1f, seed + 6);
    potted_agave(m, px + 0.22f, pz + 0.25f, cap + 0.09f, 0.1f, seed + 7);

    // the east wing: an arched hall with a curtain, a lunette over it
    const float ex1 = 4.78f, ez0 = 0.6f, top = 1.3f, em = (x1 + ex1) / 2;
    mesh_box(m, x1, 0, ez0, ex1, top, z1 - 0.18f, wall, wall);
    decor_arcade(m, em, z1, FACE_SOUTH, -(ex1 - x1) / 2, (ex1 - x1) / 2, 0, top, 1, 0.31f, 0.05f, 0.5f, 0.17f, wall, 0x6e3d22);
    mesh_quad_out(m, v3(ex1, 0, z1 - 0.18f), v3(ex1, 0, z1), v3(ex1, top, z1), v3(ex1, top, z1 - 0.18f), v3(em, 0.5f, 1.8f), wall);
    mesh_box(m, x1 + 0.02f, 0, ez0 - 0.025f, ex1 + 0.025f, 0.09f, z1 - 0.18f, shade, white);
    shape_roof(m, x1, ez0, ex1, z1, top, 0.18f, SHAPE_ROOF_GABLE_Z, 0.06f, roof, wall);
    decor_arch_frame(m, em, z1, FACE_SOUTH, 0, 0.05f, 0.5f, 0.32f, 0.05f, 0.022f, white);
    lunette(m, em, z1, FACE_SOUTH, 0.94f, 0.62f, 0.26f, white);
    // the hall's back wall: a mosaic in red and gold; a statue before it
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        for (int k = 0; k < 11; k++) {
            float s = -0.27f + 0.06f * i, y = 0.09f + 0.06f * k;
            if (y > 0.5f && s * s + (y - 0.47f) * (y - 0.47f) > 0.08f) {
                continue;
            }
            static const color_t TESSERA[4] = { 0xc26a2a, 0x8f3a20, 0xd9a03c, 0x4e6a4a };
            wall_quad(m, em + (k & 1) * 0.03f, z1 - 0.168f, FACE_SOUTH, s, s + 0.042f, y, y + 0.042f, 0.004f, TESSERA[hash(seed + (unsigned int) (i * 13 + k)) & 3]);
        }
    }
    mesh_set_detail(m, old);
    mesh_box_c(m, em + 0.17f, z1 - 0.06f, 0.06f, 0.06f, 0.05f, 0.2f, shade, white);
    statue_fig(m, em + 0.17f, z1 - 0.06f, 0.2f, 0.36f, white, POSE_VENUS, FACE_SOUTH, white);
    for (int i = 0; i < 4; i++) {
        window(m, ex1, 1.67f - 0.29f * i, 0.96f, 0.08f, 0.12f, FACE_EAST, 1, white);
        window(m, ex1, 1.67f - 0.29f * i, 0.5f, 0.08f, 0.12f, FACE_EAST, 1, white);
    }
    window(m, em - 0.2f, ez0, 0.7f, 0.12f, 0.2f, FACE_NORTH, 1, white);
    window(m, em + 0.2f, ez0, 0.7f, 0.12f, 0.2f, FACE_NORTH, 1, white);

    // the pool before the gallery: a white rim, blue tiles, a fountain in the middle
    const float wx0 = 1.03f, wx1 = 1.6f, wz0 = 1.72f, wz1 = 4.12f;
    mesh_box(m, wx0, 0, wz0, wx1, 0.09f, wz1, shade, white);
    mesh_box(m, wx0 + 0.07f, 0.08f, wz0 + 0.07f, wx1 - 0.07f, 0.092f, wz1 - 0.07f, 0x3f74d8, 0x3f74d8);
    mesh_flat(m, wx0 + 0.09f, wz0 + 0.09f, wx1 - 0.09f, wz1 - 0.09f, 0.094f, PATTERN_COLOR(PATTERN_WATER, 0xa8bdf2));
    mesh_flat(m, 0.93f, 1.52f, 1.72f, 1.7f, g + 0.006f, PATTERN_COLOR(PATTERN_PAVING, white));
    float br[] = { 0.05f, 0.045f, 0.16f, 0.19f, 0.175f, 0.03f }, bh[] = { 0, 0.12f, 0.17f, 0.2f, 0.2f, 0.18f };
    shape_lathe(m, 1.32f, 0.09f, 3.0f, br, bh, 6, 14, white, 0);
    shape_sector_block(m, 1.32f, 3.0f, 0, 0.165f, 0, 2 * PI_F, 0.27f, 0.278f, 0x8fb2ea, 0x9fc0f0);
    float jr[] = { 0.018f, 0.022f, 0.012f, 0 }, jh[] = { 0, 0.05f, 0.14f, 0.2f };
    shape_lathe(m, 1.32f, 0.278f, 3.0f, jr, jh, 4, 7, 0xdfeaff, 0);
    // lawns round the steps with a white kerb, trees and flowers on them
    for (int i = 0; i < 20; i++) {
        float a0 = PI_F * i / 20, a1 = PI_F * (i + 1) / 20, r0 = 1.45f, r1 = 1.45f;
        if (px + r0 * cosf(a0) < 1.78f) {
            r0 = (1.78f - px) / cosf(a0);
        }
        if (px + r1 * cosf(a1) < 1.78f) {
            r1 = (1.78f - px) / cosf(a1);
        }
        vec3 p = v3(px + r0 * cosf(a0), g + 0.012f, pz + r0 * sinf(a0)), q = v3(px + r1 * cosf(a1), g + 0.012f, pz + r1 * sinf(a1));
        mesh_tri_out(m, v3(px, g + 0.012f, pz), p, q, v3(px, -1, pz), lawn);
        beam(m, p, q, 0.022f, white);
    }
    garden_pine(m, 1.95f, 2.62f, g, 0.95f, seed + 8);
    garden_pine(m, 3.86f, 2.6f, g, 1.02f, seed + 9);
    garden_pine(m, 3.92f, 3.52f, g, 0.68f, seed + 10);
    static const float SHRUB[7][3] = { { 4.12f, 2.2f, 0.08f }, { 3.6f, 2.95f, 0.09f }, { 3.42f, 3.08f, 0.07f }, { 2.1f, 3.02f, 0.08f }, { 1.9f, 2.25f, 0.07f },
        { 4.3f, 3.0f, 0.1f }, { 4.62f, 4.05f, 0.09f } };
    for (int i = 0; i < 7; i++) {
        shrub(m, SHRUB[i][0], SHRUB[i][1], g, SHRUB[i][2], i & 1 ? ROSE : 0xf0e060, seed + 11 + (unsigned int) i);
    }
    // a white flower box and a flowering bush inside the gate
    mesh_box(m, 2.02f, 0, 3.12f, 2.42f, 0.09f, 3.36f, shade, white);
    mesh_flat(m, 2.05f, 3.15f, 2.39f, 3.33f, 0.093f, 0x5a4a2c);
    for (int i = 0; i < 8; i++) {
        shrub(m, 2.09f + 0.08f * (i % 4) + 0.02f * (i / 4), 3.2f + 0.09f * (i / 4), 0.09f, 0.045f, i % 3 ? 0xf4e468 : 0xf6f2ea, seed + 20 + (unsigned int) i);
    }
    for (int i = 0; i < 7; i++) {
        float a = 2.4f * i, r = 0.03f * i;
        shrub(m, 3.2f + r * cosf(a), 3.5f + r * sinf(a), g + 0.1f * rnd(seed + 30, i), 0.09f, i & 1 ? 0xefe6a8 : 0xf6f2ea, seed + 30 + (unsigned int) i);
    }

    // the balustrades, with pots on their ledges
    pierced_balustrade(m, v3(0.94f, 0, 4.42f), v3(2.27f, 0, 4.42f), 0.2f, 0.62f, 2, white);
    pierced_balustrade(m, v3(3.53f, 0, 4.38f), v3(4.9f, 0, 4.38f), 0.26f, 0.67f, 2, white);
    pierced_balustrade(m, v3(4.9f, 0, 4.38f), v3(4.9f, 0, 0.7f), 0.26f, 0.67f, 5, white);
    pierced_balustrade(m, v3(4.9f, 0, 0.7f), v3(4.9f, 0, 0.16f), 0.26f, 0.67f, 1, white);
    pierced_balustrade(m, v3(4.9f, 0, 0.16f), v3(3.86f, 0, 0.16f), 0.26f, 0.67f, 2, white);
    pierced_balustrade(m, v3(1.52f, 0, 0.16f), v3(0.25f, 0, 0.16f), 0.26f, 0.67f, 2, white);
    pierced_balustrade(m, v3(0.25f, 0, 0.16f), v3(0.25f, 0, 0.9f), 0.26f, 0.67f, 1, white);
    for (int i = 0; i < 5; i++) {
        float z = 4.24f - 0.74f * i;
        float vr[] = { 0.03f, 0.06f, 0.065f, 0.05f }, vh[] = { 0, 0.03f, 0.05f, 0.045f };
        shape_lathe(m, 4.8f, g, z, vr, vh, 4, 8, white, 2);
        shrub(m, 4.8f, z, g + 0.04f, 0.045f, 0, seed + 40 + (unsigned int) i);
    }
    potted_agave(m, 1.27f, 4.62f, g, 0.1f, seed + 50);
    potted_agave(m, 1.78f, 4.62f, g, 0.1f, seed + 51);
    potted_agave(m, 1.76f, 3.45f, g, 0.09f, seed + 52);
    potted_agave(m, 0.98f, 4.28f, 0.03f, 0.09f, seed + 53);
    shrub(m, 0.8f, 0.55f, g, 0.13f, ROSE, seed + 54);
    shrub(m, 1.2f, 0.5f, g, 0.1f, 0xf0e060, seed + 55);
    garden_pine(m, 0.5f, 0.5f, g, 0.8f, seed + 56);

    // the gate: statues on round pedestals, two iron leaves that stand open
    for (int k = 0; k < 2; k++) {
        float x = k ? 3.33f : 2.47f, z = 4.42f;
        float pr[] = { 0.21f, 0.21f, 0.19f, 0.15f, 0.14f, 0.14f, 0.165f, 0.165f, 0.145f, 0.145f, 0.175f, 0.18f, 0 };
        float ph[] = { 0, 0.13f, 0.17f, 0.19f, 0.22f, 0.56f, 0.58f, 0.61f, 0.63f, 0.69f, 0.71f, 0.76f, 0.76f };
        shape_lathe(m, x, 0, z, pr, ph, 13, 18, white, 0);
        statue_fig(m, x, z, 0.76f, 0.52f, white, k ? POSE_VENUS : POSE_ORATOR, FACE_SOUTH, white);
        float dir = k ? -1 : 1, hinge = x + dir * 0.15f, a = 1.05f;
        vec3 d = v3(dir * cosf(a), 0, -sinf(a));
        vec3 last = v3(hinge, 0.42f, z);
        for (int i = 0; i <= 5; i++) {
            float s = 0.36f * i / 5, y = 0.42f + 0.16f * sinf(PI_F / 2 * i / 5);
            vec3 p = v3(hinge + d.x * s, 0.07f, z + d.z * s), q = v3(p.x, y, p.z);
            beam(m, p, q, 0.008f, 0x35332f);
            if (i) {
                beam(m, last, q, 0.011f, 0xe4e0d6);
            }
            last = q;
        }
        beam(m, v3(hinge, 0.1f, z), v3(hinge + d.x * 0.36f, 0.1f, z + d.z * 0.36f), 0.01f, 0x35332f);
        beam(m, v3(hinge, 0.3f, z), v3(hinge + d.x * 0.36f, 0.3f, z + d.z * 0.36f), 0.01f, 0x35332f);
    }
}

static void governors_house(mesh *m, unsigned int seed)
{
    // as the game draws it: a white two-storey house across the back under a hipped roof, a smaller east wing
    // with an open colonnade, a lower front wing with arches, a round porch of columns with a mosaic on its
    // roof and curved steps into a paved court; a lawn, pines, white balustrades and pink paving at the edges
    color_t wall = color_vary(0xeee8dc, seed, 0.02f);
    color_t roof = color_vary(0xc8704a, seed + 1, 0.04f);
    color_t pink = color_vary(0xd8968c, seed + 2, 0.03f);
    color_t sand = color_vary(0xd8cc9c, seed + 3, 0.03f);
    mesh_box(m, 0.03f, 0, 0.03f, 2.97f, 0.02f, 2.97f, sand, sand);
    mesh_box(m, 0.04f, 0.02f, 2.74f, 0.75f, 0.03f, 2.96f, pink, pink);
    mesh_box(m, 1.95f, 0.02f, 2.74f, 2.6f, 0.03f, 2.96f, pink, pink);
    mesh_box(m, 2.74f, 0.02f, 1.6f, 2.96f, 0.03f, 2.3f, pink, pink);
    mesh_box(m, 2.74f, 0.02f, 0.15f, 2.96f, 0.03f, 0.6f, pink, pink);
    mesh_box(m, 2.0f, 0.02f, 1.3f, 2.86f, 0.035f, 2.86f, color_vary(0xe2dab8, seed + 4, 0.03f), color_vary(0xe2dab8, seed + 4, 0.03f));
    mesh_box(m, 1.2f, 0.02f, 2.3f, 2.1f, 0.045f, 2.86f, color_vary(0x5a7a32, seed + 5, 0.04f), color_vary(GRASS, seed + 5, 0.05f));
    // the main house
    palace_block(m, 0.55f, 0.22f, 2.12f, 1.45f, 1.05f, SHAPE_ROOF_HIP, 0.42f, wall, roof);
    box_windows(m, 0.55f, 0.22f, 2.12f, 1.45f, 0.66f, 0.08f, 0.16f, 0.32f, (1 << FACE_SOUTH) | (1 << FACE_WEST), 0, wall);
    // the east wing, open to the court
    palace_block(m, 2.1f, 0.18f, 2.66f, 1.2f, 0.88f, SHAPE_ROOF_HIP, 0.34f, wall, roof);
    wall_quad(m, 2.38f, 1.2f, FACE_SOUTH, -0.22f, 0.22f, 0.06f, 0.6f, 0.004f, 0x3a3530);
    for (int i = 0; i < 3; i++) {
        column(m, 2.18f + 0.2f * i, 1.26f, 0.04f, 0.62f, 0.035f, COL_TUSCAN, wall);
    }
    mesh_box(m, 2.1f, 0.62f, 1.2f, 2.66f, 0.7f, 1.32f, wall, wall);
    // the front wing with its arches
    palace_block(m, 0.25f, 1.45f, 1.5f, 2.55f, 0.62f, SHAPE_ROOF_HIP, 0.3f, wall, roof);
    for (int i = 0; i < 4; i++) {
        window(m, 0.45f + 0.28f * i, 2.55f, 0.08f, 0.17f, 0.36f, FACE_SOUTH, 1, wall);
    }
    window(m, 0.25f, 2.0f, 0.24f, 0.14f, 0.22f, FACE_WEST, 1, pink);
    mesh_box(m, 0.23f, 0.56f, 1.43f, 1.52f, 0.6f, 2.57f, pink, pink);
    // the round porch and its steps
    round_porch(m, 1.92f, 1.45f, -PI_F / 4, 0.5f, 0.7f, 3, wall, color_vary(0xd8903a, seed + 6, 0.05f), seed);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float a = -PI_F / 4 + PI_F * (0.1f + 0.2f * i);
        mesh_box_c(m, 1.92f + 0.22f * cosf(a), 1.45f + 0.22f * sinf(a), 0.05f, 0.05f, 0.785f, 0.79f,
            i & 1 ? 0x4a8a4a : 0xc84a2a, i & 1 ? 0x4a8a4a : 0xc84a2a);
    }
    mesh_set_detail(m, old);
    // balustrades on every side, the gate to the court with urns on its posts
    balustrade(m, 0.1f, 2.9f, 1.95f, 2.9f, 0.22f, wall);
    balustrade(m, 2.9f, 0.1f, 2.9f, 1.55f, 0.22f, wall);
    balustrade(m, 2.9f, 2.35f, 2.9f, 2.9f, 0.22f, wall);
    balustrade(m, 2.6f, 2.9f, 2.9f, 2.9f, 0.22f, wall);
    balustrade(m, 0.1f, 0.1f, 0.1f, 2.9f, 0.22f, wall);
    balustrade(m, 0.1f, 0.1f, 2.9f, 0.1f, 0.22f, wall);
    for (int k = 0; k < 4; k++) {
        float x = k < 2 ? 2.9f : (k == 2 ? 1.95f : 2.6f), z = k < 2 ? (k ? 2.35f : 1.55f) : 2.9f;
        mesh_box_c(m, x, z, 0.06f, 0.06f, 0, 0.3f, color_scale(wall, 0.92f), wall);
        urn(m, x, z, 0.3f, 0.14f, wall);
    }
    // pines and potted shrubs
    garden_pine(m, 1.85f, 2.5f, 0.045f, 1.05f, seed + 7);
    garden_pine(m, 2.78f, 0.82f, 0.02f, 1.2f, seed + 8);
    shrub(m, 1.4f, 2.6f, 0.045f, 0.1f, 0, seed + 9);
    shrub(m, 2.75f, 1.35f, 0.02f, 0.09f, 0, seed + 10);
    urn(m, 2.55f, 2.6f, 0.035f, 0.16f, CLAY);
    urn(m, 2.7f, 2.0f, 0.035f, 0.16f, CLAY);
}

/** Low wing with a stone outer wall and white pilasters, its roof falling to the outside */
static void villa_wing(mesh *m, float x0, float z0, float x1, float z1, int outside, color_t wall, color_t stone,
    color_t roof)
{
    const float h = 0.4f;
    mesh_box(m, x0, 0, z0, x1, h, z1, wall, wall);
    int along_x = outside == FACE_NORTH || outside == FACE_SOUTH;
    float len = along_x ? x1 - x0 : z1 - z0;
    float fx = outside == FACE_EAST ? x1 : outside == FACE_WEST ? x0 : (x0 + x1) / 2;
    float fz = outside == FACE_SOUTH ? z1 : outside == FACE_NORTH ? z0 : (z0 + z1) / 2;
    wall_quad(m, fx, fz, outside, -len / 2 + 0.03f, len / 2 - 0.03f, 0.06f, h - 0.06f, 0.004f, stone);
    int n = (int) (len / 0.5f);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= n; i++) {
        float s = -len / 2 + len * i / n;
        wall_box(m, fx, fz, outside, s - 0.03f, s + 0.03f, 0, h, 0, 0.012f, color_scale(wall, 0.92f), wall);
        if (i < n) {
            float pot = s + len / n / 2;
            vec3 p = wall_pt(fx, fz, outside, pot, 0, 0.06f);
            mesh_box_c(m, p.x, p.z, 0.025f, 0.025f, 0, 0.05f, CLAY, CLAY);
            mesh_blob(m, p.x, 0.08f, p.z, 0.035f, 0.035f, 0.035f, LEAF);
        }
    }
    mesh_set_detail(m, old);
    int high = (outside + 2) & 3;
    pent_roof(m, x0 - (outside == FACE_WEST ? 0.05f : 0), z0 - (outside == FACE_NORTH ? 0.05f : 0),
        x1 + (outside == FACE_EAST ? 0.05f : 0), z1 + (outside == FACE_SOUTH ? 0.05f : 0), h + 0.2f, h, high, roof, wall);
}

static void governors_villa(mesh *m, unsigned int seed)
{
    // as the game draws it: a tall hall under a great gable roof facing south, a two-storey front with arches
    // and a pink band, a grey stone east side with a half-round porch of columns carrying a planted balcony,
    // low wings with stone outer walls along the west and south, a garden with pines and a mosaic, balustrades
    color_t wall = color_vary(0xeee8dc, seed, 0.02f);
    color_t roof = color_vary(0xc8704a, seed + 1, 0.04f);
    color_t pink = color_vary(0xc88078, seed + 2, 0.04f);
    color_t stone = color_vary(0x9a968e, seed + 3, 0.03f);
    color_t sand = color_vary(0xd8cc9c, seed + 4, 0.03f);
    mesh_box(m, 0.03f, 0, 0.03f, 3.97f, 0.02f, 3.97f, sand, sand);
    mesh_box(m, 3.62f, 0.02f, 2.6f, 3.96f, 0.03f, 3.4f, pink, pink);
    mesh_box(m, 0.62f, 0.02f, 0.62f, 3.9f, 0.03f, 3.4f, color_vary(0xe0d8bc, seed + 5, 0.03f), color_vary(0xe0d8bc, seed + 5, 0.03f));
    // the low wings along the west and the south
    villa_wing(m, 0.06f, 0.06f, 0.6f, 3.94f, FACE_WEST, wall, stone, roof);
    villa_wing(m, 0.6f, 3.38f, 3.6f, 3.94f, FACE_SOUTH, wall, stone, roof);
    // the hall
    palace_block(m, 0.95f, 0.12f, 2.62f, 2.15f, 1.2f, SHAPE_ROOF_GABLE_Z, 0.6f, wall, roof);
    wall_quad(m, 2.62f, 1.135f, FACE_EAST, -0.98f, 0.98f, 0.06f, 1.2f, 0.004f, stone);
    box_windows(m, 0.95f, 0.12f, 2.62f, 2.15f, 0.82f, 0.08f, 0.16f, 0.32f, 1 << FACE_EAST, 0, wall);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        mesh_box_c(m, 1.42f + 0.18f * i, 2.18f, 0.05f, 0.012f, 1.3f, 1.38f + (i == 2 ? 0.08f : 0), GOLD, GOLD);
    }
    mesh_set_detail(m, old);
    column(m, 2.68f, 0.3f, 0, 1.42f, 0.06f, COL_CORINTHIAN, wall);
    // the two-storey front with its arcade
    const float fx0 = 0.8f, fx1 = 2.38f, fz0 = 2.1f, fz1 = 2.78f, fh = 1.05f;
    mesh_box(m, fx0, 0, fz0, fx1, fh, fz1, wall, wall);
    pent_roof(m, fx0 - 0.04f, fz0, fx1 + 0.04f, fz1 + 0.06f, 1.32f, fh, FACE_NORTH, roof, wall);
    for (int i = 0; i < 6; i++) {
        float x = fx0 + (fx1 - fx0) * (i + 0.5f) / 6;
        window(m, x, fz1, 0.06f, 0.16f, 0.42f, FACE_SOUTH, 1, wall);
        window(m, x, fz1, 0.6f, 0.11f, 0.22f, FACE_SOUTH, 1, wall);
    }
    window(m, fx0, 2.44f, 0.6f, 0.11f, 0.22f, FACE_WEST, 1, wall);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        float x = fx0 + (fx1 - fx0) * (i + 0.5f) / 6, hw = (fx1 - fx0) / 12;
        for (int k = 0; k < 4; k++) {
            float a0 = PI_F * k / 4, a1 = PI_F * (k + 1) / 4;
            beam(m, v3(x - hw * cosf(a0), 0.92f + 0.05f * sinf(a0), fz1 + 0.01f),
                v3(x - hw * cosf(a1), 0.92f + 0.05f * sinf(a1), fz1 + 0.01f), 0.014f, pink);
        }
    }
    mesh_set_detail(m, old);
    // the round porch on the east with its planted balcony
    round_porch(m, 2.62f, 1.35f, -PI_F / 2, 0.52f, 1.0f, 1, wall, color_vary(0xe8e0d0, seed + 6, 0.02f), seed);
    old = mesh_set_detail(m, 1);
    shrub(m, 2.82f, 1.15f, 1.085f, 0.08f, 0, seed + 7);
    shrub(m, 2.85f, 1.55f, 1.085f, 0.07f, ROSE, seed + 8);
    mesh_set_detail(m, old);
    // the garden: a mosaic, pines and shrubs, urns
    mesh_cylinder(m, 3.1f, 2.45f, 0.62f, 0.02f, 0.04f, 18, 0xd8b070, color_vary(0xe0b878, seed + 9, 0.03f));
    mesh_cylinder(m, 3.1f, 2.45f, 0.36f, 0.04f, 0.045f, 14, 0xc86a4a, 0xc86a4a);
    mesh_box(m, 2.4f, 0.02f, 2.85f, 3.55f, 0.05f, 3.35f, color_vary(0x5a7a32, seed + 10, 0.04f), color_vary(GRASS, seed + 10, 0.05f));
    garden_pine(m, 2.6f, 3.0f, 0.05f, 0.7f, seed + 11);
    garden_pine(m, 3.0f, 3.15f, 0.05f, 0.62f, seed + 12);
    garden_pine(m, 3.35f, 3.0f, 0.05f, 0.66f, seed + 13);
    garden_pine(m, 3.62f, 1.6f, 0.02f, 0.95f, seed + 14);
    urn(m, 3.4f, 2.0f, 0.03f, 0.18f, wall);
    urn(m, 3.7f, 2.3f, 0.03f, 0.18f, wall);
    // balustrades on the east and the north, the gate
    balustrade(m, 0.6f, 0.08f, 3.92f, 0.08f, 0.22f, wall);
    balustrade(m, 3.92f, 0.08f, 3.92f, 2.6f, 0.22f, wall);
    balustrade(m, 3.6f, 3.4f, 3.92f, 3.4f, 0.22f, wall);
    for (int k = 0; k < 2; k++) {
        float z = k ? 3.4f : 2.6f;
        mesh_box_c(m, 3.92f, z, 0.06f, 0.06f, 0, 0.3f, color_scale(wall, 0.92f), wall);
        urn(m, 3.92f, z, 0.3f, 0.14f, wall);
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
    // poles on the forecourt; the flags of the four ratings are moving parts
    for (int i = 0; i < 4; i++) {
        float z = 1.55f + 0.95f * i, x = 4.2f;
        mesh_box_c(m, x, z, 0.1f, 0.1f, 0.05f, 0.2f, shade, marble);
        beam(m, v3(x, 0.2f, z), v3(x, 1.35f, z), 0.03f, 0x8a6a3a);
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
            large_temple(out, god_of(b->type), seed);
            return MODEL_FIXED;
        case BUILDING_ORACLE: oracle(out, seed); return MODEL_FIXED;
        case BUILDING_GOVERNORS_HOUSE: governors_house(out, seed); return MODEL_FIXED;
        case BUILDING_GOVERNORS_VILLA: governors_villa(out, seed); return MODEL_FIXED;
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

static void senate_moving(mesh *m, int state, float t)
{
    // the flags of culture, prosperity, peace and favour hang as high as the ratings
    static const color_t FLAG[4] = { 0xe02a20, 0x2a50d0, 0xf0c820, 0x2a2628 };
    for (int i = 0; i < 4; i++) {
        float level = ((state >> (4 + 4 * i)) & 15) / 10.0f, y = 0.54f + 0.78f * level;
        float x = 4.2f, z = 1.55f + 0.95f * i;
        models_cloth(m, v3(x, y, z), v3(x, y - 0.3f, z), v3(0.46f, -0.03f, 0.08f), v3(-0.18f, 0, 1), 0.06f, t + 0.23f * i,
            FLAG[i], color_scale(FLAG[i], 0.8f));
        mesh_box_c(m, x, z, 0.022f, 0.022f, y - 0.31f, y + 0.012f, GOLD, GOLD);
    }
    // people without work sit before the stairs
    static const float X[5] = { 2.9f, 3.25f, 3.0f, 2.6f, 3.45f }, Z[5] = { 4.2f, 4.35f, 4.6f, 4.45f, 4.0f };
    static const float H[5] = { 0.4f, -1.2f, 2.6f, 1.4f, -0.4f };
    static const color_t CLOTH[5] = { 0xf0ece4, 0xd8b888, 0xf4f0e8, 0xb8a080, 0xe8e0d0 };
    for (int i = 0; i < ((state >> 1) & 7) && i < 5; i++) {
        person_idler(m, X[i], 0.05f, Z[i], 0.42f, H[i], CLOTH[i]);
    }
}

void models_religion_moving(mesh *out, const building *b, int state, float t)
{
    if (b->type == BUILDING_ORACLE) {
        models_flames(out, 0.3f, 0.685f, 1.78f, 0.085f, 0.26f, t);
        models_flames(out, 1.32f, 0.685f, 1.82f, 0.085f, 0.26f, t + 0.5f);
    } else {
        senate_moving(out, state, t);
    }
}
