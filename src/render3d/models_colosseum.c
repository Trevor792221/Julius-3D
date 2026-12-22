// The colosseum, from the game's picture

#include "models_arcades.h"
#include "models_sacred.h"

#define PI ((float) M_PI)
#define CX 2.5f
#define CZ 2.5f

#define CREAM PATTERN_COLOR(PATTERN_STONE, 0xfcecc8)
#define TAN PATTERN_COLOR(PATTERN_STONE, 0xdcbc94)
#define GRAY PATTERN_COLOR(PATTERN_STONE, 0xf0d8ac)
#define REDDISH PATTERN_COLOR(PATTERN_PLASTER, 0xa8705c)

#define BAYS 26
#define FOOT_Y 0.06f
#define STOREY 0.485f
#define ATTIC_Y (FOOT_Y + 3 * STOREY)
#define RIM_Y 2.13f
#define SAND_Y 1.14f               // the picture looks down on the arena over the rim: the floor lies high
#define ARENA_R 1.18f
#define ROWS 4
#define WALK_Y 1.7f                // the walk under the gallery
#define MASTS 84

static const arcade_oval RING = { CX, CZ, 2.12f, 2.12f };  // the wall behind the columns
/** The two banks of seats: r and height at their foot and at their top */
static const float BANK[2][4] = { { 1.25f, 1.21f, 1.46f, 1.36f }, { 1.47f, 1.54f, 1.75f, WALK_Y } };

static float ring(float r)
{
    return r - RING.rx;
}

static void bar(mesh *m, float a0, float a1, float y0, float y1, float r0, float r1, int n, color_t side, color_t top)
{
    arcade_bar(m, arcade_oval_line, &RING, a0, a1, y0, y1, ring(r0), ring(r1), n, side, top, a1 - a0 < 6);
}

/** Ring whose profile is given by points (r, y) from the bottom up, seen from outside */
static void moulding(mesh *m, const float (*p)[2], int count, int segments, color_t c)
{
    float r[8], h[8];
    for (int i = 0; i < count && i < 8; i++) {
        r[i] = p[i][0];
        h[i] = p[i][1];
    }
    shape_lathe(m, CX, 0, CZ, r, h, count, segments, c, 0);
}

static void small_statue(mesh *m, float angle, float r, float y, float h, unsigned int seed)
{
    person p = person_statue(rnd(seed, 1) < 0.5f ? PERSON_TOGA : PERSON_ROBE, rnd(seed, 2) < 0.6f ? HEAD_CURLS : HEAD_BUN, color_vary(0xf4f0ea, seed, 0.03f));
    p.coarse = 1;
    if (rnd(seed, 3) < 0.4f) p.hand_r = v3(0.16f, 0.72f, 0.16f);
    person_build(m, CX + r * cosf(angle), y, CZ + r * sinf(angle), h, PI / 2 - angle, &p);
}

