// Boats, what floats in the water, the gulls over the fish, and the signposts, after the game's own pictures

#include "models_creatures.h"

#include "models_person.h"
#include "models_yards.h"

#define PI_F 3.14159265f
#define PLANK_ROWS 6

typedef struct {
    float x;
    float half;     // half as wide at the rim
    float keel, rim;
} hull_station;

typedef struct {
    color_t rows[PLANK_ROWS];   // from the keel up
    color_t inside, deck, rail;
    float deck_y;
    int transom;                // cut off square at the back
} hull_colors;

static void rope(mesh *m, vec3 a, vec3 b, float r, color_t c)
{
    const vec3 p[2] = { a, b };
    const float w[2] = { r, r };
    person_tube(m, p, w, 2, 4, c);
}

static void spar(mesh *m, vec3 a, vec3 b, float r0, float r1, color_t c, int fine)
{
    const vec3 p[2] = { a, b };
    const float w[2] = { r0, r1 };
    person_tube(m, p, w, 2, fine ? 8 : 5, c);
}

static vec3 side_point(const hull_station *s, float t, float side, float in)
{
    // round below, nearly upright at the rim
    const float w = (s->half - in) * powf(fmaxf(t, 0), 0.45f);
    return v3(s->x, s->keel + (s->rim - s->keel) * t, side * fmaxf(w, 0));
}

static hull_station station_at(const hull_station *s, int count, float t)
{
    int i = (int) t;
    i = i > count - 2 ? count - 2 : i;
    const float f = t - i;
    const hull_station *p[4] = { &s[i > 0 ? i - 1 : 0], &s[i], &s[i + 1], &s[i + 2 < count ? i + 2 : count - 1] };
    #define BLEND(k) (0.5f * (2 * p[1]->k + (p[2]->k - p[0]->k) * f + (2 * p[0]->k - 5 * p[1]->k + 4 * p[2]->k - p[3]->k) * f * f + (3 * p[1]->k - p[0]->k - 3 * p[2]->k + p[3]->k) * f * f * f))
    hull_station o = { BLEND(x), fmaxf(0.001f, BLEND(half)), BLEND(keel), BLEND(rim) };
    #undef BLEND
    return o;
}

static void hull(mesh *m, const hull_station *s, int count, const hull_colors *c, int fine)
{
    const int steps = (count - 1) * (fine ? 3 : 2), rows = fine ? PLANK_ROWS : 3;
    for (int i = 0; i < steps; i++) {
        const hull_station a = station_at(s, count, (float) i * (count - 1) / steps), b = station_at(s, count, (float) (i + 1) * (count - 1) / steps);
        for (int side = -1; side <= 1; side += 2) {
            for (int r = 0; r < rows; r++) {
                const float t0 = (float) r / rows, t1 = (r + 1.0f) / rows;
                vec3 p = side_point(&a, t0, side, 0), q = side_point(&b, t0, side, 0), u = side_point(&b, t1, side, 0), v = side_point(&a, t1, side, 0);
                mesh_quad_out(m, p, q, u, v, v3((a.x + b.x) / 2, (a.rim + b.rim) / 2 + 0.05f, 0), BOARDS(c->rows[r * PLANK_ROWS / rows + (fine ? 0 : 1)]));
                if (t1 * (a.rim - a.keel) + a.keel > c->deck_y) {
                    // inside, above the deck
                    vec3 ip = side_point(&a, t0, side, 0.014f), iq = side_point(&b, t0, side, 0.014f), iu = side_point(&b, t1, side, 0.014f), iv = side_point(&a, t1, side, 0.014f);
                    mesh_quad_out(m, ip, iq, iu, iv, v3((a.x + b.x) / 2, a.keel, side * 2.0f), BOARDS(c->inside));
                }
            }
            // the rail
            const vec3 rail[2] = { side_point(&a, 1, side, 0.005f), side_point(&b, 1, side, 0.005f) };
            const float w[2] = { 0.013f, 0.013f };
            person_tube(m, rail, w, 2, fine ? 6 : 4, c->rail);
        }
        // the deck
        const float ta = (c->deck_y - a.keel) / (a.rim - a.keel), tb = (c->deck_y - b.keel) / (b.rim - b.keel);
        if (ta > 0 && tb > 0) {
            const float wa = side_point(&a, fminf(ta, 1), 1, 0.010f).z, wb = side_point(&b, fminf(tb, 1), 1, 0.010f).z;
            mesh_quad_out(m, v3(a.x, c->deck_y, -wa), v3(b.x, c->deck_y, -wb), v3(b.x, c->deck_y, wb), v3(a.x, c->deck_y, wa), v3(a.x, c->deck_y - 1, 0),
                BOARDS(i % 2 ? c->deck : color_scale(c->deck, 0.94f)));
        }
    }
    if (c->transom) {
        const hull_station *a = &s[0];
        for (int r = 0; r < rows; r++) {
            const float t0 = (float) r / rows, t1 = (r + 1.0f) / rows;
            const vec3 p = side_point(a, t0, -1, 0), q = side_point(a, t0, 1, 0), u = side_point(a, t1, 1, 0), v = side_point(a, t1, -1, 0);
            mesh_quad_out(m, p, q, u, v, v3(a->x + 1, a->rim, 0), BOARDS(c->rows[r * PLANK_ROWS / rows + (fine ? 0 : 1)]));
            mesh_quad_out(m, p, q, u, v, v3(a->x - 1, a->rim, 0), BOARDS(c->inside));
        }
        spar(m, side_point(a, 1, -1, 0), side_point(a, 1, 1, 0), 0.013f, 0.013f, c->rail, fine);
    }
}

