// Walkers, animals, carts and boats

#include "models_internal.h"

#include <string.h>

#define PI_F 3.14159265f

// 1 while the detailed models for walkers near the camera are made
static int figure_detail;

void model_figure_set_detail(int detailed)
{
    figure_detail = detailed;
}

// ---------------------------------------------------------------------------------------------
// Building blocks

/** Triangle with a shading normal and a colour per vertex, wound to face along the normals */
static void tri_nc(mesh *m, vec3 a, vec3 b, vec3 c, vec3 na, vec3 nb, vec3 nc, color_t ca, color_t cb,
    color_t cc)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(n, v3_add(v3_add(na, nb), nc)) < 0) {
        vec3 t = b; b = c; c = t;
        t = nb; nb = nc; nc = t;
        color_t tc = cb; cb = cc; cc = tc;
    }
    int before = m->count;
    mesh_tri_smooth(m, a, b, c, na, nb, nc, ca);
    if (m->count == before + 3) {
        m->v[before + 1].color = cb;
        m->v[before + 2].color = cc;
    }
}

/** Flat triangle facing along n */
static void tri_n(mesh *m, vec3 a, vec3 b, vec3 c, vec3 n, color_t color)
{
    vec3 f = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(f, n) < 0) {
        mesh_tri(m, a, c, b, color);
    } else {
        mesh_tri(m, a, b, c, color);
    }
}

/** Flat quad facing along n */
static void quad_n(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, vec3 n, color_t color)
{
    vec3 f = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(f, f) < 1e-14f) {
        f = v3_cross(v3_sub(c, a), v3_sub(d, a));
    }
    if (v3_dot(f, n) < 0) {
        mesh_quad(m, a, d, c, b, color);
    } else {
        mesh_quad(m, a, b, c, d, color);
    }
}

/** Both sides of a thin sheet (cloth, sails, ears, leaves) */
static void sheet_quad(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, color_t front, color_t back)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    quad_n(m, a, b, c, d, n, front);
    quad_n(m, a, b, c, d, v3_scale(n, -1), back);
}

static void sheet_tri(mesh *m, vec3 a, vec3 b, vec3 c, color_t front, color_t back)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    tri_n(m, a, b, c, n, front);
    tri_n(m, a, b, c, v3_scale(n, -1), back);
}

/**
 * Smooth tapering limb from a to b. caps: 1 closes a, 2 closes b with a rounded tip.
 */
static void limb_c(mesh *m, vec3 a, vec3 b, float ra, float rb, int segs, color_t ca, color_t cb, int caps)
{
    vec3 d = v3_sub(b, a);
    if (v3_dot(d, d) < 1e-12f) {
        return;
    }
    vec3 axis = v3_normalize(d);
    vec3 ref = fabsf(axis.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0);
    vec3 u = v3_normalize(v3_cross(axis, ref));
    vec3 w = v3_cross(axis, u);
    for (int j = 0; j < segs; j++) {
        float a0 = 2 * PI_F * j / segs, a1 = 2 * PI_F * (j + 1) / segs;
        vec3 d0 = v3_add(v3_scale(u, cosf(a0)), v3_scale(w, sinf(a0)));
        vec3 d1 = v3_add(v3_scale(u, cosf(a1)), v3_scale(w, sinf(a1)));
        vec3 p0 = v3_add(a, v3_scale(d0, ra)), p1 = v3_add(a, v3_scale(d1, ra));
        vec3 p2 = v3_add(b, v3_scale(d1, rb)), p3 = v3_add(b, v3_scale(d0, rb));
        tri_nc(m, p0, p1, p2, d0, d1, d1, ca, ca, cb);
        tri_nc(m, p0, p2, p3, d0, d1, d0, ca, cb, cb);
        if (caps & 1) {
            vec3 tip = v3_sub(a, v3_scale(axis, ra * 0.5f));
            vec3 na = v3_scale(axis, -1);
            tri_nc(m, p0, p1, tip, v3_add(d0, na), v3_add(d1, na), na, ca, ca, ca);
        }
        if (caps & 2) {
            vec3 tip = v3_add(b, v3_scale(axis, rb * 0.6f));
            tri_nc(m, p3, p2, tip, v3_add(d0, axis), v3_add(d1, axis), axis, cb, cb, cb);
        }
    }
}

static void limb(mesh *m, vec3 a, vec3 b, float ra, float rb, int segs, color_t ca, color_t cb)
{
    limb_c(m, a, b, ra, rb, segs, ca, cb, 0);
}

/** Smooth ellipsoid, colour going from bottom to top */
static void ell(mesh *m, vec3 c, float rx, float ry, float rz, int segs, int rings, color_t top, color_t bottom)
{
    for (int r = 0; r < rings; r++) {
        float b0 = -PI_F / 2 + PI_F * r / rings, b1 = -PI_F / 2 + PI_F * (r + 1) / rings;
        color_t c0 = color_mix(bottom, top, (sinf(b0) + 1) / 2), c1 = color_mix(bottom, top, (sinf(b1) + 1) / 2);
        for (int i = 0; i < segs; i++) {
            float a0 = 2 * PI_F * i / segs, a1 = 2 * PI_F * (i + 1) / segs;
            float ua[4] = { a0, a1, a1, a0 }, ub[4] = { b0, b0, b1, b1 };
            vec3 p[4], n[4];
            for (int k = 0; k < 4; k++) {
                float ex = cosf(ub[k]) * cosf(ua[k]), ey = sinf(ub[k]), ez = cosf(ub[k]) * sinf(ua[k]);
                p[k] = v3(c.x + rx * ex, c.y + ry * ey, c.z + rz * ez);
                n[k] = v3_normalize(v3(ex / rx, ey / ry, ez / rz));
            }
            if (r == 0) {
                tri_nc(m, p[0], p[2], p[3], n[0], n[2], n[3], c0, c1, c1);
            } else if (r == rings - 1) {
                tri_nc(m, p[0], p[1], p[2], n[0], n[1], n[2], c0, c0, c1);
            } else {
                tri_nc(m, p[0], p[1], p[2], n[0], n[1], n[2], c0, c0, c1);
                tri_nc(m, p[0], p[2], p[3], n[0], n[2], n[3], c0, c1, c1);
            }
        }
    }
}

/** Ring of an elliptic surface of revolution around the vertical */
typedef struct {
    float y, rx, rz;  // height and radii (x = forward, z = sideways)
    float ox;         // shift along x
    color_t color;
} ering;

#define MAX_RINGS 32
#define MAX_SEGS 16

static void elathe(mesh *m, float cx, float cz, const ering *ring, int count, int segs, int cap_bottom, int cap_top)
{
    if (count > MAX_RINGS) {
        count = MAX_RINGS;
    }
    if (segs > MAX_SEGS) {
        segs = MAX_SEGS;
    }
    vec3 p[MAX_RINGS][MAX_SEGS], n[MAX_RINGS][MAX_SEGS];
    for (int i = 0; i < count; i++) {
        // the slope of the profile around this ring (skipping repeated rings used for colour bands)
        int lo = i, hi = i;
        while (lo > 0 && fabsf(ring[lo].y - ring[i].y) < 1e-5f) {
            lo--;
        }
        while (hi < count - 1 && fabsf(ring[hi].y - ring[i].y) < 1e-5f) {
            hi++;
        }
        float r_avg = (ring[i].rx + ring[i].rz) / 2;
        float dr = (ring[hi].rx + ring[hi].rz) / 2 - (ring[lo].rx + ring[lo].rz) / 2;
        float dy = ring[hi].y - ring[lo].y;
        float len = sqrtf(dr * dr + dy * dy);
        float nr = len > 1e-6f ? dy / len : 1, ny = len > 1e-6f ? -dr / len : 0;
        for (int j = 0; j < segs; j++) {
            float a = 2 * PI_F * j / segs;
            float ca = cosf(a), sa = sinf(a);
            p[i][j] = v3(cx + ring[i].ox + ring[i].rx * ca, ring[i].y, cz + ring[i].rz * sa);
            float kx = r_avg > 1e-6f ? r_avg / fmaxf(ring[i].rx, 1e-5f) : 1;
            float kz = r_avg > 1e-6f ? r_avg / fmaxf(ring[i].rz, 1e-5f) : 1;
            n[i][j] = v3_normalize(v3(nr * ca * kx, ny, nr * sa * kz));
            if (r_avg < 1e-5f) {
                n[i][j] = v3(0, ny < 0 ? -1.0f : 1.0f, 0);
            }
        }
    }
    for (int i = 0; i < count - 1; i++) {
        if (fabsf(ring[i + 1].y - ring[i].y) < 1e-6f && fabsf(ring[i + 1].rx - ring[i].rx) < 1e-6f) {
            continue; // a repeated ring: a hard colour change
        }
        color_t c0 = ring[i].color, c1 = ring[i + 1].color;
        int pt0 = ring[i].rx < 1e-5f, pt1 = ring[i + 1].rx < 1e-5f;
        for (int j = 0; j < segs; j++) {
            int k = (j + 1) % segs;
            if (pt0) {
                tri_nc(m, p[i][j], p[i + 1][k], p[i + 1][j], n[i][j], n[i + 1][k], n[i + 1][j], c0, c1, c1);
            } else if (pt1) {
                tri_nc(m, p[i][j], p[i][k], p[i + 1][j], n[i][j], n[i][k], n[i + 1][j], c0, c0, c1);
            } else {
                tri_nc(m, p[i][j], p[i][k], p[i + 1][k], n[i][j], n[i][k], n[i + 1][k], c0, c0, c1);
                tri_nc(m, p[i][j], p[i + 1][k], p[i + 1][j], n[i][j], n[i + 1][k], n[i + 1][j], c0, c1, c1);
            }
        }
    }
    for (int end = 0; end < 2; end++) {
        if (!(end ? cap_top : cap_bottom)) {
            continue;
        }
        int i = end ? count - 1 : 0;
        if (ring[i].rx < 1e-5f) {
            continue;
        }
        vec3 c = v3(cx + ring[i].ox, ring[i].y, cz);
        vec3 nn = v3(0, end ? 1.0f : -1.0f, 0);
        color_t col = end ? ring[i].color : color_scale(ring[i].color, 0.6f);
        for (int j = 0; j < segs; j++) {
            int k = (j + 1) % segs;
            tri_nc(m, c, p[i][j], p[i][k], nn, nn, nn, col, col, col);
        }
    }
}

/** Ring of a body lying along x (animals, hulls) */
typedef struct {
    float x, ry, rz;  // position along x and radii
    float oy;         // shift up
    color_t color;
} xring;

/** Body along x; under (if not 0) tints the underside */
static void xlathe(mesh *m, float cy, float cz, const xring *ring, int count, int segs, color_t under)
{
    if (count > MAX_RINGS) {
        count = MAX_RINGS;
    }
    if (segs > MAX_SEGS) {
        segs = MAX_SEGS;
    }
    vec3 p[MAX_RINGS][MAX_SEGS], n[MAX_RINGS][MAX_SEGS];
    color_t col[MAX_RINGS][MAX_SEGS];
    for (int i = 0; i < count; i++) {
        int lo = i, hi = i;
        while (lo > 0 && fabsf(ring[lo].x - ring[i].x) < 1e-5f) {
            lo--;
        }
        while (hi < count - 1 && fabsf(ring[hi].x - ring[i].x) < 1e-5f) {
            hi++;
        }
        float r_avg = (ring[i].ry + ring[i].rz) / 2;
        float dr = (ring[hi].ry + ring[hi].rz) / 2 - (ring[lo].ry + ring[lo].rz) / 2;
        float dx = ring[hi].x - ring[lo].x;
        float len = sqrtf(dr * dr + dx * dx);
        float nr = len > 1e-6f ? dx / len : 1, nx = len > 1e-6f ? -dr / len : 0;
        for (int j = 0; j < segs; j++) {
            float a = 2 * PI_F * j / segs;
            float ca = cosf(a), sa = sinf(a);
            p[i][j] = v3(ring[i].x, cy + ring[i].oy + ring[i].ry * sa, cz + ring[i].rz * ca);
            col[i][j] = ring[i].color;
            if (under && sa < -0.2f) {
                col[i][j] = color_mix(ring[i].color, under, fminf(1, (-sa - 0.2f) * 1.6f));
            }
            float ky = r_avg > 1e-6f ? r_avg / fmaxf(ring[i].ry, 1e-5f) : 1;
            float kz = r_avg > 1e-6f ? r_avg / fmaxf(ring[i].rz, 1e-5f) : 1;
            n[i][j] = v3_normalize(v3(nx, nr * sa * ky, nr * ca * kz));
            if (r_avg < 1e-5f) {
                n[i][j] = v3(i == 0 ? -1.0f : 1.0f, 0, 0);
            }
        }
    }
    for (int i = 0; i < count - 1; i++) {
        if (fabsf(ring[i + 1].x - ring[i].x) < 1e-6f && fabsf(ring[i + 1].ry - ring[i].ry) < 1e-6f) {
            continue;
        }
        int pt0 = ring[i].ry < 1e-5f, pt1 = ring[i + 1].ry < 1e-5f;
        const color_t *c0 = col[i], *c1 = col[i + 1];
        for (int j = 0; j < segs; j++) {
            int k = (j + 1) % segs;
            if (pt0) {
                tri_nc(m, p[i][j], p[i + 1][k], p[i + 1][j], n[i][j], n[i + 1][k], n[i + 1][j], c0[j], c1[k], c1[j]);
            } else if (pt1) {
                tri_nc(m, p[i][j], p[i][k], p[i + 1][j], n[i][j], n[i][k], n[i + 1][j], c0[j], c0[k], c1[j]);
            } else {
                tri_nc(m, p[i][j], p[i][k], p[i + 1][k], n[i][j], n[i][k], n[i + 1][k], c0[j], c0[k], c1[k]);
                tri_nc(m, p[i][j], p[i + 1][k], p[i + 1][j], n[i][j], n[i + 1][k], n[i + 1][j], c0[j], c1[k], c1[j]);
            }
        }
    }
}

/** Little octahedron (hands, knobs) */
static void knob(mesh *m, vec3 c, float r, color_t color)
{
    vec3 p[6] = { v3(c.x + r, c.y, c.z), v3(c.x - r, c.y, c.z), v3(c.x, c.y + r, c.z), v3(c.x, c.y - r, c.z),
        v3(c.x, c.y, c.z + r), v3(c.x, c.y, c.z - r) };
    static const int F[8][3] = { {0, 2, 4}, {0, 4, 3}, {0, 3, 5}, {0, 5, 2}, {1, 4, 2}, {1, 3, 4}, {1, 5, 3}, {1, 2, 5} };
    for (int i = 0; i < 8; i++) {
        vec3 a = p[F[i][0]], b = p[F[i][1]], d = p[F[i][2]];
        tri_nc(m, a, b, d, v3_sub(a, c), v3_sub(b, c), v3_sub(d, c), color, color, color);
    }
}

/** Box turned by yaw around the vertical through its centre; no bottom */
static void ybox(mesh *m, vec3 c, float hx, float hy, float hz, float yaw, color_t side, color_t top)
{
    float cy = cosf(yaw), sy = sinf(yaw);
    vec3 p[8];
    for (int i = 0; i < 8; i++) {
        float x = (i & 1) ? hx : -hx, y = (i & 2) ? hy : -hy, z = (i & 4) ? hz : -hz;
        p[i] = v3(c.x + x * cy - z * sy, c.y + y, c.z + x * sy + z * cy);
    }
    mesh_quad_out(m, p[2], p[3], p[7], p[6], c, top);
    mesh_quad_out(m, p[0], p[1], p[3], p[2], c, side);
    mesh_quad_out(m, p[4], p[5], p[7], p[6], c, side);
    mesh_quad_out(m, p[0], p[4], p[6], p[2], c, color_scale(side, 0.9f));
    mesh_quad_out(m, p[1], p[5], p[7], p[3], c, color_scale(side, 0.9f));
}

/** Box with all six faces along an arbitrary frame (for tilted props) */
static void fbox(mesh *m, vec3 c, vec3 ax, vec3 ay, vec3 az, color_t side, color_t top)
{
    vec3 p[8];
    for (int i = 0; i < 8; i++) {
        vec3 v = c;
        v = v3_add(v, v3_scale(ax, (i & 1) ? 1.0f : -1.0f));
        v = v3_add(v, v3_scale(ay, (i & 2) ? 1.0f : -1.0f));
        v = v3_add(v, v3_scale(az, (i & 4) ? 1.0f : -1.0f));
        p[i] = v;
    }
    mesh_quad_out(m, p[2], p[3], p[7], p[6], c, top);
    mesh_quad_out(m, p[0], p[1], p[5], p[4], c, color_scale(side, 0.8f));
    mesh_quad_out(m, p[0], p[1], p[3], p[2], c, side);
    mesh_quad_out(m, p[4], p[5], p[7], p[6], c, side);
    mesh_quad_out(m, p[0], p[4], p[6], p[2], c, color_scale(side, 0.9f));
    mesh_quad_out(m, p[1], p[5], p[7], p[3], c, color_scale(side, 0.9f));
}

static vec3 vadd3(vec3 a, float x, float y, float z)
{
    return v3(a.x + x, a.y + y, a.z + z);
}

// ---------------------------------------------------------------------------------------------
// People

enum {
    ARM_SWING,
    ARM_FORWARD,  // pushing a cart
    ARM_HOLD,     // holding a staff or spear upright
    ARM_DOWN,     // carrying something at the side
    ARM_SHIELD,   // shield held in front
    ARM_STRIKE,   // weapon held forward
    ARM_HEAD,     // steadying a load on the head
    ARM_REINS,
    ARM_RAISE,    // raised up and back (throwing, whip, torch)
    ARM_FOLD      // hands together in front
};

enum {
    DRESS_TUNIC,
    DRESS_ROBE,
    DRESS_KILT,
    DRESS_LOINCLOTH,
    DRESS_TROUSERS
};

enum {
    HEAD_HAIR,
    HEAD_BALD,
    HEAD_CAP,
    HEAD_GALEA,
    HEAD_HELMET,
    HEAD_GLADIATOR,
    HEAD_HOOD,
    HEAD_WREATH,
    HEAD_CONICAL,
    HEAD_FEATHERS,
    HEAD_MASK,
    HEAD_TURBAN,
    HEAD_HAT,
    HEAD_CRESTED
};

typedef struct {
    color_t tunic;     // upper body
    color_t skirt;     // lower part of the tunic or robe (0 = tunic)
    color_t legs;      // skin or trousers
    color_t skin;
    color_t hair;
    color_t feet;
    color_t belt;      // 0 = none
    color_t trim;      // stripe on the hem and the toga (0 = none)
    color_t armor;     // torso armour (0 = none)
    color_t head_color;
    color_t crest;
    int dress;
    int head;
    int arm_l, arm_r;
    int sleeves;       // sleeves in the tunic colour
    int bands;         // lorica segmentata
    int toga;
    int beard;
    int bare_chest;
    int lod;           // 1 = fewer triangles
    int seated;        // riding
    int no_legs;       // hidden in a chariot
    float straddle;    // half width of the animal ridden
    float scale;
} body_look;

