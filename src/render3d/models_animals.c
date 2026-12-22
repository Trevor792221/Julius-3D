// The animals, after the game's own pictures: smooth bodies drawn from the side, on legs that step

#include "models_creatures.h"

#include "models_yards.h"
#include "models_person.h"

#define PI_F 3.14159265f
#define MAX_COLUMNS 16

// ---------------------------------------------------------------------------------------------
// Bodies

static float curve(float a, float b, float c, float d, float t)
{
    return 0.5f * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t);
}

/** The ring at t (0 to 1) between the rings i and i + 1, along a smooth line through all of them */
static body_ring between(const body_ring *r, int count, int i, float t)
{
    const body_ring *a = &r[i > 0 ? i - 1 : 0], *b = &r[i], *c = &r[i + 1 < count ? i + 1 : count - 1], *d = &r[i + 2 < count ? i + 2 : count - 1];
    body_ring o = { curve(a->x, b->x, c->x, d->x, t), curve(a->y, b->y, c->y, d->y, t), curve(a->up, b->up, c->up, d->up, t),
        curve(a->wide, b->wide, c->wide, d->wide, t), color_mix(b->top, c->top, t), color_mix(b->low, c->low, t) };
    o.up = fmaxf(o.up, 0.0005f);
    o.wide = fmaxf(o.wide, 0.0005f);
    return o;
}

typedef struct {
    vec3 p[MAX_COLUMNS], n[MAX_COLUMNS];
    color_t c[MAX_COLUMNS];
} skin_ring;

static void skin_quad(mesh *m, const skin_ring *a, const skin_ring *b, int j, int k, const color_t *stripe)
{
    int first = m->count;
    mesh_quad_smooth(m, a->p[j], a->p[k], b->p[k], b->p[j], a->n[j], a->n[k], b->n[k], b->n[j], a->c[j]);
    // a colour of its own for each corner
    const vec3 *p[4] = { &a->p[j], &a->p[k], &b->p[k], &b->p[j] };
    const color_t c[4] = { a->c[j], a->c[k], b->c[k], b->c[j] };
    for (int i = first; i < m->count; i++) {
        int best = 0;
        float d = 1e9f;
        for (int q = 0; q < 4; q++) {
            float dx = m->v[i].x - p[q]->x, dy = m->v[i].y - p[q]->y, dz = m->v[i].z - p[q]->z, e = dx * dx + dy * dy + dz * dz;
            best = e < d ? q : best;
            d = e < d ? e : d;
        }
        m->v[i].color = stripe ? *stripe : c[best];
    }
}

/**
 * The body, striped in two tones when `dark` is given, with curls of wool `wool` high. The rings stand
 * across the way it goes, in the plane of x and y.
 */
static void add_body(mesh *m, const body_ring *rings, int count, float z, int steps, int columns, color_t dark, float wool)
{
    skin_ring last, now;
    columns = columns > MAX_COLUMNS ? MAX_COLUMNS : columns;
    int total = (count - 1) * steps + 1, band = 0;
    for (int s = 0; s < total; s++) {
        int i = s / steps < count - 1 ? s / steps : count - 2;
        float t = (float) (s - i * steps) / steps;
        body_ring r = between(rings, count, i, t), before = between(rings, count, i, t - 0.05f), after = between(rings, count, i, t + 0.05f);
        float dx = after.x - before.x, dy = after.y - before.y, len = sqrtf(dx * dx + dy * dy) + 1e-9f, slope_u = (after.up - before.up) / len,
            slope_w = (after.wide - before.wide) / len;
        slope_u = fmaxf(-2, fminf(2, slope_u));
        slope_w = fmaxf(-2, fminf(2, slope_w));
        dx /= len;
        dy /= len;
        for (int j = 0; j < columns; j++) {
            float a = 2 * PI_F * (j + 0.5f * (wool > 0 && (s & 1))) / columns, ca = cosf(a), sa = sinf(a);
            float swell = wool > 0 && s > 0 && s < total - 1 ? 1 + wool * (rnd(s * 31 + j, 3) - 0.35f) : 1;
            now.p[j] = v3(r.x - dy * r.up * sa * swell, r.y + dx * r.up * sa * swell, z + r.wide * ca * swell);
            float along = -(slope_u * sa * sa + slope_w * ca * ca), u = sa / r.up, w = ca / r.wide, l = sqrtf(u * u + w * w) + 1e-9f;
            u /= l;
            w /= l;
            now.n[j] = v3_normalize(v3(-dy * u + dx * along, dx * u + dy * along, w));
            now.c[j] = color_mix(r.low, r.top, fmaxf(0, fminf(1, 0.5f + sa * 0.75f)));
            if (wool > 0) {
                now.c[j] = color_scale(now.c[j], 0.84f + 0.24f * fminf(1, fmaxf(0, (swell - 1) / wool + 0.35f)));
            }
        }
        if (s) {
            color_t stripe = band & 1 ? dark : rings[0].top;
            for (int j = 0; j < columns; j++) {
                int k = (j + 1) % columns;
                skin_quad(m, &last, &now, k, j, dark ? &stripe : 0);
            }
            band++;
        }
        if (s == 0 || s == total - 1) {
            // close the ends
            vec3 middle = v3(r.x, r.y, z), out = s ? v3(dx, dy, 0) : v3(-dx, -dy, 0);
            for (int j = 0; j < columns; j++) {
                mesh_tri_out(m, middle, now.p[j], now.p[(j + 1) % columns], v3_sub(middle, out), dark ? dark : r.low);
            }
        }
        last = now;
    }
}

void creature_body(mesh *m, const body_ring *rings, int count, float z, int steps, int columns)
{
    add_body(m, rings, count, z, steps, columns, 0, 0);
}

// ---------------------------------------------------------------------------------------------
// Legs

typedef struct {
    float x, y, z;          // where it leaves the body
    float r[5];             // how thick: at the body, above the knee, the knee, below it, above the hoof
    float hoof;             // size of the hoof or paw
    int hind;               // the hock bends back, a knee forward
    color_t c, low, foot;
    color_t stripe;         // 0 = none
} leg_shape;

typedef struct {
    float stride, lift, duty;   // length of a step, how high feet go, the share of the time they are on the ground
    int runs;
} gait;

/** Where the foot is: how far forward and how high */
static void foot_at(const gait *g, float phase, float *forward, float *high)
{
    float p = phase - floorf(phase);
    if (p < g->duty) {
        *forward = g->stride * (0.5f - p / g->duty);
        *high = 0;
    } else {
        float q = (p - g->duty) / (1 - g->duty), e = q * q * (3 - 2 * q);
        *forward = g->stride * (e - 0.5f);
        *high = g->lift * sinf(PI_F * q);
    }
}