typedef struct {
    float x, y0, y1;            // at the mast; lower and upper edge
    float half0, half1;         // half as wide below and above
    float belly;                // how far it swells forward
    float lean;                 // the lower edge this far behind the upper one
    int emblem;
} sail_shape;

static vec3 sail_point(const sail_shape *s, float u, float v)
{
    // u from side to side, v from the lower edge up
    const float w = s->half0 + (s->half1 - s->half0) * v;
    return v3(s->x - s->lean * (1 - v) + s->belly * sinf(PI_F * (0.12f + 0.80f * v)) * (1 - 0.55f * u * u), s->y0 + (s->y1 - s->y0) * v - 0.03f * (1 - u * u) * (1 - v) * -1, u * w);
}

/** The red star on a sail: four long points, four short ones between them, painted on both sides */
static void star(mesh *m, const sail_shape *s, int fine)
{
    const int bands = fine ? 4 : 2;
    for (int i = 0; i < 16; i++) {
        vec3 last[2];
        for (int j = 0; j <= bands; j++) {
            vec3 now[2];
            for (int k = 0; k < 2; k++) {
                const int at = i + k;
                const float a = PI_F * at / 8, r = (at & 1 ? 0.15f : (at & 2 ? 0.30f : 0.46f)) * j / bands;
                now[k] = sail_point(s, r * cosf(a) * 1.15f, 0.5f + r * sinf(a) * 0.95f);
            }
            for (int side = -1; j && side <= 1; side += 2) {
                const vec3 out = v3(side * 0.007f, 0, 0), from = v3(s->x - side * 9.0f, now[0].y, 0);
                const color_t c = CLOTH(color_scale(j == 1 ? 0xf05848 : 0xd81c1c, side < 0 ? 1.0f : 0.90f));
                mesh_quad_out(m, v3_add(last[0], out), v3_add(last[1], out), v3_add(now[1], out), v3_add(now[0], out), from, c);
            }
            last[0] = now[0];
            last[1] = now[1];
        }
    }
}

static void sail(mesh *m, const sail_shape *s, color_t c, int fine)
{
    const int nu = fine ? 12 : 6, nv = fine ? 10 : 4;
    for (int i = 0; i < nu; i++) {
        for (int j = 0; j < nv; j++) {
            const float u0 = -1 + 2.0f * i / nu, u1 = -1 + 2.0f * (i + 1) / nu, v0 = (float) j / nv, v1 = (j + 1.0f) / nv;
            const vec3 p = sail_point(s, u0, v0), q = sail_point(s, u1, v0), r = sail_point(s, u1, v1), t = sail_point(s, u0, v1);
            const color_t k = color_scale(c, i & 1 ? 0.95f : 1.0f); // strips sewn together
            mesh_quad_out(m, p, q, r, t, v3(s->x - 9, (p.y + r.y) / 2, 0), CLOTH(k));
            mesh_quad_out(m, p, q, r, t, v3(s->x + 9, (p.y + r.y) / 2, 0), CLOTH(color_scale(k, 0.86f)));
        }
    }
    if (s->emblem) {
        star(m, s, fine);
    }
}

/** An oar with a long blade in the water */
static void oar(mesh *m, vec3 handle, vec3 end, color_t c, int fine)
{
    const vec3 d = v3_sub(end, handle), blade = v3_add(handle, v3_scale(d, 0.66f));
    spar(m, handle, blade, 0.009f, 0.009f, c, fine);
    const int first = m->count;
    const vec3 p[3] = { blade, v3_add(handle, v3_scale(d, 0.82f)), end };
    const float w[3] = { 0.010f, 0.026f, 0.020f };
    person_tube(m, p, w, 3, 6, color_scale(c, 0.85f));
    // flat
    for (int i = first; i < m->count; i++) {
        const float t = fmaxf(0, (handle.x - m->v[i].x) / (handle.x - end.x + 1e-6f)), z = handle.z + d.z * t;
        m->v[i].z = z + (m->v[i].z - z) * 0.35f;
    }
}

/** Flecks of foam on the water: along both sides and in the wake behind */
static void foam(mesh *m, float stern, float bow, float half, float wake, float phase, int count)
{
    for (int i = 0; i < count; i++) {
        const float t = rnd(i, 1), side = i & 1 ? 1.0f : -1.0f;
        float drift = rnd(i, 2) + (phase < 0 ? 0 : phase), x, z;
        drift -= floorf(drift);
        if (i % 3 == 0) {
            x = bow - (bow - stern) * t;
            z = side * (half * sinf(PI_F * (0.15f + 0.75f * t)) + 0.015f + 0.05f * drift);
        } else {
            x = stern - wake * drift;
            z = side * rnd(i, 3) * (half * 0.5f + 0.35f * half * drift);
        }
        const float r = (0.020f + 0.022f * rnd(i, 4)) * (phase < 0 ? 0.8f : sinf(PI_F * (0.1f + 0.9f * drift)));
        const color_t c = color_mix(0x5c84ac, 0xe4eef4, 0.35f + 0.65f * rnd(i, 5));
        const float a = rnd(i, 6) * 6.28f, y = 0.006f + 0.004f * rnd(i, 7);
        vec3 p[5];
        for (int k = 0; k < 5; k++) {
            const float b = a + 2 * PI_F * k / 5;
            p[k] = v3(x + r * 1.5f * cosf(b), y, z + r * sinf(b) * 0.8f);
        }
        for (int k = 1; k < 4; k++) {
            mesh_tri_out(m, p[0], p[k], p[k + 1], v3(x, y - 1, z), c);
        }
    }
}

