// The low bridge of wood and the ship bridge of stone, from the game's pictures

#include "models_yards.h"
#include "models_person.h"

#define PI ((float) M_PI)
#define WATER_LINE (-0.12f)
#define BED (-0.45f)

/** Point on a bridge: u along the tile, h above the deck there, w across (0 = the middle) */
static vec3 on_deck(const bridge_shape *b, float u, float h, float w)
{
    const float y = b->y0 + (b->y1 - b->y0) * u + h;
    return b->along_x ? v3(u, y, 0.5f + w) : v3(0.5f + w, y, u);
}

/** The same with a height over the water instead */
static vec3 on_level(const bridge_shape *b, float u, float y, float w)
{
    return b->along_x ? v3(u, y, 0.5f + w) : v3(0.5f + w, y, u);
}

/** Closed box from its eight corners: 0 to 3 below, 4 to 7 above them */
static void solid(mesh *m, const vec3 p[8], color_t side, color_t top, color_t under)
{
    vec3 c = v3(0, 0, 0);
    for (int i = 0; i < 8; i++) c = v3_add(c, v3_scale(p[i], 0.125f));
    for (int i = 0; i < 4; i++) {
        const int k = (i + 1) & 3;
        mesh_quad_out(m, p[i], p[k], p[k + 4], p[i + 4], c, side);
    }
    mesh_quad_out(m, p[4], p[5], p[6], p[7], c, top);
    mesh_quad_out(m, p[0], p[1], p[2], p[3], c, under);
}

/** Bar that follows the slope of the deck: h0 to h1 above it, w0 to w1 across */
static void deck_bar(mesh *m, const bridge_shape *b, float u0, float u1, float h0, float h1, float w0, float w1, color_t side, color_t top)
{
    const vec3 p[8] = { on_deck(b, u0, h0, w0), on_deck(b, u1, h0, w0), on_deck(b, u1, h0, w1), on_deck(b, u0, h0, w1),
        on_deck(b, u0, h1, w0), on_deck(b, u1, h1, w0), on_deck(b, u1, h1, w1), on_deck(b, u0, h1, w1) };
    solid(m, p, side, top, color_scale(side, 0.7f));
}

/** Upright block with level top: y0 to y1; g: how much wider it is at its top */
static void block(mesh *m, const bridge_shape *b, float u0, float u1, float y0, float y1, float w0, float w1, float g, color_t side, color_t top)
{
    const vec3 p[8] = { on_level(b, u0, y0, w0), on_level(b, u1, y0, w0), on_level(b, u1, y0, w1), on_level(b, u0, y0, w1),
        on_level(b, u0 - g, y1, w0 - g), on_level(b, u1 + g, y1, w0 - g), on_level(b, u1 + g, y1, w1 + g), on_level(b, u0 - g, y1, w1 + g) };
    solid(m, p, side, top, color_scale(side, 0.7f));
}

// ---------------------------------------------------------------------------------------------
// The low bridge

