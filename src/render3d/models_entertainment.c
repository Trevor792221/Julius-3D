// Theaters, amphitheaters, colosseum, hippodrome and the schools of performers

#include "models_internal.h"
#include "models_arcades.h"
#include "models_person.h"

enum { COL_TUSCAN, COL_IONIC, COL_CORINTHIAN };

#define PI_F 3.14159265f
#define LION 0xc89a50
#define MANE 0x8a5a2a

static const float FACE_X[4] = { 0, 1, 0, -1 };
static const float FACE_Z[4] = { -1, 0, 1, 0 };

// ---------------------------------------------------------------------------------------------
// Small helpers

/** Square prism of half-width w from a to b, with or without end caps */
static void beam_caps(mesh *m, vec3 a, vec3 b, float w, color_t c, int caps)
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
    if (caps) {
        mesh_quad_out(m, pa[0], pa[1], pa[2], pa[3], mid, c);
        mesh_quad_out(m, pb[0], pb[1], pb[2], pb[3], mid, c);
    }
}

static void beam(mesh *m, vec3 a, vec3 b, float w, color_t c)
{
    beam_caps(m, a, b, w, c, 1);
}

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

static void window(mesh *m, float x, float z, float y, float w, float h, int face, color_t frame)
{
    wall_quad(m, x, z, face, -w / 2, w / 2, y, y + h, 0.004f, WINDOW);
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(frame, 0.88f);
    wall_box(m, x, z, face, -w / 2 - 0.012f, w / 2 + 0.012f, y - 0.014f, y, 0, 0.018f, shade, frame);
    wall_box(m, x, z, face, -w / 2 - 0.01f, w / 2 + 0.01f, y + h, y + h + 0.014f, 0, 0.012f, shade, frame);
    mesh_set_detail(m, old);
}

static void door(mesh *m, float x, float z, float y, float w, float h, int face, color_t frame, color_t leaf)
{
    wall_quad(m, x, z, face, -w / 2, w / 2, y, y + h, 0.004f, leaf);
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(frame, 0.88f);
    wall_box(m, x, z, face, -w / 2 - 0.016f, -w / 2, y, y + h, 0, 0.014f, shade, frame);
    wall_box(m, x, z, face, w / 2, w / 2 + 0.016f, y, y + h, 0, 0.014f, shade, frame);
    wall_box(m, x, z, face, -w / 2 - 0.022f, w / 2 + 0.022f, y + h, y + h + 0.02f, 0, 0.018f, shade, frame);
    mesh_set_detail(m, old);
}

/** Walls and a tiled roof with eaves, socle, cornice; returns the top */
// ---------------------------------------------------------------------------------------------
// Arena parts: arcaded bays, oval rings and tiers of seats

typedef struct {
    float cx, cz, rx, rz;
} oval;

// ---------------------------------------------------------------------------------------------
// Amphitheater (3x3)

// ---------------------------------------------------------------------------------------------
// Theater (2x2): cavea towards -z, stage building at the front (+z)

// ---------------------------------------------------------------------------------------------
// Hippodrome (three parts of 5x5 along x; the first has the starting gates, the last the curve)

// ---------------------------------------------------------------------------------------------
// Schools and workshops of the performers

/**
 * A lion of length s from nose to rump, heading like a person (0 = +z). step is the phase of its walk
 * (radians); lying: at rest with its paws before it.
 */