/** Rocks what was added since `first`: round the way it goes and across it */
static void rock_boat(mesh *m, int first, float phase, float amount)
{
    if (phase < 0) {
        return;
    }
    const float roll = amount * sinf(2 * PI_F * phase), pitch = 0.4f * amount * cosf(2 * PI_F * phase), up = 0.006f * sinf(2 * PI_F * phase + 1);
    for (int i = first; i < m->count; i++) {
        const float x = m->v[i].x, y = m->v[i].y, z = m->v[i].z;
        m->v[i].z = z - roll * y;
        m->v[i].x = x - pitch * y;
        m->v[i].y = y + roll * z + pitch * x + up;
    }
}

void boat_trader(mesh *m, float phase, int fine)
{
    const color_t tar = 0x2e2418, brown = 0x54422c, grey = 0x8a8478, spars = 0x5a4420, straw = 0xc8a45c;
    static const hull_station STATIONS[9] = { { -0.66f, 0.030f, 0.060f, 0.330f }, { -0.60f, 0.130f, -0.02f, 0.290f }, { -0.46f, 0.215f, -0.06f, 0.240f },
        { -0.22f, 0.258f, -0.07f, 0.205f }, { 0.05f, 0.262f, -0.07f, 0.200f }, { 0.30f, 0.232f, -0.07f, 0.215f }, { 0.50f, 0.160f, -0.05f, 0.255f },
        { 0.63f, 0.070f, 0.0f, 0.310f }, { 0.71f, 0.012f, 0.10f, 0.370f } };
    const hull_colors colors = { { tar, tar, 0x3c3020, brown, 0x443420, 0x6a5638 }, 0x6a5232, 0x9a7c4c, grey, 0.115f, 0 };
    const int first = m->count;
    hull(m, STATIONS, 9, &colors, fine);
    // the stern curls up and over like a goose's neck
    vec3 neck[9];
    float nr[9];
    for (int i = 0; i < 9; i++) {
        const float t = i / 8.0f, a = PI_F * (1.02f - 1.32f * fmaxf(0, t - 0.25f) / 0.75f);
        neck[i] = t < 0.25f ? v3(-0.655f - 0.02f * t, 0.29f + 0.62f * t, 0) : v3(-0.585f + 0.075f * cosf(a), 0.445f + 0.085f * sinf(a), 0);
        nr[i] = 0.024f - 0.012f * t;
    }
    person_tube(m, neck, nr, 9, fine ? 8 : 5, straw);
    person_ball(m, neck[8], 0.026f, 0.015f, 0.014f, fine ? 8 : 5, fine ? 5 : 3, straw, 0x8a6a34);
    spar(m, v3(0.68f, 0.30f, 0), v3(0.735f, 0.42f, 0), 0.022f, 0.014f, brown, fine);
    // a deckhouse of wicker with a round roof
    const float hx0 = -0.50f, hx1 = -0.20f;
    const int n = fine ? 10 : 6;
    for (int i = 0; i < n; i++) {
        const float a = PI_F * i / n, b = PI_F * (i + 1) / n;
        #define ROUND(x, q) v3(x, 0.115f + 0.215f * powf(fabsf(sinf(q)), 0.6f), 0.150f * cosf(q))
        for (int k = 0; k < (fine ? 4 : 2); k++) {
            const float t = 1.0f / (fine ? 4 : 2), xa = hx0 + (hx1 - hx0) * k * t, xb = hx0 + (hx1 - hx0) * (k + 1) * t;
            mesh_quad_out(m, ROUND(xa, a), ROUND(xa, b), ROUND(xb, b), ROUND(xb, a), v3((xa + xb) / 2, 0.15f, 0), THATCHED((i + k) & 1 ? 0x7a6a2c : 0x94823a));
        }
        mesh_tri_out(m, ROUND(hx0, a), ROUND(hx0, b), v3(hx0, 0.115f, 0), v3(0, 0.15f, 0), THATCHED(0x7a6a2c));
        mesh_tri_out(m, ROUND(hx1, a), ROUND(hx1, b), v3(hx1, 0.115f, 0), v3(-0.35f, 0.15f, 0), THATCHED(0x84743a));
        #undef ROUND
    }
    mesh_box(m, hx1 + 0.002f, 0.115f, -0.045f, hx1 + 0.006f, 0.245f, 0.045f, 0x241c12, 0x241c12);
    for (int s = -1; s <= 1; s += 2) {
        // hoops of cane at both ends of it
        vec3 h[7];
        float hr[7];
        for (int i = 0; i < 7; i++) {
            const float a = PI_F * i / 6;
            h[i] = v3(s < 0 ? hx0 : hx1, 0.12f + 0.22f * powf(fabsf(sinf(a)), 0.6f), 0.157f * cosf(a));
            hr[i] = 0.008f;
        }
        person_tube(m, h, hr, 7, 5, straw);
    }
    // the cargo: big brown jars in heaps
    static const float JARS[14][3] = { { -0.115f, 0.115f, -0.12f }, { -0.115f, 0.115f, 0.0f }, { -0.115f, 0.115f, 0.12f }, { 0.0f, 0.115f, -0.13f }, { 0.0f, 0.115f, -0.01f },
        { 0.0f, 0.115f, 0.13f }, { 0.11f, 0.115f, -0.12f }, { 0.11f, 0.115f, 0.12f }, { -0.06f, 0.225f, -0.07f }, { -0.06f, 0.225f, 0.06f }, { 0.055f, 0.225f, -0.07f },
        { 0.05f, 0.225f, 0.07f }, { -0.005f, 0.320f, 0.0f }, { 0.33f, 0.115f, 0.09f } };
    for (int i = 0; i < 14; i++) {
        const color_t c = color_vary(0xa8543a, i, 0.16f);
        pot(m, JARS[i][0], JARS[i][1] - 0.02f * (i > 7 && i < 13), JARS[i][2], 0.150f, 0.062f, 0, c, 0);
    }
    pot(m, 0.36f, 0.115f, -0.07f, 0.12f, 0.05f, 0, 0xd8ccb4, 0);
    shape_sack(m, 0.44f, 0.02f, 0.115f, 0.10f, 0xc8b890);
    // mast, yard and the big sail
    const float mx = 0.19f;
    spar(m, v3(mx, 0.10f, 0), v3(mx - 0.02f, 0.93f, 0), 0.018f, 0.012f, spars, fine);
    spar(m, v3(mx + 0.005f, 0.875f, -0.41f), v3(mx + 0.005f, 0.875f, 0.41f), 0.013f, 0.013f, spars, fine);
    const sail_shape big = { mx + 0.02f, 0.27f, 0.87f, 0.44f, 0.37f, 0.20f, -0.02f, 1 };
    sail(m, &big, 0xf8f6f0, fine);
    for (int s = -1; s <= 1; s += 2) {
        rope(m, v3(mx - 0.02f, 0.90f, 0), v3(-0.22f, 0.215f, s * 0.245f), 0.0035f, 0x6a5630);
        rope(m, sail_point(&big, s, 0), v3(-0.05f, 0.20f, s * 0.255f), 0.0035f, 0x6a5630);
        rope(m, v3(mx - 0.02f, 0.92f, 0), v3(mx + 0.005f, 0.88f, s * 0.38f), 0.0030f, 0x6a5630);
    }
    // the small sail over the bow
    spar(m, v3(0.60f, 0.24f, 0), v3(0.90f, 0.60f, 0), 0.014f, 0.009f, spars, fine);
    const sail_shape small = { 0.875f, 0.33f, 0.575f, 0.150f, 0.135f, 0.045f, 0.02f, 1 };
    sail(m, &small, 0xf4f2ec, fine);
    spar(m, v3(0.880f, 0.578f, -0.15f), v3(0.880f, 0.578f, 0.15f), 0.008f, 0.008f, spars, fine);
    rope(m, v3(mx - 0.02f, 0.92f, 0), v3(0.90f, 0.60f, 0), 0.0035f, 0x6a5630);
    // steering oars at both quarters
    for (int s = -1; s <= 1; s += 2) {
        oar(m, v3(-0.42f, 0.36f, s * 0.20f), v3(-0.70f, -0.08f, s * 0.31f), straw, fine);
    }
    rock_boat(m, first, phase, 0.028f);
    foam(m, -0.62f, 0.66f, 0.262f, 0.42f, phase, fine ? 90 : 40);
}