static void bridge_timber(mesh *m, const bridge_shape *b)
{
    const float half = 0.42f;
    const color_t dark = TIMBER(0x7c5c40), rail = TIMBER(0xb89470), pale = TIMBER(0xe0c8a4);
    static const color_t PLANK[5] = { 0xf0c8a0, 0xe4b48c, 0xf8dcb8, 0xd8a880, 0xeccca8 };
    // beams along the bridge, planks across them with gaps that show the dark below
    for (int i = -1; i <= 1; i++) {
        deck_bar(m, b, 0, 1, -0.11f, -0.02f, i * 0.3f - 0.03f, i * 0.3f + 0.03f, dark, dark);
    }
    const int planks = 11;
    for (int i = 0; i < planks; i++) {
        const unsigned int own = 31u * (unsigned int) i + (b->shore0 ? 7u : 0) + (b->shore1 ? 13u : 0);
        const float u0 = (i + 0.08f) / planks, u1 = (i + 0.9f) / planks, skew = (rnd(own, 1) - 0.5f) * 0.012f, lift = 0.008f * rnd(own, 2);
        const float a = half - 0.02f * rnd(own, 3), e = half - 0.02f * rnd(own, 4);
        const vec3 p[8] = { on_deck(b, u0 + skew, -0.02f, -a), on_deck(b, u1 + skew, -0.02f, -a), on_deck(b, u1 - skew, -0.02f, e), on_deck(b, u0 - skew, -0.02f, e),
            on_deck(b, u0 + skew, lift, -a), on_deck(b, u1 + skew, lift, -a), on_deck(b, u1 - skew, lift, e), on_deck(b, u0 - skew, lift, e) };
        const color_t c = color_vary(PLANK[(int) (rnd(own, 5) * 4.99f)], own, 0.05f);
        solid(m, p, TIMBER(color_scale(c, 0.7f)), TIMBER(c), dark);
        int old = mesh_set_detail(m, 1);
        for (int k = -1; k <= 1; k += 2) {
            // the pegs
            const vec3 q = on_deck(b, (u0 + u1) / 2, lift, k * 0.3f);
            mesh_box(m, q.x - 0.008f, q.y - 0.004f, q.z - 0.008f, q.x + 0.008f, q.y + 0.006f, q.z + 0.008f, 0x5c4430, 0x6c5038);
        }
        mesh_set_detail(m, old);
    }
    for (int side = -1; side <= 1; side += 2) {
        const float w = side * half, in = w - side * 0.02f, out = w + side * 0.022f;
        deck_bar(m, b, 0, 1, -0.12f, -0.02f, fminf(in, out), fmaxf(in, out), rail, pale);
        int old = mesh_set_detail(m, 1);
        // the railing: rough posts, two rails that sag a little, crossed poles between them
        const int posts = 4;
        for (int i = 0; i < posts; i++) {
            const unsigned int own = 57u * (unsigned int) i + (side > 0 ? 400u : 0);
            const float u = (i + 0.5f) / posts, h = 0.2f + 0.03f * rnd(own, 1), t = 0.016f + 0.005f * rnd(own, 2), lean = 0.02f * (rnd(own, 3) - 0.5f);
            const vec3 p[8] = { on_deck(b, u - t, -0.1f, out - t), on_deck(b, u + t, -0.1f, out - t), on_deck(b, u + t, -0.1f, out + t), on_deck(b, u - t, -0.1f, out + t),
                on_deck(b, u - t + lean, h, out - t), on_deck(b, u + t + lean, h, out - t), on_deck(b, u + t + lean, h + 0.01f, out + t), on_deck(b, u - t + lean, h + 0.01f, out + t) };
            solid(m, p, rail, pale, dark);
            const float next = u + 1.0f / posts;
            if (i < posts - 1) {
                decor_beam(m, on_deck(b, u, 0.0f, out + side * 0.012f), on_deck(b, next, 0.13f, out + side * 0.012f), 0.0085f, rail);
                decor_beam(m, on_deck(b, u, 0.13f, out + side * 0.018f), on_deck(b, next, 0.0f, out + side * 0.018f), 0.0085f, dark);
            }
            // rope round the joint
            deck_bar(m, b, u - t - 0.005f, u + t + 0.005f, 0.128f, 0.15f, out - t - 0.005f, out + t + 0.005f, 0xd8c08c, 0xe4d0a0);
        }
        decor_beam(m, on_deck(b, 0, 0.14f, out), on_deck(b, 1, 0.14f, out), 0.0125f, rail);
        mesh_set_detail(m, old);
        decor_beam(m, on_deck(b, 0, 0.19f, out), on_deck(b, 1, 0.19f, out), 0.0165f, pale);
        // three piles side by side, blackened and green where the water reaches
        for (int i = 0; i < 3; i++) {
            const float u = 0.5f + 0.115f * (i - 1), r = 0.03f;
            const vec3 top = on_deck(b, u, -0.03f, w - side * 0.05f);
            const float rr[] = { r * 1.1f, r * 1.1f, r }, yy[] = { BED, WATER_LINE + 0.05f, WATER_LINE + 0.05f }, ru[] = { r, r * 0.95f }, yu[] = { WATER_LINE + 0.05f, top.y };
            shape_lathe(m, top.x, 0, top.z, rr, yy, 3, 7, TIMBER(0x3c4430), 0);
            shape_lathe(m, top.x, 0, top.z, ru, yu, 2, 7, dark, 0);
        }
        // brackets from the piles to the beam
        const float y = on_deck(b, 0.5f, 0, 0).y;
        if (y > 0.25f) {
            for (int e = -1; e <= 1; e += 2) {
                const vec3 foot = on_level(b, 0.5f + e * 0.12f, fmaxf(y - 0.36f, WATER_LINE + 0.08f), w - side * 0.02f), head = on_deck(b, 0.5f + e * 0.4f, -0.1f, w - side * 0.02f);
                decor_beam(m, foot, head, 0.018f, rail);
            }
        }
    }
    {
        // cross beams that tie the piles together
        const float y = on_deck(b, 0.5f, 0, 0).y;
        block(m, b, 0.33f, 0.36f, y - 0.2f, y - 0.13f, -half - 0.01f, half + 0.01f, 0, dark, rail);
        block(m, b, 0.64f, 0.67f, y - 0.2f, y - 0.13f, -half - 0.01f, half + 0.01f, 0, dark, rail);
        int old = mesh_set_detail(m, 1);
        if (y > 0.25f) {
            decor_beam(m, on_level(b, 0.5f, y - 0.16f, -half + 0.05f), on_level(b, 0.5f, WATER_LINE + 0.02f, half - 0.05f), 0.014f, dark);
            decor_beam(m, on_level(b, 0.52f, WATER_LINE + 0.02f, -half + 0.05f), on_level(b, 0.52f, y - 0.16f, half - 0.05f), 0.014f, dark);
        }
        mesh_set_detail(m, old);
    }
}