static void lion(mesh *m, float x, float y, float z, float s, float heading, float step, int lying)
{
#define LP(fw, up, sd) person_point(x, y, z, s, heading, v3(fw, up, sd))
    const float hip = lying ? 0.17f : 0.36f, bob = lying ? 0 : 0.008f * sinf(2 * step);
    color_t dark = color_scale(LION, 0.82f);
    const vec3 body[6] = { LP(-0.36f, hip, 0), LP(-0.28f, hip + 0.02f, 0), LP(-0.08f, hip - 0.01f + bob, 0), LP(0.12f, hip + bob, 0),
        LP(0.24f, hip + 0.03f + bob, 0), LP(0.34f, hip + 0.09f + bob, 0) };
    const float br[6] = { s * 0.04f, s * 0.1f, s * 0.09f, s * 0.115f, s * 0.115f, s * 0.07f };
    person_tube(m, body, br, 6, 9, LION);
    // mane, head, muzzle, ears
    const vec3 neck[4] = { LP(0.19f, hip + 0.04f + bob, 0), LP(0.27f, hip + 0.09f + bob, 0), LP(0.35f, hip + 0.14f + bob, 0),
        LP(0.4f, hip + 0.16f + bob, 0) };
    const float nr[4] = { s * 0.1f, s * 0.16f, s * 0.15f, s * 0.07f };
    person_tube(m, neck, nr, 4, 10, MANE);
    const vec3 face[4] = { LP(0.37f, hip + 0.16f + bob, 0), LP(0.42f, hip + 0.16f + bob, 0), LP(0.48f, hip + 0.13f + bob, 0),
        LP(0.52f, hip + 0.12f + bob, 0) };
    const float fr[4] = { s * 0.075f, s * 0.075f, s * 0.048f, s * 0.03f };
    person_tube(m, face, fr, 4, 8, LION);
    int old = mesh_set_detail(m, 1);
    person_ball(m, LP(0.535f, hip + 0.13f + bob, 0), s * 0.017f, s * 0.015f, s * 0.02f, 6, 3, 0x3a241a, 0x3a241a);
    for (int k = -1; k <= 1; k += 2) {
        person_ball(m, LP(0.36f, hip + 0.27f + bob, k * 0.07f), s * 0.024f, s * 0.026f, s * 0.018f, 6, 3, LION, dark);
        person_ball(m, LP(0.468f, hip + 0.175f + bob, k * 0.04f), s * 0.011f, s * 0.011f, s * 0.011f, 5, 3, 0x2a1c14, 0x2a1c14);
    }
    mesh_set_detail(m, old);
    for (int k = 0; k < 4; k++) {
        int front = k & 2;
        float sd = (k & 1) ? 0.06f : -0.06f, fw = front ? 0.2f : -0.27f;
        // legs across from each other move together
        float a = step + ((k == 1 || k == 2) ? PI_F : 0);
        float swing = lying ? 0 : 0.13f * sinf(a), lift = lying ? 0 : 0.05f * fmaxf(0, cosf(a));
        vec3 foot = lying ? LP(fw + (front ? 0.24f : 0.16f), 0.03f, sd * 1.3f) : LP(fw + swing, 0.03f + lift, sd);
        vec3 knee = lying ? LP(fw + (front ? 0.02f : 0.1f), front ? 0.05f : 0.16f, sd * 1.5f)
            : LP(fw + swing * 0.4f + (front ? 0.02f : -0.045f), 0.18f + lift * 0.6f, sd);
        const vec3 leg[3] = { LP(fw, hip - 0.02f, sd), knee, foot };
        const float lr[3] = { s * 0.055f, s * 0.036f, s * 0.026f };
        person_tube(m, leg, lr, 3, 6, LION);
        old = mesh_set_detail(m, 1);
        vec3 paw = v3_add(foot, v3_sub(LP(0.02f, -0.012f, 0), LP(0, 0, 0)));
        person_ball(m, paw, s * 0.036f, s * 0.02f, s * 0.036f, 6, 3, LION, dark);
        mesh_set_detail(m, old);
    }
    float wag = 0.05f * sinf(step * 0.5f);
    const vec3 tail[4] = { LP(-0.36f, hip + 0.03f, 0), LP(-0.44f, hip - 0.05f, wag * 0.4f), LP(-0.5f, hip - 0.16f, wag),
        LP(-0.58f, hip - 0.18f + (lying ? 0.05f : 0), wag * 1.8f) };
    const float tr[4] = { s * 0.02f, s * 0.014f, s * 0.012f, s * 0.012f };
    person_tube(m, tail, tr, 4, 5, LION);
    person_ball(m, tail[3], s * 0.03f, s * 0.024f, s * 0.03f, 6, 3, MANE, MANE);
#undef LP
}

// How deep the lions' pit is, the thickness of the cage's floor and roof, and the cage in the pit
#define PIT_DEPTH 0.66f
#define CAGE_SLAB 0.06f
#define CAGE_X0 1.14f
#define CAGE_X1 1.94f
#define CAGE_Z0 1.2f
#define CAGE_Z1 1.74f
#define CAGE_TOP (-0.18f)
#define CAGE_BAR 0x355a78

// the block the crane's ropes run through
static const vec3 LION_BLOCK = { 1.4f, 1.5f, 1.84f };