void boat_fisher(mesh *m, float phase, int fishing, int fine)
{
    const color_t tar = 0x2a241c, cream = 0xe8d2a0, spars = 0x6a5424, white = 0xf0eee6, straw = 0xd8a848, net = 0x243c90;
    static const hull_station STATIONS[8] = { { -0.56f, 0.205f, -0.03f, 0.215f }, { -0.38f, 0.232f, -0.05f, 0.200f }, { -0.12f, 0.248f, -0.06f, 0.190f },
        { 0.14f, 0.248f, -0.06f, 0.195f }, { 0.38f, 0.218f, -0.06f, 0.215f }, { 0.58f, 0.145f, -0.04f, 0.255f }, { 0.70f, 0.065f, 0.0f, 0.300f }, { 0.765f, 0.012f, 0.08f, 0.340f } };
    const hull_colors colors = { { tar, tar, 0x3a342a, white, 0xc8c4b8, 0x5a4a34 }, 0xc8ac74, cream, 0x4a3a24, 0.100f, 1 };
    const int first = m->count;
    hull(m, STATIONS, 8, &colors, fine);
    // the bow curls inwards
    vec3 curl[8];
    float cr[8];
    for (int i = 0; i < 8; i++) {
        const float t = i / 7.0f, a = -0.5f + 3.9f * t;
        curl[i] = v3(0.700f + 0.070f * cosf(a), 0.385f + 0.075f * sinf(a), 0);
        cr[i] = 0.021f - 0.011f * t;
    }
    person_tube(m, curl, cr, 8, fine ? 8 : 5, straw);
    // a hold amidships, thwarts, coils and jars
    mesh_box(m, 0.06f, 0.098f, -0.12f, 0.20f, 0.112f, 0.12f, TIMBER(0x8a6a3a), 0x1c1610);
    for (int k = 0; k < 2; k++) {
        mesh_box(m, -0.36f + k * 0.76f, 0.155f, -0.215f + k * 0.02f, -0.31f + k * 0.76f, 0.170f, 0.215f - k * 0.02f, TIMBER(0xb08c50), TIMBER(0xd0ac70));
    }
    pot(m, -0.17f, 0.100f, fishing ? 0.10f : 0.12f, 0.155f, 0.058f, 0, 0xb04c2c, 0);
    pot(m, -0.17f, 0.100f, -0.13f, 0.120f, 0.048f, 0, 0xa04428, 0);
    pot(m, 0.46f, 0.100f, 0.10f, 0.120f, 0.046f, 0, 0xb04c2c, 0);
    pot(m, 0.47f, 0.100f, -0.10f, 0.110f, 0.044f, 0, 0xc05c38, 0);
    models_tub(m, -0.44f, 0.100f, 0.0f, 0.052f, 0.066f, 0.07f, 0.05f, fine ? 12 : 7, 0xb88c4c, 5);
    for (int i = 0; i < 6; i++) {
        person_ball(m, v3(-0.44f + 0.03f * cosf(i * 1.1f), 0.166f + 0.004f * i, 0.03f * sinf(i * 1.1f)), 0.034f, 0.008f, 0.011f, 6, 4, 0xc0d4dc, 0x6a8494);
    }
    const float mx = 0.32f;
    spar(m, v3(mx, 0.09f, 0), v3(mx - 0.02f, 0.99f, 0), 0.017f, 0.010f, spars, fine);
    for (int s = -1; s <= 1; s += 2) {
        rope(m, v3(mx - 0.02f, 0.93f, 0), v3(-0.02f, 0.195f, s * 0.245f), 0.0045f, 0x6a5428);
        rope(m, v3(mx - 0.02f, 0.93f, 0), v3(0.10f, 0.195f, s * 0.245f), 0.0045f, 0x6a5428);
    }
    rope(m, v3(mx - 0.02f, 0.95f, 0), v3(0.755f, 0.345f, 0), 0.0045f, 0x6a5428);
    spar(m, v3(mx + 0.01f, 0.84f, -0.42f), v3(mx + 0.01f, 0.84f, 0.42f), 0.012f, 0.012f, spars, fine);
    if (!fishing) {
        const sail_shape s = { mx + 0.02f, 0.30f, 0.835f, 0.40f, 0.38f, 0.11f, 0.02f, 0 };
        sail(m, &s, 0xe8e6e0, fine);
        for (int k = -1; k <= 1; k += 2) {
            rope(m, sail_point(&s, k, 0), v3(0.12f, 0.20f, k * 0.245f), 0.0035f, 0x6a5428);
        }
        // a frame at the stern trails the net
        spar(m, v3(-0.50f, 0.20f, -0.17f), v3(-0.86f, 0.36f, -0.19f), 0.012f, 0.009f, spars, fine);
        spar(m, v3(-0.50f, 0.20f, 0.17f), v3(-0.86f, 0.36f, 0.19f), 0.012f, 0.009f, spars, fine);
        spar(m, v3(-0.84f, 0.355f, -0.23f), v3(-0.84f, 0.355f, 0.23f), 0.010f, 0.010f, spars, fine);
        const int nu = fine ? 12 : 6, nv = fine ? 9 : 5;
        #define NET(i, j) v3(-0.855f - 0.09f * sinf(PI_F * (j) / nv * 0.9f), 0.35f - 0.36f * (j) / nv, (-0.20f + 0.40f * (i) / nu) * (1 - 0.25f * (j) / nv))
        for (int i = 0; i <= nu; i++) {
            for (int j = 0; j < nv; j++) {
                rope(m, NET(i, j), NET(i, j + 1), 0.0028f, net);
                if (i < nu) {
                    rope(m, NET(i, j), NET(i + 1, j), 0.0028f, color_scale(net, 1.3f));
                }
            }
        }
        #undef NET
        rock_boat(m, first, phase, 0.030f);
        foam(m, -0.60f, 0.70f, 0.248f, 0.46f, phase, fine ? 90 : 40);
        return;
    }
    // the sail is rolled up on its yard
    for (int k = 0; k < 6; k++) {
        const float z0 = -0.38f + k * 0.127f, z1 = z0 + 0.127f;
        const vec3 p[4] = { v3(mx + 0.02f, 0.805f, z0), v3(mx + 0.02f, 0.795f, z0 + 0.03f), v3(mx + 0.02f, 0.795f, z1 - 0.03f), v3(mx + 0.02f, 0.805f, z1) };
        const float w[4] = { 0.018f, 0.034f, 0.034f, 0.018f };
        person_tube(m, p, w, 4, fine ? 8 : 5, k & 1 ? 0xdcd8d0 : 0xf0eee8);
    }
    // two arms hold a net full of glittering fish over the starboard side
    vec3 foot = v3(-0.14f, 0.12f, 0.12f), ends[2] = { v3(-0.36f, 0.86f, 0.56f), v3(0.06f, 0.72f, 0.62f) }, middle = v3(-0.16f, 0.10f, 0.58f);
    for (int k = 0; k < 2; k++) {
        spar(m, foot, ends[k], 0.016f, 0.010f, spars, fine);
    }
    rope(m, v3(mx - 0.02f, 0.95f, 0), ends[1], 0.0040f, 0x4a3c20);
    const int ring = fine ? 14 : 8;
    vec3 last = v3(0, 0, 0);
    for (int i = 0; i <= ring; i++) {
        const float a = 2 * PI_F * i / ring;
        vec3 p = v3(middle.x + 0.25f * cosf(a), middle.y + 0.05f, middle.z + 0.19f * sinf(a));
        if (i) {
            rope(m, last, p, 0.0055f, 0x3a5cb0);
            rope(m, p, v3(middle.x + 0.10f * cosf(a), -0.01f, middle.z + 0.08f * sinf(a)), 0.0035f, net);
            rope(m, v3_lerp(last, v3(middle.x, -0.02f, middle.z), 0.4f), v3_lerp(p, v3(middle.x, -0.02f, middle.z), 0.4f), 0.0030f, net);
        }
        if (i % (ring / 4 ? ring / 4 : 1) == 0) {
            rope(m, p, ends[p.x > middle.x], 0.0032f, 0x2c3460);
        }
        last = p;
    }
    for (int i = 0; i < (fine ? 34 : 16); i++) {
        const float jump = phase < 0 ? 0 : sinf(2 * PI_F * (phase + rnd(i, 1))), a = i * 2.4f, d = 0.17f * sqrtf((i + 0.5f) / (fine ? 34 : 16));
        const color_t c = rnd(i, 2) > 0.6f ? 0xd8fcfc : (rnd(i, 2) > 0.3f ? 0x48c8d8 : 0x2090b0);
        const int f = m->count;
        person_ball(m, v3(0, 0, 0), 0.036f, 0.011f, 0.009f, fine ? 6 : 4, fine ? 4 : 3, c, color_scale(c, 0.6f));
        mesh_tri_out(m, v3(-0.030f, 0, 0), v3(-0.052f, 0.012f, 0), v3(-0.052f, -0.012f, 0), v3(0, 0, -1), c);
        mesh_tri_out(m, v3(-0.030f, 0, 0), v3(-0.052f, 0.012f, 0), v3(-0.052f, -0.012f, 0), v3(0, 0, 1), c);
        mesh_rotate(m, f, a * 1.7f, 0, 0);
        for (int k = f; k < m->count; k++) {
            m->v[k].x += middle.x + d * cosf(a);
            m->v[k].y += 0.045f + 0.03f * rnd(i, 4) + 0.014f * jump;
            m->v[k].z += middle.z + d * 0.75f * sinf(a);
        }
    }
    oar(m, v3(-0.44f, 0.36f, -0.22f), v3(-0.74f, -0.08f, -0.42f), straw, fine);
    rock_boat(m, first, phase, 0.022f);
    foam(m, -0.60f, 0.70f, 0.248f, 0.10f, phase, fine ? 60 : 30);
}

