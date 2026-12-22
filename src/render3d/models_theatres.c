// Theatre and amphitheatre, from the game's pictures

#include "models_arcades.h"
#include "models_sacred.h"

#define PI ((float) M_PI)

#define CREAM PATTERN_COLOR(PATTERN_STONE, 0xf0e6c8)
#define PALE PATTERN_COLOR(PATTERN_STONE, 0xd4c8a8)
#define DULL PATTERN_COLOR(PATTERN_STONE, 0xa89c80)
#define SHAFT 0xc09070             // the reddish brown columns of both stages
#define HANGING 0xb81c14
#define HOLLOW 0x201812

/** Column of the stage: a red-brown shaft in two drums between pale rings */
static void stage_column(mesh *m, float x, float z, float y0, float y1, float r, unsigned int seed)
{
    const float h = y1 - y0;
    const color_t c = color_vary(SHAFT, seed, 0.05f);
    const float pr[] = { r * 1.5f, r * 1.5f, r * 1.1f, r, r * 0.96f, r * 1.12f, r * 0.96f, r * 0.9f, r * 1.05f, r * 1.4f };
    const float ph[] = { 0, h * 0.05f, h * 0.09f, h * 0.13f, h * 0.42f, h * 0.46f, h * 0.5f, h * 0.84f, h * 0.88f, h * 0.95f };
    shape_lathe(m, x, y0, z, pr, ph, 10, 9, c, 0);
    mesh_box_c(m, x, z, r * 1.45f, r * 1.45f, y0 + h * 0.94f, y1, color_scale(CREAM, 0.88f), CREAM);
    mesh_box_c(m, x, z, r * 1.6f, r * 1.6f, y0, y0 + h * 0.035f, color_scale(CREAM, 0.85f), CREAM);
}

/** Slab with a thinner moulding under it */
static void ledge(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1)
{
    const float h = y1 - y0, o = 0.014f;
    mesh_box(m, x0, y0, z0, x1, y0 + h * 0.45f, z1, color_scale(PALE, 0.8f), PALE);
    mesh_box(m, x0 - o, y0 + h * 0.45f, z0 - o, x1 + o, y1, z1 + o, color_scale(CREAM, 0.94f), CREAM);
}

/** Cloth hanging in folds before a wall that looks to +z */
static void hanging(mesh *m, float x0, float x1, float y0, float y1, float z, color_t c)
{
    person_drape(m, v3(x0, y1, z), v3(x1, y1, z), v3(x0, y0, z), v3(x1, y0, z), 3, v3(0, 0, 0.01f), 0, c, color_scale(c, 1.2f));
}

/** Window or door in a straight wall: a bay with a real recess */
static void wall_arch(mesh *m, const arcade_straight *w, float s, float half, float y0, float spring, float y1, float width, color_t wall, color_t trim)
{
    const arcade_arch a = { half, spring, 0.05f, 0.022f, wall, trim, HOLLOW };
    arcade_bay(m, arcade_straight_line, w, s - width / 2, s + width / 2, y0, y1, &a, 1);
}

// ---------------------------------------------------------------------------------------------
// Theatre: a horseshoe of seats that opens to the stage building in the north

#define SEATS_Z 0.39f
#define RIM_Y 0.44f
#define STAGE_Y 0.12f
#define SEAT_ROWS 9

static const arcade_horseshoe CAVEA = { 1, 1, 0.72f, SEATS_Z };

static void theatre_bowl(mesh *m, unsigned int seed)
{
    const float len = arcade_horseshoe_length(&CAVEA), side = CAVEA.cz - CAVEA.z0, r = CAVEA.r;
    const color_t wall = color_vary(DULL, seed, 0.03f);
    const float foot = 0.075f;
    // the plot: a pale kerb round it, grey paving in its corners
    mesh_box(m, 0.02f, 0, 0.02f, 1.98f, 0.014f, 1.98f, color_scale(CREAM, 0.8f), CREAM);
    mesh_flat(m, 0.055f, 0.055f, 1.945f, 1.945f, 0.017f, COBBLES(0xb0a898));
    // round the wall: kerb, a path of small stones, three worn steps
    static const float RING[5][4] = { { 0.95f, 0.985f, 0.026f, 1 }, { 0.84f, 0.95f, 0.021f, 0 }, { 0.8f, 0.85f, 0.036f, 1 }, { 0.765f, 0.81f, 0.055f, 1 }, { 0.7f, 0.77f, 0.075f, 1 } };
    for (int k = 0; k < 5; k++) {
        const color_t c = RING[k][3] > 0 ? CREAM : COBBLES(0xa08c68);
        arcade_bar(m, arcade_horseshoe_line, &CAVEA, -0.3f, len + 0.3f, 0, RING[k][2], RING[k][0] - r - (k > 1 ? 0.03f : 0), RING[k][1] - r, 30, k > 1 ? 0x7c6c50 : color_scale(CREAM, 0.8f), c, 1);
    }
    int old = mesh_set_detail(m, 1);
    for (int k = 2; k < 5; k++) {
        // joints in the steps
        for (int i = 0; i < 26; i++) {
            const float s = len * (i + 0.5f * (k & 1) + 0.2f) / 26;
            arcade_bar(m, arcade_horseshoe_line, &CAVEA, s, s + 0.006f, RING[k][2] - 0.01f, RING[k][2] + 0.001f, RING[k][0] - r, RING[k][1] - r + 0.0015f, 1, 0x8c7c5c, 0x9c8c68, 0);
        }
    }
    mesh_set_detail(m, old);
    // the outer wall: an arch in each bay, a flat pilaster between two
    float at[10];
    const float arc = PI * r, bend = 0.2f;
    at[0] = 0;
    at[1] = side * 0.62f;
    for (int i = 0; i < 6; i++) at[2 + i] = side + bend * 0.5f + (arc - bend) * i / 5;
    at[8] = len - side * 0.62f;
    at[9] = len;
    for (int i = 0; i < 9; i++) {
        const float w = at[i + 1] - at[i];
        const arcade_arch a = { fminf(0.105f, w * 0.31f), foot + 0.15f, 0.13f, 0.028f, wall, PATTERN_COLOR(PATTERN_STONE, 0xb8ac98), HOLLOW };
        arcade_bay(m, arcade_horseshoe_line, &CAVEA, at[i], at[i + 1], foot, RIM_Y - 0.02f, &a, 2);
        // the floor of the passage
        arcade_bar(m, arcade_horseshoe_line, &CAVEA, at[i] + 0.04f, at[i + 1] - 0.04f, 0.02f, foot + 0.004f, -0.13f, 0.0f, 2, 0x9c8c68, SANDY(0xc8b890), 0);
        arcade_bar(m, arcade_horseshoe_line, &CAVEA, at[i] - (i ? 0.022f : 0), at[i] + 0.022f, foot, RIM_Y - 0.03f, -0.01f, 0.014f, 1, color_scale(wall, 1.1f), wall, 1);
    }
    arcade_bar(m, arcade_horseshoe_line, &CAVEA, len - 0.022f, len, foot, RIM_Y - 0.03f, -0.01f, 0.014f, 1, color_scale(wall, 1.1f), wall, 1);
    // the rim: a moulding, a broad pale coping
    arcade_bar(m, arcade_horseshoe_line, &CAVEA, -0.02f, len + 0.02f, RIM_Y - 0.035f, RIM_Y, -0.04f, 0.022f, 30, color_scale(PALE, 0.85f), PALE, 1);
    arcade_bar(m, arcade_horseshoe_line, &CAVEA, -0.02f, len + 0.02f, RIM_Y, RIM_Y + 0.028f, -0.06f, 0.036f, 30, CREAM, CREAM, 1);
    // the seats of dark slate, stairs between the blocks
    const float d0 = 0.27f - r, d1 = 0.665f - r, y0 = STAGE_Y - 0.01f, y1 = RIM_Y;
    arcade_seats(m, arcade_horseshoe_line, &CAVEA, 0.02f, len - 0.02f, d0, y0, d1, y1, SEAT_ROWS, 30, PATTERN_COLOR(PATTERN_STONE, 0x3c464c), PATTERN_COLOR(PATTERN_STONE, 0x7c8c94), seed + 5);
    for (int i = 1; i < 6; i++) {
        arcade_stairs(m, arcade_horseshoe_line, &CAVEA, len * i / 6, 0.017f, d0, y0, d1, y1, SEAT_ROWS * 2, PATTERN_COLOR(PATTERN_STONE, 0x8c9494));
    }
    // the kerb of the orchestra and the sloping walls at both ends
    arcade_bar(m, arcade_horseshoe_line, &CAVEA, -0.01f, len + 0.01f, 0.03f, STAGE_Y + 0.02f, 0.245f - r, 0.274f - r, 24, color_scale(CREAM, 0.85f), CREAM, 1);
    for (int e = 0; e < 2; e++) {
        const float sx = e ? 1 : -1, z0 = SEATS_Z - 0.022f, z1 = SEATS_Z + 0.022f;
        const vec3 a = v3(1 + sx * 0.26f, STAGE_Y + 0.025f, z0), b = v3(1 + sx * 0.68f, RIM_Y + 0.035f, z0);
        const vec3 in = v3(1 + sx * 0.5f, 0.1f, SEATS_Z);
        for (int f = 0; f < 2; f++) {
            const float z = f ? z1 : z0;
            mesh_quad_out(m, v3(a.x, 0.02f, z), v3(b.x, 0.02f, z), v3(b.x, b.y, z), v3(a.x, a.y, z), in, PALE);
        }
        mesh_quad_out(m, v3(a.x, a.y, z0), v3(b.x, b.y, z0), v3(b.x, b.y, z1), v3(a.x, a.y, z1), in, CREAM);
        mesh_quad_out(m, v3(a.x, 0.02f, z0), v3(a.x, 0.02f, z1), v3(a.x, a.y, z1), v3(a.x, a.y, z0), in, PALE);
    }
    // the orchestra: a floor of green and white marble
    for (int i = 0; i < 16; i++) {
        const float a = PI * i / 16, b = PI * (i + 1) / 16;
        mesh_quad_out(m, v3(1, 0.05f, 1), v3(1 + 0.25f * cosf(a), 0.05f, 1 + 0.25f * sinf(a)), v3(1 + 0.25f * cosf(b), 0.05f, 1 + 0.25f * sinf(b)), v3(1, 0.05f, 1), v3(1, -1, 1), PATTERN_COLOR(PATTERN_MARBLE, 0xb4bca0));
    }
    mesh_flat(m, 0.75f, 0.36f, 1.25f, 1, 0.05f, PATTERN_COLOR(PATTERN_MARBLE, 0xb4bca0));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        for (int k = 0; k < 6; k++) {
            const float x = 0.8f + 0.1f * i + 0.05f, z = 0.68f + 0.1f * k, q = 0.036f;
            if (hypotf(x - 1, fmaxf(0, z - 1)) > 0.2f) continue;
            mesh_quad_out(m, v3(x - q, 0.0525f, z), v3(x, 0.0525f, z + q), v3(x + q, 0.0525f, z), v3(x, 0.0525f, z - q), v3(x, -1, z), (i + k) & 1 ? PATTERN_COLOR(PATTERN_MARBLE, 0x7c9478) : PATTERN_COLOR(PATTERN_MARBLE, 0xe4e0c8));
        }
    }
    mesh_set_detail(m, old);
}