/** Wall of rough-hewn blocks from a to b (its upper edge), down to `floor`; it is seen from the side of `front` */
static void rough_wall(mesh *m, vec3 a, vec3 b, float floor, vec3 front, int rows, color_t c, unsigned int seed)
{
    vec3 along = v3_sub(b, a);
    float len = v3_length(along);
    along = v3_scale(along, 1 / len);
    vec3 out = v3(-along.z, 0, along.x);
    if (v3_dot(out, v3_sub(front, a)) < 0) {
        out = v3_scale(out, -1);
    }
    float height = (a.y - floor) / rows;
    // joints
    mesh_quad_out(m, v3(a.x, floor, a.z), v3(b.x, floor, b.z), b, a, v3_sub(v3_lerp(a, b, 0.5f), out), color_scale(c, 0.45f));
#define P(s, y, d) v3(a.x + along.x * (s) + out.x * (d), (y), a.z + along.z * (s) + out.z * (d))
    for (int row = 0; row < rows; row++) {
        float y0 = floor + height * row + 0.006f, y1 = y0 + height - 0.012f, s = 0;
        for (int i = 0; s < len - 0.01f; i++) {
            unsigned int own = seed + (unsigned int) (row * 41 + i);
            float w = 0.15f + 0.16f * rnd(own, 1);
            if (i == 0 && (row & 1)) {
                w *= 0.6f;
            }
            if (s + w > len - 0.1f) {
                w = len - s;
            }
            float s0 = s + 0.006f, s1 = s + w - 0.006f, d = 0.025f + 0.03f * rnd(own, 2), bevel = 0.018f;
            color_t col = PATTERN_COLOR(PATTERN_ROCK, color_scale(color_vary(c, own, 0.05f), 0.8f + 0.36f * rnd(own, 3)));
            vec3 in = P((s0 + s1) / 2, (y0 + y1) / 2, -0.2f);
            // the face, a little askew, and its worn edges
            vec3 f0 = P(s0 + bevel, y0 + bevel, d), f1 = P(s1 - bevel, y0 + bevel, d + 0.012f * rnd(own, 4));
            vec3 f2 = P(s1 - bevel, y1 - bevel, d), f3 = P(s0 + bevel, y1 - bevel, d + 0.012f * rnd(own, 5));
            vec3 e0 = P(s0, y0, 0.004f), e1 = P(s1, y0, 0.004f), e2 = P(s1, y1, 0.004f), e3 = P(s0, y1, 0.004f);
            mesh_quad_out(m, f0, f1, f2, f3, in, col);
            mesh_quad_out(m, e0, e1, f1, f0, in, color_scale(col, 0.7f));
            mesh_quad_out(m, e1, e2, f2, f1, in, color_scale(col, 0.88f));
            mesh_quad_out(m, e3, e2, f2, f3, in, color_scale(col, 1.12f));
            mesh_quad_out(m, e0, e3, f3, f0, in, color_scale(col, 0.88f));
            s += w;
        }
    }
#undef P
}

/** Stout round bars of a cage from (x0, z0) to (x1, z1); they stick out of its floor and its roof */
static void cage_bars(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, int count)
{
    for (int i = 0; i < count; i++) {
        float t = (float) i / (count - 1), x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t;
        mesh_cylinder(m, x, z, 0.014f, y0, y1, 6, CAGE_BAR, color_scale(CAGE_BAR, 1.2f));
    }
}

/** Slab of timbers side by side, held by two beams across: floor or roof of the cage */
static void cage_slab(mesh *m, float y, color_t c, unsigned int seed)
{
    const float x0 = CAGE_X0 - 0.05f, x1 = CAGE_X1 + 0.05f, z0 = CAGE_Z0 - 0.05f, z1 = CAGE_Z1 + 0.05f;
    for (int i = 0; i < 8; i++) {
        float a = x0 + (x1 - x0) * i / 8, b = x0 + (x1 - x0) * (i + 1) / 8;
        color_t own = color_scale(c, 0.86f + 0.24f * rnd(seed, i));
        mesh_box(m, a + 0.004f, y + 0.012f, z0 + 0.02f, b - 0.004f, y + CAGE_SLAB, z1 - 0.02f, color_scale(own, 0.85f), own);
    }
    for (int i = 0; i < 2; i++) {
        float z = i ? z1 - 0.045f : z0 + 0.045f;
        mesh_box(m, x0 - 0.02f, y, z - 0.045f, x1 + 0.02f, y + CAGE_SLAB + 0.015f, z + 0.045f, color_scale(c, 0.8f), c);
    }
}

/** Short stone post with a white cap */
static void rope_post(mesh *m, float x, float z)
{
    mesh_box_c(m, x, z, 0.033f, 0.033f, 0, 0.2f, 0x77746a, 0x77746a);
    mesh_box_c(m, x, z, 0.044f, 0.044f, 0.2f, 0.225f, 0xe9e5d8, 0xf6f3ea);
    mesh_cone(m, x, z, 0.044f, 0.225f, 0.26f, 6, 0xf6f3ea);
}

/** Two ropes that sag a little between two posts */
static void post_ropes(mesh *m, const float *a, const float *b)
{
    for (int k = 0; k < 2; k++) {
        float y = k ? 0.17f : 0.09f, sag = 0.02f;
        vec3 last = v3(a[0], y, a[1]);
        for (int i = 1; i <= 4; i++) {
            float t = i / 4.0f;
            vec3 p = v3(a[0] + (b[0] - a[0]) * t, y - sag * 4 * t * (1 - t), a[1] + (b[1] - a[1]) * t);
            beam(m, last, p, 0.007f, 0x23594a);
            last = p;
        }
    }
}