typedef struct {
    vec3 hand_l, hand_r;
    vec3 elbow_l, elbow_r;
    vec3 head;         // centre of the head
    vec3 shoulder_l, shoulder_r;
    float hip_y, waist_y, chest_y, shoulder_y;
} body_pose;

static void default_look(body_look *b)
{
    memset(b, 0, sizeof(*b));
    b->tunic = 0x9a7a5a;
    b->legs = SKIN;
    b->skin = SKIN;
    b->hair = 0x4a3222;
    b->feet = 0x5a3c24;
    b->scale = 1.0f;
}

#define L_THIGH 0.082f
#define L_SHIN 0.08f
#define ANKLE_Y 0.014f
#define L_UPPER_ARM 0.07f
#define L_FOREARM 0.064f

/** Elbow and hand of an arm: pitch from straight down towards +x, bend of the elbow, splay outwards */
static void arm_joints(vec3 shoulder, float side, float pitch, float bend, float splay, vec3 *elbow, vec3 *hand)
{
    vec3 d1 = v3(sinf(pitch) * cosf(splay), -cosf(pitch) * cosf(splay), side * sinf(splay));
    float p2 = pitch + bend;
    vec3 d2 = v3(sinf(p2) * cosf(splay * 0.5f), -cosf(p2) * cosf(splay * 0.5f), side * sinf(splay * 0.5f));
    *elbow = v3_add(shoulder, v3_scale(d1, L_UPPER_ARM));
    *hand = v3_add(*elbow, v3_scale(d2, L_FOREARM));
}

/** Dome over the head: lower at the back (back_drop) than in front (front) */
static void head_cap(mesh *m, vec3 c, float rx, float ry, float rz, float front, float back_drop, int segs,
    color_t color, color_t lower)
{
    // latitudes above the rim: one for distant walkers, more near the camera so the cap stays round
    static const float LOW[] = { 0.72f };
    static const float HIGH[] = { 0.38f, 0.66f, 0.87f, 0.97f };
    const float *lat = segs >= 10 ? HIGH : LOW;
    int lats = segs >= 10 ? 4 : 1;
    vec3 ring[5][MAX_SEGS], nring[5][MAX_SEGS];
    if (segs > MAX_SEGS) {
        segs = MAX_SEGS;
    }
    for (int j = 0; j < segs; j++) {
        float a = 2 * PI_F * j / segs;
        float ca = cosf(a), sa = sinf(a);
        float drop = ca > 0 ? front * ca : back_drop * ca; // ca < 0 at the back: lower
        float y0 = c.y + drop;
        // the ring follows the ellipsoid: narrower when it is higher up
        float t = (y0 - c.y) / ry;
        if (t > 0.9f) {
            t = 0.9f;
        }
        if (t < -0.9f) {
            t = -0.9f;
        }
        for (int i = 0; i <= lats; i++) {
            // the rim, then each latitude above it (or halfway up from a rim that is higher)
            float tm = t;
            if (i > 0) {
                tm = lat[i - 1] > t ? lat[i - 1] : t + (1 - t) * 0.5f * i / lats;
            }
            float k = sqrtf(fmaxf(0, 1 - tm * tm));
            ring[i][j] = v3(c.x + rx * k * ca, i ? c.y + ry * tm : y0, c.z + rz * k * sa);
            nring[i][j] = v3_normalize(v3(k * ca / rx, tm / ry, k * sa / rz));
        }
    }
    vec3 top = v3(c.x, c.y + ry, c.z);
    for (int j = 0; j < segs; j++) {
        int k = (j + 1) % segs;
        for (int i = 0; i < lats; i++) {
            color_t c0 = i == 0 ? lower : color;
            tri_nc(m, ring[i][j], ring[i][k], ring[i + 1][k], nring[i][j], nring[i][k], nring[i + 1][k], c0, c0,
                color);
            tri_nc(m, ring[i][j], ring[i + 1][k], ring[i + 1][j], nring[i][j], nring[i + 1][k], nring[i + 1][j], c0,
                color, color);
        }
        tri_nc(m, ring[lats][j], ring[lats][k], top, nring[lats][j], nring[lats][k], v3(0, 1, 0), color, color,
            color);
    }
}

/** Flat ring around the head (hat brim, helmet brim): from radius r0 to r1 at height y */
static void brim(mesh *m, vec3 c, float r0, float r1, float droop, int segs, color_t color)
{
    for (int j = 0; j < segs; j++) {
        float a0 = 2 * PI_F * j / segs, a1 = 2 * PI_F * (j + 1) / segs;
        vec3 p0 = v3(c.x + r0 * cosf(a0), c.y, c.z + r0 * sinf(a0));
        vec3 p1 = v3(c.x + r0 * cosf(a1), c.y, c.z + r0 * sinf(a1));
        vec3 q0 = v3(c.x + r1 * cosf(a0), c.y - droop, c.z + r1 * sinf(a0));
        vec3 q1 = v3(c.x + r1 * cosf(a1), c.y - droop, c.z + r1 * sinf(a1));
        quad_n(m, p0, p1, q1, q0, v3(0, 1, 0), color);
    }
}

static void head_gear(mesh *m, const body_look *b, vec3 h, int segs)
{
    // near the camera the head is rounder (detailed_head): caps a little bigger, the hairline above the brows
    int hi = segs >= 10;
    const float grow = hi ? 1.045f : 1;
    const float rx = 0.025f * grow, ry = 0.029f * grow, rz = 0.023f * grow;
    const float hairline = hi ? 0.0125f : 0.006f;
    color_t hc = b->head_color ? b->head_color : b->hair;
    switch (b->head) {
        case HEAD_BALD:
            break;
        case HEAD_HAIR:
        case HEAD_WREATH:
        case HEAD_MASK:
        case HEAD_FEATHERS:
            head_cap(m, vadd3(h, -0.002f, 0.002f, 0), rx * 1.1f, ry * 1.06f, rz * 1.12f, hairline, 0.02f, segs,
                b->hair, color_scale(b->hair, 0.8f));
            if (b->head == HEAD_WREATH) {
                // laurel wreath
                ering w[2] = {
                    { h.y + 0.006f, rx * 1.12f, rz * 1.15f, -0.002f, 0x4f7a32 },
                    { h.y + 0.014f, rx * 1.05f, rz * 1.08f, -0.002f, 0x6a9a3c }
                };
                elathe(m, h.x, h.z, w, 2, segs, 0, 0);
            } else if (b->head == HEAD_FEATHERS) {
                ering w[2] = {
                    { h.y + 0.002f, rx * 1.12f, rz * 1.15f, 0, 0xb03a2e },
                    { h.y + 0.01f, rx * 1.12f, rz * 1.15f, 0, 0xb03a2e }
                };
                elathe(m, h.x, h.z, w, 2, segs, 0, 0);
                for (int i = 0; i < 2; i++) {
                    vec3 base = vadd3(h, -0.022f, 0.012f, i ? 0.006f : -0.008f);
                    vec3 tip = vadd3(base, -0.02f, 0.05f, i ? 0.012f : -0.004f);
                    vec3 side = v3(0.006f, 0, 0);
                    sheet_tri(m, v3_sub(base, side), v3_add(base, side), tip, i ? 0xe8e0d0 : 0x3a6ab0, 0x2a2a2a);
                }
            } else if (b->head == HEAD_MASK) {
                // theatre mask over the face
                ell(m, vadd3(h, 0.02f, -0.002f, 0), 0.008f, 0.03f, 0.022f, 5, 3, hc, color_scale(hc, 0.8f));
                knob(m, vadd3(h, 0.027f, 0.005f, 0.008f), 0.004f, 0x1a1410);
                knob(m, vadd3(h, 0.027f, 0.005f, -0.008f), 0.004f, 0x1a1410);
                knob(m, vadd3(h, 0.027f, -0.013f, 0), 0.005f, 0x1a1410);
            }
            break;
        case HEAD_CAP:
            head_cap(m, vadd3(h, -0.002f, 0.004f, 0), rx * 1.12f, ry * 1.25f, rz * 1.15f, 0.01f, 0.01f, segs,
                hc, color_scale(hc, 0.85f));
            break;
        case HEAD_HOOD:
            head_cap(m, vadd3(h, -0.004f, 0.002f, 0), rx * 1.2f, ry * 1.15f, rz * 1.25f, 0.012f, 0.045f, segs,
                hc, color_scale(hc, 0.85f));
            break;
        case HEAD_TURBAN:
            head_cap(m, vadd3(h, -0.002f, 0.006f, 0), rx * 1.2f, ry * 1.2f, rz * 1.25f, 0.008f, 0.012f, segs,
                hc, color_scale(hc, 0.85f));
            ell(m, vadd3(h, -0.002f, 0.025f, 0), rx * 1.0f, 0.014f, rz * 1.05f, segs, segs > 5 ? 3 : 2, hc,
                color_scale(hc, 0.9f));
            break;
        case HEAD_HAT: {
            head_cap(m, vadd3(h, -0.002f, 0.002f, 0), rx * 1.1f, ry * 1.06f, rz * 1.12f, hairline, 0.02f, segs,
                b->hair, color_scale(b->hair, 0.8f));
            ering crown[3] = {
                { h.y + 0.012f, 0.026f, 0.025f, 0, hc },
                { h.y + 0.034f, 0.018f, 0.017f, 0, hc },
                { h.y + 0.04f, 0, 0, 0, color_scale(hc, 1.1f) }
            };
            elathe(m, h.x, h.z, crown, 3, segs, 0, 0);
            brim(m, vadd3(h, 0, 0.013f, 0), 0.024f, 0.05f, 0.006f, segs, hc);
            break;
        }
        case HEAD_GALEA:
        case HEAD_HELMET:
        case HEAD_GLADIATOR:
        case HEAD_CONICAL:
        case HEAD_CRESTED: {
            color_t metal = hc;
            head_cap(m, vadd3(h, -0.002f, 0.003f, 0), rx * 1.18f, ry * 1.12f, rz * 1.2f, 0.01f, 0.018f, segs,
                metal, color_scale(metal, 0.8f));
            if (b->head == HEAD_HELMET) {
                // a narrow rim and a knob on top
                brim(m, vadd3(h, 0, 0.004f, 0), 0.027f, 0.036f, 0.005f, segs, color_scale(metal, 0.9f));
                limb_c(m, vadd3(h, -0.002f, 0.03f, 0), vadd3(h, -0.002f, 0.042f, 0), 0.006f, 0.004f, 4, metal, metal, 2);
            }
            if (b->head == HEAD_CONICAL) {
                ering cone[2] = {
                    { h.y + 0.022f, 0.02f, 0.019f, -0.002f, metal },
                    { h.y + 0.052f, 0, 0, -0.004f, color_scale(metal, 1.15f) }
                };
                elathe(m, h.x, h.z, cone, 2, segs, 0, 0);
            }
            if (b->head == HEAD_GALEA || b->head == HEAD_GLADIATOR) {
                // neck guard
                vec3 n0 = vadd3(h, -0.026f, -0.012f, -0.022f), n1 = vadd3(h, -0.026f, -0.012f, 0.022f);
                vec3 n2 = vadd3(h, -0.042f, -0.022f, 0.026f), n3 = vadd3(h, -0.042f, -0.022f, -0.026f);
                sheet_quad(m, n0, n1, n2, n3, metal, color_scale(metal, 0.7f));
            }
            if (b->head == HEAD_GALEA && segs > 5) {
                // cheek guards
                for (int s = -1; s <= 1; s += 2) {
                    vec3 c0 = vadd3(h, 0.006f, -0.002f, s * 0.027f), c1 = vadd3(h, 0.018f, -0.004f, s * 0.025f);
                    vec3 c2 = vadd3(h, 0.012f, -0.026f, s * 0.02f);
                    sheet_tri(m, c0, c1, c2, metal, color_scale(metal, 0.7f));
                }
            }
            if (b->head == HEAD_GLADIATOR) {
                brim(m, vadd3(h, 0, 0.002f, 0), 0.026f, 0.045f, 0.01f, segs, metal);
                // grille over the face
                ell(m, vadd3(h, 0.016f, -0.004f, 0), 0.012f, 0.022f, 0.02f, 5, 2, color_scale(metal, 0.75f),
                    color_scale(metal, 0.6f));
            }
            if (b->crest) {
                // plume along the top of the helmet
                ell(m, vadd3(h, -0.004f, 0.04f, 0), 0.028f, 0.016f, 0.006f, 6, 2, b->crest, color_scale(b->crest, 0.75f));
            }
            break;
        }
    }
}

/** Sandal or shoe from the heel to the toe: a wedge, high at the heel */
static void foot(mesh *m, vec3 heel, vec3 toe, color_t color)
{
    const float hw = 0.0085f, h = 0.016f;
    vec3 h0 = vadd3(heel, 0, 0, -hw), h1 = vadd3(heel, 0, 0, hw);
    vec3 t0 = vadd3(h0, 0, h, 0), t1 = vadd3(h1, 0, h, 0);
    vec3 e0 = vadd3(toe, 0, 0, -hw * 0.8f), e1 = vadd3(toe, 0, 0, hw * 0.8f);
    vec3 c = v3_scale(v3_add(heel, toe), 0.5f);
    c.y += h * 0.3f;
    mesh_quad_out(m, t0, t1, e1, e0, c, color_scale(color, 1.1f));
    mesh_quad_out(m, h0, h1, t1, t0, c, color_scale(color, 0.8f));
    mesh_tri_out(m, h0, t0, e0, c, color);
    mesh_tri_out(m, h1, t1, e1, c, color);
}

/** Wedge along x from the heel to the toe, `h` high at the heel and `hw` half wide */
static void foot_shape(mesh *m, vec3 heel, vec3 toe, float hw, float h, color_t color)
{
    vec3 h0 = vadd3(heel, 0, 0, -hw), h1 = vadd3(heel, 0, 0, hw);
    vec3 t0 = vadd3(h0, 0, h, 0), t1 = vadd3(h1, 0, h, 0);
    vec3 e0 = vadd3(toe, 0, 0, -hw * 0.8f), e1 = vadd3(toe, 0, 0, hw * 0.8f);
    vec3 f0 = vadd3(e0, 0, h * 0.35f, 0), f1 = vadd3(e1, 0, h * 0.35f, 0);
    vec3 c = v3_scale(v3_add(heel, toe), 0.5f);
    c.y += h * 0.3f;
    mesh_quad_out(m, t0, t1, f1, f0, c, color_scale(color, 1.08f));
    mesh_quad_out(m, e0, e1, f1, f0, c, color_scale(color, 0.95f));
    mesh_quad_out(m, h0, h1, t1, t0, c, color_scale(color, 0.8f));
    mesh_quad_out(m, h0, t0, f0, e0, c, color);
    mesh_quad_out(m, h1, t1, f1, e1, c, color);
}

/** Sandal: leather sole, the bare foot on it and straps over it */
static void sandal(mesh *m, vec3 heel, vec3 toe, color_t leather, color_t skin)
{
    const float sole = 0.004f, hw = 0.0088f, h = 0.012f;
    foot_shape(m, vadd3(heel, -0.002f, 0, 0), vadd3(toe, 0.003f, 0, 0), hw + 0.001f, sole, color_scale(leather, 0.8f));
    vec3 h2 = vadd3(heel, 0, sole, 0), t2 = vadd3(toe, 0, sole, 0);
    foot_shape(m, h2, t2, hw, h, skin);
    static const float AT[3] = { 0.12f, 0.45f, 0.78f };
    for (int i = 0; i < 3; i++) {
        float t = AT[i];
        vec3 p = v3_add(h2, v3_scale(v3_sub(t2, h2), t));
        float top = h * (1 - t) + h * 0.35f * t;
        float w = hw * (1 - 0.2f * t) + 0.0012f;
        mesh_box(m, p.x - 0.0022f, p.y + 0.0005f, p.z - w, p.x + 0.0022f, p.y + top + 0.0012f, p.z + w,
            leather, color_scale(leather, 1.1f));
    }
}

/** Tunic or robe skirt with folds: every other column of vertices out and lighter, deepest at the hem */
static void folded_skirt(mesh *m, const ering *ring, int count, int segs, float depth)
{
    if (count > MAX_RINGS) {
        count = MAX_RINGS;
    }
    if (segs > MAX_SEGS) {
        segs = MAX_SEGS;
    }
    vec3 p[MAX_RINGS][MAX_SEGS], n[MAX_RINGS][MAX_SEGS];
    color_t c[MAX_RINGS][MAX_SEGS];
    for (int i = 0; i < count; i++) {
        float f = count > 1 ? depth * (float) (count - 1 - i) / (count - 1) : 0;
        int lo = i > 0 ? i - 1 : i, hi = i < count - 1 ? i + 1 : i;
        float dr = (ring[hi].rx + ring[hi].rz - ring[lo].rx - ring[lo].rz) / 2, dy = ring[hi].y - ring[lo].y;
        float len = sqrtf(dr * dr + dy * dy);
        float nr = len > 1e-6f ? dy / len : 1, ny = len > 1e-6f ? -dr / len : 0;
        for (int j = 0; j < segs; j++) {
            float a = 2 * PI_F * j / segs;
            float ca = cosf(a), sa = sinf(a);
            float fold = (j & 1) ? 1.0f : -1.0f;
            float k = 1 + f * fold;
            p[i][j] = v3(ring[i].ox + ring[i].rx * k * ca, ring[i].y, ring[i].rz * k * sa);
            n[i][j] = v3_normalize(v3(nr * ca, ny, nr * sa));
            c[i][j] = color_scale(ring[i].color, 1 + fold * f * 2.2f);
        }
    }
    for (int i = 0; i < count - 1; i++) {
        for (int j = 0; j < segs; j++) {
            int k = (j + 1) % segs;
            tri_nc(m, p[i][j], p[i][k], p[i + 1][k], n[i][j], n[i][k], n[i + 1][k], c[i][j], c[i][k], c[i + 1][k]);
            tri_nc(m, p[i][j], p[i + 1][k], p[i + 1][j], n[i][j], n[i + 1][k], n[i + 1][j], c[i][j], c[i + 1][k],
                c[i + 1][j]);
        }
    }
}

