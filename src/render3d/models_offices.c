// The four small public buildings of one tile: doctor, barber, prefecture and engineers' post

#include "models_yards.h"
#include "models_person.h"
#include "models_sacred.h"

#define CREAM 0xf0e4ac
#define KERB 0xf6eeba
#define PAVED 0xe89a94

/** The paved tile they stand on: a rim of pale stones round pink paving; `rim` is how wide it is */
static void paving(mesh *m, float rim, color_t stone, unsigned int seed)
{
    const float a = 0.02f, b = 0.98f, h = 0.03f;
    box(m, a + 0.02f, 0, a + 0.02f, b - 0.02f, h * 0.8f, b - 0.02f, PATTERN_COLOR(PATTERN_PAVING, color_vary(PAVED, seed, 0.03f)));
    int old = mesh_set_detail(m, 0), n = 9;
    for (int side = 0; side < 4; side++) {
        for (int i = 0; i < n; i++) {
            float s0 = a + (b - a - rim) * i / n, s1 = s0 + (b - a - rim) / n - 0.004f;
            color_t c = ROCKY(color_vary(stone, seed + (unsigned int) (side * n + i), 0.06f));
            // every side leaves the last corner to the next
            if (side == 0) box(m, s0, 0, a - 0.005f, s1, h, a + rim, c);
            else if (side == 1) box(m, b - rim, 0, s0, b + 0.005f, h, s1, c);
            else if (side == 2) box(m, s0 + rim, 0, b - rim, s1 + rim, h, b + 0.005f, c);
            else box(m, a - 0.005f, 0, s0 + rim, a + rim, h, s1 + rim, c);
        }
    }
    mesh_set_detail(m, old);
}

