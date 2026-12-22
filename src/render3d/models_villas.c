// The villas and palaces: white houses with tiled roofs round gardens, one model for each of the game's pictures
//
// The houses of the game stand a little askew on their plots; ring() builds the wings round a court between any four
// outer and four inner corners, everything else is built round the origin and turned with settle().

#include "models_dwellings.h"

#define WHITE 0xfff6d4
#define RED 0xd24232
#define PINK 0xe8988e
#define BLUE 0x3c60b4
#define TILE 0xd0683c
#define RIM 0xfff8ea

typedef float point[2];

// ---------------------------------------------------------------------------------------------
// Walls between two points; seen from outside a is their left end and b their right one

static float length(const float *a, const float *b)
{
    return sqrtf((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]));
}

/** Turns and moves what was built since `first` as the front of a house at the origin to the wall from a to b, t along it */
static void to_wall(mesh *m, int first, const float *a, const float *b, float t)
{
    settle(m, first, atan2f(-(b[1] - a[1]), b[0] - a[0]), a[0] + (b[0] - a[0]) * t, 0, a[1] + (b[1] - a[1]) * t);
}

/** Flat piece on the wall, from t0 to t1 along it */
static void strip(mesh *m, const float *a, const float *b, float t0, float t1, float y0, float y1, float d, color_t c)
{
    int first = m->count;
    on_wall(m, 0, 0, 0, 0, length(a, b) * (t1 - t0) / 2, y0, y1, d, c);
    to_wall(m, first, a, b, (t0 + t1) / 2);
}

static void plaster_wall(mesh *m, const float *a, const float *b, float y0, float y1, int red_foot, unsigned int seed)
{
    int first = m->count;
    float half = length(a, b) / 2;
    on_wall(m, 0, 0, 0, 0, half, y0, y1, 0, PLASTERED(color_vary(WHITE, seed, 0.02f)));
    stains(m, 0, half, 0, y0, y1, WHITE, seed);
    if (red_foot) {
        on_wall(m, 0, 0, 0, 0, half, y0, y0 + 0.1f, 0.004f, PLASTERED(color_vary(RED, seed, 0.04f)));
    }
    to_wall(m, first, a, b, 0.5f);
}

static void on(mesh *m, const float *a, const float *b, float t, float y, char kind)
{
    int first = m->count;
    const feature f = { 0, 0, y, kind };
    put(m, 0, 0, &f);
    to_wall(m, first, a, b, t);
}

/** Row of blue key marks painted on a wall */
static void meander(mesh *m, const float *a, const float *b, float y)
{
    float len = length(a, b);
    int n = (int) (len / 0.095f), old = mesh_set_detail(m, 1);
    for (int i = 0; i < n; i++) {
        float t = (i + 0.5f) / n, w = 0.022f / len;
        strip(m, a, b, t - w, t + w, y + 0.03f, y + 0.044f, 0.005f, BLUE);
        strip(m, a, b, t - w, t - w * 0.4f, y, y + 0.03f, 0.005f, BLUE);
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Roofs and wings

/** Roof panel: a, b its lower edge, c, d the upper one (c next to b); with a dark underside and a lip along the eaves */
static void panel(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, color_t tile)
{
    vec3 mid = v3_scale(v3_add(v3_add(a, b), v3_add(c, d)), 0.25f), up = v3(0, 0.02f, 0);
    mesh_quad_out(m, v3_add(a, up), v3_add(b, up), v3_add(c, up), v3_add(d, up), v3(mid.x, mid.y - 3, mid.z), TILED(tile));
    mesh_quad_out(m, a, b, c, d, v3(mid.x, mid.y + 3, mid.z), color_scale(tile, 0.4f));
    int old = mesh_set_detail(m, 1);
    mesh_quad_out(m, a, b, v3_add(b, up), v3_add(a, up), mid, color_scale(tile, 0.7f));
    mesh_set_detail(m, old);
}

/** A wing of ring(): heights of its outer wall, ridge and inner wall, the ridge t of the way in; what it has */
typedef struct {
    float out, top, in, t;
    char has; // 0 = no wing here, 1 = outer and inner walls, 2 = outer wall and columns, 3 = roof only, 4 = columns outside
    char red;
} wing;

static vec3 at(const float *p, float y)
{
    return v3(p[0], y, p[1]);
}

/** Where the line through a and b meets the one through c and d */
static void meet(const float *a, const float *b, const float *c, const float *d, float *p)
{
    float ux = b[0] - a[0], uz = b[1] - a[1], vx = d[0] - c[0], vz = d[1] - c[1], det = ux * vz - uz * vx;
    float t = fabsf(det) < 1e-6f ? 0 : ((c[0] - a[0]) * vz - (c[1] - a[1]) * vx) / det;
    p[0] = a[0] + ux * t;
    p[1] = a[1] + uz * t;
}

static void pillar(mesh *m, float x, float z, float y0, float y1, float r, int red_foot)
{
    color_t white = 0xf8f2e0, red = 0xd85444;
    float foot = red_foot ? y0 + (y1 - y0) * 0.36f : y0;
    if (red_foot) {
        mesh_cylinder(m, x, z, r * 1.12f, y0, foot, 8, red, red);
    }
    mesh_cylinder(m, x, z, r, foot, y1, 8, white, white);
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x, z, r * 1.4f, r * 1.4f, y1 - 0.022f, y1, white, white);
    mesh_box_c(m, x, z, r * 1.4f, r * 1.4f, y0, y0 + 0.018f, red_foot ? red : white, red_foot ? red : white);
    mesh_set_detail(m, old);
}

static void pillars(mesh *m, const float *a, const float *b, int count, float y0, float y1, float r, int red_foot)
{
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0.5f;
        pillar(m, a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, y0, y1, r, red_foot);
    }
}

/** What is left of a wall under slanting eaves, from a (left, seen from outside) to b */
static void wall_top(mesh *m, vec3 a, vec3 b)
{
    if (fabsf(a.y - b.y) > 0.001f) {
        float low = fminf(a.y, b.y);
        vec3 in = v3((a.x + b.x) / 2 + (b.z - a.z), low, (a.z + b.z) / 2 - (b.x - a.x));
        mesh_tri_out(m, v3(a.x, low, a.z), v3(b.x, low, b.z), a.y > b.y ? a : b, in, PLASTERED(WHITE));
    }
}

/** Line along a wing, t of the way from its outer to its inner corners, between the corners a and b of the court */
static void along(const point *o, const point *i, int k, float t, point a, point b)
{
    int n = (k + 1) & 3;
    for (int e = 0; e < 2; e++) {
        a[e] = o[k][e] + (i[k][e] - o[k][e]) * t;
        b[e] = o[n][e] + (i[n][e] - o[n][e]) * t;
    }
}

/**
 * Wings round a court: corners south-west, south-east, north-east, north-west; wings south, east, north, west.
 * Where two wings meet, their roofs share the edges; a wing next to an open side ends in a gable.
 */
static void ring(mesh *m, const point *o, const point *i, const wing *w, float over, unsigned int seed)
{
    for (int k = 0; k < 4; k++) {
        const wing *v = &w[k];
        if (!v->has) {
            continue;
        }
        int n = (k + 1) & 3, p = (k + 3) & 3;
        point in[2], ridge[2], ra, rb;
        const float *out[2] = { o[k], o[n] };
        vec3 foot_out[2], foot_in[2], top[2];
        along(o, i, k, v->t, ra, rb);
        for (int e = 0; e < 2; e++) {
            int side = e ? n : p;
            const wing *u = w[side].has ? &w[side] : v;
            if (w[side].has) {
                point qa, qb;
                in[e][0] = i[e ? n : k][0];
                in[e][1] = i[e ? n : k][1];
                along(o, i, side, u->t, qa, qb);
                meet(ra, rb, qa, qb, ridge[e]);
            } else {
                // cut straight along the outer edge of the open side
                meet(i[k], i[n], o[side], o[(side + 1) & 3], in[e]);
                meet(ra, rb, o[side], o[(side + 1) & 3], ridge[e]);
            }
            foot_out[e] = at(out[e], (v->out + u->out) / 2);
            foot_in[e] = at(in[e], (v->in + u->in) / 2);
            top[e] = at(ridge[e], (v->top + u->top) / 2);
            if (!w[side].has) {
                color_t wall = PLASTERED(WHITE);
                vec3 inside = v3((o[k][0] + o[n][0]) / 2, 0.2f, (o[k][1] + o[n][1]) / 2);
                mesh_quad_out(m, at(out[e], 0), at(ridge[e], 0), top[e], foot_out[e], inside, wall);
                mesh_quad_out(m, at(ridge[e], 0), at(in[e], 0), foot_in[e], top[e], inside, wall);
            }
        }
        if (v->has != 3) {
            if (v->has == 4) {
                // behind the columns along the street
                plaster_wall(m, ridge[0], ridge[1], 0, v->out + 0.03f, 1, seed + (unsigned int) k);
            } else {
                plaster_wall(m, out[0], out[1], 0, fminf(foot_out[0].y, foot_out[1].y), v->red, seed + (unsigned int) k);
                wall_top(m, foot_out[0], foot_out[1]);
            }
            if (v->has == 1 || v->has == 4) {
                plaster_wall(m, in[1], in[0], 0, fminf(foot_in[0].y, foot_in[1].y), 0, seed + 4 + (unsigned int) k);
                wall_top(m, foot_in[1], foot_in[0]);
            } else {
                // behind the columns
                strip(m, ridge[1], ridge[0], 0, 1, 0, v->in + 0.02f, 0, PLASTERED(0xa89c84));
            }
        }
        color_t tile = color_vary(TILE, seed + 8 + (unsigned int) k, 0.03f);
        float width = length(o[k], in[0]) * 0.8f;
        for (int side = 0; side < 2; side++) {
            float part = side ? 1 - v->t : v->t;
            if (part < 0.03f) {
                continue;
            }
            float f = over / (width * part);
            vec3 e[2];
            for (int q = 0; q < 2; q++) {
                vec3 foot = side ? foot_in[q] : foot_out[q];
                e[q] = v3_add(foot, v3_scale(v3_sub(foot, top[q]), f));
            }
            panel(m, e[0], e[1], top[1], top[0], side ? tile : color_scale(tile, 0.96f));
        }
        if (v->t > 0.06f && v->t < 0.94f) {
            int old = mesh_set_detail(m, 1);
            decor_beam(m, v3_add(top[0], v3(0, 0.02f, 0)), v3_add(top[1], v3(0, 0.02f, 0)), 0.016f, color_scale(tile, 0.85f));
            mesh_set_detail(m, old);
        }
    }
}

/** House round the origin with its roof */
static void house(mesh *m, float w, float len, float h, shape_roof_type roof, float rise, const feature *f, int count, unsigned int seed)
{
    walls(m, w, len, 0, h, WHITE, f, count, seed);
    shape_roof(m, -w / 2, -len / 2, w / 2, len / 2, h, rise, roof, 0.04f, TILED(color_vary(TILE, seed + 1, 0.03f)), PLASTERED(WHITE));
}

/** Walls with a roof that slopes one way: from `high` on the left (-x) to `low` on the right, or the other way round */
static void lean_to(mesh *m, float w, float len, float left, float right, const feature *f, int count, unsigned int seed)
{
    float hw = w / 2, hl = len / 2, low = fminf(left, right), o = 0.035f, dy = (right - left) / w * o;
    walls(m, w, len, 0, low, WHITE, f, count, seed);
    color_t wall = PLASTERED(WHITE);
    for (int s = -1; s <= 1; s += 2) {
        mesh_quad_out(m, v3(-hw, low, s * hl), v3(hw, low, s * hl), v3(hw, right, s * hl), v3(-hw, left, s * hl), v3(0, low, 0), wall);
    }
    float tall = left > right ? -hw : hw;
    mesh_quad_out(m, v3(tall, low, -hl), v3(tall, low, hl), v3(tall, fmaxf(left, right), hl), v3(tall, fmaxf(left, right), -hl), v3(0, low, 0), wall);
    vec3 a = v3(-hw - o, left - dy, hl + o), b = v3(-hw - o, left - dy, -hl - o), c = v3(hw + o, right + dy, -hl - o), d = v3(hw + o, right + dy, hl + o);
    if (left < right) {
        panel(m, a, b, c, d, color_vary(TILE, seed + 1, 0.03f));
    } else {
        panel(m, d, c, b, a, color_vary(TILE, seed + 1, 0.03f));
    }
}

