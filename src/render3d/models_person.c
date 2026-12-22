// Statues and people that belong to buildings

#include "models_person.h"
#include "models_statues.h"

#include <math.h>
#include <string.h>

#define PI_F 3.14159265f

#define MAX_ROWS 14
#define MAX_COLUMNS 26

#define HIP_Y 0.49f
#define SHOULDER_Y 0.765f
#define UPPER_ARM 0.165f
#define FOREARM 0.15f
#define THIGH 0.235f
#define SHIN 0.23f

typedef struct {
    vec3 p[MAX_ROWS][MAX_COLUMNS];
    color_t c[MAX_ROWS][MAX_COLUMNS];
    int rows;
    int columns;
    int closed; // the last column joins the first
} surface;

typedef struct {
    float y, rx, rz; // height, depth and width
    float ox;        // moved forward
    color_t color;
} ring;

/** How the upper body leans over the hips */
typedef struct {
    float sink;
    float cb, sb, ct, st, cw, sw;
} posture;

// ---------------------------------------------------------------------------------------------
// Surfaces

/** Adds a surface with smooth shading. Rows go up, columns turn from forward to the right. */
static void add_surface(mesh *m, const surface *s, int both_sides)
{
    vec3 n[MAX_ROWS][MAX_COLUMNS];
    int last = s->columns - 1;
    for (int i = 0; i < s->rows; i++) {
        int i0 = i ? i - 1 : 0, i1 = i < s->rows - 1 ? i + 1 : i;
        for (int j = 0; j <= last; j++) {
            int j0 = j ? j - 1 : (s->closed ? last : 0), j1 = j < last ? j + 1 : (s->closed ? 0 : last);
            vec3 du = v3_sub(s->p[i1][j], s->p[i0][j]), da = v3_sub(s->p[i][j1], s->p[i][j0]);
            n[i][j] = v3_normalize(v3_cross(du, da));
        }
    }
    int count = s->closed ? s->columns : last;
    for (int side = 0; side < (both_sides ? 2 : 1); side++) {
        for (int i = 0; i + 1 < s->rows; i++) {
            for (int j = 0; j < count; j++) {
                int k = (j + 1) % s->columns;
                const int r[2][3] = { { i, i + 1, i + 1 }, { i, i + 1, i } };
                const int q[2][3] = { { j, j, k }, { j, k, k } };
                for (int t = 0; t < 2; t++) {
                    int o1 = side ? 2 : 1, o2 = side ? 1 : 2;
                    vec3 a = s->p[r[t][0]][q[t][0]], b = s->p[r[t][o1]][q[t][o1]], c = s->p[r[t][o2]][q[t][o2]];
                    vec3 na = n[r[t][0]][q[t][0]], nb = n[r[t][o1]][q[t][o1]], nc = n[r[t][o2]][q[t][o2]];
                    if (side) {
                        na = v3_scale(na, -1);
                        nb = v3_scale(nb, -1);
                        nc = v3_scale(nc, -1);
                    }
                    int before = m->count;
                    mesh_tri_smooth(m, a, b, c, na, nb, nc, s->c[r[t][0]][q[t][0]]);
                    if (m->count == before + 3) {
                        m->v[before + 1].color = s->c[r[t][o1]][q[t][o1]];
                        m->v[before + 2].color = s->c[r[t][o2]][q[t][o2]];
                    }
                }
            }
        }
    }
}

static vec3 leaned(const posture *b, vec3 p)
{
    float x = p.x, y = p.y - HIP_Y, z = p.z;
    float tx = x * b->cw - z * b->sw, tz = x * b->sw + z * b->cw;
    float bx = tx * b->cb + y * b->sb, by = -tx * b->sb + y * b->cb;
    float sy = by * b->ct - tz * b->st, sz = by * b->st + tz * b->ct;
    return v3(bx, sy + HIP_Y - b->sink, sz);
}

/**
 * A body of elliptical rings, lowest first. `folds` makes the columns go in and out, deepest at the
 * lowest ring, with darker cloth in the hollows. Rings above the hips lean with the posture.
 */
static void add_rings(mesh *m, const ring *r, int count, int columns, float folds, float shade, const posture *b)
{
    surface s;
    s.rows = count;
    s.columns = columns;
    s.closed = 1;
    // uneven folds look like cloth, even ones like a fluted column
    static const float FOLD[8] = { 1.0f, -1.0f, 0.7f, -0.6f, 0.95f, -1.0f, 0.5f, -0.8f };
    for (int i = 0; i < count; i++) {
        float f = count > 1 ? folds * (float) (count - 1 - i) / (count - 1) : 0;
        for (int j = 0; j < columns; j++) {
            float a = 2 * PI_F * j / columns, k = f * FOLD[j & 7];
            vec3 p = v3(r[i].ox + r[i].rx * (1 + k) * cosf(a), r[i].y, r[i].rz * (1 + k) * sinf(a));
            s.p[i][j] = r[i].y > HIP_Y ? leaned(b, p) : v3(p.x, p.y * (HIP_Y - b->sink) / HIP_Y, p.z);
            float light = 1 + (FOLD[j & 7] > 0 ? 0.35f : 1.0f) * FOLD[j & 7] * (folds > 0 ? shade : 0);
            s.c[i][j] = color_scale(r[i].color, light);
        }
    }
    add_surface(m, &s, 0);
}

