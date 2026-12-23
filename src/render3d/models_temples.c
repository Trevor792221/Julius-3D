// The large temples, built from the original art: a temple high on its podium, grand stairs with the god's sign or
// statue before them, and round it Ceres' fruit trees, Neptune's pools with leaping dolphins, Mercury's terraces of
// cypresses, Mars' gardens with standards, Venus' round flower beds.
//
// Each is built round the middle of its plot with its front towards +z, then turned to face as it does in the picture.

#include "models_dwellings.h"
#include "models_sacred.h"

#define PI_F 3.14159265f

#define FLOOR 0.87f
#define GRASSY(c) PATTERN_COLOR(PATTERN_GRASS, c)
#define MARBLED(c) PATTERN_COLOR(PATTERN_MARBLE, c)
#define SHADED(c) color_scale(c, 0.88f)

/** How each temple stands on its plot: the way it faces (degrees from +z to +x), its middle, and its two lamps: how far
 * they are from the middle line, how far to the front, how high */
static const struct {
    float angle, x, z, lamp_x, lamp_z, lamp_y;
} PLACE[5] = {
    { 60, 1.55f, 1.42f, 0.455f, -0.05f, 0.95f }, { 13, 1.4f, 1.53f, 0.48f, 0.01f, 0.98f }, { 0, 1.5f, 1.5f, 0.48f, 0.27f, 1.02f },
    { 90, 1.5f, 1.47f, 0.51f, 0.15f, 0.88f }, { 80, 1.5f, 1.42f, 0.41f, 0.12f, 0.98f },
};

/** The colours of a temple */
typedef struct {
    color_t stone; /**< podium, stairs, columns */
    color_t cella; /**< the walls behind the columns */
    color_t roof;
    color_t finial;
    int apse;      /**< round at the back */
} look;

static void place(mesh *m, int first, int god)
{
    settle(m, first, PLACE[god].angle * PI_F / 180, PLACE[god].x, 0, PLACE[god].z);
}

void models_large_temple_lamps(int god, vec3 lamps[3])
{
    float c = cosf(PLACE[god].angle * PI_F / 180), s = sinf(PLACE[god].angle * PI_F / 180);
    for (int i = 0; i < 3; i++) {
        // beside the stairs, and the fire in the porch
        float u = i == 2 ? 0 : (i ? PLACE[god].lamp_x : -PLACE[god].lamp_x), w = i == 2 ? -0.45f : PLACE[god].lamp_z;
        lamps[i] = v3(PLACE[god].x + u * c + w * s, i == 2 ? FLOOR + 0.3f : PLACE[god].lamp_y, PLACE[god].z - u * s + w * c);
    }
}

static float dice(unsigned int seed, int n)
{
    unsigned int h = (seed + (unsigned int) n * 7919u) * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (h & 0xffff) / 65536.0f;
}

// ---------------------------------------------------------------------------------------------
// The temple

/** Ornament on a corner or the ridge of the roof: a small foot, a ball and a spike */
static void finial(mesh *m, float x, float y, float z, float s, color_t c)
{
    int old = mesh_set_detail(m, 1);
    mesh_box_c(m, x, z, 0.3f * s, 0.3f * s, y - 0.1f * s, y + 0.35f * s, 0x5e4a38, 0x5e4a38);
    mesh_blob(m, x, y + 0.7f * s, z, 0.4f * s, 0.42f * s, 0.4f * s, c);
    mesh_cone(m, x, z, 0.16f * s, y + 1.0f * s, y + 1.9f * s, 5, 0x6e563e);
    mesh_set_detail(m, old);
}