/** Free-standing wall between two points, th thick, with a coping */
static void garden_wall(mesh *m, const float *a, const float *b, float h, float th, color_t coping, int red_foot, unsigned int seed)
{
    int first = m->count;
    float half = length(a, b) / 2;
    walls(m, 2 * half, th, 0, h, WHITE, 0, 0, seed);
    mesh_box(m, -half - 0.012f, h, -th / 2 - 0.012f, half + 0.012f, h + 0.025f, th / 2 + 0.012f, PLASTERED(color_scale(coping, 0.92f)), PLASTERED(coping));
    if (red_foot) {
        on_wall(m, 0, half, th / 2, 0, half, 0, 0.1f, 0.004f, PLASTERED(RED));
    }
    to_wall(m, first, a, b, 0.5f);
}

// ---------------------------------------------------------------------------------------------
// Gardens and forecourts

static void grass(mesh *m, float x0, float z0, float x1, float z1, float y)
{
    mesh_flat(m, x0, z0, x1, z1, y, PATTERN_COLOR(PATTERN_GRASS, 0x7ca03c));
}

static void quad_floor(mesh *m, const point *p, float y, color_t c)
{
    mesh_quad_out(m, at(p[0], y), at(p[1], y), at(p[2], y), at(p[3], y), v3(p[0][0], y - 3, p[0][1]), c);
}

static void flowers(mesh *m, float x, float y, float z, float r, int count, unsigned int seed)
{
    static const color_t PETALS[4] = { 0xf04038, 0xf8d040, 0xf46078, 0xf83820 };
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float a = 6.2832f * rnd(seed, i), d = r * sqrtf(rnd(seed + 1, i));
        mesh_box_c(m, x + cosf(a) * d, z + sinf(a) * d, 0.009f, 0.009f, y, y + 0.014f, PETALS[i & 3], PETALS[i & 3]);
    }
    mesh_set_detail(m, old);
}

/** Stone pot with a leafy plant in bloom */
static void pot(mesh *m, float x, float y, float z, float s, unsigned int seed)
{
    float r[] = { s * 0.34f, s * 0.6f, s * 0.62f }, h[] = { 0, s * 0.55f, s * 0.7f };
    shape_lathe(m, x, y, z, r, h, 3, 8, rnd(seed, 9) < 0.5f ? 0xd4c49c : 0xc06a48, 2);
    shrub(m, x, y + s * 0.6f, z, s * 0.7f, 0, seed);
    flowers(m, x, y + s * 1.7f, z, s * 0.6f, 7, seed);
}

/** Tree in a round bed with a stone kerb */
static void bedded_tree(mesh *m, float x, float z, float r, float h, unsigned int seed)
{
    float rr[] = { r, r, r * 0.82f, r * 0.8f }, hh[] = { 0, 0.05f, 0.05f, 0.03f };
    shape_lathe(m, x, 0, z, rr, hh, 4, 14, 0xf4ecd4, 0);
    patch(m, x, 0.032f, z, r * 0.9f, r * 0.9f, 12, PATTERN_COLOR(PATTERN_GRASS, 0x8c8c3c), seed);
    roof_tree(m, x, 0.03f, z, h, r * 1.15f, seed);
    flowers(m, x, 0.035f, z, r * 0.7f, 8, seed);
}

/** Stone basin of water in one or more tiers */
static void basin(mesh *m, float x, float z, float r, float h, int tiers)
{
    for (int i = 0; i < tiers; i++) {
        float q = r * (1 - 0.22f * i), y = h * i / tiers, t = h / tiers;
        float rr[] = { q, q, q * 0.95f, q * 1.02f, q * 0.8f }, hh[] = { 0, t * 0.6f, t * 0.7f, t, t };
        shape_lathe(m, x, y, z, rr, hh, 5, 14, 0xf6f0d8, i == tiers - 1 ? 0 : 2);
    }
    float q = r * (1 - 0.22f * (tiers - 1)) * 0.86f;
    mesh_cylinder(m, x, z, q, h * 0.9f, h * 0.93f, 14, WATER, WATER);
}

static void wash_line(mesh *m, vec3 a, vec3 b, unsigned int seed)
{
    static const color_t CLOTHS[4] = { 0xccd8fc, 0xf6f0d0, 0xb4c4f8, 0xf0e49c };
    int old = mesh_set_detail(m, 1);
    decor_beam(m, a, b, 0.003f, 0xd8d0b0);
    vec3 d = v3_sub(b, a);
    for (int i = 0; i < 5; i++) {
        vec3 p = v3_add(a, v3_scale(d, 0.1f + 0.17f * i)), q = v3_add(a, v3_scale(d, 0.1f + 0.17f * i + 0.13f));
        float drop = 0.05f + 0.04f * rnd(seed, i);
        mesh_quad(m, p, q, v3(q.x, q.y - drop, q.z), v3(p.x, p.y - drop, p.z), CLOTH(CLOTHS[i & 3]));
        mesh_quad(m, v3(p.x, p.y - drop, p.z), v3(q.x, q.y - drop, q.z), q, p, CLOTH(CLOTHS[i & 3]));
    }
    mesh_set_detail(m, old);
}

/** Ground of the plot: pale cobbles, or red paving in a pale kerb */
static void plot(mesh *m, float size, int red)
{
    mesh_flat(m, 0.01f, 0.01f, size - 0.01f, size - 0.01f, 0.004f, red ? PATTERN_COLOR(PATTERN_PAVING, PINK) : COBBLES(0xe4e4b8));
}

static void pink(mesh *m, float x0, float z0, float x1, float z1)
{
    mesh_flat(m, x0, z0, x1, z1, 0.009f, PATTERN_COLOR(PATTERN_PAVING, PINK));
}

// ---------------------------------------------------------------------------------------------
// Small villas

static void small_villa(mesh *m, int pic, unsigned int seed)
{
    int first, old;
    plot(m, 2, 0);
    if (pic == 0) {
        static const point KERB[] = { { 0.03f, 0.05f }, { 0.03f, 1.95f }, { 1.17f, 1.95f }, { 1.17f, 1.52f }, { 1.95f, 1.45f }, { 1.95f, 0.05f } };
        static const feature WEST[] = { { 0, 0, 0.1f, 'v' }, { 3, 0.5f, 0.1f, 'v' }, { 3, -0.1f, 0.1f, 'v' }, { 3, -0.6f, 0.1f, 'v' }, { 2, 0.05f, 0.02f, 'p' } };
        static const feature MIDDLE[] = { { 1, -0.1f, 0.2f, 'v' }, { 2, 0, 0.2f, 'v' }, { 3, 0.1f, 0.3f, 'v' } };
        static const point COURT[] = { { 0.55f, 1.62f }, { 0.98f, 1.38f } };
        static const point GARDEN[] = { { 1.36f, 1.22f }, { 1.85f, 1.16f }, { 1.8f, 0.24f }, { 1.26f, 0.3f } };
        pink(m, 0.03f, 0.05f, 1.17f, 1.95f);
        pink(m, 1.17f, 0.05f, 1.95f, 1.48f);
        kerb(m, KERB, 6, 0.035f, 0.03f, 0xf8f4dc, seed);
        // two houses side by side, their roofs sloping away from a dark gap
        first = m->count;
        lean_to(m, 0.46f, 1.66f, 0.31f, 0.47f, WEST, COUNT(WEST), seed);
        settle(m, first, 0.07f, 0.37f, 0, 1.06f);
        first = m->count;
        lean_to(m, 0.42f, 1.08f, 0.62f, 0.46f, MIDDLE, COUNT(MIDDLE), seed + 1);
        // porch with a small pediment
        mesh_box(m, -0.13f, 0, 0.54f, -0.105f, 0.27f, 0.62f, PLASTERED(WHITE), RIM);
        mesh_box(m, 0.045f, 0, 0.54f, 0.07f, 0.27f, 0.62f, PLASTERED(WHITE), RIM);
        shape_roof(m, -0.13f, 0.54f, 0.07f, 0.62f, 0.27f, 0.07f, SHAPE_ROOF_GABLE_Z, 0.02f, TILED(TILE), RIM);
        static const feature DOOR = { 0, -0.03f, 0.03f, 'd' };
        put(m, 0.21f, 0.54f, &DOOR);
        mesh_box(m, -0.14f, 0, 0.62f, 0.08f, 0.03f, 0.7f, PINK, PINK);
        settle(m, first, 0.16f, 1.1f, 0, 0.8f);
        // the wall of the narrow court between them, with its red gate
        garden_wall(m, COURT[0], COURT[1], 0.36f, 0.05f, RIM, 0, seed + 2);
        point front[2] = { { COURT[0][0] + 0.013f, COURT[0][1] + 0.022f }, { COURT[1][0] + 0.013f, COURT[1][1] + 0.022f } };
        on(m, front[0], front[1], 0.42f, 0.01f, 'V');
        mesh_flat(m, 0.58f, 0.3f, 0.95f, 1.45f, 0.012f, SANDY(0x8c7450));
        pot(m, 0.86f, 0.385f, 1.45f, 0.055f, seed);
        pot(m, 0.6f, 0, 1.74f, 0.06f, seed + 1);
        pot(m, 0.76f, 0, 1.66f, 0.045f, seed + 2);
        shrub(m, 0.8f, 0, 1.2f, 0.12f, 0, seed);
        // walled garden with pilasters
        grass(m, 1.3f, 0.3f, 1.8f, 1.16f, 0.012f);
        for (int i = 0; i < 3; i++) {
            const float *a = GARDEN[i], *b = GARDEN[i + 1];
            garden_wall(m, a, b, 0.36f, 0.05f, 0xf0c4b4, 0, seed + 3 + (unsigned int) i);
            int n = i == 1 ? 9 : 5;
            old = mesh_set_detail(m, 1);
            for (int k = 0; k <= n; k++) {
                float t = 0.02f + 0.96f * k / n, w = 0.02f / length(a, b);
                strip(m, a, b, t - w, t + w, 0, 0.36f, 0.036f, PLASTERED(0xfffdf0));
                strip(m, a, b, t + w, t + w * 1.5f, 0, 0.36f, 0.03f, PLASTERED(0xb8ac94));
            }
            mesh_set_detail(m, old);
        }
        roof_tree(m, 1.5f, 0, 0.55f, 0.52f, 0.2f, seed + 5);
        roof_tree(m, 1.64f, 0, 0.42f, 0.42f, 0.14f, seed + 6);
        wash_line(m, v3(1.38f, 0.4f, 1.06f), v3(1.8f, 0.36f, 1.02f), seed);
        return;
    }
    static const point KERB[] = { { 0.03f, 0.05f }, { 0.03f, 1.96f }, { 1.2f, 1.96f } };
    static const point WALL[] = { { 1.2f, 1.93f }, { 1.27f, 1.2f }, { 1.4f, 0.96f }, { 1.94f, 0.88f }, { 1.94f, 0.05f } };
    static const point OUT[] = { { 0.04f, 1.28f }, { 1.5f, 1.28f }, { 1.5f, 0.05f }, { 0.04f, 0.05f } };
    static const point IN[] = { { 0.47f, 0.9f }, { 1.05f, 0.9f }, { 1.05f, 0.46f }, { 0.47f, 0.46f } };
    static const wing WINGS[] = { { 0 }, { 0 }, { 0.4f, 0.56f, 0.36f, 0.5f, 2, 0 }, { 0.4f, 0.56f, 0.36f, 0.5f, 2, 0 } };
    static const feature SOUTH[] = { { 1, 0.02f, 0.0f, 'D' }, { 3, 0, 0.18f, 'v' }, { 2, 0.2f, 0.02f, 'p' }, { 2, -0.2f, 0.2f, 'v' } };
    static const feature PAVILION[] = { { 0, 0.05f, 0.06f, 'v' }, { 1, 0, 0.0f, 'p' }, { 1, -0.2f, 0.12f, 'v' }, { 3, 0.1f, 0.0f, 'p' }, { 2, 0, 0.12f, 'v' } };
    pink(m, 0.03f, 0.05f, 1.2f, 1.96f);
    mesh_flat(m, 1.2f, 0.05f, 1.94f, 0.95f, 0.01f, PATTERN_COLOR(PATTERN_PAVING, 0xf8f0dc));
    kerb(m, KERB, 3, 0.035f, 0.03f, 0xf8f4dc, seed);
    kerb(m, WALL, 5, 0.04f, 0.05f, 0xfcf8e8, seed + 1);
    // wings behind, open to the garden
    ring(m, OUT, IN, WINGS, 0.035f, seed);
    pillars(m, (const float[]) { 0.5f, 0.5f }, (const float[]) { 1.44f, 0.5f }, 6, 0, 0.36f, 0.026f, 1);
    pillars(m, (const float[]) { 0.5f, 0.66f }, (const float[]) { 0.5f, 1.0f }, 3, 0, 0.36f, 0.026f, 1);
    // front house: a gable with an arched door in it, and a portico along the street
    first = m->count;
    house(m, 1.1f, 0.54f, 0.42f, SHAPE_ROOF_GABLE_X, 0.19f, SOUTH, COUNT(SOUTH), seed + 1);
    settle(m, first, 0, 0.56f, 0, 1.34f);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        // rough stones round the door
        float a = (float) M_PI * i / 8;
        mesh_box_c(m, 1.115f, 1.32f + cosf(a) * 0.105f, 0.012f, 0.024f, 0.17f + sinf(a) * 0.1f, 0.21f + sinf(a) * 0.1f, i & 1 ? 0xc8b89c : 0xa09480, 0xc8b89c);
    }
    mesh_set_detail(m, old);
    strip(m, (const float[]) { 0.03f, 1.62f }, (const float[]) { 1.1f, 1.62f }, 0, 1, 0, 0.42f, 0, PLASTERED(0x9c8c74));
    on(m, (const float[]) { 0.03f, 1.622f }, (const float[]) { 1.1f, 1.622f }, 0.3f, 0.0f, 'd');
    on(m, (const float[]) { 0.03f, 1.622f }, (const float[]) { 1.1f, 1.622f }, 0.7f, 0.0f, 'd');
    for (int i = 0; i < 3; i++) {
        on(m, (const float[]) { 0.03f, 1.622f }, (const float[]) { 1.1f, 1.622f }, 0.12f + 0.38f * i, 0.13f, 'v');
    }
    panel(m, v3(-0.0f, 0.3f, 1.94f), v3(1.15f, 0.3f, 1.94f), v3(1.15f, 0.44f, 1.59f), v3(0, 0.44f, 1.59f), 0xdc7442);
    mesh_tri_out(m, v3(1.11f, 0.31f, 1.92f), v3(1.11f, 0.31f, 1.6f), v3(1.11f, 0.44f, 1.6f), v3(0, 0.3f, 1.7f), PLASTERED(WHITE));
    pillars(m, (const float[]) { 0.05f, 1.87f }, (const float[]) { 1.07f, 1.87f }, 5, 0, 0.32f, 0.032f, 1);
    // pavilion with a blue frieze
    first = m->count;
    walls(m, 0.56f, 0.66f, 0, 0.26f, WHITE, PAVILION, COUNT(PAVILION), seed + 2);
    band(m, 0.56f, 0.66f, 0.26f, 0.05f, 0.008f, BLUE);
    band(m, 0.56f, 0.66f, 0.31f, 0.022f, 0.02f, RIM);
    shape_roof(m, -0.27f, -0.32f, 0.27f, 0.32f, 0.325f, 0.12f, SHAPE_ROOF_HIP, 0.0f, TILED(0xe07848), RIM);
    on_wall(m, 0, 0.28f, 0.33f, 0, 0.28f, 0, 0.06f, 0.012f, COBBLES(0xb8b498));
    on_wall(m, 1, 0.28f, 0.33f, 0, 0.33f, 0, 0.06f, 0.012f, COBBLES(0xb8b498));
    settle(m, first, -0.3f, 1.55f, 0, 0.42f);
    // garden
    grass(m, 0.62f, 0.6f, 1.0f, 0.86f, 0.012f);
    grass(m, 1.05f, 0.82f, 1.3f, 1.12f, 0.013f);
    shrub(m, 0.92f, 0, 0.74f, 0.09f, 0, seed);
    pot(m, 1.12f, 0, 0.9f, 0.07f, seed + 1);
    shrub(m, 0.68f, 0, 0.68f, 0.07f, 0, seed + 2);
    pot(m, 0.56f, 0, 0.58f, 0.05f, seed + 3);
    pot(m, 1.72f, 0, 0.84f, 0.05f, seed + 4);
    bedded_tree(m, 1.64f, 1.24f, 0.17f, 0.44f, seed + 2);
    basin(m, 1.28f, 1.62f, 0.12f, 0.14f, 1);
}