/**
 * Lion house as the game draws it: a deep pit with walls of rough stone sunk into the plot, yellow sand on its
 * floor, a cage of stout blue bars between two slabs of timber in it. The keeper's narrow yellow house stands on the edge at the
 * back, a great timber crane on a white base at the west corner: a tapering tower weighed down with a
 * boulder, a round turning head, a jib stayed with ropes. Stone posts with ropes keep people from falling in.
 */
static void lion_house(mesh *m, unsigned int seed)
{
    color_t rock = color_vary(0xaea698, seed, 0.03f);
    color_t gravel = PATTERN_COLOR(PATTERN_ROCK, color_vary(0xb3a596, seed + 1, 0.03f));
    color_t coping = color_vary(0xe6e0cf, seed + 2, 0.02f);
    color_t sand = PATTERN_COLOR(PATTERN_SAND, color_vary(0xfabd60, seed + 3, 0.03f));
    color_t yellow = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xe6dc8e, seed + 4, 0.03f));
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xcc6034, seed + 5, 0.04f));
    color_t timber = PATTERN_COLOR(PATTERN_WOOD, color_vary(0x9c5c1e, seed + 6, 0.05f));
    color_t dark = color_scale(timber, 0.8f);
    color_t plank = PATTERN_COLOR(PATTERN_WOOD, color_vary(0xe8bd84, seed + 7, 0.04f));
    const float g = 0;

    // the edge of the pit, clockwise from the corner by the keeper's house
    enum { EDGE = 16 };
    static const float RIM[EDGE][2] = { { 0.15f, 1.46f }, { 0.47f, 1.46f }, { 0.58f, 1.17f }, { 0.82f, 1.12f }, { 0.78f, 0.44f },
        { 0.98f, 0.23f }, { 1.36f, 0.13f }, { 2.42f, 0.1f }, { 2.87f, 0.55f }, { 2.87f, 1.5f }, { 2.87f, 2.44f },
        { 2.56f, 2.86f }, { 1.8f, 2.87f }, { 1.1f, 2.87f }, { 0.86f, 2.17f }, { 0.15f, 2.15f } };
    // the ground round it, as fans of triangles: each a corner of the plot and the edge it sees
    static const struct {
        float x, z;
        int count;
        float p[7][2];
    } GROUND[9] = {
        { 0, 0, 5, { { 0.58f, 0 }, { 0.58f, 1.17f }, { 0.47f, 1.46f }, { 0.15f, 1.46f }, { 0, 1.46f } } },
        { 0.58f, 0, 5, { { 0.98f, 0 }, { 0.98f, 0.23f }, { 0.78f, 0.44f }, { 0.82f, 1.12f }, { 0.58f, 1.17f } } },
        { 0.98f, 0, 4, { { 2.42f, 0 }, { 2.42f, 0.1f }, { 1.36f, 0.13f }, { 0.98f, 0.23f } } },
        { 3, 0, 4, { { 3, 0.55f }, { 2.87f, 0.55f }, { 2.42f, 0.1f }, { 2.42f, 0 } } },
        { 3, 0.55f, 3, { { 3, 2.44f }, { 2.87f, 2.44f }, { 2.87f, 0.55f } } },
        { 3, 3, 4, { { 2.56f, 3 }, { 2.56f, 2.86f }, { 2.87f, 2.44f }, { 3, 2.44f } } },
        { 1.1f, 3, 4, { { 1.1f, 2.87f }, { 1.8f, 2.87f }, { 2.56f, 2.86f }, { 2.56f, 3 } } },
        { 0, 3, 5, { { 0, 2.15f }, { 0.15f, 2.15f }, { 0.86f, 2.17f }, { 1.1f, 2.87f }, { 1.1f, 3 } } },
        { 0, 1.46f, 3, { { 0.15f, 1.46f }, { 0.15f, 2.15f }, { 0, 2.15f } } },
    };
    for (int i = 0; i < 9; i++) {
        for (int k = 0; k + 1 < GROUND[i].count; k++) {
            const float *p = GROUND[i].p[k], *q = GROUND[i].p[k + 1];
            mesh_tri_out(m, v3(GROUND[i].x, g, GROUND[i].z), v3(p[0], g, p[1]), v3(q[0], g, q[1]), v3(1.5f, -1, 1.5f), gravel);
        }
    }
    // small squares: from far away shadows are looked up at the corners only
    for (int i = 0; i < 14; i++) {
        for (int k = 0; k < 14; k++) {
            float x = 0.12f + 0.2f * i, z = 0.08f + 0.2f * k;
            if (x < 0.65f && (z < 1.2f || z > 2.15f)) {
                continue; // under the ground
            }
            mesh_flat(m, x, z, x + 0.2f, z + 0.2f, -PIT_DEPTH, sand);
        }
    }
    const vec3 middle = v3(1.6f, 0, 1.65f);
    for (int i = 0; i < EDGE; i++) {
        const float *p = RIM[i], *q = RIM[(i + 1) % EDGE];
        vec3 a = v3(p[0], 0, p[1]), b = v3(q[0], 0, q[1]);
        rough_wall(m, a, b, -PIT_DEPTH, middle, 3, rock, seed + 100u * (unsigned int) i);
        // pale slabs along the edge
        float len = v3_length(v3_sub(b, a));
        int slabs = (int) (len / 0.24f) + 1;
        for (int k = 0; k < slabs; k++) {
            vec3 s0 = v3_lerp(a, b, (k + 0.03f) / slabs), s1 = v3_lerp(a, b, (k + 0.97f) / slabs);
            float y = 0.004f + 0.012f * rnd(seed + (unsigned int) i, k);
            s0.y = s1.y = y;
            beam(m, s0, s1, 0.042f, PATTERN_COLOR(PATTERN_ROCK, color_scale(coping, 0.9f + 0.16f * rnd(seed + 7u * (unsigned int) i, k))));
        }
    }
    // stones and bones on the sand
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 26; i++) {
        float x = 1.0f + 1.75f * rnd(seed + 40, i), z = 0.35f + 2.3f * rnd(seed + 41, i), r = 0.01f + 0.016f * rnd(seed + 42, i);
        mesh_blob(m, x, -PIT_DEPTH, z, r, r * 0.8f, r, color_scale(rock, 0.7f + 0.4f * rnd(seed + 43, i)));
    }
    for (int i = 0; i < 4; i++) {
        float x = 2.35f + 0.12f * (i % 2) + 0.05f * i, z = 0.42f + 0.09f * i, a = 1.3f * i;
        vec3 p = v3(x - cosf(a) * 0.05f, -PIT_DEPTH + 0.015f, z - sinf(a) * 0.05f), q = v3(x + cosf(a) * 0.05f, p.y, z + sinf(a) * 0.05f);
        beam(m, p, q, 0.007f, 0xf0ead8);
        mesh_blob(m, p.x, p.y, p.z, 0.014f, 0.012f, 0.014f, 0xf0ead8);
        mesh_blob(m, q.x, q.y, q.z, 0.014f, 0.012f, 0.014f, 0xf0ead8);
    }
    mesh_set_detail(m, old);

    // posts with ropes round the pit
    static const float POST[11][2] = { { 0.74f, 1.03f }, { 0.7f, 0.42f }, { 1.3f, 0.06f }, { 2.46f, 0.05f }, { 2.94f, 0.6f }, { 2.94f, 1.47f },
        { 2.94f, 2.42f }, { 2.6f, 2.93f }, { 1.85f, 2.94f }, { 1.08f, 2.94f }, { 0.87f, 2.25f } };
    for (int i = 0; i < 11; i++) {
        rope_post(m, POST[i][0], POST[i][1]);
        if (i) {
            post_ropes(m, POST[i - 1], POST[i]);
        }
    }
    // the ladder down to the lions
    vec3 lt = v3(0.71f, 0.1f, 1.17f), lf = v3(0.76f, -PIT_DEPTH, 1.42f);
    for (int side = -1; side <= 1; side += 2) {
        beam(m, v3(lt.x + side * 0.06f, lt.y, lt.z), v3(lf.x + side * 0.06f, lf.y, lf.z), 0.012f, plank);
    }
    for (int i = 1; i < 9; i++) {
        vec3 p = v3_lerp(lf, lt, i / 9.0f);
        beam(m, v3(p.x - 0.06f, p.y, p.z), v3(p.x + 0.06f, p.y, p.z), 0.009f, plank);
    }

    // the keeper's house
    const float hx0 = 0.045f, hx1 = 0.41f, hz0 = 0.06f, hz1 = 1.38f, eave = 0.4f;
    mesh_box(m, hx0, 0, hz0, hx1, eave, hz1, yellow, yellow);
    mesh_box(m, hx0 - 0.02f, 0, hz0 - 0.02f, hx1 + 0.025f, 0.035f, hz1 + 0.025f, color_scale(coping, 0.85f), coping);
    shape_roof(m, hx0, hz0, hx1, hz1, eave, 0.13f, SHAPE_ROOF_GABLE_Z, 0.045f, roof, yellow);
    window(m, hx1, 1.12f, 0.19f, 0.09f, 0.11f, FACE_EAST, coping);
    window(m, hx1, 0.8f, 0.19f, 0.09f, 0.11f, FACE_EAST, coping);
    door(m, hx1, 0.5f, 0.02f, 0.15f, 0.29f, FACE_EAST, coping, WOOD_DARK);
    window(m, hx1, 0.22f, 0.19f, 0.09f, 0.11f, FACE_EAST, coping);
    window(m, (hx0 + hx1) / 2, hz1, 0.19f, 0.1f, 0.12f, FACE_SOUTH, coping);
    window(m, (hx0 + hx1) / 2, hz0, 0.19f, 0.1f, 0.12f, FACE_NORTH, coping);
    for (int i = 0; i < 4; i++) {
        window(m, hx0, 0.24f + 0.32f * i, 0.19f, 0.09f, 0.11f, FACE_WEST, coping);
    }

    // the crane: white base, tower with a boulder in its foot
    const float cx = 0.44f, cz = 2.57f, base = 0.2f, head = 1.5f;
    mesh_box(m, 0.08f, 0, 2.21f, 0.8f, base - 0.05f, 2.93f, PATTERN_COLOR(PATTERN_STONE, 0xb5b09f), coping);
    mesh_box(m, 0.06f, base - 0.05f, 2.19f, 0.82f, base, 2.95f, 0xe9e5d8, PATTERN_COLOR(PATTERN_STONE, 0xf4f0e2));
