// The mission post and the native huts, from the game's pictures

#include "models_yards.h"
#include "models_person.h"

#define PI ((float) M_PI)

// ---------------------------------------------------------------------------------------------
// Mission post: a white house with a lantern on its red roof, inside latticed walls; all of it at an angle to the plot

/** How far the house is turned on its plot */
#define MISSION_TURN 0.237f

/** Wall of the enclosure from (ax, az) to (bx, bz): lilac frames filled with a lattice of dark and pink holes, a white cap */
static void latticed(mesh *m, float ax, float az, float bx, float bz, float h, float pinkness, unsigned int seed)
{
    const float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz), half = 0.032f;
    int first = m->count;
    box(m, 0, 0, -half, len, h - 0.03f, half, PLASTERED(0xc6c4d0));
    box(m, -0.004f, h - 0.03f, -half - 0.008f, len + 0.004f, h, half + 0.008f, PLASTERED(0xfcfcf8));
    int old = mesh_set_detail(m, 1);
    const int columns = (int) ((len - 0.05f) / 0.055f), rows = 5;
    const float w = (len - 0.05f) / columns, y0 = 0.1f, step = (h - 0.045f - y0) / rows;
    for (int side = -1; side <= 1; side += 2) {
        // the framed panel is whiter than the wall
        float z = side * (half + 0.002f);
        mesh_quad_out(m, v3(0.018f, y0 - 0.012f, z), v3(len - 0.018f, y0 - 0.012f, z), v3(len - 0.018f, h - 0.036f, z), v3(0.018f, h - 0.036f, z), v3(len / 2, h / 2, 0), 0xe8e6ee);
        for (int i = 0; i < columns; i++) {
            for (int k = 0; k < rows; k++) {
                float x = 0.025f + w * (i + 0.5f) + (k & 1 ? w * 0.22f : -w * 0.22f), y = y0 + step * (k + 0.5f), hw = w * 0.27f, hh = step * 0.3f, q = side * (half + 0.004f);
                color_t c = rnd(seed, i * 7 + k * 3 + side) < pinkness ? 0xd8887c : 0x24222a;
                mesh_quad_out(m, v3(x - hw, y - hh, q), v3(x + hw, y - hh, q), v3(x + hw, y + hh, q), v3(x - hw, y + hh, q), v3(len / 2, h / 2, 0), c);
            }
        }
        // the frame stands out
        box(m, 0, y0 - 0.03f, side > 0 ? half : -half - 0.01f, len, y0 - 0.012f, side > 0 ? half + 0.01f : -half, 0xd4d2de);
    }
    mesh_set_detail(m, old);
    settle(m, first, atan2f(-dz, dx), ax, 0, az);
}

/** Post of the enclosure with a white cap */
static void capped(mesh *m, float x, float z, float half, float h)
{
    box(m, x - half, 0, z - half, x + half, h, z + half, PLASTERED(0xb8b6c0));
    box(m, x - half - 0.014f, h, z - half - 0.014f, x + half + 0.014f, h + 0.025f, z + half + 0.014f, PLASTERED(0xfcfcf8));
    mesh_blob(m, x, h + 0.035f, z, half * 0.9f, 0.022f, half * 0.9f, PLASTERED(0xfcfcf4));
}