// ---------------------------------------------------------------------------------------------
// Medium villas

static void medium_villa(mesh *m, int pic, unsigned int seed)
{
    static const point EDGE[] = { { 0.03f, 0.04f }, { 0.03f, 1.96f }, { 1.96f, 1.96f }, { 1.96f, 0.04f }, { 0.03f, 0.04f } };
    plot(m, 2, 1);
    int first = m->count;
    if (pic == 2) {
        static const feature HOUSE[] = { { 0, 0.42f, 0.24f, 'v' }, { 0, 0.05f, 0.03f, 'V' }, { 0, -0.35f, 0.24f, 'v' }, { 1, 0.12f, 0.3f, 'v' }, { 3, 0, 0.3f, 'v' } };
        static const feature BACK[] = { { 1, 0.1f, 0.3f, 'v' }, { 1, -0.25f, 0.3f, 'v' }, { 2, -0.35f, 0.3f, 'v' }, { 2, 0.35f, 0.3f, 'v' }, { 2, 0, 0.02f, 'V' }, { 3, 0.1f, 0.3f, 'v' }, { 3, -0.2f, 0.3f, 'v' } };
        static const point STEP[] = { { 1.9f, 1.96f }, { 1.82f, 0.66f }, { 1.96f, 0.4f } };
        kerb(m, EDGE, 3, 0.035f, 0.03f, 0xf8f4dc, seed);
        kerb(m, STEP, 3, 0.035f, 0.035f, 0xf0ecd0, seed + 1);
        first = m->count;
        // front garden behind a painted wall
        const point g[4] = { { -0.63f, 0.9f }, { 0.63f, 0.9f }, { 0.63f, 0.5f }, { -0.63f, 0.5f } };
        for (int i = 0; i < 4; i++) {
            if (i == 2) {
                continue;
            }
            const float *a = g[i], *b = g[(i + 1) & 3];
            plaster_wall(m, a, b, 0, 0.35f, 0, seed + (unsigned int) i);
            strip(m, a, b, 0, 1, 0.06f, 0.13f, 0.004f, PLASTERED(RED));
            meander(m, a, b, 0.2f);
        }
        mesh_box(m, -0.63f, 0.3f, 0.85f, 0.63f, 0.352f, 0.898f, PLASTERED(WHITE), RIM);
        mesh_box(m, 0.58f, 0.3f, 0.5f, 0.628f, 0.352f, 0.9f, PLASTERED(WHITE), RIM);
        mesh_box(m, -0.628f, 0.3f, 0.5f, -0.58f, 0.352f, 0.9f, PLASTERED(WHITE), RIM);
        on_wall(m, 2, 0, -0.85f, 0, 0.6f, 0, 0.3f, 0, PLASTERED(0xd0c4a8));
        on_wall(m, 3, -0.58f, 0, 0.7f, 0.19f, 0, 0.3f, 0, PLASTERED(0xd0c4a8));
        on_wall(m, 1, -0.58f, 0, 0.7f, 0.19f, 0, 0.3f, 0, PLASTERED(0xd0c4a8));
        on(m, g[0], g[1], 0.53f, 0.01f, 'p');
        grass(m, -0.58f, 0.52f, 0.58f, 0.85f, 0.012f);
        for (int i = 0; i < 6; i++) {
            shrub(m, -0.44f + 0.12f * i, 0, 0.68f + 0.03f * (i & 1), 0.11f + 0.03f * rnd(seed, i), 0, seed + (unsigned int) i);
        }
        roof_tree(m, -0.4f, 0, 0.66f, 0.46f, 0.14f, seed);
        roof_tree(m, -0.12f, 0, 0.68f, 0.4f, 0.13f, seed + 1);
        // the front house, and the back one with an attic on its roof that slopes inwards
        int part = m->count;
        house(m, 1.26f, 0.52f, 0.47f, SHAPE_ROOF_GABLE_X, 0.21f, HOUSE, COUNT(HOUSE), seed + 1);
        settle(m, part, 0, 0, 0, 0.27f);
        meander(m, (const float[]) { -0.6f, 0.53f }, (const float[]) { 0.6f, 0.53f }, 0.38f);
        part = m->count;
        house(m, 1.26f, 0.86f, 0.46f, SHAPE_ROOF_HIP, 0.18f, BACK, COUNT(BACK), seed + 2);
        settle(m, part, 0, 0, 0, -0.44f);
        const point side[3] = { { 0.63f, 0.53f }, { 0.63f, -0.87f }, { -0.63f, -0.87f } }, west[2] = { { -0.63f, -0.87f }, { -0.63f, 0.53f } };
        for (int i = 0; i < 3; i++) {
            const float *a = i == 2 ? west[0] : side[i], *b = i == 2 ? west[1] : side[i + 1];
            strip(m, a, b, 0, 1, 0.06f, 0.13f, 0.004f, PLASTERED(RED));
            meander(m, a, b, 0.2f);
        }
        part = m->count;
        walls(m, 0.78f, 0.66f, 0.4f, 0.78f, WHITE, 0, 0, seed + 3);
        inward_roof(m, 0.8f, 0.68f, 0.785f, 0.13f, 0.2f, 0.1f, 0, seed + 4);
        settle(m, part, 0, 0.1f, 0, -0.1f);
        settle(m, first, 0.235f, 0.955f, 0, 0.885f);
        basin(m, 1.66f, 0.56f, 0.15f, 0.2f, 2);
        pot(m, 1.44f, 0, 1.82f, 0.07f, seed + 5);
        return;
    }
    static const feature LOW[] = { { 0, -0.35f, 0.02f, 'd' }, { 0, 0, 0.12f, 'v' }, { 0, 0.32f, 0.02f, 'd' }, { 1, 0.1f, 0.02f, 'd' }, { 3, 0.2f, 0.12f, 'v' }, { 3, -0.2f, 0.12f, 'v' } };
    static const feature HIGH[] = { { 0, -0.12f, 0.56f, 'v' }, { 0, 0.2f, 0.56f, 'v' }, { 1, 0.1f, 0.56f, 'v' }, { 1, -0.2f, 0.56f, 'v' }, { 2, 0.1f, 0.56f, 'v' }, { 3, 0.2f, 0.56f, 'v' }, { 3, -0.2f, 0.56f, 'v' } };
    static const point GARDEN[] = { { 1.3f, 1.1f }, { 1.92f, 1.1f }, { 1.94f, 0.05f }, { 0.12f, 0.05f }, { 0.12f, 0.9f } };
    kerb(m, EDGE, 5, 0.035f, 0.03f, 0xf8f4dc, seed);
    // ground floor in a portico on two sides, an upper floor over it
    first = m->count;
    walls(m, 1.02f, 0.78f, 0, 0.5f, 0xb8ac94, LOW, COUNT(LOW), seed);
    settle(m, first, 0, 0.66f, 0, 1.24f);
    static const point OUT[] = { { 0.02f, 1.87f }, { 1.36f, 1.87f }, { 1.36f, 0.86f }, { 0.02f, 0.86f } };
    static const point IN[] = { { 0.2f, 1.66f }, { 1.17f, 1.66f }, { 1.17f, 0.86f }, { 0.2f, 0.86f } };
    static const wing ROOFS[] = { { 0.37f, 0.5f, 0.37f, 1, 3, 0 }, { 0.37f, 0.5f, 0.37f, 1, 3, 0 }, { 0 }, { 0.37f, 0.5f, 0.37f, 1, 3, 0 } };
    ring(m, OUT, IN, ROOFS, 0.03f, seed);
    pillars(m, (const float[]) { 0.05f, 1.83f }, (const float[]) { 1.32f, 1.83f }, 4, 0, 0.38f, 0.04f, 1);
    pillars(m, (const float[]) { 1.32f, 1.38f }, (const float[]) { 1.32f, 1.38f }, 1, 0, 0.38f, 0.04f, 1);
    first = m->count;
    walls(m, 0.98f, 0.82f, 0.46f, 0.76f, WHITE, HIGH, COUNT(HIGH), seed + 1);
    band(m, 0.98f, 0.82f, 0.46f, 0.035f, 0.03f, RIM);
    settle(m, first, 0, 0.68f, 0, 1.27f);
    first = m->count;
    // roof round a small atrium
    slopes(m, 0.53f, 0.45f, 0.74f, 0.33f, 0.21f, 0.93f, -0.02f, 0.06f, v3(0, 0, 0), TILED(TILE));
    slopes(m, 0.53f, 0.45f, 0.74f, 0.48f, 0.4f, 0.735f, 0, 0, v3(0, 3, 0), color_scale(TILE, 0.4f));
    settle(m, first, 0, 0.68f, 0, 1.27f);
    first = m->count;
    slopes(m, 0.335f, 0.215f, 0.92f, 0.335f, 0.215f, 0.965f, 0, 0, v3(0, 0.94f, 0), PLASTERED(RIM));
    inward_roof(m, 0.67f, 0.43f, 0.965f, 0.07f, 0.1f, 0.05f, 0, seed + 2);
    settle(m, first, 0, 0.66f, 0, 1.33f);
    // the garden behind and beside it
    grass(m, 0.14f, 0.07f, 1.9f, 1.08f, 0.012f);
    for (int i = 0; i < 4; i++) {
        garden_wall(m, GARDEN[i], GARDEN[i + 1], i == 0 ? 0.4f : 0.48f, 0.05f, RIM, i <= 1, seed + 3 + (unsigned int) i);
    }
    on(m, (const float[]) { 1.3f, 1.127f }, (const float[]) { 1.92f, 1.127f }, 0.45f, 0.01f, 'p');
    on(m, (const float[]) { 1.965f, 1.1f }, (const float[]) { 1.965f, 0.05f }, 0.7f, 0.25f, 'v');
    // lean-to roofs along the walls
    panel(m, v3(1.62f, 0.33f, 0.1f), v3(1.62f, 0.33f, 1.08f), v3(1.92f, 0.46f, 1.08f), v3(1.92f, 0.46f, 0.1f), TILE);
    pillars(m, (const float[]) { 1.66f, 0.2f }, (const float[]) { 1.66f, 1.0f }, 3, 0, 0.34f, 0.025f, 1);
    first = m->count;
    lean_to(m, 0.52f, 0.76f, 0.6f, 0.46f, 0, 0, seed + 8);
    settle(m, first, 0, 0.42f, 0, 0.47f);
    mesh_flat(m, 1.2f, 0.8f, 1.6f, 1.06f, 0.014f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    mesh_flat(m, 0.8f, 0.34f, 1.55f, 0.46f, 0.014f, PATTERN_COLOR(PATTERN_PAVING, 0xf4ecd0));
    roof_tree(m, 0.96f, 0, 0.62f, 0.62f, 0.22f, seed);
    roof_tree(m, 1.14f, 0, 0.48f, 0.48f, 0.15f, seed + 1);
    shrub(m, 1.4f, 0, 0.62f, 0.09f, 0, seed + 2);
    shrub(m, 1.2f, 0, 0.2f, 0.09f, 0, seed + 3);
    flowers(m, 1.4f, 0.13f, 0.62f, 0.08f, 12, seed);
    pot(m, 0.6f, 0.5f, 0.05f, 0.075f, seed + 4);
    pot(m, 1.9f, 0.5f, 0.08f, 0.08f, seed + 5);
    pot(m, 1.88f, 0.42f, 0.8f, 0.07f, seed + 6);
    pot(m, 1.52f, 0, 1.42f, 0.085f, seed + 7);
    pot(m, 0.68f, 0, 1.78f, 0.07f, seed + 8);
}

// ---------------------------------------------------------------------------------------------
// Large and grand villas

static void large_villa(mesh *m, int pic, unsigned int seed)
{
    int first, old;
    plot(m, 3, 0);
    if (pic == 0) {
        static const point PAVED[] = { { 0.03f, 2.96f }, { 2.96f, 2.96f }, { 2.72f, 0.05f }, { 0.4f, 0.5f } };
        static const point KERB[] = { { 0.05f, 2.96f }, { 2.96f, 2.96f }, { 2.9f, 1.95f }, { 2.76f, 1.7f } }, KERB2[] = { { 2.92f, 1.5f }, { 2.72f, 0.05f } };
        static const point OUT[] = { { 0.53f, 2.82f }, { 2.72f, 2.4f }, { 2.3f, 0.12f }, { 0.12f, 0.56f } };
        static const point IN[] = { { 0.84f, 2.2f }, { 2.06f, 1.96f }, { 1.78f, 0.62f }, { 0.46f, 0.84f } };
        static const wing WINGS[] = { { 0.31f, 0.49f, 0.31f, 0.5f, 1, 0 }, { 0.33f, 0.5f, 0.33f, 0.5f, 1, 0 }, { 0.34f, 0.5f, 0.42f, 0.6f, 1, 0 }, { 0.32f, 0.5f, 0.46f, 0.86f, 1, 0 } };
        static const feature ROOM[] = { { 1, 0.2f, 0.24f, 'v' }, { 0, 0, 0.24f, 'v' }, { 3, 0, 0.02f, 'p' } };
        static const feature PORCH[] = { { 1, -0.05f, 0.0f, 'd' }, { 0, 0, 0.1f, 'v' } };
        quad_floor(m, PAVED, 0.009f, PATTERN_COLOR(PATTERN_PAVING, PINK));
        kerb(m, KERB, 4, 0.035f, 0.03f, 0xf8f4dc, seed);
        kerb(m, KERB2, 2, 0.035f, 0.03f, 0xf8f4dc, seed + 1);
        ring(m, OUT, IN, WINGS, 0.04f, seed);
        // blind arches between white piers along the street
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 8; i++) {
            float t = 0.09f + 0.115f * i;
            strip(m, OUT[0], OUT[1], t - 0.045f, t + 0.045f, 0.03f, 0.2f, 0.004f, PLASTERED(0xe4d8b8));
            strip(m, OUT[0], OUT[1], t - 0.035f, t + 0.035f, 0.2f, 0.235f, 0.004f, PLASTERED(0xe4d8b8));
            strip(m, OUT[0], OUT[1], t - 0.006f, t + 0.006f, 0.1f, 0.19f, 0.006f, WINDOW);
            strip(m, OUT[0], OUT[1], t - 0.055f, t - 0.045f, 0.0f, 0.24f, 0.008f, PLASTERED(0x8c8068));
        }
        strip(m, OUT[0], OUT[1], 0, 1, 0, 0.03f, 0.03f, 0xb05848);
        mesh_set_detail(m, old);
        on(m, OUT[1], OUT[2], 0.13f, 0.12f, 'v');
        for (int i = 0; i < 3; i++) {
            on(m, IN[3], IN[0], 0.2f + 0.28f * i, 0.0f, 'V');
            on(m, OUT[3], OUT[0], 0.2f + 0.3f * i, 0.16f, 'v');
            on(m, OUT[2], OUT[3], 0.2f + 0.3f * i, 0.16f, 'v');
        }
        on(m, IN[2], IN[3], 0.72f, 0.0f, 'V');
        // a wing across the court; west of it the garden, east of it a yard
        first = m->count;
        lean_to(m, 0.42f, 1.2f, 0.47f, 0.3f, 0, 0, seed + 3);
        settle(m, first, 0.18f, 1.52f, 0, 1.42f);
        const point g[4] = { { 0.84f, 2.08f }, { 1.3f, 1.98f }, { 1.12f, 0.8f }, { 0.52f, 0.9f } };
        quad_floor(m, g, 0.012f, PATTERN_COLOR(PATTERN_GRASS, 0x7ca03c));
        const point way[4] = { { 0.92f, 2.02f }, { 1.0f, 2.02f }, { 0.78f, 0.92f }, { 0.7f, 0.92f } };
        quad_floor(m, way, 0.015f, PATTERN_COLOR(PATTERN_PAVING, 0xf4ecd4));
        shrub(m, 1.08f, 0, 1.78f, 0.13f, 0, seed);
        shrub(m, 0.82f, 0, 1.84f, 0.1f, 0, seed + 1);
        shrub(m, 1.06f, 0, 1.4f, 0.13f, 0, seed + 2);
        roof_tree(m, 1.1f, 0, 1.6f, 0.4f, 0.16f, seed + 3);
        flowers(m, 0.96f, 0.012f, 1.3f, 0.14f, 14, seed);
        first = m->count;
        shape_pool(m, -0.19f, -0.1f, 0.19f, 0.1f, 0, 0.06f, 0xf8f0dc, WATER);
        settle(m, first, 0.2f, 0.88f, 0, 1.04f);
        // taller rooms on the right, with a porch
        first = m->count;
        house(m, 0.74f, 0.66f, 0.45f, SHAPE_ROOF_GABLE_X, 0.21f, ROOM, COUNT(ROOM), seed + 4);
        settle(m, first, 0.2f, 2.29f, 0, 1.4f);
        first = m->count;
        house(m, 0.34f, 0.5f, 0.25f, SHAPE_ROOF_GABLE_X, 0.15f, PORCH, COUNT(PORCH), seed + 5);
        settle(m, first, 0.2f, 2.66f, 0, 1.28f);
        bedded_tree(m, 2.62f, 2.66f, 0.17f, 0.46f, seed + 6);
        bedded_tree(m, 2.62f, 0.52f, 0.13f, 0.32f, seed + 7);
        jars(m, (const float[]) { 2.72f, 1.86f }, 1, 0, seed);
        return;
    }
    static const point PAVED[] = { { 0.5f, 2.96f }, { 2.96f, 2.96f }, { 2.96f, 0.05f }, { 0.3f, 2.2f } };
    static const point KERB[] = { { 0.5f, 2.96f }, { 2.96f, 2.96f }, { 2.96f, 0.04f } };
    static const point OUT[] = { { 0.7f, 2.95f }, { 2.87f, 2.13f }, { 2.34f, 0.18f }, { 0.05f, 1.02f } };
    static const point IN[] = { { 1.0f, 2.1f }, { 2.12f, 1.68f }, { 1.82f, 0.74f }, { 0.62f, 1.16f } };
    static const wing WINGS[] = { { 0.32f, 0.52f, 0.3f, 0.5f, 1, 0 }, { 0.32f, 0.52f, 0.3f, 0.5f, 1, 0 }, { 0.34f, 0.52f, 0.3f, 0.45f, 1, 0 }, { 0.32f, 0.52f, 0.3f, 0.45f, 1, 0 } };
    static const point GARDEN[] = { { 2.87f, 2.13f }, { 2.9f, 0.06f }, { 2.36f, 0.2f } };
    static const feature HALL[] = { { 0, 0, 0.6f, 'v' }, { 1, 0.05f, 0.3f, 'v' }, { 1, -0.2f, 0.3f, 'v' }, { 3, 0, 0.3f, 'v' }, { 2, 0, 0.3f, 'v' }, { 0, 0, 0.02f, 'd' } };
    quad_floor(m, PAVED, 0.009f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    kerb(m, KERB, 3, 0.035f, 0.03f, 0xf8f4dc, seed);
    ring(m, OUT, IN, WINGS, 0.04f, seed);
    // the open middle of the front: red piers, white columns, a strip of coloured tiles
    for (int i = 0; i < 5; i++) {
        float t = 0.24f + 0.125f * i;
        if (i < 4) {
            strip(m, OUT[0], OUT[1], t, t + 0.125f, 0.01f, 0.26f, 0.004f, WINDOW);
            float s = t + 0.085f, x = OUT[0][0] + (OUT[1][0] - OUT[0][0]) * s + 0.012f, z = OUT[0][1] + (OUT[1][1] - OUT[0][1]) * s + 0.03f;
            pillar(m, x, z, 0, 0.3f, 0.026f, 0);
        }
        strip(m, OUT[0], OUT[1], t - 0.016f, t + 0.016f, 0, 0.3f, 0.02f, PLASTERED(0xa04838));
    }
    old = mesh_set_detail(m, 1);
    first = m->count;
    static const color_t TILES[4] = { 0x4c88c0, 0xe88850, 0xf4ecd8, 0xc85838 };
    for (int i = 0; i < 40; i++) {
        float x = -1.12f + 0.056f * i;
        mesh_flat(m, x, 0, x + 0.054f, 0.06f, 0.012f, TILES[(i * 7 + i / 5) & 3]);
    }
    to_wall(m, first, (const float[]) { 0.7f, 2.98f }, (const float[]) { 2.9f, 2.17f }, 0.5f);
    mesh_set_detail(m, old);
    for (int i = 0; i < 3; i++) {
        on(m, OUT[2], OUT[3], 0.2f + 0.3f * i, 0.16f, 'v');
        on(m, OUT[3], OUT[0], 0.2f + 0.3f * i, 0.16f, 'v');
        on(m, OUT[1], OUT[2], 0.2f + 0.25f * i, 0.0f, 'V');
    }
    // garden on the right in a wall
    for (int i = 0; i < 2; i++) {
        garden_wall(m, GARDEN[i], GARDEN[i + 1], 0.29f, 0.05f, 0xc8603c, 0, seed + 5 + (unsigned int) i);
    }
    on(m, (const float[]) { 2.897f, 2.13f }, (const float[]) { 2.927f, 0.06f }, 0.55f, 0.01f, 'p');
    shrub(m, 2.72f, 0, 0.5f, 0.15f, 0, seed);
    roof_tree(m, 2.62f, 0, 0.34f, 0.44f, 0.17f, seed + 1);
    pot(m, 2.78f, 0, 0.95f, 0.07f, seed + 2);
    // the court with a small wing across, and the hall
    const point g[4] = { { 1.02f, 2.08f }, { 2.1f, 1.68f }, { 1.82f, 0.76f }, { 0.64f, 1.18f } };
    quad_floor(m, g, 0.012f, PATTERN_COLOR(PATTERN_GRASS, 0x7ca03c));
    first = m->count;
    house(m, 0.62f, 0.3f, 0.28f, SHAPE_ROOF_GABLE_X, 0.13f, 0, 0, seed + 6);
    settle(m, first, 0.35f, 1.24f, 0, 1.78f);
    first = m->count;
    mesh_flat(m, -0.35f, 0.2f, 0.35f, 0.62f, 0.016f, PATTERN_COLOR(PATTERN_PAVING, 0xf8f4e4));
    house(m, 0.5f, 0.66f, 0.58f, SHAPE_ROOF_GABLE_Z, 0.19f, HALL, COUNT(HALL), seed + 7);
    panel(m, v3(-0.29f, 0.33f, 0.6f), v3(0.29f, 0.33f, 0.6f), v3(0.29f, 0.5f, 0.33f), v3(-0.29f, 0.5f, 0.33f), 0xe07c4c);
    pillars(m, (const float[]) { -0.22f, 0.54f }, (const float[]) { 0.22f, 0.54f }, 3, 0, 0.35f, 0.03f, 0);
    settle(m, first, 0.33f, 1.38f, 0, 0.78f);
    roof_tree(m, 0.94f, 0, 1.5f, 0.5f, 0.18f, seed + 3);
    shrub(m, 1.76f, 0, 1.56f, 0.12f, 0, seed + 4);
    shrub(m, 1.9f, 0, 1.4f, 0.1f, 0, seed + 5);
    pot(m, 1.62f, 0, 1.36f, 0.06f, seed + 6);
    flowers(m, 1.8f, 0.014f, 1.56f, 0.14f, 14, seed);
}

// ---------------------------------------------------------------------------------------------
// Palaces

/** Block of rooms with straight sides and a flat top */
static void block(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, int red_foot, unsigned int seed)
{
    const point p[4] = { { x0, z1 }, { x1, z1 }, { x1, z0 }, { x0, z0 } };
    for (int i = 0; i < 4; i++) {
        plaster_wall(m, p[i], p[(i + 1) & 3], y0, y1, red_foot, seed + (unsigned int) i);
    }
    mesh_flat(m, x0, z0, x1, z1, y1, PATTERN_COLOR(PATTERN_PAVING, 0xf8f0dc));
}

/** Coloured floor: frames of orange, white and blue round a flower */
static void mosaic(mesh *m, float x0, float z0, float x1, float z1, float y)
{
    static const color_t FRAMES[6] = { 0xfcf4e0, 0xe88c4c, 0xfcf4e0, 0x4c74b0, 0xf0b868, 0xc8503c };
    float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, hx = (x1 - x0) / 2, hz = (z1 - z0) / 2;
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        float f = 1 - 0.13f * i;
        mesh_flat(m, cx - hx * f, cz - hz * f, cx + hx * f, cz + hz * f, y + 0.001f * i, FRAMES[i]);
    }
    for (int i = 0; i < 8; i++) {
        float a = (float) M_PI * i / 4, b = a + 0.25f, c = a - 0.25f;
        mesh_tri_out(m, v3(cx, y + 0.008f, cz), v3(cx + cosf(b) * hx * 0.3f, y + 0.008f, cz + sinf(b) * hz * 0.3f), v3(cx + cosf(c) * hx * 0.3f, y + 0.008f, cz + sinf(c) * hz * 0.3f),
            v3(cx, y - 1, cz), i & 1 ? 0xfcf4e0 : 0xf0b868);
    }
    mesh_set_detail(m, old);
}

