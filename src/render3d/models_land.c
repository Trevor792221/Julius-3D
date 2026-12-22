// Marble quarry, iron mine, timber yard and the plants of the vegetable and vine farms, from the game's pictures

#include "models_yards.h"
#include "models_person.h"

#define ANGLE(i, n) (2 * (float) M_PI * (i) / (n))

/** Rises from 0 at t0 to 1 at t1, evenly */
static float ramp(float t, float t0, float t1)
{
    t = (t - t0) / (t1 - t0);
    return t < 0 ? 0 : (t > 1 ? 1 : t);
}

static float eased(float t)
{
    return t * t * (3 - 2 * t);
}

/** Log from a to b with pale sawn ends */
static void trunk(mesh *m, vec3 a, vec3 b, float r, color_t bark, unsigned int seed)
{
    vec3 p[3] = { a, v3_lerp(a, b, 0.5f), b };
    p[1].y += 0.006f * (rnd(seed, 1) - 0.5f);
    const float w[3] = { r * 1.05f, r, r * 0.94f };
    person_tube(m, p, w, 3, 8, TIMBER(color_vary(bark, seed, 0.09f)));
    vec3 along = v3_scale(v3_normalize(v3_sub(b, a)), 0.004f), side = v3_normalize(v3(-along.z, 0, along.x)), up = v3(0, 1, 0);
    for (int e = 0; e < 2; e++) {
        vec3 c = e ? v3_add(b, along) : v3_sub(a, along);
        for (int i = 0; i < 8; i++) {
            float s0 = ANGLE(i, 8), s1 = ANGLE(i + 1, 8), q = r * 0.96f;
            vec3 u = v3_add(c, v3_add(v3_scale(side, cosf(s0) * q), v3_scale(up, sinf(s0) * q))), v = v3_add(c, v3_add(v3_scale(side, cosf(s1) * q), v3_scale(up, sinf(s1) * q)));
            mesh_tri_out(m, c, u, v, e ? a : b, TIMBER(0xe0c090));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Marble quarry

#define QUARRY_DEPTH 0.6f
#define JIB_X 1.3f
#define JIB_Y 0.88f
#define JIB_Z 0.84f
#define WHEEL_X 1.46f
#define WHEEL_Y 0.62f
#define WHEEL_Z 0.25f

/** The rim of the quarry: radius from its middle at each of 32 angles, from north-east round by the south */
static vec3 quarry_rim(int i, float share, float y)
{
    static const float RADIUS[16] = { 0.7f, 0.72f, 0.76f, 0.75f, 0.7f, 0.69f, 0.7f, 0.67f, 0.66f, 0.72f, 0.76f, 0.7f, 0.66f, 0.64f, 0.68f, 0.7f };
    float r = i & 1 ? (RADIUS[i / 2 % 16] + RADIUS[(i / 2 + 1) % 16]) / 2 : RADIUS[i / 2 % 16], a = ANGLE(i, 32);
    return v3(1.13f + r * share * cosf(a), y, 1.06f + r * share * sinf(a));
}

void models_marble_quarry(mesh *m, unsigned int seed)
{
    enum { SEGS = 32, ROWS = 4 };
    const float y = 0.008f;
    vec3 middle = v3(1.13f, -QUARRY_DEPTH / 2, 1.06f), below = v3(1.13f, -5, 1.06f);
    for (int i = 0; i < SEGS; i++) {
        // grass from the edge of the site to the rim, worn to yellow clay near it
        vec3 rim[2], mid[2], outer[2];
        for (int k = 0; k < 2; k++) {
            float a = ANGLE(i + k, SEGS), c = cosf(a), s = sinf(a), big = fmaxf(fabsf(c), fabsf(s));
            rim[k] = quarry_rim(i + k, 1, y - 0.006f);
            outer[k] = v3(1 + c / big, y, 1 + s / big);
            mid[k] = v3_lerp(rim[k], outer[k], 0.2f + 0.45f * rnd(seed + 9, (i + k) % SEGS));
            mid[k].y = y + 0.02f;
        }
        unsigned int own = seed + (unsigned int) i;
        mesh_quad_out(m, rim[0], rim[1], mid[1], mid[0], below, rnd(own, 4) < 0.5f ? TURFED(color_vary(0x8c9c38, own, 0.08f)) : SANDY(color_vary(rnd(own, 5) < 0.6f ? 0xb8ac4c : 0xd4c87c, own, 0.06f)));
        mesh_quad_out(m, mid[0], mid[1], outer[1], outer[0], below, TURFED(color_vary(0x6c8428, own, 0.05f)));
        // the walls: upright ribs of grey stone, light and dark
        for (int j = 0; j < 2; j++) {
            float u0 = j * 0.5f, u1 = u0 + 0.5f;
            unsigned int rib = seed + 100 + (unsigned int) (i * 2 + j);
            float out0 = 1 - 0.035f * rnd(rib, 1), out1 = 1 - 0.035f * rnd(rib + 1, 1);
            vec3 last[2] = { v3_lerp(rim[0], rim[1], u0), v3_lerp(rim[0], rim[1], u1) };
            static const float SHARE[ROWS + 1] = { 1, 0.965f, 0.95f, 0.91f, 0.9f };
            color_t tone = color_vary((rib * 7) % 5 < 2 ? 0xb0b0ac : ((rib * 7) % 5 == 2 ? 0x44444a : 0x7c7c80), rib, 0.09f);
            for (int r = 1; r <= ROWS; r++) {
                float d = -QUARRY_DEPTH * r / ROWS;
                vec3 p[2] = { v3_lerp(quarry_rim(i, SHARE[r] * out0, d), quarry_rim(i + 1, SHARE[r] * out0, d), u0), v3_lerp(quarry_rim(i, SHARE[r] * out1, d), quarry_rim(i + 1, SHARE[r] * out1, d), u1) };
                vec3 far = v3(middle.x + (last[0].x - middle.x) * 2, d + 0.05f, middle.z + (last[0].z - middle.z) * 2);
                mesh_quad_out(m, last[0], last[1], p[1], p[0], far, r == 1 ? SANDY(color_vary(rnd(rib, 5) < 0.5f ? 0xb4ac58 : 0x7c8038, rib, 0.1f)) : ROCKY(color_vary(tone, rib * 3 + (unsigned int) r, 0.1f)));
                last[0] = p[0];
                last[1] = p[1];
            }
            mesh_tri_out(m, v3(middle.x, -QUARRY_DEPTH, middle.z), last[0], last[1], below, ROCKY(color_vary(0x6a6a6a, rib, 0.07f)));
        }
    }
    static const float LEDGE[][3] = { { 0.72f, 0.72f, 0.2f }, { 1.02f, 0.52f, 0.14f }, { 1.62f, 0.92f, 0.22f }, { 1.56f, 1.38f, 0.12f }, { 0.68f, 1.24f, 0.13f } };
    for (int i = 0; i < COUNT(LEDGE); i++) {
        rock(m, LEDGE[i][0], -QUARRY_DEPTH - 0.02f, LEDGE[i][1], 0.1f, LEDGE[i][2] + 0.08f, color_vary(0x8c8c8c, seed + 40 + (unsigned int) i, 0.1f), seed + 41 + (unsigned int) i);
    }
    // marble half cut out of the wall
    box(m, 1.5f, -QUARRY_DEPTH, 1.02f, 1.72f, -QUARRY_DEPTH + 0.2f, 1.26f, PATTERN_COLOR(PATTERN_MARBLE, 0xe8e2dc));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 14; i++) {
        float a = ANGLE(rnd(seed + 50, i), 1), r = 0.5f * rnd(seed + 51, i);
        rock(m, middle.x + r * cosf(a), -QUARRY_DEPTH - 0.01f, middle.z + r * sinf(a), 0.03f + 0.03f * rnd(seed + 52, i), 0.05f, color_vary(i & 1 ? 0xdcd6d0 : 0x909090, seed + 53 + (unsigned int) i, 0.08f), seed + 54 + (unsigned int) i);
    }
    mesh_set_detail(m, old);
    // the ladder from the floor to the north-west rim
    {
        vec3 foot = v3(1.08f, -QUARRY_DEPTH, 1.08f), top = v3(0.55f, 0.13f, 0.55f), side = v3(0.05f, 0, -0.05f);
        const color_t wood = TIMBER(0xc88458);
        for (int k = -1; k <= 1; k += 2) {
            decor_beam(m, v3_add(foot, v3_scale(side, (float) k)), v3_add(top, v3_scale(side, (float) k)), 0.018f, wood);
        }
        for (int i = 1; i < 13; i++) {
            vec3 p = v3_lerp(foot, top, i / 13.0f);
            decor_beam(m, v3_sub(p, side), v3_add(p, side), 0.011f, TIMBER(0xe0a478));
        }
    }
    // stakes round the edge
    static const float STAKE[][2] = { { 0.2f, 1.1f }, { 0.36f, 1.34f }, { 0.52f, 1.5f }, { 0.87f, 1.74f }, { 1.08f, 1.82f }, { 1.36f, 1.9f }, { 1.54f, 1.8f }, { 1.74f, 1.7f }, { 1.86f, 1.54f }, { 1.92f, 1.35f }, { 1.94f, 1.13f },
        { 1.94f, 0.9f }, { 1.92f, 0.7f }, { 0.28f, 0.9f } };
    for (int i = 0; i < COUNT(STAKE); i++) {
        float x = STAKE[i][0], z = STAKE[i][1], h = 0.13f + 0.05f * rnd(seed + 60, i);
        decor_beam(m, v3(x, 0, z), v3(x + 0.01f, h, z), 0.017f, TIMBER(color_vary(0xb07850, seed + 61 + (unsigned int) i, 0.1f)));
        box(m, x - 0.007f, h - 0.004f, z - 0.017f, x + 0.027f, h + 0.012f, z + 0.017f, 0xf4dcb8);
    }
    // cut slabs in the west, pale rocks in the north, grey ones in the corner
    static const float SLABS[][6] = { { 0.4f, 1.68f, 0.115f, 0.085f, 0, 0.2f }, { 0.39f, 1.68f, 0.11f, 0.085f, 0.095f, 0.1f }, { 0.41f, 1.67f, 0.105f, 0.08f, 0.185f, 0.3f }, { 0.66f, 1.8f, 0.1f, 0.075f, 0, -0.2f },
        { 0.65f, 1.79f, 0.1f, 0.075f, 0.09f, 0 } };
    for (int i = 0; i < COUNT(SLABS); i++) {
        const float *s = SLABS[i];
        int first = m->count;
        box(m, -s[2], 0, -s[3], s[2], 0.085f, s[3], PATTERN_COLOR(PATTERN_MARBLE, color_vary(i < 3 ? 0xf4eccc : 0xe8d4d8, seed + 70 + (unsigned int) i, 0.04f)));
        settle(m, first, s[5], s[0], s[4] + 0.02f, s[1]);
    }
    static const float ROCKS[][3] = { { 0.14f, 1.8f, 0 }, { 0.24f, 1.9f, 0 }, { 0.2f, 0.3f, 1 }, { 0.3f, 0.2f, 1 }, { 0.42f, 0.24f, 1 }, { 0.32f, 0.36f, 1 }, { 0.5f, 0.12f, 1 } };
    for (int i = 0; i < COUNT(ROCKS); i++) {
        rock(m, ROCKS[i][0], 0.01f, ROCKS[i][1], 0.08f + 0.02f * rnd(seed + 80, i), 0.13f, color_vary(ROCKS[i][2] > 0 ? 0xe4e2da : 0xa0a49c, seed + 81 + (unsigned int) i, 0.06f), seed + 82 + (unsigned int) i);
    }
    // two slabs of rose marble on timbers under the wheel
    for (int k = 0; k < 2; k++) {
        box(m, 1.68f, 0.02f, 0.12f + 0.24f * k, 1.98f, 0.045f, 0.16f + 0.24f * k, TIMBER(0x6a4a34));
        box(m, 1.7f + 0.012f * k, 0.045f + 0.1f * k, 0.05f, 1.96f, 0.137f + 0.1f * k, 0.48f - 0.02f * k, PATTERN_COLOR(PATTERN_MARBLE, k ? 0xf4dce0 : 0xb8a4a8));
    }
    // the jib over the pit and the frame that carries the wheel
    const color_t oak = TIMBER(0x74482c), dark = TIMBER(0x54341f);
    vec3 tip = v3(JIB_X, JIB_Y, JIB_Z), f0 = v3(0.86f, 0, 0.36f), f1 = v3(1.8f, 0, 0.62f);
    decor_beam(m, f0, v3(tip.x - 0.03f, tip.y + 0.03f, tip.z), 0.034f, oak);
    decor_beam(m, f1, v3(tip.x + 0.03f, tip.y + 0.03f, tip.z), 0.034f, oak);
    decor_beam(m, v3_lerp(f0, tip, 0.5f), v3_lerp(f1, tip, 0.42f), 0.027f, TIMBER(0x94623e));
    for (int k = -1; k <= 1; k += 2) {
        float x = WHEEL_X + 0.235f * k;
        for (int s = -1; s <= 1; s += 2) {
            decor_beam(m, v3(x, 0, WHEEL_Z + 0.17f * s), v3(x, WHEEL_Y + 0.03f, WHEEL_Z), 0.026f, dark);
        }
        decor_beam(m, v3(x, 0.22f, WHEEL_Z - 0.13f), v3(x, 0.22f, WHEEL_Z + 0.13f), 0.018f, oak);
        // iron stays from the axle to the tip
        decor_beam(m, v3(WHEEL_X + 0.1f * k, WHEEL_Y + 0.02f, WHEEL_Z), v3(tip.x + 0.02f * k, tip.y + 0.02f, tip.z), 0.011f, 0x9ca4a8);
    }
    shrub(m, 1.84f, 0.01f, 1.88f, 0.08f, 0, seed + 90);
    shrub(m, 1.68f, 0.01f, 1.93f, 0.05f, 0, seed + 91);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 16; i++) {
        // tufts of grass over the rim
        vec3 p = quarry_rim(i * 2 + 1, 1.06f + 0.08f * rnd(seed + 92, i), 0.01f);
        leaves(m, p.x, 0.03f, p.z, 0.04f, 0.03f, 5, seed + 93 + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

/** The men in the wheel hoist a block out of the quarry and let the empty sling down again */
void models_marble_quarry_moving(mesh *m, float t)
{
    float up = eased(ramp(t, 0.05f, 0.45f)) - eased(ramp(t, 0.55f, 0.95f)), y = -QUARRY_DEPTH + 0.01f + 0.85f * up;
    models_treadwheel(m, v3(WHEEL_X, WHEEL_Y, WHEEL_Z), 0.34f, 0.36f, up * 7.0f, TIMBER(0xb87c50));
    // the boards of its drum, a gap between each two
    for (int i = 0; i < 24; i++) {
        float a0 = ANGLE(i, 24) + up * 7.0f, a1 = a0 + ANGLE(0.84f, 24), r = 0.345f;
        vec3 p = v3(WHEEL_X - 0.17f, WHEEL_Y + r * sinf(a0), WHEEL_Z + r * cosf(a0)), q = v3(p.x, WHEEL_Y + r * sinf(a1), WHEEL_Z + r * cosf(a1)), axis = v3(WHEEL_X, WHEEL_Y, WHEEL_Z), out = v3(WHEEL_X, 2 * p.y - WHEEL_Y, 2 * p.z - WHEEL_Z);
        vec3 p1 = v3(WHEEL_X + 0.17f, p.y, p.z), q1 = v3(WHEEL_X + 0.17f, q.y, q.z);
        color_t c = TIMBER(color_vary(0xc88a5c, 40u + (unsigned int) i, 0.12f));
        mesh_quad_out(m, p, q, q1, p1, axis, c);
        mesh_quad_out(m, p, q, q1, p1, out, color_scale(c, 0.5f));
    }
    const float x = JIB_X, z = JIB_Z;
    int old = mesh_set_detail(m, 1);
    decor_beam(m, v3(x, JIB_Y, z), v3(x, y + 0.22f, z), 0.008f, 0xe4dcc4);
    for (int k = 0; k < 4; k++) {
        float dx = k & 1 ? 0.075f : -0.075f, dz = k & 2 ? 0.055f : -0.055f;
        decor_beam(m, v3(x, y + 0.22f, z), v3(x + dx, y + 0.13f, z + dz), 0.006f, 0xe4dcc4);
    }
    mesh_set_detail(m, old);
    box(m, x - 0.085f, y, z - 0.06f, x + 0.085f, y + 0.13f, z + 0.06f, PATTERN_COLOR(PATTERN_MARBLE, 0xf4ecd8));
}

// ---------------------------------------------------------------------------------------------
// Iron mine

#define ADIT_X 1.33f
#define ADIT_Z 1.33f

/** Height of the hill: a steep back, a low spur to the east, the gallery cut into its south-east side */
static float mine_hill(float x, float z, unsigned int seed)
{
    float dx = (x - 0.74f) / 0.78f, dz = (z - 0.86f) / 0.86f, h = 0.56f * eased(ramp(1 - sqrtf(dx * dx + dz * dz), 0, 0.72f));
    dx = (x - 1.6f) / 0.44f;
    dz = (z - 0.4f) / 0.42f;
    float spur = 0.33f * eased(ramp(1 - sqrtf(dx * dx + dz * dz), 0, 0.8f));
    dx = (x - 1.25f) / 0.5f;
    dz = (z - 0.62f) / 0.4f;
    float saddle = 0.25f * eased(ramp(1 - sqrtf(dx * dx + dz * dz), 0, 0.8f));
    h = h > spur ? h : spur;
    h = h > saddle ? h : saddle;
    // rubble that spills out to the south-east
    dx = (x - 1.45f) / 0.5f;
    dz = (z - 1.45f) / 0.5f;
    float spill = 0.05f * eased(ramp(1 - sqrtf(dx * dx + dz * dz), 0, 0.6f));
    float u = fabsf(x - z) * 0.7071f, v = (x + z - ADIT_X - ADIT_Z) * 0.7071f;
    if (u < 0.24f && v > -0.32f) {
        h *= ramp(u, 0.17f, 0.24f);
    }
    h = h > spill ? h : spill;
    if (h > 0.03f) {
        unsigned int cell = (unsigned int) (x * 40 + 0.5f) * 97u + (unsigned int) (z * 40 + 0.5f);
        h *= 0.91f + 0.16f * rnd(seed, (int) cell);
    }
    return h;
}

void models_iron_mine(mesh *m, unsigned int seed)
{
    enum { N = 30 };
    static vec3 p[N + 1][N + 1];
    for (int j = 0; j <= N; j++) {
        for (int i = 0; i <= N; i++) {
            float x = 2.0f * i / N, z = 2.0f * j / N;
            int edge = i == 0 || j == 0 || i == N || j == N;
            p[j][i] = v3(edge ? x : x + 0.02f * (rnd(seed + 1, j * 40 + i) - 0.5f), 0.006f + (edge ? 0 : mine_hill(x, z, seed)), edge ? z : z + 0.02f * (rnd(seed + 2, j * 40 + i) - 0.5f));
        }
    }
    for (int j = 0; j < N; j++) {
        for (int i = 0; i < N; i++) {
            vec3 a = p[j][i], b = p[j][i + 1], c = p[j + 1][i + 1], d = p[j + 1][i], in = v3((a.x + c.x) / 2, -5, (a.z + c.z) / 2);
            float high = (a.y + b.y + c.y + d.y) / 4;
            for (int k = 0; k < 2; k++) {
                unsigned int own = seed + 10 + (unsigned int) (j * N + i) * 2 + (unsigned int) k;
                float dx = in.x - 1.4f, dz = in.z - 1.4f;
                color_t col;
                if (high < 0.02f && dx * dx + dz * dz > 0.24f + 0.1f * rnd(own, 1)) {
                    col = TURFED(color_vary(0x6c7430, own, 0.06f));
                } else {
                    col = rnd(own, 2) < 0.16f ? 0x4c3a34 : (rnd(own, 2) > 0.86f ? 0xa08a7c : 0x7c665a);
                    col = ROCKY(color_vary(col, own, 0.08f));
                }
                // the shorter diagonal
                int flip = fabsf(a.y - c.y) > fabsf(b.y - d.y);
                if (k) mesh_tri_out(m, a, flip ? b : c, d, in, col);
                else mesh_tri_out(m, flip ? b : a, flip ? c : b, flip ? d : c, in, col);
            }
        }
    }
    // the mouth of the gallery: props and a gable of boards, dark inside
    int first = m->count;
    const color_t pale = TIMBER(0xe8c484), prop = TIMBER(0xb08858), inside = TIMBER(0x4a3828);
    const float w = 0.17f, h = 0.3f, top = 0.5f, back = -0.42f;
    mesh_quad(m, v3(-w, 0, back * 0.4f), v3(w, 0, back * 0.4f), v3(w, h, back * 0.4f), v3(-w, h, back * 0.4f), DARK);
    mesh_tri_out(m, v3(-w, h, back * 0.4f), v3(w, h, back * 0.4f), v3(0, top, back * 0.4f), v3(0, h, -1), DARK);
    for (int k = -1; k <= 1; k += 2) {
        mesh_quad_out(m, v3(k * w, 0, 0), v3(k * w, 0, back), v3(k * w, h, back), v3(k * w, h, 0), v3(k * 2.0f, 0.2f, 0), inside);
        mesh_quad_out(m, v3(k * (w + 0.03f), 0, 0), v3(k * (w + 0.03f), 0, back), v3(k * (w + 0.03f), h, back), v3(k * (w + 0.03f), h, 0), v3(0, 0.2f, 0), inside);
        decor_beam(m, v3(k * w, 0, 0.01f), v3(k * w, h + 0.02f, 0.01f), 0.021f, k > 0 ? TIMBER(0xf0dcb8) : prop);
        decor_beam(m, v3(k * w, 0, -0.2f), v3(k * w, h + 0.02f, -0.2f), 0.018f, prop);
        // roof boards, the one on the left new and pale
        vec3 lo = v3(k * (w + 0.07f), h - 0.07f, 0), hi = v3(0, top, 0);
        for (int i = 0; i < 3; i++) {
            float z0 = 0.06f - 0.16f * i, z1 = z0 - 0.15f;
            color_t c = k < 0 && i == 0 ? pale : TIMBER(color_vary(k < 0 ? 0xa87c48 : 0x5c4430, seed + 3 + (unsigned int) i, 0.08f));
            for (int s = 0; s < 2; s++) {
                float d = s ? 0.035f : 0;
                mesh_quad_out(m, v3(lo.x, lo.y + d, z0), v3(hi.x, hi.y + d, z0), v3(hi.x, hi.y + d, z1), v3(lo.x, lo.y + d, z1), v3(0, s ? -1 : 3, 0), s ? c : inside);
            }
            mesh_quad_out(m, v3(lo.x, lo.y, z0), v3(hi.x, hi.y, z0), v3(hi.x, hi.y + 0.035f, z0), v3(lo.x, lo.y + 0.035f, z0), v3(0, 0.3f, -1), color_scale(c, 1.1f));
            mesh_quad_out(m, v3(lo.x, lo.y, z0), v3(lo.x, lo.y, z1), v3(lo.x, lo.y + 0.035f, z1), v3(lo.x, lo.y + 0.035f, z0), v3(0, 0.3f, 0), color_scale(c, 0.8f));
        }
    }
    // worn steps of pale stone before it
    for (int i = 0; i < 3; i++) {
        float z = 0.05f + 0.1f * i, y = 0.075f - 0.022f * i, half = 0.13f + 0.015f * i;
        box(m, -half, 0, z - 0.05f, half, y, z + 0.045f, ROCKY(color_vary(i == 2 ? 0x9c968c : 0xccc8bc, seed + 6 + (unsigned int) i, 0.06f)));
    }
    settle(m, first, DIAGONAL, ADIT_X, 0.01f, ADIT_Z);
    // boulders and bushes
    static const float STONES[][4] = { { 1.24f, 1.63f, 0.1f, 1 }, { 0.36f, 1.56f, 0.095f, 1 }, { 1.64f, 1.2f, 0.1f, 0 }, { 1.34f, 0.72f, 0.07f, 1 }, { 1.78f, 1.44f, 0.05f, 0 }, { 0.52f, 1.72f, 0.05f, 0 } };
    for (int i = 0; i < COUNT(STONES); i++) {
        float y = mine_hill(STONES[i][0], STONES[i][1], seed) - 0.02f;
        rock(m, STONES[i][0], y > 0 ? y : 0, STONES[i][1], STONES[i][2], STONES[i][2] * 1.7f, color_vary(STONES[i][3] > 0 ? 0xdcdacc : 0x8c8880, seed + 20 + (unsigned int) i, 0.05f), seed + 21 + (unsigned int) i);
    }
    static const float BUSH[][3] = { { 0.86f, 1.52f, 0.09f }, { 1.0f, 1.62f, 0.08f }, { 0.74f, 1.62f, 0.07f }, { 1.08f, 1.5f, 0.07f }, { 1.56f, 0.86f, 0.09f }, { 1.7f, 0.78f, 0.09f }, { 1.82f, 0.62f, 0.08f }, { 1.42f, 0.62f, 0.08f },
        { 1.62f, 0.52f, 0.06f }, { 1.66f, 0.94f, 0.07f }, { 0.56f, 1.42f, 0.06f }, { 0.3f, 0.5f, 0.07f }, { 0.9f, 0.16f, 0.07f } };
    for (int i = 0; i < COUNT(BUSH); i++) {
        float y = mine_hill(BUSH[i][0], BUSH[i][1], seed) - 0.02f;
        shrub(m, BUSH[i][0], y > 0 ? y : 0, BUSH[i][1], BUSH[i][2], 0, seed + 30 + (unsigned int) i);
    }
}

/** Ore tumbles out of the gallery and over the steps */
void models_iron_mine_moving(mesh *m, float t)
{
    static const color_t ORE[4] = { 0x8a8e94, 0x5e6066, 0xc0c4c8, 0x74685e };
    int first = m->count;
    for (int i = 0; i < 24; i++) {
        float f = i / 24.0f + t;
        f -= floorf(f);
        // small where it comes out of the dark and where it is lost in the rubble
        float size = eased(ramp(f, 0, 0.12f)) * (1 - eased(ramp(f, 0.86f, 1))), z = -0.14f + 0.55f * f, floor = z < 0.0f ? 0.06f : 0.085f - 0.2f * z;
        float y = (floor > 0.012f ? floor : 0.012f) + 0.03f * fabsf(sinf((float) M_PI * (f * 5 + rnd(9u, i))));
        mesh_blob(m, 0.2f * (rnd(7u, i) - 0.5f), y + 0.01f, z, 0.004f + 0.022f * size * (0.6f + 0.6f * rnd(11u, i)), 0.004f + 0.018f * size, 0.004f + 0.02f * size, ORE[i & 3]);
    }
    settle(m, first, DIAGONAL, ADIT_X, 0.01f, ADIT_Z);
}

// ---------------------------------------------------------------------------------------------
// Timber yard

void models_timber_yard(mesh *m, unsigned int seed)
{
    enum { N = 14 };
    for (int j = 0; j < N; j++) {
        for (int i = 0; i < N; i++) {
            unsigned int own = seed + 200 + (unsigned int) (j * N + i);
            float x = (i + 0.5f) / N * 2, z = (j + 0.5f) / N * 2, e = fminf(fminf(x, 2 - x), fminf(z, 2 - z)) + 0.12f * (rnd(own, 1) - 0.5f);
            color_t c = e < 0.12f ? TURFED(color_vary(0x74803a, own, 0.05f)) : (e < 0.2f ? TURFED(color_vary(0x8c9458, own, 0.05f)) : SANDY(color_vary(color_mix(0xa8a884, 0x98986c, rnd(own, 2)), own, 0.04f)));
            mesh_flat(m, 2.0f * i / N, 2.0f * j / N, 2.0f * (i + 1) / N, 2.0f * (j + 1) / N, 0.007f, c);
        }
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 24; i++) {
        // shavings and sawdust, most of it round the saw
        float r = 0.5f * sqrtf(rnd(seed + 1, i)), a = ANGLE(rnd(seed + 2, i), 1);
        patch(m, 0.98f + r * cosf(a), 0.0085f + 0.0001f * i, 1.42f + r * sinf(a), 0.05f, 0.03f, 5, SANDY(color_vary(i & 1 ? 0xe4c894 : 0xc8b080, seed + 3 + (unsigned int) i, 0.06f)), seed + 4 + (unsigned int) i);
    }
    mesh_set_detail(m, old);
    // the round shelter: eight posts under a roof of shingles
    const float cx = 0.76f, cz = 0.52f, r = 0.47f, eave = 0.33f, apex = 0.66f;
    const color_t bark = 0x8c6450;
    for (int i = 0; i < 8; i++) {
        float a0 = ANGLE(i + 0.5f, 8), a1 = ANGLE(i + 1.5f, 8);
        for (int k = 0; k < 4; k++) {
            // four courses of shingles, each a little over the one below
            float s0 = 1 - k / 4.0f, s1 = 1 - (k + 1) / 4.0f, y0 = eave + (apex - eave) * k / 4 + 0.012f, y1 = eave + (apex - eave) * (k + 1) / 4;
            vec3 a = v3(cx + r * s0 * cosf(a0), y0, cz + r * s0 * sinf(a0)), b = v3(cx + r * s0 * cosf(a1), y0, cz + r * s0 * sinf(a1)), c = v3(cx + r * s1 * cosf(a1), y1, cz + r * s1 * sinf(a1)), d = v3(cx + r * s1 * cosf(a0), y1, cz + r * s1 * sinf(a0));
            color_t col = PATTERN_COLOR(PATTERN_THATCH, color_vary(bark, seed + 10 + (unsigned int) (i * 4 + k), 0.07f));
            if (k < 3) mesh_quad_out(m, a, b, c, d, v3(cx, -1, cz), col);
            else mesh_tri_out(m, a, b, c, v3(cx, -1, cz), col);
            mesh_quad_out(m, a, b, v3(b.x, b.y - (k ? 0.012f : 0.024f), b.z), v3(a.x, a.y - (k ? 0.012f : 0.024f), a.z), v3(cx, y0, cz), color_scale(col, 0.8f));
        }
        mesh_tri_out(m, v3(cx + r * cosf(a0), eave - 0.008f, cz + r * sinf(a0)), v3(cx + r * cosf(a1), eave - 0.008f, cz + r * sinf(a1)), v3(cx, apex - 0.03f, cz), v3(cx, 4, cz), 0x3a2a20);
        float px = cx + (r - 0.05f) * cosf(a0), pz = cz + (r - 0.05f) * sinf(a0);
        decor_beam(m, v3(px, 0, pz), v3(px, eave + 0.03f, pz), 0.024f, TIMBER(color_vary(0xb48c60, seed + 11 + (unsigned int) i, 0.08f)));
        mesh_blob(m, cx + (r - 0.01f) * cosf(a0), eave + 0.03f, cz + (r - 0.01f) * sinf(a0), 0.02f, 0.02f, 0.02f, 0xf0e0b8);
        decor_beam(m, v3(px, eave - 0.03f, pz), v3(cx + (r - 0.05f) * cosf(a1), eave - 0.03f, cz + (r - 0.05f) * sinf(a1)), 0.013f, TIMBER(0x5c4430));
    }
    mesh_blob(m, cx, apex + 0.01f, cz, 0.03f, 0.035f, 0.03f, TIMBER(0x6a4a38));
    for (int i = 0; i < 5; i++) {
        float z = cz - 0.16f + 0.1f * (i % 3) + (i > 2 ? 0.05f : 0);
        trunk(m, v3(cx - 0.24f, 0.05f + (i > 2 ? 0.08f : 0), z), v3(cx + 0.24f, 0.05f + (i > 2 ? 0.08f : 0), z), 0.045f, 0x7a4a34, seed + 12 + (unsigned int) i);
    }
    // the open shed in the east
    {
        const float x0 = 1.36f, x1 = 1.86f, z0 = 0.12f, z1 = 0.72f, he = 0.29f, xm = (x0 + x1) / 2;
        int first = m->count;
        bowed_roof(m, x1 - x0, z1 - z0, he, 0.2f, 0.045f, PATTERN_COLOR(PATTERN_THATCH, bark), TIMBER(0x6a4838), 9, seed + 20);
        settle(m, first, 0, xm, 0, (z0 + z1) / 2);
        box(m, x0, 0, z0, x0 + 0.03f, he, z1, TIMBER(0x5c4030));
        box(m, x0, 0, z0, x1 - 0.02f, he, z0 + 0.03f, TIMBER(0x644636));
        box(m, x0, 0, z1 - 0.03f, x1 - 0.02f, he, z1, TIMBER(0x6e4c3a));
        mesh_quad_out(m, v3(x1 - 0.06f, 0.01f, z0 + 0.03f), v3(x1 - 0.06f, 0.01f, z1 - 0.03f), v3(x1 - 0.06f, he, z1 - 0.03f), v3(x1 - 0.06f, he, z0 + 0.03f), v3(0, 0.2f, 0.4f), DARK);
        for (int i = 0; i < 4; i++) {
            float z = z0 + 0.03f + (z1 - z0 - 0.06f) * i / 3;
            decor_beam(m, v3(x1 - 0.02f, 0, z), v3(x1 - 0.02f, he, z), 0.02f, TIMBER(0x84543c));
        }
        decor_beam(m, v3(x1 - 0.02f, he - 0.03f, z0), v3(x1 - 0.02f, he - 0.03f, z1), 0.018f, TIMBER(0x84543c));
    }
    // sawn planks in a broad pile, a smaller one across its back
    static const float PILE[2][6] = { { 1.4f, 0.8f, 1.92f, 1.42f, 0, 6 }, { 1.44f, 0.82f, 1.64f, 1.02f, 0.21f, 7 } };
    for (int k = 0; k < 2; k++) {
        const float *q = PILE[k];
        int layers = (int) q[5];
        for (int j = 0; j < layers; j++) {
            float y0 = q[4] + 0.035f * j, y1 = y0 + 0.029f;
            int across = j & 1, n = k ? 3 : 7;
            box(m, q[0] + 0.012f, y0, q[1] + 0.012f, q[2] - 0.012f, y1 - 0.003f, q[3] - 0.012f, 0x6a4634);
            for (int i = 0; i < n; i++) {
                float s0 = i / (float) n, s1 = (i + 0.93f) / n, e = 0.01f * rnd(seed + 30 + (unsigned int) (k * 90 + j * 10), i);
                color_t c = TIMBER(color_vary(i % 3 ? 0xecbc98 : 0xf8dcc0, seed + 31 + (unsigned int) (k * 90 + j * 10 + i), 0.05f));
                if (across) box(m, q[0] + (q[2] - q[0]) * s0, y0, q[1] + e, q[0] + (q[2] - q[0]) * s1, y1, q[3] - e, c);
                else box(m, q[0] + e, y0, q[1] + (q[3] - q[1]) * s0, q[2] - e, y1, q[1] + (q[3] - q[1]) * s1, c);
            }
        }
        for (int i = 0; i < 2 - k; i++) {
            // cords round the pile
            float x = q[0] + (q[2] - q[0]) * (k ? 0.5f : 0.33f + 0.34f * i), top = q[4] + 0.035f * layers;
            box(m, x - 0.006f, q[4], q[3], x + 0.006f, top, q[3] + 0.005f, 0x4a3426);
            box(m, x - 0.006f, top - 0.004f, q[1], x + 0.006f, top, q[3] + 0.005f, 0x4a3426);
        }
    }
    // a small tent for the men
    {
        int first = m->count;
        const float w = 0.13f, d = 0.13f, h = 0.32f;
        vec3 at = v3(0, h, 0.02f), b0 = v3(-w, 0, -d), b1 = v3(w, 0, -d), f1 = v3(w, 0, d), f0 = v3(-w, 0, d), in = v3(0, 0.05f, 0);
        mesh_tri_out(m, b0, b1, at, in, CLOTH(0xf4f0e4));
        mesh_tri_out(m, b1, f1, at, in, CLOTH(0xe4dcc8));
        mesh_tri_out(m, f0, b0, at, in, CLOTH(0xfcf8f0));
        mesh_tri_out(m, f0, f1, at, in, CLOTH(0xece0c0));
        mesh_tri(m, v3(-0.045f, 0.004f, d + 0.004f), v3(0.045f, 0.004f, d + 0.004f), v3(0, 0.17f, 0.075f), DARK);
        for (int k = -1; k <= 1; k += 2) {
            decor_beam(m, v3(k * 0.05f, 0, d + 0.008f), v3(k * 0.005f, 0.19f, 0.082f), 0.007f, 0xd8c8a0);
        }
        decor_beam(m, v3(0, h - 0.04f, 0.02f), v3(0, h + 0.05f, 0.02f), 0.01f, TIMBER(0x8a6040));
        settle(m, first, 0.3f, 0.32f, 0.008f, 1.52f);
    }
    // logs: a pile in the west, one on trestles under the saw, some on the ground
    int first = m->count;
    for (int i = 0; i < 6; i++) {
        int row = i < 3 ? 0 : (i < 5 ? 1 : 2);
        float z = row == 0 ? -0.1f + 0.1f * i : (row == 1 ? -0.05f + 0.1f * (i - 3) : 0), y = 0.055f + 0.085f * row, e = 0.03f * rnd(seed + 40, i);
        trunk(m, v3(-0.22f - e, y, z), v3(0.24f - e, y, z), 0.049f, i & 1 ? 0xa0583c : 0x8a4c38, seed + 41 + (unsigned int) i);
    }
    settle(m, first, 0.22f, 0.3f, 0.005f, 1.04f);
    for (int s = 0; s < 2; s++) {
        float x = 0.82f + 0.34f * s;
        for (int k = -1; k <= 1; k += 2) {
            decor_beam(m, v3(x, 0, 1.42f + 0.09f * k), v3(x, 0.24f, 1.42f - 0.045f * k), 0.017f, TIMBER(0xb48c60));
        }
    }
    trunk(m, v3(0.66f, 0.235f, 1.42f), v3(1.32f, 0.235f, 1.42f), 0.053f, 0x8e4e36, seed + 50);
    trunk(m, v3(0.44f, 0.05f, 1.86f), v3(0.8f, 0.05f, 1.74f), 0.042f, 0x9a583c, seed + 51);
    trunk(m, v3(1.16f, 0.05f, 1.72f), v3(1.2f, 0.05f, 1.92f), 0.05f, 0x7a4634, seed + 52);
}

/** Two men draw a long saw to and fro across the log */
void models_timber_yard_moving(mesh *m, float t)
{
    const float x = 1.0f, z = 1.42f, y = 0.265f, s = 0.08f * sinf(2 * (float) M_PI * t), half = 0.26f;
    vec3 a = v3(x, y, z + s - half), b = v3(x, y, z + s + half);
    for (int side = -1; side <= 1; side += 2) {
        vec3 in = v3(x - side, y, z);
        mesh_quad_out(m, a, b, v3(x, y + 0.075f, b.z), v3(x, y + 0.075f, a.z), in, 0xd4d8dc);
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 18; i++) {
            float z0 = a.z + 2 * half * i / 18, z1 = a.z + 2 * half * (i + 1) / 18;
            mesh_tri_out(m, v3(x, y, z0), v3(x, y, z1), v3(x, y - 0.018f, (z0 + z1) / 2), in, 0x9aa0a6);
        }
        mesh_set_detail(m, old);
    }
    for (int k = -1; k <= 1; k += 2) {
        float hz = z + s + k * half;
        decor_beam(m, v3(x, y - 0.02f, hz), v3(x, y + 0.13f, hz), 0.012f, TIMBER(0xb87040));
        // the man at this end leans back as he pulls
        float pull = k * s / 0.08f;
        const float h = 0.4f, mz = z + k * 0.45f, reach = fabsf(mz - hz) / h;
        person p = person_living(PERSON_LOIN, HEAD_CURLS, k > 0 ? 0xe0d4b8 : 0xb8543a);
        p.hand_r = v3(reach, (y + 0.1f - 0.01f) / h, 0.02f);
        p.hand_l = v3(reach, (y + 0.03f - 0.01f) / h, -0.02f);
        p.bend = 0.34f - 0.22f * pull;
        p.foot_l = v3(0.13f, 0, -0.07f);
        p.foot_r = v3(-0.1f, 0, 0.08f);
        person_build(m, x, 0.01f, mz, h, k > 0 ? (float) M_PI : 0, &p);
    }
    // sawdust falls
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 10; i++) {
        float f = i / 10.0f + 2 * t;
        f -= floorf(f);
        float g = 0.012f * (1 - f) + 0.001f;
        mesh_blob(m, x + 0.05f * (rnd(3u, i) - 0.5f) * (1 + f), 0.2f - 0.19f * f * f, z + 0.12f * (rnd(4u, i) - 0.5f), g, g, g, 0xf0d8a4);
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Plants of the farms, on the tile that begins at (x0, z0)

/** Leaf of length s that starts at p and points along `along`, folded a little at its middle rib */
static void leaf(mesh *m, vec3 p, vec3 along, float s, float width, color_t c)
{
    along = v3_normalize(along);
    vec3 side = v3_normalize(v3_cross(along, v3(0.05f, 1, 0.02f))), up = v3_cross(side, along);
    vec3 tip = v3_add(p, v3_scale(along, s)), mid = v3_add(v3_add(p, v3_scale(along, s * 0.45f)), v3_scale(up, -0.12f * s));
    for (int k = -1; k <= 1; k += 2) {
        vec3 e = v3_add(v3_add(p, v3_scale(along, s * 0.42f)), v3_scale(side, k * width * s)), under = v3_sub(mid, up);
        mesh_quad_out(m, p, e, tip, mid, under, k > 0 ? c : color_scale(c, 0.88f));
        mesh_quad_out(m, p, e, tip, mid, v3_add(mid, up), color_scale(c, 0.6f));
    }
}

/** Marrow or squash, bent, from p along (cos a, sin a) */
static void squash(mesh *m, vec3 p, float a, float len, float r, float bend, color_t c)
{
    enum { N = 6 };
    static const float SWELL[N + 1] = { 0.35f, 0.72f, 0.8f, 0.86f, 1, 0.96f, 0.45f };
    vec3 q[N + 1];
    float w[N + 1];
    for (int i = 0; i <= N; i++) {
        float t = i / (float) N, b = bend * (t - 0.5f) * (t - 0.5f) * len * 4;
        q[i] = v3(p.x + cosf(a) * len * t - sinf(a) * b, p.y + r + 0.2f * r * t, p.z + sinf(a) * len * t + cosf(a) * b);
        w[i] = r * SWELL[i];
    }
    person_tube(m, q, w, N + 1, 8, c);
    person_ball(m, q[N], r * 0.5f, r * 0.5f, r * 0.5f, 6, 4, color_scale(c, 1.08f), c);
    person_ball(m, q[0], r * 0.36f, r * 0.36f, r * 0.36f, 5, 3, 0x8a9c30, 0x8a9c30);
}

void models_vegetables(mesh *m, float x0, float z0, int stage, unsigned int seed)
{
    static const float HIGH[5] = { 0, 0.15f, 0.27f, 0.4f, 0.46f };
    mesh_flat(m, x0, z0, x0 + 1, z0 + 1, 0.01f, TURFED(color_vary(0x2c4418, seed, 0.04f)));
    const color_t green = stage < 3 ? 0x4ca028 : 0x2c641c, stem = stage < 3 ? 0x5cb430 : 0x9cac24;
    const int plants = 7;
    for (int i = 0; i < plants; i++) {
        // stems that arch over and end in a big leaf
        float x = x0 + 0.16f + 0.34f * (i % 3) + 0.1f * (rnd(seed + 1, i) - 0.5f), z = z0 + 0.18f + 0.32f * (i / 3) + 0.1f * (rnd(seed + 2, i) - 0.5f), a = ANGLE(rnd(seed + 3, i), 1), h = HIGH[stage] * (0.8f + 0.4f * rnd(seed + 4, i));
        x = i == 6 ? x0 + 0.5f : x;
        vec3 q[5];
        float w[5];
        for (int k = 0; k < 5; k++) {
            float t = k / 4.0f, out = h * 0.62f * t * t;
            q[k] = v3(x + cosf(a) * out, 0.01f + h * (1.55f * t - 0.62f * t * t * t), z + sinf(a) * out);
            w[k] = 0.011f - 0.003f * t;
        }
        int old = mesh_set_detail(m, stage < 2);
        person_tube(m, q, w, 5, 4, stem);
        mesh_set_detail(m, old);
        int n = stage < 2 ? 2 : (stage < 3 ? 4 : 6);
        for (int k = 0; k < n; k++) {
            unsigned int own = seed + 10 + (unsigned int) (i * 8 + k);
            float b = a + ANGLE(k, n) + 0.8f * (rnd(own, 1) - 0.5f), s = (stage < 2 ? 0.1f : 0.17f + 0.03f * stage) * (0.8f + 0.4f * rnd(own, 2));
            vec3 from = k == 0 ? q[4] : v3(x + 0.03f * cosf(b), h * (0.15f + 0.6f * rnd(own, 3)), z + 0.03f * sinf(b));
            // leaves stay over their own tile
            vec3 along = v3(cosf(b), k == 0 ? -0.25f : 0.25f - 0.3f * rnd(own, 4), sinf(b));
            float ex = from.x + along.x * s, ez = from.z + along.z * s;
            along.x = ex < x0 + 0.02f || ex > x0 + 0.98f ? -along.x : along.x;
            along.z = ez < z0 + 0.02f || ez > z0 + 0.98f ? -along.z : along.z;
            leaf(m, from, along, s, 0.46f, color_vary(color_scale(green, 0.65f + 0.6f * rnd(own, 5)), own, 0.08f));
        }
    }
    if (stage >= 3) {
        static const float FRUIT[12][3] = { { 0.5f, 0.7f, -0.6f }, { 0.86f, 0.68f, 1.4f }, { 0.2f, 0.7f, 0.9f }, { 0.5f, 0.32f, -0.8f }, { 0.12f, 0.3f, 1.5f }, { 0.3f, 0.86f, -0.5f }, { 0.68f, 0.9f, -0.75f }, { 0.14f, 0.5f, 1.2f }, { 0.56f, 0.52f, 0.3f }, { 0.88f, 0.42f, 1.7f }, { 0.34f, 0.2f, 0.2f }, { 0.74f, 0.16f, 0.6f } };
        for (int i = 0; i < 12; i++) {
            unsigned int own = seed + 80 + (unsigned int) i;
            float len = (stage == 3 ? 0.16f : 0.27f) * (0.75f + 0.5f * rnd(own, 1)), r = (stage == 3 ? 0.038f : 0.072f) * (0.85f + 0.3f * rnd(own, 2)), a = FRUIT[i][2] + 0.6f * (rnd(own, 3) - 0.5f);
            float x = x0 + FRUIT[i][0] - 0.5f * len * cosf(a), z = z0 + FRUIT[i][1] - 0.5f * len * sinf(a), y = i < 5 ? (stage == 4 ? 0.12f + 0.12f * rnd(own, 4) : 0.08f) : 0.012f;
            squash(m, v3(x, y, z), a, len, r, i & 1 ? 0.12f : -0.1f, PLASTERED(color_vary(stage == 3 ? 0xb4bc34 : 0xf4d828, own, 0.05f)));
        }
    }
}

/** Bunch of grapes that hangs from p */
static void bunch(mesh *m, vec3 p, float h, color_t c, unsigned int seed)
{
    for (int i = 0; i < 9; i++) {
        int row = i < 4 ? 0 : (i < 7 ? 1 : (i < 8 ? 2 : 3));
        float a = 2.4f * i, out = (row == 0 ? 0.042f : (row == 1 ? 0.03f : 0.006f)), r = 0.03f;
        mesh_blob(m, p.x + out * cosf(a), p.y - 0.02f - h * row / 4, p.z + out * sinf(a), r, r * 1.15f, r, color_vary(color_scale(c, i & 1 ? 1.12f : 0.88f), seed + (unsigned int) i, 0.1f));
    }
}

void models_vines(mesh *m, float x0, float z0, int stage, unsigned int seed)
{
    mesh_flat(m, x0, z0, x0 + 1, z0 + 1, 0.008f, SANDY(color_vary(0xb8a45c, seed, 0.03f)));
    // a pergola of heavy timber
    const float top = 0.84f, pw = 0.055f, px[2] = { x0 + 0.2f, x0 + 0.82f }, pz[2] = { z0 + 0.2f, z0 + 0.84f };
    const color_t wood = TIMBER(color_vary(0x5c4e40, seed + 1, 0.04f)), light = TIMBER(color_vary(0x6c5c4c, seed + 1, 0.04f));
    for (int i = 0; i < 4; i++) {
        float x = px[i & 1], z = pz[i >> 1];
        box(m, x - pw, 0, z - pw, x + pw, top, z + pw, wood);
        box(m, x - pw - 0.015f, top - 0.08f, z - pw - 0.015f, x + pw + 0.015f, top, z + pw + 0.015f, light);
    }
    for (int i = 0; i < 2; i++) {
        box(m, px[i] - 0.05f, top, z0 + 0.06f, px[i] + 0.05f, top + 0.075f, z0 + 0.98f, wood);
    }
    for (int i = 0; i < 3; i++) {
        float z = z0 + 0.15f + 0.36f * i;
        box(m, x0 + 0.05f, top + 0.075f, z - 0.035f, x0 + 0.97f, top + 0.12f, z + 0.035f, light);
    }
    if (stage == 0) {
        return;
    }
    // the stems wind up the posts and over the beams
    const color_t green = stage < 3 ? 0x3c9430 : 0x268022;
    for (int i = 0; i < (stage == 1 ? 2 : 4); i++) {
        enum { K = 12 };
        vec3 q[K];
        float w[K];
        float x = px[i & 1], z = pz[i >> 1], climb = stage == 1 ? 0.6f : top + 0.05f, start = ANGLE(rnd(seed + 2, i), 1);
        for (int k = 0; k < K; k++) {
            float a = start + 0.95f * k;
            q[k] = v3(x + 0.085f * cosf(a), 0.01f + climb * k / (K - 1), z + 0.085f * sinf(a));
            w[k] = 0.014f - 0.0005f * k;
        }
        person_tube(m, q, w, K, 4, stage < 3 ? 0x3c8a30 : 0x4c7030);
        for (int k = 1; k < K && stage < 3; k += stage == 1 ? 3 : 2) {
            leaf(m, q[k], v3(q[k].x - x, 0.02f, q[k].z - z), 0.09f, 0.4f, color_vary(green, seed + 3 + (unsigned int) (i * 12 + k), 0.1f));
        }
    }
    if (stage < 2) {
        return;
    }
    // leaves over the beams, down the posts and from the edges
    int n = stage == 2 ? 40 : (stage == 3 ? 150 : 170);
    for (int i = 0; i < n; i++) {
        unsigned int own = seed + 60 + (unsigned int) i;
        float a = ANGLE(rnd(own, 1), 1), s = 0.17f * (0.75f + 0.5f * rnd(own, 2));
        vec3 p, along;
        if (i % 5 < 3) {
            p = v3(x0 + 0.12f + 0.76f * rnd(own, 3), top + 0.11f + 0.05f * rnd(own, 4), z0 + 0.12f + 0.76f * rnd(own, 5));
            along = v3(cosf(a), 0.55f * (rnd(own, 6) - 0.25f), sinf(a));
        } else if (i % 5 == 3) {
            // hanging from the edge
            float u = 0.08f + 0.84f * rnd(own, 3);
            int side = i / 5 % 4;
            p = side == 0 ? v3(x0 + u, 0, z0 + 0.95f) : (side == 1 ? v3(x0 + 0.95f, 0, z0 + u) : (side == 2 ? v3(x0 + u, 0, z0 + 0.06f) : v3(x0 + 0.06f, 0, z0 + u)));
            p.y = top + 0.08f - 0.14f * rnd(own, 4);
            along = v3(0.4f * cosf(a), -0.8f, 0.4f * sinf(a));
        } else {
            int post = i / 5 % 4;
            float b = ANGLE(rnd(own, 3), 1);
            if (stage == 2 || (post == 3 && i % 3)) {
                continue;
            }
            p = v3(px[post & 1] + 0.075f * cosf(b), 0.12f + (top - 0.16f) * rnd(own, 4), pz[post >> 1] + 0.075f * sinf(b));
            along = v3(cosf(b), 0.3f - 0.9f * rnd(own, 6), sinf(b));
            s *= 0.85f;
        }
        leaf(m, p, along, s, 0.46f, color_vary(color_scale(green, 0.55f + 0.7f * rnd(own, 7)), own, 0.09f));
    }
    if (stage >= 3) {
        static const float HANG[][3] = { { 0.1f, 0.95f, 0.8f }, { 0.36f, 0.96f, 0.84f }, { 0.56f, 0.95f, 0.72f }, { 0.94f, 0.94f, 0.8f }, { 0.96f, 0.6f, 0.78f }, { 0.95f, 0.4f, 0.7f }, { 0.96f, 0.16f, 0.8f }, { 0.08f, 0.7f, 0.76f },
            { 0.07f, 0.3f, 0.82f }, { 0.16f, 0.94f, 0.46f }, { 0.4f, 0.5f, 0.76f }, { 0.62f, 0.48f, 0.8f }, { 0.34f, 0.07f, 0.78f }, { 0.7f, 0.08f, 0.82f } };
        for (int i = 0; i < COUNT(HANG); i++) {
            bunch(m, v3(x0 + HANG[i][0], HANG[i][2], z0 + HANG[i][1]), stage == 3 ? 0.14f : 0.2f, stage == 3 ? 0x84d830 : 0x6c34cc, seed + 300 + (unsigned int) (i * 10));
        }
    }
}