/** A face and skull shaped as one surface: chin, jaw, cheeks, brow and crown; with eyes, brows, mouth, ears */
static void detailed_head(mesh *m, vec3 h, color_t skin, color_t hair)
{
    color_t lo = color_scale(skin, 0.86f), mid = skin, up = color_scale(skin, 1.05f);
    ering r[9] = {
        { h.y - 0.030f, 0.006f, 0.008f, 0.012f, lo },
        { h.y - 0.026f, 0.013f, 0.014f, 0.009f, lo },
        { h.y - 0.018f, 0.020f, 0.019f, 0.004f, mid },
        { h.y - 0.008f, 0.024f, 0.0222f, 0.002f, mid },
        { h.y + 0.004f, 0.0255f, 0.0235f, 0.001f, mid },
        { h.y + 0.014f, 0.025f, 0.023f, 0, up },
        { h.y + 0.022f, 0.021f, 0.019f, -0.001f, up },
        { h.y + 0.028f, 0.012f, 0.011f, -0.002f, up },
        { h.y + 0.0305f, 0, 0, -0.002f, up }
    };
    elathe(m, h.x, h.z, r, 9, 12, 1, 0);
    // nose
    vec3 n0 = vadd3(h, 0.0245f, 0.005f, 0), n1 = vadd3(h, 0.0325f, -0.006f, 0);
    vec3 n2 = vadd3(h, 0.0255f, -0.009f, 0.0052f), n3 = vadd3(h, 0.0255f, -0.009f, -0.0052f);
    tri_n(m, n0, n1, n2, v3(0.4f, 0.2f, 1), skin);
    tri_n(m, n0, n3, n1, v3(0.4f, 0.2f, -1), skin);
    tri_n(m, n1, n3, n2, v3(0.3f, -1, 0), color_scale(skin, 0.75f));
    color_t dark = color_scale(hair, 0.7f);
    for (int s = -1; s <= 1; s += 2) {
        // eye: white and iris, a brow over it
        ell(m, vadd3(h, 0.0236f, 0.003f, s * 0.0085f), 0.0022f, 0.0021f, 0.0036f, 6, 3, 0xece6da, 0xd8d0c2);
        ell(m, vadd3(h, 0.0254f, 0.003f, s * 0.0085f), 0.0012f, 0.0016f, 0.0016f, 5, 3, 0x2e2018, 0x1e140e);
        limb_c(m, vadd3(h, 0.0258f, 0.0088f, s * 0.0035f), vadd3(h, 0.0242f, 0.0092f, s * 0.0128f), 0.0013f, 0.001f, 3,
            dark, dark, 3);
        // ear
        ell(m, vadd3(h, -0.001f, 0.001f, s * 0.0232f), 0.0058f, 0.009f, 0.0026f, 6, 3, color_scale(skin, 0.98f),
            color_scale(skin, 0.85f));
    }
    // mouth
    color_t lips = color_mix(skin, 0x8a3a30, 0.45f);
    quad_n(m, vadd3(h, 0.0249f, -0.0146f, -0.0052f), vadd3(h, 0.0249f, -0.0146f, 0.0052f),
        vadd3(h, 0.0254f, -0.0124f, 0.0055f), vadd3(h, 0.0254f, -0.0124f, -0.0055f), v3(1, 0, 0), lips);
}

/** Hand at the end of a forearm: a rounded palm and fingers along the forearm, and a thumb */
static void detailed_hand(mesh *m, vec3 elbow, vec3 hand, float side, color_t skin)
{
    vec3 dir = v3_normalize(v3_sub(hand, elbow));
    vec3 wrist = v3_sub(hand, v3_scale(dir, 0.006f));
    vec3 tip = v3_add(hand, v3_scale(dir, 0.011f));
    limb_c(m, wrist, tip, 0.0068f, 0.0058f, 6, skin, color_scale(skin, 0.95f), 2);
    // the thumb points forwards and in, towards the body's front
    vec3 in = v3_normalize(v3_add(v3(1, 0, 0), v3(0, 0, -side * 0.6f)));
    vec3 t0 = v3_add(wrist, v3_scale(dir, 0.003f));
    vec3 t1 = v3_add(v3_add(t0, v3_scale(dir, 0.006f)), v3_scale(in, 0.0065f));
    limb_c(m, t0, t1, 0.0026f, 0.0021f, 4, skin, skin, 2);
}

/**
 * A person standing at the origin, facing +x, about 0.36 high (times scale). pose 0..3 walks.
 */
static void humanoid(mesh *m, const body_look *b, int pose, body_pose *out)
{
    int start = m->count;
    int hi = figure_detail;         // near the camera: every detail
    int lod = b->lod && !hi;
    int segs = hi ? 9 : (lod ? 4 : 5);    // thighs
    int lsegs = hi ? 7 : (lod ? 3 : 4);   // shins and arms
    int tsegs = hi ? 14 : (lod ? 6 : 7);  // body
    float phase = pose * PI_F / 2;
    float swing = b->seated ? 0 : sinf(phase);
    color_t skirt = b->skirt ? b->skirt : b->tunic;
    color_t legs = b->legs;
    body_pose bp;
    // legs: left (-z) leg forward when swing > 0
    float thigh[2], knee[2];
    for (int s = 0; s < 2; s++) {
        float sw = s ? -swing : swing;
        thigh[s] = 0.34f * sw;
        knee[s] = sw < -0.1f ? 0.38f : 0.06f;
        if (pose == 2 && s == 0) {
            knee[s] = 0.45f; // passing: the left foot comes forward
            thigh[s] = 0.18f;
        }
    }
    float hip_y = 0;
    for (int s = 0; s < 2; s++) {
        float drop = L_THIGH * cosf(thigh[s]) + L_SHIN * cosf(thigh[s] - knee[s]);
        if (drop > hip_y) {
            hip_y = drop;
        }
    }
    hip_y += ANKLE_Y;
    if (b->seated) {
        hip_y = 0.176f;
    }
    float waist = hip_y + 0.03f, chest = hip_y + 0.072f, shoulder = hip_y + 0.098f, neck = hip_y + 0.11f;
    bp.hip_y = hip_y;
    bp.waist_y = waist;
    bp.chest_y = chest;
    bp.shoulder_y = shoulder;
    int robe = b->dress == DRESS_ROBE;
    // legs and feet
    for (int s = 0; s < 2; s++) {
        float side = s ? 1.0f : -1.0f;
        vec3 hip = v3(0, hip_y, side * 0.021f);
        vec3 k, ankle;
        if (b->seated) {
            k = v3(0.07f, hip_y - 0.03f, side * (b->straddle + 0.015f));
            ankle = v3(0.045f, hip_y - 0.11f, side * (b->straddle + 0.008f));
            hip = v3(0, hip_y, side * 0.03f);
        } else {
            k = v3_add(hip, v3(sinf(thigh[s]) * L_THIGH, -cosf(thigh[s]) * L_THIGH, side * 0.002f));
            float a2 = thigh[s] - knee[s];
            ankle = v3_add(k, v3(sinf(a2) * L_SHIN, -cosf(a2) * L_SHIN, 0));
        }
        if (!robe && !b->no_legs) {
            color_t shin_bottom = b->dress == DRESS_TROUSERS ? color_scale(legs, 0.9f) : legs;
            if (hi) {
                // thigh, knee, a calf that swells behind the shin, a slim ankle
                vec3 calf = v3_add(k, v3_scale(v3_sub(ankle, k), 0.36f));
                calf.x -= 0.0025f;
                limb(m, hip, k, 0.0185f, 0.0122f, segs, legs, legs);
                ell(m, k, 0.0126f, 0.0126f, 0.0124f, 8, 4, legs, color_scale(legs, 0.92f));
                limb(m, k, calf, 0.0122f, 0.0134f, lsegs, legs, legs);
                limb(m, calf, ankle, 0.0134f, 0.0074f, lsegs, legs, shin_bottom);
            } else {
                limb(m, hip, k, 0.018f, 0.0125f, segs, legs, legs);
                limb(m, k, ankle, 0.0125f, 0.0085f, lsegs, legs, shin_bottom);
            }
        }
        // sandal or boot
        float lift = ankle.y - ANKLE_Y;
        if (robe) {
            ankle = v3(swing * side * -0.028f, ANKLE_Y, side * 0.022f);
            lift = 0;
        }
        if (!b->no_legs) {
            vec3 heel = v3(ankle.x - 0.012f, ankle.y - ANKLE_Y, ankle.z);
            vec3 toe = v3(ankle.x + 0.032f, lift > 0.01f ? ankle.y - ANKLE_Y + 0.004f : 0.0f, ankle.z);
            if (hi && b->dress != DRESS_TROUSERS) {
                sandal(m, heel, toe, b->feet, b->skin);
            } else {
                foot(m, heel, toe, b->feet);
            }
        }
    }
    // skirt of the tunic, robe or kilt
    float stride = fabsf(swing) * 0.012f;
    if (robe) {
        ering r[6];
        int n = 0;
        color_t hem = b->trim ? b->trim : color_scale(skirt, 0.9f);
        r[n++] = (ering) { 0.03f, 0.05f + stride, 0.054f, 0, hem };
        if (b->trim) {
            r[n++] = (ering) { 0.045f, 0.048f + stride, 0.052f, 0, hem };
            r[n++] = (ering) { 0.045f, 0.048f + stride, 0.052f, 0, color_scale(skirt, 0.92f) };
        }
        r[n++] = (ering) { hip_y - 0.07f, 0.04f, 0.046f, 0, skirt };
        r[n++] = (ering) { hip_y, 0.031f, 0.04f, 0, skirt };
        r[n++] = (ering) { waist + 0.002f, 0.025f, 0.033f, 0, skirt };
        if (hi && !b->trim) {
            folded_skirt(m, r, n, 16, 0.05f);
        } else {
            elathe(m, 0, 0, r, n, tsegs, 0, 0);
        }
    } else if (b->dress == DRESS_LOINCLOTH) {
        ering r[3] = {
            { hip_y - 0.03f, 0.03f, 0.04f, 0, skirt },
            { hip_y, 0.029f, 0.039f, 0, skirt },
            { waist + 0.002f, 0.025f, 0.033f, 0, skirt }
        };
        elathe(m, 0, 0, r, 3, tsegs, 0, 0);
    } else if (b->seated || b->no_legs) {
        // only the hips show
        ering r[2] = {
            { hip_y - 0.016f, 0.036f, 0.046f, 0, color_scale(skirt, 0.92f) },
            { waist + 0.002f, 0.025f, 0.033f, 0, skirt }
        };
        elathe(m, 0, 0, r, 2, tsegs, 0, 0);
    } else {
        float hem_y = b->dress == DRESS_KILT ? hip_y - 0.05f : (b->dress == DRESS_TROUSERS ? hip_y - 0.038f : hip_y - 0.064f);
        ering r[3] = {
            { hem_y, 0.038f + stride, 0.047f, 0, color_scale(skirt, 0.92f) },
            { hip_y, 0.031f, 0.04f, 0, skirt },
            { waist + 0.002f, 0.025f, 0.033f, 0, skirt }
        };
        if (hi) {
            folded_skirt(m, r, 3, 16, b->dress == DRESS_KILT ? 0.09f : 0.06f);
            if (b->trim) {
                // a coloured hem
                ering hem[2] = {
                    { hem_y - 0.0005f, 0.0386f + stride, 0.0476f, 0, b->trim },
                    { hem_y + 0.006f, 0.0376f + stride * 0.9f, 0.0466f, 0, b->trim }
                };
                elathe(m, 0, 0, hem, 2, 16, 0, 0);
            }
        } else {
            elathe(m, 0, 0, r, 3, tsegs, 0, 0);
        }
    }
    // torso
    color_t top = b->armor ? b->armor : (b->bare_chest ? b->skin : b->tunic);
    if (b->bands && b->armor) {
        // lorica segmentata: bands of iron
        color_t a0 = b->armor, a1 = color_scale(b->armor, 0.78f);
        ering r[9] = {
            { waist, 0.025f, 0.034f, 0, a0 },
            { waist + 0.014f, 0.028f, 0.038f, 0, a0 },
            { waist + 0.014f, 0.028f, 0.038f, 0, a1 },
            { waist + 0.028f, 0.031f, 0.042f, 0, a1 },
            { waist + 0.028f, 0.031f, 0.042f, 0, a0 },
            { chest + 0.004f, 0.032f, 0.045f, 0, a0 },
            { chest + 0.004f, 0.032f, 0.045f, 0, a1 },
            { shoulder, 0.028f, 0.048f, 0, color_scale(a0, 1.1f) },
            { neck, 0.013f, 0.015f, 0, a0 }
        };
        elathe(m, 0, 0, r, 9, tsegs, 0, 0);
    } else if (hi) {
        // waist, belly, chest pushed forward, shoulders, the slope up to the neck; a neckline
        int clothed = !b->armor && !b->bare_chest;
        color_t neck_c = clothed ? b->skin : top;
        ering r[9];
        int n = 0;
        r[n++] = (ering) { waist, 0.024f, 0.032f, 0, top };
        r[n++] = (ering) { waist + 0.017f, 0.0275f, 0.038f, 0.0015f, top };
        r[n++] = (ering) { chest, 0.0315f, 0.0445f, 0.003f, top };
        r[n++] = (ering) { chest + 0.014f, 0.0305f, 0.047f, 0.0025f, top };
        r[n++] = (ering) { shoulder, 0.026f, 0.0485f, 0.0005f, color_scale(top, 1.05f) };
        r[n++] = (ering) { shoulder + 0.006f, 0.019f, 0.033f, 0, color_scale(top, 1.05f) };
        if (clothed) {
            r[n++] = (ering) { shoulder + 0.006f, 0.019f, 0.033f, 0, neck_c };
        }
        r[n++] = (ering) { neck, 0.013f, 0.015f, 0, neck_c };
        elathe(m, 0, 0, r, n, tsegs, 0, 0);
    } else {
        ering r[4] = {
            { waist, 0.024f, 0.032f, 0, top },
            { chest, 0.031f, 0.044f, 0, top },
            { shoulder, 0.027f, 0.047f, 0, color_scale(top, 1.05f) },
            { neck, 0.013f, 0.015f, 0, top }
        };
        elathe(m, 0, 0, r, 4, tsegs, 0, 0);
    }
    if (b->belt) {
        ering r[2] = {
            { waist - 0.006f, 0.027f, 0.035f, 0, b->belt },
            { waist + 0.006f, 0.027f, 0.035f, 0, b->belt }
        };
        elathe(m, 0, 0, r, 2, tsegs, 0, 0);
        if (hi) {
            knob(m, v3(0.0275f, waist, 0), 0.0042f, BRONZE);
        }
    }
    if (b->toga) {
        // the draped end of the toga over the left shoulder and across the chest
        color_t t = b->tunic, edge = b->trim ? b->trim : color_scale(b->tunic, 0.9f);
        vec3 p[MAX_SEGS], q[MAX_SEGS], e[MAX_SEGS], nn[MAX_SEGS];
        for (int j = 0; j < tsegs; j++) {
            float a = 2 * PI_F * j / tsegs;
            float ca = cosf(a), sa = sinf(a);
            // high on the left shoulder (-z), low on the right hip
            float y = (waist + shoulder) / 2 + 0.035f * -sa;
            float rx = 0.034f, rz = 0.05f - 0.006f * sa;
            p[j] = v3(rx * ca, y + 0.014f, rz * sa);
            q[j] = v3(rx * ca, y - 0.008f, rz * sa);
            e[j] = v3((rx + 0.001f) * ca, y - 0.016f, (rz + 0.001f) * sa);
            nn[j] = v3(ca, 0.2f, sa);
        }
        for (int j = 0; j < tsegs; j++) {
            int k = (j + 1) % tsegs;
            tri_nc(m, q[j], q[k], p[k], nn[j], nn[k], nn[k], t, t, t);
            tri_nc(m, q[j], p[k], p[j], nn[j], nn[k], nn[j], t, t, t);
            tri_nc(m, e[j], e[k], q[k], nn[j], nn[k], nn[k], edge, edge, edge);
            tri_nc(m, e[j], q[k], q[j], nn[j], nn[k], nn[j], edge, edge, edge);
        }
    }
    // neck and head
    vec3 head = v3(0.002f, hip_y + 0.143f, 0);
    limb(m, v3(0, neck - 0.006f, 0), v3(0.002f, head.y - 0.018f, 0), 0.011f, 0.01f, lsegs, b->skin,
        b->skin);
    int hsegs = hi ? 12 : (lod ? 5 : 6);
    if (hi) {
        detailed_head(m, head, b->skin, b->hair);
    } else {
        ell(m, head, 0.025f, 0.029f, 0.023f, hsegs, lod ? 3 : 4, color_scale(b->skin, 1.05f),
            color_scale(b->skin, 0.85f));
    }
    if (!lod && !hi) {
        // nose
        vec3 n0 = vadd3(head, 0.022f, 0.006f, 0), n1 = vadd3(head, 0.031f, -0.004f, 0);
        vec3 n2 = vadd3(head, 0.022f, -0.006f, 0.005f), n3 = vadd3(head, 0.022f, -0.006f, -0.005f);
        tri_n(m, n0, n1, n2, v3(0.4f, 0.2f, 1), b->skin);
        tri_n(m, n0, n3, n1, v3(0.4f, 0.2f, -1), b->skin);
        tri_n(m, n1, n3, n2, v3(0.3f, -1, 0), color_scale(b->skin, 0.8f));
    }
    if (b->beard) {
        ell(m, vadd3(head, 0.011f, -0.02f, 0), 0.018f, 0.016f, 0.018f, hi ? 10 : 5, hi ? 5 : 3, b->hair,
            color_scale(b->hair, 0.8f));
    }
    head_gear(m, b, head, hsegs);
    bp.head = head;
    // arms
    for (int s = 0; s < 2; s++) {
        float side = s ? 1.0f : -1.0f;
        int mode = s ? b->arm_r : b->arm_l;
        vec3 sh = v3(-0.002f, shoulder - 0.006f, side * 0.048f);
        vec3 elbow, hand;
        float sw = s ? swing : -swing; // opposite to the leg on the same side
        switch (mode) {
            case ARM_FORWARD: arm_joints(sh, side, 0.35f, 0.55f, 0.1f, &elbow, &hand); break;
            case ARM_HOLD: arm_joints(sh, side, 0.18f, 1.25f, 0.16f, &elbow, &hand); break;
            case ARM_DOWN: arm_joints(sh, side, 0.06f * sw, 0.08f, 0.2f, &elbow, &hand); break;
            case ARM_SHIELD: arm_joints(sh, side, 0.4f, 1.15f, 0.1f, &elbow, &hand); break;
            case ARM_STRIKE: arm_joints(sh, side, 0.75f, 0.45f, 0.12f, &elbow, &hand); break;
            case ARM_REINS: arm_joints(sh, side, 0.55f, 0.75f, 0.05f, &elbow, &hand); break;
            case ARM_RAISE: arm_joints(sh, side, 2.5f, -0.5f, 0.3f, &elbow, &hand); break;
            case ARM_HEAD:
                elbow = v3_add(sh, v3(0.012f, 0.045f, side * 0.03f));
                hand = v3(0.004f, head.y + 0.035f, side * 0.022f);
                break;
            case ARM_FOLD:
                elbow = v3_add(sh, v3(0.012f, -0.062f, side * 0.008f));
                hand = v3(0.04f, chest - 0.022f, side * 0.006f);
                break;
            default:
                arm_joints(sh, side, 0.42f * sw, 0.25f + (sw > 0 ? 0.3f * sw : 0), 0.1f, &elbow, &hand);
                break;
        }
        color_t upper = b->sleeves ? b->tunic : b->skin;
        if (b->armor && b->bands) {
            upper = b->armor;
        }
        if (hi) {
            // shoulder, a short sleeve over the upper arm, elbow, forearm and a proper hand
            int short_sleeve = !b->sleeves && !b->armor && !b->bare_chest && b->dress != DRESS_LOINCLOTH;
            color_t sh_c = short_sleeve ? b->tunic : upper;
            ell(m, sh, 0.0145f, 0.0135f, 0.0135f, 8, 4, color_scale(sh_c, 1.04f), sh_c);
            if (short_sleeve) {
                vec3 cuff = v3_add(sh, v3_scale(v3_sub(elbow, sh), 0.45f));
                limb_c(m, sh, cuff, 0.0148f, 0.0136f, lsegs, b->tunic, color_scale(b->tunic, 0.92f), 0);
                limb(m, cuff, elbow, 0.011f, 0.0092f, lsegs, b->skin, b->skin);
            } else {
                limb(m, sh, elbow, b->sleeves ? 0.0135f : 0.0125f, 0.0095f, lsegs, upper, upper);
            }
            ell(m, elbow, 0.0095f, 0.0095f, 0.0095f, 6, 3, b->sleeves ? upper : b->skin,
                b->sleeves ? upper : b->skin);
            vec3 dir = v3_normalize(v3_sub(hand, elbow));
            limb(m, elbow, v3_sub(hand, v3_scale(dir, 0.006f)), 0.0094f, 0.0062f, lsegs, b->skin, b->skin);
            detailed_hand(m, elbow, hand, side, b->skin);
        } else {
            limb(m, sh, elbow, b->sleeves ? 0.0135f : 0.0125f, 0.0095f, lsegs, upper, upper);
            limb(m, elbow, hand, 0.0092f, 0.007f, lsegs, b->skin, b->skin);
            if (!lod) {
                knob(m, hand, 0.0095f, b->skin);
            }
        }
        if (s) {
            bp.hand_r = hand;
            bp.elbow_r = elbow;
            bp.shoulder_r = sh;
        } else {
            bp.hand_l = hand;
            bp.elbow_l = elbow;
            bp.shoulder_l = sh;
        }
    }
    if (b->armor && b->bands && !lod) {
        // shoulder plates
        for (int s = -1; s <= 1; s += 2) {
            ell(m, v3(-0.002f, shoulder + 0.002f, s * 0.042f), 0.024f, 0.012f, 0.018f, 5, 2, b->armor,
                color_scale(b->armor, 0.75f));
        }
    }
    float s = b->scale;
    if (s != 1.0f) {
        for (int i = start; i < m->count; i++) {
            m->v[i].x *= s;
            m->v[i].y *= s;
            m->v[i].z *= s;
        }
        bp.hand_l = v3_scale(bp.hand_l, s);
        bp.hand_r = v3_scale(bp.hand_r, s);
        bp.elbow_l = v3_scale(bp.elbow_l, s);
        bp.elbow_r = v3_scale(bp.elbow_r, s);
        bp.shoulder_l = v3_scale(bp.shoulder_l, s);
        bp.shoulder_r = v3_scale(bp.shoulder_r, s);
        bp.head = v3_scale(bp.head, s);
        bp.hip_y *= s;
        bp.waist_y *= s;
        bp.chest_y *= s;
        bp.shoulder_y *= s;
    }
    if (out) {
        *out = bp;
    }
}

