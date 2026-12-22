// The hippodrome in its three parts, from the game's pictures (gates in the west, the curve in the east)

#include "models_arcades.h"
#include "models_sacred.h"

#define PI ((float) M_PI)

#define WHITE PATTERN_COLOR(PATTERN_MARBLE, 0xfcf8e4)
#define PALE PATTERN_COLOR(PATTERN_STONE, 0xe0dcc4)
#define GRAY PATTERN_COLOR(PATTERN_STONE, 0xb8b4a0)
#define PINK PATTERN_COLOR(PATTERN_STONE, 0xe4bcac)
#define RUBBLE COBBLES(0xece6d2)
#define EARTH SANDY(0xdcb888)

/** The outer wall all round: along the south side, round the curve, back along the north side */
typedef struct {
    float cx;                      // where the curve starts, seen from this part
} outline;

#define R 2.2f
#define MID 2.5f
#define CURVE_LENGTH (PI * R)

#define ARCHES_TOP 0.49f
#define FRIEZE_Y 0.6f
#define BAND_Y 0.89f
#define TOP_Y 0.98f

// the seats, by their distance from the outer wall and their height
#define FOOT_D (-0.83f)
#define LOW_D (-0.62f)
#define HIGH_D (-0.6f)
#define BACK_D (-0.3f)
#define LOW_Y0 0.1f
#define LOW_Y1 0.36f
#define HIGH_Y0 0.5f
#define HIGH_Y1 0.82f
#define ROWS 4

static vec3 outline_line(const void *line, float s, float d)
{
    const outline *o = line;
    if (s < 0) return v3(o->cx + s, 0, MID + R + d);
    if (s > CURVE_LENGTH) return v3(o->cx - (s - CURVE_LENGTH), 0, MID - R - d);
    const float a = PI / 2 - s / R;
    return v3(o->cx + (R + d) * cosf(a), 0, MID + (R + d) * sinf(a));
}

static vec3 point(const outline *o, float s, float d, float y)
{
    vec3 p = outline_line(o, s, d);
    p.y = y;
    return p;
}

static void bar(mesh *m, const outline *o, float s0, float s1, float y0, float y1, float d0, float d1, int n, color_t side, color_t top)
{
    arcade_bar(m, outline_line, o, s0, s1, y0, y1, d0, d1, n, side, top, 1);
}

/** Round shield of stone on the frieze */
static void medallion(mesh *m, const outline *o, float s, float y, float r)
{
    const vec3 behind = point(o, s, -1, y);
    for (int k = 0; k < 10; k++) {
        const float a = 2 * PI * k / 10, b = 2 * PI * (k + 1) / 10;
        for (int ring = 0; ring < 3; ring++) {
            static const float SIZE[4] = { 1, 0.78f, 0.45f, 0 }, OUT[4] = { 0.003f, 0.02f, 0.008f, 0.012f };
            static const color_t TONE[3] = { 0xf4f0dc, 0xb0ac98, 0x807c6c };
            const float p = r * SIZE[ring], q = r * SIZE[ring + 1], e = OUT[ring], f = OUT[ring + 1];
            const color_t c = PATTERN_COLOR(PATTERN_STONE, TONE[ring]);
            if (ring == 2) {
                mesh_tri_out(m, point(o, s + p * cosf(a), e, y + p * sinf(a)), point(o, s + p * cosf(b), e, y + p * sinf(b)), point(o, s, f, y), behind, c);
            } else {
                mesh_quad_out(m, point(o, s + p * cosf(a), e, y + p * sinf(a)), point(o, s + p * cosf(b), e, y + p * sinf(b)), point(o, s + q * cosf(b), f, y + q * sinf(b)),
                    point(o, s + q * cosf(a), f, y + q * sinf(a)), behind, c);
            }
        }
    }
}

/** Pink half column on the wall, a white foot and head */
static void shaft(mesh *m, const outline *o, float s, float y0, float y1)
{
    const vec3 p = point(o, s, 0.02f, 0);
    const float h = y1 - y0, r[] = { 0.034f, 0.034f, 0.024f, 0.022f, 0.022f, 0.034f }, y[] = { 0, 0.02f, 0.035f, 0.05f, h - 0.035f, h };
    shape_lathe(m, p.x, y0, p.z, r, y, 6, 7, PINK, 0);
}

/** n bays of the outer wall from s0 to s1 */
static void facade(mesh *m, const outline *o, float s0, float s1, int n, int round, unsigned int seed)
{
    const int steps = round ? 2 : 1;
    const float w = (s1 - s0) / n;
    for (int i = 0; i < n; i++) {
        const float a = s0 + w * i, b = a + w, mid = (a + b) / 2;
        const unsigned int own = seed + 17u * (unsigned int) (i + (int) (s0 * 4));
        const color_t wall = color_vary(PATTERN_COLOR(PATTERN_STONE, 0xa8a490), own, 0.04f);
        const arcade_arch arch = { 0.078f, 0.29f, 0.16f, 0.026f, wall, PATTERN_COLOR(PATTERN_STONE, 0xdcd8c4), i % 3 == 1 ? WINDOW : 0x2c2620 };
        arcade_bay(m, outline_line, o, a, b, 0.045f, ARCHES_TOP, &arch, 1);
        shaft(m, o, a, 0.045f, ARCHES_TOP);
        // the frieze: a panel with a round shield between narrow pink strips
        arcade_wall(m, outline_line, o, a, b, FRIEZE_Y - 0.02f, BAND_Y, 0.004f, steps, wall);
        int old = mesh_set_detail(m, 1);
        medallion(m, o, mid, 0.745f, 0.066f);
        bar(m, o, a - 0.012f, a + 0.012f, FRIEZE_Y, BAND_Y - 0.03f, 0, 0.018f, 1, PINK, PINK);
        bar(m, o, a + 0.02f, b - 0.02f, BAND_Y - 0.05f, BAND_Y - 0.03f, 0, 0.012f, 1, PINK, PINK);
        bar(m, o, a + 0.02f, b - 0.02f, FRIEZE_Y + 0.008f, FRIEZE_Y + 0.028f, 0, 0.012f, 1, GRAY, PALE);
        mesh_set_detail(m, old);
    }
    // a heavy round moulding over the arches, the broad white top of the wall
    const int parts = round ? n * 2 : 1;
    bar(m, o, s0, s1, ARCHES_TOP - 0.006f, 0.515f, -0.05f, 0.045f, parts, GRAY, PALE);
    bar(m, o, s0, s1, 0.515f, 0.56f, -0.05f, 0.08f, parts, PALE, WHITE);
    bar(m, o, s0, s1, 0.56f, FRIEZE_Y, -0.05f, 0.055f, parts, PALE, WHITE);
    bar(m, o, s0, s1, BAND_Y - 0.025f, BAND_Y, -0.2f, 0.035f, parts, PINK, PINK);
    bar(m, o, s0, s1, BAND_Y, TOP_Y, -0.21f, 0.06f, parts, WHITE, WHITE);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= n / 2; i++) {
        const float s = s0 + 2 * w * i;
        if (s < s1 - 0.01f) bar(m, o, s, s + 0.004f, BAND_Y + 0.01f, TOP_Y + 0.001f, -0.211f, 0.061f, 1, 0xb0ac98, 0xc4c0ac);
    }
    mesh_set_detail(m, old);
    // a gray path at its foot
    bar(m, o, s0, s1, 0, 0.022f, -0.02f, 0.2f, parts, 0x7c7468, PATTERN_COLOR(PATTERN_PAVING, 0x9c9488));
    bar(m, o, s0, s1, 0.022f, 0.046f, -0.17f, 0.075f, parts, 0x8c8478, GRAY);
}

