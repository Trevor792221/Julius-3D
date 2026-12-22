// Statues of marble, modelled as solid forms that flow into each other

#include "models_statues.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FORMS 96

typedef enum {
    FORM_BALL,  // ellipsoid: middle and half sizes
    FORM_LIMB,  // from a to b, ra thick at the one and rb at the other end
    FORM_BLOCK  // block with round edges: middle and half sizes
} form_kind;

typedef struct {
    vec3 at;        // where its origin is
    vec3 x, y, z;   // its axes
    vec3 size;      // how much it is stretched along them
    float least;
} form_frame;

typedef struct {
    form_kind kind;
    int frame;
    int cut;        // taken away instead of added
    vec3 a, b;
    float ra, rb;
    float blend;    // how wide it flows into what was there before it
    vec3 side;      // only what lies on the inner side of this plane is there (0, 0, 0 = all)
    float edge;
    float depth;    // of folds
    vec3 wave;      // folds across this direction ...
    float round;    // ... or this many round the upright axis through its middle
} form;

typedef struct {
    form list[MAX_FORMS];
    form_frame frames[4];
    int count, frame_count, frame;
} sculpture;

typedef struct {
    vec3 *p, *n;
    float *shade;
    int *corner;    // 3 per triangle
    int points, triangles;
    int point_room, triangle_room;
} surface;

/** A figure as it is seen from near, and a plain core just inside that, which is all there is of it far away */
typedef struct {
    surface fine, core;
} skin;

static skin skins[STATUE_COUNT];

// ---------------------------------------------------------------------------------------------
// Forms

static int add_frame(sculpture *s, vec3 at, float scale, float flat, float yaw, float nod)
{
    form_frame *f = &s->frames[s->frame_count];
    const float c = cosf(yaw), n = sinf(yaw), cn = cosf(nod), sn = sinf(nod);
    f->at = at;
    f->x = v3(c, 0, -n);
    f->y = v3(n * sn, cn, c * sn);
    f->z = v3(n * cn, -sn, c * cn);
    f->size = v3(scale, scale, scale * flat);
    f->least = scale * fminf(1, flat);
    s->frame = s->frame_count;
    return s->frame_count++;
}

static form *add_form(sculpture *s, form_kind kind, vec3 a, vec3 b, float ra, float rb, float blend)
{
    form *f = &s->list[s->count < MAX_FORMS - 1 ? s->count++ : s->count];
    memset(f, 0, sizeof(form));
    f->kind = kind;
    f->frame = s->frame;
    f->a = a;
    f->b = b;
    f->ra = ra;
    f->rb = rb;
    f->blend = blend;
    return f;
}

static form *ball(sculpture *s, float x, float y, float z, float rx, float ry, float rz, float blend)
{
    return add_form(s, FORM_BALL, v3(x, y, z), v3(rx, ry, rz), 0, 0, blend);
}

static form *limb(sculpture *s, vec3 a, vec3 b, float ra, float rb, float blend)
{
    return add_form(s, FORM_LIMB, a, b, ra, rb, blend);
}

static form *block(sculpture *s, vec3 middle, vec3 half, float round, float blend)
{
    return add_form(s, FORM_BLOCK, middle, half, round, 0, blend);
}

static void folds(form *f, float depth, vec3 wave)
{
    f->depth = depth;
    f->wave = wave;
}

static void folds_round(form *f, float depth, float count)
{
    f->depth = depth;
    f->round = count / 2;
}

/** Only the part where x * nx + y * ny + z * nz < edge is there */
static void only(form *f, float nx, float ny, float nz, float edge)
{
    const float len = sqrtf(nx * nx + ny * ny + nz * nz);
    f->side = v3(nx / len, ny / len, nz / len);
    f->edge = edge / len;
}

static float form_distance(const form *f, vec3 p)
{
    float d;
    if (f->kind == FORM_BALL) {
        const vec3 q = v3_sub(p, f->a), u = v3(q.x / f->b.x, q.y / f->b.y, q.z / f->b.z);
        const vec3 w = v3(u.x / f->b.x, u.y / f->b.y, u.z / f->b.z);
        const float k0 = sqrtf(v3_dot(u, u)), k1 = sqrtf(v3_dot(w, w));
        d = k1 > 1e-6f ? k0 * (k0 - 1) / k1 : -fminf(f->b.x, fminf(f->b.y, f->b.z));
    } else if (f->kind == FORM_LIMB) {
        const vec3 ab = v3_sub(f->b, f->a), ap = v3_sub(p, f->a);
        float t = v3_dot(ap, ab) / fmaxf(1e-9f, v3_dot(ab, ab));
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        const vec3 q = v3_sub(ap, v3_scale(ab, t));
        d = sqrtf(v3_dot(q, q)) - (f->ra + (f->rb - f->ra) * t);
    } else {
        const vec3 q = v3_sub(p, f->a);
        const vec3 o = v3(fabsf(q.x) - f->b.x + f->ra, fabsf(q.y) - f->b.y + f->ra, fabsf(q.z) - f->b.z + f->ra);
        const vec3 e = v3(fmaxf(o.x, 0), fmaxf(o.y, 0), fmaxf(o.z, 0));
        d = sqrtf(v3_dot(e, e)) + fminf(fmaxf(o.x, fmaxf(o.y, o.z)), 0) - f->ra;
    }
    if (f->depth > 0 && d < 6 * f->depth) {
        // round ridges with sharp valleys between them that wander a little
        float t;
        if (f->round > 0) {
            t = f->round * atan2f(p.x - f->a.x, p.z - f->a.z) + 0.5f * sinf(9 * p.y + 3 * p.x);
        } else {
            t = v3_dot(p, f->wave) + 0.7f * sinf(11 * p.y + 7 * p.x + 5 * p.z);
        }
        d -= f->depth * (fabsf(sinf(t)) - 0.6f);
    }
    if (f->side.x != 0 || f->side.y != 0 || f->side.z != 0) {
        d = fmaxf(d, v3_dot(p, f->side) - f->edge);
    }
    return d;
}

static float distance_to(const sculpture *s, vec3 p)
{
    vec3 local[4];
    for (int i = 0; i < s->frame_count; i++) {
        const form_frame *f = &s->frames[i];
        const vec3 q = v3_sub(p, f->at);
        local[i] = v3(v3_dot(q, f->x) / f->size.x, v3_dot(q, f->y) / f->size.y, v3_dot(q, f->z) / f->size.z);
    }
    float d = 1e9f;
    for (int i = 0; i < s->count; i++) {
        const form *f = &s->list[i];
        const float scale = s->frames[f->frame].least, k = f->blend * scale;
        float e = form_distance(f, local[f->frame]) * scale;
        if (f->cut) {
            const float h = fmaxf(k - fabsf(d + e), 0) / fmaxf(k, 1e-6f);
            d = fmaxf(d, -e) + h * h * k * 0.25f;
        } else {
            const float h = fmaxf(k - fabsf(d - e), 0) / fmaxf(k, 1e-6f);
            d = fminf(d, e) - h * h * k * 0.25f;
        }
    }
    return d;
}