/** Temple with its front columns at z = zf: four columns before it and along each side, 0.92 wide */
static void temple(mesh *m, float zf, const look *l)
{
    const float hw = 0.5f, y0 = FLOOR, y1 = 1.6f, eave = 1.67f, ridge = 1.93f;
    const float zb = l->apse ? zf - 0.66f : zf - 1.08f, porch = zf - 0.27f;
    const color_t stone = l->stone, shade = SHADED(stone);
    vec3 in = v3(0, y1, (zf + zb) / 2);
    // the cella: side walls run forward to a deep porch with a tall dark doorway
    const float cw = 0.33f, cb = l->apse ? zb : zb + 0.17f;
    mesh_box(m, -cw, y0, cb, cw, y1, porch - 0.14f, l->cella, stone);
    for (int s = -1; s <= 1; s += 2) {
        mesh_box(m, s < 0 ? -cw : cw - 0.13f, y0, porch - 0.15f, s < 0 ? -cw + 0.13f : cw, y1, porch, stone, stone);
    }
    on_wall(m, 0, cw, porch - 0.14f, 0, 0.2f, y0, y1 - 0.1f, 0.004f, WINDOW);
    float bowl[] = { 0.03f, 0.022f, 0.05f, 0.055f, 0 }, up[] = { 0, 0.1f, 0.14f, 0.17f, 0.17f };
    int old = mesh_set_detail(m, 1);
    shape_lathe(m, 0, y0, porch - 0.06f, bowl, up, 5, 8, 0x8a5626, 0);
    mesh_cone(m, 0, porch - 0.06f, 0.036f, y0 + 0.16f, y0 + 0.28f, 6, FIRE);
    mesh_set_detail(m, old);
    mesh_box(m, -cw + 0.1f, y1 - 0.1f, porch - 0.14f, cw - 0.1f, y1 - 0.06f, porch - 0.1f, shade, stone);
    // columns
    const float cx = hw - 0.05f;
    for (int i = 0; i < 4; i++) {
        column(m, -cx + 2 * cx * i / 3, zf - 0.03f, y0, y1, 0.037f, COL_IONIC, stone);
    }
    int side = l->apse ? 2 : 3;
    float reach = l->apse ? 0.62f : 1.0f;
    for (int i = 1; i <= side; i++) {
        column(m, -cx, zf - 0.03f - reach * i / side, y0, y1, 0.037f, COL_IONIC, stone);
        column(m, cx, zf - 0.03f - reach * i / side, y0, y1, 0.037f, COL_IONIC, stone);
    }
    if (!l->apse) {
        for (int i = 1; i < 3; i++) {
            column(m, -cx + 2 * cx * i / 3, zf - 0.03f - reach, y0, y1, 0.037f, COL_IONIC, stone);
        }
    }
    // entablature
    mesh_box(m, -hw, y1, zb, hw, eave - 0.03f, zf + 0.01f, shade, shade);
    mesh_box(m, -hw - 0.035f, eave - 0.03f, zb - (l->apse ? 0 : 0.035f), hw + 0.035f, eave, zf + 0.045f, stone, stone);
    // two slopes, the pediments in the colour of the roof, pale edges all round
    const float ex = hw + 0.05f, rf = zf + 0.055f, rb = l->apse ? zb : zb - 0.045f;
    const color_t edge = color_scale(stone, 1.05f), gable = color_scale(l->roof & 0xffffff, 0.62f);
    for (int s = -1; s <= 1; s += 2) {
        mesh_quad_out(m, v3(s * ex, eave, rf), v3(s * ex, eave, rb), v3(0, ridge, rb), v3(0, ridge, rf), in, l->roof);
        decor_beam(m, v3(s * ex, eave + 0.012f, rf), v3(0, ridge + 0.014f, rf), 0.02f, edge);
        decor_beam(m, v3(s * ex, eave + 0.01f, rb), v3(s * ex, eave + 0.01f, rf), 0.018f, edge);
        if (!l->apse) {
            decor_beam(m, v3(s * ex, eave + 0.012f, rb), v3(0, ridge + 0.014f, rb), 0.02f, edge);
        }
    }
    mesh_tri_out(m, v3(-ex, eave, zf + 0.01f), v3(ex, eave, zf + 0.01f), v3(0, ridge, zf + 0.01f), in, gable);
    if (!l->apse) {
        mesh_tri_out(m, v3(-ex, eave, zb), v3(ex, eave, zb), v3(0, ridge, zb), in, gable);
        decor_beam(m, v3(0, ridge + 0.014f, rb), v3(0, ridge + 0.014f, rf), 0.016f, edge);
    }
    if (l->apse) {
        // half a drum with columns round it, a broad pale rim and half a dome of tiles
        const int n = 12;
        for (int i = 0; i < n; i++) {
            float a0 = PI_F + PI_F * i / n, a1 = PI_F + PI_F * (i + 1) / n;
            float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
#define AT(r, y, c, s) v3((r) * (c), y, zb + (r) * (s))
            mesh_quad_out(m, AT(cw, y0, c0, s0), AT(cw, y0, c1, s1), AT(cw, y1, c1, s1), AT(cw, y1, c0, s0), v3(0, y1, zb), l->cella);
            mesh_quad_out(m, AT(hw, y1, c0, s0), AT(hw, y1, c1, s1), AT(hw, eave - 0.03f, c1, s1), AT(hw, eave - 0.03f, c0, s0),
                v3(0, y1, zb), shade);
            mesh_quad_out(m, AT(cw, y1, c0, s0), AT(cw, y1, c1, s1), AT(hw, y1, c1, s1), AT(hw, y1, c0, s0), v3(0, 9, zb), shade);
            const float o = hw + 0.08f, k = hw - 0.06f, up = eave + 0.03f;
            mesh_quad_out(m, AT(o, eave - 0.03f, c0, s0), AT(o, eave - 0.03f, c1, s1), AT(o, up, c1, s1), AT(o, up, c0, s0),
                v3(0, y1, zb), stone);
            mesh_quad_out(m, AT(o, up, c0, s0), AT(o, up, c1, s1), AT(k, up, c1, s1), AT(k, up, c0, s0), v3(0, 0, zb), edge);
            // next to the gable roof the dome takes on its slopes, so the two meet without a gap
            enum { ROWS = 6 };
            static const float BOWL[ROWS] = { 1, 0.87f, 0.68f, 0.46f, 0.23f, 0 }, CROWN[ROWS] = { 0, 0.36f, 0.64f, 0.84f, 0.96f, 1 };
            const float t0 = fminf(1, -s0 * 1.5f), t1 = fminf(1, -s1 * 1.5f), w0 = t0 * t0 * (3 - 2 * t0), w1 = t1 * t1 * (3 - 2 * t1);
            float h0[ROWS], h1[ROWS];
            for (int j = 0; j < ROWS; j++) {
                const float slope = eave + (ridge - eave) * (1 - k * BOWL[j] / ex), dome = up + (ridge - up) * CROWN[j];
                h0[j] = slope + (dome - slope) * w0;
                h1[j] = slope + (dome - slope) * w1;
            }
            mesh_quad_out(m, AT(k, up, c0, s0), AT(k, up, c1, s1), AT(k, h1[0], c1, s1), AT(k, h0[0], c0, s0), v3(0, up, zb), l->roof);
            for (int j = 0; j + 1 < ROWS; j++) {
                const float q = k * BOWL[j], r = k * BOWL[j + 1];
                mesh_quad_out(m, AT(q, h0[j], c0, s0), AT(q, h1[j], c1, s1), AT(r, h1[j + 1], c1, s1), AT(r, h0[j + 1], c0, s0), v3(0, 0, zb), l->roof);
            }
#undef AT
        }
        for (int s = -1; s <= 1; s += 2) {
            // the end of the gable roof beside the dome; the rim ends where it begins
            const float k = hw - 0.06f;
            mesh_tri_out(m, v3(s * ex, eave, zb), v3(s * k, eave, zb), v3(s * k, eave + (ridge - eave) * (1 - k / ex), zb), v3(0, eave, zb + 1), edge);
            float x0 = s < 0 ? -hw - 0.08f : hw + 0.03f, x1 = s < 0 ? -hw - 0.03f : hw + 0.08f;
            mesh_box(m, x0, eave - 0.03f, zb - 0.002f, x1, eave + 0.03f, zb + 0.12f, stone, edge);
        }
        for (int i = 1; i < 5; i++) {
            float a = PI_F + PI_F * i / 5;
            column(m, cx * cosf(a), zb + cx * sinf(a), y0, y1, 0.037f, COL_IONIC, stone);
        }
    }
    // finials on the corners and along the ridge
    for (int k = 0; k < (l->apse ? 2 : 4); k++) {
        finial(m, k & 1 ? ex : -ex, eave + 0.03f, k & 2 ? rb : rf, 0.05f, l->finial);
    }
    finial(m, 0, ridge + 0.03f, rf, 0.05f, l->finial);
    if (!l->apse) {
        for (int i = 1; i < 4; i++) {
            finial(m, 0, ridge + 0.03f, rf + (rb - rf) * i / 3, i == 3 ? 0.05f : 0.038f, l->finial);
        }
    }
}