/** The seats from s0 to s1: two banks of four rows, a wall with doors between them, stairs at the ends of each block */
static void banks(mesh *m, const outline *o, float s0, float s1, int blocks, int n, unsigned int seed)
{
    const color_t riser = PATTERN_COLOR(PATTERN_STONE, 0x908c7c), tread = PATTERN_COLOR(PATTERN_STONE, 0xf4f0dc);
    const float w = (s1 - s0) / blocks;
    // the wall along the track, the walks, the parapet at the back
    bar(m, o, s0, s1, 0, LOW_Y0, FOOT_D, FOOT_D - 0.03f, n * blocks, GRAY, PALE);
    bar(m, o, s0, s1, 0, LOW_Y0 + 0.012f, FOOT_D - 0.03f, FOOT_D - 0.05f, n * blocks, PALE, WHITE);
    bar(m, o, s0, s1, HIGH_Y1 - 0.03f, HIGH_Y1, BACK_D, -0.19f, n * blocks, PALE, PATTERN_COLOR(PATTERN_STONE, 0xc8c0ac));
    for (int i = 0; i < n * blocks; i++) {
        const float a = s0 + (s1 - s0) * i / (n * blocks), b = s0 + (s1 - s0) * (i + 1) / (n * blocks);
        const vec3 behind = point(o, (a + b) / 2, 2, 0.8f);
        mesh_quad_out(m, point(o, a, -0.19f, HIGH_Y1 - 0.02f), point(o, b, -0.19f, HIGH_Y1 - 0.02f), point(o, b, -0.19f, BAND_Y - 0.02f), point(o, a, -0.19f, BAND_Y - 0.02f), behind, GRAY);
        mesh_quad_out(m, point(o, a, LOW_D, LOW_Y1), point(o, b, LOW_D, LOW_Y1), point(o, b, LOW_D, HIGH_Y0), point(o, a, LOW_D, HIGH_Y0), behind,
            color_vary(PATTERN_COLOR(PATTERN_STONE, 0xd8d4c0), seed + (unsigned int) i, 0.03f));
        mesh_quad_out(m, point(o, a, LOW_D, HIGH_Y0), point(o, b, LOW_D, HIGH_Y0), point(o, b, HIGH_D, HIGH_Y0), point(o, a, HIGH_D, HIGH_Y0), point(o, a, HIGH_D, -5), WHITE);
    }
    for (int i = 0; i < blocks; i++) {
        const float a = s0 + w * i, b = a + w, g = 0.02f, mid = (a + b) / 2;
        arcade_seats(m, outline_line, o, a + g, b - g, FOOT_D, LOW_Y0, LOW_D, LOW_Y1, ROWS, n, riser, tread, seed + 7u * (unsigned int) i);
        arcade_seats(m, outline_line, o, a + g, b - g, HIGH_D, HIGH_Y0, BACK_D, HIGH_Y1, ROWS, n, riser, tread, seed + 7u * (unsigned int) i + 3);
        arcade_stairs(m, outline_line, o, a, 0.026f, FOOT_D, LOW_Y0, LOW_D, LOW_Y1, ROWS * 2, WHITE);
        arcade_stairs(m, outline_line, o, a, 0.026f, LOW_D - 0.09f, LOW_Y1, HIGH_D, HIGH_Y0, 4, WHITE);
        arcade_stairs(m, outline_line, o, a, 0.026f, HIGH_D, HIGH_Y0, BACK_D, HIGH_Y1, ROWS * 2, WHITE);
        // the door under the upper bank
        int old = mesh_set_detail(m, 1);
        const float h = 0.035f;
        mesh_quad_out(m, point(o, mid - h, LOW_D - 0.003f, LOW_Y1), point(o, mid + h, LOW_D - 0.003f, LOW_Y1), point(o, mid + h, LOW_D - 0.003f, HIGH_Y0 - 0.025f),
            point(o, mid - h, LOW_D - 0.003f, HIGH_Y0 - 0.025f), point(o, mid, 1, 0.4f), WINDOW);
        bar(m, o, mid - h - 0.012f, mid + h + 0.012f, HIGH_Y0 - 0.026f, HIGH_Y0 - 0.012f, LOW_D, LOW_D - 0.012f, 1, WHITE, WHITE);
        for (int e = -1; e <= 1; e += 2) {
            bar(m, o, mid + e * (h + 0.006f) - 0.005f, mid + e * (h + 0.006f) + 0.005f, LOW_Y1, HIGH_Y0 - 0.026f, LOW_D, LOW_D - 0.009f, 1, WHITE, WHITE);
        }
        mesh_set_detail(m, old);
    }
}