/** Moves the triangles added since `start` */
static void shift_from(mesh *m, int start, float dx, float dy, float dz)
{
    for (int i = start; i < m->count; i++) {
        m->v[i].x += dx;
        m->v[i].y += dy;
        m->v[i].z += dz;
    }
}

static body_pose shift_pose(body_pose p, float dx, float dy, float dz)
{
    vec3 d = v3(dx, dy, dz);
    p.hand_l = v3_add(p.hand_l, d);
    p.hand_r = v3_add(p.hand_r, d);
    p.elbow_l = v3_add(p.elbow_l, d);
    p.elbow_r = v3_add(p.elbow_r, d);
    p.shoulder_l = v3_add(p.shoulder_l, d);
    p.shoulder_r = v3_add(p.shoulder_r, d);
    p.head = v3_add(p.head, d);
    p.hip_y += dy;
    p.waist_y += dy;
    p.chest_y += dy;
    p.shoulder_y += dy;
    return p;
}

// ---------------------------------------------------------------------------------------------
// Things people carry

/** Pole held upright in a hand: from below the hand to its top */
static void pole(mesh *m, vec3 hand, float below, float above, float r, color_t color)
{
    limb_c(m, vadd3(hand, 0, -below, 0), vadd3(hand, 0, above, 0), r, r * 0.85f, 4, color, color, 0);
}

static void spear(mesh *m, vec3 hand, float len, color_t shaft, color_t head)
{
    pole(m, hand, 0.12f, len - 0.12f, 0.0045f, shaft);
    vec3 tip = vadd3(hand, 0, len - 0.12f, 0);
    limb_c(m, tip, vadd3(tip, 0, 0.045f, 0), 0.008f, 0.0f, 4, head, color_scale(head, 1.2f), 1);
}

/** Javelin held raised, pointing forward and up */
static void javelin_raised(mesh *m, vec3 hand)
{
    vec3 dir = v3_normalize(v3(1, 0.35f, 0));
    vec3 back = v3_sub(hand, v3_scale(dir, 0.12f)), front = v3_add(hand, v3_scale(dir, 0.16f));
    limb(m, back, front, 0.004f, 0.0035f, 4, WOOD, WOOD);
    limb_c(m, front, v3_add(front, v3_scale(dir, 0.05f)), 0.006f, 0.0f, 4, IRON, 0xb0b0b8, 1);
}

static void gladius(mesh *m, vec3 hand, vec3 dir)
{
    dir = v3_normalize(dir);
    vec3 guard = v3_add(hand, v3_scale(dir, 0.012f));
    vec3 tip = v3_add(guard, v3_scale(dir, 0.075f));
    vec3 side = v3_normalize(v3_cross(dir, v3(0, 1, 0)));
    if (v3_dot(side, side) < 0.5f) {
        side = v3(0, 0, 1);
    }
    vec3 flat = v3_normalize(v3_cross(dir, side));
    // blade: a flat diamond section
    vec3 w = v3_scale(side, 0.007f), t = v3_scale(flat, 0.002f);
    vec3 a = v3_add(guard, w), b = v3_sub(guard, w), c = v3_add(guard, t), d = v3_sub(guard, t);
    color_t steel = 0xc8ccd4;
    tri_n(m, a, c, tip, v3_add(side, flat), steel);
    tri_n(m, c, b, tip, v3_sub(flat, side), color_scale(steel, 0.9f));
    tri_n(m, b, d, tip, v3_scale(v3_add(side, flat), -1), color_scale(steel, 0.8f));
    tri_n(m, d, a, tip, v3_sub(side, flat), color_scale(steel, 0.85f));
    limb(m, v3_sub(guard, v3_scale(side, 0.012f)), v3_add(guard, v3_scale(side, 0.012f)), 0.003f, 0.003f, 3, BRONZE,
        BRONZE);
}

/** Curved rectangular scutum on the left arm */
static void scutum(mesh *m, vec3 hand, color_t face, color_t boss)
{
    // the shield faces out to the left (-z) and a little forward
    const float half_w = 0.052f, half_h = 0.085f, bulge = 0.016f;
    vec3 c = vadd3(hand, 0.012f, -0.01f, -0.024f);
    float yaw = 0.35f;
    vec3 out = v3(sinf(yaw), 0, -cosf(yaw)); // facing direction
    vec3 across = v3(cosf(yaw), 0, sinf(yaw));
    vec3 col[4][2];
    vec3 nrm[4];
    for (int i = 0; i < 4; i++) {
        float t = -1 + 2 * i / 3.0f;
        float curve = bulge * (1 - t * t);
        vec3 p = v3_add(c, v3_add(v3_scale(across, t * half_w), v3_scale(out, curve)));
        col[i][0] = vadd3(p, 0, -half_h, 0);
        col[i][1] = vadd3(p, 0, half_h, 0);
        nrm[i] = v3_normalize(v3_add(out, v3_scale(across, t * 0.8f)));
    }
    color_t back = 0x6a4a2a;
    for (int i = 0; i < 3; i++) {
        tri_nc(m, col[i][0], col[i + 1][0], col[i + 1][1], nrm[i], nrm[i + 1], nrm[i + 1], face, face, face);
        tri_nc(m, col[i][0], col[i + 1][1], col[i][1], nrm[i], nrm[i + 1], nrm[i], face, face, face);
        vec3 bn0 = v3_scale(nrm[i], -1), bn1 = v3_scale(nrm[i + 1], -1);
        tri_nc(m, col[i][0], col[i + 1][0], col[i + 1][1], bn0, bn1, bn1, back, back, back);
        tri_nc(m, col[i][0], col[i + 1][1], col[i][1], bn0, bn1, bn0, back, back, back);
    }
    // golden rim on top, the boss and a stripe
    vec3 center = v3_add(c, v3_scale(out, bulge + 0.002f));
    knob(m, center, 0.012f, boss);
    vec3 s0 = vadd3(center, 0, half_h * 0.85f, 0), s1 = vadd3(center, 0, -half_h * 0.85f, 0);
    vec3 sw = v3_scale(across, 0.004f);
    quad_n(m, v3_sub(s0, sw), v3_add(s0, sw), v3_add(s1, sw), v3_sub(s1, sw), out, boss);
}

/** Round shield on the left arm */
static void round_shield(mesh *m, vec3 hand, float r, color_t face, color_t rim, color_t boss)
{
    float yaw = 0.3f;
    vec3 out = v3(sinf(yaw), 0, -cosf(yaw));
    vec3 across = v3(cosf(yaw), 0, sinf(yaw));
    vec3 up = v3(0, 1, 0);
    vec3 c = vadd3(hand, 0.008f, 0, -0.02f);
    vec3 dome = v3_add(c, v3_scale(out, 0.012f));
    const int segs = 6;
    for (int j = 0; j < segs; j++) {
        float a0 = 2 * PI_F * j / segs, a1 = 2 * PI_F * (j + 1) / segs;
        vec3 p0 = v3_add(c, v3_add(v3_scale(across, r * cosf(a0)), v3_scale(up, r * sinf(a0))));
        vec3 p1 = v3_add(c, v3_add(v3_scale(across, r * cosf(a1)), v3_scale(up, r * sinf(a1))));
        vec3 n0 = v3_normalize(v3_add(out, v3_sub(p0, c))), n1 = v3_normalize(v3_add(out, v3_sub(p1, c)));
        tri_nc(m, p0, p1, dome, n0, n1, out, rim, rim, face);
        tri_n(m, p0, p1, c, v3_scale(out, -1), 0x5a4028);
    }
    knob(m, dome, 0.01f, boss);
}

static void bucket(mesh *m, vec3 hand, color_t color, color_t water)
{
    vec3 b = vadd3(hand, 0, -0.05f, 0.004f);
    ering r[3] = {
        { b.y, 0.017f, 0.017f, 0, color_scale(color, 0.85f) },
        { b.y + 0.04f, 0.022f, 0.022f, 0, color },
        { b.y + 0.036f, 0, 0, 0, water }
    };
    elathe(m, b.x, b.z, r, 3, 6, 1, 0);
    limb(m, vadd3(b, 0, 0.04f, -0.02f), hand, 0.002f, 0.002f, 3, IRON, IRON);
    limb(m, vadd3(b, 0, 0.04f, 0.02f), hand, 0.002f, 0.002f, 3, IRON, IRON);
}

/** Bag hanging from a hand */
static void hand_bag(mesh *m, vec3 hand, color_t color)
{
    vec3 c = vadd3(hand, 0, -0.03f, 0.006f);
    ering r[4] = {
        { c.y - 0.02f, 0.018f, 0.01f, 0, color_scale(color, 0.8f) },
        { c.y - 0.008f, 0.024f, 0.014f, 0, color },
        { c.y + 0.014f, 0.02f, 0.012f, 0, color },
        { c.y + 0.02f, 0.006f, 0.004f, 0, color_scale(color, 1.1f) }
    };
    elathe(m, c.x, c.z, r, 4, 6, 1, 1);
    limb(m, vadd3(c, -0.008f, 0.02f, 0), hand, 0.002f, 0.002f, 3, color_scale(color, 0.7f), color_scale(color, 0.7f));
}

/** Satchel at the left hip, its strap over the right shoulder */
static void satchel(mesh *m, const body_pose *p, color_t color)
{
    vec3 c = v3(0.0f, p->hip_y + 0.004f, -0.05f);
    ybox(m, c, 0.022f, 0.018f, 0.008f, 0, color, color_scale(color, 1.1f));
    limb(m, v3(-0.03f, p->shoulder_y - 0.004f, 0.03f), vadd3(c, -0.012f, 0.012f, 0.004f), 0.004f, 0.004f, 3,
        color_scale(color, 0.8f), color_scale(color, 0.8f));
    limb(m, v3(0.032f, p->shoulder_y - 0.004f, 0.03f), vadd3(c, 0.012f, 0.012f, 0.004f), 0.004f, 0.004f, 3,
        color_scale(color, 0.8f), color_scale(color, 0.8f));
}

/** Bundle carried on the back */
static void back_bundle(mesh *m, const body_pose *p, color_t color)
{
    ell(m, v3(-0.05f, p->chest_y + 0.006f, 0), 0.028f, 0.036f, 0.036f, 6, 3, color, color_scale(color, 0.75f));
    ell(m, v3(-0.042f, p->shoulder_y + 0.022f, 0), 0.014f, 0.012f, 0.03f, 5, 3, color_scale(color, 0.9f),
        color_scale(color, 0.7f));
}

/** Basket on the head */
static void head_basket(mesh *m, const body_pose *p, color_t basket, color_t load)
{
    float y = p->head.y + 0.03f;
    ering r[4] = {
        { y, 0.026f, 0.026f, 0, color_scale(basket, 0.85f) },
        { y + 0.03f, 0.04f, 0.04f, 0, basket },
        { y + 0.028f, 0.034f, 0.034f, 0, color_scale(load, 0.9f) },
        { y + 0.045f, 0, 0, 0, load }
    };
    elathe(m, p->head.x, p->head.z, r, 4, 7, 1, 0);
}

/** Basket carried in a hand */
static void hand_basket(mesh *m, vec3 hand, color_t basket, color_t load)
{
    vec3 b = vadd3(hand, 0.004f, -0.045f, 0.01f);
    ering r[4] = {
        { b.y, 0.018f, 0.018f, 0, color_scale(basket, 0.85f) },
        { b.y + 0.03f, 0.028f, 0.028f, 0, basket },
        { b.y + 0.028f, 0.022f, 0.022f, 0, load },
        { b.y + 0.04f, 0, 0, 0, color_scale(load, 1.1f) }
    };
    elathe(m, b.x, b.z, r, 4, 6, 1, 0);
    limb(m, vadd3(b, 0, 0.03f, -0.026f), hand, 0.0025f, 0.0025f, 3, basket, basket);
    limb(m, vadd3(b, 0, 0.03f, 0.026f), hand, 0.0025f, 0.0025f, 3, basket, basket);
}

static void scroll(mesh *m, vec3 hand)
{
    limb_c(m, vadd3(hand, 0.006f, 0, -0.02f), vadd3(hand, 0.006f, 0, 0.02f), 0.007f, 0.007f, 5, 0xe8dcb8, 0xe8dcb8, 3);
}

static void tablet(mesh *m, vec3 hand, color_t color)
{
    fbox(m, vadd3(hand, 0.012f, 0.006f, 0), v3(0.003f, 0, 0), v3(0, 0.02f, 0), v3(0, 0, 0.016f), color,
        color_scale(color, 1.1f));
}

/** Whip: handle and a lash curling forward */
static void whip(mesh *m, vec3 hand)
{
    vec3 a = hand, b = vadd3(hand, 0.03f, 0.04f, 0);
    limb(m, a, b, 0.004f, 0.003f, 3, WOOD_DARK, WOOD_DARK);
    vec3 c = vadd3(b, 0.07f, 0.02f, 0.01f), d = vadd3(c, 0.06f, -0.06f, 0.02f), e = vadd3(d, 0.02f, -0.07f, 0);
    limb(m, b, c, 0.0025f, 0.002f, 3, 0x3a2818, 0x3a2818);
    limb(m, c, d, 0.002f, 0.0016f, 3, 0x3a2818, 0x3a2818);
    limb(m, d, e, 0.0016f, 0.001f, 3, 0x3a2818, 0x3a2818);
}

static void torch(mesh *m, vec3 hand)
{
    vec3 top = vadd3(hand, 0.01f, 0.07f, 0);
    limb(m, vadd3(hand, -0.005f, -0.03f, 0), top, 0.005f, 0.006f, 4, WOOD_DARK, WOOD);
    ering f[3] = {
        { top.y, 0.012f, 0.012f, 0, 0xff8a1e },
        { top.y + 0.02f, 0.01f, 0.01f, 0, 0xffb030 },
        { top.y + 0.055f, 0, 0, 0.006f, 0xffe68a }
    };
    elathe(m, top.x, top.z, f, 3, 5, 1, 0);
}

static void axe(mesh *m, vec3 hand)
{
    vec3 top = vadd3(hand, 0.03f, 0.11f, 0);
    limb(m, vadd3(hand, -0.008f, -0.03f, 0), top, 0.004f, 0.004f, 4, WOOD, WOOD);
    vec3 a = vadd3(top, -0.01f, -0.004f, 0), b = vadd3(top, 0.038f, 0.016f, 0), c = vadd3(top, 0.038f, -0.032f, 0);
    vec3 d = vadd3(top, -0.01f, -0.024f, 0);
    fbox(m, v3_scale(v3_add(v3_add(a, b), v3_add(c, d)), 0.25f), v3(0.022f, 0, 0), v3(0, 0.02f, 0),
        v3(0, 0, 0.003f), IRON, 0x9a9aa2);
}

static void bow(mesh *m, vec3 hand)
{
    vec3 top = vadd3(hand, -0.01f, 0.09f, 0), bot = vadd3(hand, -0.01f, -0.09f, 0);
    limb(m, hand, top, 0.004f, 0.0025f, 3, WOOD_DARK, WOOD_DARK);
    limb(m, hand, bot, 0.004f, 0.0025f, 3, WOOD_DARK, WOOD_DARK);
    limb(m, top, bot, 0.0008f, 0.0008f, 3, 0xd8d0c0, 0xd8d0c0);
}

/** Surveyor's groma: a pole with a turning cross and plumb lines */
static void groma(mesh *m, vec3 hand)
{
    pole(m, hand, 0.16f, 0.13f, 0.0045f, WOOD);
    vec3 top = vadd3(hand, 0.01f, 0.13f, 0);
    limb(m, vadd3(top, -0.045f, 0, 0), vadd3(top, 0.045f, 0, 0), 0.003f, 0.003f, 3, WOOD_DARK, WOOD_DARK);
    limb(m, vadd3(top, 0, 0, -0.045f), vadd3(top, 0, 0, 0.045f), 0.003f, 0.003f, 3, WOOD_DARK, WOOD_DARK);
    for (int i = 0; i < 4; i++) {
        vec3 e = vadd3(top, i == 0 ? 0.044f : (i == 1 ? -0.044f : 0), 0, i == 2 ? 0.044f : (i == 3 ? -0.044f : 0));
        knob(m, vadd3(e, 0, -0.05f, 0), 0.005f, BRONZE);
    }
}

// ---------------------------------------------------------------------------------------------
// Animals