static void leg(mesh *m, const leg_shape *l, const gait *g, float phase, float sink, int fine)
{
    float forward = 0, high = 0;
    if (phase >= 0) {
        foot_at(g, phase, &forward, &high);
    }
    const float ankle_up = l->hoof * 1.5f;
    float tx = l->x, ty = l->y - sink, ax = l->x + forward - (l->hind ? 0.006f : 0) - high * 0.35f, ay = high + ankle_up;
    // two bones between the body and the ankle, just long enough when standing
    float whole = sqrtf((l->y - ankle_up) * (l->y - ankle_up) + 0.0004f) * 1.02f, a = whole * (l->hind ? 0.56f : 0.54f), b = whole - a;
    float dx = ax - tx, dy = ay - ty, d = sqrtf(dx * dx + dy * dy);
    d = d < whole * 0.999f ? d : whole * 0.999f;
    float along = (a * a - b * b + d * d) / (2 * d), off = sqrtf(fmaxf(0, a * a - along * along));
    dx /= sqrtf((ax - tx) * (ax - tx) + (ay - ty) * (ay - ty));
    dy /= sqrtf((ax - tx) * (ax - tx) + (ay - ty) * (ay - ty));
    float side = l->hind ? -1.0f : 1.0f; // a knee goes forward, a hock back
    off += l->hind ? whole * 0.045f : 0;
    float kx = tx + dx * along - dy * off * side, ky = ty + dy * along + dx * off * side;
    const float stifle = l->hind ? whole * 0.10f : 0;
    const body_ring rings[6] = {
        { tx, ty + l->r[0] * 0.35f, l->r[0], l->r[0] * 0.62f, l->c, l->c },
        { (tx + kx) / 2 + stifle, (ty + ky) / 2, l->r[1], l->r[1] * 0.8f, l->c, l->c },
        { kx, ky, l->r[2], l->r[2] * 0.9f, l->c, l->low },
        { (kx + ax) / 2, (ky + ay) / 2, l->r[3], l->r[3] * 0.9f, l->low, l->low },
        { ax, ay, l->r[4], l->r[4], l->low, l->low },
        { ax + l->hoof * 0.75f, ay - l->hoof * 0.9f, l->hoof * 0.8f, l->hoof * 0.8f, l->low, l->foot },
    };
    add_body(m, rings, 6, l->z, fine ? 2 : 1, fine ? 8 : 4, l->stripe, 0);
    // the hoof
    const vec3 h[2] = { v3(ax + l->hoof * 0.7f, ay - l->hoof * 0.8f, l->z), v3(ax + l->hoof * 1.0f, high + 0.0006f, l->z) };
    const float hr[2] = { l->hoof * 0.85f, l->hoof * 1.1f };
    person_tube(m, h, hr, 2, fine ? 7 : 4, l->foot);
}

/** Four legs: the front pair, then the hind pair, each a little apart in time */
static void legs(mesh *m, leg_shape front, leg_shape hind, const gait *g, float phase, float sink, int fine)
{
    static const float WALK[4] = { 0.25f, 0.75f, 0.0f, 0.5f }, RUN[4] = { 0.55f, 0.7f, 0.0f, 0.13f };
    const float *when = g->runs ? RUN : WALK;
    for (int i = 0; i < 4; i++) {
        leg_shape l = i < 2 ? front : hind;
        l.z = i & 1 ? l.z : -l.z;
        leg(m, &l, g, phase < 0 ? phase : phase + when[i] - floorf(phase + when[i]), sink, fine);
    }
}

/** Moves the rings of a body up and turns its head: a body that walks bobs a little */
static void bob(body_ring *r, int count, float dy)
{
    for (int i = 0; i < count; i++) {
        r[i].y += dy;
    }
}

static void eyes(mesh *m, float x, float y, float z, float r, color_t c)
{
    for (int s = -1; s <= 1; s += 2) {
        person_ball(m, v3(x, y, s * z), r, r, r * 0.7f, 6, 4, c, c);
    }
}

/** An ear: a leaf from its root to a tip, hollow in front */
static void ear(mesh *m, vec3 root, vec3 tip, float w, color_t c, color_t inside)
{
    vec3 d = v3_sub(tip, root), side = v3_normalize(v3_cross(d, v3(1, 0, 0.001f)));
    vec3 a = v3_add(root, v3_scale(side, w)), b = v3_sub(root, v3_scale(side, w)), mid = v3_add(root, v3_scale(d, 0.45f));
    vec3 wide_a = v3_add(mid, v3_scale(side, w * 1.15f)), wide_b = v3_sub(mid, v3_scale(side, w * 1.15f)), deep = v3(-w * 0.8f, 0, 0);
    vec3 hollow = v3_add(mid, deep);
    const vec3 rim[6] = { a, wide_a, tip, tip, wide_b, b };
    vec3 root_back = v3_add(root, deep);
    for (int i = 0; i < 5; i++) {
        mesh_tri_out(m, rim[i], rim[i + 1], hollow, v3_add(hollow, v3(-1, 0, 0)), inside);
        mesh_tri_out(m, rim[i], rim[i + 1], hollow, v3_add(hollow, v3(1, 0, 0)), c);
    }
    mesh_tri_out(m, a, b, hollow, v3_add(root_back, v3(1, 0, 0)), c);
    mesh_tri_out(m, a, b, hollow, v3_add(root_back, v3(-1, 0, 0)), inside);
}

static float sway(float phase)
{
    return phase < 0 ? 0 : sinf(2 * PI_F * phase);
}

static float bounce(float phase, int runs)
{
    return phase < 0 ? 0 : cosf((runs ? 2 : 4) * PI_F * phase);
}

// ---------------------------------------------------------------------------------------------
// The herds