/** Tower of rubble stone with a columned loft under two tiers of red tiles and a white pole */
static void tower(mesh *m, float cx, float cz, float yaw, unsigned int seed)
{
    const int first = m->count;
    const float w = 0.5f, y = 1.27f, eaves = 1.6f;
    mesh_box(m, -w, 0, -w, w, y, w, RUBBLE, PATTERN_COLOR(PATTERN_STONE, 0xb8ae98));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 84; i++) {
        // single stones that stand out of the rubble
        const unsigned int own = seed + 7u * (unsigned int) i;
        const float a = (rnd(own, 1) - 0.5f) * 0.88f, b = 0.04f + 1.16f * rnd(own, 2), hw = 0.025f + 0.025f * rnd(own, 3), hh = 0.018f + 0.015f * rnd(own, 4), d = w + 0.004f + 0.007f * rnd(own, 5);
        const color_t c = PATTERN_COLOR(PATTERN_ROCK, color_vary(i % 3 ? 0xf4eedc : 0xccc4b0, own, 0.06f));
        switch (i & 3) {
            case 0: mesh_box(m, a - hw, b - hh, w, a + hw, b + hh, d, c, c); break;
            case 1: mesh_box(m, w, b - hh, a - hw, d, b + hh, a + hw, c, c); break;
            case 2: mesh_box(m, a - hw, b - hh, -d, a + hw, b + hh, -w, c, c); break;
            default: mesh_box(m, -d, b - hh, a - hw, -w, b + hh, a + hw, c, c); break;
        }
    }
    mesh_set_detail(m, old);
    mesh_box(m, -w - 0.012f, y - 0.01f, -w - 0.012f, w + 0.012f, y + 0.02f, w + 0.012f, PALE, PATTERN_COLOR(PATTERN_STONE, 0xb0a490));
    // the open loft: a dark room, columns all round
    mesh_box(m, -0.27f, y, -0.27f, 0.27f, eaves, 0.27f, WINDOW, WINDOW);
    for (int i = 0; i < 4; i++) {
        const float s = i & 1 ? 1 : -1, t = i & 2 ? 1 : -1;
        mesh_box(m, s * 0.27f - 0.02f, y, t * 0.27f - 0.02f, s * 0.27f + 0.02f, eaves, t * 0.27f + 0.02f, GRAY, GRAY);
    }
    for (int i = 0; i < 5; i++) {
        const float p = -0.42f + 0.21f * i;
        for (int e = -1; e <= 1; e += 2) {
            column(m, p, e * 0.42f, y + 0.02f, eaves - 0.03f, 0.032f, 0, PINK);
            if (i > 0 && i < 4) column(m, e * 0.42f, p, y + 0.02f, eaves - 0.03f, 0.032f, 0, PINK);
        }
    }
    mesh_box(m, -0.465f, eaves - 0.035f, -0.465f, 0.465f, eaves, 0.465f, WHITE, WHITE);
    roof(m, 0.94f, 0.94f, eaves, 0.2f, SHAPE_ROOF_HIP, 0.05f, WHITE, seed);
    // the small storey between the two roofs
    const float y1 = eaves + 0.07f, y2 = 1.86f;
    mesh_box(m, -0.27f, y1, -0.27f, 0.27f, y1 + 0.06f, 0.27f, WHITE, WHITE);
    mesh_box(m, -0.2f, y1 + 0.06f, -0.2f, 0.2f, y2, 0.2f, 0x3c3028, 0x3c3028);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        const float p = -0.235f + 0.1175f * i;
        for (int e = -1; e <= 1; e += 2) {
            box(m, p - 0.018f, y1 + 0.06f, e * 0.235f - 0.018f, p + 0.018f, y2, e * 0.235f + 0.018f, WHITE);
            if (i > 0 && i < 4) box(m, e * 0.235f - 0.018f, y1 + 0.06f, p - 0.018f, e * 0.235f + 0.018f, y2, p + 0.018f, WHITE);
        }
    }
    mesh_set_detail(m, old);
    mesh_box(m, -0.27f, y2 - 0.02f, -0.27f, 0.27f, y2, 0.27f, WHITE, WHITE);
    roof(m, 0.58f, 0.58f, y2, 0.15f, SHAPE_ROOF_HIP, 0.05f, WHITE, seed + 1);
    mesh_box(m, -0.065f, y2 + 0.09f, -0.065f, 0.065f, y2 + 0.165f, 0.065f, WHITE, WHITE);
    decor_beam(m, v3(0, y2 + 0.15f, 0), v3(0, 2.76f, 0), 0.013f, 0xf4f0e8);
    person_ball(m, v3(0, 2.775f, 0), 0.026f, 0.026f, 0.026f, 8, 5, 0xecc860, 0xb08830);
    settle(m, first, yaw, cx, 0, cz);
}

/** The bowed front of the starting gates, seen from the track: s runs from south to north */
static vec3 gates_line(const void *line, float s, float d)
{
    const float r = 3.2f, a = s / r;
    (void) line;
    return v3(0.36f + r - (r - d) * cosf(a), 0, MID - (r - d) * sinf(a));
}

static vec3 gates_point(float s, float d, float y)
{
    vec3 p = gates_line(0, s, d);
    p.y = y;
    return p;
}