static void add_ball(mesh *m, vec3 c, float rx, float ry, float rz, int columns, int rows, color_t top, color_t bottom,
    const posture *b)
{
    surface s;
    rows = rows > MAX_ROWS - 1 ? MAX_ROWS - 1 : rows;
    columns = columns > MAX_COLUMNS ? MAX_COLUMNS : columns;
    s.rows = rows + 1;
    s.columns = columns;
    s.closed = 1;
    for (int i = 0; i <= rows; i++) {
        float e = -PI_F / 2 + PI_F * i / rows;
        float w = i == 0 || i == rows ? 0.06f : cosf(e);
        for (int j = 0; j < columns; j++) {
            float a = 2 * PI_F * j / columns;
            vec3 p = v3(c.x + rx * w * cosf(a), c.y + ry * sinf(e), c.z + rz * w * sinf(a));
            s.p[i][j] = b ? leaned(b, p) : p;
            s.c[i][j] = i * 2 >= rows ? top : bottom;
        }
    }
    add_surface(m, &s, 0);
}

/** Round tube through points with a radius each */
static void add_limb(mesh *m, const vec3 *p, const float *r, int count, int columns, color_t color)
{
    surface s;
    s.rows = count;
    s.columns = columns;
    s.closed = 1;
    for (int i = 0; i < count; i++) {
        vec3 axis = v3_normalize(v3_sub(p[i < count - 1 ? i + 1 : i], p[i ? i - 1 : 0]));
        vec3 ref = fabsf(axis.x) < 0.8f ? v3(1, 0, 0) : v3(0, 0, 1);
        vec3 e1 = v3_normalize(v3_sub(ref, v3_scale(axis, v3_dot(ref, axis))));
        vec3 e2 = v3_cross(e1, axis);
        for (int j = 0; j < columns; j++) {
            float a = 2 * PI_F * j / columns;
            s.p[i][j] = v3_add(p[i], v3_add(v3_scale(e1, r[i] * cosf(a)), v3_scale(e2, r[i] * sinf(a))));
            s.c[i][j] = color;
        }
    }
    add_surface(m, &s, 0);
}

/** The joint between a and b, bending towards `pole`; moves b nearer if it is out of reach */
static vec3 bend_joint(vec3 a, vec3 *b, float l1, float l2, vec3 pole)
{
    vec3 d = v3_sub(*b, a);
    float len = sqrtf(v3_dot(d, d));
    if (len < 1e-4f) {
        d = v3(0, -1, 0);
        len = 1e-4f;
    }
    vec3 dir = v3_scale(d, 1 / len);
    float reach = (l1 + l2) * 0.998f, least = fabsf(l1 - l2) + 0.02f;
    if (len > reach || len < least) {
        len = len > reach ? reach : least;
        *b = v3_add(a, v3_scale(dir, len));
    }
    float along = (l1 * l1 - l2 * l2 + len * len) / (2 * len);
    float out = sqrtf(fmaxf(0, l1 * l1 - along * along));
    vec3 side = v3_normalize(v3_sub(pole, v3_scale(dir, v3_dot(pole, dir))));
    return v3_add(a, v3_add(v3_scale(dir, along), v3_scale(side, out)));
}

void person_drape(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, int pleats, vec3 out, float wave, color_t color, color_t hem)
{
    surface s;
    s.rows = 5;
    s.columns = pleats * 2 + 1 > MAX_COLUMNS ? MAX_COLUMNS : pleats * 2 + 1;
    s.closed = 0;
    for (int i = 0; i < s.rows; i++) {
        float t = i < 1 ? 0 : (i == 1 ? 0.14f : 0.14f + 0.86f * (i - 1) / (s.rows - 2)); // bottom to top
        for (int j = 0; j < s.columns; j++) {
            float u = (float) j / (s.columns - 1);
            vec3 p = v3_lerp(v3_lerp(c, d, u), v3_lerp(a, b, u), t);
            float in = sinf(PI_F * (j + 0.5f) + wave + t * 1.2f);
            s.p[i][j] = v3_add(p, v3_scale(out, in * (1.0f - 0.6f * t)));
            s.c[i][j] = color_scale(i < 2 ? hem : color, 1 + 0.12f * in);
        }
    }
    add_surface(m, &s, 1);
}

// ---------------------------------------------------------------------------------------------
// People

person person_statue(person_dress dress, person_head head, color_t stone)
{
    person p;
    memset(&p, 0, sizeof(p));
    p.dress = dress;
    p.head = head;
    p.skin = p.cloth = p.mantle = p.trim = stone;
    p.hair = color_scale(stone, 0.9f);
    p.stone = 1;
    p.bulk = 1.12f;
    p.hand_r = v3(0.07f, 0.47f, 0.18f);
    p.hand_l = v3(0.1f, 0.55f, -0.15f);
    p.foot_r = v3(0.05f, 0, 0.07f);
    p.foot_l = v3(-0.04f, 0, -0.06f);
    return p;
}

person person_living(person_dress dress, person_head head, color_t cloth)
{
    person p = person_statue(dress, head, cloth);
    p.stone = 0;
    p.bulk = 1.08f;
    p.skin = 0xd7a27a;
    p.hair = 0x4a3222;
    p.trim = 0x5a3c24;
    p.hand_l = v3(0.07f, 0.47f, -0.18f);
    p.foot_r = v3(0, 0, 0.06f);
    p.foot_l = v3(0, 0, -0.06f);
    return p;
}

float person_heading(int face)
{
    return (2 - face) * PI_F / 2;
}

