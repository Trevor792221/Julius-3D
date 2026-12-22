// The granary: a round store of two storeys on four brick piers, with a hoist, from the game's picture

#include "models_person.h"
#include "models_yards.h"

#define PI ((float) M_PI)
#define CX 1.5f
#define CZ 1.5f
#define BAYS 10
/** Angle of bay i to the left (i < 0 not used) of the picture: 0 to 3 are the four bays seen there, from left to right */
#define BAY_ANGLE(i) (PI * (99 - 36 * (i)) / 180)

#define DRUM_Y 0.97f                // underside of the store
#define LOWER_R 1.37f
#define LOWER_Y0 1.12f
#define LOWER_Y1 1.8f
#define UPPER_R 1.0f
#define UPPER_Y0 1.84f
#define UPPER_Y1 2.36f
#define SILL_H 0.09f
#define LINTEL_H 0.1f

#define BRICKS 0xb8b070             // yellowish bricks of the piers
#define MARBLE_GREEN PATTERN_COLOR(PATTERN_ROCK, 0x80907c)

// the hoist: the end of its beam, straight over the crate
#define HOIST_X 2.79f
#define HOIST_Z 2.79f
#define HOIST_Y 2.52f
#define CRATE_HALF 0.18f

/** Frame of a wall of the ten-sided drums: looks along angle a, d0 to d1 from the middle, s0 to s1 along it */
static vec3 on_bay(float a, float d, float s, float y)
{
    return v3(CX + d * cosf(a) - s * sinf(a), y, CZ + d * sinf(a) + s * cosf(a));
}

static void bay_block(mesh *m, float a, float d0, float d1, float s0, float s1, float y0, float y1, color_t side, color_t top)
{
    const vec3 in = on_bay(a, (d0 + d1) / 2, (s0 + s1) / 2, (y0 + y1) / 2);
    const float d[4] = { d0, d1, d1, d0 }, s[4] = { s0, s0, s1, s1 };
    for (int i = 0; i < 4; i++) {
        const int j = (i + 1) & 3;
        if (i != 3) {
            mesh_quad_out(m, on_bay(a, d[i], s[i], y0), on_bay(a, d[j], s[j], y0), on_bay(a, d[j], s[j], y1), on_bay(a, d[i], s[i], y1), in, side);
        }
    }
    mesh_quad_out(m, on_bay(a, d0, s0, y1), on_bay(a, d1, s0, y1), on_bay(a, d1, s1, y1), on_bay(a, d0, s1, y1), in, top);
    mesh_quad_out(m, on_bay(a, d0, s0, y0), on_bay(a, d1, s0, y0), on_bay(a, d1, s1, y0), on_bay(a, d0, s1, y0), in, color_scale(side, 0.7f));
}