/** Gilded ornament on the front face (+z) at (x, y, z): a flower between two curling leaves */
static void gilding(mesh *m, float x, float y, float z, float s, color_t c)
{
    mesh_blob(m, x, y, z, s * 0.22f, s * 0.3f, s * 0.12f, c);
    for (int k = -1; k <= 1; k += 2) {
        for (int i = 0; i < 3; i++) {
            float a = 0.5f + 0.8f * i;
            vec3 p[3] = { v3(x, y - s * 0.2f, z), v3(x + k * s * 0.4f * sinf(a), y + s * 0.4f * cosf(a), z + s * 0.08f), v3(x + k * s * 0.62f * sinf(a + 0.35f), y + s * 0.6f * cosf(a + 0.35f), z) };
            const float w[3] = { s * 0.05f, s * 0.11f, s * 0.04f };
            person_tube(m, p, w, 3, 5, color_vary(c, (unsigned int) (i + 3 * k + 5), 0.1f));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Doctor: a cream temple-like house with three arches in front and a tiled porch at its side

void models_doctor(mesh *m, unsigned int seed)
{
    paving(m, 0.075f, KERB, seed);
    const float x0 = 0.1f, x1 = 0.79f, z0 = 0.09f, z1 = 0.86f, foot = 0.045f, up = 0.47f, w = x1 - x0, len = z1 - z0, hw = w / 2, hl = len / 2;
    const color_t stone = color_vary(CREAM, seed, 0.02f), pale = 0xfcf4d0;
    box(m, x0 - 0.03f, 0, z0 - 0.02f, x1 + 0.02f, foot, z1 + 0.05f, ROCKY(0xfff8dc));
    int first = m->count;
    walls(m, w, len, 0, up - foot, stone, 0, 0, seed + 1);
    // the arches: the middle one taller, white floor inside, posts between them
    for (int i = -1; i <= 1; i++) {
        float s = 0.165f * i, spring = i ? 0.19f : 0.24f;
        arched(m, 0, hw, hl, s, 0, spring, 0.052f, 0.005f, WINDOW);
        int old = mesh_set_detail(m, 1);
        hood(m, 0, hw, hl, s, spring, 0.056f, 0.02f, PLASTERED(pale));
        on_wall(m, 0, hw, hl, s, 0.05f, 0, 0.012f, 0.03f, 0xffffff);
        mesh_set_detail(m, old);
    }
    for (int i = 0; i < 4; i++) {
        float s = -0.2475f + 0.165f * i, d = 0.016f;
        box(m, s - 0.022f, 0, hl, s + 0.022f, up - foot, hl + d, PLASTERED(color_scale(stone, 1.03f)));
    }
    // the sides: pilasters, small windows, a door in the porch
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 5; i++) {
            float z = -hl + 0.03f + (len - 0.06f) * i / 4;
            if (side < 0 || (i != 2 && i != 3)) {
                box(m, side > 0 ? hw : -hw - 0.012f, 0, z - 0.022f, side > 0 ? hw + 0.012f : -hw, up - foot, z + 0.022f, PLASTERED(color_scale(stone, 0.98f)));
            }
        }
    }
    static const float WINDOWS[][2] = { { 3, -0.265f }, { 3, -0.09f }, { 3, 0.09f }, { 3, 0.265f }, { 2, -0.15f }, { 2, 0.15f }, { 1, 0.27f } };
    openings(m, hw, hl, WINDOWS, COUNT(WINDOWS), 0.15f, pale);
    boarded(m, 1, hw, hl, 0.04f, 0, 0.05f, 0.22f, 0x6a4024, ROCKY(0xe8dcb0));
    // the pier at the back corner
    box(m, hw, 0, -hl + 0.02f, hw + 0.1f, up - foot, -hl + 0.13f, PLASTERED(color_scale(stone, 0.96f)));
    settle(m, first, 0, (x0 + x1) / 2, foot, (z0 + z1) / 2);
    // the entablature in three courses, stepping out
    static const float COURSES[3][3] = { { 0, 0.03f, 0.015f }, { 0.03f, 0.065f, 0.006f }, { 0.065f, 0.095f, 0.032f } };
    for (int i = 0; i < 3; i++) {
        float d = COURSES[i][2];
        box(m, x0 - d, up + COURSES[i][0], z0 - d, x1 + d, up + COURSES[i][1], z1 + d, ROCKY(i == 1 ? color_scale(pale, 0.94f) : pale));
        box(m, x1, up + COURSES[i][0], z0 + 0.02f - d, x1 + 0.1f + d, up + COURSES[i][1], z0 + 0.13f + d, ROCKY(i == 1 ? color_scale(pale, 0.94f) : pale));
    }
    // the roof with dark tiles, its white gables with golden scrolls
    const float eaves = up + 0.095f, rise = 0.215f, xm = (x0 + x1) / 2, o = 0.03f;
    first = m->count;
    shape_roof(m, -hw, -hl, hw, hl, eaves, rise, SHAPE_ROOF_GABLE_Z, o, TILED(color_vary(0xa85e50, seed + 2, 0.03f)), PLASTERED(pale));
    settle(m, first, 0, xm, 0, (z0 + z1) / 2);
    for (int end = 0; end < 2; end++) {
        float z = end ? z0 - o : z1 + o;
        for (int k = -1; k <= 1; k += 2) {
            float slope = rise / hw;
            decor_board(m, v3(xm + k * (hw + o), eaves - o * slope + 0.02f, z), v3(xm, eaves + rise + 0.02f, z), 0.03f, 0.036f, ROCKY(pale));
        }
    }
    int old = mesh_set_detail(m, 1);
    first = m->count;
    gilding(m, 0, eaves + 0.08f, hl + 0.008f, 0.09f, 0xc8922c);
    for (int k = -1; k <= 1; k += 2) {
        gilding(m, k * 0.13f, eaves + 0.05f, hl + 0.008f, 0.06f, 0xb8842a);
    }
    settle(m, first, 0, xm, 0, (z0 + z1) / 2);
    mesh_set_detail(m, old);
    // the porch: two columns, a beam, a little gable of pink tiles
    const float pz0 = 0.36f, pz1 = 0.68f, px = 0.915f, top = 0.33f;
    box(m, x1, 0, pz0 - 0.03f, px + 0.03f, foot, pz1 + 0.03f, ROCKY(0xf4e8bc));
    column(m, px - 0.01f, pz0 + 0.02f, foot, top, 0.021f, COL_TUSCAN, stone);
    column(m, px - 0.01f, pz1 - 0.02f, foot, top, 0.021f, COL_TUSCAN, stone);
    box(m, x1, top, pz0 - 0.005f, px + 0.015f, top + 0.035f, pz1 + 0.005f, ROCKY(0xd8cc98));
    first = m->count;
    shape_roof(m, x1 - 0.02f, pz0, px + 0.01f, pz1, top + 0.035f, 0.095f, SHAPE_ROOF_GABLE_X, 0.02f, TILED(0xd08478), PLASTERED(0xd8cc9c));
}

// ---------------------------------------------------------------------------------------------
// Barber: two wings under one flat roof round a small yard with a tiled canopy

void models_barber(mesh *m, unsigned int seed)
{
    paving(m, 0.05f, KERB, seed);
    const float top = 0.63f, w = 0.42f, d = 0.41f, ex = -0.03f, ez = -0.06f;
    const color_t white = 0xf6f0dc, stone = 0xdcd09c, red = 0xa83a2c;
    int start = m->count, first;
    // the white wing on the left with its niche
    const float aw = (w + ex) / 2, al = (d + 0.4f) / 2;
    first = m->count;
    walls(m, 2 * aw, 2 * al, 0, top, white, 0, 0, seed + 1);
    box(m, -aw - 0.012f, 0, al - 0.01f, aw + 0.004f, 0.17f, al + 0.03f, ROCKY(0xc4c0b0));
    box(m, -aw - 0.016f, 0.17f, al - 0.01f, aw + 0.008f, 0.19f, al + 0.04f, ROCKY(0xf0ecdc));
    arched(m, 0, aw, al, 0, 0.19f, 0.36f, 0.085f, 0.004f, PLASTERED(0xfffaf0));
    arched(m, 0, aw, al, 0.022f, 0.19f, 0.34f, 0.055f, 0.006f, WINDOW);
    hood(m, 0, aw, al, 0, 0.37f, 0.115f, 0.03f, red);
    int old = mesh_set_detail(m, 1);
    box(m, -0.062f, 0.19f, al, -0.038f, 0.36f, al + 0.022f, PLASTERED(0xffffff));
    pot(m, 0.03f, 0.19f, al + 0.018f, 0.075f, 0.022f, 1, 0xc87848, 0);
    mesh_set_detail(m, old);
    static const float LEFT[][2] = { { 3, 0.2f }, { 3, -0.05f }, { 3, -0.28f }, { 2, 0 } };
    openings(m, aw, al, LEFT, COUNT(LEFT), 0.3f, 0xf0ead4);
    settle(m, first, 0, (-w + ex) / 2, 0, (0.4f - d) / 2);
    // the wing at the back, squared stone at its end
    const float bw = (w - ex) / 2, bl = (d + ez) / 2;
    first = m->count;
    walls(m, 2 * bw, 2 * bl, 0, top, white, 0, 0, seed + 2);
    static const float BACK[][2] = { { 2, -0.1f }, { 2, 0.12f } };
    openings(m, bw, bl, BACK, COUNT(BACK), 0.3f, 0xf0ead4);
    settle(m, first, 0, (w + ex) / 2, 0, (ez - d) / 2);
    box(m, 0.22f, 0, ez - 0.13f, w + 0.008f, top, ez + 0.06f, MASONRY(stone));
    box(m, w - 0.05f, 0, -d - 0.006f, w + 0.008f, top, ez, MASONRY(stone));
    // the shop under its red arch, a white pillar on each side, the counter in the dark
    box(m, ex, 0, 0.33f, ex + 0.05f, 0.44f, 0.4f, PLASTERED(0xfffaf0));
    box(m, ex, 0, ez, ex + 0.05f, 0.44f, ez + 0.05f, PLASTERED(0xf0ead8));
    {
        const float z0 = ez + 0.05f, z1 = 0.33f, zm = (z0 + z1) / 2, half = (z1 - z0) / 2, x = ex + 0.004f;
        mesh_quad_out(m, v3(x, 0.03f, z0), v3(x, 0.03f, z1), v3(x, 0.34f, z1), v3(x, 0.34f, z0), v3(-1, 0.2f, zm), WINDOW);
        for (int i = 0; i < 8; i++) {
            // the flat brick arch
            float u0 = -1 + 0.25f * i, u1 = u0 + 0.25f, y0 = 0.4f - 0.09f * u0 * u0, y1 = 0.4f - 0.09f * u1 * u1, d1 = ex + 0.03f;
            vec3 in = v3(-1, 0.3f, zm);
            mesh_quad_out(m, v3(d1, y0 - 0.045f, zm + half * u0), v3(d1, y1 - 0.045f, zm + half * u1), v3(d1, y1, zm + half * u1), v3(d1, y0, zm + half * u0), in,
                color_vary(red, seed + (unsigned int) i, 0.08f));
            mesh_quad_out(m, v3(x + 0.001f, 0.3f, zm + half * u0), v3(x + 0.001f, 0.3f, zm + half * u1), v3(x + 0.001f, y1 - 0.04f, zm + half * u1), v3(x + 0.001f, y0 - 0.04f, zm + half * u0),
                in, WINDOW);
        }
        old = mesh_set_detail(m, 1);
        box(m, x, 0.03f, z0 + 0.03f, x + 0.03f, 0.13f, zm - 0.02f, TIMBER(0x6a4428));
        pot(m, x + 0.018f, 0.13f, z0 + 0.07f, 0.06f, 0.018f, 1, 0xe8e0c8, 0);
        pot(m, x + 0.018f, 0.13f, z0 + 0.12f, 0.045f, 0.018f, 0, 0xc87848, 0);
        mesh_set_detail(m, old);
    }
    first = m->count;
    pent(m, -0.42f, -ez, 0, 0.135f, 0.535f, 0.425f, 0xd8764a);
    settle(m, first, EAST, ex, 0, 0);
    // the roof: a rim of pale stone round tan plaster, dark soffit
    {
        const float o = 0.045f, x0 = -w - o, x1 = w + o, z0 = -d - o, z1 = 0.4f + o, xi = ex + o, zi = ez + 0.06f + o, h = 0.04f, r = 0.045f;
        const float part[2][4] = { { x0, z0, xi, z1 }, { xi, z0, x1, zi } };
        const color_t rim = ROCKY(0xe0d8c4), tan = SANDY(0xecba80);
        for (int i = 0; i < 2; i++) {
            const float *p = part[i];
            mesh_box(m, p[0], top, p[1], p[2], top + h * 0.75f, p[3], rim, tan);
            mesh_quad_out(m, v3(p[0], top, p[1]), v3(p[2], top, p[1]), v3(p[2], top, p[3]), v3(p[0], top, p[3]), v3(0, 2, 0), 0x6a6050);
        }
        const float edge[6][4] = { { x0, z0, x1, z0 + r }, { x0, z0, x0 + r, z1 }, { x0, z1 - r, xi, z1 }, { xi - r, zi - r, xi, z1 }, { xi - r, zi - r, x1, zi }, { x1 - r, z0, x1, zi } };
        for (int i = 0; i < 6; i++) {
            box(m, edge[i][0], top + 0.005f, edge[i][1], edge[i][2], top + h + 0.0005f * i, edge[i][3], rim);
        }
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 11; i++) {
            // the ends of the roof beams
            float s = -w + 0.02f + 0.08f * i;
            box(m, -w - 0.03f, top - 0.022f, s, -w, top, s + 0.03f, TIMBER(0x7a5c40));
            box(m, s, top - 0.022f, -d - 0.03f, s + 0.03f, top, -d, TIMBER(0x7a5c40));
            if (s < ex - 0.03f) {
                box(m, s, top - 0.022f, 0.4f, s + 0.03f, top, 0.43f, TIMBER(0x7a5c40));
            }
        }
        mesh_set_detail(m, old);
    }
    // the yard: a slab of white stone, a stone bench with flowers and a bowl
    box(m, ex + 0.05f, 0, 0.05f, ex + 0.26f, 0.018f, 0.4f, ROCKY(0xfffefa));
    box(m, 0.24f, 0, 0.02f, 0.41f, 0.1f, 0.13f, ROCKY(0xf4ecc0));
    box(m, 0.23f, 0.1f, 0.01f, 0.42f, 0.115f, 0.14f, ROCKY(0xfff8d8));
    shrub(m, 0.21f, 0.0f, 0.045f, 0.045f, 0, seed + 4);
    shrub(m, 0.27f, 0.115f, 0.05f, 0.05f, 0, seed + 5);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 12; i++) {
        float a = 6.283f * rnd(seed + 6, i), r = 0.05f * rnd(seed + 7, i);
        mesh_blob(m, 0.27f + r * cosf(a), 0.2f + 0.03f * rnd(seed + 8, i), 0.055f + r * sinf(a), 0.013f, 0.012f, 0.013f, i & 1 ? 0x8890d8 : 0xb8b8f0);
    }
    float br[] = { 0.018f, 0.034f, 0.04f, 0.03f }, bh[] = { 0, 0.018f, 0.034f, 0.03f };
    shape_lathe(m, 0.36f, 0.115f, 0.075f, br, bh, 4, 12, 0xe89048, 0);
    disc(m, 0.36f, 0.143f, 0.075f, 0.034f, 10, 0x6a3418);
    mesh_set_detail(m, old);
    settle(m, start, -0.11f, 0.465f, 0.026f, 0.475f);
}