/** One fish, or a dolphin when it is large, leaping: at (x, z), heading `turn`, `up` out of the water */
static void leaping_fish(mesh *m, float x, float z, float turn, float up, float size, color_t back, color_t belly)
{
    const int first = m->count;
    const body_ring rings[6] = { { -0.12f, -0.030f, 0.006f, 0.005f, back, belly }, { -0.08f, -0.008f, 0.016f, 0.012f, back, belly }, { -0.02f, 0.012f, 0.028f, 0.021f, back, belly },
        { 0.04f, 0.010f, 0.026f, 0.020f, back, belly }, { 0.085f, -0.008f, 0.015f, 0.012f, back, belly }, { 0.115f, -0.026f, 0.004f, 0.004f, back, belly } };
    creature_body(m, rings, 6, 0, 2, 7);
    for (int s = -1; s <= 1; s += 2) {
        mesh_tri_out(m, v3(-0.115f, -0.030f, 0), v3(-0.155f, -0.046f, s * 0.034f), v3(-0.130f, -0.040f, 0), v3(-0.13f, -1, 0), back);
        mesh_tri_out(m, v3(-0.115f, -0.030f, 0), v3(-0.155f, -0.046f, s * 0.034f), v3(-0.130f, -0.040f, 0), v3(-0.13f, 1, 0), back);
        mesh_tri_out(m, v3(0.015f, 0.036f, 0), v3(-0.022f, 0.036f, 0), v3(-0.024f, 0.066f, 0), v3(0, 0.04f, s), back);
    }
    mesh_rotate(m, first, turn, 0, 0);
    for (int i = first; i < m->count; i++) {
        m->v[i].x = m->v[i].x * size + x;
        m->v[i].y = m->v[i].y * size + up;
        m->v[i].z = m->v[i].z * size + z;
    }
}