void animal_sheep(mesh *m, float phase, int grazing, int lying, int fine)
{
    const color_t wool = 0xf4ecc4, under = 0xb4a684, face = 0x2c2622, horn = 0xa87434;
    const float down = lying ? 0.082f : 0, dy = 0.0025f * bounce(phase, 0) - down;
    body_ring body[7] = {
        { -0.132f, 0.146f, 0.030f, 0.030f, wool, under }, { -0.112f, 0.146f, 0.062f, 0.056f, wool, under },
        { -0.060f, 0.146f, 0.072f, 0.067f, wool, under }, { 0.0f, 0.143f, 0.071f, 0.067f, wool, under },
        { 0.055f, 0.151f, 0.070f, 0.060f, wool, under }, { 0.092f, 0.175f, 0.054f, 0.046f, wool, under },
        { 0.114f, 0.200f, 0.032f, 0.028f, wool, wool },
    };
    bob(body, 7, dy);
    if (grazing) {
        // the neck goes down to the grass
        body[4].y -= 0.006f;
        body[5] = (body_ring) { 0.108f, 0.128f, 0.036f, 0.034f, wool, under };
        body[6] = (body_ring) { 0.138f, 0.092f, 0.022f, 0.020f, wool, wool };
    }
    add_body(m, body, 7, 0, fine ? 3 : 1, fine ? 14 : 7, 0, fine ? 0.2f : 0.1f);
    float hx = body[6].x, hy = body[6].y, drop = grazing ? 0.052f : 0.030f, out = grazing ? 0.022f : 0.048f;
    const body_ring head[5] = {
        { hx - 0.006f, hy + 0.008f, 0.016f, 0.014f, wool, face }, { hx + 0.010f, hy + 0.002f, 0.020f, 0.016f, face, face },
        { hx + out * 0.6f, hy - drop * 0.5f, 0.015f, 0.012f, face, face }, { hx + out, hy - drop, 0.011f, 0.009f, 0x3a332e, face },
        { hx + out + 0.006f, hy - drop - 0.006f, 0.005f, 0.005f, 0x4a423c, face },
    };
    creature_body(m, head, 5, 0, fine ? 2 : 1, fine ? 10 : 5);
    // a tuft of wool on the brow
    person_ball(m, v3(hx + 0.002f, hy + 0.017f, 0), 0.016f, 0.010f, 0.014f, fine ? 8 : 5, fine ? 5 : 3, wool, wool);
    for (int s = -1; s <= 1; s += 2) {
        // horns curl back, down and forward again
        vec3 p[7];
        float r[7];
        for (int i = 0; i < 7; i++) {
            float a = 1.9f + i * 0.78f, c = 0.028f - i * 0.0018f;
            p[i] = v3(hx - 0.004f + cosf(a) * c * 1.1f, hy + 0.0f + sinf(a) * c, s * (0.015f + i * 0.0052f));
            r[i] = 0.0125f - i * 0.0015f;
        }
        person_tube(m, p, r, 7, fine ? 7 : 4, horn);
        if (fine) {
            ear(m, v3(hx - 0.002f, hy - 0.002f, s * 0.016f), v3(hx - 0.012f, hy - 0.010f, s * 0.042f), 0.006f, face, 0x5a4840);
        }
    }
    if (fine) {
        eyes(m, hx + 0.016f, hy + 0.007f, 0.0145f, 0.003f, 0xc8a040);
    }
    person_ball(m, v3(-0.142f, 0.158f + dy, 0), 0.011f, 0.018f, 0.011f, fine ? 8 : 4, fine ? 5 : 3, wool, under);
    if (lying) {
        // its knees show under it
        for (int i = 0; i < 4; i++) {
            const vec3 p[2] = { v3(i < 2 ? 0.05f : -0.10f, 0.016f, (i & 1 ? 1 : -1) * 0.042f), v3(i < 2 ? 0.105f : -0.04f, 0.009f, (i & 1 ? 1 : -1) * 0.044f) };
            const float r[2] = { 0.012f, 0.008f };
            person_tube(m, p, r, 2, fine ? 7 : 4, face);
        }
        return;
    }
    const leg_shape front = { 0.062f, 0.125f, 0.026f, { 0.020f, 0.014f, 0.0085f, 0.007f, 0.007f }, 0.0085f, 0, 0xd8cca4, 0xb8a888, 0x2a2420, 0 };
    const leg_shape hind = { -0.090f, 0.130f, 0.028f, { 0.030f, 0.018f, 0.009f, 0.007f, 0.007f }, 0.0085f, 1, 0xd8cca4, 0xb8a888, 0x2a2420, 0 };
    const gait g = { 0.075f, 0.018f, 0.6f, 0 };
    legs(m, front, hind, &g, phase, -dy, fine);
}

void animal_wolf(mesh *m, float phase, int fine)
{
    const color_t back = 0x4c4844, side = 0x6e6862, pale = 0x9a9288;
    const float dy = 0.004f * bounce(phase, 1);
    body_ring body[8] = {
        { -0.130f, 0.148f, 0.017f, 0.015f, back, side }, { -0.112f, 0.142f, 0.036f, 0.031f, back, side },
        { -0.060f, 0.140f, 0.035f, 0.031f, back, pale }, { 0.0f, 0.136f, 0.040f, 0.034f, back, pale },
        { 0.050f, 0.136f, 0.048f, 0.039f, back, pale }, { 0.085f, 0.150f, 0.045f, 0.037f, back, pale },
        { 0.112f, 0.168f, 0.036f, 0.031f, back, pale }, { 0.130f, 0.182f, 0.025f, 0.023f, back, side },
    };
    bob(body, 8, dy);
    creature_body(m, body, 8, 0, fine ? 3 : 1, fine ? 12 : 6);
    const body_ring head[6] = {
        { 0.118f, 0.188f + dy, 0.016f, 0.016f, back, side }, { 0.136f, 0.190f + dy, 0.021f, 0.020f, back, pale },
        { 0.156f, 0.184f + dy, 0.016f, 0.014f, side, pale }, { 0.178f, 0.177f + dy, 0.0095f, 0.0085f, side, pale },
        { 0.194f, 0.174f + dy, 0.0075f, 0.007f, back, pale }, { 0.200f, 0.174f + dy, 0.004f, 0.004f, 0x1c1816, 0x1c1816 },
    };
    creature_body(m, head, 6, 0, fine ? 2 : 1, fine ? 10 : 5);
    for (int s = -1; s <= 1; s += 2) {
        ear(m, v3(0.128f, 0.203f + dy, s * 0.012f), v3(0.121f, 0.232f + dy, s * 0.017f), 0.008f, back, 0x8a7a70);
    }
    if (fine) {
        eyes(m, 0.152f, 0.191f + dy, 0.0125f, 0.0028f, 0xd8b040);
        // its coat stands up along the back
        for (int i = 0; i < 9; i++) {
            float x = 0.115f - i * 0.022f;
            float y = i < 3 ? 0.200f - i * 0.009f : 0.177f;
            mesh_tri_out(m, v3(x, y + dy, 0.008f), v3(x - 0.020f, y - 0.006f + dy, 0.004f), v3(x - 0.026f, y + 0.008f + dy, 0), v3(x, y, -1), back);
            mesh_tri_out(m, v3(x, y + dy, -0.008f), v3(x - 0.020f, y - 0.006f + dy, -0.004f), v3(x - 0.026f, y + 0.008f + dy, 0), v3(x, y, 1), back);
        }
    }
    // the tail streams behind
    const float w = 0.012f * sway(phase);
    const body_ring tail[5] = {
        { -0.118f, 0.152f + dy, 0.009f, 0.008f, back, side }, { -0.150f, 0.158f + dy, 0.014f, 0.012f, back, side },
        { -0.185f, 0.163f + dy + w, 0.017f, 0.014f, back, pale }, { -0.220f, 0.166f + dy + w, 0.012f, 0.010f, back, pale },
        { -0.245f, 0.166f + dy + w, 0.003f, 0.003f, 0x2c2826, 0x2c2826 },
    };
    creature_body(m, tail, 5, 0, fine ? 2 : 1, fine ? 8 : 4);
    const leg_shape front = { 0.066f, 0.122f, 0.022f, { 0.024f, 0.013f, 0.0085f, 0.007f, 0.007f }, 0.0085f, 0, side, side, 0x4a4440, 0 };
    const leg_shape hind = { -0.092f, 0.135f, 0.021f, { 0.028f, 0.018f, 0.009f, 0.007f, 0.007f }, 0.0085f, 1, side, side, 0x4a4440, 0 };
    const gait g = { 0.12f, 0.03f, 0.42f, 1 };
    legs(m, front, hind, &g, phase, -dy, fine);
}

// ---------------------------------------------------------------------------------------------
// Horses and their kin