vec3 person_point(float x, float y, float z, float h, float heading, vec3 l)
{
    float s = sinf(heading), c = cosf(heading);
    return v3(x + h * (l.x * s - l.z * c), y + h * l.y, z + h * (l.x * c + l.z * s));
}

static void add_head(mesh *m, const person *p, const posture *body)
{
    int columns = p->coarse ? 6 : 9, rows = p->coarse ? 3 : 5;
    // the head turns on the neck: build it straight, then turn it with the posture
    posture b = *body;
    float cl = cosf(p->look), sl = sinf(p->look);
    int first = m->count;
    color_t skin = p->skin, hair = p->hair;
    add_ball(m, v3(0.004f, 0.905f, 0), 0.056f, 0.07f, 0.05f, columns, rows, skin, color_scale(skin, 0.94f), 0);
    if (!p->coarse) {
        // nose, brow, chin
        add_ball(m, v3(0.06f, 0.898f, 0), 0.011f, 0.02f, 0.01f, 5, 2, skin, color_scale(skin, 0.85f), 0);
        add_ball(m, v3(0.047f, 0.925f, 0), 0.013f, 0.008f, 0.034f, 6, 2, color_scale(skin, 1.03f), color_scale(skin, 0.75f), 0);
        if (p->stone) {
            for (int s = -1; s <= 1; s += 2) {
                add_ball(m, v3(0.049f, 0.909f, s * 0.02f), 0.007f, 0.006f, 0.009f, 4, 2, color_scale(skin, 0.72f),
                    color_scale(skin, 0.8f), 0);
            }
        } else {
            for (int s = -1; s <= 1; s += 2) {
                add_ball(m, v3(0.052f, 0.909f, s * 0.02f), 0.006f, 0.006f, 0.007f, 4, 2, 0x2a1c14, 0x2a1c14, 0);
            }
        }
    }
    if (p->beard) {
        add_ball(m, v3(0.034f, 0.862f, 0), 0.032f, 0.036f, 0.036f, columns, 3, hair, color_scale(hair, 0.85f), 0);
    }
    switch (p->head) {
        case HEAD_CURLS:
        case HEAD_BUN:
            add_ball(m, v3(-0.012f, 0.922f, 0), 0.06f, 0.062f, 0.057f, columns, rows, hair, color_scale(hair, 0.85f), 0);
            if (!p->coarse && p->head == HEAD_CURLS) {
                // locks over the brow
                for (int i = 0; i < 5; i++) {
                    float a = -1.1f + 0.55f * i;
                    add_ball(m, v3(-0.004f + 0.055f * cosf(a), 0.948f, 0.05f * sinf(a)), 0.014f, 0.013f, 0.014f, 5, 2, hair,
                        color_scale(hair, 0.8f), 0);
                }
            }
            if (p->head == HEAD_BUN) {
                add_ball(m, v3(-0.076f, 0.93f, 0), 0.03f, 0.028f, 0.028f, 6, 3, hair, color_scale(hair, 0.85f), 0);
            }
            break;
        case HEAD_VEIL: {
            // over the hair and down to the shoulders behind
            add_ball(m, v3(-0.01f, 0.924f, 0), 0.066f, 0.066f, 0.062f, columns, rows, p->mantle, color_scale(p->mantle, 0.9f), 0);
            person_drape(m, v3(-0.045f, 0.945f, 0.058f), v3(-0.045f, 0.945f, -0.058f), v3(-0.075f, 0.74f, 0.1f),
                v3(-0.075f, 0.74f, -0.1f), 3, v3(-0.012f, 0, 0), 0, p->mantle, p->mantle);
            break;
        }
        case HEAD_CAP:
            add_ball(m, v3(-0.006f, 0.934f, 0), 0.062f, 0.058f, 0.058f, columns, rows, hair, color_scale(hair, 0.85f), 0);
            break;
        case HEAD_CREST:
        case HEAD_BRIM: {
            add_ball(m, v3(-0.008f, 0.925f, 0), 0.066f, 0.07f, 0.062f, columns, rows, hair, color_scale(hair, 0.85f), 0);
            const posture still = { 0, 1, 0, 1, 0, 1, 0 };
            if (p->head == HEAD_BRIM) {
                ring r[3] = { { 0.918f, 0.105f, 0.092f, 0.006f, color_scale(hair, 0.8f) },
                    { 0.93f, 0.102f, 0.09f, 0.006f, hair }, { 0.945f, 0.06f, 0.056f, 0, hair } };
                add_rings(m, r, 3, columns, 0, 0, &still);
                add_ball(m, v3(0.03f, 0.89f, 0), 0.036f, 0.045f, 0.045f, columns, 3, color_scale(hair, 0.75f), color_scale(hair, 0.7f), 0);
            } else {
                // neck guard and cheek pieces
                add_ball(m, v3(-0.05f, 0.875f, 0), 0.03f, 0.016f, 0.05f, columns, 2, hair, color_scale(hair, 0.8f), 0);
                for (int s = -1; s <= 1; s += 2) {
                    add_ball(m, v3(0.022f, 0.885f, s * 0.045f), 0.02f, 0.034f, 0.008f, 5, 2, hair, color_scale(hair, 0.85f), 0);
                }
            }
            // the crest: a fan of hair over the ridge
            surface s;
            s.rows = 2;
            s.columns = 7;
            s.closed = 0;
            float high = p->head == HEAD_BRIM ? 0.115f : 0.13f;
            for (int j = 0; j < 7; j++) {
                float a = 0.5f + 2.5f * j / 6;
                s.p[0][j] = v3(-0.008f + 0.062f * cosf(a), 0.925f + 0.066f * sinf(a), 0);
                s.p[1][j] = v3(-0.012f + high * cosf(a), 0.925f + high * sinf(a), 0);
                s.c[0][j] = color_scale(p->trim, 0.8f);
                s.c[1][j] = color_scale(p->trim, j & 1 ? 0.92f : 1.06f);
            }
            for (int side = -1; side <= 1; side += 2) {
                for (int j = 0; j < 7; j++) {
                    s.p[0][j].z = side * 0.011f;
                    s.p[1][j].z = side * 0.004f;
                }
                add_surface(m, &s, 1);
            }
            break;
        }
        default:
            break;
    }
    if (p->wreath) {
        const posture still = { 0, 1, 0, 1, 0, 1, 0 };
        color_t leaf = p->stone ? color_scale(p->skin, 0.85f) : 0x5a8a34;
        ring r[3] = { { 0.935f, 0.062f, 0.06f, -0.008f, leaf }, { 0.948f, 0.07f, 0.066f, -0.008f, leaf },
            { 0.96f, 0.058f, 0.056f, -0.008f, leaf } };
        add_rings(m, r, 3, 12, 0.1f, 0.15f, &still);
    }
    for (int i = first; i < m->count; i++) {
        vec3 q = v3(m->v[i].x, m->v[i].y, m->v[i].z), n = m->vertex_normals[i];
        q = leaned(&b, v3(q.x * cl - q.z * sl, q.y, q.x * sl + q.z * cl));
        m->v[i].x = q.x;
        m->v[i].y = q.y;
        m->v[i].z = q.z;
        vec3 o = leaned(&b, v3(0, HIP_Y, 0));
        m->vertex_normals[i] = v3_sub(leaned(&b, v3(n.x * cl - n.z * sl, n.y + HIP_Y, n.x * sl + n.z * cl)), o);
    }
}