/** One storey: arches with quoins of yellow blocks in a reddish wall, a column between two, a broad flared ledge above */
static void storey(mesh *m, int floor, unsigned int seed)
{
    const float y0 = FOOT_Y + STOREY * floor, y1 = y0 + STOREY, da = 2 * PI / BAYS, top = y1 - 0.12f;
    const color_t yellow = PATTERN_COLOR(PATTERN_STONE, 0xd0b878);
    for (int i = 0; i < BAYS; i++) {
        const float a0 = da * i, a1 = da * (i + 1), am = (a0 + a1) / 2;
        const unsigned int own = seed + 53u * (unsigned int) i;
        const arcade_arch arch = { 0.13f, y0 + (floor ? 0.18f : 0.17f), floor ? 0.12f : 0.26f, 0.034f, color_vary(REDDISH, own, 0.05f), color_vary(yellow, own + 1, 0.05f), WINDOW };
        arcade_bay(m, arcade_oval_line, &RING, a0, a1, y0, top, &arch, 2);
        if (floor) {
            // a white statue on a foot in the arch
            int old = mesh_set_detail(m, 1);
            bar(m, am - 0.03f, am + 0.03f, y0, y0 + 0.045f, 2.03f, 2.14f, 1, CREAM, CREAM);
            small_statue(m, am, 2.085f, y0 + 0.045f, 0.225f, own);
            mesh_set_detail(m, old);
        } else {
            bar(m, am - 0.055f, am + 0.055f, 0.02f, y0 + 0.003f, 1.86f, 2.13f, 1, GRAY, SANDY(0xc4b080));
        }
        // the column: a white foot, a cream shaft, its own piece of the ledge
        {
            const vec3 p = arcade_oval_line(&RING, a0, 0.085f);
            const color_t shaft = PATTERN_COLOR(PATTERN_STONE, color_vary(0xecd4b0, own + 2, 0.04f)), white = PATTERN_COLOR(PATTERN_MARBLE, 0xfcf8f0);
            const float r[] = { 0.058f, 0.062f, 0.05f, 0.036f, 0.034f, 0.03f, 0.036f, 0.05f }, h[] = { 0, 0.02f, 0.045f, 0.06f, 0.075f, STOREY - 0.19f, STOREY - 0.17f, STOREY - 0.13f };
            shape_lathe(m, p.x, y0, p.z, r, h, 4, 8, white, 0);
            shape_lathe(m, p.x, y0, p.z, r + 3, h + 3, 5, 8, shaft, 0);
            bar(m, a0 - 0.027f, a0 + 0.027f, y1 - 0.135f, y1 - 0.1f, 2.12f, 2.265f, 1, shaft, shaft);
            bar(m, a0 - 0.022f, a0 + 0.022f, y0, y1 - 0.13f, 2.1f, 2.15f, 1, color_scale(shaft, 0.8f), shaft);
        }
    }
    // the ledge: a dark groove, a flared moulding, a pale top that carries the next storey
    const float low[][2] = { { 2.12f, y1 - 0.125f }, { 2.17f, y1 - 0.12f }, { 2.17f, y1 - 0.085f }, { 2.21f, y1 - 0.08f } };
    const float high[][2] = { { 2.21f, y1 - 0.08f }, { 2.3f, y1 - 0.03f }, { 2.31f, y1 - 0.005f }, { 2.28f, y1 }, { 2.1f, y1 + 0.004f } };
    moulding(m, low, 4, BAYS * 3, color_scale(GRAY, 0.75f));
    moulding(m, high, 5, BAYS * 3, GRAY);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < BAYS; i++) {
        // where the ledge juts out over the columns, and joints between its slabs
        const float a = da * i;
        bar(m, a - 0.034f, a + 0.034f, y1 - 0.07f, y1 + 0.006f, 2.2f, 2.325f, 1, CREAM, CREAM);
        for (int k = 1; k < 3; k++) {
            const float b = a + da * k / 3;
            bar(m, b - 0.0015f, b + 0.0015f, y1 - 0.03f, y1 + 0.001f, 2.2f, 2.3125f, 1, 0x7c7060, 0x8c8070);
        }
    }
    mesh_set_detail(m, old);
}