void boat_wreck(mesh *m, float phase)
{
    // the hull lies on its side just under the water: a dark shape
    const float t = phase < 0 ? 0 : phase;
    static const float EDGE[12][2] = { { -0.66f, 0.02f }, { -0.52f, -0.16f }, { -0.25f, -0.23f }, { 0.08f, -0.24f }, { 0.38f, -0.18f }, { 0.60f, -0.06f }, { 0.68f, 0.05f },
        { 0.52f, 0.13f }, { 0.22f, 0.20f }, { -0.10f, 0.22f }, { -0.40f, 0.18f }, { -0.60f, 0.10f } };
    for (int i = 0; i < 12; i++) {
        const int k = (i + 1) % 12;
        const vec3 a = v3(EDGE[i][0], 0.004f, EDGE[i][1]), b = v3(EDGE[k][0], 0.004f, EDGE[k][1]);
        mesh_tri_out(m, a, b, v3(0, 0.004f, 0), v3(0, -1, 0), 0x14284c);
        const vec3 a2 = v3(EDGE[i][0] * 0.82f, 0.007f, EDGE[i][1] * 0.72f), b2 = v3(EDGE[k][0] * 0.82f, 0.007f, EDGE[k][1] * 0.72f);
        mesh_tri_out(m, a2, b2, v3(0, 0.007f, 0), v3(0, -1, 0), 0x1c3a5e);
    }
    for (int i = 0; i < 7; i++) {
        // its ribs shine through, the last ones break the surface
        const float x = -0.45f + i * 0.15f, w = 0.17f * sinf(PI_F * (0.2f + 0.1f * i));
        mesh_box(m, x, 0.004f, -w, x + 0.022f, 0.010f, w, 0x2a4a62, 0x2a4a62);
        if (i > 3) {
            const vec3 p[3] = { v3(x, -0.02f, -w), v3(x - 0.01f, 0.05f, -w - 0.02f), v3(x - 0.03f, 0.10f - 0.012f * i, -w - 0.005f) };
            const float r[3] = { 0.013f, 0.011f, 0.007f };
            person_tube(m, p, r, 3, 6, 0x4a3c28);
        }
    }
    // the mast sticks out, broken off, with a rag on its yard
    spar(m, v3(0.02f, -0.02f, 0.02f), v3(-0.10f, 0.42f, 0.10f), 0.020f, 0.014f, 0x5a4828, 1);
    spar(m, v3(-0.09f, 0.34f, -0.08f), v3(-0.07f, 0.26f, 0.28f), 0.010f, 0.008f, 0x5a4828, 1);
    const vec3 rag[4] = { v3(-0.085f, 0.325f, -0.02f), v3(-0.075f, 0.285f, 0.17f), v3(-0.065f, 0.16f + 0.01f * sinf(2 * PI_F * t), 0.12f), v3(-0.08f, 0.20f, 0.02f) };
    mesh_quad_out(m, rag[0], rag[1], rag[2], rag[3], v3(-1, 0.25f, 0), CLOTH(0xc8c0b0));
    mesh_quad_out(m, rag[0], rag[1], rag[2], rag[3], v3(1, 0.25f, 0), CLOTH(0xa8a090));
    for (int k = 0; k < 2; k++) {
        // jars bob next to it
        const float up = 0.008f * sinf(2 * PI_F * (t + k * 0.4f));
        const int first = m->count;
        pot(m, 0, 0, 0, 0.11f, 0.044f, 0, 0xd07838, 0);
        for (int i = first; i < m->count; i++) {
            const float x = m->v[i].x, y = m->v[i].y - 0.05f;
            m->v[i].x = x * 0.5f - y * 0.86f + (k ? 0.40f : 0.22f);
            m->v[i].y = x * 0.86f + y * 0.5f + 0.018f + up;
            m->v[i].z += k ? 0.22f : 0.30f;
        }
    }
    foam(m, -0.5f, 0.55f, 0.22f, 0.0f, ANIMAL_STANDS, 26);
    // a dolphin goes round it and leaps
    const float a = 2 * PI_F * t;
    leaping_fish(m, 0.05f + 0.55f * cosf(a), -0.36f * sinf(a) - 0.05f, a + PI_F / 2, -0.03f + 0.10f * fmaxf(0, sinf(2 * a)), 1.0f, 0x3a5a80, 0xc0d0dc);
}