/** Storey of the store: grey boarded bays between piers of green marble, a white sill below, a row of yellow blocks above */
static void storey(mesh *m, float r, float y0, float y1, int blocks, unsigned int seed)
{
    const float half = PI / BAYS, d = r * cosf(half), l = r * sinf(half), pier = 0.062f, back = d - 0.07f;
    const float sill = y0 + SILL_H, lintel = y1 - 0.05f - LINTEL_H;
    for (int i = 0; i < BAYS; i++) {
        const float a = BAY_ANGLE(i), corner = a + half;
        const unsigned int own = seed + 40u * (unsigned int) i;
        const color_t green = color_vary(MARBLE_GREEN, own, 0.06f);
        const color_t gray = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xb0b0b4, own + 1, 0.03f));
        // the closed bay, set back
        const float t = back / d;
        mesh_quad_out(m, on_bay(a, back, -l * t, y0), on_bay(a, back, l * t, y0), on_bay(a, back, l * t, y1), on_bay(a, back, -l * t, y1), v3(CX, y0, CZ), gray);
        // sill and head of the bay
        bay_block(m, a, back, d + 0.012f, -l, l, y0, y0 + 0.045f, color_scale(green, 0.8f), green);
        bay_block(m, a, back, d - 0.012f, -l, l, y0 + 0.045f, sill, PATTERN_COLOR(PATTERN_MARBLE, 0xdce4dc), PATTERN_COLOR(PATTERN_MARBLE, 0xf0f4ec));
        bay_block(m, a, back, d - 0.004f, -l, l, y1 - 0.05f, y1, color_scale(green, 0.62f), green);
        for (int k = 0; k < blocks; k++) {
            const float w = 2 * (l - pier) / blocks, s = -l + pier + w * k, g = 0.006f;
            bay_block(m, a, back, d + 0.006f, s + (k ? g : 0), s + w - (k < blocks - 1 ? g : 0), lintel - (k == 0 || k == blocks - 1 ? 0.012f : 0), y1 - 0.05f,
                PATTERN_COLOR(PATTERN_STONE, color_vary(0xc4b478, own + 5 + (unsigned int) k, 0.09f)), 0x9a8c58);
        }
        bay_block(m, a, back, d - 0.004f, -l + pier, l - pier, lintel, y1 - 0.05f, 0x5c5434, 0x5c5434);
        // the pier on the corner, of a few blocks with a foot and a head
        {
            const int rows = y1 - y0 > 0.6f ? 5 : 4;
            for (int k = 0; k < rows; k++) {
                const float a0 = corner, h = (y1 - y0) / rows, w = pier - (k & 1 ? 0.004f : 0);
                bay_block(m, a0, r - 0.12f, r + 0.01f, -w, w, y0 + h * k, y0 + h * (k + 1) - 0.006f, color_vary(MARBLE_GREEN, own + 12 + (unsigned int) k, 0.13f), green);
            }
            bay_block(m, corner, r - 0.12f, r + 0.004f, -pier + 0.008f, pier - 0.008f, y0, y1, color_scale(green, 0.5f), green);
            bay_block(m, corner, r - 0.12f, r + 0.026f, -pier - 0.014f, pier + 0.014f, y0, y0 + 0.05f, color_scale(green, 0.92f), color_scale(green, 1.15f));
        }
        // the veins and specks of the marble
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 12; k++) {
            const unsigned int n = own + 17u * (unsigned int) k;
            const float y = y0 + 0.07f + (y1 - y0 - 0.11f) * rnd(n, 1), s = (rnd(n, 2) - 0.5f) * 1.6f * pier, w = 0.006f + 0.01f * rnd(n, 3), h = 0.006f + 0.012f * rnd(n, 4);
            mesh_quad_out(m, on_bay(corner, r + 0.0125f, s - w, y), on_bay(corner, r + 0.0125f, s + w * 0.6f, y - h * 0.5f), on_bay(corner, r + 0.0125f, s + w, y + h * 0.4f),
                on_bay(corner, r + 0.0125f, s - w * 0.4f, y + h), v3(CX, y, CZ), k % 3 ? 0xd4e0d0 : 0x344438);
        }
        mesh_set_detail(m, old);
    }
}