/** Gable behind the stage: an outline of scrolls and steps that rises to the middle */
static void theatre_crest(mesh *m, float z0, float z1)
{
    static const float LINE[][2] = { { 0.26f, 1.0f }, { 0.32f, 1.06f }, { 0.4f, 1.07f }, { 0.46f, 1.02f }, { 0.52f, 1.03f }, { 0.57f, 1.12f }, { 0.65f, 1.16f }, { 0.72f, 1.15f },
        { 0.76f, 1.22f }, { 0.82f, 1.28f }, { 0.9f, 1.31f }, { 1, 1.33f } };
    const int n = COUNT(LINE);
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < n - 1; i++) {
            const float xa = 1 + side * (1 - LINE[i][0]), xb = 1 + side * (1 - LINE[i + 1][0]), ya = LINE[i][1], yb = LINE[i + 1][1], y = 0.9f;
            const vec3 in = v3((xa + xb) / 2, y, (z0 + z1) / 2);
            mesh_quad_out(m, v3(xa, y, z1), v3(xb, y, z1), v3(xb, yb, z1), v3(xa, ya, z1), in, PALE);
            mesh_quad_out(m, v3(xa, y, z0), v3(xb, y, z0), v3(xb, yb, z0), v3(xa, ya, z0), in, PALE);
            // a rounded coping along the outline
            decor_beam(m, v3(xa, ya, (z0 + z1) / 2), v3(xb, yb, (z0 + z1) / 2), 0.032f, CREAM);
        }
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 3; k++) {
            // round scrolls in the shoulders
            static const float SCROLL[3][3] = { { 0.35f, 1.0f, 0.04f }, { 0.64f, 1.08f, 0.05f }, { 0.84f, 1.2f, 0.05f } };
            const float x = 1 + side * (1 - SCROLL[k][0]);
            for (int f = 0; f < 2; f++) {
                const float z = f ? z1 + 0.012f : z0 - 0.012f;
                for (int i = 0; i < 14; i++) {
                    const float a = side * 0.62f * i, b = side * 0.62f * (i + 1), ra = SCROLL[k][2] * (1 - i * 0.062f), rb = SCROLL[k][2] * (1 - (i + 1) * 0.062f);
                    decor_beam(m, v3(x + ra * cosf(a), SCROLL[k][1] + ra * sinf(a), z), v3(x + rb * cosf(b), SCROLL[k][1] + rb * sinf(b), z), 0.008f, CREAM);
                }
            }
        }
        mesh_set_detail(m, old);
    }
}