enum { EARS_NONE, EARS_POINTED, EARS_LONG, EARS_ROUND };
enum { TAIL_NONE, TAIL_HORSE, TAIL_BUSHY, TAIL_TUFT, TAIL_SHORT };

typedef struct {
    float length, height, girth, width;
    float leg_r;
    float neck_len, neck_up, neck_r;
    float head_len, head_r, head_down;
    color_t body, belly, legs, hooves, mane, head;
    int ears, tail, stripes, hump, wool, mane_type;
    int segs;
} animal_look;

typedef struct {
    float back_y;    // height of the back, where a rider sits
    vec3 head;
    vec3 chest;      // front of the body (harness)
    vec3 rump;
} animal_pose;

/** A four-legged animal standing at the origin, facing +x */
static void animal(mesh *m, const animal_look *a, int pose, animal_pose *out)
{
    float L = a->length, g = a->girth, w = a->width;
    float leg_len = a->height - 2 * g * 0.9f;
    float phase = pose * PI_F / 2;
    float sw = sinf(phase);
    float bob = (pose & 1) ? leg_len * 0.02f : 0;
    float cy = a->height - g - bob;
    int segs = a->segs ? a->segs : 6;
    int lsegs = segs <= 5 ? 3 : 4;
    if (figure_detail) {
        segs = segs < 11 ? 11 : segs;
        lsegs = 6;
    }
    // body
    // body profile: position along the body, radius and drop of the centre
    static const float PX[5] = { -0.53f, -0.36f, -0.02f, 0.3f, 0.54f };
    static const float PR[5] = { 0, 0.95f, 0.9f, 1.0f, 0 };
    static const float PY[5] = { 0.1f, 0.02f, -0.06f, 0.02f, 0.15f };
    if (a->stripes) {
        // crisp stripes: each edge is a pair of rings at the same place
        xring r[MAX_RINGS];
        int n = 0;
        const int stripes = 7;
        const float x0 = -0.44f, x1 = 0.4f, period = (x1 - x0) / stripes;
        r[n++] = (xring) { PX[0] * L, 0, 0, PY[0] * g, a->body };
        for (int i = 0; i < stripes; i++) {
            float e[2] = { x0 + period * (i + 0.3f), x0 + period * (i + 0.72f) };
            for (int k = 0; k < 2; k++) {
                float t = e[k];
                int seg = 0;
                while (seg < 3 && t > PX[seg + 1]) {
                    seg++;
                }
                float f = (t - PX[seg]) / (PX[seg + 1] - PX[seg]);
                float rr = PR[seg] + (PR[seg + 1] - PR[seg]) * f, oy = PY[seg] + (PY[seg + 1] - PY[seg]) * f;
                r[n++] = (xring) { t * L, rr * g, rr * w, oy * g, k ? a->belly : a->body };
                r[n++] = (xring) { t * L, rr * g, rr * w, oy * g, k ? a->body : a->belly };
            }
        }
        r[n++] = (xring) { PX[4] * L, 0, 0, PY[4] * g, a->body };
        xlathe(m, cy, 0, r, n, segs, 0);
    } else {
        xring r[5];
        for (int i = 0; i < 5; i++) {
            r[i] = (xring) { PX[i] * L, PR[i] * g, PR[i] * w * (i == 2 ? 1.02f : 1.0f), PY[i] * g, a->body };
        }
        xlathe(m, cy, 0, r, 5, segs, a->belly);
    }
    if (a->hump) {
        ell(m, v3(-0.02f * L, cy + g * 0.95f, 0), L * 0.17f, g * 0.75f, w * 0.65f, segs, 3, a->body,
            color_scale(a->body, 0.85f));
    }
    if (a->wool) {
        ell(m, v3(-0.05f * L, cy + 0.08f * g, 0), L * 0.5f, g * 1.15f, w * 1.2f, figure_detail ? 12 : 7,
            figure_detail ? 6 : 4, color_scale(a->body, 1.06f), color_scale(a->body, 0.78f));
        if (figure_detail) {
            // curly tufts over the fleece: on the back and down both flanks
            for (int i = 0; i < 6; i++) {
                float x = (-0.05f - 0.38f + 0.152f * i) * L;
                float f = sqrtf(fmaxf(0.2f, 1 - powf((x / L + 0.05f) / 0.5f, 2))); // narrower towards the ends
                for (int k = -2; k <= 2; k++) {
                    float a0 = k * 0.58f + ((i & 1) ? 0.29f : 0);
                    vec3 c = v3(x, cy + 0.08f * g + g * 1.02f * f * cosf(a0), w * 1.06f * f * sinf(a0));
                    float r = g * 0.4f * (0.75f + 0.25f * f);
                    ell(m, c, r * 1.15f, r * 0.85f, r, 6, 3, color_scale(a->body, (k + i) & 1 ? 1.04f : 0.98f),
                        color_scale(a->body, 0.8f));
                }
            }
        }
    }
    // neck and head
    vec3 neck0 = v3(0.36f * L, cy + 0.35f * g, 0);
    vec3 dir = v3_normalize(v3(cosf(a->neck_up), sinf(a->neck_up), 0));
    vec3 neck1 = v3_add(neck0, v3_scale(dir, a->neck_len));
    limb(m, neck0, neck1, a->neck_r, a->neck_r * 0.75f, segs - 1, a->body, a->head);
    vec3 hdir = v3_normalize(v3(1, -a->head_down, 0));
    vec3 head0 = v3_sub(neck1, v3_scale(hdir, a->head_r * 0.5f));
    vec3 head1 = v3_add(head0, v3_scale(hdir, a->head_len));
    limb_c(m, head0, head1, a->head_r, a->head_r * 0.62f, segs - 1, a->head, color_scale(a->head, 0.85f), 2);
    if (figure_detail) {
        // eyes and nostrils
        for (int s = -1; s <= 1; s += 2) {
            vec3 eye = v3_add(head0, v3_add(v3_scale(hdir, a->head_len * 0.3f), v3(0, a->head_r * 0.45f, s * a->head_r * 0.78f)));
            ell(m, eye, a->head_r * 0.22f, a->head_r * 0.2f, a->head_r * 0.16f, 6, 3, 0x1e1812, 0x2a2018);
            vec3 nose = v3_add(head1, v3(0, 0, s * a->head_r * 0.25f));
            knob(m, nose, a->head_r * 0.12f, color_scale(a->head, 0.45f));
        }
    }
    if (a->mane_type == 1) {
        // a ridge of mane along the neck
        vec3 up = v3(-dir.y, dir.x, 0);
        vec3 m0 = v3_add(neck0, v3_scale(up, a->neck_r * 0.9f)), m1 = v3_add(neck1, v3_scale(up, a->neck_r * 0.8f));
        vec3 t0 = v3_add(m0, v3_scale(up, a->neck_r * 0.5f)), t1 = v3_add(m1, v3_scale(up, a->neck_r * 0.6f));
        vec3 side = v3(0, 0, a->neck_r * 0.25f);
        quad_n(m, v3_add(m0, side), v3_add(m1, side), t1, t0, v3(0, 0.3f, 1), a->mane);
        quad_n(m, v3_sub(m0, side), v3_sub(m1, side), t1, t0, v3(0, 0.3f, -1), a->mane);
    } else if (a->mane_type == 2) {
        // lion's mane
        ell(m, v3_add(neck1, v3(-0.01f, -0.005f, 0)), a->head_r * 1.6f, a->head_r * 1.9f, a->head_r * 1.9f, segs, 3,
            a->mane, color_scale(a->mane, 0.75f));
    }
    // ears
    if (a->ears) {
        float el = a->ears == EARS_LONG ? a->head_r * 2.4f : a->head_r * 1.1f;
        for (int s = -1; s <= 1; s += 2) {
            vec3 base = v3_add(head0, v3(a->head_r * 0.2f, a->head_r * 0.7f, s * a->head_r * 0.55f));
            vec3 tip = v3_add(base, v3(-el * 0.3f, el, s * el * 0.35f));
            vec3 wv = v3(a->head_r * 0.35f, 0, 0);
            if (a->ears == EARS_ROUND) {
                tip = v3_add(base, v3(0, el * 0.7f, s * el * 0.3f));
            }
            sheet_tri(m, v3_sub(base, wv), v3_add(base, wv), tip, a->head, color_scale(a->head, 0.6f));
        }
    }
    // legs: diagonal pairs move together
    for (int i = 0; i < 4; i++) {
        int front = i < 2;
        float side = (i & 1) ? 1.0f : -1.0f;
        int pair = front ^ (i & 1);
        float s = pair ? sw : -sw;
        float ang = 0.32f * s;
        float bend = 0;
        if (pose == 2 && !pair) {
            bend = 0.6f; // lifted, passing under the body (pose 0 also means standing still)
        } else if (s < -0.5f) {
            bend = 0.2f;
        }
        float hx = front ? 0.3f * L : -0.33f * L;
        vec3 hip = v3(hx, cy - 0.25f * g, side * 0.55f * w);
        float l1 = leg_len * 0.55f + 0.25f * g, l2 = leg_len * 0.5f + 0.02f;
        float kb = front ? -bend : bend; // front knees bend backwards, hind hocks forwards
        vec3 knee = v3_add(hip, v3(sinf(ang) * l1, -cosf(ang) * l1, 0));
        float a2 = ang + kb;
        vec3 foot = v3_add(knee, v3(sinf(a2) * l2, -cosf(a2) * l2, 0));
        if (foot.y < 0.005f) {
            foot.y = 0.005f;
        }
        limb(m, hip, knee, a->leg_r * 1.5f, a->leg_r, lsegs, a->body, a->legs);
        limb(m, knee, foot, a->leg_r, a->leg_r * 0.85f, lsegs, a->legs, a->hooves);
    }
    // tail
    vec3 rump = v3(-0.5f * L, cy + 0.3f * g, 0);
    if (a->tail == TAIL_HORSE) {
        vec3 t1 = v3_add(rump, v3(-0.05f * L, -0.25f * g, 0)), t2 = v3_add(rump, v3(-0.09f * L, -1.1f * g, 0.01f * sw));
        limb(m, rump, t1, a->leg_r * 0.9f, a->leg_r * 1.1f, lsegs, a->mane, a->mane);
        limb_c(m, t1, t2, a->leg_r * 1.1f, a->leg_r * 0.6f, lsegs, a->mane, color_scale(a->mane, 0.8f), 2);
    } else if (a->tail == TAIL_BUSHY) {
        vec3 t1 = v3_add(rump, v3(-0.25f * L, -0.6f * g, 0.02f * sw));
        limb_c(m, rump, t1, a->leg_r * 1.2f, a->leg_r * 1.6f, 4, a->body, color_scale(a->body, 0.85f), 2);
    } else if (a->tail == TAIL_TUFT) {
        vec3 t1 = v3_add(rump, v3(-0.12f * L, -0.3f * g, 0)), t2 = v3_add(t1, v3(-0.12f * L, -0.4f * g, 0.02f * sw));
        limb(m, rump, t1, a->leg_r * 0.5f, a->leg_r * 0.4f, 3, a->body, a->body);
        limb(m, t1, t2, a->leg_r * 0.4f, a->leg_r * 0.35f, 3, a->body, a->body);
        knob(m, t2, a->leg_r * 0.9f, a->mane);
    } else if (a->tail == TAIL_SHORT) {
        limb_c(m, rump, v3_add(rump, v3(-0.08f * L, -0.25f * g, 0)), a->leg_r * 0.7f, a->leg_r * 0.4f, 3, a->body,
            a->body, 2);
    }
    if (out) {
        out->back_y = cy + g * 0.95f;
        out->head = head1;
        out->chest = v3(0.5f * L, cy, 0);
        out->rump = rump;
    }
}

static void horse_look(animal_look *a, color_t coat, color_t mane)
{
    memset(a, 0, sizeof(*a));
    a->length = 0.36f;
    a->height = 0.25f;
    a->girth = 0.055f;
    a->width = 0.048f;
    a->leg_r = 0.0115f;
    a->neck_len = 0.11f;
    a->neck_up = 1.05f;
    a->neck_r = 0.03f;
    a->head_len = 0.085f;
    a->head_r = 0.02f;
    a->head_down = 1.4f;
    a->body = coat;
    a->belly = color_scale(coat, 0.92f);
    a->legs = color_scale(coat, 0.85f);
    a->hooves = 0x2a2420;
    a->mane = mane;
    a->head = coat;
    a->ears = EARS_POINTED;
    a->tail = TAIL_HORSE;
    a->mane_type = 1;
}

static void donkey_look(animal_look *a)
{
    horse_look(a, 0x8a7e72, 0x4a423a);
    a->length = 0.28f;
    a->height = 0.19f;
    a->girth = 0.045f;
    a->width = 0.04f;
    a->neck_len = 0.07f;
    a->neck_up = 0.75f;
    a->head_len = 0.075f;
    a->head_r = 0.018f;
    a->head_down = 1.0f;
    a->belly = 0xb8b0a4;
    a->ears = EARS_LONG;
    a->legs = 0x8a7e72;
}

static void camel_look(animal_look *a)
{
    horse_look(a, 0xc49a62, 0xa07a48);
    a->length = 0.38f;
    a->height = 0.31f;
    a->girth = 0.062f;
    a->width = 0.052f;
    a->leg_r = 0.0115f;
    a->neck_len = 0.14f;
    a->neck_up = 0.55f;
    a->neck_r = 0.022f;
    a->head_len = 0.07f;
    a->head_r = 0.017f;
    a->head_down = 0.25f;
    a->hump = 1;
    a->mane_type = 0;
    a->tail = TAIL_TUFT;
    a->ears = EARS_ROUND;
    a->hooves = 0x8a6a48;
}

/** Saddle cloth and packs */
static void saddle_cloth(mesh *m, const animal_look *a, const animal_pose *p, color_t cloth)
{
    float w = a->width * 1.08f, y = p->back_y;
    ering r[2] = {
        { y - a->girth * 0.7f, fmaxf(0.07f, a->length * 0.22f), w, 0, cloth },
        { y + 0.004f, fmaxf(0.06f, a->length * 0.18f), w * 0.7f, 0, color_scale(cloth, 1.1f) }
    };
    elathe(m, -0.01f, 0, r, 2, 6, 0, 0);
}

static void packs(mesh *m, const animal_look *a, const animal_pose *p, color_t c1, color_t c2)
{
    float y = p->back_y;
    for (int s = -1; s <= 1; s += 2) {
        ell(m, v3(-0.02f, y - a->girth * 0.45f, s * (a->width + 0.022f)), 0.045f, 0.035f, 0.022f, 6, 3, c1,
            color_scale(c1, 0.75f));
    }
    ybox(m, v3(-0.02f, y + 0.02f, 0), 0.04f, 0.02f, 0.03f, 0.1f, c2, color_scale(c2, 1.1f));
    limb(m, v3(-0.02f, y + 0.042f, -0.034f), v3(-0.02f, y + 0.042f, 0.034f), 0.004f, 0.004f, 3, 0x6a5038, 0x6a5038);
}

// ---------------------------------------------------------------------------------------------
// Carts, chariots and boats

/** Wheel with its axle along z, centred at c; outside: the face drawn (+1 = +z, -1 = -z, 0 = both) */
static void wheel(mesh *m, vec3 c, float r, float thick, int segs, color_t color, int outside)
{
    vec3 hub0 = vadd3(c, 0, 0, -thick), hub1 = vadd3(c, 0, 0, thick);
    vec3 p0[12], p1[12], nn[12];
    if (segs > 12) {
        segs = 12;
    }
    for (int j = 0; j < segs; j++) {
        float a = 2 * PI_F * j / segs;
        nn[j] = v3(cosf(a), sinf(a), 0);
        p0[j] = v3(c.x + r * cosf(a), c.y + r * sinf(a), c.z - thick);
        p1[j] = v3(c.x + r * cosf(a), c.y + r * sinf(a), c.z + thick);
    }
    color_t face = color_scale(color, 0.85f), hubc = color_scale(color, 1.35f);
    for (int j = 0; j < segs; j++) {
        int k = (j + 1) % segs;
        tri_nc(m, p0[j], p0[k], p1[k], nn[j], nn[k], nn[k], color, color, color);
        tri_nc(m, p0[j], p1[k], p1[j], nn[j], nn[k], nn[j], color, color, color);
        if (outside >= 0) {
            tri_nc(m, hub1, p1[j], p1[k], v3(0, 0, 1), v3(0, 0, 1), v3(0, 0, 1), hubc, face, face);
        }
        if (outside <= 0) {
            tri_nc(m, hub0, p0[j], p0[k], v3(0, 0, -1), v3(0, 0, -1), v3(0, 0, -1), hubc, face, face);
        }
    }
}

/** The load of a cart for a resource, in the box x0..x1, z -hw..hw, from y up */
static void cart_load(mesh *m, int resource, float x0, float x1, float hw, float y)
{
    color_t c = resource_color(resource);
    float cx = (x0 + x1) / 2, lx = (x1 - x0) / 2;
    switch (resource) {
        case RESOURCE_WINE:
        case RESOURCE_OIL:
            for (int i = 0; i < 2; i++) {
                float ax = cx + (i ? lx * 0.45f : -lx * 0.45f);
                ering r[5] = {
                    { y, 0, 0, 0, CLAY },
                    { y + 0.018f, 0.025f, 0.025f, 0, CLAY },
                    { y + 0.04f, 0.023f, 0.023f, 0, color_scale(CLAY, 1.1f) },
                    { y + 0.052f, 0.009f, 0.009f, 0, CLAY },
                    { y + 0.066f, 0.009f, 0.009f, 0, resource == RESOURCE_WINE ? 0x5a1a2a : 0xc8a040 }
                };
                elathe(m, ax, 0, r, 5, 5, 0, 1);
            }
            break;
        case RESOURCE_TIMBER:
            for (int i = 0; i < 3; i++) {
                float z = (i - 1) * hw * 0.62f, yy = y + 0.012f + (i == 1 ? 0.018f : 0);
                limb_c(m, v3(x0 - 0.01f, yy, z), v3(x1 + 0.02f, yy, z), 0.012f, 0.011f, 5, c, color_scale(c, 1.1f), 3);
            }
            break;
        case RESOURCE_MARBLE:
            ybox(m, v3(cx, y + 0.02f, 0), lx * 0.8f, 0.02f, hw * 0.75f, 0.05f, c, color_scale(c, 1.05f));
            ybox(m, v3(cx - 0.005f, y + 0.052f, 0.004f), lx * 0.5f, 0.012f, hw * 0.55f, -0.1f, c, color_scale(c, 1.05f));
            break;
        case RESOURCE_IRON:
        case RESOURCE_WEAPONS:
        case RESOURCE_FURNITURE:
        case RESOURCE_POTTERY:
            ybox(m, v3(cx - lx * 0.4f, y + 0.02f, 0), lx * 0.5f, 0.02f, hw * 0.8f, 0, color_scale(c, 0.9f), c);
            ybox(m, v3(cx + lx * 0.45f, y + 0.017f, 0), lx * 0.45f, 0.017f, hw * 0.75f, 0.15f, c, color_scale(c, 1.1f));
            if (resource == RESOURCE_POTTERY) {
                ering r[3] = {
                    { y + 0.034f, 0.012f, 0.012f, 0, c },
                    { y + 0.05f, 0.016f, 0.016f, 0, c },
                    { y + 0.064f, 0.008f, 0.008f, 0, color_scale(c, 1.1f) }
                };
                elathe(m, cx + lx * 0.45f, 0, r, 3, 5, 0, 1);
            }
            break;
        default:
            // a heap of produce
            ell(m, v3(cx, y + 0.004f, 0), lx * 0.95f, 0.04f, hw * 0.95f, 7, 3, color_scale(c, 1.1f), color_scale(c, 0.8f));
            break;
    }
}