/** Over the arches: a row of white stones, masonry with small windows, corbels that carry the rim, the red masts */
static void attic(mesh *m, unsigned int seed)
{
    const float stones = ATTIC_Y + 0.09f, corbels = 1.9f;
    const color_t wall = MASONRY(color_vary(0xc4ac8c, seed, 0.02f));
    const int n = BAYS * 2;
    for (int i = 0; i < n; i++) {
        const float a = 2 * PI * i / n, b = 2 * PI * (i + 1) / n, am = (a + b) / 2;
        if (i % 4 == 1) {
            // a small window with a glow behind it
            const float w = 0.022f, y0 = 1.72f, y1 = 1.79f;
            arcade_wall(m, arcade_oval_line, &RING, a, am - w, stones, corbels, 0.04f, 1, wall);
            arcade_wall(m, arcade_oval_line, &RING, am + w, b, stones, corbels, 0.04f, 1, wall);
            arcade_wall(m, arcade_oval_line, &RING, am - w, am + w, stones, y0, 0.04f, 1, wall);
            arcade_wall(m, arcade_oval_line, &RING, am - w, am + w, y1, corbels, 0.04f, 1, wall);
            arcade_wall(m, arcade_oval_line, &RING, am - w, am + w, y0, y1, 0.01f, 1, WINDOW);
        } else {
            arcade_wall(m, arcade_oval_line, &RING, a, b, stones, corbels, 0.04f, 1, wall);
        }
    }
    const float foot[][2] = { { 2.12f, ATTIC_Y }, { 2.2f, ATTIC_Y + 0.03f }, { 2.2f, stones - 0.02f }, { 2.25f, stones }, { 2.255f, stones + 0.02f }, { 2.14f, stones + 0.026f } };
    moulding(m, foot, 6, BAYS * 3, CREAM);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 78; i++) {
        // the row of white stones on the ledge
        const float a = 2 * PI * i / 78, w = 0.026f;
        const color_t c = PATTERN_COLOR(PATTERN_MARBLE, color_vary(0xfcf4e8, seed + (unsigned int) i, 0.05f));
        bar(m, a - w, a + w, ATTIC_Y + 0.004f, ATTIC_Y + 0.05f + 0.01f * rnd(seed, i), 2.15f, 2.285f, 1, c, c);
    }
    static const color_t BLOCK[5] = { 0xccb48c, 0xb89c7c, 0xd8c49c, 0xb4a088, 0xc4a884 };
    for (int row = 0; row < 4; row++) {
        // the masonry stone by stone
        const float h = (corbels - stones - 0.03f) / 4, y = stones + 0.03f + h * row;
        for (int i = 0; i < 92; i++) {
            const unsigned int own = seed + 101u * (unsigned int) row + (unsigned int) i * 3u;
            const float a = 2 * PI * (i + 0.5f * (row & 1)) / 92, b = a + 2 * PI / 92 - 0.0022f;
            const float turn = (float) n * (a + b) / 2 / (2 * PI);
            if ((int) turn % 4 == 1 && (row == 1 || row == 2)) continue;
            arcade_wall(m, arcade_oval_line, &RING, a, b, y + 0.003f, y + h - 0.003f, 0.044f + 0.004f * rnd(own, 1), 1, PATTERN_COLOR(PATTERN_ROCK, color_vary(BLOCK[(int) (rnd(own, 2) * 4.99f)], own, 0.06f)));
        }
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < BAYS; i++) {
        // flat strips over the columns
        const float a = 2 * PI * i / BAYS;
        bar(m, a - 0.012f, a + 0.012f, stones + 0.02f, corbels + 0.04f, 2.15f, 2.185f, 1, PATTERN_COLOR(PATTERN_STONE, 0xd8c890), CREAM);
    }
    // corbels with dark gaps, the broad rim on them
    arcade_wall(m, arcade_oval_line, &RING, 0, 2 * PI, corbels, RIM_Y - 0.06f, 0.03f, BAYS * 2, 0x4c3c30);
    for (int i = 0; i < MASTS; i++) {
        const float a = 2 * PI * (i + 0.5f) / MASTS, w = 0.022f;
        bar(m, a - w, a + w, corbels, RIM_Y - 0.06f, 2.14f, 2.265f, 1, TAN, TAN);
        // a mast before each gap
        const float b = 2 * PI * i / MASTS;
        const vec3 p = arcade_oval_line(&RING, b, 2.285f - RING.rx);
        const color_t red = i % 3 ? 0xe04a30 : 0xc83822;
        decor_beam(m, v3(p.x, 1.93f, p.z), v3(p.x, RIM_Y + 0.33f, p.z), 0.0125f, red);
        old = mesh_set_detail(m, 1);
        bar(m, b - 0.012f, b + 0.012f, 1.92f, 1.95f, 2.14f, 2.31f, 1, CREAM, CREAM);
        mesh_set_detail(m, old);
    }
    const float rim[][2] = { { 2.13f, RIM_Y - 0.06f }, { 2.265f, RIM_Y - 0.055f }, { 2.27f, RIM_Y - 0.008f }, { 2.255f, RIM_Y }, { 2.12f, RIM_Y } };
    moulding(m, rim, 5, BAYS * 3, TAN);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < BAYS * 2; i++) {
        const float a = 2 * PI * i / (BAYS * 2);
        bar(m, a - 0.0012f, a + 0.0012f, RIM_Y - 0.05f, RIM_Y + 0.0012f, 2.12f, 2.2718f, 1, 0x9c7c5c, 0x9c7c5c);
    }
    mesh_set_detail(m, old);
}