/** A large statue is carved in one piece instead of put together */
static person_joints carve(mesh *m, float x, float y, float z, float h, float heading, const person *p)
{
    statue_pose q;
    memset(&q, 0, sizeof(q));
    const vec3 to[2] = { p->hand_l, p->hand_r }, foot[2] = { p->foot_l, p->foot_r };
    const float bulk = p->bulk > 0 ? p->bulk : 1;
    const float broad = p->head == HEAD_BUN || p->head == HEAD_VEIL ? 0.094f : 0.12f;
    person_joints joints;
    memset(&joints, 0, sizeof(joints));
#define SCULPTED(v) v3(-(v).z, (v).y, (v).x)
    for (int s = 0; s < 2; s++) {
        const float side = s ? 1.0f : -1.0f;
        const vec3 shoulder = v3(0, SHOULDER_Y, side * broad), hip = v3(0, HIP_Y, side * 0.052f);
        vec3 hand = to[s], ankle = v3(foot[s].x, foot[s].y + 0.035f, foot[s].z);
        const vec3 elbow = bend_joint(shoulder, &hand, UPPER_ARM, FOREARM, v3(-0.5f, -0.45f, side * 0.75f));
        const vec3 knee = bend_joint(hip, &ankle, THIGH, SHIN, v3(1, 0.25f, side * 0.15f));
        q.shoulder[s] = SCULPTED(shoulder), q.elbow[s] = SCULPTED(elbow), q.hand[s] = SCULPTED(hand);
        q.hip[s] = SCULPTED(hip), q.knee[s] = SCULPTED(knee), q.ankle[s] = SCULPTED(ankle);
        *(s ? &joints.hand_r : &joints.hand_l) = person_point(x, y, z, h, heading, v3(hand.x * bulk, hand.y, hand.z * bulk));
    }
#undef SCULPTED
    q.look = p->look;
    q.dress = p->dress;
    q.head = p->head;
    q.beard = p->beard;
    q.cape = p->cape;
    q.wreath = p->wreath;
    q.fine = h > 0.9f;
    statue_carve(m, &q, x, y, z, h, bulk, heading, p->cloth);
    joints.head = person_point(x, y, z, h, heading, v3(0, 0.905f, 0));
    return joints;
}