static void theatre_stage(mesh *m, unsigned int seed)
{
    const float low = 0.42f, mid = 0.47f, high = 0.92f, top = 0.97f, wall_z = 0.16f, front = 0.36f;
    const color_t wall = color_vary(PATTERN_COLOR(PATTERN_STONE, 0xb8a888), seed + 1, 0.03f);
    // the stage and its middle, that juts out into the orchestra under a golden carpet
    mesh_box(m, 0.28f, 0.02f, 0.1f, 1.72f, STAGE_Y, 0.38f, color_scale(PALE, 0.8f), BOARDS(0x9c7448));
    mesh_box(m, 0.8f, 0.02f, 0.38f, 1.2f, STAGE_Y, 0.63f, color_scale(PALE, 0.8f), BOARDS(0x9c7448));
    {
        const color_t gold = CLOTH(0xf0a428);
        mesh_box(m, 0.79f, STAGE_Y, 0.2f, 1.21f, STAGE_Y + 0.008f, 0.64f, gold, gold);
        person_drape(m, v3(0.79f, STAGE_Y + 0.006f, 0.641f), v3(1.21f, STAGE_Y + 0.006f, 0.641f), v3(0.79f, 0.062f, 0.65f), v3(1.21f, 0.062f, 0.65f), 7, v3(0, 0, 0.009f), 0, 0xe08818, 0xf8d060);
        for (int e = -1; e <= 1; e += 2) {
            person_drape(m, v3(1 + e * 0.211f, STAGE_Y + 0.006f, 0.4f), v3(1 + e * 0.211f, STAGE_Y + 0.006f, 0.64f), v3(1 + e * 0.22f, 0.07f, 0.4f), v3(1 + e * 0.22f, 0.07f, 0.65f), 4, v3(e * 0.009f, 0, 0), 0, 0xc87414, 0xf8d060);
        }
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 26; i++) {
            // its woven pattern of red and pale gold
            const unsigned int n = seed + 9u * (unsigned int) i;
            const float x = 0.82f + 0.072f * (i % 6) + 0.012f * (i / 6 % 2), z = 0.235f + 0.085f * (i / 6), q = 0.018f;
            if (z > 0.6f) continue;
            mesh_quad_out(m, v3(x - q, STAGE_Y + 0.0105f, z), v3(x, STAGE_Y + 0.0105f, z + q * 1.3f), v3(x + q, STAGE_Y + 0.0105f, z), v3(x, STAGE_Y + 0.0105f, z - q * 1.3f), v3(x, -1, z), rnd(n, 1) < 0.5f ? 0xc05818 : 0xf8d880);
        }
        mesh_set_detail(m, old);
    }
    // the building behind it
    mesh_box(m, 0.24f, 0, 0.09f, 1.76f, 0.94f, wall_z, wall, PALE);
    mesh_box(m, 0.24f, 0.9f, 0.04f, 1.76f, 0.94f, 0.09f, wall, PALE);
    mesh_box(m, 0.24f, 0, 0.036f, 0.26f, 0.9f, 0.09f, wall, PALE);
    mesh_box(m, 1.74f, 0, 0.036f, 1.76f, 0.9f, 0.09f, wall, PALE);
    for (int fl = 0; fl < 2; fl++) {
        // doors and dark niches with red hangings between the columns
        const float y0 = fl ? mid : STAGE_Y, y1 = fl ? high : low;
        static const float NICHE[5] = { 0.42f, 0.64f, 1.0f, 1.36f, 1.58f };
        for (int i = 0; i < 5; i++) {
            const float w = i == 2 ? 0.17f : 0.085f, x = NICHE[i], h = y1 - y0;
            mesh_box(m, x - w - 0.02f, y0, wall_z, x + w + 0.02f, y1 - 0.02f, wall_z + 0.012f, color_scale(PALE, 0.86f), PALE);
            mesh_quad_out(m, v3(x - w, y0 + 0.004f, wall_z + 0.014f), v3(x + w, y0 + 0.004f, wall_z + 0.014f), v3(x + w, y1 - 0.04f, wall_z + 0.014f), v3(x - w, y1 - 0.04f, wall_z + 0.014f), v3(x, y0, 0), HOLLOW);
            if (i == 2) {
                // the middle: two halves of a curtain drawn aside
                hanging(m, x - w, x - w * 0.3f, y0 + 0.02f, y1 - 0.04f, wall_z + 0.03f, HANGING);
                hanging(m, x + w * 0.3f, x + w, y0 + 0.02f, y1 - 0.04f, wall_z + 0.03f, HANGING);
            } else if (fl || i == 0 || i == 4) {
                hanging(m, x - w * 0.75f, x + w * 0.75f, y0 + h * (fl ? 0.22f : 0.3f), y1 - 0.04f, wall_z + 0.03f, i & 1 ? 0xd02418 : HANGING);
            }
        }
    }
    static const float COLUMNS[4] = { 0.53f, 0.76f, 1.24f, 1.47f };
    for (int i = 0; i < 4; i++) {
        stage_column(m, COLUMNS[i], 0.315f, STAGE_Y, low, 0.026f, seed + (unsigned int) i);
        stage_column(m, COLUMNS[i], 0.315f, mid, high, 0.026f, seed + 7u + (unsigned int) i);
        if (i == 1 || i == 2) stage_column(m, COLUMNS[i], 0.315f, top, 1.1f, 0.024f, seed + 13u + (unsigned int) i);
    }
    ledge(m, 0.46f, wall_z, 1.54f, front, low, mid);
    ledge(m, 0.46f, 0.04f, 1.54f, front, high, top);
    mesh_box(m, 0.74f, top, 0.05f, 1.26f, 1.1f, 0.2f, wall, PALE);
    mesh_quad_out(m, v3(0.8f, top + 0.01f, 0.202f), v3(1.2f, top + 0.01f, 0.202f), v3(1.2f, 1.09f, 0.202f), v3(0.8f, 1.09f, 0.202f), v3(1, 1, 0), HOLLOW);
    ledge(m, 0.71f, 0.04f, 1.29f, front, 1.1f, 1.16f);
    theatre_crest(m, 0.035f, 0.075f);
    statue_fig(m, 1, 0.12f, 1.16f, 0.34f, 0xf0ece4, POSE_ORATOR, 0, 0xf0ece4);
    // a tower at either end: pairs of columns on both floors round a core, a statue on top
    for (int e = 0; e < 2; e++) {
        const float x = e ? 1.79f : 0.21f, z = 0.22f, hx = 0.095f, hz = 0.145f;
        mesh_box_c(m, x, z, hx + 0.012f, hz + 0.012f, 0, 0.09f, color_scale(PALE, 0.82f), CREAM);
        mesh_box_c(m, x, z, hx - 0.03f, hz - 0.03f, 0.09f, 0.95f, wall, wall);
        for (int fl = 0; fl < 2; fl++) {
            const float y0 = fl ? 0.55f : 0.09f, y1 = fl ? 0.95f : 0.5f;
            for (int i = 0; i < 4; i++) {
                stage_column(m, x + (i & 1 ? 1 : -1) * (hx - 0.022f), z + (i & 2 ? 1 : -1) * (hz - 0.022f), y0, y1, 0.019f, seed + 30u + (unsigned int) i);
            }
            stage_column(m, x + (e ? 1 : -1) * (hx - 0.022f), z, y0, y1, 0.019f, seed + 40u);
        }
        mesh_box_c(m, x, z, hx, hz, 0.5f, 0.522f, color_scale(PALE, 0.82f), PALE);
        mesh_box_c(m, x, z, hx + 0.012f, hz + 0.012f, 0.522f, 0.55f, CREAM, CREAM);
        mesh_box_c(m, x, z, hx, hz, 0.94f, 0.965f, color_scale(PALE, 0.82f), PALE);
        mesh_box_c(m, x, z, hx + 0.02f, hz + 0.02f, 0.965f, 1.0f, CREAM, CREAM);
        mesh_box_c(m, x, z, 0.04f, 0.04f, 1.0f, 1.04f, PALE, CREAM);
        statue_fig(m, x, z, 1.04f, 0.21f, 0xf0ece4, e ? POSE_VICTORY : POSE_SPEAR_ONLY, 0, 0xe0dcd0);
    }
    // the side to the street, which the picture does not show: two rows of arches between flat pilasters
    {
        const arcade_straight w = { 1.76f, 0.035f, 0.24f, 0.035f };
        const float step = 1.52f / 7;
        for (int i = 0; i < 7; i++) {
            const int door = i == 3;
            wall_arch(m, &w, step * (i + 0.5f), door ? 0.075f : 0.055f, door ? 0 : 0.1f, door ? 0.26f : 0.28f, 0.47f, step, wall, CREAM);
            wall_arch(m, &w, step * (i + 0.5f), 0.045f, 0.58f, 0.72f, 0.9f, step, wall, CREAM);
            mesh_box(m, 0.24f + step * i - 0.018f, 0, 0.012f, 0.24f + step * i + 0.018f, 0.9f, 0.04f, PALE, CREAM);
        }
        mesh_box(m, 1.742f, 0, 0.012f, 1.778f, 0.9f, 0.04f, PALE, CREAM);
        mesh_box(m, 0.24f, 0.46f, 0.008f, 1.76f, 0.52f, 0.05f, color_scale(CREAM, 0.92f), CREAM);
        mesh_box(m, 0.24f, 0.52f, 0.03f, 1.76f, 0.58f, 0.05f, wall, CREAM);
        mesh_box(m, 0.23f, 0.9f, 0.002f, 1.77f, 0.95f, 0.07f, color_scale(CREAM, 0.92f), CREAM);
        // plinths, but for the door
        mesh_box(m, 0.24f, 0, 0.016f, 1 - step / 2, 0.1f, 0.05f, DULL, CREAM);
        mesh_box(m, 1 + step / 2, 0, 0.016f, 1.76f, 0.1f, 0.05f, DULL, CREAM);
    }
}