// ---------------------------------------------------------------------------------------------
// The ship bridge

#define OLIVE 0xbcb888
#define PALE_OLIVE 0xdcd8a8
#define WHITE_STONE PATTERN_COLOR(PATTERN_MARBLE, 0xf8f4e0)
#define HALF 0.42f
#define INNER 0.32f

/** Small draped figure of white marble, looking out along (w: which side of the bridge) */
static void finial(mesh *m, const bridge_shape *b, vec3 p, float s, float w)
{
    const float r[] = { 0.05f, 0.05f, 0.038f, 0.038f, 0 }, h[] = { 0, 0.02f, 0.028f, 0.042f, 0.042f };
    float rr[5], hh[5];
    for (int i = 0; i < 5; i++) {
        rr[i] = r[i] * s;
        hh[i] = h[i] * s;
    }
    shape_lathe(m, p.x, p.y, p.z, rr, hh, 5, 9, 0xeceef4, 0);
    person f = person_statue(PERSON_ROBE, HEAD_BUN, 0xf8f8fc);
    f.coarse = 1;
    f.hand_r = v3(0.16f, 0.7f, 0.12f);
    const float out = w > 0 ? 0 : PI;
    person_build(m, p.x, p.y + 0.042f * s, p.z, 0.2f * s, b->along_x ? out : (w > 0 ? PI / 2 : -PI / 2), &f);
}

/** Heavy pedestal at the foot of a ramp: two blocks that flare, a white finial */
static void pedestal(mesh *m, const bridge_shape *b, float u, float w)
{
    const color_t stone = PATTERN_COLOR(PATTERN_STONE, OLIVE), pale = PATTERN_COLOR(PATTERN_STONE, PALE_OLIVE);
    const float y = on_deck(b, u, 0, 0).y - 0.04f, s = 0.11f;
    block(m, b, u - s, u + s, BED + 0.3f, y + 0.13f, w - s, w + s, 0, MASONRY(0xb4b084), stone);
    block(m, b, u - s, u + s, y + 0.13f, y + 0.16f, w - s, w + s, 0.012f, pale, pale);
    block(m, b, u - 0.075f, u + 0.075f, y + 0.16f, y + 0.31f, w - 0.075f, w + 0.075f, 0.014f, stone, pale);
    block(m, b, u - 0.095f, u + 0.095f, y + 0.31f, y + 0.335f, w - 0.095f, w + 0.095f, 0.008f, pale, pale);
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 4; k++) {
        // a sunk panel on each side of the upper block
        const float a = PI / 2 * k, c = cosf(a), t = sinf(a);
        const vec3 q = on_level(b, u + c * 0.084f, y + 0.23f, w + t * 0.084f);
        mesh_box(m, q.x - 0.045f + (b->along_x ? fabsf(c) : fabsf(t)) * 0.04f, q.y - 0.045f, q.z - 0.045f + (b->along_x ? fabsf(t) : fabsf(c)) * 0.04f,
            q.x + 0.045f - (b->along_x ? fabsf(c) : fabsf(t)) * 0.04f, q.y + 0.04f, q.z + 0.045f - (b->along_x ? fabsf(t) : fabsf(c)) * 0.04f, 0xa8a478, 0xa8a478);
    }
    mesh_set_detail(m, old);
    finial(m, b, on_level(b, u, y + 0.335f, w), 1.15f, w);
}