person_joints person_build(mesh *m, float x, float y, float z, float h, float heading, const person *p)
{
    if (p->stone && !p->coarse && h > 0.39f && !p->sink && !p->bend && !p->twist) {
        return carve(m, x, y, z, h, heading, p);
    }
    int first = m->count, first_triangle = m->count / 3;
    posture b = { p->sink, cosf(p->bend), sinf(p->bend), cosf(p->tilt), sinf(p->tilt), cosf(p->twist), sinf(p->twist) };
    const float shade = p->stone ? 0.3f : 0.17f;
    const int columns = p->coarse ? 8 : 12, cloth_columns = p->coarse ? 10 : 18, limbs = p->coarse ? 4 : 6;
    int long_dress = p->dress == PERSON_TOGA || p->dress == PERSON_ROBE || p->dress == PERSON_NYMPH;
    color_t cloth = p->cloth, mantle = p->mantle;

    // legs and feet
    vec3 foot[2] = { p->foot_l, p->foot_r };
    for (int s = 0; s < 2; s++) {
        float side = s ? 1.0f : -1.0f;
        color_t shoe = p->stone ? color_scale(p->skin, 0.92f) : p->trim;
        vec3 hip = v3(0, HIP_Y - p->sink, side * 0.05f);
        vec3 ankle = v3(foot[s].x, foot[s].y + 0.035f, foot[s].z);
        if (!long_dress) {
            vec3 knee = bend_joint(hip, &ankle, THIGH, SHIN, v3(1, 0.25f, side * 0.15f));
            vec3 calf = v3_lerp(knee, ankle, 0.35f);
            calf.x -= 0.008f;
            const vec3 q[5] = { hip, v3_lerp(hip, knee, 0.5f), knee, calf, ankle };
            const float r[5] = { 0.052f, 0.046f, 0.032f, 0.034f, 0.019f };
            add_limb(m, q, r, 5, limbs, p->dress == PERSON_ARMOUR && p->stone ? color_scale(p->skin, 0.97f) : p->skin);
        }
        int old = mesh_set_detail(m, 1);
        add_ball(m, v3(ankle.x + 0.028f, ankle.y - 0.017f, ankle.z), 0.052f, 0.02f, 0.025f, limbs, 2, shoe, shoe, 0);
        mesh_set_detail(m, old);
    }

    // robe, tunic or kilt
    if (p->dress == PERSON_TOGA || p->dress == PERSON_ROBE) {
        color_t hem = p->dress == PERSON_ROBE && !p->stone ? mantle : cloth;
        ring r[7] = { { 0.015f, 0.105f, 0.122f, 0, hem }, { 0.05f, 0.1f, 0.118f, 0, hem }, { 0.051f, 0.1f, 0.118f, 0, cloth },
            { 0.25f, 0.084f, 0.103f, 0, cloth }, { 0.44f, 0.077f, 0.1f, 0, cloth }, { 0.5f, 0.073f, 0.095f, 0, cloth },
            { 0.575f, 0.06f, 0.08f, 0, cloth } };
        add_rings(m, r, 7, cloth_columns, 0.13f, shade, &b);
    } else if (p->dress == PERSON_NYMPH) {
        ring r[5] = { { 0.015f, 0.1f, 0.115f, 0, mantle }, { 0.2f, 0.08f, 0.098f, 0, mantle }, { 0.4f, 0.08f, 0.1f, 0, mantle },
            { 0.5f, 0.084f, 0.104f, 0, mantle }, { 0.53f, 0.07f, 0.09f, 0, mantle } };
        add_rings(m, r, 5, cloth_columns, 0.13f, shade, &b);
        // the rolled edge round the hips, knotted at the side
        ring e[3] = { { 0.49f, 0.086f, 0.106f, 0, mantle }, { 0.51f, 0.095f, 0.114f, 0, color_scale(mantle, 1.05f) },
            { 0.53f, 0.08f, 0.1f, 0, mantle } };
        add_rings(m, e, 3, columns, 0.03f, shade, &b);
        int old = mesh_set_detail(m, 1);
        person_drape(m, v3(0.075f, 0.52f, -0.09f), v3(0.02f, 0.52f, -0.12f), v3(0.1f, 0.2f, -0.12f), v3(0.0f, 0.18f, -0.15f), 2,
            v3(0.01f, 0, -0.012f), 0, mantle, mantle);
        mesh_set_detail(m, old);
    } else {
        float low = p->dress == PERSON_LOIN ? 0.39f : (p->dress == PERSON_ARMOUR ? 0.335f : 0.32f);
        color_t c = p->dress == PERSON_ARMOUR ? mantle : cloth;
        ring r[4] = { { low, 0.09f, 0.115f, 0, c }, { 0.43f, 0.082f, 0.108f, 0, c }, { 0.5f, 0.073f, 0.097f, 0, c },
            { 0.56f, 0.062f, 0.083f, 0, c } };
        if (p->dress == PERSON_ARMOUR && !p->coarse) {
            // a tunic shows under the straps
            ring u[2] = { { low - 0.03f, 0.084f, 0.108f, 0, cloth }, { 0.43f, 0.076f, 0.1f, 0, cloth } };
            add_rings(m, u, 2, cloth_columns, 0.08f, shade, &b);
        }
        add_rings(m, r, 4, cloth_columns, p->dress == PERSON_ARMOUR ? 0.07f : 0.11f, shade * 1.2f, &b);
    }

    // the upper body
    int veiled = p->head == HEAD_BUN || p->head == HEAD_VEIL;
    color_t chest = p->dress == PERSON_LOIN || (p->dress == PERSON_NYMPH && !veiled) ? p->skin : cloth;
    if (p->dress == PERSON_ARMOUR) {
        chest = p->stone ? cloth : p->hair;
    }
    float slim = veiled ? 0.92f : 1;
    ring t[7] = { { 0.55f, 0.06f, 0.082f * slim, 0, chest }, { 0.63f, 0.066f, 0.092f * slim, 0.004f, chest },
        { 0.7f, 0.073f, 0.108f * slim, 0.008f, chest }, { 0.755f, 0.062f, 0.12f * slim, 0.004f, chest },
        { 0.795f, 0.042f, 0.092f * slim, 0, chest }, { 0.815f, 0.03f, 0.036f, 0, p->skin }, { 0.86f, 0.027f, 0.028f, 0.004f, p->skin } };
    int folded = p->dress == PERSON_TOGA || p->dress == PERSON_ROBE || p->dress == PERSON_TUNIC ||
        (p->dress == PERSON_NYMPH && veiled);
    add_rings(m, t, 7, folded ? cloth_columns : columns, folded ? 0.08f : 0, folded ? shade * 0.75f : 0, &b);
    int old = mesh_set_detail(m, 1);
    if (p->dress == PERSON_ROBE || p->dress == PERSON_TUNIC || p->dress == PERSON_ARMOUR || p->dress == PERSON_LOIN) {
        color_t belt = p->stone ? color_scale(cloth, 0.8f) : p->trim;
        ring r[3] = { { 0.55f, 0.066f, 0.088f, 0, belt }, { 0.565f, 0.07f, 0.092f, 0, belt }, { 0.58f, 0.066f, 0.088f, 0, belt } };
        add_rings(m, r, 3, columns, 0, 0, &b);
    }
    if (!p->coarse && (p->dress == PERSON_ARMOUR || p->dress == PERSON_LOIN)) {
        // muscles of the chest and the belly
        color_t dark = color_scale(chest, 0.86f), light = color_scale(chest, 1.05f);
        for (int s = -1; s <= 1; s += 2) {
            add_ball(m, v3(0.062f, 0.712f, s * 0.046f), 0.017f, 0.032f, 0.044f, 8, 4, light, dark, &b);
            add_ball(m, v3(0.062f, 0.652f, s * 0.022f), 0.01f, 0.017f, 0.02f, 6, 3, light, dark, &b);
            add_ball(m, v3(0.059f, 0.612f, s * 0.02f), 0.009f, 0.016f, 0.018f, 6, 3, light, dark, &b);
        }
    } else if (slim < 1 && !p->coarse) {
        for (int s = -1; s <= 1; s += 2) {
            add_ball(m, v3(0.054f, 0.7f, s * 0.04f), 0.028f, 0.034f, 0.036f, 8, 4, chest, color_scale(chest, 0.88f), &b);
        }
    }
    mesh_set_detail(m, old);

    // of a very small one only the body and a plain head are seen from afar
    const int fine = m->detail;
    if (p->coarse) {
        if (p->head != HEAD_NONE) {
            add_ball(m, v3(0, 0.905f, 0), 0.054f, 0.068f, 0.05f, 5, 4, p->hair, p->skin, &b);
        }
        mesh_set_detail(m, 1);
    }

    // arms
    vec3 hand[2] = { p->hand_l, p->hand_r };
    for (int s = 0; s < 2; s++) {
        float side = s ? 1.0f : -1.0f;
        vec3 shoulder = v3(0, SHOULDER_Y, side * 0.112f * slim), to = hand[s];
        vec3 elbow = bend_joint(shoulder, &to, UPPER_ARM, FOREARM, v3(-0.5f, -0.45f, side * 0.75f));
        vec3 q[5] = { v3_add(shoulder, v3(0, 0.012f, side * -0.012f)), shoulder, v3_lerp(shoulder, elbow, 0.5f), elbow, to };
        for (int i = 0; i < 5; i++) {
            q[i] = leaned(&b, q[i]);
        }
        hand[s] = q[4];
        color_t sleeve = folded ? cloth : p->skin;
        const float r1[3] = { 0.026f, folded ? 0.04f : 0.036f, folded ? 0.042f : 0.031f };
        add_limb(m, q, r1, 3, limbs, sleeve);
        const float r2[3] = { 0.03f, 0.024f, 0.016f };
        add_limb(m, &q[2], r2, 3, limbs, p->skin);
        old = mesh_set_detail(m, 1);
        add_ball(m, q[4], 0.022f, 0.024f, 0.019f, limbs, 2, p->skin, color_scale(p->skin, 0.9f), 0);
        if (p->dress == PERSON_ARMOUR && !p->coarse) {
            add_ball(m, v3(0, SHOULDER_Y, side * 0.112f), 0.05f, 0.04f, 0.036f, 7, 3, chest, color_scale(chest, 0.8f), &b);
        }
        mesh_set_detail(m, old);
    }

    // the toga: a thick roll from the left shoulder across the chest, its end hanging over the left arm
    if (p->dress == PERSON_TOGA) {
        surface s;
        s.rows = 5;
        s.columns = cloth_columns;
        s.closed = 1;
        static const float UP[5] = { -0.075f, -0.05f, 0.0f, 0.04f, 0.05f }, OUT[5] = { 0.004f, 0.018f, 0.024f, 0.014f, 0.0f };
        for (int i = 0; i < 5; i++) {
            for (int j = 0; j < s.columns; j++) {
                float a = 2 * PI_F * j / s.columns, sa = sinf(a);
                float width = 0.108f - 0.008f * sa;
                s.p[i][j] = leaned(&b, v3((0.076f + OUT[i]) * cosf(a), 0.655f - 0.125f * sa + UP[i], (width + OUT[i]) * sa));
                s.c[i][j] = color_scale(mantle, (i & 1) ? 1.06f : 1 - shade);
            }
        }
        add_surface(m, &s, 0);
        old = mesh_set_detail(m, 1);
        vec3 l = hand[0];
        person_drape(m, v3(l.x - 0.01f, l.y + 0.025f, l.z + 0.03f), v3(l.x - 0.09f, l.y + 0.04f, l.z - 0.02f),
            v3(l.x + 0.01f, 0.18f, l.z + 0.05f), v3(l.x - 0.1f, 0.14f, l.z - 0.01f), 3, v3(0.006f, 0, -0.014f), 0, mantle,
            mantle);
        mesh_set_detail(m, old);
    }
    if (p->cape) {
        vec3 a = leaned(&b, v3(-0.045f, 0.79f, 0.1f)), c = leaned(&b, v3(-0.045f, 0.79f, -0.1f));
        person_drape(m, a, c, v3(-0.13f, 0.16f, 0.14f), v3(-0.13f, 0.16f, -0.14f), 5, v3(-0.018f, 0, 0), 0, p->trim,
            color_scale(p->trim, 0.92f));
    }
    if (p->head != HEAD_NONE) {
        add_head(m, p, &b);
    }
    mesh_set_detail(m, fine);

    // stand it where it belongs
    const float bulk = p->bulk > 0 ? p->bulk : 1;
    person_joints joints = { hand[1], hand[0], leaned(&b, v3(0, 0.905f, 0)) };
    joints.hand_r.x *= bulk;
    joints.hand_r.z *= bulk;
    joints.hand_l.x *= bulk;
    joints.hand_l.z *= bulk;
    float sn = sinf(heading), cs = cosf(heading);
    for (int i = first; i < m->count; i++) {
        vec3 q = person_point(x, y, z, h, heading, v3(m->v[i].x * bulk, m->v[i].y, m->v[i].z * bulk)), n = m->vertex_normals[i];
        m->v[i].x = q.x;
        m->v[i].y = q.y;
        m->v[i].z = q.z;
        m->vertex_normals[i] = v3(n.x * sn - n.z * cs, n.y, n.x * cs + n.z * sn);
    }
    for (int i = first_triangle; i < m->count / 3; i++) {
        const r3d_vertex *v = &m->v[i * 3];
        vec3 a = v3(v[0].x, v[0].y, v[0].z), c = v3(v[1].x, v[1].y, v[1].z), d = v3(v[2].x, v[2].y, v[2].z);
        m->normals[i] = v3_normalize(v3_cross(v3_sub(c, a), v3_sub(d, a)));
    }
    joints.hand_r = person_point(x, y, z, h, heading, joints.hand_r);
    joints.hand_l = person_point(x, y, z, h, heading, joints.hand_l);
    joints.head = person_point(x, y, z, h, heading, joints.head);
    return joints;
}