/** Small oil lamp on a bracket, d in front of a wall that looks along (nx, nz) */
static void lamp(mesh *m, float x, float y, float z, float nx, float nz)
{
    int old = mesh_set_detail(m, 1);
    const float px = x + nx * 0.05f, pz = z + nz * 0.05f;
    decor_beam(m, v3(x, y - 0.03f, z), v3(px, y - 0.012f, pz), 0.006f, 0x3c2c1c);
    person_ball(m, v3(px, y, pz), 0.02f, 0.013f, 0.02f, 7, 4, 0xa07840, 0x6a4c28);
    person_ball(m, v3(px, y + 0.022f, pz), 0.008f, 0.018f, 0.008f, 6, 4, 0xf2c04a, 0xf2b443);
    mesh_set_detail(m, old);
}

void models_theater(mesh *m, unsigned int seed)
{
    theatre_bowl(m, seed);
    theatre_stage(m, seed);
    for (int i = 0; i < 6; i++) {
        // between the arches, before the stage and at the street door
        const float s = CAVEA.cz - CAVEA.z0 + 0.1f + (PI * CAVEA.r - 0.2f) * i / 5;
        const vec3 p = arcade_horseshoe_line(&CAVEA, s, 0.014f), q = arcade_horseshoe_line(&CAVEA, s, 1.014f);
        lamp(m, p.x, 0.27f, p.z, q.x - p.x, q.z - p.z);
    }
    lamp(m, 0.76f, 0.3f, 0.35f, 0, 1);
    lamp(m, 1.24f, 0.3f, 0.35f, 0, 1);
    lamp(m, 0.89f, 0.3f, 0.02f, 0, -1);
    lamp(m, 1.11f, 0.3f, 0.02f, 0, -1);
}

/** An actor in an orange robe declaims, bows and turns before the people on the seats */
void models_theater_moving(mesh *m, float t)
{
    // stand, reach out, both arms wide, hand on the heart, bow, deep bow, up again, turn
    static const vec3 RIGHT[8] = { { 0.08f, 0.5f, 0.18f }, { 0.24f, 0.86f, 0.2f }, { 0.12f, 0.88f, 0.28f }, { 0.12f, 0.7f, 0.02f },
        { 0.14f, 0.62f, 0.02f }, { 0.12f, 0.64f, 0.04f }, { 0.1f, 1.02f, 0.18f }, { 0.2f, 0.7f, 0.22f } };
    static const vec3 LEFT[8] = { { 0.08f, 0.5f, -0.18f }, { 0.04f, 0.52f, -0.18f }, { 0.12f, 0.88f, -0.28f }, { 0.06f, 0.5f, -0.18f },
        { -0.02f, 0.56f, -0.24f }, { -0.1f, 0.6f, -0.26f }, { 0.08f, 0.6f, -0.2f }, { 0.22f, 0.8f, -0.2f } };
    static const float BOW[8] = { 0, 0.1f, -0.08f, 0.05f, 0.7f, 1.0f, -0.05f, 0 };
    static const float TURN[8] = { 0, 0.5f, 0, -0.5f, 0, 0, 0.35f, -0.35f };
    static const float WALK[8] = { 0, 0.05f, 0.03f, -0.05f, 0, 0, 0.03f, -0.03f };
    const float y = STAGE_Y + 0.008f;
    person p = person_living(PERSON_ROBE, HEAD_CURLS, 0xf08018);
    p.mantle = 0xf8d060;
    p.trim = 0xc03020;
    p.wreath = 1;
    p.hand_r = person_key(RIGHT, 8, t);
    p.hand_l = person_key(LEFT, 8, t);
    p.bend = person_key1(BOW, 8, t);
    p.twist = 0.3f * person_key1(TURN, 8, t);
    person_build(m, 1.0f + person_key1(WALK, 8, t), y, 0.43f, 0.34f, person_key1(TURN, 8, t), &p);
    // the chorus listens at either side
    for (int k = 0; k < 2; k++) {
        person c = person_living(PERSON_TOGA, HEAD_BUN, k ? 0xe8d8b0 : 0xd8b060);
        c.mantle = k ? 0x9a5a7a : 0x5a7a9a;
        c.hand_r = v3(0.14f, 0.62f + 0.03f * models_swing(t + 0.3f * k), 0.04f);
        c.hand_l = v3(0.14f, 0.58f, -0.04f);
        person_build(m, k ? 1.36f : 0.64f, STAGE_Y, 0.25f, 0.29f, k ? -0.6f : 0.6f, &c);
    }
    const float len = arcade_horseshoe_length(&CAVEA), r = CAVEA.r;
    arcade_crowd(m, arcade_horseshoe_line, &CAVEA, 0.03f, len - 0.03f, 0, 0.27f - r, STAGE_Y - 0.01f, 0.665f - r, RIM_Y, SEAT_ROWS, 0.085f, 0.105f, 0.4f, t, 19u);
}

// ---------------------------------------------------------------------------------------------
// Amphitheatre: a bowl on low arches round a raised arena, half of which is a stage; over the stage a ring on
// columns that grows out of the stage building

static const arcade_oval BOWL = { 1.39f, 1.52f, 1.22f, 1.22f };
static const arcade_oval CROWN = { 1.53f, 1.36f, 1.05f, 1.05f };   // inner edge of the ring over the stage

#define DEG(a) ((a) * PI / 180)
#define WALK_Y 0.74f               // the rim of the bowl
#define BACK_Y 0.9f                // the wall behind the seats in the north
#define FLOOR_Y 0.32f
#define PODIUM_Y 0.49f
#define BOARDS_Y 0.4f              // the stage
#define SEATS_R0 0.6f
#define SEATS_R1 1.07f
#define SEATS_A0 -47               // where the seats start and end, in degrees
#define SEATS_A1 253
#define ROWS 6
#define EAST_X 2.7f                // the straight east side, from z0 to z1
#define EAST_Z0 0.74f
#define EAST_Z1 2.02f
#define DECK_Y0 1.17f              // the ring and the roof of the stage building
#define DECK_Y1 1.25f
#define LOFT_Y 1.66f

static float bowl(float r)
{
    return r - BOWL.rx;
}

static void amphi_ground(mesh *m, unsigned int seed)
{
    mesh_box(m, 0.02f, 0, 0.02f, 2.98f, 0.016f, 2.98f, color_scale(CREAM, 0.7f), COBBLES(0xe8dcb0));
    // the worn path along the wall
    arcade_bar(m, arcade_oval_line, &BOWL, DEG(20), DEG(182), 0, 0.02f, -0.05f, 0.2f, 24, 0xa08850, SANDY(0xc8ac70), 0);
    mesh_flat(m, 2.6f, 0.4f, 2.84f, 2.12f, 0.02f, SANDY(0xc0a468));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 90; i++) {
        // loose stones on it
        const unsigned int n = seed + 11u * (unsigned int) i;
        const float a = DEG(22 + 158 * rnd(n, 1)), d = 0.05f + 0.17f * rnd(n, 2);
        const vec3 p = i % 4 ? arcade_oval_line(&BOWL, a, d) : v3(2.74f + 0.1f * rnd(n, 2), 0, 0.5f + 1.5f * rnd(n, 1));
        rock(m, p.x, 0.018f, p.z, 0.014f + 0.018f * rnd(n, 3), 0.012f + 0.014f * rnd(n, 4), ROCKY(color_vary(rnd(n, 5) < 0.5f ? 0xe0cc94 : 0xb09058, n, 0.08f)), n);
    }
    mesh_set_detail(m, old);
    // long blocks of stone to sit on along the edges
    static const float BENCH[][4] = { { 0.13f, 2.5f, 0.05f, 0.16f }, { 0.55f, 2.84f, 0.17f, 0.05f }, { 2.16f, 2.86f, 0.17f, 0.05f }, { 2.87f, 2.44f, 0.05f, 0.17f }, { 2.87f, 0.26f, 0.05f, 0.16f },
        { 0.13f, 0.5f, 0.05f, 0.16f } };
    for (int i = 0; i < COUNT(BENCH); i++) {
        const float *b = BENCH[i];
        mesh_box_c(m, b[0], b[1], b[2] - 0.01f, b[3] - 0.01f, 0.01f, 0.05f, color_scale(DULL, 0.7f), DULL);
        mesh_box_c(m, b[0], b[1], b[2], b[3], 0.05f, 0.085f, color_scale(CREAM, 0.9f), PATTERN_COLOR(PATTERN_MARBLE, 0xf8f4e8));
    }
}