void boat_flotsam(mesh *m, int kind, int sheep, float phase, int fine)
{
    const float t = phase < 0 ? 0 : phase, bob = 0.006f * sinf(2 * PI_F * t);
    const int first = m->count;
    if (kind == 3) {
        // fish near the surface
        for (int i = 0; i < 3; i++) {
            const float a = 2 * PI_F * (t + i / 3.0f);
            leaping_fish(m, 0.14f * cosf(a), -0.10f * sinf(a), a + PI_F / 2, -0.012f + 0.03f * fmaxf(0, sinf(a * 2 + i)), 0.55f, 0x3c78a8, 0x9cc4d8);
        }
        return;
    }
    if (kind == 1) {
        for (int i = 0; i < 5; i++) {
            const float a = i * 1.7f, x = 0.07f * cosf(a * 2), z = 0.06f * sinf(a);
            spar(m, v3(x - 0.06f * cosf(a), 0.008f, z - 0.05f * sinf(a)), v3(x + 0.06f * cosf(a), 0.014f, z + 0.05f * sinf(a)), 0.009f, 0.006f, i & 1 ? 0x6a4c2c : 0x8a6438, fine);
        }
    } else {
        // boards of a raft, or driftwood with a barrel
        const int n = kind == 2 ? 5 : 3;
        for (int i = 0; i < n; i++) {
            const float z = (i - (n - 1) / 2.0f) * 0.062f, x = 0.03f * (rnd(i, 1) - 0.5f), l = kind == 2 ? 0.24f : 0.16f;
            const color_t c = i & 1 ? 0x8a6034 : 0xa8784a;
            mesh_box(m, x - l * (0.8f + 0.2f * rnd(i, 2)), -0.004f, z - 0.028f, x + l * (0.8f + 0.2f * rnd(i, 3)), 0.020f, z + 0.028f, TIMBER(c), TIMBER(color_scale(c, 1.15f)));
        }
        mesh_box(m, -0.10f, 0.020f, -0.09f, -0.07f, 0.032f, 0.09f, TIMBER(0x6a4826), TIMBER(0x80582e));
        if (kind == 2) {
            mesh_box(m, 0.08f, 0.020f, -0.14f, 0.11f, 0.032f, 0.14f, TIMBER(0x6a4826), TIMBER(0x80582e));
            models_cask(m, 0.02f, 0.020f, 0.02f, 0.045f, 0.10f, 3);
            spar(m, v3(-0.20f, 0.01f, 0.18f), v3(0.14f, 0.012f, 0.24f), 0.014f, 0.010f, 0x7a5634, fine);
        } else if (sheep) {
            const int s = m->count;
            animal_sheep(m, ANIMAL_STANDS, 0, 0, fine);
            for (int i = s; i < m->count; i++) {
                m->v[i].y += 0.020f;
            }
        }
    }
    for (int i = first; i < m->count; i++) {
        m->v[i].y += bob + 0.06f * bob * m->v[i].x;
    }
    foam(m, -0.14f, 0.14f, kind == 1 ? 0.08f : 0.12f, 0.04f, ANIMAL_STANDS, 12);
}