/** Massive pier: a broad foot with a round cap, ribs above it that curve out to carry the deck, an arch between them */
static void pier(mesh *m, const bridge_shape *b)
{
    const color_t foot = MASONRY(0xa09c74), wet = MASONRY(0x5c6044), stone = MASONRY(0xb8b48c), pale = PATTERN_COLOR(PATTERN_STONE, PALE_OLIVE), trim = PATTERN_COLOR(PATTERN_STONE, OLIVE);
    const float low = fminf(on_deck(b, 0.06f, -0.14f, 0).y, on_deck(b, 0.94f, -0.14f, 0).y), cap = low > 0.55f ? 0.38f : fmaxf(low * 0.5f, 0.12f);
    const float fu = 0.22f, fw = 0.42f;
    block(m, b, 0.5f - fu - 0.03f, 0.5f + fu + 0.03f, BED, WATER_LINE + 0.035f, -fw - 0.03f, fw + 0.03f, 0, wet, wet);
    block(m, b, 0.5f - fu, 0.5f + fu, WATER_LINE, cap - 0.07f, -fw, fw, 0, foot, foot);
    block(m, b, 0.5f - fu, 0.5f + fu, cap - 0.07f, cap - 0.04f, -fw, fw, 0.03f, trim, trim);
    block(m, b, 0.5f - fu - 0.03f, 0.5f + fu + 0.03f, cap - 0.04f, cap - 0.015f, -fw - 0.03f, fw + 0.03f, 0, pale, pale);
    block(m, b, 0.5f - fu - 0.03f, 0.5f + fu + 0.03f, cap - 0.015f, cap, -fw - 0.03f, fw + 0.03f, -0.03f, pale, PATTERN_COLOR(PATTERN_STONE, 0xd0cca0));
    // the core, and the two ribs
    const float core = 0.09f, rib0 = 0.2f, rib1 = 0.385f;
    {
        const vec3 p[8] = { on_level(b, 0.5f - core, cap, -rib1), on_level(b, 0.5f + core, cap, -rib1), on_level(b, 0.5f + core, cap, rib1), on_level(b, 0.5f - core, cap, rib1),
            on_deck(b, 0.5f - core, -0.1f, -rib1), on_deck(b, 0.5f + core, -0.1f, -rib1), on_deck(b, 0.5f + core, -0.1f, rib1), on_deck(b, 0.5f - core, -0.1f, rib1) };
        solid(m, p, stone, stone, stone);
    }
    const int steps = 7;
    for (int end = -1; end <= 1; end += 2) {
        float uu[8], yy[8];
        const float reach = 0.4f, deck = on_deck(b, 0.5f + end * (core + reach), -0.13f, 0).y;
        for (int i = 0; i <= steps; i++) {
            // a quarter of a circle, seen from below
            const float a = PI / 2 * i / steps;
            uu[i] = 0.5f + end * (core + 0.03f + (reach - 0.03f) * (1 - cosf(a)));
            yy[i] = cap + (deck - cap) * sinf(a);
        }
        for (int side = -1; side <= 1; side += 2) {
            const float w0 = side * rib0, w1 = side * rib1, wm = (w0 + w1) / 2;
            for (int i = 0; i < steps; i++) {
                const float um = 0.5f + end * core * 0.5f, ym = (yy[i] + yy[i + 1]) / 2;
                const float t0 = on_deck(b, uu[i], -0.1f, 0).y, t1 = on_deck(b, uu[i + 1], -0.1f, 0).y;
                // the curved edge, and the cheeks up to the deck
                mesh_quad_out(m, on_level(b, uu[i], yy[i], w0), on_level(b, uu[i + 1], yy[i + 1], w0), on_level(b, uu[i + 1], yy[i + 1], w1), on_level(b, uu[i], yy[i], w1),
                    on_level(b, um, ym + 0.4f, wm), i & 1 ? trim : pale);
                mesh_quad_out(m, on_level(b, uu[i], yy[i], w0), on_level(b, uu[i + 1], yy[i + 1], w0), on_level(b, uu[i + 1], t1, w0), on_level(b, uu[i], t0, w0), on_level(b, um, ym, wm), stone);
                mesh_quad_out(m, on_level(b, uu[i], yy[i], w1), on_level(b, uu[i + 1], yy[i + 1], w1), on_level(b, uu[i + 1], t1, w1), on_level(b, uu[i], t0, w1), on_level(b, um, ym, wm), stone);
            }
            // between core and curve
            const float foot_u = 0.5f + end * core;
            for (int k = 0; k < 2; k++) {
                const float w = k ? w1 : w0;
                mesh_quad_out(m, on_level(b, foot_u, cap, w), on_level(b, uu[0], cap, w), on_deck(b, uu[0], -0.1f, w), on_deck(b, foot_u, -0.1f, w), on_level(b, foot_u, cap + 0.1f, wm), stone);
            }
        }
        // the arch between the ribs, on the end of the core
        const float face = 0.5f + end * (core + 0.1f), back = 0.5f + end * core, r = rib0, spring = cap + (fminf(on_deck(b, face, -0.12f, 0).y, low + 0.05f) - cap) - r - 0.05f;
        for (int i = 0; i < 10; i++) {
            const float a = PI * i / 10, c = PI * (i + 1) / 10, y = fmaxf(spring, cap + 0.02f);
            const float wa = -r * cosf(a), wb = -r * cosf(c), ya = y + r * sinf(a), yb = y + r * sinf(c);
            const vec3 behind = on_level(b, 0.5f, y, 0), above = on_level(b, face, y + 2, (wa + wb) / 2);
            const float ia = -(r - 0.045f) * cosf(a), ib = -(r - 0.045f) * cosf(c), ja = y + (r - 0.045f) * sinf(a), jb = y + (r - 0.045f) * sinf(c);
            mesh_quad_out(m, on_level(b, face, ja, ia), on_level(b, face, jb, ib), on_level(b, face, yb, wb), on_level(b, face, ya, wa), behind, i & 1 ? trim : pale);
            mesh_quad_out(m, on_level(b, face, ja, ia), on_level(b, face, jb, ib), on_level(b, back, jb, ib), on_level(b, back, ja, ia), above, trim);
            mesh_quad_out(m, on_level(b, face, ya, wa), on_level(b, face, yb, wb), on_deck(b, face, -0.1f, wb), on_deck(b, face, -0.1f, wa), behind, stone);
        }
    }
    // a carved corbel with a finial outside each parapet
    for (int side = -1; side <= 1; side += 2) {
        const float w = side * (HALF + 0.035f), y = on_deck(b, 0.5f, 0, 0).y;
        block(m, b, 0.5f - 0.035f, 0.5f + 0.035f, y - 0.24f, y - 0.05f, w - 0.03f, w + 0.03f, 0.025f, trim, pale);
        block(m, b, 0.5f - 0.05f, 0.5f + 0.05f, y - 0.05f, y + 0.13f, w - 0.05f, w + 0.05f, 0, trim, pale);
        block(m, b, 0.5f - 0.07f, 0.5f + 0.07f, y + 0.13f, y + 0.165f, w - 0.07f, w + 0.07f, 0, pale, pale);
        finial(m, b, on_level(b, 0.5f, y + 0.165f, w), 1.0f, w);
    }
}