typedef struct {
    color_t coat, belly, mane, shin, hoof, muzzle;
    color_t stripe;     // 0 = none
    float ears, bulk, neck; // sizes: 1 = those of a horse
    int upright_mane;
    int thin_tail;
} horse_look;

static animal_places equine(mesh *m, const horse_look *h, float phase, int runs, int fine)
{
    const float dy = (runs ? 0.010f : 0.003f) * bounce(phase, runs), b = h->bulk, nod = 0.006f * sway(phase * 2) + (runs ? -0.03f : 0);
    const float nx = runs ? 0.02f : 0;
    body_ring body[10] = {
        { -0.180f, 0.232f, 0.016f, 0.014f, h->coat, h->coat }, { -0.165f, 0.226f, 0.044f, 0.036f, h->coat, h->coat },
        { -0.120f, 0.218f, 0.058f * b, 0.050f, h->coat, h->belly }, { -0.055f, 0.216f, 0.050f * b, 0.046f, h->coat, h->belly },
        { 0.015f, 0.208f, 0.056f * b, 0.050f, h->coat, h->belly }, { 0.080f, 0.216f, 0.060f * b, 0.047f, h->coat, h->belly },
        { 0.126f, 0.244f, 0.058f, 0.041f, h->coat, h->coat }, { 0.162f + nx * 0.4f, 0.284f + nod * 0.4f, 0.048f, 0.031f, h->coat, h->coat },
        { 0.192f + nx, 0.322f * h->neck + nod * 0.8f, 0.037f, 0.023f, h->coat, h->coat },
        { 0.214f + nx * 1.4f, 0.352f * h->neck + nod, 0.024f, 0.017f, h->coat, h->coat },
    };
    bob(body, 10, dy);
    add_body(m, body, 10, 0, h->stripe ? (fine ? 4 : 3) : (fine ? 3 : 1), fine ? 13 : 7, h->stripe, 0);
    const float px = body[9].x, py = body[9].y;
    body_ring head[6] = {
        { px - 0.010f, py + 0.006f, 0.014f, 0.012f, h->coat, h->coat }, { px + 0.010f, py + 0.002f, 0.024f, 0.018f, h->coat, h->coat },
        { px + 0.032f, py - 0.018f, 0.020f, 0.015f, h->coat, h->coat }, { px + 0.056f, py - 0.042f, 0.0135f, 0.0115f, h->coat, h->muzzle },
        { px + 0.072f, py - 0.058f, 0.0125f, 0.0105f, h->muzzle, h->muzzle }, { px + 0.079f, py - 0.066f, 0.006f, 0.006f, h->muzzle, h->muzzle },
    };
    add_body(m, head, 6, 0, fine ? 2 : 1, fine ? 11 : 6, h->stripe && fine ? h->stripe : 0, 0);
    for (int s = -1; s <= 1; s += 2) {
        ear(m, v3(px - 0.002f, py + 0.018f, s * 0.010f), v3(px - 0.004f - 0.006f * h->ears, py + 0.018f + 0.032f * h->ears, s * (0.012f + 0.008f * h->ears)),
            0.0065f, h->coat, h->mane);
    }
    if (fine) {
        eyes(m, px + 0.022f, py + 0.004f, 0.0155f, 0.0036f, 0x16110e);
        for (int s = -1; s <= 1; s += 2) {
            person_ball(m, v3(px + 0.075f, py - 0.054f, s * 0.0085f), 0.0025f, 0.0025f, 0.002f, 5, 3, 0x120e0c, 0x120e0c);
        }
    }
    // the mane: locks along the neck, standing up or falling to one side
    const int locks = fine ? 12 : 4;
    for (int i = 0; i < locks; i++) {
        float t0 = (float) i / locks, t1 = (i + 1.25f) / locks;
        float at0 = 5.4f + t0 * 3.6f, at1 = 5.4f + fminf(t1, 1) * 3.6f;
        body_ring a = between(body, 10, (int) at0, at0 - (int) at0), c = between(body, 10, at1 < 9 ? (int) at1 : 8, at1 < 9 ? at1 - (int) at1 : 1);
        // the crest is up and back from the middle of the neck
        float ex = c.x - a.x, ey = c.y - a.y, el = sqrtf(ex * ex + ey * ey) + 1e-6f;
        ex /= el;
        ey /= el;
        vec3 p = v3(a.x - ey * a.up * 0.96f, a.y + ex * a.up * 0.96f, 0), q = v3(c.x - ey * c.up * 0.96f, c.y + ex * c.up * 0.96f, 0);
        if (h->upright_mane) {
            vec3 up = v3(-ey * 0.017f, ex * 0.017f, 0);
            color_t c1 = h->stripe && i & 1 ? 0xf0ece4 : h->mane;
            mesh_quad_out(m, v3_add(p, v3(0, 0, 0.005f)), v3_add(q, v3(0, 0, 0.005f)), v3_add(q, up), v3_add(p, up), v3(p.x, p.y, -1), c1);
            mesh_quad_out(m, v3_add(p, v3(0, 0, -0.005f)), v3_add(q, v3(0, 0, -0.005f)), v3_add(q, up), v3_add(p, up), v3(p.x, p.y, 1), c1);
        } else {
            float fall = 0.040f - 0.012f * t0 + 0.006f * rnd(i, 5), blow = runs ? -0.03f : -0.004f;
            vec3 side = v3(0, 0, a.wide + 0.005f), low = v3(blow, -fall * (runs ? 0.4f : 1), a.wide + 0.008f);
            vec3 top_p = v3_add(p, v3(-ey * 0.007f, ex * 0.007f, 0)), top_q = v3_add(q, v3(-ey * 0.007f, ex * 0.007f, 0));
            vec3 mp = v3_add(p, v3(blow * 0.3f, -0.014f, 0)), mq = v3_add(q, v3(blow * 0.3f, -0.014f, 0));
            mp.z = side.z * 0.95f;
            mq.z = side.z * 0.95f;
            vec3 lp = v3_add(p, low);
            color_t c1 = color_scale(h->mane, 0.9f + 0.35f * rnd(i, 7));
            mesh_quad_out(m, top_p, top_q, mq, mp, v3(p.x, p.y - 1, -1), c1);
            mesh_tri_out(m, mp, mq, lp, v3(p.x, p.y, -1), c1);
            mesh_quad_out(m, top_p, top_q, v3_add(q, v3(0, -0.006f, -0.008f)), v3_add(p, v3(0, -0.006f, -0.008f)), v3(p.x, p.y - 1, 1), c1);
        }
    }
    const float w = 0.016f * sway(phase);
    if (h->thin_tail) {
        const vec3 p[4] = { v3(-0.176f, 0.244f + dy, 0), v3(-0.196f, 0.216f + dy, w * 0.4f), v3(-0.203f, 0.168f + dy, w), v3(-0.200f, 0.120f + dy, w * 1.2f) };
        const float r[4] = { 0.008f, 0.006f, 0.005f, 0.010f };
        person_tube(m, p, r, 4, fine ? 6 : 4, h->mane);
    } else {
        // a full tail, streaming when it runs
        const float back = runs ? 0.085f : 0.0f, fall = runs ? 0.45f : 1.0f;
        const body_ring tail[5] = {
            { -0.174f, 0.250f + dy, 0.009f, 0.008f, h->mane, h->mane }, { -0.196f - back * 0.3f, 0.238f + dy, 0.013f, 0.011f, h->mane, h->mane },
            { -0.212f - back * 0.7f, 0.238f - 0.045f * fall + dy, 0.016f, 0.014f, h->mane, h->mane },
            { -0.215f - back, 0.238f - 0.105f * fall + dy, 0.014f, 0.013f, h->mane, h->mane },
            { -0.208f - back * 1.3f, 0.238f - 0.155f * fall + dy, 0.003f, 0.003f, h->mane, h->mane },
        };
        creature_body(m, tail, 5, w * 0.6f, fine ? 2 : 1, fine ? 8 : 4);
    }
    const leg_shape front = { 0.098f, 0.195f, 0.028f, { 0.036f, 0.020f, 0.0115f, 0.0085f, 0.0085f }, 0.0108f, 0, h->coat, h->shin, h->hoof, h->stripe };
    const leg_shape hind = { -0.132f, 0.205f, 0.030f, { 0.044f, 0.026f, 0.0125f, 0.0085f, 0.0085f }, 0.0108f, 1, h->coat, h->shin, h->hoof, h->stripe };
    const gait walk = { 0.135f, 0.032f, 0.6f, 0 }, run = { 0.24f, 0.07f, 0.34f, 1 };
    legs(m, front, hind, runs ? &run : &walk, phase, -dy, fine);
    return (animal_places) { v3(0.005f, 0.262f + dy, 0), v3(0.145f, 0.225f + dy, 0), v3(px + 0.070f, py - 0.062f, 0), v3(0.150f, 0.32f + dy, 0), 0.05f };
}