// ---------------------------------------------------------------------------------------------
// Things they hold

void person_sword(mesh *m, vec3 hand, vec3 dir, float length, color_t blade, color_t guard)
{
    dir = v3_normalize(dir);
    vec3 side = v3_cross(dir, fabsf(dir.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0));
    side = v3_normalize(side);
    vec3 flat = v3_cross(dir, side);
    vec3 root = v3_add(hand, v3_scale(dir, length * 0.12f)), tip = v3_add(hand, v3_scale(dir, length));
    vec3 neck = v3_add(hand, v3_scale(dir, length * 0.85f));
    vec3 w = v3_scale(side, length * 0.055f), t = v3_scale(flat, length * 0.018f);
    vec3 inside = v3_lerp(root, tip, 0.5f);
    for (int s = -1; s <= 1; s += 2) {
        for (int u = -1; u <= 1; u += 2) {
            vec3 e0 = v3_add(root, v3_scale(w, (float) s)), e1 = v3_add(neck, v3_scale(w, (float) s));
            vec3 r0 = v3_add(root, v3_scale(t, (float) u)), r1 = v3_add(neck, v3_scale(t, (float) u));
            color_t c = color_scale(blade, u > 0 ? 1.0f : 0.88f);
            mesh_quad_out(m, e0, e1, r1, r0, inside, c);
            mesh_tri_out(m, e1, tip, r1, inside, c);
        }
    }
    const vec3 g[2] = { v3_sub(root, v3_scale(side, length * 0.14f)), v3_add(root, v3_scale(side, length * 0.14f)) };
    const vec3 grip[2] = { v3_sub(hand, v3_scale(dir, length * 0.12f)), root };
    const float r[2] = { length * 0.028f, length * 0.028f };
    add_limb(m, g, r, 2, 4, guard);
    add_limb(m, grip, r, 2, 4, guard);
}