/** Round roof of clay tiles from radius r0 at y0 up to r1 at y1, bulging a little: columns of tiles that narrow upwards */
static void round_roof(mesh *m, float r0, float y0, float r1, float y1, float bulge, int columns, int rows, unsigned int seed)
{
    static const color_t FIRED[8] = { 0xc8603c, 0xb8502e, 0xd87850, 0xa84828, 0xd06a44, 0xc05834, 0xe08c64, 0x8c3c24 };
    float pr[7], ph[7];
    for (int i = 0; i < 7; i++) {
        const float f = i / 6.0f;
        pr[i] = r0 + (r1 - r0) * f;
        ph[i] = (y1 - y0) * f + bulge * 4 * f * (1 - f);
    }
    shape_lathe(m, CX, y0, CZ, pr, ph, 7, 60, TILED(0xc05c38), 0);
    // the thick lower edge and the shadow under it
    const float er[] = { r0 - 0.012f, r0, r0 }, eh[] = { -0.03f, -0.026f, 0 };
    shape_lathe(m, CX, y0, CZ, er, eh, 3, 60, TILED(0x9c4426), 0);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < columns; i++) {
        const float a = 2 * PI * i / columns, w = PI / columns;
        for (int k = 0; k < rows; k++) {
            const unsigned int own = seed + 61u * (unsigned int) i + (unsigned int) k * 7u;
            const float f0 = (k - (k ? 0.12f : 0.03f)) / rows, f1 = (k + 1.0f) / rows;
            const float ra = r0 + (r1 - r0) * f0, rb = r0 + (r1 - r0) * f1;
            const float ya = y0 + (y1 - y0) * f0 + bulge * 4 * f0 * (1 - f0), yb = y0 + (y1 - y0) * f1 + bulge * 4 * f1 * (1 - f1);
            color_t c = FIRED[(int) (rnd(own, 1) * 7.99f)];
            if (rnd(own, 2) < 0.03f) c = 0xe0b094; // bleached
            c = color_vary(c, own + 3, 0.05f);
            // a flat tile in the valley, a round one over the joint
            const float la = 0.012f, lb = 0.004f, turn = (rnd(own, 4) - 0.5f) * 0.12f * w;
#define AT(angle, radius, y) v3(CX + (radius) * cosf(angle), y, CZ + (radius) * sinf(angle))
            const vec3 in = v3(CX, y0 - 3, CZ);
            mesh_quad_out(m, AT(a - w, ra, ya + la), AT(a + w, ra, ya + la), AT(a + w, rb, yb + lb), AT(a - w, rb, yb + lb), in, color_scale(c, 0.62f));
            const float b = a + turn, v = w * 0.62f, u = w * 0.3f, ha = 0.022f + la, hb = 0.016f + lb;
            mesh_quad_out(m, AT(b - v, ra, ya + la), AT(b - u, ra, ya + ha), AT(b - u, rb, yb + hb), AT(b - v, rb, yb + lb), in, color_scale(c, 0.86f));
            mesh_quad_out(m, AT(b - u, ra, ya + ha), AT(b + u, ra, ya + ha), AT(b + u, rb, yb + hb), AT(b - u, rb, yb + hb), in, c);
            mesh_quad_out(m, AT(b + u, ra, ya + ha), AT(b + v, ra, ya + la), AT(b + v, rb, yb + lb), AT(b + u, rb, yb + hb), in, color_scale(c, 0.86f));
            // the tile's lower end
            mesh_quad_out(m, AT(b - v, ra, ya), AT(b + v, ra, ya), AT(b + u, ra, ya + ha), AT(b - u, ra, ya + ha), v3(CX, ya, CZ), color_scale(c, 0.55f));
#undef AT
        }
    }
    mesh_set_detail(m, old);
}

static void brick_pier(mesh *m, float x, float z, float half, float y0, float y1, int rows, unsigned int seed)
{
    const color_t base = PATTERN_COLOR(PATTERN_BRICK, 0xa09858);
    mesh_box_c(m, x, z, half - 0.004f, half - 0.004f, y0, y1, base, PATTERN_COLOR(PATTERN_STONE, BRICKS));
    int old = mesh_set_detail(m, 1);
    const float h = (y1 - y0) / rows;
    for (int face = 0; face < 4; face++) {
        const float yaw = PI / 2 * face, dx = cosf(yaw), dz = -sinf(yaw), ox = sinf(yaw), oz = cosf(yaw);
        for (int k = 0; k < rows; k++) {
            float s = -half - (k & 1 ? 0.045f : 0);
            while (s < half - 0.005f) {
                const unsigned int own = seed + 97u * (unsigned int) face + 31u * (unsigned int) k + (unsigned int) (int) ((s + 1) * 100);
                const float a = fmaxf(s, -half), b = fminf(s + 0.09f, half), g = 0.005f, d = half + 0.003f + 0.003f * rnd(own, 1);
                s += 0.09f;
                if (b - a < 0.012f) continue;
                const float ya = y0 + h * k + g, yb = y0 + h * (k + 1) - g;
                mesh_quad_out(m, v3(x + dx * (a + g) + ox * d, ya, z + dz * (a + g) + oz * d), v3(x + dx * (b - g) + ox * d, ya, z + dz * (b - g) + oz * d),
                    v3(x + dx * (b - g) + ox * d, yb, z + dz * (b - g) + oz * d), v3(x + dx * (a + g) + ox * d, yb, z + dz * (a + g) + oz * d), v3(x, ya, z),
                    PATTERN_COLOR(PATTERN_ROCK, color_vary(rnd(own, 2) < 0.2f ? 0xd4cc90 : BRICKS, own, 0.1f)));
            }
        }
    }
    mesh_set_detail(m, old);
}