static void starting_gates(mesh *m, unsigned int seed)
{
    const color_t wall = PATTERN_COLOR(PATTERN_STONE, 0xa8a490);
    for (int side = 0; side < 2; side++) {
        const float s0 = side ? 0.27f : -1.5f, s1 = side ? 1.5f : -0.27f;
        const int n = 6;
        const float w = (s1 - s0) / n;
        for (int i = 0; i < n; i++) {
            // stalls between columns, their doors at the back; small square windows above
            const float a = s0 + w * i, b = a + w, mid = (a + b) / 2;
            const vec3 out = gates_point(mid, 2, 0.2f), in = gates_point(mid, -2, 0.2f);
            mesh_quad_out(m, gates_point(a, -0.14f, 0), gates_point(b, -0.14f, 0), gates_point(b, -0.14f, 0.37f), gates_point(a, -0.14f, 0.37f), in, 0x2c2620);
            const vec3 p = gates_point(a, 0.005f, 0);
            const float r[] = { 0.036f, 0.036f, 0.026f, 0.023f, 0.034f }, h[] = { 0, 0.03f, 0.045f, 0.32f, 0.36f };
            shape_lathe(m, p.x, 0, p.z, r, h, 5, 8, PINK, 0);
            arcade_bar(m, gates_line, 0, a - 0.014f, a + 0.014f, 0, 0.36f, -0.14f, -0.02f, 1, wall, wall, 1);
            int old = mesh_set_detail(m, 1);
            for (int k = 0; k < 2; k++) {
                // the lattice of the two wings of a gate
                const float g0 = a + 0.016f + (w - 0.032f) * k / 2, g1 = g0 + (w - 0.032f) / 2 - 0.004f;
                for (int bar_no = 0; bar_no < 4; bar_no++) {
                    const float g = g0 + (g1 - g0) * bar_no / 3;
                    decor_beam(m, gates_point(g, -0.07f, 0.01f), gates_point(g, -0.07f, 0.26f), 0.005f, 0x8c6034);
                }
                for (int rail = 0; rail < 3; rail++) {
                    decor_beam(m, gates_point(g0, -0.07f, 0.03f + 0.11f * rail), gates_point(g1, -0.07f, 0.03f + 0.11f * rail), 0.006f, 0x7c5028);
                }
            }
            const float h2 = 0.034f;
            mesh_quad_out(m, gates_point(mid - h2, 0.004f, 0.465f), gates_point(mid + h2, 0.004f, 0.465f), gates_point(mid + h2, 0.004f, 0.535f), gates_point(mid - h2, 0.004f, 0.535f), in, WINDOW);
            arcade_bar(m, gates_line, 0, mid - h2 - 0.014f, mid + h2 + 0.014f, 0.448f, 0.466f, 0, 0.018f, 1, WHITE, WHITE, 1);
            arcade_bar(m, gates_line, 0, mid - h2 - 0.014f, mid + h2 + 0.014f, 0.534f, 0.548f, 0, 0.014f, 1, WHITE, WHITE, 1);
            // the outside: flat strips and blind windows
            arcade_bar(m, gates_line, 0, a - 0.016f, a + 0.016f, 0, 0.6f, -0.33f, -0.3f, 1, PALE, PALE, 1);
            arcade_bar(m, gates_line, 0, mid - 0.05f, mid + 0.05f, 0.1f, 0.3f, -0.309f, -0.3f, 1, 0x4c4438, PALE, 1);
            arcade_bar(m, gates_line, 0, mid - 0.06f, mid + 0.06f, 0.3f, 0.33f, -0.32f, -0.3f, 1, WHITE, WHITE, 1);
            mesh_set_detail(m, old);
            (void) out;
        }
        arcade_bar(m, gates_line, 0, s0, s1, 0, 0.37f, -0.31f, -0.14f, n, wall, wall, 1);
        arcade_bar(m, gates_line, 0, s0, s1, 0.36f, 0.6f, -0.31f, 0, n, color_vary(wall, seed, 0.03f), wall, 1);
        arcade_bar(m, gates_line, 0, s0, s1, 0.355f, 0.39f, -0.32f, 0.03f, n, PALE, WHITE, 1);
        arcade_bar(m, gates_line, 0, s0, s1, 0.6f, 0.635f, -0.345f, 0.04f, n, GRAY, PALE, 1);
        arcade_bar(m, gates_line, 0, s0, s1, 0.635f, 0.67f, -0.32f, 0.02f, n, PALE, PATTERN_COLOR(PATTERN_STONE, 0xb4ac98), 1);
    }
    // the gatehouse in the middle: a door under a bowed awning of tiles, a tiled roof on top
    const float x0 = 0.03f, x1 = 0.56f, z0 = 2.23f, z1 = 2.77f, top = 0.94f;
    const arcade_arch door = { 0.12f, 0.36f, 0.09f, 0.035f, RUBBLE, PALE, 0 };
    for (int side = 0; side < 2; side++) {
        const arcade_straight f = side ? (arcade_straight) { x0, z0, x0, z1 } : (arcade_straight) { x1, z1, x1, z0 };
        arcade_bay(m, arcade_straight_line, &f, 0, z1 - z0, 0, top, &door, 1);
        // the two wings of the door, studded
        const float x = side ? x0 + 0.075f : x1 - 0.075f, e = side ? -1 : 1;
        for (int k = 0; k < 2; k++) {
            box(m, x - 0.012f, 0, MID - 0.122f + 0.124f * k, x + 0.012f, 0.49f, MID - 0.002f + 0.124f * k, BOARDS(0x5c3c22));
            for (int r = 0; r < 3; r++) {
                box(m, x + e * 0.012f - 0.004f, 0.07f + 0.13f * r, MID - 0.115f + 0.124f * k, x + e * 0.012f + 0.004f, 0.085f + 0.13f * r, MID - 0.01f + 0.124f * k, 0x4a4440);
            }
        }
    }
    mesh_box(m, x0, 0, z0, x1, top, z0 + 0.02f, RUBBLE, PALE);
    mesh_box(m, x0, 0, z1 - 0.02f, x1, top, z1, RUBBLE, PALE);
    mesh_box(m, x0 + 0.09f, 0, z0 + 0.01f, x1 - 0.09f, 0.5f, z1 - 0.01f, 0x241e18, 0x241e18);
    mesh_box(m, x0 - 0.025f, top - 0.05f, z0 - 0.025f, x1 + 0.025f, top, z1 + 0.025f, WHITE, WHITE);
    {
        const int first = m->count;
        roof(m, x1 - x0, z1 - z0, top, 0.17f, SHAPE_ROOF_HIP, 0.06f, WHITE, seed + 4);
        settle(m, first, 0, (x0 + x1) / 2, 0, MID);
    }
    for (int k = -1; k <= 1; k += 2) {
        column(m, x1 + 0.24f, MID + k * 0.21f, 0, 0.52f, 0.03f, 0, PINK);
        box(m, x1, 0.52f, MID + k * 0.21f - 0.025f, x1 + 0.27f, 0.56f, MID + k * 0.21f + 0.025f, WHITE);
    }
    for (int i = 0; i < 8; i++) {
        // the awning bends over from side to side
        const float a = PI * i / 8, b = PI * (i + 1) / 8, h = 0.27f, rise = 0.15f, y = 0.555f;
        const vec3 under = v3(x1, 0, MID);
        const vec3 p = v3(x1, y + rise * sinf(a), MID - h * cosf(a)), q = v3(x1, y + rise * sinf(b), MID - h * cosf(b)), r = v3(x1 + 0.31f, q.y - 0.02f, q.z), s = v3(x1 + 0.31f, p.y - 0.02f, p.z);
        mesh_quad_out(m, p, q, r, s, under, TILED(TILE));
        mesh_quad_out(m, v3(p.x, p.y - 0.018f, p.z), v3(q.x, q.y - 0.018f, q.z), v3(r.x, r.y - 0.018f, r.z), v3(s.x, s.y - 0.018f, s.z), v3(x1, 5, MID), TIMBER(0x7c5430));
        mesh_quad_out(m, s, r, v3(r.x, r.y - 0.02f, r.z), v3(s.x, s.y - 0.02f, s.z), v3(-9, 0.5f, MID), 0xb85430);
        mesh_quad_out(m, v3(s.x - 0.03f, s.y - 0.02f, s.z), v3(r.x - 0.03f, r.y - 0.02f, r.z), v3(r.x - 0.03f, y, r.z), v3(s.x - 0.03f, y, s.z), v3(-9, 0.5f, MID), PALE);
    }
}