void models_mission_post(mesh *m, unsigned int seed)
{
    const color_t white = PLASTERED(color_vary(0xfaf8f0, seed, 0.01f)), shade = PLASTERED(0xb4b0a8), red = TILED(color_vary(0xd4683c, seed + 1, 0.03f));
    mesh_flat(m, 0.005f, 0.005f, 1.995f, 1.995f, 0.004f, SANDY(color_vary(0xc4c68c, seed + 2, 0.03f)));
    int start = m->count, old;
    // the house, its front to +z; everything here is about the middle of the plot
    const float x0 = -0.52f, x1 = 0.68f, z0 = -0.42f, z1 = 0.58f, h = 0.69f, xm = (x0 + x1) / 2, zm = (z0 + z1) / 2;
    worn(m, xm, zm, 0.78f, 0.72f, 0xb8b084, seed + 3);
    box(m, x0, 0, z0, x1, h, z1 - 0.1f, white);
    // the front: a hall behind three arches
    const float spring = 0.32f, half = 0.125f;
    box(m, x0, 0, z1 - 0.1f, x1, 0.012f, z1, PATTERN_COLOR(PATTERN_PAVING, 0xe0a094));
    box(m, x0, spring + half + 0.02f, z1 - 0.1f, x1, h, z1, white);
    for (int i = 0; i < 3; i++) {
        enum { N = 8 };
        const float x = x0 + 0.21f + 0.39f * i;
        for (int k = 0; k < N; k++) {
            float u0 = -1 + 2.0f * k / N, u1 = -1 + 2.0f * (k + 1) / N, y0 = spring + half * sqrtf(1 - u0 * u0), y1 = spring + half * sqrtf(1 - u1 * u1), top = spring + half + 0.02f;
            mesh_quad_out(m, v3(x + u0 * half, y0, z1), v3(x + u1 * half, y1, z1), v3(x + u1 * half, top, z1), v3(x + u0 * half, top, z1), v3(x, y0, 0), white);
            mesh_quad_out(m, v3(x + u0 * half, y0, z1), v3(x + u1 * half, y1, z1), v3(x + u1 * half, y1, z1 - 0.1f), v3(x + u0 * half, y0, z1 - 0.1f), v3(x, 9, z1), shade);
        }
        float left = i ? x - 0.195f : x0, right = i < 2 ? x + 0.195f : x1;
        box(m, left, 0, z1 - 0.1f, x - half, spring + half + 0.02f, z1, white);
        box(m, x + half, 0, z1 - 0.1f, right, spring + half + 0.02f, z1, white);
        old = mesh_set_detail(m, 1);
        // dark behind the arch; a door in the first
        box(m, x - half, 0.012f, z1 - 0.104f, x + half, spring + half, z1 - 0.098f, i ? 0x3c3a38 : 0x4c4640);
        if (!i) {
            box(m, x - 0.075f, 0.012f, z1 - 0.1f, x + 0.075f, 0.34f, z1 - 0.09f, BOARDS(0x8c4c34));
        }
        for (int k = 0; k < N; k++) {
            float a = PI * k / N, b = PI * (k + 1) / N, r = half + 0.014f;
            decor_beam(m, v3(x + r * cosf(a), spring + r * sinf(a), z1 + 0.002f), v3(x + r * cosf(b), spring + r * sinf(b), z1 + 0.002f), 0.012f, 0xffffff);
        }
        mesh_set_detail(m, old);
    }
    // windows and a door on the other sides
    for (int i = 0; i < 3; i++) {
        float s = -0.3f + 0.3f * i;
        for (int face = 1; face < 4; face++) {
            float hw = (x1 - x0) / 2, hl = (z1 - z0) / 2;
            int first = m->count;
            if (face == 1 && i == 1) {
                boarded(m, face, hw, hl, 0.02f, 0, 0.07f, 0.32f, 0x6a3c28, white);
            } else {
                arched(m, face, hw, hl, s, 0.26f, 0.38f, 0.05f, 0.004f, WINDOW);
                old = mesh_set_detail(m, 1);
                hood(m, face, hw, hl, s, 0.38f, 0.056f, 0.02f, white);
                on_wall(m, face, hw, hl, s, 0.075f, 0.235f, 0.258f, 0.02f, white);
                mesh_set_detail(m, old);
            }
            settle(m, first, 0, xm, 0, zm);
        }
    }
    // a parapet with many little caps round a roof of red tiles that rises to the lantern
    const float lip = 0.045f;
    box(m, x0, h, z0, x1, h + 0.045f, z0 + lip, white);
    box(m, x0, h, z1 - lip, x1, h + 0.045f, z1, white);
    box(m, x0, h, z0, x0 + lip, h + 0.045f, z1, white);
    box(m, x1 - lip, h, z0, x1, h + 0.045f, z1, white);
    old = mesh_set_detail(m, 1);
    for (int side = 0; side < 4; side++) {
        int n = side & 1 ? 9 : 11;
        for (int i = 0; i < n; i++) {
            float s = (i + 0.5f) / n, x = side & 1 ? (side == 1 ? x1 - lip / 2 : x0 + lip / 2) : x0 + (x1 - x0) * s, z = side & 1 ? z0 + (z1 - z0) * s : (side ? z0 + lip / 2 : z1 - lip / 2);
            box(m, x - 0.024f, h + 0.045f, z - 0.024f, x + 0.024f, h + 0.075f, z + 0.024f, white);
            mesh_blob(m, x, h + 0.08f, z, 0.022f, 0.02f, 0.022f, PLASTERED(0xffffff));
        }
    }
    mesh_set_detail(m, old);
    const float lx0 = -0.2f, lx1 = 0.35f, lz0 = -0.28f, lz1 = 0.27f, top = h + 0.37f;
    int first = m->count;
    slopes(m, (x1 - x0) / 2 - lip, (z1 - z0) / 2 - lip, h + 0.012f, 0.27f, 0.27f, h + 0.075f, (lx0 + lx1) / 2 - xm, (lz0 + lz1) / 2 - zm, v3(0, 0, 0), red);
    settle(m, first, 0, xm, 0, zm);
    // the lantern: a wide arch of lattice in front, a flat top with a rim
    box(m, lx0, h, lz0, lx1, top, lz1, white);
    box(m, lx0 - 0.012f, h + 0.06f, lz0 - 0.012f, lx1 + 0.012f, h + 0.085f, lz1 + 0.012f, white);
    for (int side = 0; side < 4; side++) {
        enum { N = 10 };
        first = m->count;
        const float w = 0.185f, foot = h + 0.1f, rise = 0.17f, z = (lz1 - lz0) / 2 + 0.003f;
        for (int i = 0; i < N; i++) {
            float a = PI * i / N, b = PI * (i + 1) / N;
            mesh_tri_out(m, v3(0, foot, z), v3(w * cosf(a), foot + rise * sinf(a), z), v3(w * cosf(b), foot + rise * sinf(b), z), v3(0, foot, -1), WINDOW);
            old = mesh_set_detail(m, 1);
            decor_beam(m, v3((w + 0.01f) * cosf(a), foot + (rise + 0.01f) * sinf(a), z), v3((w + 0.01f) * cosf(b), foot + (rise + 0.01f) * sinf(b), z), 0.012f, 0xfffdf6);
            mesh_set_detail(m, old);
        }
        old = mesh_set_detail(m, 1);
        for (int k = 0; k < 9; k++) {
            // bars that cross, cut off by the arch
            float s = -w + 2 * w * (k + 0.5f) / 9, reach = rise * sqrtf(1 - s * s / (w * w));
            box(m, s - 0.0035f, foot, z, s + 0.0035f, foot + reach, z + 0.006f, 0xe8e6e0);
        }
        for (int k = 0; k < 4; k++) {
            float y = rise * (k + 0.4f) / 4, reach = w * sqrtf(1 - y * y / (rise * rise));
            box(m, -reach, foot + y - 0.0035f, z, reach, foot + y + 0.0035f, z + 0.007f, 0xe8e6e0);
        }
        mesh_set_detail(m, old);
        settle(m, first, EAST * side, (lx0 + lx1) / 2, 0, (lz0 + lz1) / 2);
    }
    box(m, lx0 - 0.02f, top, lz0 - 0.02f, lx1 + 0.02f, top + 0.02f, lz1 + 0.02f, PATTERN_COLOR(PATTERN_MARBLE, 0xf8f6ec));
    for (int side = 0; side < 4; side++) {
        float a = side & 1 ? (side == 1 ? lx1 : lx0) : 0, b = side & 1 ? 0 : (side ? lz0 : lz1);
        if (side & 1) box(m, a - 0.02f, top + 0.02f, lz0 - 0.02f, a + 0.02f, top + 0.04f, lz1 + 0.02f, white);
        else box(m, lx0 - 0.02f, top + 0.02f, b - 0.02f, lx1 + 0.02f, top + 0.04f, b + 0.02f, white);
    }
    // the enclosure: its front in line with the house, the gate open
    const float wall = 0.43f, front = 0.77f;
    latticed(m, -0.95f, front, -0.37f, front, wall, 0.25f, seed + 4);
    latticed(m, 0.13f, front, 0.77f, front, wall, 0.45f, seed + 5);
    latticed(m, 0.79f, front, 0.79f, 0.24f, wall, 0, seed + 6);
    latticed(m, 0.13f, front + 0.02f, -0.09f, front + 0.18f, wall - 0.05f, 0.75f, seed + 7);
    latticed(m, -0.37f, front + 0.02f, -0.29f, front + 0.2f, wall + 0.02f, 0.1f, seed + 8);
    capped(m, -0.37f, front, 0.045f, wall + 0.06f);
    capped(m, 0.13f, front, 0.045f, wall + 0.02f);
    capped(m, 0.79f, front, 0.045f, wall + 0.01f);
    // the back half of the east wall ends in a thick white post
    latticed(m, 0.86f, 0.0f, 0.68f, -0.76f, wall, 0, seed + 9);
    box(m, 0.82f, 0, -0.02f, 0.91f, wall + 0.03f, 0.06f, PLASTERED(0xf0eef4));
    capped(m, 0.68f, -0.76f, 0.045f, wall + 0.03f);
    patch(m, 0.77f, 0.009f, 0.14f, 0.1f, 0.12f, 8, PATTERN_COLOR(PATTERN_PAVING, 0xe0a094), seed + 10);
    patch(m, -0.2f, 0.009f, 0.69f, 0.15f, 0.15f, 8, PATTERN_COLOR(PATTERN_PAVING, 0xe0a094), seed + 11);
    settle(m, start, MISSION_TURN, 1, 0, 1);
    // the walls at the back and the west follow the plot
    latticed(m, 0.11f, 1.92f, 0.11f, 0.62f, wall, 0.15f, seed + 12);
    capped(m, 0.11f, 1.92f, 0.045f, wall + 0.03f);
    capped(m, 0.11f, 1.3f, 0.045f, wall + 0.03f);
    capped(m, 0.11f, 0.62f, 0.045f, wall + 0.03f);
    latticed(m, 0.11f, 0.62f, 0.35f, 0.34f, wall, 0.15f, seed + 13);
    capped(m, 0.35f, 0.34f, 0.045f, wall + 0.03f);
    latticed(m, 1.46f, 0.1f, 0.6f, 0.1f, wall, 0.15f, seed + 14);
    capped(m, 0.6f, 0.1f, 0.045f, wall + 0.03f);
    latticed(m, 0.6f, 0.1f, 0.35f, 0.34f, wall, 0.15f, seed + 15);
    // a long table with a peach cloth in the side yard, a pot of green before the wall
    first = m->count;
    box(m, -0.21f, 0.125f, -0.085f, 0.21f, 0.14f, 0.085f, 0xc8b4cc);
    box(m, -0.2f, 0.14f, -0.07f, 0.2f, 0.15f, 0.07f, CLOTH(0xf4b878));
    for (int k = -1; k <= 1; k += 2) {
        box(m, 0.21f * k - 0.02f, 0.135f, -0.09f, 0.21f * k + 0.02f, 0.165f, 0.09f, 0xe4d4e4);
        for (int i = -1; i <= 1; i += 2) {
            decor_beam(m, v3(0.13f * k - 0.03f, 0, 0.06f * i), v3(0.13f * k + 0.03f, 0.126f, 0.06f * i), 0.011f, 0x7c6488);
            decor_beam(m, v3(0.13f * k + 0.03f, 0, 0.06f * i), v3(0.13f * k - 0.03f, 0.126f, 0.06f * i), 0.011f, 0x7c6488);
        }
    }
    old = mesh_set_detail(m, 1);
    tub(m, 0.09f, 0.15f, 0.02f, 0.022f, 0.03f, 0.03f, 0.015f, 9, 0xb46438, seed + 16);
    mesh_blob(m, -0.06f, 0.165f, 0, 0.035f, 0.02f, 0.025f, 0xe8b050);
    mesh_set_detail(m, old);
    settle(m, first, 1.03f, 1.83f, 0, 0.36f);
    static const float R[] = { 0.03f, 0.05f, 0.055f, 0.045f }, H[] = { 0, 0.05f, 0.06f, 0.055f };
    shape_lathe(m, 1.7f, 0, 1.83f, R, H, 4, 10, 0xe89c64, 0);
    mesh_blob(m, 1.7f, 0.1f, 1.83f, 0.055f, 0.045f, 0.055f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x186838));
    leaves(m, 1.7f, 0.11f, 1.83f, 0.075f, 0.055f, 22, seed + 17);
}