/** Open box (cart bed): outer walls from y0, floor at y_floor, rim at y1, walls t thick */
static void open_box(mesh *m, float x0, float x1, float hw, float y0, float y_floor, float y1, float t, color_t wood)
{
    vec3 c = v3((x0 + x1) / 2, (y0 + y1) / 2, 0);
    float xi0 = x0 + t, xi1 = x1 - t, hi = hw - t;
    vec3 o[4] = { v3(x0, 0, -hw), v3(x1, 0, -hw), v3(x1, 0, hw), v3(x0, 0, hw) };
    vec3 in[4] = { v3(xi0, 0, -hi), v3(xi1, 0, -hi), v3(xi1, 0, hi), v3(xi0, 0, hi) };
    color_t rim = color_scale(wood, 1.15f), inside = color_scale(wood, 0.85f);
    for (int i = 0; i < 4; i++) {
        int k = (i + 1) & 3;
        color_t side = (i & 1) ? color_scale(wood, 0.9f) : wood;
        mesh_quad_out(m, v3(o[i].x, y0, o[i].z), v3(o[k].x, y0, o[k].z), v3(o[k].x, y1, o[k].z), v3(o[i].x, y1, o[i].z), c,
            side);
        vec3 a = v3(in[i].x, y_floor, in[i].z), b = v3(in[k].x, y_floor, in[k].z);
        vec3 bb = v3(in[k].x, y1, in[k].z), aa = v3(in[i].x, y1, in[i].z);
        vec3 mid = v3_scale(v3_add(a, bb), 0.5f);
        quad_n(m, a, b, bb, aa, v3_sub(v3(c.x, mid.y, 0), mid), inside);
        quad_n(m, v3(o[i].x, y1, o[i].z), v3(o[k].x, y1, o[k].z), bb, aa, v3(0, 1, 0), rim);
    }
    mesh_flat(m, xi0, -hi, xi1, hi, y_floor, color_scale(wood, 0.75f));
}

/** Hand cart in front of the person pushing it */
static void hand_cart(mesh *m, int resource, const body_pose *p)
{
    const float x0 = 0.13f, x1 = 0.33f, hw = 0.06f, floor_y = 0.085f, side_h = 0.035f;
    color_t wood = 0x8a6440, dark = WOOD_DARK;
    // bed: floor, boards outside and inside, rims
    open_box(m, x0, x1, hw, floor_y - 0.012f, floor_y, floor_y + side_h, 0.007f, wood);
    // wheels and axle
    float wx = (x0 + x1) / 2 + 0.02f, r = 0.055f;
    wheel(m, v3(wx, r, -hw - 0.012f), r, 0.006f, 7, dark, -1);
    wheel(m, v3(wx, r, hw + 0.012f), r, 0.006f, 7, dark, 1);
    // handles back to the pusher's hands
    for (int s = -1; s <= 1; s += 2) {
        vec3 hand = s < 0 ? p->hand_l : p->hand_r;
        limb(m, v3(x0 + 0.03f, floor_y + 0.005f, s * (hw - 0.004f)), vadd3(hand, -0.012f, 0, 0), 0.0045f, 0.004f, 3,
            dark, dark);
    }
    // a leg to stand on
    limb(m, v3(x0 + 0.02f, floor_y - 0.01f, 0), v3(x0 + 0.01f, 0.0f, 0), 0.004f, 0.004f, 3, dark, dark);
    if (resource) {
        cart_load(m, resource, x0 + 0.012f, x1 - 0.012f, hw - 0.012f, floor_y);
    }
}

/** Two-wheeled chariot behind the horse, its car at x, facing +x */
static void chariot(mesh *m, float x, color_t body, color_t trim)
{
    const float floor_y = 0.075f, front_h = 0.11f;
    // car: a curved front and low sides
    ering r[2] = {
        { floor_y, 0.05f, 0.055f, 0, body },
        { floor_y + front_h, 0.05f, 0.055f, 0, trim }
    };
    elathe(m, x, 0, r, 2, 7, 0, 0);
    // floor, seen from above
    ering f[2] = {
        { floor_y + 0.004f, 0.048f, 0.053f, 0, color_scale(body, 0.6f) },
        { floor_y + 0.004f, 0, 0, 0, color_scale(body, 0.6f) }
    };
    elathe(m, x, 0, f, 2, 7, 0, 0);
    // wheels
    wheel(m, v3(x - 0.01f, 0.07f, -0.07f), 0.07f, 0.006f, 7, WOOD_DARK, -1);
    wheel(m, v3(x - 0.01f, 0.07f, 0.07f), 0.07f, 0.006f, 7, WOOD_DARK, 1);
    // pole to the horse's harness
    limb(m, v3(x + 0.05f, floor_y + 0.01f, 0), v3(x + 0.36f, 0.17f, 0), 0.005f, 0.004f, 3, WOOD, WOOD);
}

typedef struct {
    float length, beam, depth, sheer;
    color_t hull, stripe, inside;
} hull_look;

/** Hull lying along x with a raised bow (+x) and stern: outer skin, inside and gunwale */
static void hull(mesh *m, const hull_look *h)
{
    const int stations = 7;
    const int pts = 5;
    vec3 outer[7][5], inner[7][5];
    vec3 no[7][5];
    float L = h->length;
    for (int i = 0; i < stations; i++) {
        float t = (float) i / (stations - 1); // 0 = stern, 1 = bow
        float x = (t - 0.5f) * L;
        float e = fabsf(2 * t - 1);
        float width = h->beam * sqrtf(fmaxf(0, 1 - e * e * e)) + 0.003f;
        float sheer = h->sheer * e * e;
        float top = h->depth * 0.25f + sheer;
        float keel = -h->depth * 0.75f * (1 - e * e * 0.6f);
        // section: gunwale, bilge, keel, bilge, gunwale
        float zs[5] = { -width, -width * 0.8f, 0, width * 0.8f, width };
        float ys[5] = { top, keel * 0.6f, keel, keel * 0.6f, top };
        for (int k = 0; k < pts; k++) {
            outer[i][k] = v3(x, ys[k], zs[k]);
            float nz = k == 2 ? 0 : (k < 2 ? -1.0f : 1.0f);
            float ny = k == 0 || k == 4 ? 0.1f : -0.8f;
            if (k == 2) {
                ny = -1;
            }
            no[i][k] = v3_normalize(v3(0, ny, nz));
            inner[i][k] = v3(x, k == 2 ? keel * 0.3f + top * 0.2f : (k == 0 || k == 4 ? top - 0.004f : keel * 0.25f + top * 0.2f),
                zs[k] * 0.86f);
        }
    }
    for (int i = 0; i < stations - 1; i++) {
        for (int k = 0; k < pts - 1; k++) {
            color_t c = (k == 0 || k == 3) ? h->stripe : h->hull;
            if (k == 1 || k == 2) {
                c = color_scale(h->hull, 0.85f);
            }
            tri_nc(m, outer[i][k], outer[i + 1][k], outer[i + 1][k + 1], no[i][k], no[i + 1][k], no[i + 1][k + 1], c, c, c);
            tri_nc(m, outer[i][k], outer[i + 1][k + 1], outer[i][k + 1], no[i][k], no[i + 1][k + 1], no[i][k + 1], c, c, c);
        }
        // inside: a deck between the inner sides
        vec3 up = v3(0, 1, 0);
        for (int k = 0; k < pts - 1; k++) {
            vec3 n0 = v3_normalize(v3(0, 1, -no[i][k].z)), n1 = v3_normalize(v3(0, 1, -no[i][k + 1].z));
            color_t c = k == 1 || k == 2 ? h->inside : color_scale(h->inside, 0.8f);
            tri_nc(m, inner[i][k], inner[i + 1][k], inner[i + 1][k + 1], n0, n0, n1, c, c, c);
            tri_nc(m, inner[i][k], inner[i + 1][k + 1], inner[i][k + 1], n0, n1, n1, c, c, c);
        }
        // gunwale: from the outer top edge to the inner top edge
        for (int k = 0; k < pts; k += 4) {
            tri_nc(m, outer[i][k], outer[i + 1][k], inner[i + 1][k], up, up, up, h->stripe, h->stripe, h->stripe);
            tri_nc(m, outer[i][k], inner[i + 1][k], inner[i][k], up, up, up, h->stripe, h->stripe, h->stripe);
        }
    }
}

/** Square sail on a yard, bellied forward, both sides */
static void sail(mesh *m, float x, float y0, float y1, float half_w, float belly, color_t cloth, color_t stripe)
{
    vec3 p[3][3];
    for (int i = 0; i < 3; i++) {
        float ty = (float) i / 2;
        for (int j = 0; j < 3; j++) {
            float tz = -1 + j;
            float b = belly * (1 - tz * tz * 0.7f) * sinf(ty * PI_F * 0.9f + 0.15f);
            p[i][j] = v3(x + b, y0 + (y1 - y0) * ty, tz * half_w * (1 - 0.06f * (1 - ty)));
        }
    }
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            color_t c = (j == 0) ? cloth : stripe;
            if (i == 1 && j == 1) {
                c = cloth;
            } else if (i == 1 && j == 0) {
                c = stripe;
            }
            sheet_quad(m, p[i][j], p[i][j + 1], p[i + 1][j + 1], p[i + 1][j], c, color_scale(c, 0.8f));
        }
    }
}

static void oar(mesh *m, vec3 lock, float side, float angle, float len)
{
    vec3 dir = v3_normalize(v3(sinf(angle), -0.45f, side * cosf(angle)));
    vec3 inner = v3_sub(lock, v3_scale(dir, 0.04f));
    vec3 blade = v3_add(lock, v3_scale(dir, len));
    limb(m, inner, blade, 0.004f, 0.0035f, 3, WOOD, WOOD);
    vec3 b0 = v3_add(blade, v3_scale(dir, -0.04f));
    vec3 w = v3(0.012f, 0, 0);
    sheet_quad(m, v3_sub(b0, w), v3_add(b0, w), v3_add(blade, w), v3_sub(blade, w), WOOD, WOOD_DARK);
}

static void boat_fishing(mesh *m, int pose)
{
    hull_look h = { 0.58f, 0.1f, 0.08f, 0.05f, 0x7a5232, 0x3e6a9a, 0x8a6a48 };
    hull(m, &h);
    // mast, yard and a small sail
    limb(m, v3(0.04f, 0.0f, 0), v3(0.04f, 0.42f, 0), 0.007f, 0.005f, 4, WOOD_DARK, WOOD_DARK);
    limb(m, v3(0.04f, 0.4f, -0.12f), v3(0.04f, 0.4f, 0.12f), 0.004f, 0.004f, 3, WOOD_DARK, WOOD_DARK);
    sail(m, 0.045f, 0.18f, 0.4f, 0.11f, 0.03f, 0xe2d6b8, 0xc8b894);
    // oars and the fisherman
    float a = (pose & 1) ? 0.3f : -0.2f;
    oar(m, v3(-0.1f, 0.03f, -0.085f), -1, a, 0.2f);
    oar(m, v3(-0.1f, 0.03f, 0.085f), 1, a, 0.2f);
    body_look b;
    default_look(&b);
    b.tunic = 0x8a7a5a;
    b.lod = 1;
    b.seated = 1;
    b.straddle = 0.02f;
    b.arm_l = ARM_REINS;
    b.arm_r = ARM_REINS;
    b.head = HEAD_HAT;
    b.head_color = 0xc8a860;
    int start = m->count;
    humanoid(m, &b, 0, 0);
    shift_from(m, start, -0.16f, -0.12f, 0);
    // a heap of net and the catch
    ell(m, v3(0.16f, 0.0f, 0), 0.04f, 0.022f, 0.035f, 5, 3, 0x8a8468, 0x5a5644);
    ell(m, v3(0.21f, 0.0f, 0.01f), 0.02f, 0.012f, 0.012f, 5, 2, 0xb8c0c8, 0x7a8088);
}

static void boat_trade(mesh *m, int pose)
{
    hull_look h = { 1.0f, 0.17f, 0.12f, 0.1f, 0x6a4a2c, 0xa83a2a, 0x8a6a48 };
    hull(m, &h);
    // swan-neck stern post curling over the stern
    vec3 s0 = v3(-0.5f, 0.12f, 0), s1 = v3(-0.56f, 0.2f, 0), s2 = v3(-0.52f, 0.27f, 0), s3 = v3(-0.46f, 0.26f, 0);
    limb(m, s0, s1, 0.014f, 0.011f, 4, 0x6a4a2c, 0x6a4a2c);
    limb(m, s1, s2, 0.011f, 0.009f, 4, 0x6a4a2c, GOLD);
    limb_c(m, s2, s3, 0.009f, 0.006f, 4, GOLD, GOLD, 2);
    // a cabin at the stern
    mesh_box(m, -0.42f, 0.02f, -0.07f, -0.28f, 0.1f, 0.07f, 0x8a6440, 0x7a5434);
    mesh_gable_roof(m, -0.43f, -0.08f, -0.27f, 0.08f, 0.1f, 0.04f, 0, TERRACOTTA, 0x8a6440);
    // mast, yard, sail and rigging
    limb(m, v3(0.02f, 0.0f, 0), v3(0.02f, 0.78f, 0), 0.012f, 0.008f, 5, WOOD_DARK, WOOD_DARK);
    limb(m, v3(0.025f, 0.72f, -0.26f), v3(0.025f, 0.72f, 0.26f), 0.006f, 0.006f, 4, WOOD_DARK, WOOD_DARK);
    float belly = (pose & 1) ? 0.07f : 0.06f;
    sail(m, 0.03f, 0.3f, 0.72f, 0.25f, belly, 0xece2c8, 0xb04a34);
    limb(m, v3(0.02f, 0.78f, 0), v3(0.46f, 0.16f, 0), 0.0018f, 0.0018f, 3, 0x4a3a2a, 0x4a3a2a);
    limb(m, v3(0.02f, 0.78f, 0), v3(-0.4f, 0.14f, 0), 0.0018f, 0.0018f, 3, 0x4a3a2a, 0x4a3a2a);
    limb(m, v3(0.025f, 0.72f, -0.26f), v3(-0.2f, 0.12f, -0.14f), 0.0015f, 0.0015f, 3, 0x4a3a2a, 0x4a3a2a);
    limb(m, v3(0.025f, 0.72f, 0.26f), v3(-0.2f, 0.12f, 0.14f), 0.0015f, 0.0015f, 3, 0x4a3a2a, 0x4a3a2a);
    // steering oars at the stern
    for (int s = -1; s <= 1; s += 2) {
        vec3 top = v3(-0.36f, 0.16f, s * 0.15f), blade = v3(-0.5f, -0.08f, s * 0.19f);
        limb(m, top, blade, 0.006f, 0.005f, 4, WOOD, WOOD);
        vec3 w = v3(0.014f, 0.0f, 0);
        sheet_quad(m, vadd3(blade, -0.0f, 0.05f, 0), v3_add(vadd3(blade, 0, 0.05f, 0), w), v3_add(blade, w), blade,
            WOOD, WOOD_DARK);
    }
    // oars
    float a = (pose & 1) ? 0.35f : -0.25f;
    for (int i = 0; i < 3; i++) {
        float x = 0.25f - i * 0.16f;
        oar(m, v3(x, 0.07f, -0.17f), -1, a, 0.24f);
        oar(m, v3(x, 0.07f, 0.17f), 1, a, 0.24f);
    }
    // cargo: amphorae and bales
    for (int i = 0; i < 3; i++) {
        float x = 0.14f + i * 0.08f;
        ering r[4] = {
            { 0.01f, 0.006f, 0.006f, 0, CLAY },
            { 0.035f, 0.026f, 0.026f, 0, CLAY },
            { 0.07f, 0.02f, 0.02f, 0, color_scale(CLAY, 1.1f) },
            { 0.09f, 0.007f, 0.007f, 0, CLAY }
        };
        elathe(m, x, (i & 1) ? 0.04f : -0.04f, r, 4, 5, 0, 1);
    }
    ybox(m, v3(-0.15f, 0.04f, 0.02f), 0.05f, 0.03f, 0.06f, 0.1f, CANVAS, 0xe0d4b0);
}

// ---------------------------------------------------------------------------------------------
// Figures

static color_t enemy_tunic(int type)
{
    switch (type) {
        case FIGURE_ENEMY43_SPEAR: return 0x5a6a3a;
        case FIGURE_ENEMY44_SWORD: return 0x3a5a7a;
        case FIGURE_ENEMY45_SWORD: return 0x6a4a2a;
        case FIGURE_ENEMY49_FAST_SWORD: return 0x7a3a5a;
        case FIGURE_ENEMY50_SWORD: return 0x4a6a6a;
        case FIGURE_ENEMY51_SPEAR: return 0x8a7a3a;
        case FIGURE_ENEMY52_MOUNTED_ARCHER: return 0x6a3a6a;
        case FIGURE_ENEMY53_AXE: return 0x5a3a2a;
        case FIGURE_ENEMY54_GLADIATOR: return 0x8a5a3a;
        default: return 0x6a5a4a;
    }
}

unsigned int model_figure_key(const figure *f, int pose)
{
    unsigned int key = (unsigned int) f->type;
    key = key * 64 + (unsigned int) (f->resource_id & 31);
    key = key * 4 + (unsigned int) (pose & 3);
    key = key * 4 + (unsigned int) (f->loads_sold_or_carrying ? 1 : 0);
    return key + 1;
}

static void soldier_look(body_look *b, color_t tunic)
{
    default_look(b);
    b->tunic = tunic;
    b->skirt = tunic;
    b->dress = DRESS_KILT;
    b->belt = 0x5a3a22;
    b->feet = 0x4a3018;
    b->head_color = 0xb8b8c0;
}

static void legionary(mesh *m, int pose, color_t tunic, color_t shield, color_t crest)
{
    body_look b;
    soldier_look(&b, tunic);
    b.armor = 0xa8acb4;
    b.bands = 1;
    b.head = HEAD_GALEA;
    b.crest = crest;
    b.arm_l = ARM_SHIELD;
    b.arm_r = ARM_STRIKE;
    b.belt = 0;
    b.sleeves = 1;
    body_pose p;
    humanoid(m, &b, pose, &p);
    gladius(m, p.hand_r, v3(1, 0.5f, 0));
    scutum(m, p.hand_l, shield, GOLD);
}

static void rider(mesh *m, body_look *b, const animal_look *a, const animal_pose *ap, body_pose *p)
{
    b->seated = 1;
    b->straddle = a->width * 1.1f;
    b->lod = 1;
    int start = m->count;
    humanoid(m, b, 0, p);
    float dy = ap->back_y - 0.176f;
    shift_from(m, start, -0.02f, dy, 0);
    *p = shift_pose(*p, -0.02f, dy, 0);
}