/** The emperor's box on the north stand: a base of rubble, columns, a tiled roof, purple cloth */
static void emperors_box(mesh *m, unsigned int seed)
{
    const int first = m->count;
    const float w = 0.6f, l = 0.3f, floor = 0.56f, eaves = 0.94f;
    mesh_box(m, -w, 0, -l, w, floor - 0.03f, l, RUBBLE, PALE);
    mesh_box(m, -w - 0.02f, floor - 0.035f, -l - 0.02f, w + 0.02f, floor, l + 0.02f, WHITE, PATTERN_COLOR(PATTERN_MARBLE, 0xe8dcc8));
    for (int i = 0; i < 6; i++) {
        column(m, -0.55f + 0.22f * i, 0.26f, floor, eaves - 0.03f, 0.027f, 0, PINK);
    }
    for (int e = -1; e <= 1; e += 2) {
        for (int i = 0; i < 2; i++) column(m, e * 0.55f, 0.04f - 0.22f * i, floor, eaves - 0.03f, 0.027f, 0, PINK);
    }
    mesh_box(m, -w, floor, -l, w, eaves, -l + 0.04f, PATTERN_COLOR(PATTERN_PLASTER, 0xa04838), PALE);
    mesh_box(m, -w, eaves - 0.04f, -l, w, eaves, l, WHITE, WHITE);
    {
        const int start = m->count;
        roof(m, 2 * l, 2 * w, eaves, 0.17f, SHAPE_ROOF_GABLE_Z, 0.06f, WHITE, seed);
        settle(m, start, PI / 2, 0, 0, 0);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        // cloth over the rail between the columns
        const float a = -0.53f + 0.22f * i, b = a + 0.18f;
        person_drape(m, v3(a, floor + 0.14f, 0.285f), v3(b, floor + 0.14f, 0.285f), v3(a, floor - 0.02f, 0.33f), v3(b, floor - 0.02f, 0.33f), 3, v3(0, 0, 0.008f), 0, 0xa02838, 0xe8c050);
        decor_beam(m, v3(a - 0.02f, floor + 0.145f, 0.28f), v3(b + 0.02f, floor + 0.145f, 0.28f), 0.008f, 0xd8b048);
    }
    // the emperor's seat and two more
    for (int i = -1; i <= 1; i++) {
        const float x = i * 0.26f, h = i ? 0.1f : 0.14f;
        box(m, x - 0.05f, floor, -0.08f, x + 0.05f, floor + h, 0.03f, i ? TIMBER(0x8c5c30) : 0xe0b84c);
        box(m, x - 0.05f, floor, -0.1f, x + 0.05f, floor + h * 2.3f, -0.08f, i ? TIMBER(0x8c5c30) : 0xe0b84c);
        box(m, x - 0.045f, floor + h, -0.075f, x + 0.045f, floor + h + 0.015f, 0.03f, 0x9c2c34);
    }
    mesh_set_detail(m, old);
    settle(m, first, 0, 3.53f, 0, 0.8f);
}

/** The judges' stand on the south side of the track */
static void judges_stand(mesh *m, unsigned int seed)
{
    const int first = m->count;
    const float w = 0.4f, l = 0.15f, floor = 0.2f, eaves = 0.5f;
    mesh_box(m, -w, 0, -l, w, floor, l, RUBBLE, BOARDS(0xb08850));
    for (int i = 0; i < 4; i++) {
        for (int e = -1; e <= 1; e += 2) column(m, -0.36f + 0.24f * i, e * 0.12f, floor, eaves - 0.02f, 0.02f, 0, PINK);
    }
    mesh_box(m, -w, eaves - 0.03f, -l, w, eaves, l, WHITE, WHITE);
    {
        const int start = m->count;
        roof(m, 2 * l, 2 * w, eaves, 0.14f, SHAPE_ROOF_GABLE_Z, 0.05f, WHITE, seed);
        settle(m, start, PI / 2, 0, 0, 0);
    }
    int old = mesh_set_detail(m, 1);
    box(m, -0.2f, floor, -0.06f, 0.2f, floor + 0.1f, 0, TIMBER(0x8c5c30));
    for (int i = 0; i < 3; i++) {
        // the palm and the crowns for the winner lie ready
        person_ball(m, v3(-0.12f + 0.12f * i, floor + 0.112f, -0.03f), 0.022f, 0.011f, 0.022f, 7, 3, i == 1 ? 0xe8c050 : 0x4c8434, 0x3c6428);
    }
    for (int k = 0; k < 4; k++) box(m, -w - 0.06f - 0.05f * k, 0, -0.08f, -w - 0.05f * k, floor - 0.05f * (k + 1) + 0.01f, 0.08f, PALE);
    mesh_set_detail(m, old);
    settle(m, first, 0, 4.42f, 0, 3.86f);
}

/** Long white block on the spina from x0 to x1, on courses of masonry */
static void block(mesh *m, float x0, float x1, float z0, float z1, float h)
{
    mesh_box(m, x0 - 0.025f, 0, z0 - 0.025f, x1 + 0.025f, 0.03f, z1 + 0.025f, GRAY, PALE);
    mesh_box(m, x0, 0.03f, z0, x1, h - 0.045f, z1, MASONRY(0xc4c0ac), WHITE);
    mesh_box(m, x0 - 0.018f, h - 0.045f, z0 - 0.018f, x1 + 0.018f, h, z1 + 0.018f, PALE, WHITE);
}