/** A stretch of the bowl's outer wall: red brick arches between pale half columns, corbels under the rim */
static void amphi_arcade(mesh *m, int a0, int a1, float top, unsigned int seed)
{
    const color_t wall = color_vary(PATTERN_COLOR(PATTERN_STONE, 0xb4a888), seed, 0.03f), brick = PATTERN_COLOR(PATTERN_BRICK, 0xb07060);
    for (int a = a0; a < a1; a += 20) {
        const float s0 = DEG(a), s1 = DEG(a + 20), low = 0.44f;
        const arcade_arch arch = { 0.115f, 0.2f, 0.16f, 0.034f, color_vary(brick, seed + (unsigned int) (a + 400), 0.05f), brick, HOLLOW };
        arcade_bay(m, arcade_oval_line, &BOWL, s0, s1, 0.016f, low, &arch, 2);
        // the wall above is set back between corbels that carry the rim
        arcade_wall(m, arcade_oval_line, &BOWL, s0, s1, low, top - 0.1f, 0.012f, 3, wall);
        for (int k = 0; k < 2; k++) {
            const float c = s0 + (s1 - s0) * (k ? 0.5f : 0.02f), w = 0.044f;
            arcade_bar(m, arcade_oval_line, &BOWL, c - w, c + w, low + 0.03f, top - 0.1f, 0, 0.06f, 1, color_scale(PALE, 0.95f), CREAM, 1);
            arcade_bar(m, arcade_oval_line, &BOWL, c - w * 0.8f, c + w * 0.8f, low, low + 0.03f, 0, 0.035f, 1, color_scale(PALE, 0.85f), CREAM, 1);
        }
    }
    for (int a = a0; a <= a1; a += 20) {
        const vec3 p = arcade_oval_line(&BOWL, DEG(a), 0.035f);
        column(m, p.x, p.z, 0.016f, 0.45f, 0.032f, COL_TUSCAN, PATTERN_COLOR(PATTERN_MARBLE, 0xe0d8c4));
    }
}

/** The rim: a broad pale walk with a lip outside and a low inner kerb */
static void amphi_rim(mesh *m, float a0, float a1, float y, int n)
{
    arcade_bar(m, arcade_oval_line, &BOWL, a0, a1, y - 0.1f, y - 0.035f, bowl(1.16f), bowl(1.3f), n, color_scale(PALE, 0.9f), PALE, 1);
    arcade_bar(m, arcade_oval_line, &BOWL, a0, a1, y - 0.035f, y, bowl(SEATS_R1), bowl(1.33f), n, CREAM, CREAM, 1);
    arcade_bar(m, arcade_oval_line, &BOWL, a0, a1, y, y + 0.022f, bowl(1.12f), bowl(1.15f), n, color_scale(PALE, 0.9f), PALE, 1);
}

static void amphi_bowl(mesh *m, unsigned int seed)
{
    const color_t wall = color_vary(PATTERN_COLOR(PATTERN_STONE, 0xb4a888), seed, 0.03f);
    amphi_arcade(m, 20, 180, WALK_Y, seed + 3);
    amphi_rim(m, DEG(22), DEG(180), WALK_Y, 28);
    // the west side runs on straight to the north for a while, then the round wall goes up to the stage building
    {
        const arcade_straight w = { BOWL.cx - BOWL.rx, 0.98f, BOWL.cx - BOWL.rx, BOWL.cz };
        const arcade_arch arch = { 0.115f, 0.2f, 0.16f, 0.034f, PATTERN_COLOR(PATTERN_BRICK, 0xb07060), PATTERN_COLOR(PATTERN_BRICK, 0xb07060), HOLLOW };
        arcade_bay(m, arcade_straight_line, &w, 0.1f, 0.54f, 0.016f, 0.44f, &arch, 1);
        arcade_wall(m, arcade_straight_line, &w, 0, 0.1f, 0.016f, 0.44f, 0, 1, wall);
        arcade_wall(m, arcade_straight_line, &w, 0, 0.54f, 0.44f, WALK_Y - 0.1f, 0.012f, 1, wall);
        for (int k = 0; k < 3; k++) {
            arcade_bar(m, arcade_straight_line, &w, 0.02f + 0.2f * k, 0.11f + 0.2f * k, 0.44f, WALK_Y - 0.1f, 0, 0.06f, 1, color_scale(PALE, 0.95f), CREAM, 1);
        }
        column(m, 0.13f, 1.05f, 0.016f, 0.45f, 0.032f, COL_TUSCAN, PATTERN_COLOR(PATTERN_MARBLE, 0xe0d8c4));
        mesh_box(m, 0.09f, WALK_Y - 0.1f, 0.94f, 0.3f, WALK_Y - 0.035f, BOWL.cz, color_scale(PALE, 0.9f), PALE);
        mesh_box(m, 0.06f, WALK_Y - 0.035f, 0.9f, 0.34f, WALK_Y, BOWL.cz, CREAM, CREAM);
        mesh_box(m, 0.16f, 0, 0.93f, 0.4f, WALK_Y - 0.1f, 0.98f, wall, PALE);
        mesh_box(m, 0.3f, WALK_Y - 0.1f, 0.9f, 0.62f, WALK_Y - 0.02f, BOWL.cz, color_scale(PALE, 0.8f), PALE);
        statue_fig(m, 0.18f, 1.2f, WALK_Y, 0.38f, 0xf0ece4, POSE_VICTORY, 0, 0xe8e4dc);
    }
    {
        // higher in the north, where the ring stands on it
        const arcade_oval *o = &BOWL;
        amphi_arcade(m, 200, 240, BACK_Y, seed + 9);
        arcade_bar(m, arcade_oval_line, o, DEG(186), DEG(258), BACK_Y - 0.1f, BACK_Y - 0.03f, bowl(1.0f), bowl(1.27f), 10, color_scale(PALE, 0.9f), PALE, 1);
        arcade_bar(m, arcade_oval_line, o, DEG(185), DEG(258), BACK_Y - 0.03f, BACK_Y, bowl(0.98f), bowl(1.3f), 10, CREAM, CREAM, 1);
        arcade_wall(m, arcade_oval_line, o, DEG(186), DEG(200), 0, BACK_Y - 0.1f, 0, 3, wall);
        arcade_wall(m, arcade_oval_line, o, DEG(240), DEG(258), 0, BACK_Y - 0.1f, 0, 3, wall);
        // the grey slabs behind the last row
        for (int i = 0; i < 12; i++) {
            const float a = DEG(186 + 6 * i);
            arcade_bar(m, arcade_oval_line, o, a, a + DEG(5.6f), 0.6f, BACK_Y - 0.03f, bowl(1.03f), bowl(1.1f), 1, color_vary(PATTERN_COLOR(PATTERN_ROCK, 0xb8b4a8), seed + (unsigned int) i, 0.07f), PALE, 1);
        }
    }
    // white marble seats in blocks with dark gangways; one block in the west and one in the east is a flight of stairs
    const color_t riser = PATTERN_COLOR(PATTERN_MARBLE, 0xa8a4b0), tread = PATTERN_COLOR(PATTERN_MARBLE, 0xf0ecf0);
    const float seats_y1 = WALK_Y - 0.02f;
    for (int a = SEATS_A0; a < SEATS_A1; a += 20) {
        const float s0 = DEG(a + 0.9f), s1 = DEG(a + 19.1f);
        if (a == 173 || a == -7) {
            arcade_seats(m, arcade_oval_line, &BOWL, s0, s1, bowl(SEATS_R0), PODIUM_Y, bowl(SEATS_R1), seats_y1, ROWS * 3, 2, color_scale(PALE, 0.85f), CREAM, seed + (unsigned int) (a + 90));
        } else {
            arcade_seats(m, arcade_oval_line, &BOWL, s0, s1, bowl(SEATS_R0), PODIUM_Y, bowl(SEATS_R1), seats_y1, ROWS, 3, riser, tread, seed + (unsigned int) (a + 90));
        }
        arcade_stairs(m, arcade_oval_line, &BOWL, DEG(a), 0.016f, bowl(SEATS_R0), PODIUM_Y - 0.03f, bowl(SEATS_R1), seats_y1 - 0.03f, ROWS * 2, 0x6c6468);
    }
    // the podium of upright slabs and the sand
    for (int i = 0; i < 50; i++) {
        const float a = DEG(SEATS_A0 + 6 * i);
        arcade_bar(m, arcade_oval_line, &BOWL, a + 0.004f, a + DEG(6) - 0.004f, FLOOR_Y - 0.02f, PODIUM_Y - 0.004f, bowl(0.575f), bowl(0.61f), 1, color_vary(PATTERN_COLOR(PATTERN_STONE, 0x8c8478), seed + 60u + (unsigned int) i, 0.1f), DULL, 1);
    }
    arcade_bar(m, arcade_oval_line, &BOWL, DEG(SEATS_A0), DEG(SEATS_A1), PODIUM_Y - 0.012f, PODIUM_Y + 0.012f, bowl(0.565f), bowl(0.625f), 50, color_scale(PALE, 0.9f), PALE, 1);
    disc(m, BOWL.cx, FLOOR_Y, BOWL.cz, 0.6f, 32, SANDY(0xc0a878));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 24; i++) {
        // trodden and raked patches
        const unsigned int n = seed + 31u * (unsigned int) i;
        const float a = 2 * PI * rnd(n, 1), r = 0.46f * sqrtf(rnd(n, 2));
        static const color_t EARTH[4] = { 0xb89060, 0xa09468, 0xb08070, 0xd0b888 };
        patch(m, BOWL.cx + r * cosf(a), FLOOR_Y + 0.0025f + 0.0006f * i, BOWL.cz + r * sinf(a), 0.05f + 0.06f * rnd(n, 3), 0.04f + 0.05f * rnd(n, 4), 9, SANDY(EARTH[i & 3]), n);
    }
    mesh_set_detail(m, old);
}