static const color_t LINEN[4] = { 0xdcc490, 0xccac70, 0xe8d8b0, 0xc09c5c };

/** Tied sack of grain lying down, along yaw */
static void sack(mesh *m, float x, float y, float z, float yaw, float len, float r, unsigned int seed)
{
    const color_t c = CLOTH(color_vary(LINEN[(int) (rnd(seed, 1) * 3.99f)], seed, 0.05f));
    const int first = m->count;
    person_ball(m, v3(-0.05f * len, r * 0.86f, 0), len * 0.45f, r * 0.9f, r, 9, 6, c, color_scale(c, 0.7f));
    person_ball(m, v3(0.36f * len, r * 0.78f, 0), len * 0.15f, r * 0.36f, r * 0.42f, 6, 4, c, color_scale(c, 0.7f));
    person_ball(m, v3(0.5f * len, r * 0.76f, 0), len * 0.05f, r * 0.42f, r * 0.46f, 6, 3, c, color_scale(c, 0.7f));
    settle(m, first, -yaw, x, y, z);
}

/** The crate on its rope: bottom at y, turned by yaw; `full` of grain sacks */
static void crate(mesh *m, float y, float yaw, int full)
{
    const float h = 0.17f, k = CRATE_HALF, t = 0.022f;
    const int first = m->count;
    const color_t wood = TIMBER(0x5a4e3e);
    mesh_box_c(m, 0, 0, k - t, k - t, 0.01f, 0.05f, wood, SANDY(0xc4a880));
    for (int side = 0; side < 4; side++) {
        const float w = side & 1 ? k : k - t;
        for (int i = 0; i < 6; i++) {
            // upright boards
            const float a = -w + 2 * w * i / 6, b = -w + 2 * w * (i + 1) / 6 - 0.004f, d = side < 2 ? k - t : -k, top = h - 0.006f * rnd(77u + (unsigned int) (side * 6 + i), 1);
            const color_t c = color_vary(wood, 31u + (unsigned int) (side * 6 + i), 0.12f);
            if (side & 1) {
                mesh_box(m, d, 0, a, d + t, top, b, c, color_scale(c, 1.2f));
            } else {
                mesh_box(m, a, 0, d, b, top, d + t, c, color_scale(c, 1.2f));
            }
        }
    }
    // four ropes to the ring
    for (int i = 0; i < 4; i++) {
        const float sx = i & 1 ? 1.0f : -1.0f, sz = i & 2 ? 1.0f : -1.0f;
        decor_beam(m, v3(sx * (k - 0.012f), h - 0.05f, sz * (k - 0.012f)), v3(sx * 0.012f, h + 0.27f, sz * 0.012f), 0.012f, 0xb08838);
    }
    person_ball(m, v3(0, h + 0.28f, 0), 0.024f, 0.03f, 0.024f, 8, 5, 0x8c6828, 0x5c4418);
    if (full) {
        for (int i = 0; i < 4; i++) {
            sack(m, (i & 1 ? 0.07f : -0.07f), 0.06f, (i & 2 ? 0.07f : -0.07f), i * 1.3f, 0.19f, 0.06f, 300u + (unsigned int) i);
        }
        sack(m, -0.02f, 0.145f, 0.02f, 0.7f, 0.2f, 0.058f, 310);
        sack(m, 0.05f, 0.13f, -0.06f, 2.6f, 0.17f, 0.05f, 313);
    }
    settle(m, first, yaw, HOIST_X, y, HOIST_Z);
}