/** Half round block at an end of the spina: dir -1 rounds to the west */
static void turning_post(mesh *m, float x, float dir)
{
    const float r = 0.29f, h = 0.23f;
    const arcade_oval o = { x, 2.53f, r, r };
    const float a0 = dir < 0 ? PI / 2 : -PI / 2, a1 = a0 + PI;
    const vec3 c = v3(x, 0, 2.53f);
    for (int i = 0; i < 12; i++) {
        const float a = a0 + PI * i / 12, b = a0 + PI * (i + 1) / 12;
        const vec3 p = arcade_oval_line(&o, a, 0.02f), q = arcade_oval_line(&o, b, 0.02f);
        mesh_tri_out(m, v3(p.x, h, p.z), v3(q.x, h, q.z), v3(c.x, h, c.z), v3(c.x, -5, c.z), WHITE);
    }
    arcade_bar(m, arcade_oval_line, &o, a0, a1, 0, 0.03f, -0.05f, 0.03f, 12, GRAY, PALE, 1);
    arcade_wall(m, arcade_oval_line, &o, a0, a1, 0.03f, h - 0.04f, 0, 12, MASONRY(0xc4c0ac));
    arcade_bar(m, arcade_oval_line, &o, a0, a1, h - 0.045f, h - 0.0005f, -0.05f, 0.02f, 12, PALE, WHITE, 1);
    const float e = x - dir * 0.03f;
    mesh_box(m, fminf(e, x), 0, 2.53f - r - 0.015f, fmaxf(e, x), h, 2.53f + r + 0.015f, MASONRY(0xc4c0ac), WHITE);
    // the three gilded cones
    const float cx = x + dir * 0.08f;
    for (int i = 0; i < 3; i++) {
        const float a = 2 * PI * i / 3 + 0.5f, px = cx + 0.09f * cosf(a), pz = 2.53f + 0.09f * sinf(a);
        const float r1[] = { 0.056f, 0.056f, 0.05f, 0.052f, 0.043f, 0.045f, 0.033f, 0.034f, 0.024f }, h1[] = { 0, 0.1f, 0.115f, 0.24f, 0.26f, 0.38f, 0.4f, 0.52f, 0.56f };
        static const color_t RING[4] = { 0xb05c34, 0xb8a458, 0xa89c50, 0xb4683c };
        for (int k = 0; k < 4; k++) {
            const float low[2] = { r1[2 * k], r1[2 * k + 1] }, ly[2] = { h1[2 * k], h1[2 * k + 1] }, up[2] = { r1[2 * k + 1], r1[2 * k + 2] }, uy[2] = { h1[2 * k + 1], h1[2 * k + 2] };
            shape_lathe(m, px, h, pz, low, ly, 2, 9, RING[k], 0);
            shape_lathe(m, px, h, pz, up, uy, 2, 9, 0xd8b048, 0);
        }
        person_ball(m, v3(px, h + 0.585f, pz), 0.03f, 0.036f, 0.03f, 9, 6, 0xf0d850, 0xc89c30);
    }
}

/** A cresset on a tall dark stand, always burning */
static void cresset(mesh *m, float x, float y)
{
    const float z = 2.53f;
    mesh_box(m, x - 0.09f, y, z - 0.09f, x + 0.09f, y + 0.04f, z + 0.09f, WHITE, WHITE);
    const float r[] = { 0.075f, 0.07f, 0.034f, 0.028f, 0.03f, 0.06f, 0.115f, 0.12f, 0.095f, 0 }, h[] = { 0.04f, 0.065f, 0.09f, 0.3f, 0.58f, 0.62f, 0.67f, 0.71f, 0.7f, 0.68f };
    shape_lathe(m, x, y, z, r, h, 10, 12, 0x5c5040, 0);
    for (int i = 0; i < 5; i++) {
        const float a = 2 * PI * i / 5, p = i ? 0.05f : 0;
        person_ball(m, v3(x + p * cosf(a), y + 0.77f + (i ? 0 : 0.06f), z + p * sinf(a)), i ? 0.045f : 0.05f, i ? 0.085f : 0.15f, i ? 0.045f : 0.05f, 7, 5, i & 1 ? 0xf2b443 : 0xf2c04a, FIRE);
    }
}

/** The tall obelisk of red granite with a gilded tip, signs cut into its sides */
static void obelisk(mesh *m, float x, float y, unsigned int seed)
{
    const float z = 2.53f;
    const color_t granite = PATTERN_COLOR(PATTERN_ROCK, 0xf0c8b4);
    mesh_box(m, x - 0.19f, y, z - 0.19f, x + 0.19f, y + 0.04f, z + 0.19f, PALE, WHITE);
    mesh_box(m, x - 0.155f, y + 0.04f, z - 0.155f, x + 0.155f, y + 0.24f, z + 0.155f, granite, color_scale(granite, 1.1f));
    mesh_box(m, x - 0.17f, y + 0.215f, z - 0.17f, x + 0.17f, y + 0.25f, z + 0.17f, WHITE, WHITE);
    const float y0 = y + 0.25f, y1 = y + 2.0f, w0 = 0.125f, w1 = 0.09f, tip = y + 2.24f;
    static const float X[5] = { -1, 1, 1, -1, -1 }, Z[5] = { 1, 1, -1, -1, 1 };
    const vec3 middle = v3(x, 1, z);
    for (int i = 0; i < 4; i++) {
        const vec3 a = v3(x + X[i] * w0, y0, z + Z[i] * w0), b = v3(x + X[i + 1] * w0, y0, z + Z[i + 1] * w0);
        const vec3 c = v3(x + X[i + 1] * w1, y1, z + Z[i + 1] * w1), d = v3(x + X[i] * w1, y1, z + Z[i] * w1);
        mesh_quad_out(m, a, b, c, d, middle, granite);
        mesh_tri_out(m, d, c, v3(x, tip, z), v3(x, y1 - 1, z), 0xf4dc90);
        int old = mesh_set_detail(m, 1);
        const float nx = (X[i] + X[i + 1]) / 2, nz = (Z[i] + Z[i + 1]) / 2;
        for (int row = 0; row < 15; row++) {
            // a column of signs
            const float t = (row + 0.7f) / 15.6f, w = (w0 + (w1 - w0) * t), h = y0 + (y1 - y0) * t;
            for (int k = 0; k < 2; k++) {
                const unsigned int own = seed + (unsigned int) (i * 64 + row * 2 + k);
                const float s = (k ? 0.36f : -0.36f) * w, hw = (0.12f + 0.16f * rnd(own, 1)) * w, hh = 0.012f + 0.024f * rnd(own, 2), out = w + 0.0025f;
                const vec3 mid = v3(x + nx * out + nz * s, h, z + nz * out + nx * s);
                mesh_quad_out(m, v3(mid.x - nz * hw, h - hh, mid.z - nx * hw), v3(mid.x + nz * hw, h - hh, mid.z + nx * hw), v3(mid.x + nz * hw, h + hh, mid.z + nx * hw),
                    v3(mid.x - nz * hw, h + hh, mid.z - nx * hw), middle, 0xa87460);
            }
        }
        mesh_set_detail(m, old);
    }
}