/** The straight east side: a big arch and two small ones under half columns, a pale rim */
static void amphi_east(mesh *m, unsigned int seed)
{
    const color_t wall = color_vary(PATTERN_COLOR(PATTERN_STONE, 0x988c74), seed + 1, 0.03f), gray = PATTERN_COLOR(PATTERN_STONE, 0xb4b0a4);
    const arcade_straight w = { EAST_X, EAST_Z1, EAST_X, EAST_Z0 };
    const float top = WALK_Y - 0.09f;
    const arcade_arch big = { 0.2f, 0.32f, 0.3f, 0.045f, wall, gray, HOLLOW }, small = { 0.1f, 0.13f, 0.12f, 0.035f, wall, gray, HOLLOW };
    arcade_bay(m, arcade_straight_line, &w, 0.06f, 0.42f, 0.016f, 0.31f, &small, 1);
    arcade_wall(m, arcade_straight_line, &w, 0, 0.06f, 0.016f, top, 0, 1, wall);
    arcade_wall(m, arcade_straight_line, &w, 0.06f, 0.42f, 0.31f, top, 0, 1, wall);
    arcade_bay(m, arcade_straight_line, &w, 0.42f, 0.98f, 0.016f, top, &big, 1);
    arcade_bay(m, arcade_straight_line, &w, 0.98f, 1.28f, 0.016f, 0.31f, &small, 1);
    arcade_wall(m, arcade_straight_line, &w, 0.98f, 1.28f, 0.31f, top, 0, 1, wall);
    // its corner towards the round wall
    const vec3 c = arcade_oval_line(&BOWL, DEG(20), 0);
    mesh_quad_out(m, v3(EAST_X, 0, EAST_Z1), v3(c.x - 0.1f, 0, EAST_Z1), v3(c.x - 0.1f, top, EAST_Z1), v3(EAST_X, top, EAST_Z1), v3(2.5f, 0.3f, 1), wall);
    column(m, EAST_X + 0.01f, EAST_Z1 + 0.01f, 0.016f, top, 0.042f, COL_TUSCAN, PATTERN_COLOR(PATTERN_MARBLE, 0xd8d0bc));
    for (int i = 0; i < 2; i++) {
        // a half column with a round foot over each small arch
        const float z = i ? 0.9f : 1.78f, h = i ? top + 0.02f : top;
        mesh_box(m, EAST_X, 0.31f, z - 0.05f, EAST_X + 0.05f, 0.35f, z + 0.05f, gray, gray);
        column(m, EAST_X + 0.025f, z, 0.35f, h, 0.03f, COL_IONIC, PATTERN_COLOR(PATTERN_MARBLE, 0xc8c8c4));
        for (int k = -1; k <= 1; k += 2) {
            mesh_box(m, EAST_X, 0.016f, z + k * 0.15f - 0.02f, EAST_X + 0.02f, 0.33f, z + k * 0.15f + 0.02f, color_scale(gray, 0.9f), gray);
        }
    }
    // the rim from the seats to the edge
    const int n = 10;
    for (int i = 0; i < n; i++) {
        const float a = DEG(SEATS_A0 + (24 - SEATS_A0) * (float) i / n), b = DEG(SEATS_A0 + (24 - SEATS_A0) * (float) (i + 1) / n);
        const float za = 0.72f + (EAST_Z1 + 0.05f - 0.72f) * i / n, zb = 0.72f + (EAST_Z1 + 0.05f - 0.72f) * (i + 1) / n, x = EAST_X + 0.055f;
        const vec3 p = arcade_oval_line(&BOWL, a, bowl(SEATS_R1)), q = arcade_oval_line(&BOWL, b, bowl(SEATS_R1)), in = v3(2.3f, -3, 1.4f);
        mesh_quad_out(m, v3(p.x, WALK_Y, p.z), v3(q.x, WALK_Y, q.z), v3(x, WALK_Y, zb), v3(x, WALK_Y, za), in, CREAM);
        mesh_quad_out(m, v3(p.x, WALK_Y - 0.12f, p.z), v3(q.x, WALK_Y - 0.12f, q.z), v3(q.x, WALK_Y, q.z), v3(p.x, WALK_Y, p.z), v3(3, 0.6f, 1.4f), PALE);
    }
    mesh_box(m, EAST_X - 0.1f, WALK_Y - 0.05f, 0.72f, EAST_X + 0.055f, WALK_Y - 0.002f, EAST_Z1 + 0.05f, color_scale(CREAM, 0.95f), CREAM);
    mesh_box(m, EAST_X - 0.1f, WALK_Y - 0.1f, 0.72f, EAST_X + 0.03f, WALK_Y - 0.05f, EAST_Z1 + 0.025f, color_scale(PALE, 0.88f), PALE);
    statue_fig(m, 2.5f, 1.55f, WALK_Y, 0.26f, 0xe8e4dc, POSE_ORATOR, 1, 0xe8e4dc);
}

/** Where the boards of the stage end over the sand */
static float stage_edge(float x)
{
    return 1.13f + 0.62f * (x - 1.47f) * (x - 1.47f);
}