#define LEG(i, q, y) v3(cx + ((i) & 1 ? (q) : -(q)), (y), cz + ((i) & 2 ? (q) : -(q)))
    for (int i = 0; i < 4; i++) {
        beam(m, LEG(i, 0.255f, base), LEG(i, 0.13f, head), 0.032f, timber);
        mesh_box_c(m, LEG(i, 0.255f, 0).x, LEG(i, 0.255f, 0).z, 0.05f, 0.05f, base, base + 0.04f, dark, timber);
    }
    static const int NEXT[4] = { 1, 3, 0, 2 };
    for (int i = 0; i < 4; i++) {
        // frames at the foot, half way up and under the head; their timbers cross at the legs
        static const float FRAME[3][3] = { { 0.34f, 0.245f, 0.09f }, { 1.0f, 0.18f, 0.085f }, { 1.44f, 0.14f, 0.03f } };
        for (int f = 0; f < 3; f++) {
            vec3 a = LEG(i, FRAME[f][1], FRAME[f][0]), b = LEG(NEXT[i], FRAME[f][1], FRAME[f][0]);
            vec3 d = v3_scale(v3_normalize(v3_sub(b, a)), FRAME[f][2]);
            beam(m, v3_sub(a, d), v3_add(b, d), 0.03f, i & 1 ? timber : dark);
        }
        beam(m, LEG(i, 0.18f, 1.02f), LEG(NEXT[i], 0.137f, 1.4f), 0.015f, dark);
    }