/** Rope of two colours from y0 up to y1 */
static void rope(mesh *m, float x, float z, float y0, float y1, float w, float twist)
{
    const int turns = 24;
    decor_beam(m, v3(x, y0, z), v3(x, y1, z), w * 0.86f, 0x5c4418);
    int old = mesh_set_detail(m, 1);
    const float h = (HOIST_Y - 0.3f) / turns;
    for (int i = -1; i <= turns; i++) {
        // the strands move along with the rope
        const float a = fmaxf(y0, y0 + h * (i + twist)), b = fminf(y1, a + h * 0.45f);
        if (b > a + 0.002f) {
            mesh_box_c(m, x, z, w, w, a, b, 0xa88438, 0xa88438);
        }
    }
    mesh_set_detail(m, old);
}

void models_granary(mesh *m, unsigned int seed)
{
    // ground of small cobbles, the red kerb, the dark floor under the store
    mesh_box(m, INSET, 0, INSET, 3 - INSET, 0.02f, 3 - INSET, STONE_DARK, COBBLES(0xdcceb0));
    mesh_box(m, 0.44f, 0.02f, 0.44f, 2.54f, 0.06f, 2.54f, PATTERN_COLOR(PATTERN_STONE, 0x8c2c1c), PATTERN_COLOR(PATTERN_STONE, 0x9c3826));
    mesh_flat(m, 0.475f, 0.475f, 2.505f, 2.505f, 0.063f, BOARDS(0x4c3c2c));
    for (int i = 0; i < 4; i++) {
        const float x = CX + (i & 1 ? 0.76f : -0.76f), z = CZ + (i & 2 ? 0.76f : -0.76f);
        brick_pier(m, x, z, 0.215f, 0.06f, 0.25f, 4, seed + 50u * (unsigned int) i);
        brick_pier(m, x, z, 0.178f, 0.25f, DRUM_Y, 14, seed + 50u * (unsigned int) i + 20);
    }
    // under the store: the round stair up to it with its doors, jars and sacks in the shade
    mesh_cylinder(m, CX, CZ, 0.36f, 0.06f, DRUM_Y, 20, PATTERN_COLOR(PATTERN_BRICK, 0x8c8454), 0x4c4430);
    shape_drum_arch(m, CX, CZ, 0.365f, PI / 4, 0.24f, 0.07f, 0.48f, DARK);
    shape_drum_arch(m, CX, CZ, 0.365f, -PI * 3 / 4, 0.24f, 0.07f, 0.48f, DARK);
    int old = mesh_set_detail(m, 1);
    sack(m, 0.72f, 0.064f, 1.3f, 1.4f, 0.27f, 0.085f, seed + 1);
    sack(m, 0.74f, 0.064f, 1.62f, 1.7f, 0.27f, 0.085f, seed + 2);
    sack(m, 0.73f, 0.2f, 1.46f, 1.5f, 0.27f, 0.08f, seed + 3);
    sack(m, 0.94f, 0.064f, 1.5f, 0.4f, 0.25f, 0.08f, seed + 4);
    sack(m, 1.4f, 0.064f, 0.74f, 0.1f, 0.27f, 0.085f, seed + 5);
    sack(m, 1.7f, 0.064f, 0.76f, -0.2f, 0.27f, 0.085f, seed + 6);
    for (int i = 0; i < 4; i++) {
        pot(m, 2.2f + 0.06f * (i & 1), 0.063f, 1.2f + 0.17f * i, 0.27f, 0.06f, 1, color_vary(0xa86844, seed + (unsigned int) i, 0.08f), 0);
    }
    tub(m, 1.35f, 0.063f, 2.25f, 0.11f, 0.13f, 0.19f, 0.03f, 12, TIMBER(0x8a6844), seed + 8);
    person_ball(m, v3(1.35f, 0.225f, 2.25f), 0.115f, 0.06f, 0.115f, 10, 5, 0xdcb868, 0xdcb868);
    mesh_set_detail(m, old);
    // the round slab with its moulding
    {
        const float r[] = { 1.3f, 1.4f, 1.445f, 1.455f, 1.445f, 1.4f, 1.3f };
        const float h[] = { 0, 0, 0.03f, 0.075f, 0.12f, 0.15f, 0.15f };
        shape_lathe(m, CX, DRUM_Y, CZ, r, h, 7, 60, PATTERN_COLOR(PATTERN_STONE, 0xccc07c), 0);
        mesh_cylinder(m, CX, CZ, 1.31f, DRUM_Y + 0.004f, LOWER_Y0, 40, 0x6a6244, PATTERN_COLOR(PATTERN_STONE, 0xb0a86c));
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 30; i++) {
            // joints between its stones
            const float a = 2 * PI * i / 30, w = 0.004f;
            const vec3 p = v3(CX + 1.458f * cosf(a - w), DRUM_Y + 0.03f, CZ + 1.458f * sinf(a - w)), q = v3(CX + 1.458f * cosf(a + w), DRUM_Y + 0.03f, CZ + 1.458f * sinf(a + w));
            mesh_quad_out(m, p, q, v3(q.x, DRUM_Y + 0.12f, q.z), v3(p.x, DRUM_Y + 0.12f, p.z), v3(CX, 1, CZ), 0x8a8050);
        }
        mesh_set_detail(m, old);
    }
    {
        // its underside: boards on beams
        const float r[] = { 0.3f, 1.31f }, h[] = { 0, 0 };
        shape_lathe(m, CX, DRUM_Y, CZ, r, h, 2, 40, BOARDS(0x6a5438), 0);
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 10; i++) {
            const float a = BAY_ANGLE(i) + PI / BAYS;
            decor_beam(m, v3(CX + 0.34f * cosf(a), DRUM_Y - 0.03f, CZ + 0.34f * sinf(a)), v3(CX + 1.32f * cosf(a), DRUM_Y - 0.03f, CZ + 1.32f * sinf(a)), 0.03f, TIMBER(0x6e5236));
        }
        // a lamp over each door of the stair
        for (int side = -1; side <= 1; side += 2) {
            const float x = CX + side * 0.34f, z = CZ + side * 0.34f;
            decor_beam(m, v3(x, DRUM_Y, z), v3(x, 0.72f, z), 0.005f, 0x2c241c);
            person_ball(m, v3(x, 0.7f, z), 0.035f, 0.02f, 0.035f, 8, 4, 0x9a6a3c, 0x6a4424);
            person_ball(m, v3(x, 0.735f, z), 0.012f, 0.024f, 0.012f, 6, 4, 0xf2c04a, 0xf2b443);
        }
        mesh_set_detail(m, old);
    }
    storey(m, LOWER_R, LOWER_Y0, LOWER_Y1, 7, seed + 100);
    round_roof(m, 1.475f, LOWER_Y1 + 0.02f, UPPER_R - 0.03f, UPPER_Y0 + 0.07f, 0.0f, 84, 4, seed + 200);
    {
        // boards under both eaves
        const float r[] = { UPPER_R - 0.1f, 1.465f }, h[] = { 0, 0 };
        shape_lathe(m, CX, LOWER_Y1 - 0.008f, CZ, r, h, 2, 60, 0x4c3020, 0);
        const float r2[] = { 0.7f, 1.07f };
        shape_lathe(m, CX, UPPER_Y1 - 0.02f, CZ, r2, h, 2, 60, 0x4c3020, 0);
    }
    storey(m, UPPER_R, UPPER_Y0, UPPER_Y1, 4, seed + 300);
    round_roof(m, 1.08f, UPPER_Y1 + 0.01f, 0.225f, UPPER_Y1 + 0.27f, 0.035f, 60, 8, seed + 400);
    // the hole in the top: a rim of tiles and the dark shaft
    {
        const float y = UPPER_Y1 + 0.27f, r[] = { 0.25f, 0.245f, 0.205f, 0.2f, 0.19f }, h[] = { -0.01f, 0.026f, 0.03f, 0, -0.2f };
        shape_lathe(m, CX, y, CZ, r, h, 5, 24, TILED(0x9c4c30), 0);
        disc(m, CX, y - 0.17f, CZ, 0.2f, 24, 0x14100c);
    }
    // the beam of the hoist lies on the roof and sticks out over the crate, with two stays from the eaves
    {
        const color_t wood = TIMBER(0xd89870);
        const float q = 0.7071f, r = 0.27f;
        decor_beam(m, v3(CX + r * q, UPPER_Y1 + 0.34f, CZ + r * q), v3(HOIST_X + 0.05f, HOIST_Y + 0.11f, HOIST_Z + 0.05f), 0.034f, wood);
        mesh_box_c(m, HOIST_X, HOIST_Z, 0.05f, 0.05f, HOIST_Y - 0.01f, HOIST_Y + 0.17f, wood, color_scale(wood, 1.1f));
        mesh_box_c(m, HOIST_X, HOIST_Z, 0.055f, 0.055f, HOIST_Y - 0.03f, HOIST_Y - 0.01f, 0x5c3820, 0x5c3820);
        for (int side = -1; side <= 1; side += 2) {
            const float a = PI / 4 + side * 0.3f;
            decor_beam(m, v3(CX + 1.0f * cosf(a), UPPER_Y1 + 0.1f, CZ + 1.0f * sinf(a)), v3(HOIST_X - 0.07f, HOIST_Y + 0.1f, HOIST_Z - 0.07f), 0.022f, wood);
        }
        // where the beam rests on the roof
        decor_beam(m, v3(CX + 0.62f, UPPER_Y1 + 0.17f, CZ + 0.84f), v3(CX + 0.84f, UPPER_Y1 + 0.17f, CZ + 0.62f), 0.04f, color_scale(wood, 0.8f));
    }
}