// ---------------------------------------------------------------------------------------------
// Natives

#define BARK 0x7c6254
#define REED 0xa48a7c

/** Upright poles side by side from (ax, az) to (bx, bz); their tops run from ya to yb */
static void poles(mesh *m, float ax, float az, float bx, float bz, float ya, float yb, unsigned int seed)
{
    const float len = sqrtf((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
    const int n = (int) (len / 0.03f) + 1;
    for (int i = 0; i <= n; i++) {
        unsigned int own = seed + (unsigned int) i;
        float t = i / (float) n, x = ax + (bx - ax) * t, z = az + (bz - az) * t, lean = 0.012f * (rnd(own, 1) - 0.5f);
        decor_beam(m, v3(x, 0, z), v3(x + lean, ya + (yb - ya) * t + 0.014f * rnd(own, 2), z + lean), 0.017f + 0.004f * rnd(own, 3), TIMBER(color_vary(i % 3 ? BARK : 0x9c8272, own, 0.12f)));
    }
}

/** Roof of thin poles laid side by side from the edge a-b up to d-c, their ends sticking out unevenly */
static void pole_roof(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, unsigned int seed)
{
    vec3 mid = v3((a.x + c.x) / 2, 9, (a.z + c.z) / 2);
    mesh_quad_out(m, a, b, c, d, mid, 0x3c2e28);
    mesh_quad_out(m, a, b, c, d, v3(mid.x, -9, mid.z), THATCHED(color_scale(REED, 0.8f)));
    const int n = (int) (v3_length(v3_sub(b, a)) / 0.032f) + 1;
    for (int i = 0; i <= n; i++) {
        unsigned int own = seed + (unsigned int) i;
        float t = i / (float) n, over = 0.03f + 0.05f * rnd(own, 1), top = 0.01f + 0.04f * rnd(own, 2);
        vec3 p = v3_add(a, v3_scale(v3_sub(b, a), t)), q = v3_add(d, v3_scale(v3_sub(c, d), t)), dir = v3_normalize(v3_sub(p, q));
        p = v3_add(p, v3_scale(dir, over));
        q = v3_sub(q, v3_scale(dir, top));
        p.y += 0.012f, q.y += 0.012f;
        decor_beam(m, p, q, 0.017f, TIMBER(color_vary(i % 4 ? REED : 0xc4aa98, own, 0.13f)));
    }
}

/** Pale stones of all sizes at the (x, z, radius) triples */
static void white_stones(mesh *m, const float (*at)[3], int count, unsigned int seed)
{
    for (int i = 0; i < count; i++) {
        rock(m, at[i][0], 0, at[i][1], at[i][2], at[i][2] * 1.1f, color_vary(i % 3 ? 0xf4f0e0 : 0xe4dca0, seed + (unsigned int) i, 0.05f), seed + (unsigned int) i);
    }
}

/** Dome of reeds hanging over the wall of a round hut, a tuft on top */
static void reed_dome(mesh *m, float cx, float cz, float r, float eave, float top, unsigned int seed)
{
    static const float R[] = { 1.0f, 0.97f, 0.86f, 0.66f, 0.4f, 0.14f, 0.01f }, H[] = { 0, 0.16f, 0.44f, 0.7f, 0.89f, 0.985f, 1.0f };
    float rr[7], hh[7];
    for (int i = 0; i < 7; i++) {
        rr[i] = R[i] * r;
        hh[i] = eave + H[i] * (top - eave);
    }
    shape_lathe(m, cx, 0, cz, rr, hh, 7, 16, THATCHED(color_vary(0xb89a88, seed, 0.03f)), 0);
    // its dark underside
    for (int i = 0; i < 16; i++) {
        float a = 2 * PI * i / 16, b = 2 * PI * (i + 1) / 16;
        mesh_tri_out(m, v3(cx, eave + 0.05f, cz), v3(cx + r * cosf(a), eave, cz + r * sinf(a)), v3(cx + r * cosf(b), eave, cz + r * sinf(b)), v3(cx, 9, cz), 0x2c221c);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 150; i++) {
        // strands down the dome, hanging over the eave
        unsigned int own = seed + 100u + (unsigned int) i;
        float a = 2 * PI * (i + 0.7f * rnd(own, 1)) / 150, s = 0.006f + 0.005f * rnd(own, 2);
        int from = (int) (4 * rnd(own, 3)) + 1;
        vec3 last = v3(cx + rr[from] * cosf(a), hh[from] + 0.006f, cz + rr[from] * sinf(a));
        color_t c = THATCHED(color_vary(i % 3 ? 0xa48674 : 0xd0b4a0, own, 0.12f));
        for (int k = from - 1; k >= 0; k--) {
            vec3 p = v3(cx + rr[k] * 1.015f * cosf(a), hh[k] + 0.004f - (k ? 0 : 0.03f + 0.035f * rnd(own, 4)), cz + rr[k] * 1.015f * sinf(a));
            decor_beam(m, last, p, s, c);
            last = p;
        }
    }
    for (int i = 0; i < 7; i++) {
        float a = 2 * PI * i / 7;
        decor_beam(m, v3(cx, top - 0.01f, cz), v3(cx + 0.03f * cosf(a), top + 0.07f + 0.02f * rnd(seed, i), cz + 0.03f * sinf(a)), 0.013f, THATCHED(0xd8c0a4));
    }
    mesh_set_detail(m, old);
}

/** Round hut of poles, its doorway at angle `door`; the wider kind has its stones only in front */
void models_native_hut(mesh *m, int wide, unsigned int seed)
{
    const float cx = wide ? 0.55f : 0.58f, cz = wide ? 0.55f : 0.54f, r = wide ? 0.235f : 0.205f, eave = wide ? 0.26f : 0.24f, door = wide ? 1.75f : 0.42f;
    mesh_flat(m, 0, 0, 1, 1, 0.004f, TURFED(color_vary(0x6c8c28, seed, 0.04f)));
    patch(m, cx + 0.01f, 0.008f, cz + 0.05f, r + (wide ? 0.09f : 0.14f), r + (wide ? 0.08f : 0.14f), 14, SANDY(wide ? 0xb4b058 : 0xd4c88c), seed + 1);
    // a dark inside, seen through the doorway and between the poles
    shape_lathe(m, cx, 0, cz, (const float[]) { r - 0.03f, r - 0.03f }, (const float[]) { 0, eave + 0.02f }, 2, 16, 0x241c18, 0);
    const int n = wide ? 40 : 36;
    for (int i = 0; i < n; i++) {
        unsigned int own = seed + 10u + (unsigned int) i;
        float a = 2 * PI * i / n, off = fabsf(remainderf(a - door, 2 * PI));
        if (off < 0.3f) {
            continue;
        }
        float x = cx + cosf(a) * r, z = cz + sinf(a) * r, thick = off < 0.48f ? 0.024f : 0.017f + 0.006f * rnd(own, 1);
        decor_beam(m, v3(x, 0, z), v3(x, eave + 0.05f, z), thick, TIMBER(color_vary(i % 3 ? BARK : 0xa48a78, own, 0.13f)));
    }
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 2; k++) {
        // two hoops of withies hold the poles
        for (int i = 0; i < 24; i++) {
            float a = door + 0.36f + (2 * PI - 0.72f) * i / 24, b = door + 0.36f + (2 * PI - 0.72f) * (i + 1) / 24, y = eave * (k ? 0.72f : 0.3f);
            decor_beam(m, v3(cx + cosf(a) * (r + 0.012f), y, cz + sinf(a) * (r + 0.012f)), v3(cx + cosf(b) * (r + 0.012f), y, cz + sinf(b) * (r + 0.012f)), 0.009f, TIMBER(0x9c7c60));
        }
    }
    mesh_set_detail(m, old);
    // a mat before the doorway
    patch(m, cx + cosf(door) * (r + 0.03f), 0.012f, cz + sinf(door) * (r + 0.03f), 0.08f, 0.08f, 8, SANDY(0xe4d8a0), seed + 2);
    reed_dome(m, cx, cz, r + 0.045f, eave - 0.01f, wide ? 0.49f : 0.45f, seed + 3);
    if (wide) {
        static const float STONES[][3] = { { 0.8f, 0.84f, 0.05f }, { 0.87f, 0.78f, 0.038f }, { 0.74f, 0.88f, 0.03f }, { 0.94f, 0.66f, 0.022f }, { 0.96f, 0.6f, 0.018f }, { 0.1f, 0.88f, 0.042f }, { 0.15f, 0.92f, 0.02f }, { 0.85f, 0.88f, 0.022f }, { 0.9f, 0.14f, 0.02f } };
        white_stones(m, STONES, COUNT(STONES), seed + 4);
    } else {
        static const float STONES[][3] = { { 0.1f, 0.84f, 0.055f }, { 0.2f, 0.74f, 0.035f }, { 0.25f, 0.8f, 0.04f }, { 0.31f, 0.7f, 0.045f }, { 0.36f, 0.78f, 0.03f }, { 0.45f, 0.86f, 0.028f }, { 0.55f, 0.87f, 0.03f }, { 0.64f, 0.88f, 0.034f }, { 0.75f, 0.9f, 0.044f },
            { 0.83f, 0.82f, 0.03f }, { 0.88f, 0.72f, 0.026f }, { 0.93f, 0.58f, 0.024f }, { 0.9f, 0.34f, 0.035f }, { 0.92f, 0.12f, 0.04f }, { 0.86f, 0.2f, 0.024f }, { 0.24f, 0.32f, 0.026f } };
        white_stones(m, STONES, COUNT(STONES), seed + 4);
    }
    old = mesh_set_detail(m, 1);
    pot(m, cx - 0.3f, 0, cz + 0.02f, 0.09f, 0.035f, 0, 0xa86044, 0);
    for (int i = 0; i < 4; i++) {
        // firewood behind the hut
        decor_beam(m, v3(0.3f + 0.02f * (i % 2), 0.014f + 0.022f * (i / 2), 0.16f + 0.03f * i), v3(0.5f, 0.014f + 0.022f * (i / 2), 0.12f + 0.03f * i), 0.024f, TIMBER(color_vary(0x7c5c44, seed + (unsigned int) i, 0.1f)));
    }
    mesh_set_detail(m, old);
}

/** Rustic fence of rails, or of woven branches, along the points (x, z) */
static void hurdle(mesh *m, const float (*pt)[2], int count, int woven, unsigned int seed)
{
    const float h = 0.13f;
    for (int i = 0; i + 1 < count; i++) {
        float ax = pt[i][0], az = pt[i][1], dx = pt[i + 1][0] - ax, dz = pt[i + 1][1] - az;
        int n = (int) (sqrtf(dx * dx + dz * dz) / 0.13f) + 1, rails = woven ? 6 : 3;
        for (int k = 0; k <= n; k++) {
            float t = k / (float) n;
            decor_beam(m, v3(ax + dx * t, 0, az + dz * t), v3(ax + dx * t, h + 0.03f + 0.02f * rnd(seed, i * 9 + k), az + dz * t), 0.017f, TIMBER(BARK));
        }
        int old = mesh_set_detail(m, woven);
        for (int k = 0; k < rails; k++) {
            float y = 0.025f + (h - 0.03f) * k / (rails - 1), jig = 0.012f * (rnd(seed, i * 17 + k) - 0.5f);
            decor_beam(m, v3(ax - dx * 0.02f, y + jig, az - dz * 0.02f), v3(ax + dx * 1.02f, y - jig, az + dz * 1.02f), woven ? 0.015f : 0.02f, TIMBER(color_vary(k & 1 ? 0xb08c78 : 0x8c6c5a, seed + (unsigned int) (k + i * 8), 0.1f)));
        }
        mesh_set_detail(m, old);
    }
}

void models_native_meeting(mesh *m, unsigned int seed)
{
    mesh_flat(m, 0, 0, 2, 2, 0.004f, TURFED(color_vary(0x648428, seed, 0.03f)));
    // the yard: trodden sand, paler in the middle
    patch(m, 1.12f, 0.008f, 1.04f, 0.52f, 0.5f, 16, SANDY(0xc8b484), seed + 1);
    patch(m, 1.12f, 0.012f, 0.96f, 0.4f, 0.36f, 14, SANDY(0xf0d8b0), seed + 2);
    patch(m, 1.72f, 0.008f, 0.72f, 0.12f, 0.6f, 10, SANDY(0xc0b880), seed + 3);
    patch(m, 1.32f, 0.01f, 1.6f, 0.26f, 0.16f, 12, SANDY(0xc8b484), seed + 4);
    int first, old;
    // the tall hut at the back: walls of poles under one long slope
    const float bx0 = 0.38f, bx1 = 0.87f, bz0 = 0.34f, bz1 = 0.86f, high = 0.42f, low = 0.27f;
    box(m, bx0 + 0.02f, 0, bz0 + 0.02f, bx1 - 0.02f, low - 0.02f, bz1 - 0.02f, 0x2c221c);
    poles(m, bx0, bz1, bx1, bz1, high, low, seed + 10);
    poles(m, bx1, bz1, bx1, 0.74f, low, low, seed + 40);
    poles(m, bx1, 0.58f, bx1, bz0, low, low, seed + 60);
    poles(m, bx1, bz0, bx0, bz0, low, high, seed + 80);
    poles(m, bx0, bz0, bx0, bz1, high, high, seed + 100);
    pole_roof(m, v3(bx1 + 0.03f, low + 0.01f, bz1 + 0.03f), v3(bx1 + 0.03f, low + 0.01f, bz0 - 0.03f), v3(bx0 - 0.03f, high + 0.02f, bz0 - 0.03f), v3(bx0 - 0.03f, high + 0.02f, bz1 + 0.03f), seed + 120);
    old = mesh_set_detail(m, 1);
    decor_beam(m, v3(bx1 + 0.005f, 0.24f, 0.55f), v3(bx1 + 0.005f, 0.24f, 0.77f), 0.02f, TIMBER(0xb09480));
    mesh_set_detail(m, old);
    // the small hut with its gable to the yard
    first = m->count;
    const float hw = 0.17f, hl = 0.2f, eave = 0.2f, ridge = 0.34f;
    box(m, -hw + 0.02f, 0, -hl + 0.02f, hw - 0.02f, eave - 0.02f, hl - 0.02f, 0x2c221c);
    poles(m, -hw, hl, -0.05f, hl, eave, eave, seed + 140);
    poles(m, 0.06f, hl, hw, hl, eave, eave, seed + 150);
    poles(m, hw, hl, hw, 0, eave, ridge - 0.02f, seed + 160);
    poles(m, hw, 0, hw, -hl, ridge - 0.02f, eave, seed + 170);
    poles(m, -hw, hl, -hw, 0, eave, ridge - 0.02f, seed + 180);
    poles(m, -hw, 0, -hw, -hl, ridge - 0.02f, eave, seed + 190);
    poles(m, -hw, -hl, hw, -hl, eave, eave, seed + 200);
    pole_roof(m, v3(-hw - 0.04f, eave, hl + 0.03f), v3(hw + 0.04f, eave, hl + 0.03f), v3(hw + 0.04f, ridge, 0), v3(-hw - 0.04f, ridge, 0), seed + 210);
    pole_roof(m, v3(hw + 0.04f, eave, -hl - 0.03f), v3(-hw - 0.04f, eave, -hl - 0.03f), v3(-hw - 0.04f, ridge, 0), v3(hw + 0.04f, ridge, 0), seed + 230);
    settle(m, first, 0.37f, 0.655f, 0, 1.25f);
    // the hut with a round front
    const float cx0 = 1.28f, cx1 = 1.67f, cz0 = 0.14f, cz1 = 0.54f, cx = (cx0 + cx1) / 2, r = (cx1 - cx0) / 2, ce = 0.21f, top = 0.37f;
    box(m, cx0 + 0.02f, 0, cz0 + 0.02f, cx1 - 0.02f, ce, cz1, 0x2c221c);
    shape_sector_block(m, cx, cz1, 0, r - 0.02f, 0, PI, 0, ce, 0x2c221c, 0x2c221c);
    poles(m, cx1, cz1, cx1, cz0, ce, ce, seed + 250);
    poles(m, cx1, cz0, cx, cz0, ce, top - 0.03f, seed + 270);
    poles(m, cx, cz0, cx0, cz0, top - 0.03f, ce, seed + 280);
    poles(m, cx0, cz0, cx0, cz1, ce, ce, seed + 290);
    for (int i = 0; i <= 20; i++) {
        float a = PI * i / 20;
        if (a > 2.1f && a < 2.75f) {
            continue; // the doorway to the yard
        }
        unsigned int own = seed + 310u + (unsigned int) i;
        decor_beam(m, v3(cx + r * cosf(a), 0, cz1 + r * sinf(a)), v3(cx + r * cosf(a), ce + 0.02f, cz1 + r * sinf(a)), 0.019f, TIMBER(color_vary(i % 3 ? BARK : 0x9c8272, own, 0.12f)));
    }
    pole_roof(m, v3(cx1 + 0.04f, ce, cz1), v3(cx1 + 0.04f, ce, cz0 - 0.03f), v3(cx, top, cz0 - 0.03f), v3(cx, top, cz1), seed + 340);
    pole_roof(m, v3(cx0 - 0.04f, ce, cz0 - 0.03f), v3(cx0 - 0.04f, ce, cz1), v3(cx, top, cz1), v3(cx, top, cz0 - 0.03f), seed + 360);
    for (int i = 0; i < 10; i++) {
        float a = PI * i / 10, b = PI * (i + 1) / 10, o = r + 0.045f;
        mesh_tri_out(m, v3(cx + o * cosf(a), ce, cz1 + o * sinf(a)), v3(cx + o * cosf(b), ce, cz1 + o * sinf(b)), v3(cx, top + 0.01f, cz1), v3(cx, -9, cz1), THATCHED(color_vary(0xb09284, seed + (unsigned int) i, 0.06f)));
        mesh_tri_out(m, v3(cx + o * cosf(a), ce, cz1 + o * sinf(a)), v3(cx + o * cosf(b), ce, cz1 + o * sinf(b)), v3(cx, top, cz1), v3(cx, 9, cz1), 0x3c2e28);
    }
    for (int i = 0; i <= 22; i++) {
        float a = PI * i / 22, o = r + 0.065f + 0.025f * rnd(seed, i + 7);
        decor_beam(m, v3(cx + 0.012f * cosf(a), top + 0.015f, cz1 + 0.012f * sinf(a)), v3(cx + o * cosf(a), ce - 0.005f, cz1 + o * sinf(a)), 0.014f, TIMBER(color_vary(i % 3 ? REED : 0xc4aa98, seed + 380u + (unsigned int) i, 0.12f)));
    }
    // fences: rails before the small hut, woven branches at the other side of the way in
    static const float LEFT[][2] = { { 0.4f, 1.5f }, { 0.74f, 1.7f }, { 1.16f, 1.47f } }, RIGHT[][2] = { { 1.52f, 1.28f }, { 1.6f, 1.02f }, { 1.74f, 0.72f }, { 1.76f, 0.5f } };
    hurdle(m, LEFT, 3, 0, seed + 5);
    hurdle(m, RIGHT, 4, 1, seed + 6);
    // embers and grey ash with a wisp over it at the way in, pale stones
    patch(m, 1.48f, 0.012f, 1.5f, 0.17f, 0.15f, 12, ROCKY(0xb8c0a8), seed + 7);
    patch(m, 1.48f, 0.016f, 1.5f, 0.09f, 0.08f, 9, ROCKY(0xe4e8d8), seed + 8);
    static const float STONES[][3] = { { 1.36f, 1.4f, 0.032f }, { 1.33f, 1.5f, 0.026f }, { 1.38f, 1.6f, 0.03f }, { 1.48f, 1.66f, 0.034f }, { 1.6f, 1.62f, 0.028f }, { 1.65f, 1.52f, 0.032f }, { 1.6f, 1.4f, 0.026f }, { 1.83f, 0.84f, 0.05f }, { 1.86f, 0.92f, 0.03f }, { 1.1f, 1.68f, 0.03f }, { 1.02f, 1.72f, 0.022f }, { 1.02f, 0.76f, 0.028f }, { 1.09f, 0.72f, 0.024f } };
    white_stones(m, STONES, COUNT(STONES), seed + 9);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float a = 2 * PI * i / 5;
        decor_beam(m, v3(1.48f + 0.07f * cosf(a), 0.018f, 1.5f + 0.07f * sinf(a)), v3(1.48f, 0.05f, 1.5f), 0.02f, 0x3a2e26);
    }
    static const float POTS[][2] = { { 0.98f, 1.08f }, { 1.05f, 1.12f }, { 0.96f, 1.17f }, { 1.03f, 0.58f } };
    for (int i = 0; i < COUNT(POTS); i++) {
        pot(m, POTS[i][0], 0.012f, POTS[i][1], 0.09f + 0.02f * (i & 1), 0.035f, i & 1, i & 1 ? 0xe4d0a8 : 0xa86044, i & 1 ? 0 : 0xe4d0a8);
    }
    mesh_set_detail(m, old);
    // people in red
    static const float PEOPLE[][3] = { { 1.2f, 1.02f, 0.6f }, { 1.14f, 1.14f, 2.4f }, { 1.2f, 0.76f, 1.2f } };
    for (int i = 0; i < COUNT(PEOPLE); i++) {
        person p = person_living(i == 1 ? PERSON_LOIN : PERSON_TUNIC, HEAD_CURLS, i == 1 ? 0xe05840 : 0xd83c28);
        person_build(m, PEOPLE[i][0], 0.012f, PEOPLE[i][1], 0.21f, PEOPLE[i][2], &p);
    }
}