/** Inside: the gallery on columns with its roof of marble slabs, two banks of seats, the arena */
static void inside(mesh *m, unsigned int seed)
{
    // a gutter between the rim and the roof of the gallery; the roof slopes a little to the inside
    arcade_bar(m, arcade_oval_line, &RING, 0, 2 * PI, 1.98f, 2.03f, ring(2.05f), ring(2.13f), BAYS * 2, 0x5c4838, 0x6c5440, 0);
    for (int i = 0; i < BAYS * 2; i++) {
        const float a = 2 * PI * i / (BAYS * 2), b = 2 * PI * (i + 1) / (BAYS * 2);
        const vec3 p = arcade_oval_line(&RING, a, ring(2.12f)), q = arcade_oval_line(&RING, b, ring(2.12f));
        mesh_quad_out(m, v3(p.x, 2.0f, p.z), v3(q.x, 2.0f, q.z), v3(q.x, RIM_Y, q.z), v3(p.x, RIM_Y, p.z), arcade_oval_line(&RING, (a + b) / 2, 2), color_scale(TAN, 0.8f));
    }
    static const color_t SLAB[6] = { 0xf4d8b0, 0xecd0a4, 0xf4e0bc, 0xe4e8bc, 0xf0dcb0, 0xe8ecc8 };
    for (int i = 0; i < BAYS; i++) {
        const float g = 0.006f;
        const color_t c = PATTERN_COLOR(PATTERN_MARBLE, color_vary(SLAB[(int) (rnd(seed + 7, i) * 5.99f)], seed + (unsigned int) i, 0.03f));
        for (int k = 0; k < 3; k++) {
            const float da = 2 * PI / BAYS, a = da * i + da * k / 3 + (k ? 0 : g), b = da * i + da * (k + 1) / 3 - (k == 2 ? g : 0);
            const vec3 p = arcade_oval_line(&RING, a, ring(2.07f)), q = arcade_oval_line(&RING, b, ring(2.07f)), r = arcade_oval_line(&RING, b, ring(1.865f)), s = arcade_oval_line(&RING, a, ring(1.865f));
            const float yo = 2.075f, yi = 1.985f, t = 0.05f;
            const vec3 in = v3(CX, -9, CZ), mid = arcade_oval_line(&RING, (a + b) / 2, 0.5f);
            mesh_quad_out(m, v3(p.x, yo, p.z), v3(q.x, yo, q.z), v3(r.x, yi, r.z), v3(s.x, yi, s.z), in, c);
            mesh_quad_out(m, v3(s.x, yi - t, s.z), v3(r.x, yi - t, r.z), v3(r.x, yi, r.z), v3(s.x, yi, s.z), v3(mid.x, 2, mid.z), color_scale(c, 0.9f));
            mesh_quad_out(m, v3(p.x, yo - t, p.z), v3(q.x, yo - t, q.z), v3(q.x, yo, q.z), v3(p.x, yo, p.z), v3(CX, 2, CZ), color_scale(c, 0.8f));
            mesh_quad_out(m, v3(p.x, yo - t, p.z), v3(q.x, yo - t, q.z), v3(r.x, yi - t, r.z), v3(s.x, yi - t, s.z), v3(CX, 9, CZ), color_scale(TAN, 0.6f));
        }
    }
    // the joints between the slabs
    shape_lathe(m, CX, 0, CZ, (const float[]) { 2.068f, 1.87f }, (const float[]) { 2.071f, 1.981f }, 2, BAYS * 2, 0x9c8464, 0);
    // the wall of the gallery: red piers with yellow edges between dark openings
    for (int i = 0; i < BAYS; i++) {
        const float da = 2 * PI / BAYS, a = da * i;
        for (int k = 0; k < 2; k++) {
            const float b = a + da * k / 2 + da * 0.25f, w = da * 0.13f;
            const vec3 far_out = arcade_oval_line(&RING, b, 1);
            const vec3 p = arcade_oval_line(&RING, b - w, ring(1.99f)), q = arcade_oval_line(&RING, b + w, ring(1.99f));
            mesh_quad_out(m, v3(p.x, WALK_Y, p.z), v3(q.x, WALK_Y, q.z), v3(q.x, 1.98f, q.z), v3(p.x, 1.98f, p.z), v3(far_out.x, 1.9f, far_out.z), WINDOW);
        }
        for (int k = 0; k < 2; k++) {
            const float b = a + da * k / 2, w = da * 0.12f;
            bar(m, b - w, b + w, WALK_Y, 1.98f, 1.97f, 2.02f, 1, PATTERN_COLOR(PATTERN_PLASTER, 0x84281c), REDDISH);
            for (int e = -1; e <= 1; e += 2) {
                bar(m, b + e * w - 0.006f, b + e * w + 0.006f, WALK_Y, 1.98f, 1.962f, 2.0f, 1, PATTERN_COLOR(PATTERN_STONE, 0xccb068), CREAM);
            }
        }
        const vec3 p = arcade_oval_line(&RING, a + da / 2, ring(1.885f));
        const float r[] = { 0.045f, 0.045f, 0.026f, 0.023f, 0.036f }, h[] = { 0, 0.03f, 0.05f, 0.19f, 0.235f };
        shape_lathe(m, p.x, WALK_Y, p.z, r, h, 5, 7, PATTERN_COLOR(PATTERN_MARBLE, 0xf8ecd4), 0);
    }
    bar(m, 0, 2 * PI, WALK_Y - 0.05f, WALK_Y, 1.75f, 2.0f, BAYS * 2, 0x7c5c48, PATTERN_COLOR(PATTERN_STONE, 0x9c7860));
    // the seats, twelve blocks with dark gangways; a wall with doors parts the two banks
    const color_t riser = PATTERN_COLOR(PATTERN_STONE, 0x7c7874), tread = PATTERN_COLOR(PATTERN_STONE, 0xc8c4bc);
    for (int bank = 0; bank < 2; bank++) {
        const float *b = BANK[bank];
        for (int i = 0; i < 12; i++) {
            const float a0 = PI / 4 + PI * i / 6, a1 = a0 + PI / 6, g = 0.017f;
            arcade_seats(m, arcade_oval_line, &RING, a0 + g, a1 - g, ring(b[0]), b[1], ring(b[2]), b[3], ROWS, 5, riser, tread, seed + (unsigned int) (bank * 20 + i));
            arcade_stairs(m, arcade_oval_line, &RING, a0, 0.022f, ring(b[0]), b[1] - 0.035f, ring(b[2]), b[3] - 0.035f, ROWS * 2, 0x5c5450);
        }
    }
    for (int i = 0; i < 72; i++) {
        const float a = PI / 4 + 2 * PI * i / 72, b = a + 2 * PI / 72 - 0.004f;
        const int door = i % 6 == 3;
        const color_t c = color_vary(PATTERN_COLOR(PATTERN_STONE, 0x988c80), seed + (unsigned int) i, 0.08f);
        bar(m, a, b, 1.33f, BANK[1][1] + 0.004f, 1.455f, 1.48f, 1, c, GRAY);
        if (door) {
            const vec3 p = arcade_oval_line(&RING, a + 0.02f, ring(1.452f)), q = arcade_oval_line(&RING, b - 0.02f, ring(1.452f)), o = arcade_oval_line(&RING, a, 1);
            mesh_quad_out(m, v3(p.x, 1.36f, p.z), v3(q.x, 1.36f, q.z), v3(q.x, 1.48f, q.z), v3(p.x, 1.48f, p.z), o, WINDOW);
        }
    }
    // the arena: raked sand inside a pale wall
    disc(m, CX, SAND_Y, CZ, ARENA_R + 0.02f, 48, SANDY(0xd0a848));
    for (int i = 0; i < 48; i++) {
        const float a = 2 * PI * i / 48, b = 2 * PI * (i + 1) / 48;
        bar(m, a, b - 0.003f, SAND_Y - 0.02f, BANK[0][1] + 0.012f, ARENA_R, 1.255f, 1, PATTERN_COLOR(PATTERN_MARBLE, 0xe4d8bc), CREAM);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 70; i++) {
        const unsigned int n = seed + 19u * (unsigned int) i;
        const float a = 2 * PI * rnd(n, 1), r = 1.02f * sqrtf(rnd(n, 2));
        static const color_t EARTH[4] = { 0xb88830, 0xe8cc78, 0xc09838, 0xdcb860 };
        patch(m, CX + r * cosf(a), SAND_Y + 0.0022f + 0.0001f * i, CZ + r * sinf(a), 0.05f + 0.09f * rnd(n, 3), 0.03f + 0.05f * rnd(n, 4), 8, SANDY(EARTH[i & 3]), n);
    }
    for (int i = -2; i <= 2; i++) {
        // trapdoors
        for (int k = -1; k <= 1; k += 2) {
            const float x = CX + i * 0.32f, z = CZ + k * 0.72f, y = SAND_Y + 0.011f;
            mesh_flat(m, x - 0.07f, z - 0.06f, x + 0.07f, z + 0.06f, y, 0x5c4028);
            mesh_flat(m, x - 0.058f, z - 0.048f, x + 0.058f, z + 0.048f, y + 0.002f, BOARDS(0x9c7444));
        }
    }
    mesh_set_detail(m, old);
}