/** Podium under the temple: a moulded foot, the wall and a cornice */
static void base(mesh *m, float zf, float foot, const look *l)
{
    const float w = 0.58f, zb = l->apse ? zf - 0.66f : zf - 1.16f, z1 = zf + 0.06f;
    const color_t stone = l->stone, shade = SHADED(stone);
    mesh_box(m, -w - 0.03f, foot, zb - 0.03f, w + 0.03f, foot + 0.07f, z1 + 0.02f, shade, stone);
    mesh_box(m, -w, foot + 0.07f, zb, w, FLOOR - 0.05f, z1, stone, stone);
    mesh_box(m, -w - 0.025f, FLOOR - 0.05f, zb - 0.025f, w + 0.025f, FLOOR, z1 + 0.02f, stone, color_scale(stone, 1.04f));
    if (l->apse) {
        float rr[] = { w + 0.03f, w + 0.03f, w, w, w + 0.025f, w + 0.025f };
        float hh[] = { 0, 0.07f, 0.07f, FLOOR - foot - 0.05f, FLOOR - foot - 0.05f, FLOOR - foot };
        shape_lathe(m, 0, foot, zb, rr, hh, 6, 24, stone, 2);
    }
}

// ---------------------------------------------------------------------------------------------
// Stairs and blocks

static void flight(mesh *m, float x0, float x1, float z0, float y0, float z1, float y1, int count, color_t stone)
{
    // from (z0, y0) at the top down to (z1, y1)
    shape_stairs(m, x0, z0, x1, z1, y1, y0, FACE_SOUTH, count, stone);
}

/** Wall from (z0, top y0) sloping down to (z1, top y1), with a coping; all of it stands on the ground */
static void ramp(mesh *m, float x0, float x1, float z0, float y0, float z1, float y1, float foot, color_t stone)
{
    const color_t shade = SHADED(stone);
    vec3 in = v3((x0 + x1) / 2, foot, (z0 + z1) / 2);
    for (int s = 0; s < 2; s++) {
        float x = s ? x1 : x0;
        mesh_quad_out(m, v3(x, foot, z0), v3(x, foot, z1), v3(x, y1, z1), v3(x, y0, z0), in, shade);
    }
    mesh_quad_out(m, v3(x0, foot, z1), v3(x1, foot, z1), v3(x1, y1, z1), v3(x0, y1, z1), in, stone);
    mesh_quad_out(m, v3(x0, foot, z0), v3(x1, foot, z0), v3(x1, y0, z0), v3(x0, y0, z0), in, stone);
    mesh_quad_out(m, v3(x0 - 0.012f, y0 + 0.01f, z0), v3(x1 + 0.012f, y0 + 0.01f, z0), v3(x1 + 0.012f, y1 + 0.01f, z1),
        v3(x0 - 0.012f, y1 + 0.01f, z1), in, stone);
}

/** Post with a cap */
static void post(mesh *m, float x, float z, float half, float y0, float y1, color_t stone)
{
    mesh_box_c(m, x, z, half, half, y0, y1 - 0.03f, SHADED(stone), stone);
    mesh_box_c(m, x, z, half + 0.015f, half + 0.015f, y1 - 0.03f, y1, stone, color_scale(stone, 1.05f));
}

/** Low block beside the stairs with a burning bowl on it */
static void lamp_block(mesh *m, float x0, float x1, float z0, float z1, float foot, float top, color_t stone)
{
    mesh_box(m, x0, foot, z0, x1, top - 0.04f, z1, SHADED(stone), stone);
    mesh_box(m, x0 - 0.015f, top - 0.04f, z0, x1 + 0.015f, top, z1 + 0.015f, stone, color_scale(stone, 1.04f));
    int old = mesh_set_detail(m, 1);
    float x = (x0 + x1) / 2, z = z1 - 0.09f;
    mesh_box_c(m, x, z, 0.06f, 0.06f, top, top + 0.05f, 0x7a4a24, 0x8a5a30);
    float rr[] = { 0.02f, 0.05f, 0.055f, 0 }, hh[] = { 0, 0.03f, 0.05f, 0.05f };
    shape_lathe(m, x, top + 0.05f, z, rr, hh, 4, 8, 0x8a5626, 0);
    mesh_cone(m, x, z, 0.035f, top + 0.09f, top + 0.18f, 6, FIRE);
    mesh_set_detail(m, old);
}

/** The tall block before the stairs: a plain lower half, on it a block with the god's sign */
static void tall_block(mesh *m, float cx, float zf, float w, float d, float h, color_t stone, int god)
{
    const float half = h * 0.48f;
    mesh_box(m, cx - w / 2 - 0.05f, 0, zf - d - 0.03f, cx + w / 2 + 0.05f, 0.06f, zf + 0.05f, SHADED(stone), stone);
    mesh_box(m, cx - w / 2 - 0.02f, 0.06f, zf - d, cx + w / 2 + 0.02f, half - 0.04f, zf + 0.02f, stone, stone);
    mesh_box(m, cx - w / 2 - 0.045f, half - 0.04f, zf - d - 0.02f, cx + w / 2 + 0.045f, half, zf + 0.045f, stone, stone);
    sign_block(m, cx, zf, half - 0.05f, 0, w, d, h - half + 0.05f, stone, god);
}

// ---------------------------------------------------------------------------------------------
// The ground and the beds

/** Gravel plot with a yard of pink cobbles in a pale kerb: a circle of radius r, cut off `half` from the middle */
static void yard(mesh *m, float r, float half)
{
    const color_t gravel = COBBLES(0xa89c80), brick = COBBLES(0xdc8e6a);
    mesh_box(m, 0.02f, 0, 0.02f, 2.98f, 0.02f, 2.98f, gravel, gravel);
    const int n = 48;
    for (int i = 0; i < n; i++) {
        vec3 p[2], q[2];
        for (int k = 0; k < 2; k++) {
            float a = 2 * PI_F * (i + k) / n, c = cosf(a), s = sinf(a);
            float d = fminf(r, half / fmaxf(fabsf(c), fabsf(s)));
            p[k] = v3(1.5f + c * d, 0.03f, 1.5f + s * d);
            q[k] = v3(1.5f + c * (d - 0.05f), 0.03f, 1.5f + s * (d - 0.05f));
        }
        color_t pale = i & 1 ? 0xe4dab4 : 0xcfc49c;
        mesh_quad_out(m, p[0], p[1], q[1], q[0], v3(1.5f, -1, 1.5f), pale);
        mesh_quad_out(m, v3(p[0].x, 0.018f, p[0].z), v3(p[1].x, 0.018f, p[1].z), p[1], p[0], v3(1.5f, 0, 1.5f), pale);
        mesh_tri_out(m, q[0], q[1], v3(1.5f, 0.03f, 1.5f), v3(1.5f, -1, 1.5f), brick);
    }
}