void boat_gulls(mesh *m, float phase)
{
    const float t = phase < 0 ? 0 : phase;
    for (int i = 0; i < 4; i++) {
        // each on a circle of its own, leaning into the turn
        const float a = 2 * PI_F * (t + i * 0.27f), r = 0.22f + 0.05f * (i & 1), y = 0.42f + 0.09f * i;
        const float beat = sinf(2 * PI_F * (t * 3 + i * 0.3f)), up = 0.030f * beat + 0.012f;
        const int first = m->count;
        const body_ring body[5] = { { -0.050f, 0.002f, 0.003f, 0.010f, 0xe8e8e8, 0xe8e8e8 }, { -0.022f, 0.002f, 0.010f, 0.011f, 0xf4f4f4, 0xffffff }, { 0.010f, 0.003f, 0.013f, 0.012f, 0xf8f8f8, 0xffffff },
            { 0.032f, 0.008f, 0.009f, 0.008f, 0xffffff, 0xffffff }, { 0.046f, 0.007f, 0.003f, 0.003f, 0xe8a030, 0xe8a030 } };
        creature_body(m, body, 5, 0, 1, 6);
        for (int s = -1; s <= 1; s += 2) {
            const vec3 a0 = v3(0.018f, 0.008f, s * 0.008f), b0 = v3(-0.014f, 0.006f, s * 0.008f), a1 = v3(0.020f, 0.010f + up, s * 0.052f), b1 = v3(-0.012f, 0.008f + up, s * 0.052f),
                tip = v3(-0.018f, 0.008f + up * 0.6f, s * 0.108f);
            for (int side = -1; side <= 1; side += 2) {
                const vec3 in = v3(0, side * 1.0f, s * 0.05f);
                const color_t c = side < 0 ? 0xd4d8dc : 0xf4f4f4;
                mesh_quad_out(m, a0, b0, b1, a1, in, c);
                mesh_tri_out(m, a1, b1, tip, in, c);
                mesh_tri_out(m, v3_lerp(a1, tip, 0.7f), v3_lerp(b1, tip, 0.7f), v3_add(tip, v3(-0.004f, 0, 0)), in, 0x3a3c40);
            }
        }
        mesh_rotate(m, first, a + PI_F / 2, 0, 0);
        for (int k = first; k < m->count; k++) {
            m->v[k].x += r * cosf(a);
            m->v[k].y += y;
            m->v[k].z -= r * sinf(a);
        }
    }
}

void model_signpost(mesh *m, int leaves)
{
    const color_t c = leaves ? 0x2848c8 : 0xc82820, post = 0xf0ece0;
    mesh_box(m, -0.045f, 0, -0.045f, 0.045f, 0.03f, 0.045f, MASONRY(0xb0a894), 0xc0b8a4);
    mesh_box(m, -0.024f, 0.03f, -0.024f, 0.024f, 0.78f, 0.024f, TIMBER(post), TIMBER(post));
    mesh_pyramid(m, -0.032f, -0.032f, 0.032f, 0.032f, 0.78f, 0.04f, c);
    // a board with a point: along +x
    const float y0 = 0.50f, y1 = 0.70f, x0 = -0.17f, x1 = 0.20f, tip = 0.34f;
    for (int s = -1; s <= 1; s += 2) {
        const float z = s * 0.036f, z2 = s * 0.040f;
        const vec3 in = v3(0, 0.6f, -s);
        mesh_quad_out(m, v3(x0, y0, z), v3(x1, y0, z), v3(x1, y1, z), v3(x0, y1, z), in, TIMBER(c));
        mesh_tri_out(m, v3(x1, y0 - 0.04f, z), v3(tip, (y0 + y1) / 2, z), v3(x1, y1 + 0.04f, z), in, TIMBER(c));
        // a white arrow on it
        mesh_quad_out(m, v3(x0 + 0.05f, 0.58f, z2), v3(x1 - 0.02f, 0.58f, z2), v3(x1 - 0.02f, 0.62f, z2), v3(x0 + 0.05f, 0.62f, z2), in, 0xf8f4e8);
        mesh_tri_out(m, v3(x1 - 0.03f, 0.545f, z2), v3(tip - 0.06f, 0.60f, z2), v3(x1 - 0.03f, 0.655f, z2), in, 0xf8f4e8);
    }
    const vec3 rim[7] = { v3(x0, y0, 0), v3(x1, y0, 0), v3(x1, y0 - 0.04f, 0), v3(tip, (y0 + y1) / 2, 0), v3(x1, y1 + 0.04f, 0), v3(x1, y1, 0), v3(x0, y1, 0) };
    for (int i = 0; i < 7; i++) {
        const vec3 a = rim[i], b = rim[(i + 1) % 7];
        mesh_quad_out(m, v3(a.x, a.y, -0.036f), v3(b.x, b.y, -0.036f), v3(b.x, b.y, 0.036f), v3(a.x, a.y, 0.036f), v3(0.05f, 0.6f, 0), color_scale(c, 0.8f));
    }
}