void animal_zebra(mesh *m, float phase, int fine)
{
    const horse_look z = { 0xf4f2ec, 0xf4f2ec, 0x1a1816, 0xe4e0d8, 0x1a1816, 0x2a2624, 0x1a1816, 0.9f, 1.05f, 0.95f, 1, 1 };
    equine(m, &z, phase, 0, fine);
}

/** A strap round a body at x, leaning by `lean`, a little outside of it */
static void strap(mesh *m, float x, float y, float up, float wide, float lean, float half, color_t c, int fine)
{
    const int n = fine ? 14 : 8;
    for (int j = 0; j < n; j++) {
        float a = 2 * PI_F * j / n, b = 2 * PI_F * (j + 1) / n;
        vec3 p = v3(x + lean * sinf(a), y + up * sinf(a), wide * cosf(a)), q = v3(x + lean * sinf(b), y + up * sinf(b), wide * cosf(b));
        mesh_quad_out(m, v3_add(p, v3(-half, 0, 0)), v3_add(p, v3(half, 0, 0)), v3_add(q, v3(half, 0, 0)), v3_add(q, v3(-half, 0, 0)), v3(x, y, 0), c);
    }
}

animal_places animal_horse(mesh *m, color_t coat, color_t mane, color_t harness, float phase, int runs, int fine)
{
    const horse_look h = { coat, color_scale(coat, 0.72f), mane, color_scale(coat, 0.66f), 0x221c18, color_scale(coat, 0.6f), 0, 1, 1, 1, 0, 0 };
    animal_places at = equine(m, &h, phase, runs, fine);
    if (harness) {
        const float dy = at.seat.y - 0.262f;
        strap(m, 0.062f, 0.214f + dy, 0.062f, 0.0515f, -0.006f, 0.006f, harness, fine);
        strap(m, 0.128f, 0.245f + dy, 0.057f, 0.0415f, -0.040f, 0.006f, harness, fine);
        if (fine) {
            // the bridle
            const float mx = at.mouth.x, my = at.mouth.y;
            strap(m, mx - 0.020f, my + 0.026f, 0.0150f, 0.0132f, 0.011f, 0.0025f, harness, fine);
            for (int s = -1; s <= 1; s += 2) {
                const vec3 p[2] = { v3(mx - 0.012f, my + 0.022f, s * 0.013f), v3(mx - 0.066f, my + 0.068f, s * 0.0175f) };
                const float r[2] = { 0.0022f, 0.0022f };
                person_tube(m, p, r, 2, 4, harness);
            }
        }
    }
    return at;
}

void animal_blanket(mesh *m, float x0, float x1, float top, float wide, float drop, color_t c, color_t hem, int fine)
{
    const int n = fine ? 10 : 6;
    for (int i = 0; i < n; i++) {
        float t0 = -1 + 2.0f * i / n, t1 = -1 + 2.0f * (i + 1) / n;
        #define AT(t, x) v3(x, top - drop * (t) * (t) * (0.55f + 0.45f * fabsf(t)), wide * sinf((t) * 1.45f))
        int edge = fine && (i == 0 || i == n - 1);
        vec3 a = AT(t0, x0), b = AT(t0, x1), d = AT(t1, x0), e = AT(t1, x1);
        mesh_quad_out(m, a, b, e, d, v3((x0 + x1) / 2, top - drop, 0), edge ? hem : c);
        #undef AT
    }
}

void animal_pack_donkey(mesh *m, float phase, int leads, int fine)
{
    const horse_look d = { leads ? 0xa07c48 : 0x8c6a3e, 0x5a4428, 0x2e2216, 0x4a3822, 0x1c1612, 0xc0a47c, 0, 1.75f, 1, 0.94f, 1, 1 };
    animal_places at = equine(m, &d, phase, 0, fine);
    const float dy = at.seat.y - 0.262f, swing = 0.004f * sway(phase);
    animal_blanket(m, -0.075f, 0.070f, 0.281f + dy, 0.062f, 0.055f, 0x7a4a2c, 0xb08a4a, fine);
    // on one side a tall bundle of rolls, on the other a round basket in a net; red cloth between them
    const float s = leads ? 1.0f : -1.0f;
    const color_t wood = 0xe0b878, wicker = 0xd8c4a0, net = 0x5a4430;
    for (int i = 0; i < 3; i++) {
        const float x = -0.036f + i * 0.033f, tall = i == 1 ? 0.375f : 0.345f;
        const vec3 p[2] = { v3(x, 0.200f + dy, s * (0.072f + swing)), v3(x - 0.004f, tall + dy, s * (0.078f + swing)) };
        const float r[2] = { 0.020f, 0.020f };
        person_tube(m, p, r, 2, fine ? 10 : 5, i == 1 ? wood : color_scale(wood, 0.84f));
        person_ball(m, p[1], 0.019f, 0.006f, 0.019f, fine ? 10 : 5, 3, i == 1 ? 0xa83020 : 0x8a6038, 0x6a4828);
        if (fine) {
            // tied up with cords
            for (int k = 0; k < 2; k++) {
                const float y = 0.235f + k * 0.065f + dy;
                const vec3 q[2] = { v3(x - 0.001f, y, s * (0.0735f + swing)), v3(x - 0.001f, y + 0.007f, s * (0.0738f + swing)) };
                const float w[2] = { 0.0215f, 0.0215f };
                person_tube(m, q, w, 2, 10, net);
            }
        }
    }
    vec3 c = v3(-0.004f, 0.262f + dy, -s * (0.098f + swing));
    const int columns = fine ? 16 : 8, rows = fine ? 10 : 5;
    person_ball(m, c, 0.060f, 0.057f, 0.050f, columns, rows, wicker, color_scale(wicker, 0.62f));
    for (int i = 0; i < (fine ? 8 : 0); i++) {
        // the net round it: cords that cross
        for (int way = -1; way <= 1; way += 2) {
            vec3 p[8];
            float r[8];
            for (int k = 0; k < 8; k++) {
                const float up = PI_F * (-0.42f + 0.84f * k / 7), a = 2 * PI_F * i / 8 + way * up * 0.55f;
                p[k] = v3(c.x + 0.0615f * cosf(up) * cosf(a), c.y + 0.0585f * sinf(up), c.z + 0.0515f * cosf(up) * sinf(a));
                r[k] = 0.0022f;
            }
            person_tube(m, p, r, 8, 3, net);
        }
    }
    pot(m, c.x + 0.006f, c.y + 0.045f, c.z, 0.042f, 0.017f, 0, 0x9ae0c4, 0);
    const vec3 cloth[4] = { v3(-0.052f, 0.262f + dy, s * 0.052f), v3(-0.034f, 0.300f + dy, s * 0.02f), v3(0.006f, 0.322f + dy, -s * 0.010f), v3(0.050f, 0.345f + dy, -s * 0.030f) };
    const float cr[4] = { 0.018f, 0.022f, 0.018f, 0.009f };
    person_tube(m, cloth, cr, 4, fine ? 9 : 5, 0xd83020);
}