static void amphi_stage(mesh *m, unsigned int seed)
{
    const color_t wall = color_vary(PATTERN_COLOR(PATTERN_STONE, 0xb09c78), seed + 1, 0.03f), brown = PATTERN_COLOR(PATTERN_STONE, 0x988468);
    // the boards, running to the front, and the red cloth along their edge
    const float x0 = 0.84f, x1 = 2.32f, board = 0.074f;
    for (int i = 0; i < 20; i++) {
        const float a = x0 + board * i, b = a + board - 0.008f, za = stage_edge(a), zb = stage_edge(b), z = 0.2f;
        const color_t c = PATTERN_COLOR(PATTERN_WOOD, color_vary(i & 1 ? 0xa88858 : 0x8c6c44, seed + (unsigned int) i, 0.08f));
        mesh_quad_out(m, v3(a, BOARDS_Y, z), v3(b, BOARDS_Y, z), v3(b, BOARDS_Y, zb), v3(a, BOARDS_Y, za), v3(a, -1, 0.5f), c);
        mesh_quad_out(m, v3(a, FLOOR_Y, za), v3(b, FLOOR_Y, zb), v3(b, BOARDS_Y, zb), v3(a, BOARDS_Y, za), v3(a, 0.3f, 0), color_scale(c, 0.6f));
    }
    mesh_flat(m, x0, 0.2f, x1, 1.0f, BOARDS_Y - 0.006f, 0x3c2c1c);
    for (int i = 0; i < 11; i++) {
        const float a = 0.92f + 0.1f * i, b = a + 0.1f;
        person_drape(m, v3(a, BOARDS_Y + 0.02f, stage_edge(a) + 0.012f), v3(b, BOARDS_Y + 0.02f, stage_edge(b) + 0.012f), v3(a, FLOOR_Y + 0.01f, stage_edge(a) + 0.022f), v3(b, FLOOR_Y + 0.01f, stage_edge(b) + 0.022f), 2,
            v3(0, 0, 0.008f), 0, 0xe03428, 0xc02018);
        decor_beam(m, v3(a, BOARDS_Y + 0.022f, stage_edge(a) + 0.002f), v3(b, BOARDS_Y + 0.022f, stage_edge(b) + 0.002f), 0.018f, 0xe83c30);
    }
    // the stage building
    const float bx0 = 0.52f, bx1 = 2.62f, bz0 = 0.06f, wz = 0.2f, ledge_y = 0.8f, cz = 0.37f;
    mesh_box(m, bx0, 0, bz0 + 0.052f, bx1, DECK_Y0, wz, wall, PALE);
    mesh_box(m, bx0, 1.1f, bz0, bx1, DECK_Y0, bz0 + 0.06f, wall, PALE);
    mesh_box(m, bx0, 0, bz0, bx0 + 0.02f, 1.1f, bz0 + 0.06f, wall, PALE);
    mesh_box(m, bx1 - 0.02f, 0, bz0, bx1, 1.1f, bz0 + 0.06f, wall, PALE);
    for (int fl = 0; fl < 2; fl++) {
        // dark red panels and hangings between the columns
        const float y0 = fl ? ledge_y : BOARDS_Y, y1 = fl ? DECK_Y0 : ledge_y - 0.06f;
        for (int i = 0; i < 5; i++) {
            const float x = 1.02f + 0.285f * i, w = 0.095f;
            mesh_box(m, x - w - 0.02f, y0, wz, x + w + 0.02f, y1 - 0.015f, wz + 0.012f, color_scale(PALE, 0.7f), PALE);
            mesh_quad_out(m, v3(x - w, y0 + 0.01f, wz + 0.014f), v3(x + w, y0 + 0.01f, wz + 0.014f), v3(x + w, y1 - 0.04f, wz + 0.014f), v3(x - w, y1 - 0.04f, wz + 0.014f), v3(x, y0, 0), i & 1 ? 0x5c1410 : 0x3c100c);
            if (i != 2 || fl) {
                hanging(m, x - w, x - w * 0.25f, y0 + 0.03f, y1 - 0.04f, wz + 0.03f, i & 1 ? 0xd82818 : 0x8c1810);
                hanging(m, x + w * 0.25f, x + w, y0 + 0.03f, y1 - 0.04f, wz + 0.03f, i & 1 ? 0xa81c14 : 0x8c1810);
            }
        }
    }
    ledge(m, 0.99f, wz, 2.28f, 0.42f, ledge_y - 0.06f, ledge_y);
    static const float PAIR[4] = { 1.11f, 1.32f, 1.86f, 2.07f };
    for (int i = 0; i < 4; i++) {
        stage_column(m, PAIR[i], cz, BOARDS_Y, ledge_y - 0.06f, 0.034f, seed + 20u + (unsigned int) i);
        stage_column(m, PAIR[i], cz, ledge_y, DECK_Y0, 0.036f, seed + 25u + (unsigned int) i);
    }
    // the roof over it, one with the ring over the back of the bowl
    mesh_box(m, bx0 - 0.03f, DECK_Y0, 0.03f, bx1 + 0.03f, DECK_Y1, 0.47f, color_scale(CREAM, 0.95f), CREAM);
    {
        const float a0 = DEG(182), a1 = DEG(357);
        const int n = 34;
        for (int i = 0; i < n; i++) {
            const float a = a0 + (a1 - a0) * i / n, b = a0 + (a1 - a0) * (i + 1) / n;
            vec3 p[4] = { arcade_oval_line(&CROWN, a, 0), arcade_oval_line(&CROWN, b, 0), arcade_oval_line(&CROWN, b, 0.33f), arcade_oval_line(&CROWN, a, 0.33f) };
            for (int k = 2; k < 4; k++) {
                // cut off by the plot
                p[k].x = fminf(fmaxf(p[k].x, 0.06f), 2.86f);
                p[k].z = fmaxf(p[k].z, 0.05f);
            }
            const vec3 in = v3((p[0].x + p[2].x) / 2, (DECK_Y0 + DECK_Y1) / 2, (p[0].z + p[2].z) / 2);
            const float y = DECK_Y0 + 0.035f;
            mesh_quad_out(m, v3(p[0].x, DECK_Y1, p[0].z), v3(p[1].x, DECK_Y1, p[1].z), v3(p[2].x, DECK_Y1, p[2].z), v3(p[3].x, DECK_Y1, p[3].z), in, CREAM);
            mesh_quad_out(m, v3(p[0].x, DECK_Y0, p[0].z), v3(p[1].x, DECK_Y0, p[1].z), v3(p[2].x, DECK_Y0, p[2].z), v3(p[3].x, DECK_Y0, p[3].z), in, color_scale(PALE, 0.7f));
            for (int e = 0; e < 2; e++) {
                const vec3 u = p[e ? 3 : 0], v = p[e ? 2 : 1], n2 = v3((in.x - u.x) * 0.06f, 0, (in.z - u.z) * 0.06f);
                mesh_quad_out(m, v3(u.x, y, u.z), v3(v.x, y, v.z), v3(v.x, DECK_Y1, v.z), v3(u.x, DECK_Y1, u.z), in, color_scale(CREAM, 0.95f));
                mesh_quad_out(m, v3(u.x + n2.x, DECK_Y0, u.z + n2.z), v3(v.x + n2.x, DECK_Y0, v.z + n2.z), v3(v.x + n2.x, y, v.z + n2.z), v3(u.x + n2.x, y, u.z + n2.z), in, color_scale(PALE, 0.8f));
            }
            if (i == 0 || i == n - 1) {
                const vec3 u = p[i ? 1 : 0], v = p[i ? 2 : 3];
                mesh_quad_out(m, v3(u.x, DECK_Y0, u.z), v3(v.x, DECK_Y0, v.z), v3(v.x, DECK_Y1, v.z), v3(u.x, DECK_Y1, u.z), in, CREAM);
            }
        }
    }
    // the columns that carry the ring: on the wall behind the seats, and on the rim in the east
    static const float RING[][3] = { { 0.34f, 1.22f, BACK_Y }, { 0.57f, 0.87f, BACK_Y }, { 0.84f, 0.6f, BACK_Y }, { 2.63f, 0.84f, WALK_Y }, { 2.68f, 1.16f, WALK_Y } };
    for (int i = 0; i < COUNT(RING); i++) {
        stage_column(m, RING[i][0], RING[i][1], RING[i][2], DECK_Y0, 0.042f, seed + 50u + (unsigned int) i);
    }
    // the open loft on the roof
    static const float LOFT[6] = { 0.68f, 1.11f, 1.32f, 1.86f, 2.07f, 2.38f };
    for (int i = 0; i < 6; i++) {
        stage_column(m, LOFT[i], 0.38f, DECK_Y1, LOFT_Y - 0.1f, 0.036f, seed + 60u + (unsigned int) i);
        stage_column(m, LOFT[i], 0.1f, DECK_Y1, LOFT_Y - 0.1f, 0.036f, seed + 70u + (unsigned int) i);
    }
    stage_column(m, 2.38f, 0.24f, DECK_Y1, LOFT_Y - 0.1f, 0.036f, seed + 80u);
    mesh_box(m, 0.8f, DECK_Y1, 0.17f, 2.26f, LOFT_Y - 0.1f, 0.2f, PLASTERED(0x7c5c40), brown);
    mesh_box(m, 0.55f, LOFT_Y - 0.1f, 0.03f, 2.47f, LOFT_Y - 0.06f, 0.45f, color_scale(PALE, 0.7f), PALE);
    mesh_box(m, 0.52f, LOFT_Y - 0.06f, 0.01f, 2.5f, LOFT_Y, 0.48f, color_scale(CREAM, 0.96f), CREAM);
    mesh_flat(m, 0.58f, 0.07f, 2.44f, 0.42f, LOFT_Y + 0.003f, PLASTERED(0xecbc90));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 20; i++) {
        // dark joints between the slabs of its edge
        const float x = 0.58f + 1.86f * i / 19;
        mesh_box(m, x - 0.004f, LOFT_Y - 0.058f, 0.478f, x + 0.004f, LOFT_Y - 0.002f, 0.483f, 0x8c7c58, 0x8c7c58);
        mesh_flat(m, x - 0.003f, 0.42f, x + 0.003f, 0.478f, LOFT_Y + 0.002f, 0xc8b888);
    }
    mesh_set_detail(m, old);
    // the block that joins it with the east side: three rows of dark pillars
    mesh_box(m, 2.3f, 0, 0.2f, bx1, DECK_Y0, 0.72f, brown, PALE);
    static const float TIER[4] = { 0.0f, 0.38f, 0.76f, DECK_Y0 };
    for (int t = 0; t < 3; t++) {
        const float y0 = TIER[t] + (t ? 0.05f : 0.06f), y1 = TIER[t + 1];
        for (int i = 0; i < 4; i++) {
            const float z = 0.12f + 0.18f * i;
            column(m, bx1 + 0.03f, z, y0, y1, 0.026f, COL_TUSCAN, PATTERN_COLOR(PATTERN_STONE, 0xa89474));
            if (i < 3) {
                mesh_quad_out(m, v3(bx1 + 0.004f, y0, z + 0.045f), v3(bx1 + 0.004f, y0, z + 0.135f), v3(bx1 + 0.004f, y1 - 0.08f, z + 0.135f), v3(bx1 + 0.004f, y1 - 0.08f, z + 0.045f), v3(2, y0, z), HOLLOW);
            }
        }
        mesh_box(m, bx1 - 0.04f, TIER[t], 0.05f, bx1 + 0.075f, y0, 0.73f, color_scale(PALE, 0.8f), CREAM);
    }
    // the side to the street, which the picture does not show
    {
        const arcade_straight w = { bx1, bz0 - 0.004f, bx0, bz0 - 0.004f };
        const float step = (bx1 - bx0) / 7;
        for (int i = 0; i < 7; i++) {
            const float s = step * (i + 0.5f), x = bx1 - step * i;
            const int door = i == 1 || i == 3 || i == 5;
            wall_arch(m, &w, s, door ? 0.1f : 0.075f, 0.02f, door ? 0.3f : 0.24f, 0.54f, step, wall, PATTERN_COLOR(PATTERN_BRICK, 0xb07060));
            wall_arch(m, &w, s, 0.065f, 0.66f, 0.88f, 1.1f, step, wall, CREAM);
            mesh_box(m, x - 0.022f, 0, bz0 - 0.03f, x + 0.022f, 1.1f, bz0, PALE, CREAM);
        }
        mesh_box(m, bx0 - 0.022f, 0, bz0 - 0.03f, bx0 + 0.022f, 1.1f, bz0, PALE, CREAM);
        mesh_box(m, bx0, 0.54f, bz0 - 0.035f, bx1, 0.6f, bz0 + 0.01f, color_scale(CREAM, 0.92f), CREAM);
        mesh_box(m, bx0, 0.6f, bz0 - 0.004f, bx1, 0.66f, bz0 + 0.01f, wall, CREAM);
        mesh_box(m, bx0, 1.1f, bz0 - 0.02f, bx1, DECK_Y0, bz0 + 0.01f, wall, CREAM);
        mesh_quad_out(m, v3(bx0 - 0.001f, 0, bz0), v3(bx0 - 0.001f, 0, 0.45f), v3(bx0 - 0.001f, DECK_Y0, 0.45f), v3(bx0 - 0.001f, DECK_Y0, bz0), v3(2, 0.5f, 0.3f), wall);
    }
    mesh_box(m, bx0, 0, 0.2f, 0.92f, DECK_Y0, 0.45f, wall, PALE);
}