/**
 * Front half of a sack (or a loaf) in a bay looking along a: its middle at (d, s, y), half as long as `len`, r thick,
 * lying `tilt` out of the level. Only the side that is seen: there are hundreds of them, and they are built anew
 * with the hoist.
 */
static void half_sack(mesh *m, float a, float d, float s, float y, float len, float r, float tilt, int loaf, color_t c)
{
    enum { ALONG = 5, ROUND = 3 };
    static const float SACK[ALONG + 1][2] = { { -1, 0.2f }, { -0.86f, 0.78f }, { -0.3f, 1 }, { 0.3f, 0.96f }, { 0.74f, 0.5f }, { 1, 0.34f } };
    static const float LOAF[ALONG + 1][2] = { { -1, 0.05f }, { -0.7f, 0.7f }, { -0.25f, 0.98f }, { 0.25f, 0.98f }, { 0.7f, 0.7f }, { 1, 0.05f } };
    const float (*shape)[2] = loaf ? LOAF : SACK;
    vec3 p[ALONG + 1][ROUND + 1], n[ALONG + 1][ROUND + 1];
    for (int i = 0; i <= ALONG; i++) {
        for (int k = 0; k <= ROUND; k++) {
            const float b = PI * (-0.42f + 0.92f * k / ROUND), w = r * shape[i][1];
            const float out = w * cosf(b), up = w * sinf(b), at = shape[i][0] * len;
            p[i][k] = on_bay(a, d + out, s + at, y + up + at * tilt);
            const vec3 middle = on_bay(a, d - 0.2f * r, s + at * 0.75f, y + at * tilt);
            n[i][k] = v3_normalize(v3_sub(p[i][k], middle));
        }
    }
    for (int i = 0; i < ALONG; i++) {
        for (int k = 0; k < ROUND; k++) {
            mesh_quad_smooth(m, p[i][k], p[i][k + 1], p[i + 1][k + 1], p[i + 1][k], n[i][k], n[i][k + 1], n[i + 1][k + 1], n[i + 1][k], k ? c : color_scale(c, 0.72f));
        }
    }
}