/**
 * One side of a round terrace: the part of the circle (cx, cz, r) beyond x = gap (or before x = -gap for side -1), a
 * wall with a pale rim round it and earth or grass inside
 */
static void terrace(mesh *m, int side, float gap, float cx, float cz, float r, float y0, float y1, color_t stone,
    color_t inside)
{
    const int n = 14;
    const float rim = 0.075f, start = acosf(fmaxf(-1, fminf(1, (gap - cx) / r)));
    vec3 mid = v3(side * (gap + 0.01f), y1, cz);
    vec3 o[15], p[15];
    for (int i = 0; i <= n; i++) {
        float a = start - 2 * start * i / n;
        o[i] = v3(side * (cx + r * cosf(a)), y1, cz + r * sinf(a));
        p[i] = v3(side * fmaxf(gap, cx + (r - rim) * cosf(a)), y1, cz + (r - rim) * sinf(a));
    }
    for (int i = 0; i < n; i++) {
        vec3 a = o[i], b = o[i + 1];
        vec3 in = v3(side * cx, y0, cz);
        mesh_quad_out(m, v3(a.x, y0, a.z), v3(b.x, y0, b.z), b, a, in, stone);
        mesh_quad_out(m, a, b, p[i + 1], p[i], v3(mid.x, -9, mid.z), color_scale(stone & 0xffffff, 1.06f));
        vec3 c = p[i], d = p[i + 1];
        c.y = d.y = y1 - 0.03f;
        mesh_quad_out(m, c, d, p[i + 1], p[i], v3(2 * c.x - in.x, y1, 2 * c.z - in.z), SHADED(stone));
        mesh_tri_out(m, c, d, v3(mid.x, y1 - 0.03f, mid.z), v3(mid.x, -9, mid.z), inside);
    }
    // the straight end at the gap
    mesh_quad_out(m, v3(o[0].x, y0, o[0].z), v3(o[n].x, y0, o[n].z), o[n], o[0], v3(side * 9, y0, cz), stone);
}

/** Flowers of all colours in a bed of leaves on one side of a round terrace, `depth` in from its rim */
static void round_bed(mesh *m, int side, float gap, float cx, float cz, float r, float depth, float y, int count,
    unsigned int seed)
{
    static const color_t PETALS[5] = { 0xf8f8f0, 0xe02838, 0x6a28d0, 0xf0d820, 0xf8f8f0 };
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        float a = (dice(seed, i * 5) - 0.5f) * 2 * PI_F, d = r - 0.1f - depth * dice(seed, i * 5 + 1);
        float x = cx + d * cosf(a), z = cz + d * sinf(a);
        if (x < gap + 0.04f || d < 0) {
            continue;
        }
        float h = 0.075f + 0.04f * dice(seed, i * 5 + 2);
        if (i % 3 == 0) {
            mesh_blob(m, side * x, y + 0.02f, z, 0.09f, 0.075f, 0.09f, color_vary(0x2c6a1c, seed + i, 0.12f));
        } else {
            mesh_cone(m, side * x, z, 0.027f, y + h + 0.03f, y + h - 0.01f, 4, PETALS[(int) (dice(seed, i * 5 + 3) * 5) % 5]);
            mesh_cone(m, side * x, z, 0.027f, y + h + 0.028f, y + h + 0.045f, 4, PETALS[(int) (dice(seed, i * 5 + 3) * 5) % 5]);
        }
    }
    mesh_set_detail(m, old);
}