static void mounted(mesh *m, int type, int pose)
{
    animal_look h;
    animal_pose ap;
    color_t tunic = type == FIGURE_ENEMY52_MOUNTED_ARCHER ? enemy_tunic(type) :
        (type == FIGURE_ENEMY_CAESAR_MOUNTED ? 0x7a2a3a : 0xa83232);
    horse_look(&h, type == FIGURE_ENEMY52_MOUNTED_ARCHER ? 0xc8b08a : (type == FIGURE_FORT_MOUNTED ? 0x6a4228 : 0x3a2a22),
        0x2a1e16);
    h.segs = 5;
    animal(m, &h, pose, &ap);
    saddle_cloth(m, &h, &ap, type == FIGURE_ENEMY52_MOUNTED_ARCHER ? 0xc8a040 : tunic);
    body_look b;
    soldier_look(&b, tunic);
    body_pose p;
    if (type == FIGURE_ENEMY52_MOUNTED_ARCHER) {
        b.dress = DRESS_TROUSERS;
        b.legs = 0x5a4a6a;
        b.head = HEAD_TURBAN;
        b.head_color = 0xe0d8c0;
        b.arm_l = ARM_STRIKE;
        b.arm_r = ARM_REINS;
        rider(m, &b, &h, &ap, &p);
        bow(m, p.hand_l);
    } else {
        b.armor = 0x8a8c92;
        b.head = HEAD_GALEA;
        b.crest = type == FIGURE_FORT_MOUNTED ? RED_CLOTH : 0x2a2a6a;
        b.arm_l = ARM_SHIELD;
        b.arm_r = ARM_HOLD;
        rider(m, &b, &h, &ap, &p);
        spear(m, p.hand_r, 0.34f, WOOD, IRON);
        round_shield(m, p.hand_l, 0.05f, type == FIGURE_FORT_MOUNTED ? 0xb03a2e : 0x3a3a8a, GOLD, GOLD);
    }
}

static void citizen_cart(mesh *m, const figure *f, int pose, body_look *b)
{
    b->arm_l = ARM_FORWARD;
    b->arm_r = ARM_FORWARD;
    b->lod = 1;
    body_pose p;
    humanoid(m, b, pose, &p);
    hand_cart(m, f->resource_id, &p);
}