/** What is stored in bay i of a storey: sacks and loaves heaped up to the lintel */
static void stored(mesh *m, int i, float r, float y0, float y1, unsigned int seed)
{
    static const color_t GRAIN[6] = { 0xd8ac60, 0xb88844, 0xe4c480, 0x9c6c30, 0xc89850, 0xe8d4a0 };
    const float half = PI / BAYS, d = r * cosf(half) - 0.055f, l = r * sinf(half) - 0.075f, a = BAY_ANGLE(i);
    const float bottom = y0 + SILL_H, top = y1 - 0.05f - LINTEL_H;
    mesh_quad_out(m, on_bay(a, d, -l, bottom), on_bay(a, d, l, bottom), on_bay(a, d, l, top), on_bay(a, d, -l, top), v3(CX, y0, CZ), 0x5c4018);
    // sacks lying every which way, the lower ones first, loaves tucked in between them
    const int columns = (int) (2 * l / 0.17f + 0.5f), rows = (int) ((top - bottom) / 0.075f + 0.5f);
    const float w = l / columns, h = (top - bottom - 0.03f) / rows;
    for (int k = 0; k < rows; k++) {
        for (int c = 0; c < columns; c++) {
            const unsigned int own = seed + (unsigned int) (k * 37 + c * 11);
            const float s = fmaxf(-l + w * 0.8f, fminf(l - w * 0.8f, -l + w + 2 * w * c + (k & 1 ? 0.55f : -0.35f) * w + (rnd(own, 5) - 0.5f) * 0.7f * w));
            const float y = bottom + h * k + (rnd(own, 6) - 0.4f) * h * 0.5f, r0 = h * (0.62f + 0.22f * rnd(own, 7));
            const float turned = rnd(own, 4) < 0.5f ? -1.0f : 1.0f;
            half_sack(m, a, d + 0.004f + 0.012f * rnd(own, 8), s, y + r0 * 0.9f, turned * w * (0.9f + 0.3f * rnd(own, 1)), r0, (rnd(own, 9) - 0.5f) * 0.5f, 0,
                CLOTH(color_vary(LINEN[(int) (rnd(own, 2) * 3.99f)], own, 0.06f)));
            if (rnd(own, 3) < 0.7f) {
                const color_t color = GRAIN[(int) (rnd(own, 2) * 5.99f)];
                const float b = h * (0.34f + 0.16f * rnd(own, 10));
half_sack(m, a, d + 0.026f, fmaxf(-l + b, fminf(l - b, s + (rnd(own, 11) - 0.5f) * 2.4f * w)), y + h * 0.9f, b * 1.25f, b * 0.8f, 0, 1, color);
            }
        }
    }
}