// ---------------------------------------------------------------------------------------------
// Prefecture: a guardhouse under a barrel roof, open in front, with its lamp and its banner

#define POLE_X 0.5f
#define POLE_Z 0.46f

void models_prefecture(mesh *m, unsigned int seed)
{
    paving(m, 0.1f, 0xeeeab8, seed);
    const float hw = 0.215f, hl = 0.2f, spring = 0.32f, vault = 0.14f, y0 = 0.024f;
    const color_t wood = 0xd0a068, dark = 0x54402e, pale = 0xfcf0c0;
    int first = m->count;
    // three closed walls of upright boards, the front an arch between two piers
    box(m, -hw, 0, -hl, hw, spring, -hl + 0.02f, TIMBER(dark));
    box(m, -hw, 0, -hl, -hw + 0.02f, spring, hl - 0.02f, TIMBER(dark));
    box(m, hw - 0.02f, 0, -hl, hw, spring, hl - 0.02f, TIMBER(dark));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 8; i++) {
        float s = -hl + 0.02f + (2 * hl - 0.04f) * i / 7;
        for (int side = -1; side <= 1; side += 2) {
            box(m, side > 0 ? hw : -hw - 0.007f, 0, s - 0.007f, side > 0 ? hw + 0.007f : -hw, spring, s + 0.007f, TIMBER(color_vary(0x7a5c40, seed + (unsigned int) i, 0.1f)));
        }
        float x = -hw + 0.02f + (2 * hw - 0.04f) * i / 7;
        box(m, x - 0.007f, 0, -hl - 0.007f, x + 0.007f, spring, -hl, TIMBER(color_vary(0x7a5c40, seed + 9 + (unsigned int) i, 0.1f)));
    }
    mesh_set_detail(m, old);
    on_wall(m, 1, hw, hl, -0.02f, 0.03f, 0.14f, 0.23f, 0.009f, WINDOW);
    on_wall(m, 3, hw, hl, -0.02f, 0.03f, 0.14f, 0.23f, 0.009f, WINDOW);
    mesh_flat(m, -hw, -hl, hw, hl, 0.004f, 0x4a3426);
    for (int k = -1; k <= 1; k += 2) {
        float x = k * (hw - 0.035f);
        box(m, x - 0.035f, 0, hl - 0.05f, x + 0.035f, spring, hl, TIMBER(wood));
        float e = k * (hw + 0.004f);
        box(m, e - 0.014f, 0, hl - 0.03f, e + 0.014f, spring, hl + 0.012f, PLASTERED(pale));
    }
    // the barrel roof
    enum { N = 12 };
    vec3 p[N + 1], q[N + 1];
    const float o = 0.05f, f = hl + 0.05f, b = -hl - 0.035f, t = 0.028f;
    for (int i = 0; i <= N; i++) {
        float a = (float) M_PI * (1 - (float) i / N), ca = cosf(a), sa = sinf(a);
        p[i] = v3(ca * (hw + o), spring - 0.02f + sa * (vault + 0.02f), 0);
        q[i] = v3(ca * (hw + o - 0.02f), p[i].y - t, 0);
    }
    for (int i = 0; i < N; i++) {
        vec3 u = p[i], v = p[i + 1], r = q[i], s = q[i + 1], in = v3(0, 0, 0);
        mesh_quad_out(m, v3(u.x, u.y, b), v3(v.x, v.y, b), v3(v.x, v.y, f), v3(u.x, u.y, f), in, TILED(color_vary(0xcc6034, seed + 2, 0.03f)));
        mesh_quad_out(m, v3(r.x, r.y, b), v3(s.x, s.y, b), v3(s.x, s.y, f), v3(r.x, r.y, f), v3(0, 3, 0), PLASTERED(0xf4ead8));
        for (int end = 0; end < 2; end++) {
            float z = end ? b : f;
            mesh_quad_out(m, v3(u.x, u.y, z), v3(v.x, v.y, z), v3(s.x, s.y, z), v3(r.x, r.y, z), v3(0, 0.3f, end ? 1 : -1), PLASTERED(end ? 0x8a6a48 : pale));
        }
        // the arch over the front and the closed back
        mesh_tri_out(m, v3(0, spring - 0.03f, -hl), v3(r.x * 0.93f, r.y, -hl), v3(s.x * 0.93f, s.y, -hl), v3(0, 0, 1), TIMBER(dark));
        float k0 = 0.74f, k1 = 0.78f;
        vec3 l0 = v3(r.x * k0, spring - 0.06f + (r.y - spring + 0.06f) * k1, hl - 0.012f), l1 = v3(s.x * k0, spring - 0.06f + (s.y - spring + 0.06f) * k1, hl - 0.012f);
        mesh_quad_out(m, v3(r.x * 0.93f, r.y, hl - 0.012f), v3(s.x * 0.93f, s.y, hl - 0.012f), l1, l0, v3(0, 0.2f, -2), PLASTERED(0xfff8e4));
        old = mesh_set_detail(m, 1);
        for (int k = 0; k < 6; k++) {
            // courses of tiles
            float z = b + (f - b) * (k + 0.5f) / 6;
            if (i > 0 && i < N - 1) {
                decor_beam(m, v3(u.x, u.y + 0.002f, z), v3(v.x, v.y + 0.002f, z), 0.003f, 0xb4522c);
            }
        }
        mesh_set_detail(m, old);
    }
    // inside: a red back wall, a rack of buckets, ladders and axes, a bench
    box(m, -hw + 0.02f, 0, -hl + 0.02f, hw - 0.02f, spring, -hl + 0.03f, PLASTERED(0x8c4038));
    old = mesh_set_detail(m, 1);
    box(m, -0.12f, 0.1f, 0.02f, 0.13f, 0.115f, 0.1f, TIMBER(0xe8dcc8));
    for (int k = 0; k < 4; k++) {
        float x = k & 1 ? 0.11f : -0.1f, z = k & 2 ? 0.09f : 0.03f;
        box(m, x - 0.008f, 0, z - 0.008f, x + 0.008f, 0.1f, z + 0.008f, TIMBER(0x6a4428));
    }
    for (int i = 0; i < 3; i++) {
        tub(m, -0.07f + 0.075f * i, 0.115f, 0.06f, 0.02f, 0.028f, 0.045f, 0.01f, 10, 0xd8b03c, seed + (unsigned int) i);
    }
    for (int k = -1; k <= 1; k += 2) {
        decor_beam(m, v3(-0.1f + 0.03f * k, 0, 0.0f), v3(-0.08f + 0.03f * k, 0.33f, -hl + 0.05f), 0.007f, TIMBER(0xc09060));
    }
    for (int i = 1; i < 7; i++) {
        float u = i / 7.0f, y = 0.33f * u, z = (-hl + 0.05f) * u;
        decor_beam(m, v3(-0.13f + 0.02f * u, y, z), v3(-0.07f + 0.02f * u, y, z), 0.006f, TIMBER(0xd0a070));
    }
    for (int i = 0; i < 2; i++) {
        // axes
        float x = 0.05f + 0.06f * i;
        decor_beam(m, v3(x, 0.02f, -0.1f), v3(x + 0.01f, 0.27f, -hl + 0.04f), 0.006f, TIMBER(0xb88858));
        decor_board(m, v3(x + 0.008f, 0.24f, -hl + 0.045f), v3(x + 0.05f, 0.24f, -hl + 0.045f), 0.01f, 0.045f, 0xb4bcc4);
    }
    mesh_set_detail(m, old);
    settle(m, first, 0.28f, 0.58f, y0, 0.38f);
    // the low red wall of its side yard, with a trough and tools
    static const float WALL[][2] = { { 0.36f, 0.64f }, { 0.17f, 0.66f }, { 0.16f, 0.3f }, { 0.3f, 0.22f } };
    stone_wall(m, WALL, 4, 0.04f, y0, 0.09f, 0xa85850, seed + 20);
    box(m, 0.22f, y0, 0.36f, 0.3f, y0 + 0.055f, 0.56f, TIMBER(0x6e3c30));
    mesh_flat(m, 0.23f, 0.37f, 0.29f, 0.55f, y0 + 0.056f, 0x3a5a78);
    pot(m, 0.34f, y0, 0.55f, 0.11f, 0.035f, 1, 0x9a4c3c, 0);
    // the lamp post: white above, black below, gilded leaves round the lamp
    {
        const float x = 0.86f, z = 0.87f;
        float pr[] = { 0.032f, 0.032f, 0.018f, 0.015f }, ph[] = { 0, 0.02f, 0.035f, 0.17f };
        shape_lathe(m, x, y0, z, pr, ph, 4, 10, 0xf4f4f8, 0);
        float qr[] = { 0.0155f, 0.014f, 0.03f, 0.03f }, qh[] = { 0, 0.13f, 0.15f, 0.16f };
        shape_lathe(m, x, y0 + 0.17f, z, qr, qh, 4, 10, 0x34343a, 2);
        float gr[] = { 0.018f, 0.026f, 0.02f, 0.004f }, gh[] = { 0, 0.02f, 0.045f, 0.06f };
        shape_lathe(m, x, y0 + 0.33f, z, gr, gh, 4, 8, 0xf2c04a, 0);
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 6; i++) {
            float a = 1.0472f * i, c = cosf(a), s = sinf(a);
            decor_beam(m, v3(x + 0.02f * c, y0 + 0.325f, z + 0.02f * s), v3(x + 0.05f * c, y0 + 0.36f, z + 0.05f * s), 0.006f, 0xd8b440);
        }
        mesh_set_detail(m, old);
    }
    // the pole of the banner on the roof
    decor_beam(m, v3(POLE_X, 0.42f, POLE_Z), v3(POLE_X, 0.92f, POLE_Z), 0.009f, TIMBER(0xd8a870));
    decor_beam(m, v3(POLE_X - 0.14f, 0.87f, POLE_Z), v3(POLE_X + 0.14f, 0.87f, POLE_Z), 0.009f, TIMBER(0xd8a870));
    mesh_blob(m, POLE_X, 0.93f, POLE_Z, 0.016f, 0.02f, 0.016f, 0xe0b848);
}