/** The way through the curve: a door outside, a flat roof over the passage, a tiled front on the track */
static void victors_gate(mesh *m, const outline *o, unsigned int seed)
{
    const float s0 = CURVE_LENGTH / 2 - CURVE_LENGTH / 26, s1 = CURVE_LENGTH / 2 + CURVE_LENGTH / 26, mid = CURVE_LENGTH / 2;
    const color_t wall = PATTERN_COLOR(PATTERN_STONE, 0xb0ac98);
    const arcade_arch arch = { 0.13f, 0.34f, 0.2f, 0.032f, wall, PALE, 0 };
    arcade_bay(m, outline_line, o, s0, s1, 0.02f, FRIEZE_Y, &arch, 1);
    arcade_wall(m, outline_line, o, s0, s1, FRIEZE_Y, BAND_Y, 0, 2, wall);
    for (int k = 0; k < 2; k++) {
        const float s = k ? s1 : s0;
        bar(m, o, s - 0.045f, s + 0.045f, 0, TOP_Y + 0.03f, -0.2f, 0.12f, 1, PALE, WHITE);
        bar(m, o, s - 0.06f, s + 0.06f, 0, 0.07f, -0.2f, 0.135f, 1, GRAY, WHITE);
        bar(m, o, s - 0.055f, s + 0.055f, TOP_Y + 0.03f, TOP_Y + 0.07f, -0.21f, 0.13f, 1, WHITE, WHITE);
    }
    bar(m, o, s0, s1, FRIEZE_Y - 0.04f, FRIEZE_Y, -0.05f, 0.05f, 1, PALE, WHITE);
    bar(m, o, s0, s1, BAND_Y, TOP_Y, -0.21f, 0.02f, 1, WHITE, WHITE);
    bar(m, o, s0, s1, 0, 0.021f, -0.4f, 0.2f, 1, GRAY, PATTERN_COLOR(PATTERN_PAVING, 0x9c9488));
    bar(m, o, s0, s1, FRIEZE_Y - 0.02f, BAND_Y, -0.2f, -0.02f, 2, GRAY, PALE);
    medallion(m, o, mid, 0.745f, 0.085f);
    for (int k = 0; k < 2; k++) {
        // the door stands ajar
        const float e = k ? 1 : -1;
        const vec3 a = point(o, mid + e * 0.128f, -0.16f, 0.02f), b = point(o, mid + e * 0.05f, -0.26f, 0.02f);
        decor_board(m, v3(a.x, 0.24f, a.z), v3(b.x, 0.24f, b.z), 0.024f, 0.43f, BOARDS(0x6c4426));
    }
    // the passage under the seats, open to the track
    const float x1 = o->cx + R - 0.15f, x0 = x1 - 0.98f, z0 = 2.2f, z1 = 2.8f, h = 0.6f;
    mesh_box(m, x0, 0, z0, x1, h, z0 + 0.1f, RUBBLE, PALE);
    mesh_box(m, x0, 0, z1 - 0.1f, x1, h, z1, RUBBLE, PALE);
    mesh_box(m, x0, h - 0.08f, z0, x1, h, z1, RUBBLE, PATTERN_COLOR(PATTERN_ROCK, 0xf0ecd8));
    mesh_box(m, x0 + 0.02f, h, z0, x1, h + 0.05f, z0 + 0.04f, PALE, WHITE);
    mesh_box(m, x0 + 0.02f, h, z1 - 0.04f, x1, h + 0.05f, z1, PALE, WHITE);
    mesh_flat(m, x0 - 0.1f, z0 + 0.1f, x1 + 0.1f, z1 - 0.1f, 0.024f, EARTH);
    for (int k = -1; k <= 1; k += 2) column(m, x0 - 0.09f, MID + k * 0.24f, 0, h - 0.06f, 0.034f, 0, PINK);
    mesh_box(m, x0 - 0.13f, h - 0.06f, z0 - 0.02f, x0, h, z1 + 0.02f, WHITE, WHITE);
    {
        const int first = m->count;
        roof(m, 0.62f, 0.16f, h, 0.17f, SHAPE_ROOF_GABLE_Z, 0.03f, WHITE, seed);
        settle(m, first, PI / 2, x0 - 0.05f, 0, MID);
    }
}