// ---------------------------------------------------------------------------------------------
// Lion, dog, camel, elephant

void animal_lion(mesh *m, float phase, int fine)
{
    const color_t coat = 0xe0b83c, belly = 0xa87c28, mane = 0x7c4424, dark = 0x5a2e18;
    const float dy = 0.003f * bounce(phase, 0);
    body_ring body[8] = {
        { -0.128f, 0.158f, 0.016f, 0.014f, coat, belly }, { -0.112f, 0.152f, 0.036f, 0.030f, coat, belly },
        { -0.065f, 0.150f, 0.036f, 0.031f, coat, belly }, { -0.005f, 0.146f, 0.038f, 0.033f, coat, belly },
        { 0.050f, 0.150f, 0.045f, 0.038f, coat, belly }, { 0.090f, 0.170f, 0.044f, 0.036f, coat, belly },
        { 0.118f, 0.192f, 0.034f, 0.030f, coat, belly }, { 0.130f, 0.202f, 0.026f, 0.024f, coat, coat },
    };
    bob(body, 8, dy);
    creature_body(m, body, 8, 0, fine ? 3 : 1, fine ? 12 : 6);
    // the mane: rings of locks round neck and chest
    const int rings = fine ? 6 : 3, n = fine ? 14 : 7;
    for (int i = 0; i < rings; i++) {
        float t = (float) i / (rings - 1), x = 0.070f + 0.068f * t, y = 0.166f + 0.044f * t + dy, r = 0.054f + 0.016f * sinf(PI_F * (0.2f + 0.7f * t)), flare = 0.034f * (1 - t * 0.4f);
        for (int j = 0; j < n; j++) {
            float a = 2 * PI_F * (j + 0.5f * (i & 1)) / n, h = PI_F / n * 1.25f;
            vec3 tip = v3(x - flare, y + (r * 1.12f) * sinf(a), r * 0.98f * cosf(a));
            vec3 p = v3(x + 0.020f, y + 0.009f + r * 0.76f * sinf(a - h), r * 0.72f * cosf(a - h)), q = v3(x + 0.020f, y + 0.009f + r * 0.76f * sinf(a + h), r * 0.72f * cosf(a + h));
            mesh_tri_out(m, p, q, tip, v3(x - 0.03f, y, 0), (i + j) & 1 ? mane : dark);
        }
    }
    const body_ring ruff[4] = {
        { 0.062f, 0.164f + dy, 0.044f, 0.040f, dark, dark }, { 0.095f, 0.186f + dy, 0.052f, 0.046f, mane, dark },
        { 0.128f, 0.206f + dy, 0.050f, 0.044f, mane, mane }, { 0.146f, 0.212f + dy, 0.034f, 0.032f, mane, mane },
    };
    creature_body(m, ruff, 4, 0, fine ? 2 : 1, fine ? 12 : 7);
    const body_ring head[5] = {
        { 0.136f, 0.214f + dy, 0.028f, 0.026f, coat, coat }, { 0.156f, 0.212f + dy, 0.027f, 0.025f, coat, coat },
        { 0.172f, 0.204f + dy, 0.019f, 0.017f, coat, 0xf0dca0 }, { 0.188f, 0.199f + dy, 0.014f, 0.013f, 0xf0dca0, 0xf0dca0 },
        { 0.193f, 0.199f + dy, 0.007f, 0.007f, 0x3a2018, 0xe8d090 },
    };
    creature_body(m, head, 5, 0, fine ? 2 : 1, fine ? 11 : 6);
    if (fine) {
        eyes(m, 0.171f, 0.216f + dy, 0.0125f, 0.0033f, 0x1c140c);
        eyes(m, 0.147f, 0.238f + dy, 0.022f, 0.009f, coat);
    }
    const float w = 0.02f * sway(phase);
    const vec3 tail[4] = { v3(-0.122f, 0.168f + dy, 0), v3(-0.158f, 0.162f + dy, w * 0.5f), v3(-0.185f, 0.142f + dy, w), v3(-0.206f, 0.140f + dy, w * 1.2f) };
    const float tr[4] = { 0.008f, 0.006f, 0.005f, 0.004f };
    person_tube(m, tail, tr, 4, fine ? 7 : 4, coat);
    person_ball(m, v3_add(tail[3], v3(-0.008f, 0.002f, 0)), 0.018f, 0.010f, 0.010f, fine ? 8 : 5, fine ? 5 : 3, mane, dark);
    const leg_shape front = { 0.070f, 0.138f, 0.027f, { 0.032f, 0.019f, 0.0135f, 0.0115f, 0.011f }, 0.0135f, 0, coat, coat, 0xf0c850, 0 };
    const leg_shape hind = { -0.094f, 0.146f, 0.026f, { 0.036f, 0.024f, 0.013f, 0.0105f, 0.010f }, 0.0135f, 1, coat, coat, 0xf0c850, 0 };
    const gait g = { 0.105f, 0.026f, 0.6f, 0 };
    legs(m, front, hind, &g, phase, -dy, fine);
}