int model_figure(mesh *out, const figure *f, int pose)
{
    body_look b;
    default_look(&b);
    body_pose p;
    unsigned int seed = (unsigned int) f->type * 7u + 3u;
    switch (f->type) {
        case FIGURE_NONE:
            return 0;
        case FIGURE_MAP_FLAG:
            limb(out, v3(0, 0, 0), v3(0, 0.6f, 0), 0.008f, 0.006f, 4, WOOD_DARK, WOOD_DARK);
            knob(out, v3(0, 0.605f, 0), 0.012f, GOLD);
            sheet_quad(out, v3(0.008f, 0.58f, 0), v3(0.1f, 0.575f, 0.012f), v3(0.1f, 0.47f, 0.012f), v3(0.008f, 0.46f, 0),
                RED_CLOTH, color_scale(RED_CLOTH, 0.8f));
            sheet_quad(out, v3(0.1f, 0.575f, 0.012f), v3(0.19f, 0.57f, -0.004f), v3(0.19f, 0.475f, -0.004f),
                v3(0.1f, 0.47f, 0.012f), color_scale(RED_CLOTH, 0.92f), color_scale(RED_CLOTH, 0.75f));
            return 1;
        case FIGURE_IMMIGRANT:
        case FIGURE_EMIGRANT:
            b.tunic = f->type == FIGURE_IMMIGRANT ? 0x8a6a4a : 0x6a5a4a;
            b.belt = 0x4a3020;
            b.arm_r = ARM_HOLD;
            b.head = HEAD_HAT;
            b.head_color = 0xa8905a;
            b.lod = 1;
            humanoid(out, &b, pose, &p);
            back_bundle(out, &p, 0x9a7a4a);
            pole(out, p.hand_r, 0.2f, 0.06f, 0.004f, WOOD);
            return 1;
        case FIGURE_HOMELESS:
            b.tunic = 0x6a6660;
            b.skirt = 0x5a5650;
            b.hair = 0x6a6260;
            b.beard = 1;
            b.arm_r = ARM_HOLD;
            humanoid(out, &b, pose, &p);
            pole(out, p.hand_r, 0.2f, 0.04f, 0.004f, WOOD_DARK);
            return 1;
        case FIGURE_CART_PUSHER:
        case FIGURE_WAREHOUSEMAN:
        case FIGURE_DOCKER:
            b.tunic = f->type == FIGURE_DOCKER ? 0x6a7a8a : 0x9a8a6a;
            b.belt = 0x5a3a22;
            citizen_cart(out, f, pose, &b);
            return 1;
        case FIGURE_NATIVE_TRADER:
            b.tunic = 0xa8804a;
            b.skin = b.legs = 0xb07a50;
            b.head = HEAD_FEATHERS;
            b.hair = 0x1a1410;
            citizen_cart(out, f, pose, &b);
            return 1;
        case FIGURE_LABOR_SEEKER:
            b.tunic = 0x5a8ac8;
            b.belt = 0x4a3020;
            b.sleeves = 1;
            b.hair = 0x2a1e16;
            humanoid(out, &b, pose, &p);
            return 1;
        case FIGURE_TAX_COLLECTOR:
            b.tunic = 0x7a4a8a;
            b.sleeves = 1;
            b.belt = GOLD;
            b.arm_r = ARM_HOLD;
            b.head = HEAD_BALD;
            humanoid(out, &b, pose, &p);
            satchel(out, &p, 0x6a4a2a);
            tablet(out, p.hand_r, 0xc8a060);
            return 1;
        case FIGURE_ENGINEER:
            b.tunic = 0x8a6a3a;
            b.belt = 0x4a3020;
            b.head = HEAD_CAP;
            b.head_color = 0x9a5a30;
            b.arm_r = ARM_HOLD;
            humanoid(out, &b, pose, &p);
            groma(out, p.hand_r);
            satchel(out, &p, 0x5a4028);
            return 1;
        case FIGURE_PREFECT:
            soldier_look(&b, 0xa83232);
            b.dress = DRESS_TUNIC;
            b.armor = 0x9a6a3a;
            b.head = HEAD_HELMET;
            b.head_color = BRONZE;
            b.crest = 0;
            b.arm_r = ARM_DOWN;
            humanoid(out, &b, pose, &p);
            bucket(out, p.hand_r, 0x8a6440, WATER);
            return 1;
        case FIGURE_FORT_LEGIONARY:
            legionary(out, pose, 0xa83232, 0xb03a2e, RED_CLOTH);
            return 1;
        case FIGURE_ENEMY_CAESAR_LEGIONARY:
            legionary(out, pose, 0x6a2a3a, 0x3a4a8a, 0x2a2a2a);
            return 1;
        case FIGURE_FORT_JAVELIN:
        case FIGURE_TOWER_SENTRY:
        case FIGURE_ENEMY_CAESAR_JAVELIN:
            soldier_look(&b, f->type == FIGURE_ENEMY_CAESAR_JAVELIN ? 0x6a2a3a : 0xb05a3a);
            b.armor = 0x8a8a8e;
            b.head = HEAD_HELMET;
            b.head_color = f->type == FIGURE_ENEMY_CAESAR_JAVELIN ? 0x9a9aa2 : BRONZE;
            b.arm_r = ARM_RAISE;
            b.arm_l = ARM_SHIELD;
            humanoid(out, &b, pose, &p);
            javelin_raised(out, p.hand_r);
            round_shield(out, p.hand_l, 0.045f, f->type == FIGURE_ENEMY_CAESAR_JAVELIN ? 0x3a4a8a : 0xc89a3a, BRONZE,
                BRONZE);
            return 1;
        case FIGURE_FORT_MOUNTED:
        case FIGURE_ENEMY_CAESAR_MOUNTED:
        case FIGURE_ENEMY52_MOUNTED_ARCHER:
            mounted(out, f->type, pose);
            return 1;
        case FIGURE_FORT_STANDARD:
            limb(out, v3(0, 0, 0), v3(0, 0.82f, 0), 0.008f, 0.007f, 5, WOOD_DARK, WOOD_DARK);
            limb(out, v3(0, 0.74f, -0.09f), v3(0, 0.74f, 0.09f), 0.005f, 0.005f, 4, GOLD, GOLD);
            for (int i = 0; i < 3; i++) {
                ell(out, v3(0.006f, 0.42f + i * 0.07f, 0), 0.006f, 0.022f, 0.022f, 6, 3, GOLD, BRONZE);
            }
            sheet_quad(out, v3(0.004f, 0.735f, -0.085f), v3(0.004f, 0.735f, 0.085f), v3(0.004f, 0.6f, 0.085f),
                v3(0.004f, 0.6f, -0.085f), RED_CLOTH, color_scale(RED_CLOTH, 0.8f));
            // eagle with spread wings
            ell(out, v3(0.006f, 0.85f, 0), 0.02f, 0.022f, 0.014f, 6, 3, GOLD, BRONZE);
            knob(out, v3(0.026f, 0.875f, 0), 0.01f, GOLD);
            sheet_tri(out, v3(0.0f, 0.86f, 0.008f), v3(-0.01f, 0.9f, 0.07f), v3(0.006f, 0.84f, 0.05f), GOLD, BRONZE);
            sheet_tri(out, v3(0.0f, 0.86f, -0.008f), v3(-0.01f, 0.9f, -0.07f), v3(0.006f, 0.84f, -0.05f), GOLD, BRONZE);
            return 1;
        case FIGURE_ACTOR:
            b.tunic = 0xd9b23c;
            b.skirt = 0xb03a5a;
            b.dress = DRESS_ROBE;
            b.trim = 0x3a5aa8;
            b.head = HEAD_MASK;
            b.head_color = 0xf0e8d8;
            b.hair = 0x2a1a10;
            b.arm_l = ARM_RAISE;
            b.sleeves = 1;
            humanoid(out, &b, pose, &p);
            return 1;
        case FIGURE_GLADIATOR:
        case FIGURE_ENEMY54_GLADIATOR:
            b.dress = DRESS_LOINCLOTH;
            b.skirt = f->type == FIGURE_GLADIATOR ? 0xe0d4b8 : enemy_tunic(f->type);
            b.bare_chest = 1;
            b.belt = BRONZE;
            b.head = HEAD_GLADIATOR;
            b.head_color = BRONZE;
            b.crest = f->type == FIGURE_GLADIATOR ? 0xd8c040 : 0x3a3a3a;
            b.arm_l = ARM_SHIELD;
            b.arm_r = ARM_STRIKE;
            humanoid(out, &b, pose, &p);
            gladius(out, p.hand_r, v3(1, 0.4f, 0.1f));
            scutum(out, p.hand_l, f->type == FIGURE_GLADIATOR ? 0x2a5a9a : 0x6a5a3a, BRONZE);
            // arm guard on the sword arm
            limb(out, p.elbow_r, v3_lerp(p.elbow_r, p.hand_r, 0.85f), 0.012f, 0.01f, 4, 0xc8c0a8, 0xc8c0a8);
            return 1;
        case FIGURE_LION_TAMER: {
            b.tunic = 0x8a4a2a;
            b.belt = 0x3a2818;
            b.arm_r = ARM_RAISE;
            b.lod = 1;
            humanoid(out, &b, pose, &p);
            whip(out, p.hand_r);
            animal_look lion;
            memset(&lion, 0, sizeof(lion));
            lion.length = 0.32f;
            lion.height = 0.19f;
            lion.girth = 0.046f;
            lion.width = 0.042f;
            lion.leg_r = 0.012f;
            lion.neck_len = 0.04f;
            lion.neck_up = 0.5f;
            lion.neck_r = 0.028f;
            lion.head_len = 0.05f;
            lion.head_r = 0.022f;
            lion.head_down = 0.3f;
            lion.body = lion.head = 0x947044;
            lion.belly = 0xb89a6a;
            lion.legs = 0x8a6a40;
            lion.hooves = 0xa07838;
            lion.mane = 0x7a4a22;
            lion.ears = EARS_ROUND;
            lion.tail = TAIL_TUFT;
            lion.mane_type = 2;
            lion.segs = 5;
            int start = out->count;
            animal(out, &lion, pose, 0);
            shift_from(out, start, 0.24f, 0, 0.12f);
            return 1;
        }
        case FIGURE_CHARIOTEER:
        case FIGURE_HIPPODROME_HORSES:
        case FIGURE_ENEMY48_CHARIOT: {
            int enemy = f->type == FIGURE_ENEMY48_CHARIOT;
            animal_look h;
            horse_look(&h, enemy ? 0x5a4a3a : 0xe8e4dc, enemy ? 0x2a2018 : 0x8a8680);
            h.segs = 5;
            int start = out->count;
            animal(out, &h, pose, 0);
            shift_from(out, start, 0.12f, 0, 0);
            chariot(out, -0.22f, enemy ? 0x5a6a3a : RED_CLOTH, enemy ? 0x8a7a4a : GOLD);
            b.tunic = enemy ? enemy_tunic(FIGURE_ENEMY44_SWORD) : (f->type == FIGURE_CHARIOTEER ? 0x3a6ab0 : 0x3a9a4a);
            b.lod = 1;
            b.no_legs = 1;
            b.arm_l = ARM_REINS;
            b.arm_r = enemy ? ARM_HOLD : ARM_REINS;
            b.head = enemy ? HEAD_HAIR : HEAD_HELMET;
            b.head_color = 0xb8b8c0;
            if (enemy) {
                b.hair = 0xa8602a;
                b.beard = 1;
            }
            start = out->count;
            humanoid(out, &b, 0, &p);
            shift_from(out, start, -0.23f, 0.03f, 0);
            if (enemy) {
                spear(out, vadd3(p.hand_r, -0.23f, 0.03f, 0), 0.32f, WOOD, IRON);
            }
            // reins
            vec3 hand = vadd3(p.hand_l, -0.23f, 0.03f, 0);
            limb(out, hand, v3(0.32f, 0.27f, -0.02f), 0.0015f, 0.0015f, 3, 0x3a2818, 0x3a2818);
            return 1;
        }
        case FIGURE_TRADE_CARAVAN: {
            animal_look c;
            animal_pose ap;
            camel_look(&c);
            animal(out, &c, pose, &ap);
            packs(out, &c, &ap, 0xb07a3a, 0x8a3a2a);
            return 1;
        }
        case FIGURE_TRADE_CARAVAN_DONKEY: {
            animal_look d;
            animal_pose ap;
            donkey_look(&d);
            animal(out, &d, pose, &ap);
            packs(out, &d, &ap, 0xa8885a, 0x6a7a4a);
            return 1;
        }
        case FIGURE_PROTESTER:
            b.tunic = 0x7a7a6a;
            b.arm_r = ARM_RAISE;
            b.arm_l = ARM_DOWN;
            humanoid(out, &b, pose, &p);
            return 1;
        case FIGURE_CRIMINAL:
            b.tunic = 0x3a3a3a;
            b.skirt = 0x2a2a2a;
            b.head = HEAD_HOOD;
            b.head_color = 0x2e2c2a;
            b.legs = SKIN;
            b.arm_r = ARM_DOWN;
            humanoid(out, &b, pose, &p);
            hand_bag(out, p.hand_r, 0x6a5a3a);
            return 1;
        case FIGURE_RIOTER:
            b.tunic = 0x5a3a3a;
            b.arm_r = ARM_RAISE;
            b.hair = 0x1a1410;
            b.beard = 1;
            humanoid(out, &b, pose, &p);
            torch(out, p.hand_r);
            return 1;
        case FIGURE_MARKET_TRADER:
            b.tunic = 0x4f8a36;
            b.belt = 0x4a3020;
            b.arm_l = ARM_DOWN;
            humanoid(out, &b, pose, &p);
            hand_basket(out, p.hand_l, 0xb89a5a, 0xc86a3a);
            return 1;
        case FIGURE_MARKET_BUYER:
            b.tunic = 0x6aa04a;
            b.skirt = 0x4f8a36;
            b.dress = DRESS_ROBE;
            b.hair = 0x3a2416;
            b.arm_r = ARM_HEAD;
            humanoid(out, &b, pose, &p);
            head_basket(out, &p, 0xb89a5a, f->loads_sold_or_carrying ? 0xd8902e : 0xb89a5a);
            return 1;
        case FIGURE_DELIVERY_BOY:
            b.tunic = 0xa89070;
            b.scale = 0.76f;
            b.arm_l = ARM_HEAD;
            b.arm_r = ARM_HEAD;
            b.hair = 0x2a1a10;
            humanoid(out, &b, pose, &p);
            head_basket(out, &p, 0xb89a5a, 0xc8a040);
            return 1;
        case FIGURE_PRIEST:
            b.tunic = 0xeae6dc;
            b.dress = DRESS_ROBE;
            b.trim = 0xa83250;
            b.head = HEAD_HOOD;
            b.head_color = 0xeae6dc;
            b.arm_l = ARM_FOLD;
            b.arm_r = ARM_FOLD;
            b.sleeves = 1;
            humanoid(out, &b, pose, &p);
            knob(out, vadd3(p.hand_r, 0.01f, 0.006f, -0.006f), 0.012f, GOLD);
            return 1;
        case FIGURE_MISSIONARY:
            b.tunic = 0x6a4a2a;
            b.dress = DRESS_ROBE;
            b.head = HEAD_HOOD;
            b.head_color = 0x5a3e24;
            b.belt = 0xc8b888;
            b.arm_r = ARM_HOLD;
            b.sleeves = 1;
            humanoid(out, &b, pose, &p);
            pole(out, p.hand_r, 0.22f, 0.08f, 0.004f, WOOD);
            return 1;
        case FIGURE_SCHOOL_CHILD:
            b.tunic = 0xd8c8a0;
            b.scale = 0.7f;
            b.hair = 0x6a4a2a;
            b.arm_r = ARM_DOWN;
            humanoid(out, &b, pose, &p);
            tablet(out, vadd3(p.hand_r, -0.01f, 0, 0), 0x8a6440);
            satchel(out, &p, 0x7a5a3a);
            return 1;
        case FIGURE_TEACHER:
            b.tunic = 0x3b5ba8;
            b.dress = DRESS_ROBE;
            b.hair = 0x8a8680;
            b.beard = 1;
            b.arm_r = ARM_HOLD;
            b.sleeves = 1;
            humanoid(out, &b, pose, &p);
            scroll(out, p.hand_r);
            return 1;
        case FIGURE_LIBRARIAN:
            b.tunic = 0x2a3a6a;
            b.dress = DRESS_ROBE;
            b.trim = 0xc8a040;
            b.head = HEAD_BALD;
            b.arm_l = ARM_FOLD;
            b.arm_r = ARM_FOLD;
            b.sleeves = 1;
            humanoid(out, &b, pose, &p);
            scroll(out, vadd3(p.hand_l, 0.004f, 0.012f, 0.0f));
            scroll(out, vadd3(p.hand_r, 0.0f, 0.026f, 0.0f));
            return 1;
        case FIGURE_BARBER:
            b.tunic = 0xe8e4dc;
            b.belt = 0x8a6a3a;
            b.arm_r = ARM_DOWN;
            b.hair = 0x1a1410;
            humanoid(out, &b, pose, &p);
            hand_bag(out, p.hand_r, 0x8a5a3a);
            return 1;
        case FIGURE_BATHHOUSE_WORKER:
            b.tunic = 0x8ac0e0;
            b.belt = 0xe8e4dc;
            b.arm_l = ARM_DOWN;
            humanoid(out, &b, pose, &p);
            bucket(out, p.hand_l, 0xa8a8a8, 0x6aa8d8);
            // towel over the shoulder
            sheet_quad(out, v3(-0.03f, p.shoulder_y + 0.006f, 0.036f), v3(0.03f, p.shoulder_y + 0.006f, 0.036f),
                v3(0.028f, p.shoulder_y - 0.06f, 0.05f), v3(-0.028f, p.shoulder_y - 0.06f, 0.05f), 0xf4f0e8, 0xd8d4cc);
            return 1;
        case FIGURE_DOCTOR:
        case FIGURE_SURGEON:
            b.tunic = 0xe8e8e0;
            b.dress = DRESS_ROBE;
            b.trim = f->type == FIGURE_SURGEON ? 0xa83232 : 0x3a7a5a;
            b.hair = 0x6a6460;
            b.beard = 1;
            b.arm_r = ARM_DOWN;
            b.sleeves = 1;
            humanoid(out, &b, pose, &p);
            hand_bag(out, p.hand_r, 0x6a4a2a);
            return 1;
        case FIGURE_WORKER:
            b.tunic = 0x8a7050;
            b.belt = 0x4a3020;
            b.head = HEAD_HAT;
            b.head_color = 0xc8a860;
            b.arm_r = ARM_HOLD;
            humanoid(out, &b, pose, &p);
            pole(out, p.hand_r, 0.04f, 0.14f, 0.004f, WOOD);
            fbox(out, vadd3(p.hand_r, 0.02f, 0.145f, 0), v3(0.025f, 0, 0), v3(0, 0.006f, 0), v3(0, 0, 0.006f), IRON, IRON);
            return 1;
        case FIGURE_PATRICIAN:
            b.tunic = 0xf2eee4;
            b.dress = DRESS_ROBE;
            b.trim = 0x6a2a7a;
            b.toga = 1;
            b.head = HEAD_WREATH;
            b.hair = 0x5a4a3a;
            b.arm_l = ARM_FOLD;
            humanoid(out, &b, pose, &p);
            return 1;
        case FIGURE_INDIGENOUS_NATIVE:
            b.dress = DRESS_LOINCLOTH;
            b.skirt = 0x9a6a3a;
            b.bare_chest = 1;
            b.skin = b.legs = 0xb07a50;
            b.hair = 0x1a1410;
            b.head = HEAD_FEATHERS;
            b.arm_r = ARM_HOLD;
            b.belt = 0xb03a2e;
            humanoid(out, &b, pose, &p);
            spear(out, p.hand_r, 0.38f, WOOD, 0x7a7a7a);
            return 1;
        case FIGURE_ENEMY43_SPEAR:
        case FIGURE_ENEMY51_SPEAR:
            b.tunic = enemy_tunic(f->type);
            b.dress = DRESS_TROUSERS;
            b.legs = f->type == FIGURE_ENEMY43_SPEAR ? 0x7a6a4a : 0x5a4a3a;
            b.belt = 0x3a2818;
            b.hair = f->type == FIGURE_ENEMY43_SPEAR ? 0xb0702a : 0x2a1e16;
            b.beard = 1;
            b.head = f->type == FIGURE_ENEMY51_SPEAR ? HEAD_CRESTED : HEAD_HAIR;
            b.head_color = BRONZE;
            b.crest = f->type == FIGURE_ENEMY51_SPEAR ? 0x2a2a2a : 0;
            b.arm_r = ARM_HOLD;
            b.arm_l = ARM_SHIELD;
            b.sleeves = 1;
            b.lod = 1;
            humanoid(out, &b, pose, &p);
            spear(out, p.hand_r, 0.42f, WOOD, IRON);
            round_shield(out, p.hand_l, 0.055f, f->type == FIGURE_ENEMY43_SPEAR ? 0x8a6a3a : BRONZE, 0x5a4028, IRON);
            return 1;
        case FIGURE_ENEMY44_SWORD:
        case FIGURE_ENEMY45_SWORD:
        case FIGURE_ENEMY49_FAST_SWORD:
        case FIGURE_ENEMY50_SWORD:
            b.tunic = enemy_tunic(f->type);
            b.dress = f->type == FIGURE_ENEMY44_SWORD ? DRESS_TROUSERS : DRESS_TUNIC;
            b.legs = f->type == FIGURE_ENEMY44_SWORD ? 0x6a5a3a : SKIN;
            b.belt = 0x3a2818;
            b.sleeves = 1;
            b.lod = 1;
            if (f->type == FIGURE_ENEMY44_SWORD) {
                b.head = HEAD_CONICAL;
                b.head_color = 0x8a8a8e;
                b.beard = 1;
                b.hair = 0x8a5a2a;
            } else if (f->type == FIGURE_ENEMY45_SWORD) {
                b.head = HEAD_CRESTED;
                b.head_color = BRONZE;
                b.crest = 0xb03a2e;
                b.armor = BRONZE;
            } else if (f->type == FIGURE_ENEMY49_FAST_SWORD) {
                b.head = HEAD_TURBAN;
                b.head_color = 0xe8e0c8;
                b.skin = b.legs = 0x9a6a48;
            } else {
                b.head = HEAD_HELMET;
                b.head_color = 0x7a7a7e;
                b.armor = 0x6a6a6e;
            }
            b.arm_r = ARM_STRIKE;
            b.arm_l = ARM_SHIELD;
            humanoid(out, &b, pose, &p);
            gladius(out, p.hand_r, v3(1, 0.5f, 0));
            if (f->type == FIGURE_ENEMY45_SWORD) {
                round_shield(out, p.hand_l, 0.06f, BRONZE, color_scale(BRONZE, 0.8f), GOLD);
            } else {
                round_shield(out, p.hand_l, 0.05f, f->type == FIGURE_ENEMY49_FAST_SWORD ? 0xc8b890 : 0x6a5a3a, 0x4a3a2a,
                    IRON);
            }
            return 1;
        case FIGURE_ENEMY53_AXE:
            b.tunic = enemy_tunic(f->type);
            b.dress = DRESS_TROUSERS;
            b.legs = 0x5a4a3a;
            b.belt = 0x2a1e16;
            b.hair = 0xc8a060;
            b.beard = 1;
            b.head = HEAD_CONICAL;
            b.head_color = 0x7a7a7e;
            b.arm_r = ARM_RAISE;
            b.sleeves = 1;
            humanoid(out, &b, pose, &p);
            axe(out, p.hand_r);
            // fur over the shoulders
            ell(out, v3(-0.006f, p.shoulder_y - 0.004f, 0), 0.034f, 0.016f, 0.052f, 6, 3, 0x7a6a5a, 0x5a4a3a);
            return 1;
        case FIGURE_ENEMY46_CAMEL: {
            animal_look c;
            animal_pose ap;
            camel_look(&c);
            c.segs = 5;
            animal(out, &c, pose, &ap);
            saddle_cloth(out, &c, &ap, 0xa83a2a);
            soldier_look(&b, enemy_tunic(f->type));
            b.head = HEAD_TURBAN;
            b.head_color = 0xe8e0c8;
            b.skin = b.legs = 0x9a6a48;
            b.arm_r = ARM_HOLD;
            b.arm_l = ARM_REINS;
            rider(out, &b, &c, &ap, &p);
            spear(out, p.hand_r, 0.36f, WOOD, IRON);
            return 1;
        }
        case FIGURE_ENEMY47_ELEPHANT: {
            animal_look e;
            animal_pose ap;
            memset(&e, 0, sizeof(e));
            e.length = 0.48f;
            e.height = 0.4f;
            e.girth = 0.12f;
            e.width = 0.1f;
            e.leg_r = 0.032f;
            e.neck_len = 0.03f;
            e.neck_up = 0.3f;
            e.neck_r = 0.07f;
            e.head_len = 0.07f;
            e.head_r = 0.06f;
            e.head_down = 0.4f;
            e.body = e.head = 0x8a8682;
            e.belly = 0x7a7672;
            e.legs = 0x827e7a;
            e.hooves = 0x6a6662;
            e.tail = TAIL_SHORT;
            e.segs = 7;
            animal(out, &e, pose, &ap);
            // trunk, tusks and ears
            vec3 h = ap.head;
            vec3 t1 = vadd3(h, 0.03f, -0.07f, 0), t2 = vadd3(t1, 0.01f, -0.1f, 0), t3 = vadd3(t2, 0.03f, -0.06f, 0);
            limb(out, vadd3(h, -0.01f, 0, 0), t1, 0.03f, 0.022f, 5, e.head, e.head);
            limb(out, t1, t2, 0.022f, 0.015f, 5, e.head, e.head);
            limb_c(out, t2, t3, 0.015f, 0.011f, 5, e.head, color_scale(e.head, 0.9f), 2);
            for (int s = -1; s <= 1; s += 2) {
                limb_c(out, vadd3(h, -0.01f, -0.04f, s * 0.035f), vadd3(h, 0.07f, -0.07f, s * 0.05f), 0.008f, 0.003f, 4,
                    0xf0e8d8, 0xf0e8d8, 2);
                vec3 e0 = vadd3(h, -0.06f, 0.04f, s * 0.05f), e1 = vadd3(h, -0.08f, -0.08f, s * 0.07f);
                vec3 e2 = vadd3(h, -0.15f, -0.04f, s * 0.1f), e3 = vadd3(h, -0.13f, 0.05f, s * 0.08f);
                sheet_quad(out, e0, e1, e2, e3, color_scale(e.head, 0.95f), 0x9a7a7a);
            }
            // a tower on its back
            saddle_cloth(out, &e, &ap, 0xa83a2a);
            open_box(out, -0.11f, 0.05f, 0.07f, ap.back_y, ap.back_y + 0.012f, ap.back_y + 0.07f, 0.008f, 0x8a5a30);
            for (int i = 0; i < 4; i++) {
                float px = (i & 1) ? 0.04f : -0.1f, pz = (i & 2) ? 0.06f : -0.06f;
                limb(out, v3(px, ap.back_y + 0.07f, pz), v3(px, ap.back_y + 0.15f, pz), 0.004f, 0.004f, 3, WOOD_DARK,
                    WOOD_DARK);
            }
            mesh_pyramid(out, -0.12f, -0.08f, 0.06f, 0.08f, ap.back_y + 0.15f, 0.05f, 0xc89a3a);
            return 1;
        }
        case FIGURE_SHEEP: {
            animal_look s;
            memset(&s, 0, sizeof(s));
            s.length = 0.22f;
            s.height = 0.14f;
            s.girth = 0.042f;
            s.width = 0.04f;
            s.leg_r = 0.0065f;
            s.neck_len = 0.025f;
            s.neck_up = 0.6f;
            s.neck_r = 0.02f;
            s.head_len = 0.045f;
            s.head_r = 0.016f;
            s.head_down = 0.6f;
            s.body = 0xe8e2d4;
            s.belly = 0xd8d0c0;
            s.legs = 0x3a3430;
            s.hooves = 0x2a2420;
            s.head = 0x3a3430;
            s.ears = EARS_POINTED;
            s.tail = TAIL_SHORT;
            s.wool = 1;
            s.segs = 5;
            animal(out, &s, pose, 0);
            return 1;
        }
        case FIGURE_WOLF: {
            animal_look w;
            memset(&w, 0, sizeof(w));
            w.length = 0.27f;
            w.height = 0.16f;
            w.girth = 0.035f;
            w.width = 0.03f;
            w.leg_r = 0.0075f;
            w.neck_len = 0.05f;
            w.neck_up = 0.45f;
            w.neck_r = 0.022f;
            w.head_len = 0.065f;
            w.head_r = 0.018f;
            w.head_down = 0.15f;
            w.body = 0x7a7470;
            w.belly = 0xa8a29a;
            w.legs = 0x6a6460;
            w.hooves = 0x4a4440;
            w.head = 0x7a7470;
            w.ears = EARS_POINTED;
            w.tail = TAIL_BUSHY;
            animal(out, &w, pose, 0);
            return 1;
        }
        case FIGURE_ZEBRA: {
            animal_look z;
            horse_look(&z, 0xeeeae4, 0x1e1c1a);
            z.length = 0.32f;
            z.height = 0.22f;
            z.belly = 0x22201e;
            z.stripes = 1;
            z.legs = 0xd8d4cc;
            z.hooves = 0x1e1c1a;
            z.head = 0xd8d4cc;
            z.segs = 6;
            animal(out, &z, pose, 0);
            return 1;
        }
        case FIGURE_TRADE_SHIP:
            boat_trade(out, pose);
            return 1;
        case FIGURE_FISHING_BOAT:
            boat_fishing(out, pose);
            return 1;
        case FIGURE_SHIPWRECK: {
            hull_look h = { 0.6f, 0.12f, 0.08f, 0.04f, 0x4a3a2a, 0x3a3028, 0x5a4a3a };
            int start = out->count;
            hull(out, &h);
            // tilt it: lower the bow into the water
            for (int i = start; i < out->count; i++) {
                out->v[i].y += out->v[i].x * -0.25f + out->v[i].z * 0.3f - 0.03f;
            }
            limb(out, v3(-0.05f, 0, 0), v3(0.02f, 0.25f, 0.06f), 0.008f, 0.006f, 4, WOOD_DARK, WOOD_DARK);
            return 1;
        }
        case FIGURE_FLOTSAM:
            ybox(out, v3(0, 0.0f, 0), 0.1f, 0.012f, 0.025f, 0.3f, WOOD, color_scale(WOOD, 1.1f));
            ybox(out, v3(0.03f, 0.0f, 0.05f), 0.06f, 0.01f, 0.02f, -0.6f, WOOD_DARK, WOOD);
            limb_c(out, v3(-0.08f, 0.01f, -0.06f), v3(-0.02f, 0.01f, -0.08f), 0.025f, 0.025f, 6, 0x8a6440, 0x8a6440, 3);
            return 1;
        case FIGURE_FISH_GULLS:
            for (int i = 0; i < 3; i++) {
                float a = (float) (i * 2.1f + pose * 0.4f);
                vec3 c = v3(0.15f * cosf(a), 0.4f + 0.05f * i, 0.15f * sinf(a));
                float flap = ((pose + i) & 1) ? 0.03f : -0.01f;
                ell(out, c, 0.02f, 0.008f, 0.008f, 5, 3, 0xf4f4f4, 0xc8c8c8);
                vec3 fwd = v3(-sinf(a), 0, cosf(a));
                vec3 side = v3(cosf(a), 0, sinf(a));
                for (int s = -1; s <= 1; s += 2) {
                    vec3 tip = v3_add(c, v3_add(v3_scale(side, s * 0.05f), v3(0, flap, 0)));
                    sheet_tri(out, v3_add(c, v3_scale(fwd, 0.012f)), v3_sub(c, v3_scale(fwd, 0.008f)), tip, 0xf0f0f0,
                        0xb8b8b8);
                }
            }
            (void) seed;
            return 1;
        case FIGURE_CREATURE:
            for (int i = 0; i < 3; i++) {
                ell(out, v3(-0.12f + i * 0.12f, 0.0f, 0.02f * (i & 1)), 0.05f, 0.05f - 0.01f * i, 0.035f, 6, 3, 0x3a6a5a,
                    0x2a4a3a);
            }
            limb_c(out, v3(0.14f, 0.0f, 0), v3(0.2f, 0.12f, 0), 0.03f, 0.022f, 5, 0x3a6a5a, 0x4a7a6a, 2);
            return 1;
        case FIGURE_EXPLOSION:
            ell(out, v3(0, 0.12f, 0), 0.16f, 0.13f, 0.16f, 7, 4, 0xffd060, 0xff7a1e);
            ell(out, v3(0.06f, 0.24f, 0.02f), 0.09f, 0.08f, 0.09f, 6, 3, 0xfff0a0, 0xffa030);
            return 1;
        case FIGURE_ARROW:
        case FIGURE_JAVELIN:
        case FIGURE_BOLT:
        case FIGURE_SPEAR: {
            float len = f->type == FIGURE_ARROW ? 0.16f : (f->type == FIGURE_BOLT ? 0.14f : 0.26f);
            vec3 a = v3(-len / 2, 0.2f, 0), b2 = v3(len / 2, 0.2f, 0);
            limb(out, a, b2, 0.004f, 0.004f, 4, WOOD, WOOD);
            limb_c(out, b2, vadd3(b2, 0.03f, 0, 0), 0.007f, 0.0f, 4, IRON, 0xb0b0b8, 1);
            if (f->type == FIGURE_ARROW || f->type == FIGURE_BOLT) {
                sheet_tri(out, a, vadd3(a, 0.03f, 0, 0), vadd3(a, 0.0f, 0.012f, 0), 0xe8e0d0, 0xc8c0b0);
                sheet_tri(out, a, vadd3(a, 0.03f, 0, 0), vadd3(a, 0.0f, -0.012f, 0), 0xe8e0d0, 0xc8c0b0);
            }
            return 1;
        }
        case FIGURE_BALLISTA:
            // frame, bow arms and a bolt
            mesh_box(out, -0.16f, 0.0f, -0.1f, 0.16f, 0.06f, 0.1f, WOOD_DARK, WOOD);
            mesh_box(out, -0.04f, 0.06f, -0.03f, 0.04f, 0.14f, 0.03f, WOOD_DARK, WOOD);
            mesh_box(out, -0.16f, 0.14f, -0.025f, 0.14f, 0.17f, 0.025f, WOOD, color_scale(WOOD, 1.1f));
            mesh_box(out, 0.08f, 0.12f, -0.05f, 0.12f, 0.2f, 0.05f, WOOD_DARK, WOOD);
            for (int s = -1; s <= 1; s += 2) {
                limb(out, v3(0.1f, 0.17f, s * 0.05f), v3(0.04f, 0.18f, s * 0.16f), 0.008f, 0.006f, 4, WOOD, WOOD);
                limb(out, v3(0.04f, 0.18f, s * 0.16f), v3(-0.1f, 0.175f, 0), 0.0015f, 0.0015f, 3, 0xd8d0c0, 0xd8d0c0);
            }
            limb_c(out, v3(-0.1f, 0.178f, 0), v3(0.16f, 0.178f, 0), 0.004f, 0.004f, 4, WOOD, IRON, 2);
            for (int s = -1; s <= 1; s += 2) {
                wheel(out, v3(-0.08f, 0.04f, s * 0.11f), 0.04f, 0.006f, 8, WOOD_DARK, s);
                wheel(out, v3(0.1f, 0.04f, s * 0.11f), 0.04f, 0.006f, 8, WOOD_DARK, s);
            }
            return 1;
        default:
            break;
    }
    humanoid(out, &b, pose, &p);
    return 1;
}