// ---------------------------------------------------------------------------------------------
// The skin of the forms

static int add_point(surface *k, vec3 p, vec3 n, float shade)
{
    if (k->points == k->point_room) {
        const int room = k->point_room ? k->point_room * 2 : 2048;
        vec3 *pp = realloc(k->p, room * sizeof(vec3));
        k->p = pp ? pp : k->p;
        vec3 *nn = realloc(k->n, room * sizeof(vec3));
        k->n = nn ? nn : k->n;
        float *ss = realloc(k->shade, room * sizeof(float));
        k->shade = ss ? ss : k->shade;
        if (!pp || !nn || !ss) {
            return -1;
        }
        k->point_room = room;
    }
    k->p[k->points] = p;
    k->n[k->points] = n;
    k->shade[k->points] = shade;
    return k->points++;
}

static void add_corner_triangle(surface *k, int a, int b, int c)
{
    if (a < 0 || b < 0 || c < 0) {
        return;
    }
    if (k->triangles == k->triangle_room) {
        const int room = k->triangle_room ? k->triangle_room * 2 : 4096;
        int *grown = realloc(k->corner, room * 3 * sizeof(int));
        if (!grown) {
            return;
        }
        k->corner = grown;
        k->triangle_room = room;
    }
    int *t = &k->corner[3 * k->triangles++];
    t[0] = a;
    t[1] = b;
    t[2] = c;
}