void animal_dog(mesh *m, int fine)
{
    // white below, grey-brown above, its tail straight out
    const color_t coat = 0x9a8a70, low = 0xf4f0e8, white = 0xf8f4ec;
    const body_ring body[6] = {
        { -0.078f, 0.082f, 0.010f, 0.010f, coat, low }, { -0.062f, 0.078f, 0.018f, 0.016f, coat, low }, { -0.020f, 0.078f, 0.017f, 0.015f, coat, low },
        { 0.024f, 0.078f, 0.021f, 0.018f, coat, low }, { 0.046f, 0.092f, 0.016f, 0.014f, white, white }, { 0.060f, 0.108f, 0.012f, 0.011f, white, white },
    };
    creature_body(m, body, 6, 0, fine ? 2 : 1, fine ? 10 : 5);
    const body_ring head[4] = {
        { 0.054f, 0.112f, 0.011f, 0.011f, white, white }, { 0.068f, 0.113f, 0.0145f, 0.013f, white, white },
        { 0.086f, 0.107f, 0.009f, 0.008f, white, white }, { 0.100f, 0.104f, 0.005f, 0.005f, 0x241e1a, white },
    };
    creature_body(m, head, 4, 0, fine ? 2 : 1, fine ? 9 : 5);
    for (int s = -1; s <= 1; s += 2) {
        ear(m, v3(0.062f, 0.122f, s * 0.008f), v3(0.056f, 0.140f, s * 0.012f), 0.005f, coat, 0xb09080);
    }
    if (fine) {
        eyes(m, 0.077f, 0.115f, 0.0095f, 0.0024f, 0x1c1612);
    }
    const vec3 tail[3] = { v3(-0.074f, 0.088f, 0), v3(-0.100f, 0.094f, 0), v3(-0.128f, 0.090f, 0) };
    const float tr[3] = { 0.006f, 0.0065f, 0.003f };
    person_tube(m, tail, tr, 3, fine ? 6 : 4, coat);
    const leg_shape front = { 0.030f, 0.068f, 0.012f, { 0.014f, 0.0085f, 0.0060f, 0.0052f, 0.0052f }, 0.0062f, 0, low, white, white, 0 };
    const leg_shape hind = { -0.054f, 0.074f, 0.012f, { 0.017f, 0.011f, 0.0062f, 0.0052f, 0.0052f }, 0.0062f, 1, low, white, white, 0 };
    const gait g = { 0, 0, 0.6f, 0 };
    legs(m, front, hind, &g, ANIMAL_STANDS, 0, fine);
}

/** Makes what was added since `first` s times as large, and the places on it */
static animal_places grown(mesh *m, int first, float s, animal_places at)
{
    for (int i = first; i < m->count; i++) {
        m->v[i].x *= s;
        m->v[i].y *= s;
        m->v[i].z *= s;
    }
    at.seat = v3_scale(at.seat, s);
    at.chest = v3_scale(at.chest, s);
    at.mouth = v3_scale(at.mouth, s);
    at.neck = v3_scale(at.neck, s);
    at.width *= s;
    return at;
}

animal_places animal_camel(mesh *m, float phase, int fine)
{
    const int first = m->count;
    const color_t coat = 0xd8b458, low = 0x86682e, dark = 0x5e4820;
    const float dy = 0.005f * bounce(phase, 0), nod = 0.010f * sway(phase);
    // one hump over the middle; the neck hangs down before it rises
    body_ring body[11] = {
        { -0.205f, 0.335f, 0.018f, 0.016f, coat, low }, { -0.185f, 0.325f, 0.055f, 0.044f, coat, low }, { -0.125f, 0.325f, 0.066f, 0.056f, coat, low },
        { -0.050f, 0.338f, 0.084f, 0.064f, coat, low }, { 0.020f, 0.340f, 0.092f, 0.066f, coat, low }, { 0.090f, 0.322f, 0.075f, 0.057f, coat, low },
        { 0.145f, 0.300f, 0.050f, 0.040f, coat, low }, { 0.200f, 0.295f + nod * 0.3f, 0.032f, 0.026f, coat, low },
        { 0.245f, 0.330f + nod * 0.6f, 0.025f, 0.020f, coat, low }, { 0.268f, 0.382f + nod, 0.021f, 0.017f, coat, low },
        { 0.285f, 0.418f + nod, 0.017f, 0.015f, coat, coat },
    };
    bob(body, 11, dy);
    creature_body(m, body, 11, 0, fine ? 3 : 1, fine ? 13 : 7);
    const float hy = 0.424f + dy + nod;
    const body_ring head[5] = {
        { 0.276f, hy, 0.018f, 0.017f, coat, coat }, { 0.300f, hy + 0.004f, 0.021f, 0.019f, coat, low }, { 0.330f, hy - 0.006f, 0.014f, 0.013f, coat, low },
        { 0.358f, hy - 0.014f, 0.013f, 0.012f, coat, low }, { 0.366f, hy - 0.017f, 0.007f, 0.007f, dark, low },
    };
    creature_body(m, head, 5, 0, fine ? 2 : 1, fine ? 10 : 6);
    for (int s = -1; s <= 1; s += 2) {
        ear(m, v3(0.284f, hy + 0.016f, s * 0.012f), v3(0.274f, hy + 0.034f, s * 0.022f), 0.006f, coat, dark);
    }
    if (fine) {
        eyes(m, 0.314f, hy + 0.008f, 0.0165f, 0.0036f, 0x1a120c);
    }
    const float w = 0.015f * sway(phase);
    const vec3 tail[4] = { v3(-0.200f, 0.350f + dy, 0), v3(-0.226f, 0.310f + dy, w * 0.5f), v3(-0.232f, 0.250f + dy, w), v3(-0.234f, 0.215f + dy, w) };
    const float tr[4] = { 0.008f, 0.006f, 0.005f, 0.010f };
    person_tube(m, tail, tr, 4, fine ? 6 : 4, coat);
    const leg_shape front = { 0.090f, 0.275f, 0.034f, { 0.040f, 0.022f, 0.0165f, 0.0105f, 0.010f }, 0.0145f, 0, coat, 0xa88a48, dark, 0 };
    const leg_shape hind = { -0.140f, 0.290f, 0.034f, { 0.050f, 0.026f, 0.0155f, 0.0105f, 0.010f }, 0.0145f, 1, coat, 0xa88a48, dark, 0 };
    const gait g = { 0.19f, 0.045f, 0.58f, 0 };
    legs(m, front, hind, &g, phase, -dy, fine);
    // blue blanket with a red hem behind the hump
    animal_blanket(m, -0.195f, -0.085f, 0.404f + dy, 0.068f, 0.095f, 0x2c3a98, 0xc03428, fine);
    return grown(m, first, 1.22f, (animal_places) { v3(-0.110f, 0.400f + dy, 0), v3(0.15f, 0.3f, 0), v3(0.36f, hy - 0.016f, 0), v3(0.2f, 0.33f, 0), 0.045f });
}

/** Piece of an ear, seen from both sides and round to the light */
static void fold(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, vec3 n, float middle, color_t front, color_t back)
{
    const vec3 p[4] = { a, b, c, d };
    vec3 pn[4], nn[4];
    for (int i = 0; i < 4; i++) {
        pn[i] = v3_normalize(v3(n.x, (p[i].y - middle) * 3.5f, n.z));
        nn[i] = v3_scale(pn[i], -1);
    }
    if (v3_dot(v3_cross(v3_sub(c, a), v3_sub(d, b)), n) > 0) {
        mesh_quad_smooth(m, a, b, c, d, pn[0], pn[1], pn[2], pn[3], front);
        mesh_quad_smooth(m, d, c, b, a, nn[3], nn[2], nn[1], nn[0], back);
    } else {
        mesh_quad_smooth(m, d, c, b, a, pn[3], pn[2], pn[1], pn[0], front);
        mesh_quad_smooth(m, a, b, c, d, nn[0], nn[1], nn[2], nn[3], back);
    }
}