#undef LEG
    for (int i = -1; i <= 1; i++) {
        beam(m, v3(cx - 0.25f, 0.35f, cz + i * 0.13f), v3(cx + 0.25f, 0.35f, cz + i * 0.13f), 0.022f, dark);
    }
    color_t boulder = PATTERN_COLOR(PATTERN_ROCK, 0x7a756a);
    mesh_blob(m, cx, 0.5f, cz, 0.2f, 0.17f, 0.19f, boulder);
    mesh_blob(m, cx + 0.05f, 0.47f, cz + 0.07f, 0.14f, 0.12f, 0.13f, color_scale(boulder, 1.1f));
    mesh_blob(m, cx - 0.08f, 0.48f, cz + 0.02f, 0.12f, 0.12f, 0.15f, color_scale(boulder, 0.88f));
    mesh_box_c(m, cx, cz, 0.19f, 0.19f, head, head + 0.05f, dark, timber);
    // the turning head, the mast, the jib and its stays
    const float jy = 1.8f;
    float hr[] = { 0.1f, 0.15f, 0.2f, 0.215f, 0.2f, 0.15f, 0.07f };
    float hh[] = { 0, 0.05f, 0.14f, 0.24f, 0.34f, 0.43f, 0.48f };
    shape_lathe(m, cx, head + 0.05f, cz, hr, hh, 7, 10, timber, 0);
    for (int i = 0; i < 2; i++) {
        float br[] = { 0.206f, 0.216f, 0.206f }, bh[] = { 0, 0.02f, 0.04f };
        shape_lathe(m, cx, head + 0.17f + 0.18f * i, cz, br, bh, 3, 10, 0x5a4a3a, 0);
    }
    vec3 tip = v3(1.52f, jy, 1.75f), tail = v3(0.05f, jy, 2.87f), top = v3(cx, 2.38f, cz);