/** Takes the skin off a sculpture between two corners, with cells of the given size, `inset` below its surface */
static void take_surface(surface *k, const sculpture *s, vec3 low, vec3 high, float cell, float inset)
{
    const int nx = (int) ((high.x - low.x) / cell) + 2, ny = (int) ((high.y - low.y) / cell) + 2, nz = (int) ((high.z - low.z) / cell) + 2;
    float *field = malloc((size_t) nx * ny * nz * sizeof(float));
    int *cells = malloc((size_t) nx * ny * nz * sizeof(int));
    if (!field || !cells) {
        free(field);
        free(cells);
        return;
    }
#define AT(x, y, z) (((y) * nz + (z)) * nx + (x))
#define SPOT(i, j, k) v3_add(low, v3(cell * (i), cell * (j), cell * (k)))
    enum { BLOCK = 4 };
    for (int by = 0; by < ny; by += BLOCK) {
        for (int bz = 0; bz < nz; bz += BLOCK) {
            for (int bx = 0; bx < nx; bx += BLOCK) {
                // nothing to look for far from the skin
                const float middle = distance_to(s, SPOT(bx + 1.5f, by + 1.5f, bz + 1.5f)) + inset;
                const int far = fabsf(middle) > 5.5f * cell;
                for (int y = by; y < by + BLOCK && y < ny; y++) {
                    for (int z = bz; z < bz + BLOCK && z < nz; z++) {
                        for (int x = bx; x < bx + BLOCK && x < nx; x++) {
                            field[AT(x, y, z)] = far ? middle : distance_to(s, SPOT(x, y, z)) + inset;
                        }
                    }
                }
            }
        }
    }
    static const int EDGE[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
    const float e = cell * 0.4f, near = cell * 2.5f, wide = cell * 7;
    for (int y = 0; y + 1 < ny; y++) {
        for (int z = 0; z + 1 < nz; z++) {
            for (int x = 0; x + 1 < nx; x++) {
                float d[8];
                int inside = 0;
                for (int i = 0; i < 8; i++) {
                    d[i] = field[AT(x + (i & 1), y + ((i >> 1) & 1), z + (i >> 2))];
                    inside += d[i] < 0;
                }
                cells[AT(x, y, z)] = -1;
                if (inside == 0 || inside == 8) {
                    continue;
                }
                vec3 sum = v3(0, 0, 0);
                int crossings = 0;
                for (int i = 0; i < 12; i++) {
                    const int a = EDGE[i][0], b = EDGE[i][1];
                    if ((d[a] < 0) != (d[b] < 0)) {
                        const float t = d[a] / (d[a] - d[b]);
                        sum = v3_add(sum, v3_lerp(v3((float) (a & 1), (float) ((a >> 1) & 1), (float) (a >> 2)), v3((float) (b & 1), (float) ((b >> 1) & 1), (float) (b >> 2)), t));
                        crossings++;
                    }
                }
                sum = v3_scale(sum, 1.0f / crossings);
                vec3 p = SPOT(x + sum.x, y + sum.y, z + sum.z);
                vec3 n = v3(0, 0, 0);
                for (int i = 0; i < 4; i++) {
                    const vec3 o = v3(i == 0 || i == 3 ? 1.0f : -1.0f, i == 2 || i == 3 ? 1.0f : -1.0f, i == 1 || i == 3 ? 1.0f : -1.0f);
                    n = v3_add(n, v3_scale(o, distance_to(s, v3_add(p, v3_scale(o, e)))));
                }
                n = v3_normalize(n);
                // hollows are darker
                const float a = distance_to(s, v3_add(p, v3_scale(n, near))) / near, b = distance_to(s, v3_add(p, v3_scale(n, wide))) / wide;
                const float open = 0.5f * fminf(1, fmaxf(0, a)) + 0.5f * fminf(1, fmaxf(0, b));
                cells[AT(x, y, z)] = add_point(k, p, n, 0.26f + 0.80f * open);
            }
        }
    }
    for (int y = 1; y + 1 < ny; y++) {
        for (int z = 1; z + 1 < nz; z++) {
            for (int x = 1; x + 1 < nx; x++) {
                const int in = field[AT(x, y, z)] < 0;
                const int next[3] = { field[AT(x + 1, y, z)] < 0, field[AT(x, y + 1, z)] < 0, field[AT(x, y, z + 1)] < 0 };
                const int quad[3][4] = { { AT(x, y - 1, z - 1), AT(x, y, z - 1), AT(x, y, z), AT(x, y - 1, z) },
                    { AT(x - 1, y, z - 1), AT(x - 1, y, z), AT(x, y, z), AT(x, y, z - 1) }, { AT(x - 1, y - 1, z), AT(x, y - 1, z), AT(x, y, z), AT(x - 1, y, z) } };
                for (int i = 0; i < 3; i++) {
                    if (in == next[i]) {
                        continue;
                    }
                    const int q0 = cells[quad[i][0]], q1 = cells[quad[i][in ? 1 : 3]], q2 = cells[quad[i][2]], q3 = cells[quad[i][in ? 3 : 1]];
                    add_corner_triangle(k, q0, q1, q2);
                    add_corner_triangle(k, q0, q2, q3);
                }
            }
        }
    }
#undef AT
#undef SPOT
    free(field);
    free(cells);
}

static void take_skin(skin *k, const sculpture *s, vec3 low, vec3 high, float cell)
{
    take_surface(&k->fine, s, low, high, cell, 0);
    take_surface(&k->core, s, low, high, cell * 2.3f, cell * 0.6f);
}

// ---------------------------------------------------------------------------------------------
// Parts of people

typedef enum {
    HAIR_SWEPT, // combed back from a high forehead, long in the neck
    HAIR_SHORT,
    HELMET,
    HELMET_CREST,
    HAIR_NONE
} hair_style;

/** Head with the chin at the origin of the current frame and the crown at 1, the ears at x = +-0.34 */
static void head(sculpture *s, hair_style hair, int beard)
{
    ball(s, 0, 0.66f, -0.04f, 0.325f, 0.34f, 0.41f, 0.02f);
    ball(s, 0, 0.36f, 0.12f, 0.245f, 0.34f, 0.255f, 0.14f);
    ball(s, 0, 0.08f, 0.27f, 0.105f, 0.085f, 0.10f, 0.12f);
    for (int k = -1; k <= 1; k += 2) {
        // jaw, cheekbones, brows
        limb(s, v3(k * 0.22f, 0.30f, 0.0f), v3(k * 0.10f, 0.09f, 0.22f), 0.07f, 0.06f, 0.10f);
        ball(s, k * 0.165f, 0.41f, 0.235f, 0.09f, 0.075f, 0.10f, 0.10f);
        limb(s, v3(k * 0.035f, 0.575f, 0.375f), v3(k * 0.21f, 0.585f, 0.25f), 0.045f, 0.035f, 0.07f);
    }
    limb(s, v3(0, 0.565f, 0.375f), v3(0, 0.392f, 0.462f), 0.030f, 0.036f, 0.05f);
    for (int k = -1; k <= 1; k += 2) {
        form *f = ball(s, k * 0.12f, 0.495f, 0.40f, 0.085f, 0.055f, 0.09f, 0.05f);
        f->cut = 1;
    }
    for (int k = -1; k <= 1; k += 2) {
        ball(s, k * 0.118f, 0.495f, 0.285f, 0.068f, 0.05f, 0.062f, 0.012f);
        ball(s, k * 0.118f, 0.492f, 0.352f, 0.018f, 0.020f, 0.022f, 0.008f)->cut = 1;
        limb(s, v3(k * 0.055f, 0.525f, 0.352f), v3(k * 0.185f, 0.52f, 0.30f), 0.018f, 0.016f, 0.02f);
        ball(s, k * 0.036f, 0.376f, 0.415f, 0.028f, 0.025f, 0.036f, 0.025f);
        ball(s, k * 0.33f, 0.47f, -0.03f, 0.035f, 0.11f, 0.07f, 0.03f);
    }
    // lips, with the line of the mouth cut between them
    ball(s, 0, 0.272f, 0.365f, 0.09f, 0.032f, 0.045f, 0.04f);
    ball(s, 0, 0.205f, 0.355f, 0.075f, 0.032f, 0.045f, 0.04f);
    limb(s, v3(-0.085f, 0.236f, 0.375f), v3(0.085f, 0.236f, 0.375f), 0.014f, 0.014f, 0.03f)->cut = 1;
    limb(s, v3(0, 0.22f, -0.10f), v3(0, -0.36f, -0.12f), 0.195f, 0.215f, 0.08f);
    if (beard) {
        form *f = ball(s, 0, 0.12f, 0.17f, 0.23f, 0.22f, 0.21f, 0.05f);
        folds(f, 0.03f, v3(27, 0, 14));
        only(f, 0, 0.8f, 0.6f, 0.36f);
        f = ball(s, 0, 0.31f, 0.36f, 0.12f, 0.028f, 0.055f, 0.03f);
        folds(f, 0.012f, v3(45, 0, 0));
    }
    if (hair == HAIR_SWEPT || hair == HAIR_SHORT) {
        form *f = ball(s, 0, 0.63f, -0.115f, 0.375f, 0.385f, 0.41f, 0.025f);
        folds_round(f, 0.030f, 26);
        only(f, 0, -0.53f, 0.85f, -0.195f);
        for (int i = -3; i <= 3; i++) {
            // locks along the hairline
            const float a = i * 0.30f;
            limb(s, v3(0.21f * sinf(a), 0.965f - 0.02f * i * i * 0.5f, 0.12f * cosf(a)), v3(0.335f * sinf(a), 0.875f - 0.026f * i * i, 0.305f * cosf(a) - 0.02f), 0.045f, 0.034f, 0.03f);
        }
        if (hair == HAIR_SWEPT) {
            form *f = ball(s, 0, 0.22f, -0.235f, 0.30f, 0.40f, 0.215f, 0.06f);
            folds_round(f, 0.030f, 22);
            only(f, 0, -0.35f, 0.94f, -0.20f);
            for (int i = -3; i <= 3; i++) {
                // ends of the locks, curling outwards
                const float a = i * 0.42f, dx = sinf(a), dz = -cosf(a);
                limb(s, v3(0.25f * dx, 0.06f, -0.16f + 0.21f * dz), v3(0.295f * dx, -0.13f - 0.03f * (i & 1), -0.18f + 0.25f * dz), 0.070f, 0.042f, 0.05f);
            }
        }
    } else if (hair == HELMET || hair == HELMET_CREST) {
        form *f = ball(s, 0, 0.66f, -0.05f, 0.40f, 0.41f, 0.48f, 0.01f);
        only(f, 0, -1, 0.28f, -0.52f);
        // rim, guard of the neck, cheek pieces
        f = ball(s, 0, 0.60f, -0.02f, 0.425f, 0.05f, 0.51f, 0.03f);
        f = ball(s, 0, 0.30f, -0.42f, 0.33f, 0.05f, 0.17f, 0.05f);
        limb(s, v3(0, 0.55f, -0.46f), v3(0, 0.32f, -0.44f), 0.09f, 0.10f, 0.10f);
        for (int k = -1; k <= 1; k += 2) {
            ball(s, k * 0.285f, 0.34f, 0.08f, 0.045f, 0.24f, 0.15f, 0.03f);
        }
        if (hair == HELMET_CREST) {
            f = ball(s, 0, 0.98f, -0.10f, 0.095f, 0.36f, 0.56f, 0.02f);
            folds(f, 0.022f, v3(0, 10, 22));
        }
    }
}

static void bust(void)
{
    skin *k = &skins[STATUE_BUST];
    static sculpture s;
    memset(&s, 0, sizeof(s));
    // the head turned to its right and bent a little
    add_frame(&s, v3(-0.006f, 0.268f, 0.030f), 0.335f, 1, -0.42f, 0.10f);
    head(&s, HAIR_SWEPT, 0);
    take_skin(k, &s, v3(-0.20f, 0.225f, -0.19f), v3(0.20f, 0.65f, 0.24f), 0.0098f);
    memset(&s, 0, sizeof(s));
    add_frame(&s, v3(0, 0, 0), 1, 1, 0, 0);
    limb(&s, v3(-0.003f, 0.36f, -0.005f), v3(0, 0.22f, -0.020f), 0.064f, 0.076f, 0.02f);
    form *f = ball(&s, 0, 0.130f, -0.012f, 0.215f, 0.120f, 0.105f, 0.07f);
    for (int i = -1; i <= 1; i += 2) {
        ball(&s, i * 0.170f, 0.145f, -0.012f, 0.082f, 0.085f, 0.085f, 0.07f);
        limb(&s, v3(i * 0.045f, 0.285f, -0.03f), v3(i * 0.165f, 0.205f, -0.02f), 0.040f, 0.032f, 0.07f);
        ball(&s, i * 0.072f, 0.145f, 0.055f, 0.085f, 0.060f, 0.050f, 0.05f);
        limb(&s, v3(i * 0.022f, 0.232f, 0.055f), v3(i * 0.13f, 0.228f, 0.035f), 0.014f, 0.014f, 0.05f);
    }
    // the cloak over the left shoulder and under the right arm, with a thick roll along its edge
    f = ball(&s, 0.012f, 0.128f, -0.008f, 0.238f, 0.140f, 0.132f, 0.012f);
    folds(f, 0.013f, v3(-34, 50, 0));
    only(f, -0.75f, 0.9f, 0, 0.165f);
    f = ball(&s, 0.150f, 0.165f, -0.012f, 0.112f, 0.098f, 0.110f, 0.03f);
    folds(f, 0.011f, v3(48, 26, 0));
    const vec3 roll[5] = { v3(-0.205f, 0.075f, 0.030f), v3(-0.105f, 0.110f, 0.098f), v3(0.0f, 0.178f, 0.100f), v3(0.075f, 0.246f, 0.048f), v3(0.105f, 0.262f, -0.045f) };
    for (int i = 0; i < 4; i++) {
        f = limb(&s, roll[i], roll[i + 1], 0.024f, 0.024f, 0.022f);
        folds(f, 0.008f, v3(60, 95, 40));
    }
    // cut off below the breast in a curve
    f = ball(&s, 0, -0.17f, 0, 0.90f, 0.255f, 0.70f, 0.006f);
    f->cut = 1;
    take_skin(k, &s, v3(-0.29f, 0.0f, -0.18f), v3(0.29f, 0.335f, 0.18f), 0.0135f);
}

static void seated(void)
{
    skin *k = &skins[STATUE_SEATED];
    static sculpture s;
    memset(&s, 0, sizeof(s));
    add_frame(&s, v3(-0.004f, 0.402f, -0.010f), 0.118f, 1, -0.30f, 0.16f);
    head(&s, HAIR_SHORT, 1);
    take_skin(k, &s, v3(-0.075f, 0.380f, -0.085f), v3(0.075f, 0.535f, 0.085f), 0.0062f);
    memset(&s, 0, sizeof(s));
    add_frame(&s, v3(0, 0, 0), 1, 1, 0, 0);
    // the block he sits on, with a moulding
    block(&s, v3(0, 0.080f, -0.055f), v3(0.090f, 0.080f, 0.075f), 0.006f, 0.004f);
    block(&s, v3(0, 0.152f, -0.055f), v3(0.100f, 0.011f, 0.085f), 0.006f, 0.004f);
    // body
    ball(&s, 0, 0.200f, -0.045f, 0.074f, 0.048f, 0.060f, 0.004f);
    ball(&s, 0, 0.262f, -0.040f, 0.056f, 0.080f, 0.042f, 0.04f);
    ball(&s, 0, 0.322f, -0.028f, 0.070f, 0.052f, 0.046f, 0.04f);
    limb(&s, v3(0, 0.355f, -0.028f), v3(-0.003f, 0.425f, -0.016f), 0.030f, 0.024f, 0.03f);
    for (int i = -1; i <= 1; i += 2) {
        ball(&s, i * 0.072f, 0.345f, -0.032f, 0.030f, 0.030f, 0.030f, 0.03f);
        ball(&s, i * 0.030f, 0.330f, 0.010f, 0.032f, 0.022f, 0.014f, 0.018f);
        limb(&s, v3(i * 0.040f, 0.200f, -0.02f), v3(i * 0.056f, 0.205f, 0.098f), 0.040f, 0.031f, 0.02f);
    }
    // the bare left shin, foot forward; the right one under cloth, drawn back a little
    limb(&s, v3(0.056f, 0.200f, 0.100f), v3(0.052f, 0.110f, 0.104f), 0.029f, 0.024f, 0.02f);
    limb(&s, v3(0.052f, 0.110f, 0.104f), v3(0.050f, 0.030f, 0.118f), 0.024f, 0.015f, 0.02f);
    ball(&s, 0.052f, 0.016f, 0.142f, 0.018f, 0.016f, 0.042f, 0.02f);
    ball(&s, -0.058f, 0.016f, 0.122f, 0.018f, 0.016f, 0.042f, 0.02f);
    // cloak: over the lap, down from the right knee, round the hips
    form *f = limb(&s, v3(-0.044f, 0.200f, -0.03f), v3(-0.060f, 0.206f, 0.100f), 0.049f, 0.038f, 0.012f);
    folds(f, 0.008f, v3(40, 30, 70));
    f = limb(&s, v3(0.044f, 0.198f, -0.03f), v3(0.056f, 0.204f, 0.072f), 0.049f, 0.040f, 0.012f);
    folds(f, 0.008f, v3(-40, 30, 70));
    f = ball(&s, 0, 0.196f, 0.025f, 0.070f, 0.030f, 0.075f, 0.02f);
    folds(f, 0.009f, v3(0, 40, 90));
    f = limb(&s, v3(-0.063f, 0.190f, 0.098f), v3(-0.066f, 0.045f, 0.088f), 0.034f, 0.036f, 0.014f);
    folds(f, 0.010f, v3(115, 0, 60));
    f = block(&s, v3(-0.082f, 0.110f, 0.035f), v3(0.022f, 0.090f, 0.060f), 0.014f, 0.014f);
    folds(f, 0.009f, v3(50, 0, 105));
    // and from the lap over the left shoulder and down the back
    f = ball(&s, 0.004f, 0.285f, -0.034f, 0.080f, 0.092f, 0.058f, 0.008f);
    folds(f, 0.009f, v3(-62, 80, 0));
    only(f, -0.72f, 0.70f, 0.10f, 0.186f);
    static const float ROLL[5][3] = { { -0.074f, 0.232f, -0.012f }, { -0.045f, 0.250f, 0.022f }, { 0.012f, 0.300f, 0.030f }, { 0.056f, 0.352f, 0.004f }, { 0.066f, 0.366f, -0.040f } };
    for (int i = 0; i < 4; i++) {
        limb(&s, v3(ROLL[i][0], ROLL[i][1], ROLL[i][2]), v3(ROLL[i + 1][0], ROLL[i + 1][1], ROLL[i + 1][2]), 0.013f, 0.013f, 0.010f);
    }
    // right arm at rest on the thigh, left forearm across to the knee with a scroll in the hand
    limb(&s, v3(-0.080f, 0.345f, -0.032f), v3(-0.108f, 0.262f, -0.020f), 0.024f, 0.020f, 0.016f);
    limb(&s, v3(-0.108f, 0.262f, -0.020f), v3(-0.066f, 0.246f, 0.076f), 0.020f, 0.013f, 0.010f);
    ball(&s, -0.062f, 0.246f, 0.092f, 0.016f, 0.011f, 0.021f, 0.010f);
    f = limb(&s, v3(0.082f, 0.345f, -0.030f), v3(0.114f, 0.262f, 0.004f), 0.029f, 0.026f, 0.016f);
    folds(f, 0.006f, v3(60, 60, 60));
    limb(&s, v3(0.114f, 0.262f, 0.004f), v3(0.048f, 0.250f, 0.088f), 0.022f, 0.014f, 0.010f);
    ball(&s, 0.040f, 0.250f, 0.098f, 0.018f, 0.014f, 0.018f, 0.010f);
    limb(&s, v3(0.012f, 0.262f, 0.104f), v3(0.078f, 0.258f, 0.112f), 0.011f, 0.011f, 0.003f);
    take_skin(k, &s, v3(-0.150f, -0.02f, -0.155f), v3(0.150f, 0.395f, 0.200f), 0.0105f);
}

/** Bare legs from the hips to the ground, the left one forward by `step` */
static void legs(sculpture *s, float step)
{
    for (int i = -1; i <= 1; i += 2) {
        const float z = i > 0 ? step : 0, x = i * (0.062f + 0.3f * fabsf(step) * (i > 0));
        const vec3 knee = v3(x, 0.285f, 0.020f + z * 0.75f), ankle = v3(x, 0.048f, z - 0.012f);
        limb(s, v3(i * 0.055f, 0.52f, 0), knee, 0.068f, 0.044f, 0.02f);
        limb(s, knee, v3(x, 0.19f, -0.006f + z), 0.040f, 0.043f, 0.03f);
        limb(s, v3(x, 0.19f, -0.006f + z), ankle, 0.043f, 0.024f, 0.03f);
        ball(s, x + i * 0.006f, 0.022f, z + 0.034f, 0.031f, 0.024f, 0.070f, 0.03f);
    }
}

static void cloaked_guard(void)
{
    skin *k = &skins[STATUE_CLOAKED_GUARD];
    static sculpture s;
    memset(&s, 0, sizeof(s));
    add_frame(&s, v3(0, 0.842f, 0.006f), 0.150f, 1, -0.35f, 0.08f);
    head(&s, HELMET, 0);
    take_skin(k, &s, v3(-0.095f, 0.795f, -0.110f), v3(0.095f, 1.03f, 0.110f), 0.0088f);
    memset(&s, 0, sizeof(s));
    add_frame(&s, v3(0, 0, 0), 1, 1, 0, 0);
    legs(&s, 0.045f);
    form *f;
    // the cloak hangs from the shoulders to the knees
    ball(&s, 0, 0.745f, -0.012f, 0.158f, 0.085f, 0.100f, 0.05f);
    add_frame(&s, v3(0, 0, -0.022f), 1, 0.74f, 0, 0);
    f = limb(&s, v3(0, 0.700f, 0), v3(0, 0.230f, 0), 0.148f, 0.200f, 0.05f);
    folds_round(f, 0.027f, 17);
    only(f, 0.14f, -1, 0, -0.235f);
    s.frame = 0;
    limb(&s, v3(0, 0.78f, -0.01f), v3(0, 0.88f, -0.004f), 0.052f, 0.034f, 0.03f);
    for (int row = 0; row < 3; row++) {
        // its edge lies in loops round the neck and over the breast
        const float w = 0.075f + 0.032f * row, low = 0.775f - 0.062f * row, up = 0.815f - 0.012f * row, d = 0.075f + 0.022f * row;
        const vec3 p[5] = { v3(-w, up, -0.03f), v3(-w * 0.72f, (low + up) / 2, d * 0.75f), v3(0.012f, low, d), v3(w * 0.75f, (low + up) / 2 + 0.012f, d * 0.75f), v3(w, up + 0.008f, -0.03f) };
        for (int i = 0; i < 4; i++) {
            limb(&s, p[i], p[i + 1], 0.021f, 0.021f, 0.020f);
        }
    }
    // the right arm reaches out for the spear from under the cloak
    f = limb(&s, v3(-0.135f, 0.745f, 0), v3(-0.215f, 0.640f, 0.050f), 0.052f, 0.044f, 0.03f);
    folds(f, 0.010f, v3(50, 40, 40));
    limb(&s, v3(-0.215f, 0.640f, 0.050f), v3(-0.300f, 0.690f, 0.105f), 0.034f, 0.024f, 0.012f);
    ball(&s, -0.318f, 0.700f, 0.115f, 0.032f, 0.036f, 0.034f, 0.015f);
    // the left hand on the hilt of a sword
    f = limb(&s, v3(0.140f, 0.740f, 0), v3(0.178f, 0.580f, 0.030f), 0.050f, 0.042f, 0.03f);
    folds(f, 0.010f, v3(40, 50, 40));
    limb(&s, v3(0.178f, 0.580f, 0.030f), v3(0.105f, 0.530f, 0.130f), 0.036f, 0.024f, 0.012f);
    ball(&s, 0.096f, 0.526f, 0.142f, 0.034f, 0.028f, 0.030f, 0.012f);
    limb(&s, v3(0.082f, 0.575f, 0.166f), v3(0.215f, 0.300f, 0.020f), 0.015f, 0.019f, 0.006f);
    ball(&s, 0.080f, 0.582f, 0.168f, 0.026f, 0.026f, 0.026f, 0.006f);
    take_skin(k, &s, v3(-0.38f, -0.03f, -0.24f), v3(0.27f, 0.845f, 0.24f), 0.0180f);
}

static void shield_guard(void)
{
    skin *k = &skins[STATUE_SHIELD_GUARD];
    static sculpture s;
    memset(&s, 0, sizeof(s));
    add_frame(&s, v3(0, 0.840f, 0.008f), 0.142f, 1, -0.30f, 0.04f);
    head(&s, HELMET_CREST, 0);
    take_skin(k, &s, v3(-0.090f, 0.792f, -0.125f), v3(0.090f, 1.05f, 0.110f), 0.0088f);
    memset(&s, 0, sizeof(s));
    add_frame(&s, v3(0, 0, 0), 1, 1, 0, 0);
    // a cloak behind him, wider towards its hem
    add_frame(&s, v3(0.006f, 0, -0.030f), 1, 0.62f, 0, 0);
    form *f = limb(&s, v3(0, 0.690f, 0), v3(0, 0.210f, 0), 0.135f, 0.205f, 0);
    folds_round(f, 0.026f, 17);
    only(f, 0.12f, -1, 0, -0.225f);
    limb(&s, v3(0, 0.690f, 0.055f), v3(0, 0.150f, 0.075f), 0.100f, 0.175f, 0.01f)->cut = 1;
    block(&s, v3(0, 0.40f, 0.30f), v3(0.40f, 0.60f, 0.285f), 0.01f, 0.03f)->cut = 1;
    s.frame = 0;
    legs(&s, 0.075f);
    // straps of the kilt in two rows
    f = limb(&s, v3(0, 0.50f, 0), v3(0, 0.375f, 0.006f), 0.108f, 0.122f, 0.012f);
    folds_round(f, 0.020f, 22);
    only(f, 0, -1, 0, -0.335f);
    f = limb(&s, v3(0, 0.54f, 0), v3(0, 0.455f, 0.004f), 0.110f, 0.122f, 0.006f);
    folds_round(f, 0.016f, 22);
    only(f, 0, -1, 0, -0.425f);
    // breastplate with the muscles of the chest
    ball(&s, 0, 0.600f, 0, 0.098f, 0.095f, 0.078f, 0.02f);
    ball(&s, 0, 0.705f, 0, 0.128f, 0.100f, 0.086f, 0.05f);
    limb(&s, v3(-0.07f, 0.555f, 0.012f), v3(0.07f, 0.555f, 0.012f), 0.074f, 0.074f, 0.012f);
    for (int i = -1; i <= 1; i += 2) {
        ball(&s, i * 0.054f, 0.722f, 0.062f, 0.056f, 0.042f, 0.032f, 0.022f);
        ball(&s, i * 0.024f, 0.652f, 0.070f, 0.023f, 0.021f, 0.016f, 0.014f);
        ball(&s, i * 0.022f, 0.610f, 0.070f, 0.021f, 0.020f, 0.014f, 0.014f);
        ball(&s, i * 0.140f, 0.765f, 0, 0.055f, 0.048f, 0.055f, 0.03f);
        f = limb(&s, v3(i * 0.150f, 0.750f, 0), v3(i * 0.168f, 0.690f, 0.004f), 0.050f, 0.052f, 0.02f);
        folds_round(f, 0.012f, 12);
    }
    limb(&s, v3(0, 0.78f, -0.006f), v3(0, 0.88f, 0), 0.046f, 0.034f, 0.03f);
    // the cloak is knotted on the left shoulder
    limb(&s, v3(-0.10f, 0.80f, -0.03f), v3(0.0f, 0.775f, 0.072f), 0.020f, 0.022f, 0.016f);
    limb(&s, v3(0.0f, 0.775f, 0.072f), v3(0.115f, 0.812f, 0.0f), 0.022f, 0.026f, 0.016f);
    ball(&s, 0.112f, 0.812f, 0.035f, 0.026f, 0.026f, 0.022f, 0.008f);
    // arms: the right one straight out to the shield, the left one down to the sword
    limb(&s, v3(-0.150f, 0.750f, 0), v3(-0.255f, 0.690f, 0.030f), 0.041f, 0.033f, 0.02f);
    limb(&s, v3(-0.255f, 0.690f, 0.030f), v3(-0.365f, 0.700f, 0.055f), 0.034f, 0.024f, 0.02f);
    ball(&s, -0.385f, 0.702f, 0.058f, 0.030f, 0.032f, 0.032f, 0.015f);
    limb(&s, v3(0.155f, 0.745f, 0), v3(0.205f, 0.610f, 0.020f), 0.041f, 0.034f, 0.02f);
    limb(&s, v3(0.205f, 0.610f, 0.020f), v3(0.130f, 0.550f, 0.150f), 0.034f, 0.023f, 0.02f);
    ball(&s, 0.120f, 0.545f, 0.168f, 0.031f, 0.030f, 0.031f, 0.015f);
    take_skin(k, &s, v3(-0.44f, -0.03f, -0.20f), v3(0.27f, 0.845f, 0.24f), 0.0172f);
}

static void face(void)
{
    static sculpture s;
    memset(&s, 0, sizeof(s));
    add_frame(&s, v3(0, 0, -0.02f), 1, 0.62f, 0, 0);
    head(&s, HAIR_SHORT, 1);
    take_skin(&skins[STATUE_FACE], &s, v3(-0.46f, -0.16f, -0.06f), v3(0.46f, 1.08f, 0.40f), 0.040f);
}

// ---------------------------------------------------------------------------------------------

static const skin *skin_of(statue_kind kind)
{
    if (!skins[kind].fine.triangles) {
        switch (kind) {
            case STATUE_BUST: bust(); break;
            case STATUE_SEATED: seated(); break;
            case STATUE_CLOAKED_GUARD: cloaked_guard(); break;
            case STATUE_SHIELD_GUARD: shield_guard(); break;
            default: face(); break;
        }
    }
    return &skins[kind];
}

vec3 statue_point(float x, float y, float z, float scale, float yaw, float px, float py, float pz)
{
    const float c = cosf(yaw), s = sinf(yaw);
    return v3(x + scale * (px * c + pz * s), y + scale * py, z + scale * (pz * c - px * s));
}

static void put_surface(mesh *m, const surface *k, float x, float y, float z, float scale, float bulk, float yaw, color_t stone)
{
    for (int t = 0; t < k->triangles; t++) {
        const int *q = &k->corner[3 * t];
        vec3 p[3];
        color_t c[3];
        for (int i = 0; i < 3; i++) {
            const vec3 *o = &k->p[q[i]];
            p[i] = statue_point(x, y, z, scale, yaw, o->x * bulk, o->y, o->z * bulk);
            c[i] = color_scale(stone, k->shade[q[i]]);
        }
        const int before = m->count;
        mesh_tri3(m, p[0], p[1], p[2], c[0], c[1], c[2]);
        if (m->count == before + 3) {
            for (int i = 0; i < 3; i++) {
                const vec3 *n = &k->n[q[i]];
                m->vertex_normals[before + i] = statue_point(0, 0, 0, 1, yaw, n->x, n->y, n->z);
            }
        }
    }
}

static void put_skin(mesh *m, const skin *k, float x, float y, float z, float scale, float bulk, float yaw, color_t stone)
{
    put_surface(m, &k->core, x, y, z, scale, bulk, yaw, stone);
    const int old = mesh_set_detail(m, 1);
    put_surface(m, &k->fine, x, y, z, scale, bulk, yaw, stone);
    mesh_set_detail(m, old);
}

void statue_build(mesh *m, statue_kind kind, float x, float y, float z, float scale, float yaw, color_t stone)
{
    put_skin(m, skin_of(kind), x, y, z, scale, 1, yaw, stone);
}

// ---------------------------------------------------------------------------------------------
// Standing figures in any pose

static void carve_head(skin *k, const statue_pose *p)
{
    static sculpture s;
    memset(&s, 0, sizeof(s));
    const float size = 0.145f;
    add_frame(&s, v3(0, 0.836f, 0.004f), size, 1, -p->look, 0.04f);
    switch (p->head) {
        case HEAD_CREST: case HEAD_BRIM: head(&s, HELMET_CREST, p->beard); break;
        case HEAD_CURLS: case HEAD_BUN: head(&s, HAIR_SHORT, p->beard); break;
        default: head(&s, HAIR_NONE, p->beard); break;
    }
    if (p->head == HEAD_BUN) {
        // drawn back over the ears into a knot
        folds_round(ball(&s, 0, 0.62f, -0.54f, 0.17f, 0.16f, 0.15f, 0.05f), 0.02f, 14);
        for (int i = -1; i <= 1; i += 2) {
            limb(&s, v3(i * 0.16f, 0.90f, 0.20f), v3(i * 0.36f, 0.60f, 0.02f), 0.065f, 0.075f, 0.04f);
            limb(&s, v3(i * 0.36f, 0.60f, 0.02f), v3(i * 0.16f, 0.55f, -0.42f), 0.075f, 0.080f, 0.06f);
        }
    } else if (p->head == HEAD_BRIM) {
        ball(&s, 0, 0.60f, 0, 0.64f, 0.05f, 0.72f, 0.05f);
        ball(&s, 0, 0.38f, 0.16f, 0.27f, 0.28f, 0.29f, 0.03f);
    } else if (p->head == HEAD_CAP) {
        only(ball(&s, 0, 0.66f, -0.05f, 0.39f, 0.42f, 0.46f, 0.01f), 0, -1, 0.2f, -0.60f);
        ball(&s, 0, 0.66f, -0.02f, 0.44f, 0.045f, 0.52f, 0.03f);
    } else if (p->head == HEAD_VEIL) {
        form *f = ball(&s, 0, 0.60f, -0.10f, 0.42f, 0.46f, 0.47f, 0.01f);
        only(f, 0, -0.45f, 0.89f, -0.18f);
        folds_round(f, 0.018f, 16);
        f = limb(&s, v3(0, 0.45f, -0.26f), v3(0, -0.50f, -0.42f), 0.34f, 0.46f, 0.10f);
        folds_round(f, 0.035f, 17);
        only(f, 0, -0.30f, 0.95f, -0.10f);
    }
    if (p->wreath) {
        for (int i = 0; i < 18; i++) {
            const float a = 2 * 3.14159f * i / 18;
            ball(&s, 0.385f * sinf(a), 0.80f + 0.03f * (i & 1), -0.05f + 0.45f * cosf(a), 0.07f, 0.055f, 0.07f, 0.02f);
        }
    }
    const float low = p->head == HEAD_VEIL ? 0.755f : 0.795f, wide = p->head == HEAD_VEIL || p->head == HEAD_BRIM ? 0.115f : 0.085f;
    take_skin(k, &s, v3(-wide, low, -0.135f), v3(wide, 1.05f, 0.120f), p->fine ? 0.0088f : 0.0135f);
}

static void carve_body(skin *k, const statue_pose *p)
{
    static sculpture s;
    memset(&s, 0, sizeof(s));
    const int woman = p->head == HEAD_BUN || p->head == HEAD_VEIL;
    const int gown = p->dress == PERSON_TOGA || p->dress == PERSON_ROBE || p->dress == PERSON_NYMPH;
    const int bare = p->dress == PERSON_LOIN || (p->dress == PERSON_NYMPH && !woman);
    const int straight = add_frame(&s, v3(0, 0, 0), 1, 1, 0, 0);
    form *f;
    if (p->cape) {
        // hollow, open towards the front
        add_frame(&s, v3(0, 0, -0.030f), 1, 0.62f, 0, 0);
        f = limb(&s, v3(0, 0.690f, 0), v3(0, 0.210f, 0), 0.128f, 0.190f, 0);
        folds_round(f, 0.026f, 17);
        only(f, 0.12f, -1, 0, -0.215f);
        limb(&s, v3(0, 0.690f, 0.055f), v3(0, 0.150f, 0.075f), 0.095f, 0.160f, 0.01f)->cut = 1;
        block(&s, v3(0, 0.40f, 0.30f), v3(0.40f, 0.60f, 0.285f), 0.01f, 0.03f)->cut = 1;
        s.frame = straight;
    }
    // legs
    for (int i = 0; i < 2; i++) {
        const vec3 a = p->ankle[i];
        if (!gown) {
            const vec3 calf = v3_add(v3_lerp(p->knee[i], a, 0.36f), v3(0, 0, -0.012f));
            limb(&s, p->hip[i], p->knee[i], 0.064f, 0.042f, 0.02f);
            limb(&s, p->knee[i], calf, 0.039f, 0.042f, 0.03f);
            limb(&s, calf, a, 0.042f, 0.023f, 0.03f);
        }
        ball(&s, a.x * 1.08f, a.y - 0.013f, a.z + 0.036f, 0.030f, 0.024f, 0.066f, 0.03f);
    }
    const int skirt = add_frame(&s, v3(0, 0, 0), 1, 0.82f, 0, 0);
    if (gown) {
        // down to the feet, one knee pushing through
        f = limb(&s, v3(0, 0.520f, 0), v3(0, 0.030f, 0), 0.098f, 0.134f, 0.02f);
        folds_round(f, 0.024f, 19);
        only(f, 0, -1, 0, -0.022f);
        s.frame = straight;
        limb(&s, v3(-0.045f, 0.480f, 0.015f), v3(-0.052f, 0.290f, 0.072f), 0.058f, 0.046f, 0.05f);
        limb(&s, v3(-0.052f, 0.290f, 0.072f), v3(-0.056f, 0.100f, 0.050f), 0.044f, 0.040f, 0.06f);
    } else {
        const float hem = p->dress == PERSON_LOIN ? 0.395f : 0.335f;
        f = limb(&s, v3(0, 0.500f, 0), v3(0, hem - 0.02f, 0.006f), 0.106f, 0.128f, 0.012f);
        folds_round(f, p->dress == PERSON_LOIN ? 0.014f : 0.021f, p->dress == PERSON_ARMOUR ? 22 : 17);
        only(f, 0, -1, 0, -hem);
        if (p->dress == PERSON_ARMOUR) {
            f = limb(&s, v3(0, 0.540f, 0), v3(0, 0.455f, 0.004f), 0.110f, 0.122f, 0.006f);
            folds_round(f, 0.016f, 22);
            only(f, 0, -1, 0, -0.425f);
        }
    }
    s.frame = straight;
    // body, neck and shoulders
    const float broad = woman ? 0.78f : 1, arm = woman ? 0.72f : (gown ? 0.88f : 1);
    f = ball(&s, 0, 0.590f, 0, 0.096f * (woman ? 0.86f : 1), 0.105f, woman ? 0.066f : 0.076f, 0.03f);
    if (!bare && p->dress != PERSON_ARMOUR) {
        folds(f, 0.010f, v3(58, 14, 0));
    }
    f = ball(&s, 0, 0.705f, 0, 0.126f * broad, 0.100f, 0.084f, 0.05f);
    if (!bare && p->dress != PERSON_ARMOUR) {
        folds(f, 0.010f, v3(52, 22, 0));
    }
    limb(&s, v3(0, 0.780f, -0.006f), v3(0, 0.880f, 0), woman ? 0.038f : 0.046f, woman ? 0.029f : 0.034f, 0.03f);
    if (p->dress != PERSON_TOGA) {
        // belt
        limb(&s, v3(-0.066f * broad, 0.555f, 0.006f), v3(0.066f * broad, 0.555f, 0.006f), 0.073f, 0.073f, 0.010f);
    }
    for (int i = -1; i <= 1; i += 2) {
        if (woman) {
            ball(&s, i * 0.048f, 0.705f, 0.062f, 0.043f, 0.042f, 0.040f, 0.025f);
        } else if (bare || p->dress == PERSON_ARMOUR) {
            ball(&s, i * 0.054f, 0.722f, 0.060f, 0.056f, 0.042f, 0.032f, 0.022f);
            ball(&s, i * 0.024f, 0.652f, 0.068f, 0.023f, 0.021f, 0.016f, 0.014f);
            ball(&s, i * 0.022f, 0.610f, 0.068f, 0.021f, 0.020f, 0.014f, 0.014f);
        }
    }
    // arms
    for (int i = 0; i < 2; i++) {
        const vec3 a = p->shoulder[i], e = p->elbow[i], h = p->hand[i];
        const int cloth = !bare && p->dress != PERSON_ARMOUR;
        ball(&s, a.x * 0.98f, a.y + 0.004f, a.z, 0.050f * arm, 0.044f * arm, 0.050f * arm, 0.03f);
        f = limb(&s, a, v3_lerp(a, e, cloth ? 0.75f : 0.45f), p->dress == PERSON_ARMOUR ? 0.052f : 0.044f * arm, cloth ? 0.047f * arm : (p->dress == PERSON_ARMOUR ? 0.052f : 0.040f), 0.02f);
        if (cloth || p->dress == PERSON_ARMOUR) {
            folds(f, 0.009f, v3(50, 50, 50));
        }
        limb(&s, a, e, 0.040f * arm, 0.033f * arm, 0.016f);
        limb(&s, e, h, 0.034f * arm, 0.022f * arm, 0.016f);
        ball(&s, h.x, h.y, h.z, 0.029f * arm, 0.031f * arm, 0.030f * arm, 0.014f);
    }
    if (p->dress == PERSON_TOGA) {
        // thrown over the left shoulder, a thick roll along its edge, its end over the left arm
        f = ball(&s, 0.004f, 0.610f, 0, 0.134f * (woman ? 0.88f : 1), 0.205f, 0.106f, 0.010f);
        folds(f, 0.018f, v3(-34, 46, 0));
        only(f, -0.70f, 0.72f, 0, 0.490f);
        static const float ROLL[5][3] = { { -0.128f, 0.530f, 0.020f }, { -0.070f, 0.570f, 0.090f }, { 0.012f, 0.660f, 0.104f }, { 0.076f, 0.760f, 0.070f }, { 0.092f, 0.806f, -0.020f } };
        for (int i = 0; i < 4; i++) {
            f = limb(&s, v3(ROLL[i][0], ROLL[i][1], ROLL[i][2]), v3(ROLL[i + 1][0], ROLL[i + 1][1], ROLL[i + 1][2]), 0.025f, 0.025f, 0.018f);
            folds(f, 0.007f, v3(70, 90, 50));
        }
        const vec3 h = v3_lerp(p->elbow[0], p->hand[0], 0.55f);
        for (int i = -1; i <= 1; i++) {
            // three falls of cloth of different lengths
            f = limb(&s, v3(h.x, h.y - 0.005f, h.z + 0.026f * i), v3(h.x * 0.94f, 0.250f + 0.045f * (i + 1), h.z + 0.036f * i - 0.01f), 0.020f, 0.027f, 0.022f);
            folds(f, 0.007f, v3(70, 0, 90));
        }
    } else if (p->dress == PERSON_ROBE) {
        // folded over the belt
        s.frame = skirt;
        f = limb(&s, v3(0, 0.580f, 0), v3(0, 0.490f, 0), 0.100f * broad, 0.122f * broad, 0.012f);
        folds_round(f, 0.018f, 19);
        only(f, 0, -1, 0, -0.455f);
    } else if (p->dress == PERSON_NYMPH) {
        // a roll of cloth round the hips with a knot
        s.frame = skirt;
        for (int i = 0; i < 12; i++) {
            const float a = 2 * 3.14159f * i / 12, b = 2 * 3.14159f * (i + 1) / 12;
            limb(&s, v3(0.108f * sinf(a), 0.505f + 0.02f * sinf(a), 0.108f * cosf(a)), v3(0.108f * sinf(b), 0.505f + 0.02f * sinf(b), 0.108f * cosf(b)), 0.022f, 0.022f, 0.012f);
        }
        ball(&s, -0.050f, 0.495f, 0.122f, 0.030f, 0.026f, 0.024f, 0.012f);
        folds(limb(&s, v3(-0.050f, 0.480f, 0.125f), v3(-0.058f, 0.270f, 0.135f), 0.022f, 0.030f, 0.012f), 0.010f, v3(90, 0, 0));
    }
    s.frame = straight;
    vec3 low = v3(-0.24f, -0.02f, -0.20f), high = v3(0.24f, 0.838f, 0.20f);
    for (int i = 0; i < 2; i++) {
        const vec3 *at[3] = { &p->elbow[i], &p->hand[i], &p->ankle[i] };
        for (int j = 0; j < 3; j++) {
            const float room = 0.115f * (j == 2) + 0.065f;
            low.x = fminf(low.x, at[j]->x - room);
            high.x = fmaxf(high.x, at[j]->x + room);
            high.y = fmaxf(high.y, at[j]->y + 0.05f);
            low.z = fminf(low.z, at[j]->z - room);
            high.z = fmaxf(high.z, at[j]->z + room);
        }
    }
    take_skin(k, &s, low, high, p->fine ? 0.0155f : 0.0240f);
}

void statue_carve(mesh *m, const statue_pose *pose, float x, float y, float z, float h, float bulk, float yaw, color_t stone)
{
    // there are only so many poses in the city: each is carved once
    enum { KEPT = 32 };
    static struct {
        statue_pose pose;
        skin skin;
    } kept[KEPT];
    static int count, oldest;
    int at = 0;
    while (at < count && memcmp(&kept[at].pose, pose, sizeof(statue_pose))) {
        at++;
    }
    if (at == count) {
        if (count < KEPT) {
            count++;
        } else {
            at = oldest;
            oldest = (oldest + 1) % KEPT;
        }
        kept[at].pose = *pose;
        kept[at].skin.fine.points = kept[at].skin.fine.triangles = 0;
        kept[at].skin.core.points = kept[at].skin.core.triangles = 0;
        carve_body(&kept[at].skin, pose);
        if (pose->head != HEAD_NONE) {
            carve_head(&kept[at].skin, pose);
        }
    }
    put_skin(m, &kept[at].skin, x, y, z, h, bulk, yaw, stone);
}