/** Broad tree with red fruit: loose clumps of leaves of several sizes round a dark middle */
static void fruit_tree(mesh *m, float x, float z, float y, float trunk, float r, float h, unsigned int seed)
{
    shape_trunk(m, x, z, y, trunk + h * 0.4f, 0.035f, 0x6a4a30, seed);
    const float cy = y + trunk + h / 2;
    const color_t dark = PATTERN_COLOR(PATTERN_FOLIAGE, color_vary(0x1c5a2c, seed, 0.08f));
    mesh_blob(m, x, cy, z, r * 0.72f, h * 0.38f, r * 0.72f, dark);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 8; i++) {
        float a = 2.4f * i + dice(seed, 7), v = 0.85f - 1.5f * i / 7, q = sqrtf(1 - v * v) * 0.62f;
        float s = 0.36f + 0.14f * dice(seed, i + 40);
        float px = x + cosf(a) * q * r, py = cy + v * h * 0.33f, pz = z + sinf(a) * q * r;
        mesh_blob(m, px, py, pz, r * s * 0.8f, r * s * 0.7f, r * s * 0.8f, dark);
        leaves(m, px, py, pz, r * s, r * s * 0.9f, 20, seed + 31 * i);
        for (int k = 0; k < 4; k++) {
            float b = a + (k - 1.5f) * 0.7f, u = 0.75f - 0.45f * k + 0.3f * dice(seed, i * 4 + k), w = sqrtf(1 - u * u) * r * s * 1.02f;
            float fx = px + cosf(b) * w, fy = py + u * r * s * 0.95f, fz = pz + sinf(b) * w;
            mesh_cone(m, fx, fz, 0.018f, fy, fy + 0.026f, 4, 0xd82420);
            mesh_cone(m, fx, fz, 0.018f, fy, fy - 0.022f, 4, 0xb01818);
        }
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Ceres

static void ceres(mesh *m, unsigned int seed)
{
    const look l = { MARBLED(0xe9dcbc), ROCKY(0x9c9484), TILED(0x2c6248), GOLD, 0 };
    const color_t rough = ROCKY(0xc8bfa8), grass = GRASSY(0x5c8426);
    yard(m, 1.72f, 1.4f);
    int first = m->count;
    const float zf = -0.42f;
    base(m, zf, 0, &l);
    temple(m, zf, &l);
    // down from the temple between two lamps to a landing, then either side of the block
    flight(m, -0.31f, 0.31f, zf + 0.08f, FLOOR, 0.0f, 0.66f, 5, l.stone);
    mesh_box(m, -0.62f, 0, 0.0f, 0.62f, 0.66f, 0.06f, SHADED(l.stone), l.stone);
    lamp_block(m, -0.6f, -0.31f, zf + 0.06f, 0.04f, 0, 0.77f, l.stone);
    lamp_block(m, 0.31f, 0.6f, zf + 0.06f, 0.04f, 0, 0.77f, l.stone);
    flight(m, -0.6f, 0.6f, 0.06f, 0.66f, 0.26f, 0.5f, 3, l.stone);
    mesh_box(m, -0.62f, 0, 0.26f, 0.62f, 0.5f, 0.52f, SHADED(l.stone), l.stone);
    tall_block(m, 0, 1.06f, 0.58f, 0.52f, 0.93f, l.stone, GOD_CERES);
    for (int s = -1; s <= 1; s += 2) {
        float a = s < 0 ? -0.63f : 0.3f;
        flight(m, a, a + 0.33f, 0.52f, 0.5f, 1.14f, 0, 9, l.stone);
        ramp(m, s * 0.68f - 0.05f, s * 0.68f + 0.05f, 0.3f, 0.68f, 1.12f, 0.27f, 0, l.stone);
        post(m, s * 0.68f, 1.17f, 0.065f, 0, 0.3f, l.stone);
        // the raised garden and a round bed at its foot, with a fruit tree in each
        terrace(m, s, 0.62f, 0, -0.45f, 1.05f, 0, 0.54f, rough, grass);
        fruit_tree(m, s * 0.86f, -0.62f, 0.51f, 0.12f, 0.36f, 0.86f, seed + 5 + s);
        fruit_tree(m, s * 0.75f, -1.02f, 0.51f, 0.18f, 0.24f, 0.72f, seed + 8 + s);
        float bx = s * 1.02f, bz = 0.56f;
        float rr[] = { 0.32f, 0.32f, 0.27f, 0.26f }, hh[] = { 0.02f, 0.07f, 0.07f, 0.05f };
        shape_lathe(m, bx, 0, bz, rr, hh, 4, 18, 0xb87860, 0);
        mesh_cylinder(m, bx, bz, 0.265f, 0.03f, 0.055f, 18, grass, grass);
        fruit_tree(m, bx, bz, 0.05f, 0.24f, 0.29f, 0.62f, seed + 14 + s);
    }
    place(m, first, GOD_CERES);
}

// ---------------------------------------------------------------------------------------------
// Neptune

/** Bronze dolphin leaping along (sin yaw, cos yaw), its back at height y */
static void leaping_dolphin(mesh *m, float x, float y, float z, float s, float yaw)
{
    static const float R[8] = { 0.02f, 0.07f, 0.13f, 0.16f, 0.15f, 0.1f, 0.05f, 0.03f };
    const color_t c = 0x9a5a34, dark = 0x7a4226;
    int first = m->count;
    const int n = 8;
    vec3 ring[8][8], norm[8][8];
    vec3 at[8];
    for (int i = 0; i < 8; i++) {
        // the body bends over the top of an arc
        float t = i / 7.0f * 2 - 1;
        float a = t * 0.95f;
        at[i] = v3(0, (cosf(a) - 1) * 0.72f, -sinf(a) * 0.72f);
        for (int k = 0; k < n; k++) {
            float q = 2 * PI_F * k / n;
            vec3 up = v3(0, cosf(a), -sinf(a));
            norm[i][k] = v3(sinf(q), up.y * cosf(q), up.z * cosf(q));
            ring[i][k] = v3_scale(v3_add(at[i], v3_scale(norm[i][k], R[i])), s);
        }
    }
    for (int i = 0; i < 7; i++) {
        for (int k = 0; k < n; k++) {
            int j = (k + 1) % n;
            mesh_quad_out(m, ring[i][k], ring[i][j], ring[i + 1][j], ring[i + 1][k],
                v3_scale(v3_add(at[i], at[i + 1]), s / 2), k > 2 && k < 6 ? 0xc48a58 : c);
        }
    }
    // beak, fin on the back, flippers and tail; flat pieces are drawn from both sides
    vec3 h = v3_scale(at[0], s), t = v3_scale(at[7], s);
    decor_beam(m, h, v3(0, h.y - 0.11f * s, h.z + 0.07f * s), 0.028f * s, c);
    for (int o = -1; o <= 1; o += 2) {
        vec3 far_in = v3(o * 9.0f, 0, 0);
        mesh_tri_out(m, v3(0, 0.13f * s, 0.08f * s), v3(0, 0.12f * s, -0.12f * s), v3(0, 0.3f * s, -0.14f * s), far_in, dark);
        vec3 a = v3(o * 0.12f * s, -0.12f * s, 0.26f * s);
        vec3 b = v3(o * 0.3f * s, -0.3f * s, 0.16f * s), e = v3(o * 0.12f * s, -0.12f * s, 0.12f * s);
        mesh_tri_out(m, a, b, e, v3(0, 9, 0), dark);
        mesh_tri_out(m, a, b, e, v3(0, -9, 0), dark);
        vec3 tip = v3(o * 0.2f * s, t.y - 0.12f * s, t.z - 0.1f * s), mid = v3(0, t.y - 0.05f * s, t.z - 0.05f * s);
        mesh_tri_out(m, t, tip, mid, v3(0, 9, 0), dark);
        mesh_tri_out(m, t, tip, mid, v3(0, -9, 0), dark);
    }
    settle(m, first, yaw, x, y, z);
}

/** Pool with round ends from (x, z0) to (x, z1) in a wall of rough stone; round if z0 = z1 */
static void pool(mesh *m, float x, float z0, float z1, float r, float h, color_t wall, color_t rim)
{
    const int n = 24;
    const color_t water = PATTERN_COLOR(PATTERN_WATER, 0x4a8894), deep = 0x2e6470;
    const float in = r - 0.075f, y = h - 0.09f;
    vec3 mid = v3(x, 0, (z0 + z1) / 2);
    for (int i = 0; i < n; i++) {
        vec3 p[2], q[2];
        for (int k = 0; k < 2; k++) {
            int j = i + k;
            // the first half goes round the front end, the second round the back end
            float a = 2 * PI_F * j / n;
            float cz = i < n / 2 ? z1 : z0;
            if (k == 1 && i == n / 2 - 1) { cz = z1; }
            p[k] = v3(x + r * cosf(a), h, cz + r * sinf(a));
            q[k] = v3(x + in * cosf(a), h, cz + in * sinf(a));
        }
        vec3 axis = v3(x, h, i < n / 2 ? z1 : z0);
#define DOWN(v, to) v3((v).x, to, (v).z)
        mesh_quad_out(m, DOWN(p[0], 0), DOWN(p[1], 0), p[1], p[0], axis, wall);
        mesh_quad_out(m, p[0], p[1], q[1], q[0], v3(mid.x, -9, mid.z), rim);
        mesh_quad_out(m, DOWN(q[0], y), DOWN(q[1], y), q[1], q[0], v3(2 * q[0].x - axis.x, h, 2 * q[0].z - axis.z), deep);
        mesh_tri_out(m, DOWN(q[0], y), DOWN(q[1], y), DOWN(axis, y), v3(mid.x, -9, mid.z), water);
    }
    if (z1 > z0) {
        for (int s = -1; s <= 1; s += 2) {
            vec3 a = v3(x + s * r, h, z0), b = v3(x + s * r, h, z1), c = v3(x + s * in, h, z1), d = v3(x + s * in, h, z0);
            mesh_quad_out(m, DOWN(a, 0), DOWN(b, 0), b, a, mid, wall);
            mesh_quad_out(m, a, b, c, d, v3(mid.x, -9, mid.z), rim);
            mesh_quad_out(m, DOWN(d, y), DOWN(c, y), c, d, v3(x + s * 9, h, z0), deep);
        }
        mesh_flat(m, x - in, z0, x + in, z1, y, water);
    }
#undef DOWN
}

static void neptune(mesh *m, unsigned int seed)
{
    const look l = { MARBLED(0xdce6ea), ROCKY(0x808c92), TILED(0x46588c), 0xd89048, 0 };
    const color_t rough = ROCKY(0xb4bcc0), rim = 0xe6ecee;
    yard(m, 1.74f, 1.4f);
    int first = m->count;
    const float zf = -0.3f;
    base(m, zf, 0, &l);
    temple(m, zf, &l);
    // one long flight between two lamps to the landing, round steps from there
    flight(m, -0.36f, 0.36f, zf + 0.08f, FLOOR, 0.36f, 0.4f, 9, l.stone);
    for (int s = -1; s <= 1; s += 2) {
        lamp_block(m, s < 0 ? -0.6f : 0.36f, s < 0 ? -0.36f : 0.6f, zf + 0.06f, 0.1f, 0, 0.8f, l.stone);
    }
    const int rows = 7;
    for (int i = 0; i < rows; i++) {
        // half circles, one on the other
        float r = 1.3f - 0.62f * i / rows, y1 = 0.4f * (i + 1) / rows, y0 = 0.4f * i / rows;
        const int n = 16;
        for (int k = 0; k < n; k++) {
            float a = PI_F * (0.02f + 0.96f * k / n), b = PI_F * (0.02f + 0.96f * (k + 1) / n);
            vec3 p = v3(r * cosf(a), y1, r * sinf(a)), q = v3(r * cosf(b), y1, r * sinf(b));
            mesh_quad_out(m, v3(p.x, y0, p.z), v3(q.x, y0, q.z), q, p, v3(0, y0, 0), SHADED(l.stone));
            float in = r - 0.62f / rows - 0.02f;
            if (i == rows - 1) {
                mesh_tri_out(m, p, q, v3(0, y1, 0), v3(0, -9, 0), l.stone);
            } else {
                mesh_quad_out(m, p, q, v3(in * cosf(b), y1, in * sinf(b)), v3(in * cosf(a), y1, in * sinf(a)), v3(0, -9, 0), l.stone);
            }
        }
    }
    tall_block(m, 0, 1.3f, 0.54f, 0.52f, 0.97f, MARBLED(0xcfe0e8), GOD_NEPTUNE);
    for (int s = -1; s <= 1; s += 2) {
        pool(m, s * 0.88f, -0.95f, -0.12f, 0.33f, 0.56f, rough, rim);
        pool(m, s * 1.03f, 0.42f, 0.42f, 0.38f, 0.34f, rough, rim);
        // a jet lifts each dolphin out of the water
        leaping_dolphin(m, s * 0.9f, 0.88f, -0.5f, 0.52f, s < 0 ? -0.5f : 0.9f);
        mesh_cone(m, s * 0.9f, -0.5f, 0.05f, 0.46f, 0.84f, 7, 0xd8ecf0);
        int old = mesh_set_detail(m, 1);
        float rr[] = { 0.11f, 0.13f, 0.09f }, hh[] = { 0, 0.004f, 0.012f };
        shape_lathe(m, s * 0.9f, 0.475f, -0.5f, rr, hh, 3, 12, 0xc4dee4, 0);
        mesh_set_detail(m, old);
    }
    (void) seed;
    place(m, first, GOD_NEPTUNE);
}

// ---------------------------------------------------------------------------------------------
// Mercury

/** Terrace on one side of the stairs, from x0 to x1 (counted from the middle) and z0 to z1, a stone rim round grass */
static void step_bed(mesh *m, int side, float x0, float x1, float z0, float z1, float y0, float y1, color_t stone,
    color_t rim, color_t grass)
{
    float a = side < 0 ? -x1 : x0, b = side < 0 ? -x0 : x1;
    const float w = 0.075f;
    mesh_box(m, a, y0, z0, b, y1 - 0.02f, z1, stone, grass);
    mesh_box(m, a, y1 - 0.02f, z1 - w, b, y1, z1, rim, rim);
    mesh_box(m, a, y1 - 0.02f, z0, b, y1, z0 + w * 0.6f, rim, rim);
    mesh_box(m, a, y1 - 0.02f, z0, a + w, y1, z1, rim, rim);
    mesh_box(m, b - w, y1 - 0.02f, z0, b, y1, z1, rim, rim);
}

static void mercury(mesh *m, unsigned int seed)
{
    const look l = { MARBLED(0xebdcb8), ROCKY(0x8a7e68), TILED(0xe8a428), 0xf4f0e4, 0 };
    const color_t rough = ROCKY(0xb8ae94), rim = 0xf0e6cc, grass = GRASSY(0x5c8426);
    int first = m->count;
    const float zf = -0.31f;
    mesh_box(m, -1.47f, 0, -1.47f, 1.47f, 0.02f, 1.47f, l.stone, l.stone);
    base(m, zf, 0, &l);
    temple(m, zf, &l);
    flight(m, -0.36f, 0.36f, zf + 0.08f, FLOOR, 0.42f, 0.42f, 9, l.stone);
    mesh_box(m, -0.6f, 0, 0.42f, 0.6f, 0.42f, 0.86f, SHADED(l.stone), l.stone);
    flight(m, -0.6f, 0.6f, 0.86f, 0.42f, 1.46f, 0, 9, l.stone);
    tall_block(m, 0, 1.36f, 0.58f, 0.58f, 1.06f, l.stone, GOD_MERCURY);
    static const float TREE[7][4] = { // x, z, foot, height
        { 0.79f, -0.4f, 0.78f, 0.6f }, { 0.81f, -0.76f, 0.78f, 0.78f }, { 0.8f, -1.12f, 0.78f, 0.86f },
        { 0.86f, 0.05f, 0.6f, 0.68f }, { 0.84f, 0.74f, 0.42f, 0.74f }, { 1.17f, 0.72f, 0.42f, 0.64f },
        { 1.18f, -1.3f, 0.42f, 0.66f },
    };
    for (int s = -1; s <= 1; s += 2) {
        lamp_block(m, s < 0 ? -0.6f : 0.36f, s < 0 ? -0.36f : 0.6f, zf + 0.06f, 0.36f, 0, 0.84f, l.stone);
        step_bed(m, s, 0.58f, 1.47f, 1.0f, 1.47f, 0, 0.28f, rough, rim, grass);
        step_bed(m, s, 0.58f, 1.47f, -1.47f, 1.08f, 0, 0.44f, rough, rim, grass);
        step_bed(m, s, 0.58f, 1.2f, -1.47f, 0.28f, 0.42f, 0.62f, rough, rim, grass);
        step_bed(m, s, 0.58f, 0.97f, -1.47f, -0.3f, 0.6f, 0.8f, rough, rim, grass);
        for (int i = 0; i < 7; i++) {
            float h = TREE[i][3] * (0.94f + 0.12f * dice(seed, i * 2 + s));
            shape_cypress(m, s * TREE[i][0], TREE[i][1], TREE[i][2], h, 0.085f, color_vary(0x24601e, seed + i, 0.08f));
        }
    }
    place(m, first, GOD_MERCURY);
}

// ---------------------------------------------------------------------------------------------
// Mars

/** Red standard on a pole with a bronze bird on top */
static void standard(mesh *m, float x, float y, float z, float h)
{
    mesh_box_c(m, x, z, 0.06f, 0.06f, y, y + 0.05f, 0xc8b8a8, 0xe8dccc);
    decor_beam(m, v3(x, y, z), v3(x, y + h, z), 0.014f, 0x9a6a48);
    const float t = y + h * 0.94f, b = y + h * 0.68f;
    mesh_box(m, x + 0.012f, b, z + 0.016f, x + 0.2f, t, z + 0.03f, CLOTH(0xd81c10), 0xd81c10);
    mesh_box(m, x - 0.2f, b, z + 0.016f, x - 0.012f, t, z + 0.03f, CLOTH(0xd81c10), 0xd81c10);
    int old = mesh_set_detail(m, 1);
    decor_beam(m, v3(x - 0.2f, t + 0.01f, z + 0.02f), v3(x + 0.2f, t + 0.01f, z + 0.02f), 0.012f, 0x6a4a28);
    mesh_blob(m, x, y + h + 0.03f, z, 0.03f, 0.045f, 0.04f, 0x5e5038);
    for (int s = -1; s <= 1; s += 2) {
        decor_beam(m, v3(x, y + h + 0.03f, z), v3(x + s * 0.13f, y + h + 0.09f, z), 0.018f, 0x5e5038);
    }
    mesh_set_detail(m, old);
}

/** Stairs between sloping walls with posts, their top `run` behind the front (z = 0), facing +z */
static void railed_flight(mesh *m, float half, float run, float h, color_t stone)
{
    flight(m, -half, half, -run, h, 0, 0, 7, stone);
}

static void mars(mesh *m, unsigned int seed)
{
    const look l = { MARBLED(0xead2c4), MARBLED(0xe0bcae), TILED(0x4a4a54), 0xd89048, 0 };
    const color_t gravel = COBBLES(0xdc9676);
    const float h = 0.42f, zf = -0.3f;
    mesh_box(m, 0.02f, 0, 0.02f, 2.98f, 0.02f, 2.98f, 0xd8cca8, 0xe4dab4);
    mesh_box(m, 0.07f, 0, 0.07f, 2.93f, 0.026f, 2.93f, gravel, gravel);
    int first = m->count;
    base(m, zf, 0, &l);
    temple(m, zf, &l);
    flight(m, -0.36f, 0.36f, zf + 0.08f, FLOOR, 0.2f, h, 7, l.stone);
    // the terrace the temple stands on and the landing before it
    mesh_box(m, -0.72f, 0, -1.47f, 0.72f, h, 0.8f, l.stone, l.stone);
    mesh_box(m, -0.27f, 0, 0.74f, 0.27f, h, 1.3f, l.stone, l.stone);
    // Mars on his block
    tall_block(m, 0, 1.32f, 0.5f, 0.56f, 0.82f, l.stone, GOD_MARS);
    int figure = m->count; // looks past the stairs, not the way the temple does
    mars_statue(m, 0, 0, 0, 1.42f, MARBLED(0xf2eee6));
    settle(m, figure, -EAST, 0.02f, 0.82f, 1.04f);
    for (int s = -1; s <= 1; s += 2) {
        lamp_block(m, s < 0 ? -0.66f : 0.36f, s < 0 ? -0.36f : 0.66f, zf + 0.06f, 0.24f, 0, 0.7f, l.stone);
        // forward and sideways flights, low walls between them that meet at the corner of the landing
        flight(m, s < 0 ? -0.72f : 0.27f, s < 0 ? -0.27f : 0.72f, 0.8f, h, 1.36f, 0, 7, l.stone);
        int side = m->count;
        railed_flight(m, 0.22f, 0.5f, h, l.stone);
        ramp(m, 0.22f, 0.3f, -0.5f, h + 0.12f, -0.02f, 0.2f, 0, l.stone);
        post(m, 0.26f, 0.02f, 0.06f, 0, 0.25f, l.stone);
        ramp(m, -0.3f, -0.22f, -0.5f, h + 0.12f, -0.02f, 0.2f, 0, l.stone);
        post(m, -0.26f, 0.02f, 0.06f, 0, 0.25f, l.stone);
        settle(m, side, s * EAST, s * 1.22f, 0, 0.52f);
        ramp(m, s * 0.76f - 0.04f, s * 0.76f + 0.04f, 0.8f, h + 0.12f, 1.32f, 0.2f, 0, l.stone);
        post(m, s * 0.76f, 1.36f, 0.06f, 0, 0.25f, l.stone);
        post(m, s * 0.76f, 0.8f, 0.06f, 0, h + 0.15f, l.stone);
        // the garden, its outer wall bows out
        const float x0 = 0.72f, z0 = -1.42f, z1 = 0.18f, wall = 0.4f;
        const int n = 8;
        for (int i = 0; i < n; i++) {
            float a = i / (float) n, b = (i + 1) / (float) n;
            float xa = 1.18f + 0.22f * sinf(a * PI_F), xb = 1.18f + 0.22f * sinf(b * PI_F);
            float za = z0 + (z1 - z0) * a, zb = z0 + (z1 - z0) * b;
            vec3 in = v3(s * x0, 0, (za + zb) / 2), below = v3(s * x0, -9, za);
            mesh_quad_out(m, v3(s * xa, 0, za), v3(s * xb, 0, zb), v3(s * xb, wall, zb), v3(s * xa, wall, za), in, l.stone);
            mesh_quad_out(m, v3(s * xa, wall, za), v3(s * xb, wall, zb), v3(s * (xb - 0.09f), wall, zb),
                v3(s * (xa - 0.09f), wall, za), below, color_scale(l.stone & 0xffffff, 1.06f));
            mesh_quad_out(m, v3(s * (xa - 0.09f), wall - 0.04f, za), v3(s * (xb - 0.09f), wall - 0.04f, zb),
                v3(s * (xb - 0.09f), wall, zb), v3(s * (xa - 0.09f), wall, za), v3(s * 9, 0, za), SHADED(l.stone));
            mesh_quad_out(m, v3(s * (xa - 0.09f), wall - 0.04f, za), v3(s * (xb - 0.09f), wall - 0.04f, zb), v3(s * x0, wall - 0.04f, zb),
                v3(s * x0, wall - 0.04f, za), below, GRASSY(0x5c8a28));
        }
        for (int k = 0; k < 2; k++) {
            float z = k ? z1 : z0;
            mesh_box(m, s < 0 ? -1.18f : x0, 0, z - 0.04f, s < 0 ? -x0 : 1.18f, wall + 0.03f, z + 0.04f, l.stone, color_scale(l.stone, 1.05f));
            post(m, s * 1.19f, z, 0.07f, 0, wall + 0.12f, l.stone);
            post(m, s * (x0 + 0.04f), z, 0.07f, 0, wall + 0.12f, l.stone);
        }
        for (int i = 0; i < 9; i++) {
            float x = 0.88f + 0.17f * (i % 2) + 0.05f * dice(seed, i), z = -1.25f + 0.16f * i;
            shrub(m, s * x, wall - 0.05f, z, 0.1f, 0, seed + i * 3 + s);
        }
        int pole = m->count;
        standard(m, 0, 0, 0, 1.22f);
        settle(m, pole, s < 0 ? -0.5f : 0.5f, s * 1.14f, wall - 0.04f, -0.5f);
    }
    place(m, first, GOD_MARS);
}

// ---------------------------------------------------------------------------------------------
// Venus

static void venus(mesh *m, unsigned int seed)
{
    const look l = { MARBLED(0xe6d8d2), MARBLED(0xc4b4ae), TILED(0xdc3a22), 0xf4f0ea, 1 };
    const color_t wall = MARBLED(0xe2ccc0), earth = GRASSY(0x3c6a20);
    yard(m, 1.7f, 1.42f);
    int first = m->count;
    const float zf = -0.28f;
    base(m, zf, 0, &l);
    temple(m, zf, &l);
    // the upper flight, a landing, a flight either side of the goddess
    flight(m, -0.32f, 0.32f, zf + 0.08f, FLOOR, 0.3f, 0.48f, 7, l.stone);
    mesh_box(m, -0.5f, 0, 0.3f, 0.5f, 0.48f, 0.56f, SHADED(l.stone), l.stone);
    for (int s = -1; s <= 1; s += 2) {
        float a = s < 0 ? -0.46f : 0.2f;
        flight(m, a, a + 0.26f, 0.56f, 0.48f, 1.1f, 0, 8, l.stone);
        ramp(m, s < 0 ? -0.52f : 0.32f, s < 0 ? -0.32f : 0.52f, zf + 0.06f, FLOOR - 0.03f, 0.22f, 0.8f, 0, l.stone);
        lamp_block(m, s < 0 ? -0.5f : 0.33f, s < 0 ? -0.33f : 0.5f, 0.08f, 0.21f, 0.4f, 0.81f, l.stone);
        // three round terraces, one before the other, full of flowers
        terrace(m, s, 0.46f, 0, -0.32f, 1.13f, 0, 0.74f, wall, earth);
        round_bed(m, s, 0.58f, 0, -0.32f, 1.13f, 0.5f, 0.7f, 360, seed + 1 + s);
        terrace(m, s, 0.46f, 0.05f, 0.0f, 1.17f, 0, 0.5f, wall, earth);
        round_bed(m, s, 0.46f, 0.05f, 0.0f, 1.17f, 0.26f, 0.46f, 240, seed + 21 + s);
        terrace(m, s, 0.46f, 0.5f, 0.75f, 0.42f, 0, 0.26f, wall, earth);
        round_bed(m, s, 0.46f, 0.5f, 0.75f, 0.42f, 0.24f, 0.23f, 90, seed + 41 + s);
    }
    for (int i = 0; i < 6; i++) {
        // the wall goes on behind the temple
        float a = asinf(0.47f / 1.13f), b = -PI_F / 2 - a + 2 * a * i / 6, c = b + 2 * a / 6;
        vec3 p = v3(1.13f * cosf(b), 0.74f, -0.32f + 1.13f * sinf(b)), q = v3(1.13f * cosf(c), 0.74f, -0.32f + 1.13f * sinf(c));
        mesh_quad_out(m, v3(p.x, 0, p.z), v3(q.x, 0, q.z), q, p, v3(0, 0, -0.32f), wall);
        mesh_tri_out(m, p, q, v3(0, 0.74f, -0.9f), v3(0, -9, -0.9f), color_scale(wall & 0xffffff, 1.06f));
    }
    tall_block(m, 0, 1.08f, 0.42f, 0.42f, 0.8f, l.stone, GOD_VENUS);
    int figure = m->count;
    statue_fig(m, 0, 0, 0, 1.42f, MARBLED(0xf2ece8), POSE_VENUS, 2, MARBLE_SHADE);
    settle(m, figure, -50 * PI_F / 180, 0, 0.8f, 0.87f);
    place(m, first, GOD_VENUS);
}

void models_large_temple(mesh *m, int god, unsigned int seed)
{
    switch (god) {
        case GOD_CERES: ceres(m, seed); break;
        case GOD_NEPTUNE: neptune(m, seed); break;
        case GOD_MERCURY: mercury(m, seed); break;
        case GOD_MARS: mars(m, seed); break;
        default: venus(m, seed); break;
    }
}