void models_granary_moving(mesh *m, int state, float t)
{
    const int full = state >> 1, working = state & MODEL_WORKING;
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4 && i < full; i++) {
        // from the left of the picture to the right, and the same behind
        for (int back = 0; back < 2; back++) {
            stored(m, i + 5 * back, LOWER_R, LOWER_Y0, LOWER_Y1, 40u + (unsigned int) i);
            stored(m, i + 5 * back, UPPER_R, UPPER_Y0, UPPER_Y1, 80u + (unsigned int) i);
        }
    }
    for (int i = 4; i < BAYS && full == 4; i += 5) {
        stored(m, i, LOWER_R, LOWER_Y0, LOWER_Y1, 60u + (unsigned int) i);
        stored(m, i, UPPER_R, UPPER_Y0, UPPER_Y1, 70u + (unsigned int) i);
    }
    mesh_set_detail(m, old);
    // the crate is filled on the ground, goes up under the beam turning on its rope, and comes down again
    const float up = working ? models_ease(t, 0.1f, 0.48f) - models_ease(t, 0.56f, 0.94f) : 0;
    const float y = 0.02f + 1.72f * up, x = HOIST_X, z = HOIST_Z;
    crate(m, y, -0.22f + 0.9f * up, working && t > 0.04f && t < 0.96f);
    rope(m, x, z, y + 0.47f, HOIST_Y - 0.03f, 0.016f, 0);
    // the second rope, by which it is pulled
    decor_beam(m, v3(x - 0.028f, y + 0.47f, z - 0.028f), v3(x - 0.028f, HOIST_Y - 0.03f, z - 0.028f), 0.009f, 0x5c4a20);
}