void person_shield(mesh *m, vec3 center, vec3 out, float half_width, float half_height, int square, color_t face,
    color_t rim, color_t boss)
{
    out = v3_normalize(out);
    vec3 up = v3_normalize(v3_sub(v3(0, 1, 0), v3_scale(out, out.y)));
    vec3 across = v3_cross(up, out);
    surface s;
    if (square) {
        // a half round scutum with a rim, a spine and a boss
        s.rows = 5;
        s.columns = 7;
        s.closed = 0;
        for (int i = 0; i < 5; i++) {
            static const float V[5] = { -1, -0.84f, 0, 0.84f, 1 };
            for (int j = 0; j < 7; j++) {
                float u = 1 - j / 3.0f;
                float deep = half_width * 0.55f * (1 - u * u);
                s.p[i][j] = v3_add(center, v3_add(v3_scale(across, -u * half_width), v3_add(v3_scale(up, V[i] * half_height),
                    v3_scale(out, deep))));
                s.c[i][j] = i == 0 || i == 4 || j == 0 || j == 6 ? rim : (j == 3 ? color_mix(face, boss, 0.6f) : face);
            }
        }
        add_surface(m, &s, 1);
        center = v3_add(center, v3_scale(out, half_width * 0.55f));
    } else {
        // from the middle outwards
        s.rows = 5;
        s.columns = 14;
        s.closed = 1;
        static const float R[5] = { 1.0f, 0.86f, 0.84f, 0.45f, 0.03f }, D[5] = { 0, 0.1f, 0.1f, 0.26f, 0.34f };
        for (int i = 0; i < 5; i++) {
            for (int j = 0; j < s.columns; j++) {
                float a = -2 * PI_F * j / s.columns;
                s.p[i][j] = v3_add(center, v3_add(v3_scale(across, R[i] * half_width * cosf(a)),
                    v3_add(v3_scale(up, R[i] * half_height * sinf(a)), v3_scale(out, D[i] * half_width))));
                s.c[i][j] = i < 2 ? rim : color_scale(face, (j & 1) && i == 3 ? 0.85f : 1);
            }
        }
        add_surface(m, &s, 1);
        center = v3_add(center, v3_scale(out, half_width * 0.32f));
    }
    float b = half_width * 0.24f;
    add_ball(m, center, b, b, b, 7, 3, boss, color_scale(boss, 0.85f), 0);
}