void models_hippodrome(mesh *m, int part, unsigned int seed)
{
    const outline o = { 12.65f - 5 * part };
    const float curve = o.cx, from = part == 0 ? 1.06f : 0, to = part == 2 ? curve : 5;
    // cobbles round the walls, the raked earth of the track
    const color_t cobbles = COBBLES(0xd0c4a8);
    mesh_flat(m, 0, 0, to, 1.0f, 0.004f, cobbles);
    mesh_flat(m, 0, 4.0f, to, 5, 0.004f, cobbles);
    if (part == 0) mesh_flat(m, 0, 1.0f, 0.5f, 4.0f, 0.004f, cobbles);
    if (part == 2) mesh_flat(m, to, 0, 5, 5, 0.004f, cobbles);
    // in small pieces: from afar the light is taken at their corners, and those at the edges lie in the dark under the seats
    for (int i = 0; i < 12; i++) {
        const float x0 = part == 0 ? 0.3f : 0, a = x0 + (to - x0) * i / 12, b = x0 + (to - x0) * (i + 1) / 12;
        for (int k = 0; k < 10; k++) {
            mesh_flat(m, a, 0.95f + 0.31f * k, b, 0.95f + 0.31f * (k + 1), 0.012f, EARTH);
        }
    }
    if (part == 2) {
        const arcade_oval t = { curve, MID, 1.45f, 1.45f };
        for (int i = 0; i < 20; i++) {
            const float a0 = PI * i / 20 - PI / 2, a1 = PI * (i + 1) / 20 - PI / 2;
            for (int k = 0; k < 5; k++) {
                const float r0 = -0.29f * k, r1 = -0.29f * (k + 1);
                const vec3 p = arcade_oval_line(&t, a0, r0), q = arcade_oval_line(&t, a1, r0), u = arcade_oval_line(&t, a1, r1), v = arcade_oval_line(&t, a0, r1);
                mesh_quad_out(m, v3(p.x, 0.012f, p.z), v3(q.x, 0.012f, q.z), v3(u.x, 0.012f, u.z), v3(v.x, 0.012f, v.z), v3(curve, -5, MID), EARTH);
            }
        }
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 110; i++) {
        // darker and lighter earth, drawn out along the track
        const unsigned int own = seed + 23u * (unsigned int) (i + part * 200);
        const float w = 0.06f + 0.14f * rnd(own, 1), l = 0.02f + 0.035f * rnd(own, 2);
        const float x = from + 0.25f + (to - from - 0.5f) * rnd(own, 3), z = 1.28f + 2.44f * rnd(own, 4);
        static const color_t TONE[4] = { 0xd0a878, 0xe8c898, 0xc8a070, 0xe4c090 };
        if (z > 2.1f && z < 2.95f) continue;
        patch(m, x, 0.0145f + 0.00012f * i, z, w, l, 8, SANDY(TONE[i & 3]), own);
    }
    mesh_set_detail(m, old);
    // the two stands
    const float pitch = 5.0f / 19;
    const int bays = (int) ((to - from) / pitch + 0.5f);
    const int blocks = part == 2 ? 2 : 3;
    facade(m, &o, from - curve, to - curve, bays, 0, seed);
    facade(m, &o, CURVE_LENGTH + curve - to, CURVE_LENGTH + curve - from, bays, 0, seed + 300);
    banks(m, &o, from - curve, to - curve, blocks, 3, seed + 40);
    banks(m, &o, CURVE_LENGTH + curve - to, CURVE_LENGTH + curve - from, blocks, 3, seed + 80);
    // the spina, in blocks with gaps between them
    const float z0 = 2.22f, z1 = 2.84f, h = 0.2f;
    if (part == 0) {
        for (int side = 0; side < 2; side++) {
            tower(m, 0.56f, side ? 4.34f : 0.66f, side ? PI : 0, seed + 60u * (unsigned int) side);
        }
        starting_gates(m, seed);
        emperors_box(m, seed);
        turning_post(m, 4.31f, -1);
        block(m, 4.58f, 5.0f, z0, z1, h);
    } else if (part == 1) {
        block(m, 0, 2.62f, z0, z1, h);
        cresset(m, 0.85f, h);
        block(m, 2.86f, 3.44f, 2.24f, 2.82f, 0.24f);
        obelisk(m, 3.15f, 0.24f, seed);
        block(m, 3.7f, 5.0f, z0, z1, h);
        judges_stand(m, seed);
    } else {
        block(m, 0, 1.7f, z0, z1, h);
        cresset(m, 0.38f, h);
        turning_post(m, 1.96f, 1);
        // the curve: thirteen bays on either side of the victors' gate
        const float gate = CURVE_LENGTH / 26;
        facade(m, &o, 0, CURVE_LENGTH / 2 - gate, 12, 1, seed + 600);
        facade(m, &o, CURVE_LENGTH / 2 + gate, CURVE_LENGTH, 12, 1, seed + 900);
        banks(m, &o, 0, CURVE_LENGTH / 2 - 0.45f, 2, 6, seed + 120);
        banks(m, &o, CURVE_LENGTH / 2 + 0.45f, CURVE_LENGTH, 2, 6, seed + 160);
        victors_gate(m, &o, seed);
    }
}

/** The people on the stands of one part during a race; a wave of raised arms runs along them */
void models_hippodrome_moving(mesh *m, int part, float t)
{
    const outline o = { 12.65f - 5 * part };
    const float curve = o.cx, from = part == 0 ? 1.1f : 0, to = part == 2 ? curve : 5;
    for (int bank = 0; bank < 2; bank++) {
        const float d0 = bank ? HIGH_D : FOOT_D, d1 = bank ? BACK_D : LOW_D, y0 = bank ? HIGH_Y0 : LOW_Y0, y1 = bank ? HIGH_Y1 : LOW_Y1;
        const unsigned int own = 61u + (unsigned int) (bank * 7 + part * 31);
        float runs[4][2] = { { from - curve, to - curve }, { CURVE_LENGTH + curve - to, CURVE_LENGTH + curve - from }, { 0, CURVE_LENGTH / 2 - 0.5f }, { CURVE_LENGTH / 2 + 0.5f, CURVE_LENGTH } };
        for (int i = 0; i < (part == 2 ? 4 : 2); i++) {
            if (part == 0 && i == 1) {
                // the emperor's box stands here
                arcade_crowd(m, outline_line, &o, runs[1][0], CURVE_LENGTH + curve - 4.2f, 1, d0, y0, d1, y1, ROWS, 0.17f, 0.15f, 0.5f, t, own + 3);
                arcade_crowd(m, outline_line, &o, CURVE_LENGTH + curve - 2.86f, runs[1][1], 1, d0, y0, d1, y1, ROWS, 0.17f, 0.15f, 0.5f, t, own + 4);
                continue;
            }
            arcade_crowd(m, outline_line, &o, runs[i][0], runs[i][1], 1, d0, y0, d1, y1, ROWS, 0.17f, 0.15f, 0.42f, t, own + (unsigned int) i);
        }
    }
}