void models_prefecture_moving(mesh *m, int state, float t)
{
    // the red banner of the vigiles
    const float z = POLE_Z + 0.03f;
    models_cloth(m, v3(POLE_X - 0.125f, 0.87f, z), v3(POLE_X + 0.125f, 0.87f, z), v3(0, -0.27f, 0.045f), v3(0.1f, 0, 1), state & MODEL_WORKING ? 0.045f : 0.012f, t,
        0xe81c14, 0xc01410);
}

// ---------------------------------------------------------------------------------------------
// Engineers' post: a square office with a red arch over its door and pilasters down its sides

#define FLAG_X 0.36f
#define FLAG_Z 0.63f
#define OFFICE_TOP 0.6f

void models_engineers_post(mesh *m, unsigned int seed)
{
    paving(m, 0.045f, KERB, seed);
    const float x0 = 0.12f, x1 = 0.8f, z0 = 0.06f, z1 = 0.82f, foot = 0.115f, up = 0.49f, hw = (x1 - x0) / 2, hl = (z1 - z0) / 2, xm = (x0 + x1) / 2, zm = (z0 + z1) / 2;
    const color_t stone = color_vary(0xf0dcb8, seed, 0.02f), pale = 0xfcf4e0, red = 0xb04030;
    // the plinth of rough stones, steps in front
    box(m, x0 - 0.03f, 0, z0 - 0.02f, x1 + 0.05f, foot, z1 + 0.04f, ROCKY(0xd0c4a4));
    int old = mesh_set_detail(m, 1), first;
    for (int side = 0; side < 4; side++) {
        int n = 11;
        for (int i = 0; i < n; i++) {
            unsigned int s = seed + 30 + (unsigned int) (side * n + i);
            float half = side & 1 ? hl + 0.03f : hw + 0.04f, w = half / n;
            int start = m->count;
            on_wall(m, side, hw + 0.04f, hl + 0.03f, -half + (2 * i + 1) * w, w * 0.88f, 0.03f + 0.012f * rnd(s, 1), foot - 0.008f - 0.012f * rnd(s, 2), 0.005f, ROCKY(color_vary(0xb0a488, s, 0.16f)));
            settle(m, start, 0, xm + 0.01f, 0, zm + 0.01f);
        }
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < 4; i++) {
        box(m, 0.3f, 0, z1 + 0.03f, 0.63f, foot * (4 - i) / 4, z1 + 0.055f + 0.028f * i, ROCKY(color_vary(0xfffaf0, seed + (unsigned int) i, 0.02f)));
    }
    box(m, 0.255f, 0, z1 + 0.03f, 0.3f, foot + 0.01f, z1 + 0.11f, ROCKY(0xd8ccac));
    box(m, 0.63f, 0, z1 + 0.03f, 0.675f, foot + 0.01f, z1 + 0.11f, ROCKY(0xd8ccac));
    // the office
    first = m->count;
    walls(m, 2 * hw, 2 * hl, 0, up - foot, stone, 0, 0, seed + 1);
    const float ds = 0.02f, spring = 0.215f, r = 0.095f;
    arched(m, 0, hw, hl, ds, 0, spring, r + 0.012f, 0.004f, ROCKY(0xa8a498));
    arched(m, 0, hw, hl, ds, 0.17f, spring, r - 0.012f, 0.008f, WINDOW_GLASS);
    on_wall(m, 0, hw, hl, ds, r - 0.012f, 0, 0.16f, 0.008f, TIMBER(0xb8c0bc));
    hood(m, 0, hw, hl, ds, spring, r + 0.03f, 0.036f, red);
    old = mesh_set_detail(m, 1);
    on_wall(m, 0, hw, hl, ds, 0.004f, 0, 0.3f, 0.011f, 0x6c706c);
    for (int k = -1; k <= 1; k += 2) {
        // the bars of the fanlight
        decor_beam(m, v3(ds, 0.17f, hl + 0.01f), v3(ds + k * 0.06f, 0.27f, hl + 0.01f), 0.004f, 0xd8d8cc);
        on_wall(m, 0, hw, hl, ds + k * 0.06f, 0.0035f, 0.17f, 0.265f, 0.0095f, 0xc8c8bc);
    }
    on_wall(m, 0, hw, hl, ds, r, 0.158f, 0.172f, 0.014f, ROCKY(0xe4dcc4));
    for (int k = -1; k <= 1; k += 2) {
        for (int i = 0; i < 2; i++) {
            on_wall(m, 0, hw, hl, ds + k * 0.042f, 0.028f, 0.015f + 0.072f * i, 0.075f + 0.072f * i, 0.01f, 0x98a09c);
        }
    }
    mesh_set_detail(m, old);
    // pilasters with dark bays between them; the back has windows
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 6; i++) {
            float z = -hl + 0.045f + (2 * hl - 0.09f) * i / 5, e = side * hw;
            if (i < 5) {
                on_wall(m, side > 0 ? 1 : 3, hw, hl, z + (2 * hl - 0.09f) / 10, 0.022f, 0.03f, up - foot - 0.02f, 0.003f, 0x4a3a2c);
            }
            box(m, side > 0 ? e : e - 0.022f, 0, z - 0.038f, side > 0 ? e + 0.022f : e, up - foot, z + 0.038f, PLASTERED(color_vary(0xdcc49c, seed + 40 + (unsigned int) i, 0.05f)));
        }
        // the front corners: a slim white column
        column(m, side * (hw - 0.01f), hl + 0.012f, 0, up - foot, 0.02f, COL_TUSCAN, pale);
        box(m, side * 0.25f - 0.03f, 0, hl, side * 0.25f + 0.03f, up - foot, hl + 0.01f, PLASTERED(stone));
    }
    static const float BACK[][2] = { { 2, -0.18f }, { 2, 0 }, { 2, 0.18f } };
    openings(m, hw, hl, BACK, COUNT(BACK), 0.17f, pale);
    settle(m, first, 0, xm, foot, zm);
    // white cornice, a band of red brick, the flat plastered roof
    box(m, x0 - 0.03f, up, z0 - 0.03f, x1 + 0.045f, up + 0.022f, z1 + 0.045f, ROCKY(pale));
    box(m, x0 - 0.01f, up + 0.022f, z0 - 0.01f, x1 + 0.025f, OFFICE_TOP - 0.01f, z1 + 0.025f, 0x7c2c20);
    old = mesh_set_detail(m, 1);
    for (int side = 0; side < 4; side++) {
        for (int i = 0; i < 12; i++) {
            float half = side & 1 ? hl + 0.018f : hw + 0.018f, w = half / 12;
            int start = m->count;
            on_wall(m, side, hw + 0.018f, hl + 0.018f, -half + (2 * i + 1) * w, w * 0.7f, up + 0.03f, OFFICE_TOP - 0.022f, 0.006f, color_vary(0xc05438, seed + 60 + (unsigned int) (side * 12 + i), 0.12f));
            settle(m, start, 0, xm + 0.0075f, 0, zm + 0.0075f);
        }
    }
    mesh_set_detail(m, old);
    mesh_box(m, x0 - 0.018f, OFFICE_TOP - 0.02f, z0 - 0.018f, x1 + 0.033f, OFFICE_TOP, z1 + 0.033f, 0xc85c3c, 0xc85c3c);
    mesh_box(m, x0 + 0.012f, OFFICE_TOP - 0.01f, z0 + 0.012f, x1 + 0.003f, OFFICE_TOP + 0.008f, z1 + 0.003f, 0xe8dcb8, SANDY(0xfcecc0));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 14; i++) {
        // weathered patches
        patch(m, x0 + 0.08f + 0.5f * rnd(seed + 5, i), OFFICE_TOP + 0.0088f + 0.0002f * i, z0 + 0.08f + 0.58f * rnd(seed + 6, i), 0.05f, 0.03f, 7,
            SANDY(i & 1 ? 0xf0cc98 : 0xfffae4), seed + (unsigned int) i);
    }
    // the drawing table of the engineers
    box(m, 0.52f, OFFICE_TOP + 0.05f, 0.3f, 0.66f, OFFICE_TOP + 0.06f, 0.4f, TIMBER(0xc89a60));
    for (int k = 0; k < 4; k++) {
        float x = k & 1 ? 0.65f : 0.53f, z = k & 2 ? 0.39f : 0.31f;
        box(m, x - 0.006f, OFFICE_TOP, z - 0.006f, x + 0.006f, OFFICE_TOP + 0.05f, z + 0.006f, TIMBER(0x8a6238));
    }
    mesh_flat(m, 0.55f, 0.32f, 0.63f, 0.38f, OFFICE_TOP + 0.0615f, 0xfcf6e0);
    mesh_set_detail(m, old);
    // the pole of the blue flag with its cross bar
    decor_beam(m, v3(FLAG_X, OFFICE_TOP, FLAG_Z), v3(FLAG_X, 1.16f, FLAG_Z), 0.009f, TIMBER(0xc89058));
    decor_beam(m, v3(FLAG_X - 0.14f, 1.11f, FLAG_Z), v3(FLAG_X + 0.14f, 1.11f, FLAG_Z), 0.009f, TIMBER(0xc89058));
    mesh_blob(m, FLAG_X, 1.17f, FLAG_Z, 0.016f, 0.02f, 0.016f, 0xe0b848);
}

void models_engineers_post_moving(mesh *m, int state, float t)
{
    const float z = FLAG_Z + 0.03f;
    models_cloth(m, v3(FLAG_X - 0.125f, 1.11f, z), v3(FLAG_X + 0.125f, 1.11f, z), v3(0, -0.27f, 0.045f), v3(0.1f, 0, 1), state & MODEL_WORKING ? 0.045f : 0.012f, t,
        0x2244e0, 0x1c34b4);
}