/** White balustrade round a terrace; `sides` as bits: 1 south, 2 east, 4 north, 8 west */
static void balustrade(mesh *m, float x0, float z0, float x1, float z1, float y, float h, int sides)
{
    const point p[4] = { { x0, z1 }, { x1, z1 }, { x1, z0 }, { x0, z0 } };
    for (int i = 0; i < 4; i++) {
        if (sides & 1 << i) {
            rail(m, p[i][0], p[i][1], p[(i + 1) & 3][0], p[(i + 1) & 3][1], y, h, RIM);
        }
    }
}

static void conifer(mesh *m, float x, float y, float z, float h, unsigned int seed)
{
    shape_fir(m, x, z, y, h, h * 0.25f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x1c6048), 0x5c4030);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        leaves(m, x, y + h * (0.32f + 0.22f * i), z, h * (0.26f - 0.06f * i), h * 0.07f, 12, seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

/** Round basin with a small figure on a column in the middle */
static void fountain(mesh *m, float x, float y, float z, float r)
{
    float rr[] = { r, r, r * 1.06f, r * 0.86f, r * 0.84f }, hh[] = { 0, 0.05f, 0.07f, 0.07f, 0.04f };
    shape_lathe(m, x, y, z, rr, hh, 5, 14, 0xf6f2e4, 0);
    mesh_cylinder(m, x, z, r * 0.85f, y + 0.045f, y + 0.05f, 14, WATER, WATER);
    float cr[] = { 0.03f, 0.02f, 0.05f, 0.03f }, ch[] = { 0.04f, 0.13f, 0.16f, 0.17f };
    shape_lathe(m, x, y, z, cr, ch, 4, 8, 0xe4e4ec, 2);
    shape_statue_figure(m, x, z, y + 0.17f, 0.15f, 0xdcdce8);
}

/** Half columns on a wall at even distances, on red feet if asked */
static void pilasters(mesh *m, const float *a, const float *b, float t0, float t1, int count, float y1, int pedestals)
{
    float len = length(a, b), nx = -(b[1] - a[1]) / len, nz = (b[0] - a[0]) / len;
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? t0 + (t1 - t0) * i / (count - 1) : t0, x = a[0] + (b[0] - a[0]) * t + nx * 0.02f, z = a[1] + (b[1] - a[1]) * t + nz * 0.02f;
        float foot = 0;
        if (pedestals) {
            foot = 0.16f;
            mesh_box_c(m, x + nx * 0.02f, z + nz * 0.02f, 0.036f, 0.036f, 0, 0.13f, 0xf4ecd8, 0xf4ecd8);
            mesh_box_c(m, x + nx * 0.02f, z + nz * 0.02f, 0.042f, 0.042f, 0.13f, foot, 0xd06050, 0xd87060);
        }
        pillar(m, x, z, foot, y1, 0.028f, 0);
    }
}