static void grounds(mesh *m, unsigned int seed)
{
    // a pale kerb round the square, paving of dark stones with joints that run out from the round
    mesh_box(m, 0.02f, 0, 0.02f, 4.98f, 0.018f, 4.98f, color_scale(CREAM, 0.75f), CREAM);
    mesh_flat(m, 0.1f, 0.1f, 4.9f, 4.9f, 0.02f, COBBLES(0xa09c94));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 40; i++) {
        const float a = 2 * PI * i / 40, c = cosf(a), s = sinf(a), reach = fminf(2.98f, 2.4f / fmaxf(fabsf(c), fabsf(s))), w = 0.006f;
        if (reach < 2.42f) continue;
        mesh_quad_out(m, v3(CX + 2.36f * c - w * s, 0.023f, CZ + 2.36f * s + w * c), v3(CX + 2.36f * c + w * s, 0.023f, CZ + 2.36f * s - w * c),
            v3(CX + reach * c + w * s, 0.023f, CZ + reach * s - w * c), v3(CX + reach * c - w * s, 0.023f, CZ + reach * s + w * c), v3(CX, -9, CZ), 0x3c3834);
    }
    mesh_set_detail(m, old);
    for (int k = 0; k < 4; k++) {
        const float a = PI / 4 + PI / 2 * k;
        // rings of joints and the pale corners round the statues
        for (int i = -3; i < 3; i++) {
            const float b = a + 0.085f * i, c = b + 0.085f;
            arcade_bar(m, arcade_oval_line, &RING, b, c, 0, 0.0225f, ring(2.96f), ring(2.975f), 1, 0x3c3834, 0x3c3834, 0);
            const vec3 p = arcade_oval_line(&RING, b, ring(2.975f)), q = arcade_oval_line(&RING, c, ring(2.975f));
            const float x = CX + (cosf(a) > 0 ? 2.42f : -2.42f), z = CZ + (sinf(a) > 0 ? 2.42f : -2.42f);
            mesh_tri_out(m, v3(p.x, 0.0235f, p.z), v3(q.x, 0.0235f, q.z), v3(x, 0.0235f, z), v3(CX, -20, CZ), CREAM);
        }
        for (int i = -1; i <= 1; i++) {
            // three long stones to sit on
            const float b = a + 0.185f * i;
            arcade_bar(m, arcade_oval_line, &RING, b - 0.055f, b + 0.055f, 0.01f, 0.055f, ring(2.59f), ring(2.67f), 2, color_scale(TAN, 0.55f), TAN, 1);
            arcade_bar(m, arcade_oval_line, &RING, b - 0.065f, b + 0.065f, 0.055f, 0.09f, ring(2.575f), ring(2.685f), 2, color_scale(CREAM, 0.92f), CREAM, 1);
        }
        // the winner's statue, an arm raised
        const float x = cosf(a) > 0 ? 4.75f : 0.25f, z = sinf(a) > 0 ? 4.75f : 0.25f;
        const color_t white = PATTERN_COLOR(PATTERN_MARBLE, 0xfcf8f0);
        const float r[] = { 0.17f, 0.17f, 0.13f, 0.12f, 0.09f, 0.085f, 0 }, h[] = { 0.02f, 0.045f, 0.055f, 0.085f, 0.095f, 0.12f, 0.12f };
        shape_lathe(m, x, 0, z, r, h, 7, 20, white, 0);
        person p = person_statue(k & 1 ? PERSON_LOIN : PERSON_TOGA, HEAD_CURLS, 0xf8f4ee);
        p.hand_r = v3(0.1f, 1.0f, 0.24f);
        p.hand_l = k & 1 ? v3(0.16f, 0.72f, -0.24f) : v3(0.12f, 0.6f, -0.16f);
        p.foot_l = v3(-0.08f, 0, -0.08f);
        p.cape = k & 1;
        p.wreath = 1;
        person_build(m, x, 0.12f, z, 0.6f, atan2f(x - CX, z - CZ), &p);
    }
    // two worn steps round the wall
    bar(m, 0, 2 * PI, 0, 0.036f, 2.2f, 2.35f, 60, 0x9c8c5c, PATTERN_COLOR(PATTERN_STONE, 0xf0e4b0));
    bar(m, 0, 2 * PI, 0.036f, FOOT_Y, 2.05f, 2.3f, 60, 0x9c8c5c, PATTERN_COLOR(PATTERN_STONE, 0xf4eabc));
    (void) seed;
}