#define JIB(t) v3_lerp(v3(cx, jy, cz), tip, t)
    beam(m, tail, tip, 0.036f, timber);
    beam(m, v3(cx, jy, cz), top, 0.03f, timber);
    color_t stay = 0x23594a;
    beam(m, v3(top.x, top.y - 0.03f, top.z), v3(tail.x + 0.05f, jy + 0.03f, tail.z - 0.04f), 0.013f, stay);
    beam(m, v3(top.x, top.y - 0.03f, top.z), v3_add(JIB(0.72f), v3(0, 0.03f, 0)), 0.013f, stay);
    static const float WRAP[4] = { 0.72f, 0.81f, 0.92f, -0.33f };
    for (int i = 0; i < 4; i++) {
        beam(m, JIB(WRAP[i]), JIB(WRAP[i] + 0.022f), 0.046f, 0x2f6284);
        beam(m, JIB(WRAP[i] + 0.022f), JIB(WRAP[i] + 0.036f), 0.048f, 0xe2b03e);
    }
#undef JIB
    // the block on its strap, a rope from it to the winch at the foot of the tower
    vec3 block = LION_BLOCK;
    beam(m, v3(block.x, jy, block.z), v3(block.x, block.y + 0.03f, block.z), 0.02f, 0x22262e);
    mesh_box_c(m, block.x, block.z, 0.04f, 0.055f, block.y - 0.09f, block.y + 0.07f, 0xc88e34, 0xe2ac48);
    mesh_box_c(m, block.x, block.z, 0.045f, 0.03f, block.y - 0.05f, block.y + 0.03f, 0x22262e, 0x22262e);
    beam(m, v3(block.x, block.y - 0.06f, block.z), v3(0.72f, 0.47f, 2.57f), 0.008f, 0xe9e5da);
    for (int side = -1; side <= 1; side += 2) {
        beam(m, v3(0.72f, base, cz + side * 0.17f), v3(0.72f, 0.48f, cz + side * 0.17f), 0.02f, dark);
    }

    // the cage: its bars go through the timbers of floor and roof; the west side is the grating that moves
    const float cf = -PIT_DEPTH, y0 = cf + 0.03f, y1 = CAGE_TOP + CAGE_SLAB + 0.045f;
    cage_slab(m, cf, plank, seed + 20);
    cage_slab(m, CAGE_TOP, plank, seed + 21);
    cage_bars(m, CAGE_X0, CAGE_Z1, CAGE_X1, CAGE_Z1, y0, y1, 8);
    cage_bars(m, CAGE_X0, CAGE_Z0, CAGE_X1, CAGE_Z0, y0, y1, 8);
    cage_bars(m, CAGE_X1, CAGE_Z0, CAGE_X1, CAGE_Z1, y0, y1, 6);
}