void person_tube(mesh *m, const vec3 *points, const float *radii, int count, int columns, color_t color)
{
    add_limb(m, points, radii, count > MAX_ROWS ? MAX_ROWS : count, columns, color);
}

void person_ball(mesh *m, vec3 center, float rx, float ry, float rz, int columns, int rows, color_t top, color_t bottom)
{
    add_ball(m, center, rx, ry, rz, columns, rows, top, bottom, 0);
}

static int key_at(int count, float t, float *ease)
{
    t = (t - floorf(t)) * count;
    int i = (int) t;
    float f = t - i;
    *ease = f * f * (3 - 2 * f);
    return i % count;
}

vec3 person_key(const vec3 *keys, int count, float t)
{
    float f;
    int i = key_at(count, t, &f);
    return v3_lerp(keys[i], keys[(i + 1) % count], f);
}

float person_key1(const float *keys, int count, float t)
{
    float f;
    int i = key_at(count, t, &f);
    return keys[i] + (keys[(i + 1) % count] - keys[i]) * f;
}

void person_spectator(mesh *m, float x, float y, float z, float h, float heading, color_t cloth, float cheer)
{
    static const color_t HAIR[4] = { 0x4a3222, 0x2a1c14, 0x7a5a30, 0x5a3a26 };
    const color_t hair = HAIR[(int) (fabsf(x * 37 + z * 91)) & 3], skin = 0xd7a27a;
    // seated: the knees in front, the body, the head
int old = mesh_set_detail(m, 1); // too small to be seen from afar
#define SP(f, u, s) person_point(x, y, z, h, heading, v3(f, u, s))
    const vec3 body[3] = { SP(0, 0, 0), SP(0, 0.28f, 0), SP(0, 0.62f, 0) };
    const float br[3] = { h * 0.19f, h * 0.2f, h * 0.15f };
    add_limb(m, body, br, 3, 5, cloth);
    const vec3 legs[2] = { SP(0.05f, 0.16f, 0), SP(0.32f, 0.08f, 0) };
    const float lr[2] = { h * 0.17f, h * 0.12f };
    add_limb(m, legs, lr, 2, 4, color_scale(cloth, 0.9f));
    vec3 head = SP(0.01f, 0.8f, 0);
    add_ball(m, head, h * 0.12f, h * 0.15f, h * 0.12f, 5, 3, hair, skin, 0);
    for (int s = -1; s <= 1; s += 2) {
        const vec3 arm[2] = { SP(0, 0.58f, s * 0.15f), SP(0.2f - 0.12f * cheer, 0.36f + 0.72f * cheer, s * (0.16f + 0.12f * cheer)) };
        const float ar[2] = { h * 0.055f, h * 0.045f };
        add_limb(m, arm, ar, 2, 3, skin);
    }
    mesh_set_detail(m, old);
#undef SP
}

void person_idler(mesh *m, float x, float y, float z, float h, float heading, color_t cloth)
{
    const color_t hair = ((int) fabsf(x * 13 + z * 7) & 1) ? 0x4a3020 : 0x6a4a2a, skin = 0xd7a27a;
#define IP(f, u, s) person_point(x, y, z, h, heading, v3(f, u, s))
    const vec3 body[4] = { IP(0, 0.02f, 0), IP(-0.02f, 0.12f, 0), IP(0.02f, 0.26f, 0), IP(0.05f, 0.36f, 0) };
    const float br[4] = { h * 0.1f, h * 0.105f, h * 0.1f, h * 0.05f };
    add_limb(m, body, br, 4, 7, cloth);
    add_ball(m, IP(0.08f, 0.45f, 0), h * 0.06f, h * 0.075f, h * 0.06f, 7, 5, hair, skin, 0);
    for (int s = -1; s <= 1; s += 2) {
        const float up = s > 0 ? 0.24f : 0.17f; // one knee higher than the other
        const vec3 leg[4] = { IP(0.02f, 0.06f, s * 0.06f), IP(0.24f, up, s * 0.08f), IP(0.3f, 0.04f, s * 0.07f), IP(0.37f, 0.02f, s * 0.07f) };
        const float lr[4] = { h * 0.055f, h * 0.045f, h * 0.03f, h * 0.022f };
        add_limb(m, leg, lr, 4, 6, skin);
        const vec3 arm[3] = { IP(0.03f, 0.32f, s * 0.1f), IP(0.1f, 0.2f, s * 0.14f), IP(0.24f, up + 0.03f, s * 0.05f) };
        const float ar[3] = { h * 0.034f, h * 0.028f, h * 0.022f };
        add_limb(m, arm, ar, 3, 5, skin);
    }
#undef IP
}