static void bridge_stone(mesh *m, const bridge_shape *b)
{
    const color_t stone = PATTERN_COLOR(PATTERN_STONE, 0xb4b088), pale = PATTERN_COLOR(PATTERN_STONE, PALE_OLIVE), trim = PATTERN_COLOR(PATTERN_STONE, OLIVE);
    // the slab and its road
    deck_bar(m, b, 0, 1, -0.13f, 0, -HALF, HALF, stone, COBBLES(0xccc898));
    for (int i = 0; i < 3 && !b->pier; i++) {
        // ribs across the underside
        const float u = (i + 0.5f) / 3;
        deck_bar(m, b, u - 0.035f, u + 0.035f, -0.165f, -0.12f, -HALF + 0.02f, HALF - 0.02f, stone, stone);
    }
    int old = mesh_set_detail(m, 1);
    for (int k = -1; k <= 1; k += 2) {
        // gutters of long stones beside the road, worn ruts in it
        for (int i = 0; i < 4; i++) {
            deck_bar(m, b, i / 4.0f + 0.004f, (i + 1) / 4.0f - 0.004f, 0, 0.012f, k * 0.29f - 0.03f, k * 0.29f + 0.03f, trim, color_vary(pale, (unsigned int) (i + k + 3), 0.06f));
        }
    }
    mesh_set_detail(m, old);
    for (int side = -1; side <= 1; side += 2) {
        const float in = side * INNER, out = side * HALF, lip = side * (HALF + 0.022f);
        // the parapet: a plinth, the wall, a broad worn coping; outside a row of white stones in a dark groove over a ledge
        deck_bar(m, b, 0, 1, 0, 0.15f, fminf(in, out), fmaxf(in, out), stone, pale);
        deck_bar(m, b, 0, 1, 0.15f, 0.18f, fminf(in - side * 0.012f, lip), fmaxf(in - side * 0.012f, lip), trim, pale);
        deck_bar(m, b, 0, 1, -0.06f, -0.015f, fminf(out - side * 0.01f, lip + side * 0.012f), fmaxf(out - side * 0.01f, lip + side * 0.012f), trim, pale);
        deck_bar(m, b, 0, 1, -0.14f, -0.1f, fminf(out - side * 0.01f, lip), fmaxf(out - side * 0.01f, lip), trim, pale);
        old = mesh_set_detail(m, 1);
        const float a = out + side * 0.0015f, d = out + side * 0.018f;
        deck_bar(m, b, 0, 1, -0.012f, 0.148f, fminf(out - side * 0.01f, a), fmaxf(out - side * 0.01f, a), 0x4c4a38, 0x4c4a38);
        for (int i = 0; i < 6; i++) {
            const float u = (i + 0.5f) / 6, h = 0.046f;
            if (b->pier && fabsf(u - 0.5f) < 0.09f) continue;
            deck_bar(m, b, u - h, u + h, 0.015f, 0.125f, fminf(out - side * 0.01f, d), fmaxf(out - side * 0.01f, d), PATTERN_COLOR(PATTERN_MARBLE, color_vary(0xf0ecd4, (unsigned int) (i * 5 + side), 0.05f)), WHITE_STONE);
        }
        for (int i = 0; i < 4; i++) {
            // joints of the coping
            deck_bar(m, b, i / 4.0f, i / 4.0f + 0.006f, 0.152f, 0.1812f, fminf(in - side * 0.013f, lip + side * 0.001f), fmaxf(in - side * 0.013f, lip + side * 0.001f), 0x8c8864, 0xa8a47c);
        }
        for (int i = 0; i < 7; i++) {
            // moss and lichen on the stones
            const unsigned int own = (unsigned int) (i * 17 + side * 5 + 40) + (b->pier ? 90u : 0);
            const float u = 0.06f + 0.88f * rnd(own, 1), s = 0.02f + 0.03f * rnd(own, 2), h = -0.1f + 0.24f * rnd(own, 3);
            deck_bar(m, b, u - s, u + s, h, h + s * 0.6f, fminf(in - side * 0.0025f, in + side * 0.01f), fmaxf(in - side * 0.0025f, in + side * 0.01f), TURFED(0x8c9454), TURFED(0x8c9454));
        }
        mesh_set_detail(m, old);
    }
    if (b->pier) {
        pier(m, b);
    }
    for (int end = 0; end < 2; end++) {
        if (end ? b->shore1 : b->shore0) {
            const float u = end ? 0.88f : 0.12f;
            pedestal(m, b, u, -HALF + 0.03f);
            pedestal(m, b, u, HALF - 0.03f);
        }
    }
}

void model_bridge(mesh *out, const bridge_shape *shape)
{
    if (shape->stone) {
        bridge_stone(out, shape);
    } else {
        bridge_timber(out, shape);
    }
}