animal_places animal_elephant(mesh *m, float phase, int fine)
{
    const int first = m->count;
    const color_t hide = 0x9c9a98, low = 0x5e5c5a;
    const float dy = 0.004f * bounce(phase, 0), swing = 0.02f * sway(phase);
    body_ring body[8] = {
        { -0.262f, 0.350f, 0.035f, 0.035f, hide, low }, { -0.235f, 0.345f, 0.110f, 0.085f, hide, low }, { -0.150f, 0.345f, 0.142f, 0.118f, hide, low },
        { -0.030f, 0.350f, 0.148f, 0.128f, hide, low }, { 0.085f, 0.360f, 0.138f, 0.112f, hide, low }, { 0.160f, 0.392f, 0.112f, 0.086f, hide, low },
        { 0.215f, 0.425f, 0.094f, 0.076f, hide, low }, { 0.245f, 0.435f, 0.070f, 0.060f, hide, low },
    };
    bob(body, 8, dy);
    creature_body(m, body, 8, 0, fine ? 3 : 1, fine ? 15 : 8);
    // the head with its high brow goes over into the trunk
    const body_ring head[9] = {
        { 0.218f, 0.462f + dy, 0.050f, 0.050f, hide, low }, { 0.255f, 0.468f + dy, 0.084f, 0.074f, hide, hide }, { 0.300f, 0.440f + dy, 0.074f, 0.064f, hide, low },
        { 0.334f, 0.386f + dy, 0.046f, 0.042f, hide, low }, { 0.348f, 0.320f + dy, 0.032f, 0.030f, hide, low }, { 0.350f + swing * 0.3f, 0.240f + dy, 0.026f, 0.024f, hide, low },
        { 0.350f + swing * 0.7f, 0.165f + dy, 0.021f, 0.020f, hide, low }, { 0.366f + swing, 0.112f + dy, 0.018f, 0.017f, hide, low },
        { 0.394f + swing, 0.096f + dy, 0.014f, 0.014f, hide, 0x7a6460 },
    };
    creature_body(m, head, 9, 0, fine ? 3 : 1, fine ? 13 : 7);
    for (int s = -1; s <= 1; s += 2) {
        // tusks
        const vec3 p[4] = { v3(0.322f, 0.350f + dy, s * 0.036f), v3(0.348f, 0.286f + dy, s * 0.050f), v3(0.386f, 0.236f + dy, s * 0.054f), v3(0.430f, 0.218f + dy, s * 0.046f) };
        const float r[4] = { 0.013f, 0.012f, 0.009f, 0.003f };
        person_tube(m, p, r, 4, fine ? 9 : 5, 0xf8f4e4);
        // ears like sails, with folds
        const float flap = 0.02f * sway(phase + 0.2f);
        vec3 root[2] = { v3(0.236f, 0.520f + dy, s * 0.060f), v3(0.240f, 0.400f + dy, s * 0.068f) };
        static const float EDGE[7][3] = { { 0.225f, 0.548f, 0.075f }, { 0.175f, 0.548f, 0.110f }, { 0.138f, 0.505f, 0.132f }, { 0.128f, 0.440f, 0.136f },
            { 0.142f, 0.375f, 0.126f }, { 0.175f, 0.325f, 0.108f }, { 0.215f, 0.330f, 0.085f } };
        for (int i = 0; i < 6; i++) {
            vec3 a = v3(EDGE[i][0], EDGE[i][1] + dy, s * (EDGE[i][2] + flap)), b = v3(EDGE[i + 1][0], EDGE[i + 1][1] + dy, s * (EDGE[i + 1][2] + flap));
            fold(m, i < 3 ? root[0] : root[1], a, b, i + 1 < 3 ? root[0] : root[1], v3(0.57f, 0, s * 0.82f), 0.44f + dy, 0xa8a4a0, 0x968a86);
        }
    }
    if (fine) {
        eyes(m, 0.318f, 0.448f + dy, 0.055f, 0.006f, 0x16110e);
    }
    const vec3 tail[4] = { v3(-0.266f, 0.400f + dy, 0), v3(-0.300f, 0.340f + dy, swing * 0.5f), v3(-0.300f, 0.260f + dy, swing), v3(-0.292f, 0.215f + dy, swing) };
    const float tr[4] = { 0.013f, 0.009f, 0.007f, 0.012f };
    person_tube(m, tail, tr, 4, fine ? 7 : 4, 0x7a7876);
    const leg_shape front = { 0.110f, 0.300f, 0.066f, { 0.075f, 0.052f, 0.042f, 0.036f, 0.036f }, 0.034f, 0, 0x908e8c, 0x7e7c7a, 0xa8a4a0, 0 };
    const leg_shape hind = { -0.170f, 0.300f, 0.068f, { 0.085f, 0.056f, 0.042f, 0.036f, 0.036f }, 0.034f, 1, 0x908e8c, 0x7e7c7a, 0xa8a4a0, 0 };
    const gait g = { 0.15f, 0.03f, 0.66f, 0 };
    legs(m, front, hind, &g, phase, -dy, fine);
    // blanket: blue with yellow squares over green, and the platform
    const float top = 0.507f + dy;
    animal_blanket(m, -0.215f, 0.110f, top, 0.126f, 0.082f, 0x2a6a58, 0x2233c8, fine);
    for (int i = 0; i < (fine ? 9 : 0); i++) {
        for (int s = -1; s <= 1; s += 2) {
            const float x = -0.200f + i * 0.036f;
            mesh_box(m, x, top - 0.076f, s * 0.124f - 0.004f, x + 0.018f, top - 0.056f, s * 0.124f + 0.004f, 0xf0d838, 0xf0d838);
        }
    }
    mesh_box(m, -0.180f, top - 0.010f, -0.085f, 0.070f, top + 0.018f, 0.085f, TIMBER(0x7a5038), TIMBER(0x8a5c40));
    for (int s = -1; s <= 1; s += 2) {
        mesh_box(m, -0.180f, top + 0.018f, s * 0.080f - 0.005f, 0.070f, top + 0.050f, s * 0.080f + 0.005f, TIMBER(0x9a4a28), TIMBER(0xb05a30));
        // tall oval shields, blue with a golden rim
        person_shield(m, v3(0.030f, top + 0.040f, s * 0.098f), v3(0, 0.1f, s), 0.036f, 0.070f, 0, 0x2030c8, 0xf0c860, 0xf4f0e0);
    }
    return grown(m, first, 1.12f, (animal_places) { v3(-0.070f, top + 0.018f, 0), v3(0.22f, 0.3f, 0), v3(0.33f, 0.4f, 0), v3(0.170f, 0.512f + dy, 0), 0.060f });
}