void models_colosseum(mesh *m, unsigned int seed)
{
    grounds(m, seed);
    for (int i = 0; i < 3; i++) {
        storey(m, i, seed + 211u * (unsigned int) i);
    }
    attic(m, seed + 5);
    inside(m, seed + 9);
}

/** Two gladiators fight in the arena: one swings the sword from above, the other parries and thrusts back */
void models_colosseum_moving(mesh *m, float t)
{
    const float cx = 2.5f, cz = 2.5f, y = SAND_Y, h = 0.52f;
    static const vec3 SWING[8] = { { 0.18f, 0.6f, 0.18f }, { 0.02f, 0.95f, 0.2f }, { -0.02f, 1.04f, 0.14f }, { 0.28f, 0.82f, 0.05f },
        { 0.3f, 0.6f, 0.02f }, { 0.16f, 0.5f, 0.18f }, { 0.1f, 0.56f, 0.2f }, { 0.16f, 0.58f, 0.2f } };
    static const vec3 SWING_AIM[8] = { { 0.6f, 1, 0 }, { -0.3f, 1, 0.1f }, { -0.7f, 0.9f, 0 }, { 1, 0.6f, -0.1f }, { 1, -0.2f, -0.1f },
        { 0.8f, 0.5f, 0 }, { 0.5f, 1, 0 }, { 0.5f, 1, 0 } };
    static const vec3 COVER[8] = { { 0.18f, 0.6f, -0.1f }, { 0.16f, 0.58f, -0.12f }, { 0.12f, 0.58f, -0.15f }, { 0.12f, 0.55f, -0.17f },
        { 0.2f, 0.6f, -0.1f }, { 0.27f, 0.68f, -0.03f }, { 0.26f, 0.64f, -0.04f }, { 0.2f, 0.6f, -0.1f } };
    static const float LEAN[8] = { 0.05f, -0.08f, -0.14f, 0.26f, 0.3f, 0.02f, -0.1f, 0 };
    static const float STEP[8] = { 0.04f, 0.03f, 0.06f, 0.16f, 0.18f, 0.1f, 0.02f, 0.03f };
    static const vec3 THRUST[8] = { { 0.1f, 0.5f, 0.2f }, { 0.08f, 0.52f, 0.2f }, { 0.06f, 0.54f, 0.2f }, { 0.02f, 0.56f, 0.2f },
        { 0.06f, 0.56f, 0.2f }, { 0.31f, 0.64f, 0.06f }, { 0.28f, 0.62f, 0.08f }, { 0.14f, 0.54f, 0.2f } };
    static const vec3 PARRY[8] = { { 0.18f, 0.58f, -0.1f }, { 0.2f, 0.64f, -0.08f }, { 0.22f, 0.76f, -0.05f }, { 0.24f, 0.82f, -0.03f },
        { 0.24f, 0.76f, -0.04f }, { 0.14f, 0.56f, -0.17f }, { 0.14f, 0.55f, -0.16f }, { 0.17f, 0.57f, -0.12f } };
    static const float LEAN2[8] = { 0, 0, -0.06f, -0.16f, -0.1f, 0.24f, 0.2f, 0.04f };
    const float turn = 0.5f * sinf(2 * PI * t) * 0.35f; // they circle a little
    for (int k = 0; k < 2; k++) {
        float away = 0.27f - 0.03f * person_key1(k ? LEAN2 : LEAN, 8, t) * 4;
        float at = PI / 4 + turn + (k ? PI : 0); // round the middle
        float x = cx - away * sinf(at + PI / 2), z = cz - away * cosf(at + PI / 2);
        float heading = at + PI / 2;
        person p = person_living(PERSON_LOIN, k ? HEAD_BRIM : HEAD_CREST, k ? 0xe8e4dc : 0xb83020);
        p.hair = k ? 0xf0f0ec : 0xc89838;
        p.trim = k ? 0xe8e8e4 : 0xc02820;
        p.hand_r = person_key(k ? THRUST : SWING, 8, t);
        p.hand_l = person_key(k ? PARRY : COVER, 8, t);
        p.bend = person_key1(k ? LEAN2 : LEAN, 8, t);
        p.foot_l = v3(person_key1(STEP, 8, k ? t + 0.75f : t) + 0.06f, 0, -0.08f);
        p.foot_r = v3(-0.11f, 0, 0.09f);
        p.sink = 0.04f;
        person_joints j = person_build(m, x, y, z, h, heading, &p);
        vec3 zero = person_point(0, 0, 0, 1, heading, v3(0, 0, 0));
        vec3 aim = k ? v3(1, 0.12f + 0.5f * (1 - models_ease(p.hand_r.x, 0.1f, 0.28f)), 0) : person_key(SWING_AIM, 8, t);
        person_sword(m, j.hand_r, v3_sub(person_point(0, 0, 0, 1, heading, aim), zero), h * 0.36f, 0xd8dce0, BRONZE);
        vec3 out = v3_sub(person_point(0, 0, 0, 1, heading, v3(1, 0.1f, -0.3f)), zero);
        person_shield(m, v3_add(j.hand_l, v3_scale(out, h * 0.04f)), out, h * (k ? 0.15f : 0.14f), h * (k ? 0.15f : 0.22f), !k,
            k ? 0x3a6aa8 : 0xc02a20, GOLD, 0xd8d8d0);
    }
    for (int bank = 0; bank < 2; bank++) {
        arcade_crowd(m, arcade_oval_line, &RING, 0, 2 * PI, 0, ring(BANK[bank][0]), BANK[bank][1], ring(BANK[bank][2]), BANK[bank][3], ROWS, 0.19f, 0.15f, 0.4f, t, 70u + (unsigned int) bank);
    }
}