void models_amphitheater(mesh *m, unsigned int seed)
{
    amphi_ground(m, seed);
    amphi_bowl(m, seed);
    amphi_east(m, seed);
    amphi_stage(m, seed);
    for (int a = 40; a <= 160; a += 40) {
        const vec3 p = arcade_oval_line(&BOWL, DEG(a), 0.062f);
        lamp(m, p.x, 0.32f, p.z, cosf(DEG(a)), sinf(DEG(a)));
    }
    lamp(m, EAST_X, 0.4f, 1.6f, 1, 0);
    lamp(m, EAST_X, 0.4f, 1.02f, 1, 0);
    static const float ON_STAGE[4] = { 1.11f, 1.32f, 1.86f, 2.07f };
    for (int i = 0; i < 4; i++) lamp(m, ON_STAGE[i], 0.62f, 0.41f, 0, 1);
    lamp(m, 1.42f, 0.36f, 0.03f, 0, -1);
    lamp(m, 1.72f, 0.36f, 0.03f, 0, -1);
}

/** A juggler on the stage keeps three red balls in the air, people on the seats */
void models_amphitheater_moving(mesh *m, float t)
{
    const float h = 0.4f, x = 1.55f, z = 0.78f, y = BOARDS_Y, heading = 0.35f;
    person p = person_living(PERSON_TUNIC, HEAD_CURLS, 0x2a9a30);
    p.trim = 0xd8b040;
    // the hands throw in turns: two throws of three in each round keep the pattern
    const float beat = t * 3;
    p.hand_r = v3(0.2f, 0.6f + 0.07f * sinf(2 * PI * beat), 0.13f + 0.03f * cosf(2 * PI * beat));
    p.hand_l = v3(0.2f, 0.6f - 0.07f * sinf(2 * PI * beat), -0.13f + 0.03f * cosf(2 * PI * beat));
    p.foot_l = v3(0.05f, 0, -0.08f);
    p.bend = -0.06f;
    p.tilt = 0.05f * sinf(2 * PI * beat);
    p.sink = 0.012f + 0.01f * sinf(4 * PI * beat);
    person_build(m, x, y, z, h, heading, &p);
    for (int i = 0; i < 3; i++) {
        float f = t * 1.5f + i / 3.0f;
        f -= floorf(f);
        const int back = f >= 0.5f;
        const float g = back ? f * 2 - 1 : f * 2, side = (back ? -1 : 1) * (0.14f - 0.28f * g);
        person_ball(m, person_point(x, y, z, h, heading, v3(0.24f, 0.62f + 2.6f * g * (1 - g), side)), 0.02f, 0.02f, 0.02f, 7, 4, 0xe03020, 0xa01c14);
    }
    arcade_crowd(m, arcade_oval_line, &BOWL, DEG(SEATS_A0 + 2), DEG(SEATS_A1 - 2), 0, bowl(SEATS_R0), PODIUM_Y, bowl(SEATS_R1), WALK_Y - 0.02f, ROWS, 0.12f, 0.12f, 0.38f, t, 31u);
}