/** The grating of the cage goes up on its rope, the lion walks round the pit and back in, the grating falls */
static void lion_house_moving(mesh *m, int state, float t)
{
    // the lion's way: out of the cage, through the bay by the crane, round the pit, in again
    enum { STEPS = 18 };
    static const float WAY[STEPS + 1][2] = { { 1.52f, 1.47f }, { 1.2f, 1.47f }, { 0.92f, 1.52f }, { 0.6f, 1.68f }, { 0.48f, 1.88f }, { 0.75f, 2.0f },
        { 1.1f, 2.12f }, { 1.45f, 2.45f }, { 1.95f, 2.6f }, { 2.4f, 2.45f }, { 2.6f, 2.0f }, { 2.55f, 1.4f }, { 2.48f, 0.8f },
        { 2.05f, 0.48f }, { 1.5f, 0.52f }, { 1.1f, 0.78f }, { 0.99f, 1.18f }, { 1.16f, 1.44f }, { 1.52f, 1.47f } };
    const int work = state & MODEL_WORKING;
    float walk = work ? (t - 0.08f) / 0.8f : 0; // it waits while the grating goes up
    walk = walk < 0 ? 0 : (walk > 1 ? 1 : walk);
    float up = work ? models_ease(t, 0.02f, 0.09f) - models_ease(t, 0.87f, 0.94f) : 0;
    float gate = 0.36f * up, y0 = -PIT_DEPTH + 0.07f + gate, y1 = CAGE_TOP + 0.07f + gate;
    cage_bars(m, CAGE_X0 - 0.075f, CAGE_Z0 + 0.05f, CAGE_X0 - 0.075f, CAGE_Z1 - 0.05f, y0, y1, 6);
    float x = CAGE_X0 - 0.075f, zm = (CAGE_Z0 + CAGE_Z1) / 2;
    beam(m, v3(x, y0 + 0.04f, CAGE_Z0 + 0.02f), v3(x, y0 + 0.04f, CAGE_Z1 - 0.02f), 0.018f, CAGE_BAR);
    beam(m, v3(x, y1, CAGE_Z0 + 0.02f), v3(x, y1, CAGE_Z1 - 0.02f), 0.02f, CAGE_BAR);
    vec3 block = v3(LION_BLOCK.x, LION_BLOCK.y - 0.06f, LION_BLOCK.z), ring = v3(x, y1 + 0.1f, zm);
    beam(m, block, ring, 0.008f, 0xe9e5da);
    beam(m, ring, v3(x, y1, zm - 0.12f), 0.007f, 0xe9e5da);
    beam(m, ring, v3(x, y1, zm + 0.12f), 0.007f, 0xe9e5da);
    // the winch: a drum with rope on it, four spokes at its end
    float turn = up * PI_F * 3;
    beam(m, v3(0.72f, 0.47f, 2.36f), v3(0.72f, 0.47f, 2.78f), 0.026f, 0x8a5a2a);
    beam(m, v3(0.72f, 0.47f, 2.5f), v3(0.72f, 0.47f, 2.64f), 0.034f, 0xd9d2bf);
    for (int i = 0; i < 2; i++) {
        float a = turn + i * PI_F / 2, c = cosf(a) * 0.11f, s = sinf(a) * 0.11f;
        beam(m, v3(0.72f - c, 0.47f - s, 2.36f), v3(0.72f + c, 0.47f + s, 2.36f), 0.01f, 0x8a5a2a);
    }
    float at = walk * STEPS, f;
    int i = (int) at;
    if (i >= STEPS) {
        i = STEPS - 1;
    }
    f = at - i;
    // Catmull-Rom curve through the places
    float p[2], d[2];
    for (int c = 0; c < 2; c++) {
        float a1 = WAY[i][c], a2 = WAY[i + 1][c];
        float a0 = i ? WAY[i - 1][c] : 2 * a1 - a2, a3 = i + 2 <= STEPS ? WAY[i + 2][c] : 2 * a2 - a1;
        float b1 = 0.5f * (a2 - a0), b2 = a0 - 2.5f * a1 + 2 * a2 - 0.5f * a3, b3 = 0.5f * (a3 - a0) + 1.5f * (a1 - a2);
        p[c] = a1 + f * (b1 + f * (b2 + f * b3));
        d[c] = b1 + f * (2 * b2 + 3 * f * b3);
    }
    // back in its cage it turns round to the grating
    float turned = work ? models_ease(t, 0.89f, 0.99f) : 0;
    float heading = walk >= 1 ? PI_F / 2 + PI_F * turned : atan2f(d[0], d[1]);
    float in = (p[0] - (CAGE_X0 - 0.22f)) / 0.14f;
    in = p[1] < CAGE_Z0 - 0.02f || p[1] > CAGE_Z1 || in < 0 ? 0 : (in > 1 ? 1 : in);
    lion(m, p[0], -PIT_DEPTH + (CAGE_SLAB + 0.012f) * in, p[1], 0.52f, heading, (walk * 16 + turned * 2) * 2 * PI_F, !work);
}

void models_entertainment_moving(mesh *out, const building *b, int state, float t)
{
    int working = state & MODEL_WORKING;
    switch (b->type) {
        case BUILDING_THEATER: if (working) models_theater_moving(out, t); break;
        case BUILDING_AMPHITHEATER: if (working) models_amphitheater_moving(out, t); break;
        case BUILDING_COLOSSEUM: if (working) models_colosseum_moving(out, t); break;
        case BUILDING_HIPPODROME: if (working) models_hippodrome_moving(out, state >> 1, t); break;
        case BUILDING_GLADIATOR_SCHOOL: models_gladiator_school_moving(out, t); break;
        case BUILDING_LION_HOUSE: lion_house_moving(out, state, t); break;
        case BUILDING_ACTOR_COLONY: models_actor_colony_moving(out, t); break;
        case BUILDING_CHARIOT_MAKER: models_chariot_maker_moving(out, t); break;
        default: break;
    }
}

int models_entertainment(mesh *out, const building *b)
{
    unsigned int seed = hash((unsigned int) b->id * 11u + 5u);
    switch (b->type) {
        case BUILDING_AMPHITHEATER: models_amphitheater(out, seed); return MODEL_FIXED;
        case BUILDING_THEATER: models_theater(out, seed); return MODEL_FIXED;
        case BUILDING_HIPPODROME:
            // the same seed for all three parts, so that they match
            models_hippodrome(out, b->prev_part_building_id == 0 ? 0 : (b->next_part_building_id == 0 ? 2 : 1), hash(BUILDING_HIPPODROME * 977u));
            return MODEL_FIXED;
        case BUILDING_COLOSSEUM: models_colosseum(out, seed); return MODEL_FIXED;
        case BUILDING_GLADIATOR_SCHOOL: models_gladiator_school(out, seed); return MODEL_FIXED;
        case BUILDING_LION_HOUSE: lion_house(out, seed); return MODEL_FIXED;
        case BUILDING_ACTOR_COLONY: models_actor_colony(out, seed); return MODEL_FIXED;
        case BUILDING_CHARIOT_MAKER: models_chariot_maker(out, seed); return MODEL_FIXED;
        default:
            return -1;
    }
}