static void small_palace(mesh *m, unsigned int seed)
{
    static const point PAVED[] = { { 0.03f, 2.7f }, { 2.76f, 2.95f }, { 2.95f, 0.05f }, { 0.12f, 0.1f } };
    static const point KERB[] = { { 0.1f, 0.1f }, { 0.03f, 2.7f }, { 2.76f, 2.95f }, { 2.95f, 0.05f } };
    static const feature FRONT[] = { { 1, 0.1f, 0.3f, 'v' }, { 3, 0.1f, 0.3f, 'v' }, { 3, -0.2f, 0.3f, 'v' }, { 2, 0.3f, 0.02f, 'V' }, { 2, -0.6f, 0.3f, 'v' } };
    static const feature TOWER[] = { { 1, 0.05f, 0.68f, 'v' }, { 0, 0.05f, 0.62f, 'v' }, { 3, 0, 0.7f, 'v' }, { 2, 0, 0.7f, 'v' }, { 1, -0.1f, 0.0f, 'V' } };
    static const feature ROOM[] = { { 1, 0.05f, 0.2f, 'v' }, { 3, 0.1f, 0.18f, 'v' }, { 2, 0, 0.2f, 'v' }, { 0, -0.05f, 0.0f, 'V' } };
    static const feature PORCH[] = { { 1, 0, 0.0f, 'd' } };
    static const float GABLES[4] = { -0.97f, -0.29f, 0.45f, 0.97f };
    plot(m, 3, 0);
    quad_floor(m, PAVED, 0.009f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    kerb(m, KERB, 4, 0.04f, 0.035f, 0xf8f4dc, seed);
    // front: half columns on both sides of an open hall, three gables over it
    int first = m->count;
    walls(m, 1.94f, 0.84f, 0, 0.62f, WHITE, FRONT, COUNT(FRONT), seed);
    band(m, 1.94f, 0.84f, 0.56f, 0.03f, 0.035f, RIM);
    band(m, 1.94f, 0.84f, 0.61f, 0.03f, 0.05f, RIM);
    for (int i = 0; i < 3; i++) {
        shape_roof(m, GABLES[i], -0.42f, GABLES[i + 1], 0.42f, 0.635f, 0.15f, SHAPE_ROOF_GABLE_Z, 0.045f, TILED(color_vary(TILE, seed + (unsigned int) i, 0.03f)), PLASTERED(RIM));
        // pale verge along the pediment
        float mid = (GABLES[i] + GABLES[i + 1]) / 2;
        int old = mesh_set_detail(m, 1);
        decor_beam(m, v3(GABLES[i], 0.64f, 0.47f), v3(mid, 0.8f, 0.47f), 0.016f, RIM);
        decor_beam(m, v3(GABLES[i + 1], 0.64f, 0.47f), v3(mid, 0.8f, 0.47f), 0.016f, RIM);
        mesh_set_detail(m, old);
    }
    const point fa = { -0.97f, 0.42f }, fb = { 0.97f, 0.42f };
    strip(m, fa, fb, 0.31f, 0.7f, 0.02f, 0.5f, 0.004f, WINDOW);
    strip(m, fa, fb, 0.31f, 0.7f, 0.0f, 0.03f, 0.05f, PINK);
    for (int i = 0; i < 2; i++) {
        strip(m, fa, fb, 0.42f + 0.17f * i, 0.46f + 0.17f * i, 0.02f, 0.44f, 0.008f, PATTERN_COLOR(PATTERN_WOOD, 0xa06840));
    }
    pilasters(m, fa, fb, 0.02f, 0.29f, 5, 0.56f, 0);
    pilasters(m, fa, fb, 0.38f, 0.63f, 3, 0.56f, 0);
    pilasters(m, fa, fb, 0.72f, 0.98f, 5, 0.56f, 0);
    settle(m, first, -0.085f, 1.52f, 0, 2.3f);
    // terrace with a coloured floor, and the tower behind it
    block(m, 0.56f, 0.95f, 1.12f, 1.88f, 0, 0.54f, 0, seed + 1);
    mosaic(m, 0.64f, 1.02f, 1.04f, 1.84f, 0.545f);
    const point west[2] = { { 0.57f, 0.95f }, { 0.57f, 1.88f } }, east[2] = { { 1.1f, 1.88f }, { 1.1f, 0.95f } };
    for (int i = 0; i < 2; i++) {
        const point *p = i ? east : west;
        first = m->count;
        mesh_box(m, -0.465f, 0.54f, -0.025f, 0.465f, 0.62f, 0.025f, PLASTERED(0xe4c0a4), TILED(0xa85038));
        to_wall(m, first, p[0], p[1], 0.5f);
        on(m, p[0], p[1], 0.3f, 0.2f, 'v');
        on(m, p[0], p[1], 0.7f, 0.0f, 'V');
    }
    pot(m, 0.96f, 0.55f, 1.74f, 0.08f, seed);
    pot(m, 0.7f, 0.55f, 1.06f, 0.08f, seed + 1);
    first = m->count;
    house(m, 0.62f, 0.68f, 0.9f, SHAPE_ROOF_HIP, 0.19f, TOWER, COUNT(TOWER), seed + 2);
    settle(m, first, 0, 0.88f, 0, 0.62f);
    // wing at the back, open to the garden
    static const point OUT[] = { { 1.18f, 1.0f }, { 2.2f, 1.0f }, { 2.2f, 0.2f }, { 1.18f, 0.2f } }, IN[] = { { 1.2f, 0.9f }, { 2.1f, 0.9f }, { 2.1f, 0.6f }, { 1.2f, 0.6f } };
    static const wing WING[] = { { 0 }, { 0 }, { 0.5f, 0.56f, 0.34f, 0.12f, 1, 0 }, { 0 } };
    ring(m, OUT, IN, WING, 0.03f, seed + 3);
    pillars(m, (const float[]) { 1.4f, 0.68f }, (const float[]) { 2.0f, 0.68f }, 4, 0, 0.31f, 0.024f, 0);
    for (int i = 0; i < 3; i++) {
        on(m, (const float[]) { 1.2f, 0.601f }, (const float[]) { 2.1f, 0.601f }, 0.25f + 0.27f * i, 0.0f, 'V');
    }
    first = m->count;
    house(m, 0.64f, 0.64f, 0.38f, SHAPE_ROOF_HIP, 0.17f, ROOM, COUNT(ROOM), seed + 4);
    settle(m, first, 0, 2.42f, 0, 0.5f);
    // east wall with its gatehouse
    const point ea = { 2.6f, 1.95f }, eb = { 2.72f, 0.8f };
    garden_wall(m, ea, eb, 0.29f, 0.06f, 0xb85838, 0, seed + 5);
    on(m, (const float[]) { 2.633f, 1.95f }, (const float[]) { 2.753f, 0.8f }, 0.16f, 0.12f, 'v');
    first = m->count;
    house(m, 0.24f, 0.3f, 0.22f, SHAPE_ROOF_GABLE_X, 0.12f, PORCH, COUNT(PORCH), seed + 6);
    settle(m, first, 0.1f, 2.74f, 0, 1.25f);
    // garden in four beds
    mesh_flat(m, 1.13f, 0.6f, 2.6f, 1.9f, 0.012f, PATTERN_COLOR(PATTERN_PAVING, 0xf8f0dc));
    grass(m, 1.95f, 1.24f, 2.56f, 1.84f, 0.015f);
    grass(m, 1.95f, 0.88f, 2.56f, 1.14f, 0.015f);
    grass(m, 1.16f, 1.24f, 1.85f, 1.84f, 0.015f);
    grass(m, 1.16f, 0.74f, 1.85f, 1.14f, 0.015f);
    fountain(m, 1.86f, 0.015f, 1.42f, 0.14f);
    roof_tree(m, 1.34f, 0, 1.4f, 0.44f, 0.18f, seed + 2);
    shrub(m, 1.3f, 0, 1.66f, 0.11f, 0, seed + 3);
    conifer(m, 1.4f, 0, 0.92f, 0.62f, seed + 4);
    shrub(m, 1.66f, 0, 1.02f, 0.08f, 0, seed + 5);
    shrub(m, 2.4f, 0, 1.6f, 0.08f, 0, seed + 6);
    pot(m, 2.0f, 0, 0.72f, 0.05f, seed + 7);
}

static void medium_palace(mesh *m, unsigned int seed)
{
    static const point EDGE[] = { { 0.03f, 0.04f }, { 0.03f, 2.96f }, { 2.96f, 2.96f }, { 2.96f, 0.04f }, { 0.03f, 0.04f } };
    static const point OUT[] = { { 0.25f, 2.86f }, { 2.7f, 2.86f }, { 2.7f, 0.12f }, { 0.25f, 0.12f } };
    static const point IN[] = { { 0.78f, 2.42f }, { 2.1f, 2.42f }, { 2.1f, 0.9f }, { 0.78f, 0.9f } };
    static const wing WINGS[] = { { 0.3f, 0.54f, 0.48f, 0.78f, 4, 0 }, { 0 }, { 0.42f, 0.6f, 0.34f, 0.42f, 2, 1 }, { 0.42f, 0.6f, 0.34f, 0.42f, 2, 1 } };
    plot(m, 3, 1);
    kerb(m, EDGE, 5, 0.04f, 0.035f, 0xf8f4dc, seed);
    ring(m, OUT, IN, WINGS, 0.035f, seed);
    pillars(m, (const float[]) { 0.29f, 2.8f }, (const float[]) { 2.66f, 2.8f }, 10, 0, 0.31f, 0.033f, 0);
    pillars(m, (const float[]) { 0.75f, 2.3f }, (const float[]) { 0.75f, 0.98f }, 6, 0, 0.35f, 0.026f, 1);
    pillars(m, (const float[]) { 0.95f, 0.87f }, (const float[]) { 2.0f, 0.87f }, 5, 0, 0.35f, 0.026f, 1);
    const point shops[2] = { { 0.25f, 2.68f }, { 2.7f, 2.68f } };
    plaster_wall(m, shops[0], shops[1], 0, 0.38f, 1, seed + 5);
    for (int i = 0; i < 9; i++) {
        // open rooms behind the columns
        strip(m, shops[0], shops[1], 0.03f + 0.107f * i, 0.11f + 0.107f * i, 0.0f, 0.3f, 0.005f, WINDOW);
    }
    for (int i = 0; i < 4; i++) {
        on(m, OUT[2], OUT[3], 0.15f + 0.22f * i, 0.2f, 'v');
        on(m, OUT[3], OUT[0], 0.15f + 0.22f * i, 0.2f, 'v');
        on(m, (const float[]) { 0.476f, 2.4f }, (const float[]) { 0.476f, 0.9f }, 0.12f + 0.25f * i, 0.0f, 'V');
    }
    // pale coping on the ridge of the front roof
    mesh_box(m, 0.6f, 0.53f, 2.49f, 2.1f, 0.575f, 2.54f, PLASTERED(RIM), RIM);
    // east side: a terrace at the corner, taller rooms, a second terrace
    block(m, 2.1f, 1.92f, 2.72f, 2.56f, 0, 0.5f, 1, seed + 1);
    mosaic(m, 2.16f, 1.98f, 2.66f, 2.5f, 0.505f);
    balustrade(m, 2.12f, 1.94f, 2.7f, 2.54f, 0.5f, 0.1f, 11);
    block(m, 2.08f, 0.38f, 2.7f, 1.3f, 0, 0.52f, 1, seed + 2);
    mosaic(m, 2.16f, 0.46f, 2.62f, 1.22f, 0.525f);
    balustrade(m, 2.1f, 0.4f, 2.68f, 1.28f, 0.52f, 0.12f, 15);
    pot(m, 2.16f, 0.52f, 0.46f, 0.08f, seed);
    int first = m->count;
    lean_to(m, 0.68f, 0.6f, 0.5f, 0.73f, 0, 0, seed + 3);
    for (int s = -1; s <= 1; s += 2) {
        int old = mesh_set_detail(m, 1);
        decor_beam(m, v3(-0.37f, 0.52f, 0.33f * s), v3(0.37f, 0.77f, 0.33f * s), 0.018f, RIM);
        mesh_set_detail(m, old);
    }
    settle(m, first, EAST, 2.38f, 0, 1.6f);
    mesh_box(m, 2.05f, 0, 1.24f, 2.71f, 0.76f, 1.3f, PLASTERED(WHITE), RIM);
    on(m, (const float[]) { 2.724f, 2.56f }, (const float[]) { 2.724f, 1.92f }, 0.62f, 0.02f, 'd');
    strip(m, (const float[]) { 2.724f, 2.56f }, (const float[]) { 2.724f, 1.92f }, 0.52f, 0.72f, 0.3f, 0.34f, 0.01f, RED);
    on(m, (const float[]) { 2.704f, 1.3f }, (const float[]) { 2.704f, 0.38f }, 0.6f, 0.24f, 'v');
    // porch over the entrance
    on(m, (const float[]) { 2.704f, 1.6f }, (const float[]) { 2.704f, 1.1f }, 0.5f, 0.02f, 'D');
    first = m->count;
    shape_roof(m, -0.3f, -0.17f, 0.3f, 0.19f, 0.34f, 0.13f, SHAPE_ROOF_GABLE_Z, 0.04f, TILED(0xe07c4c), PLASTERED(RIM));
    mesh_box(m, -0.3f, 0.31f, -0.17f, 0.3f, 0.34f, 0.19f, RIM, RIM);
    pillar(m, -0.26f, 0.15f, 0, 0.32f, 0.032f, 1);
    pillar(m, 0.26f, 0.15f, 0, 0.32f, 0.032f, 1);
    settle(m, first, EAST, 2.72f, 0, 1.38f);
    // court
    mesh_flat(m, 0.52f, 0.52f, 2.1f, 2.42f, 0.012f, PATTERN_COLOR(PATTERN_PAVING, 0xf8f0dc));
    grass(m, 0.9f, 1.02f, 1.96f, 1.72f, 0.015f);
    grass(m, 0.9f, 1.86f, 1.4f, 2.34f, 0.015f);
    patch(m, 1.5f, 0.018f, 1.62f, 0.2f, 0.16f, 12, PATTERN_COLOR(PATTERN_GRASS, 0x9cb84c), seed);
    conifer(m, 1.1f, 0, 1.2f, 0.8f, seed);
    conifer(m, 1.36f, 0, 1.12f, 0.72f, seed + 1);
    conifer(m, 1.68f, 0, 1.14f, 0.64f, seed + 2);
    conifer(m, 1.02f, 0, 1.5f, 0.6f, seed + 3);
    shrub(m, 1.5f, 0, 1.5f, 0.09f, 0, seed + 4);
    shrub(m, 1.06f, 0, 2.04f, 0.09f, 0, seed + 5);
    shape_pool(m, 1.5f, 1.94f, 1.9f, 2.24f, 0, 0.05f, 0xf4e4cc, WATER);
    flowers(m, 1.5f, 0.02f, 1.64f, 0.16f, 12, seed);
}

static void large_palace(mesh *m, unsigned int seed)
{
    static const point PAVED[] = { { 0.02f, 3.86f }, { 3.86f, 3.86f }, { 3.86f, 0.05f }, { 0.02f, 0.05f } };
    static const point KERB[] = { { 0.03f, 3.86f }, { 3.86f, 3.86f }, { 3.86f, 0.04f } };
    static const point OUT[] = { { 0.1f, 3.74f }, { 2.3f, 3.74f }, { 3.0f, 0.12f }, { 0.1f, 0.12f } };
    static const point IN[] = { { 0.46f, 3.04f }, { 2.42f, 3.04f }, { 2.9f, 0.48f }, { 0.46f, 0.48f } };
    static const wing WINGS[] = { { 0.8f, 1.02f, 0.8f, 0.5f, 1, 1 }, { 0 }, { 0.82f, 1.02f, 0.98f, 0.86f, 1, 1 }, { 0.8f, 1.02f, 0.98f, 0.86f, 1, 1 } };
    static const point OUT2[] = { { 2.3f, 3.74f }, { 3.12f, 3.74f }, { 3.12f, 2.7f }, { 2.3f, 2.7f } };
    static const point IN2[] = { { 2.5f, 3.36f }, { 2.78f, 3.36f }, { 2.78f, 3.08f }, { 2.5f, 3.08f } };
    static const wing WINGS2[] = { { 0.8f, 1.02f, 0.9f, 0.8f, 1, 1 }, { 0.8f, 1.02f, 0.9f, 0.8f, 1, 1 }, { 0.8f, 1.02f, 0.9f, 0.8f, 1, 0 }, { 0.9f, 1.02f, 0.9f, 0.8f, 1, 0 } };
    static const point OUT3[] = { { 0.9f, 2.16f }, { 2.02f, 2.16f }, { 2.02f, 1.0f }, { 0.9f, 1.0f } };
    static const point IN3[] = { { 1.2f, 1.86f }, { 1.72f, 1.86f }, { 1.72f, 1.3f }, { 1.2f, 1.3f } };
    static const wing INWARD[] = { { 0.8f, 0.82f, 0.64f, 0.06f, 1, 0 }, { 0.8f, 0.82f, 0.64f, 0.06f, 1, 0 }, { 0.8f, 0.82f, 0.64f, 0.06f, 1, 0 }, { 0.8f, 0.82f, 0.64f, 0.06f, 1, 0 } };
    static const feature HALL[] = { { 0, 0.05f, 0.2f, 'v' }, { 0, -0.05f, 1.0f, 'v' }, { 2, 0, 1.0f, 'v' }, { 3, 0.6f, 1.05f, 'v' }, { 3, 0, 1.05f, 'v' }, { 3, -0.6f, 1.05f, 'v' } };
    const float floor = 0.42f;
    plot(m, 4, 0);
    quad_floor(m, PAVED, 0.009f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    kerb(m, KERB, 3, 0.04f, 0.035f, 0xf8f4dc, seed);
    // wings on the street with an open gallery upstairs
    ring(m, OUT, IN, WINGS, 0.05f, seed);
    ring(m, OUT2, IN2, WINGS2, 0.05f, seed + 20);
    const float *sw = OUT[0], *se = OUT2[1], *ne = OUT2[2];
    strip(m, sw, se, 0.015f, 0.985f, 0.41f, 0.77f, 0.005f, WINDOW);
    strip(m, sw, se, 0, 1, 0.39f, 0.41f, 0.06f, RIM);
    strip(m, sw, se, 0, 1, 0.76f, 0.78f, 0.012f, 0xb84838);
    strip(m, se, ne, 0.03f, 0.97f, 0.41f, 0.77f, 0.005f, WINDOW);
    strip(m, se, ne, 0, 1, 0.76f, 0.78f, 0.012f, 0xb84838);
    mesh_box(m, sw[0], 0.38f, sw[1], se[0] + 0.05f, 0.41f, sw[1] + 0.055f, RIM, RIM);
    mesh_box(m, se[0], 0.38f, ne[1], se[0] + 0.05f, 0.41f, se[1], RIM, RIM);
    pillars(m, (const float[]) { 0.14f, 3.775f }, (const float[]) { 3.13f, 3.775f }, 15, 0.41f, 0.8f, 0.026f, 0);
    pillars(m, (const float[]) { 3.15f, 3.6f }, (const float[]) { 3.15f, 2.76f }, 5, 0.41f, 0.8f, 0.026f, 0);
    on(m, sw, se, 0.72f, 0.01f, 'p');
    for (int i = 0; i < 6; i++) {
        on(m, OUT[2], OUT[3], 0.1f + 0.16f * i, 0.55f, 'v');
        on(m, OUT[3], OUT[0], 0.1f + 0.16f * i, 0.55f, 'v');
    }
    // the raised court: painted walls, terraces with balustrades
    mesh_flat(m, 0.46f, 0.48f, 2.9f, 3.04f, floor, PATTERN_COLOR(PATTERN_PAVING, 0xf4ecd8));
    strip(m, IN[3], IN[2], 0, 1, 0.68f, 0.73f, 0.004f, RED);
    strip(m, IN[0], IN[3], 0, 1, 0.68f, 0.73f, 0.004f, RED);
    meander(m, IN[3], IN[2], 0.8f);
    meander(m, IN[0], IN[3], 0.8f);
    on(m, IN[3], IN[2], 0.05f, floor, 'V');
    on(m, IN[3], IN[2], 0.35f, floor, 'v');
    ring(m, OUT3, IN3, INWARD, 0.0f, seed + 30);
    mesh_flat(m, 1.2f, 1.3f, 1.72f, 1.86f, floor + 0.01f, PATTERN_COLOR(PATTERN_GRASS, 0x3c5c28));
    conifer(m, 1.46f, floor, 1.58f, 0.68f, seed);
    shrub(m, 1.32f, floor, 1.72f, 0.09f, 0, seed + 1);
    shrub(m, 1.6f, floor, 1.42f, 0.09f, 0, seed + 2);
    balustrade(m, 0.62f, 0.94f, 0.84f, 2.1f, floor + 0.14f, 0.12f, 2);
    mesh_box(m, 0.46f, floor, 0.9f, 0.86f, floor + 0.14f, 2.12f, PLASTERED(WHITE), RIM);
    pot(m, 0.62f, floor + 0.14f, 1.5f, 0.07f, seed + 3);
    balustrade(m, 0.9f, 0.56f, 2.1f, 0.86f, floor + 0.14f, 0.12f, 1);
    mesh_box(m, 0.46f, floor, 0.48f, 2.1f, floor + 0.14f, 0.88f, PLASTERED(WHITE), RIM);
    pot(m, 1.5f, floor + 0.14f, 0.7f, 0.08f, seed + 4);
    pot(m, 1.9f, floor + 0.14f, 0.74f, 0.07f, seed + 5);
    mosaic(m, 0.98f, 2.24f, 1.6f, 2.9f, floor + 0.004f);
    balustrade(m, 0.94f, 2.2f, 1.64f, 2.94f, floor, 0.14f, 7);
    fountain(m, 1.29f, floor + 0.012f, 2.57f, 0.13f);
    int first = m->count;
    lean_to(m, 0.42f, 0.84f, 0.92f, 0.72f, 0, 0, seed + 6);
    settle(m, first, 0, 0.66f, 0, 2.6f);
    block(m, 1.7f, 2.2f, 2.86f, 3.04f, 0, 0.72f, 0, seed + 7);
    balustrade(m, 2.1f, 2.22f, 2.84f, 2.68f, 0.72f, 0.12f, 9);
    // the great hall: arcade below, windows between half columns above, three gables
    first = m->count;
    walls(m, 0.62f, 1.98f, 0, 1.3f, WHITE, HALL, COUNT(HALL), seed + 8);
    band(m, 0.62f, 1.98f, 0.8f, 0.03f, 0.03f, RIM);
    band(m, 0.62f, 1.98f, 0.86f, 0.03f, 0.05f, RIM);
    band(m, 0.62f, 1.98f, 1.28f, 0.03f, 0.035f, RIM);
    mesh_box(m, 0.3f, 0, -0.99f, 0.46f, 0.09f, 0.99f, 0xf4ecd8, PATTERN_COLOR(PATTERN_PAVING, 0xfcf4e4));
    mesh_box(m, 0.46f, 0, -0.95f, 0.52f, 0.045f, 1.03f, 0xf4ecd8, 0xfcf4e4);
    const point ha = { 0.31f, 0.99f }, hb = { 0.31f, -0.99f };
    for (int i = 0; i < 3; i++) {
        float t = 0.2f + 0.3f * i, s = 0.99f - 1.98f * t;
        arched(m, 1, 0.31f, 0, s, 0.09f, 0.5f, 0.24f, 0.006f, WINDOW);
        hood(m, 1, 0.31f, 0, s, 0.5f, 0.27f, 0.045f, 0xb84838);
        on(m, ha, hb, t, 0.09f, 'D');
    }
    pillars(m, (const float[]) { 0.36f, 0.9f }, (const float[]) { 0.36f, -0.9f }, 4, 0.09f, 0.62f, 0.042f, 0);
    for (int i = 0; i < 9; i++) {
        float t = 0.06f + 0.11f * i;
        strip(m, ha, hb, t - 0.012f, t + 0.012f, 0.89f, 1.28f, 0.022f, PLASTERED(0xfffaf0));
        if (i < 8) {
            strip(m, ha, hb, t + 0.032f, t + 0.078f, 0.94f, 1.2f, 0.006f, WINDOW_GLASS);
        }
    }
    static const float Z[4] = { -0.99f, -0.3f, 0.38f, 0.99f };
    for (int i = 0; i < 3; i++) {
        shape_roof(m, -0.31f, Z[i], 0.31f, Z[i + 1], 1.31f, i == 1 ? 0.19f : 0.14f, SHAPE_ROOF_GABLE_X, 0.045f, TILED(color_vary(TILE, seed + (unsigned int) i, 0.03f)), PLASTERED(RIM));
        float mid = (Z[i] + Z[i + 1]) / 2, top = i == 1 ? 1.51f : 1.46f;
        int old = mesh_set_detail(m, 1);
        decor_beam(m, v3(0.365f, 1.32f, Z[i]), v3(0.365f, top, mid), 0.017f, RIM);
        decor_beam(m, v3(0.365f, 1.32f, Z[i + 1]), v3(0.365f, top, mid), 0.017f, RIM);
        mesh_set_detail(m, old);
    }
    settle(m, first, 0.05f, 3.17f, 0, 1.7f);
    // forecourt
    mosaic(m, 3.22f, 2.84f, 3.74f, 3.36f, 0.012f);
    bedded_tree(m, 3.44f, 3.56f, 0.15f, 0.46f, seed + 9);
}

static void luxury_palace(mesh *m, unsigned int seed)
{
    static const point PAVED1[] = { { 0.08f, 3.7f }, { 1.6f, 3.84f }, { 1.6f, 0.05f }, { 0.08f, 0.05f } };
    static const point PAVED2[] = { { 1.6f, 3.94f }, { 2.66f, 3.94f }, { 2.66f, 0.05f }, { 1.6f, 0.05f } };
    static const point PAVED3[] = { { 2.66f, 3.66f }, { 3.96f, 3.58f }, { 3.96f, 0.05f }, { 2.66f, 0.05f } };
    static const point KERB[] = { { 0.08f, 3.7f }, { 1.6f, 3.82f }, { 1.72f, 3.94f }, { 2.56f, 3.94f }, { 2.72f, 3.68f }, { 3.96f, 3.58f }, { 3.97f, 0.05f } };
    static const point OUT[] = { { 0.22f, 3.42f }, { 3.86f, 3.34f }, { 3.86f, 0.12f }, { 0.22f, 0.2f } };
    static const point IN[] = { { 0.72f, 3.2f }, { 3.62f, 3.14f }, { 3.62f, 0.9f }, { 0.72f, 0.9f } };
    static const wing WINGS[] = { { 0.5f, 0.55f, 0.42f, 0.3f, 1, 0 }, { 0.52f, 0.56f, 0.42f, 0.3f, 1, 0 }, { 0 }, { 0.5f, 0.6f, 0.36f, 0.2f, 1, 0 } };
    static const point ATO[] = { { 2.68f, 3.38f }, { 3.88f, 3.36f }, { 3.86f, 2.3f }, { 2.68f, 2.3f } };
    static const point ATI[] = { { 3.0f, 3.06f }, { 3.52f, 3.06f }, { 3.52f, 2.62f }, { 3.0f, 2.62f } };
    static const wing INWARD[] = { { 0.6f, 0.63f, 0.47f, 0.1f, 1, 0 }, { 0.6f, 0.63f, 0.47f, 0.1f, 1, 0 }, { 0.6f, 0.63f, 0.47f, 0.1f, 1, 0 }, { 0.6f, 0.63f, 0.47f, 0.1f, 1, 0 } };
    static const feature B1[] = { { 0, -0.36f, 0.9f, 'v' }, { 0, 0.15f, 0.9f, 'v' }, { 2, -0.4f, 0.8f, 'v' }, { 2, 0, 0.8f, 'v' }, { 2, 0.4f, 0.8f, 'v' }, { 2, 0.2f, 0.3f, 'v' }, { 3, 0, 0.8f, 'v' }, { 3, 0.1f, 0.3f, 'v' } };
    static const feature B2[] = { { 0, -0.5f, 1.04f, 'v' }, { 0, 0.5f, 1.04f, 'v' }, { 2, -0.5f, 0.9f, 'v' }, { 2, 0, 0.9f, 'v' }, { 2, 0.5f, 0.9f, 'v' }, { 2, 0, 0.0f, 'D' }, { 1, 0, 1.05f, 'v' }, { 3, 0, 1.05f, 'v' } };
    static const feature B3[] = { { 0, -0.1f, 0.74f, 'v' }, { 0, 0.4f, 0.74f, 'v' }, { 1, 0.05f, 0.62f, 'v' }, { 2, -0.4f, 0.62f, 'v' }, { 2, 0, 0.62f, 'v' }, { 2, 0.4f, 0.62f, 'v' } };
    plot(m, 4, 0);
    quad_floor(m, PAVED1, 0.009f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    quad_floor(m, PAVED2, 0.009f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    quad_floor(m, PAVED3, 0.009f, PATTERN_COLOR(PATTERN_PAVING, PINK));
    kerb(m, KERB, 7, 0.04f, 0.035f, 0xf8f4dc, seed);
    ring(m, OUT, IN, WINGS, 0.035f, seed);
    pilasters(m, OUT[0], OUT[1], 0.03f, 0.35f, 5, 0.44f, 1);
    pilasters(m, OUT[0], OUT[1], 0.7f, 0.99f, 4, 0.5f, 1);
    on(m, OUT[1], OUT[2], 0.16f, 0.26f, 'v');
    on(m, OUT[1], OUT[2], 0.56f, 0.02f, 'V');
    on(m, OUT[1], OUT[2], 0.8f, 0.26f, 'v');
    for (int i = 0; i < 4; i++) {
        on(m, OUT[3], OUT[0], 0.3f + 0.2f * i, 0.24f, 'v');
    }
    // rooms round a small open court at the corner
    ring(m, ATO, ATI, INWARD, 0.0f, seed + 10);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        decor_beam(m, at(ATO[i], 0.64f), at(ATO[(i + 1) & 3], 0.64f), 0.024f, RIM);
    }
    mesh_set_detail(m, old);
    on(m, ATI[3], ATI[2], 0.6f, 0.16f, 'v');
    // round hall in the middle of the front, its roof running back as a vault
    const float cx = 2.13f, cz = 3.42f, r = 0.4f;
    int first = m->count;
    walls(m, 0.8f, 0.7f, 0, 0.55f, WHITE, 0, 0, seed + 11);
    settle(m, first, 0, cx, 0, cz - 0.36f);
    const int n = 8;
    for (int i = 0; i < n; i++) {
        float a0 = (float) M_PI * i / n, a1 = (float) M_PI * (i + 1) / n;
        // left end first as seen from outside
        const point a = { cx + cosf(a1) * r, cz + sinf(a1) * r }, b = { cx + cosf(a0) * r, cz + sinf(a0) * r };
        plaster_wall(m, a, b, 0, 0.55f, 0, seed + 12 + (unsigned int) i);
        strip(m, a, b, 0, 1, 0.13f, 0.16f, 0.012f, RED);
        strip(m, a, b, 0.2f, 0.8f, 0.24f, 0.44f, 0.006f, WINDOW_GLASS);
        strip(m, a, b, 0.14f, 0.86f, 0.215f, 0.24f, 0.012f, RIM);
        strip(m, a, b, 0, 1, 0.5f, 0.55f, 0.015f, RIM);
        if (i % 2 == 0 || i == n - 1) {
            float w = i == n - 1 ? a1 : a0;
            pillar(m, cx + cosf(w) * (r + 0.035f), cz + sinf(w) * (r + 0.035f), 0, 0.53f, 0.032f, 0);
        }
        const float o = 0.06f;
        mesh_tri_out(m, v3(cx + cosf(a0) * (r + o), 0.55f, cz + sinf(a0) * (r + o)), v3(cx + cosf(a1) * (r + o), 0.55f, cz + sinf(a1) * (r + o)), v3(cx, 0.8f, cz), v3(cx, 0, cz),
            TILED(color_vary(TILE, seed + 13, 0.02f)));
        mesh_tri_out(m, v3(cx + cosf(a0) * (r + o), 0.545f, cz + sinf(a0) * (r + o)), v3(cx + cosf(a1) * (r + o), 0.545f, cz + sinf(a1) * (r + o)), v3(cx, 0.545f, cz), v3(cx, 3, cz),
            color_scale(TILE, 0.4f));
    }
    for (int side = -1; side <= 1; side += 2) {
        panel(m, v3(cx + side * 0.46f, 0.535f, cz), v3(cx + side * 0.46f, 0.535f, cz - 0.76f), v3(cx, 0.785f, cz - 0.76f), v3(cx, 0.785f, cz), TILE);
    }
    mesh_tri_out(m, v3(cx - 0.4f, 0.55f, cz - 0.71f), v3(cx + 0.4f, 0.55f, cz - 0.71f), v3(cx, 0.78f, cz - 0.71f), v3(cx, 0.6f, cz), PLASTERED(WHITE));
    // three tall blocks at the back
    first = m->count;
    house(m, 1.4f, 0.64f, 1.08f, SHAPE_ROOF_HIP, 0.17f, B1, COUNT(B1), seed + 14);
    settle(m, first, 0, 0.92f, 0, 0.5f);
    first = m->count;
    house(m, 1.5f, 0.64f, 1.24f, SHAPE_ROOF_HIP, 0.17f, B2, COUNT(B2), seed + 15);
    settle(m, first, 0, 2.12f, 0, 0.46f);
    first = m->count;
    house(m, 1.3f, 0.54f, 0.94f, SHAPE_ROOF_HIP, 0.16f, B3, COUNT(B3), seed + 16);
    settle(m, first, 0, 3.21f, 0, 0.38f);
    pot(m, 1.2f, 0.62f, 0.9f, 0.08f, seed);
    // galleries in front of them
    for (int i = 0; i < 2; i++) {
        float x0 = i ? 2.52f : 0.6f, x1 = i ? 3.66f : 1.52f, back = i ? 0.65f : 0.82f;
        panel(m, v3(x0, 0.4f, 1.12f), v3(x1, 0.4f, 1.12f), v3(x1, 0.64f, back), v3(x0, 0.64f, back), 0xdc7848);
        pillars(m, (const float[]) { x0 + 0.1f, 1.06f }, (const float[]) { x1 - 0.1f, 1.06f }, i ? 5 : 4, 0, 0.42f, 0.028f, 0);
        for (int k = 0; k < 3; k++) {
            on(m, (const float[]) { x0, back + 0.004f }, (const float[]) { x1, back + 0.004f }, 0.2f + 0.3f * k, 0.0f, 'V');
        }
    }
    // temple front with white steps
    mesh_box(m, 1.5f, 0, 0.78f, 2.5f, 0.1f, 1.2f, 0xf4ecdc, 0xfcf6e8);
    steps(m, 2.0f, 1.42f, 0, 1.06f, 0.22f, 0.01f, 0.1f, 4, seed);
    strip(m, (const float[]) { 1.5f, 0.785f }, (const float[]) { 2.5f, 0.785f }, 0.1f, 0.9f, 0.1f, 0.7f, 0.004f, PLASTERED(0xd8ccb0));
    on(m, (const float[]) { 1.5f, 0.792f }, (const float[]) { 2.5f, 0.792f }, 0.5f, 0.1f, 'V');
    for (int i = 0; i < 4; i++) {
        shape_column(m, 1.57f + 0.287f * i, 1.13f, 0.1f, 0.74f, 0.042f, COLUMN_DORIC, 0xfcf6e8);
    }
    shape_temple_roof(m, 1.5f, 0.78f, 2.5f, 1.2f, 0.74f, 0.27f, 1, TILED(0xb85c38), RIM);
    // garden: a round kiosk, a fountain, conifers along the west wing, hedges
    mesh_flat(m, 0.72f, 0.9f, 3.62f, 3.2f, 0.012f, PATTERN_COLOR(PATTERN_PAVING, 0xfcf4e4));
    grass(m, 0.76f, 1.2f, 1.34f, 3.1f, 0.015f);
    grass(m, 2.1f, 1.66f, 3.56f, 2.24f, 0.015f);
    grass(m, 1.4f, 2.3f, 2.6f, 2.66f, 0.015f);
    grass(m, 2.4f, 1.2f, 3.56f, 1.5f, 0.015f);
    patch(m, 1.56f, 0.018f, 2.0f, 0.34f, 0.34f, 16, SANDY(0xe8d8ac), seed);
    for (int i = 0; i < 8; i++) {
        float a = (float) M_PI * i / 4;
        pillar(m, 1.56f + cosf(a) * 0.17f, 2.0f + sinf(a) * 0.17f, 0.02f, 0.34f, 0.022f, 0);
    }
    float kr[] = { 0.24f, 0.24f, 0.12f, 0.02f }, kh[] = { 0.33f, 0.36f, 0.45f, 0.49f };
    shape_lathe(m, 1.56f, 0, 2.0f, kr, kh, 4, 14, TILED(TILE), 1);
    fountain(m, 1.94f, 0.012f, 1.66f, 0.15f);
    for (int i = 0; i < 5; i++) {
        conifer(m, 0.94f + 0.08f * (i & 1), 0, 1.36f + 0.36f * i, 0.62f + 0.14f * rnd(seed, i), seed + (unsigned int) i);
    }
    for (int i = 0; i < 9; i++) {
        shrub(m, 2.2f + 0.16f * i, 0, i & 1 ? 1.74f : 1.7f, 0.075f, 0, seed + 20 + (unsigned int) i);
        if (i < 7) {
            shrub(m, 1.46f + 0.17f * i, 0, 2.4f, 0.07f, 0, seed + 30 + (unsigned int) i);
        }
    }
    conifer(m, 3.3f, 0, 1.98f, 0.42f, seed + 6);
    shrub(m, 1.68f, 0, 1.62f, 0.09f, 0, seed + 7);
    shrub(m, 2.18f, 0, 1.5f, 0.09f, 0, seed + 8);
    flowers(m, 2.9f, 0.018f, 1.98f, 0.24f, 24, seed);
}

void models_palace(mesh *m, int level, int picture, unsigned int seed)
{
    (void) picture;
    switch (level) {
        case 16: small_palace(m, seed); break;
        case 17: medium_palace(m, seed); break;
        case 18: large_palace(m, seed); break;
        default: luxury_palace(m, seed); break;
    }
}

void models_villa(mesh *m, int level, int picture, unsigned int seed)
{
    if (level >= 14) {
        large_villa(m, picture, seed);
    } else if (picture <= 1) {
        small_villa(m, picture, seed);
    } else {
        medium_villa(m, picture, seed);
    }
}
