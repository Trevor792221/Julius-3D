// The fort and its parade ground, from the game's pictures

#include "models_yards.h"
#include "models_person.h"

#define PI ((float) M_PI)
#define LIMESTONE 0xd8d0ac
#define POST 0x8a5a48

/** One side of the wall round the yard: big rough stones outside, smaller ones inside, a walk of slabs on top */
static void rampart(mesh *m, int side, float x0, float z0, float x1, float z1, float t, float h, unsigned int seed)
{
    // from its left end to its right end, seen from outside
    static const float OUT[4][2] = { { 0, 1 }, { 1, 0 }, { 0, -1 }, { -1, 0 } };
    const vec3 out = v3(OUT[side][0], 0, OUT[side][1]), in = v3(-out.x, 0, -out.z);
    const float ax = side == 0 || side == 3 ? x0 : x1, az = side < 2 ? z1 : z0;
    const float bx = side == 0 ? x1 : side == 2 ? x0 : ax, bz = side == 1 ? z0 : side == 3 ? z1 : az;
    models_block_face(m, ax, az, bx, bz, out, 0, h, 9, LIMESTONE, seed);
    const float ex = side & 1 ? 0 : (bx > ax ? t : -t), ez = side & 1 ? (bz > az ? t : -t) : 0;
    models_block_face(m, ax + in.x * t + ex, az + in.z * t + ez, bx + in.x * t - ex, bz + in.z * t - ez, in, 0, h, 8, color_scale(LIMESTONE, 0.72f), seed + 400);
    // grey slabs at the foot
    const float len = side & 1 ? z1 - z0 : x1 - x0;
    float s = 0.05f;
    for (int i = 0; s < len - 0.25f; i++) {
        unsigned int own = seed + 700u + (unsigned int) i;
        float w = 0.17f + 0.12f * rnd(own, 1), y = 0.06f + 0.05f * rnd(own, 2);
        if (rnd(own, 3) < 0.55f) {
            float px = ax + (bx - ax) * s / len, pz = az + (bz - az) * s / len, qx = ax + (bx - ax) * (s + w) / len, qz = az + (bz - az) * (s + w) / len;
            box(m, fminf(px, qx) - (side & 1 ? 0.028f : 0), 0, fminf(pz, qz) - (side & 1 ? 0 : 0.028f), fmaxf(px, qx) + (side & 1 ? 0.028f : 0), y, fmaxf(pz, qz) + (side & 1 ? 0 : 0.028f), ROCKY(color_vary(0xa09c90, own, 0.06f)));
        }
        s += w + 0.02f;
    }
    // merlons of single pale stones along the outer edge
    const int n = (int) (len / 0.235f);
    for (int i = 0; i <= n; i++) {
        unsigned int own = seed + 800u + (unsigned int) i;
        float f = (0.055f + (len - 0.11f) * i / n) / len, mx = ax + (bx - ax) * f + in.x * 0.05f, mz = az + (bz - az) * f + in.z * 0.05f;
        float along = 0.05f + 0.012f * rnd(own, 1), top = h + 0.075f + 0.02f * rnd(own, 2), hx = side & 1 ? 0.045f : along, hz = side & 1 ? along : 0.045f;
        color_t c = ROCKY(color_vary(0xf0eacc, own, 0.05f));
        box(m, mx - hx, h - 0.02f, mz - hz, mx + hx, top, mz + hz, c);
        int old = mesh_set_detail(m, 1);
        mesh_blob(m, mx, top - 0.004f, mz, hx * 1.05f, 0.016f, hz * 1.05f, c);
        mesh_set_detail(m, old);
    }
}

/** Gallery along x: a floor of planks on posts, its roof of red tiles on more posts */
static void gallery(mesh *m, float x0, float x1, float z0, float z1, float floor, float eave, float ridge, float inner, unsigned int seed)
{
    const color_t red = TILED(color_vary(0xc83c22, seed, 0.03f));
    const float zm = (z0 + z1) / 2, sign = inner > zm ? 1.0f : -1.0f;
    const int planks = 9;
    for (int i = 0; i < planks; i++) {
        float a = z0 + 0.06f + (z1 - z0 - 0.1f) * i / planks, b = z0 + 0.06f + (z1 - z0 - 0.1f) * (i + 1) / planks - 0.006f;
        box(m, x0 - 0.15f, floor - 0.03f, a, x1 - 0.04f, floor + 0.004f * (float) (i % 3), b, TIMBER(color_vary(0x8c5a40, seed + (unsigned int) i, 0.09f)));
    }
    decor_beam(m, v3(x0 - 0.15f, floor - 0.05f, inner - sign * 0.03f), v3(x1 - 0.04f, floor - 0.05f, inner - sign * 0.03f), 0.045f, TIMBER(0x6c4432));
    for (int i = 0; i < 5; i++) {
        float x = x0 + 0.1f + (x1 - x0 - 0.24f) * i / 4;
        decor_beam(m, v3(x, 0.04f, inner - sign * 0.03f), v3(x, eave + 0.02f, inner - sign * 0.03f), 0.038f, TIMBER(POST));
        if (i % 2 == 0) {
            float z = sign > 0 ? z0 + 0.17f : z1 - 0.17f;
            decor_beam(m, v3(x, floor, z), v3(x, eave + 0.05f, z), 0.036f, TIMBER(POST));
            decor_beam(m, v3(x, eave + 0.02f, inner - sign * 0.03f), v3(x, eave + 0.05f, z), 0.028f, TIMBER(0x6c4432));
            decor_beam(m, v3(x, eave, zm), v3(x, ridge - 0.02f, zm), 0.028f, TIMBER(0x6c4432));
        }
    }
    // rail towards the yard
    decor_beam(m, v3(x0 + 0.1f, floor + 0.13f, inner - sign * 0.03f), v3(x1 - 0.14f, floor + 0.13f, inner - sign * 0.03f), 0.018f, TIMBER(POST));
    models_tiles(m, v3(x0, eave, z1), v3(x1, eave, z1), v3(x1, ridge, zm), v3(x0, ridge, zm), red);
    models_tiles(m, v3(x1, eave, z0), v3(x0, eave, z0), v3(x0, ridge, zm), v3(x1, ridge, zm), red);
    int old = mesh_set_detail(m, 1);
    decor_beam(m, v3(x0 - 0.01f, ridge + 0.008f, zm), v3(x1 + 0.01f, ridge + 0.008f, zm), 0.032f, color_scale(red, 0.86f));
    for (int k = 0; k < 2; k++) {
        // boards along the gable
        float x = k ? x1 : x0;
        decor_beam(m, v3(x, eave - 0.012f, z1), v3(x, ridge - 0.012f, zm), 0.022f, TIMBER(0x6c4432));
        decor_beam(m, v3(x, eave - 0.012f, z0), v3(x, ridge - 0.012f, zm), 0.022f, TIMBER(0x6c4432));
    }
    mesh_set_detail(m, old);
}

/** Gateway in the side it looks out of: a frame of grey stone, a door of brown boards standing ajar */
static void gateway(mesh *m, float half, float h, int round)
{
    enum { N = 8 };
    const color_t grey = ROCKY(0xa4a294);
    // built with the wall at z = 0
    box(m, -half - 0.06f, 0, -0.02f, -half, h, 0.045f, grey);
    box(m, half, 0, -0.02f, half + 0.06f, h, 0.045f, grey);
    box(m, -half - 0.06f, h, -0.02f, half + 0.06f, h + 0.07f, 0.05f, ROCKY(0xb4b2a2));
    const float spring = h - half * 0.8f;
    box(m, -half, 0, -0.03f, half, h, 0.024f, 0x241c18);
    for (int i = 0; i < N; i++) {
        float a = PI * i / N, b = PI * (i + 1) / N, x0 = half * cosf(a), x1 = half * cosf(b), y0 = spring + half * 0.8f * sinf(a), y1 = spring + half * 0.8f * sinf(b);
        mesh_quad_out(m, v3(x0, y0, 0.03f), v3(x1, y1, 0.03f), v3(x1, h, 0.03f), v3(x0, h, 0.03f), v3(0, h / 2, -1), grey);
    }
    // half open: dark on the left, the leaf on the right
    const float left = round ? -half * 0.25f : -half * 0.45f;
    box(m, left, 0.01f, 0.02f, half - 0.002f, spring + half * 0.45f, 0.03f, BOARDS(0x9c6444));
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 2; k++) {
        box(m, left + 0.005f, 0.08f + 0.18f * k, 0.03f, half - 0.005f, 0.1f + 0.18f * k, 0.034f, 0x4a4440);
    }
    mesh_blob(m, left + 0.025f, 0.2f, 0.035f, 0.01f, 0.012f, 0.01f, 0xd0b060);
    mesh_set_detail(m, old);
    // the step
    box(m, -half - 0.03f, 0, 0, half + 0.03f, 0.018f, 0.11f, ROCKY(0xb0a898));
}

void models_fort(mesh *m, unsigned int seed)
{
    const float x0 = 0.19f, x1 = 2.7f, z0 = 0.22f, z1 = 2.9f, h = 0.95f, t = 0.36f;
    mesh_flat(m, 0, 0, 3, 3, 0.004f, TURFED(color_vary(0x5c7c20, seed, 0.03f)));
    patch(m, 1.5f, 0.007f, 1.55f, 1.44f, 1.47f, 18, SANDY(0xa49c70), seed + 1);
    for (int side = 0; side < 4; side++) {
        rampart(m, side, x0, z0, x1, z1, t, h, seed + 1000u * (unsigned int) side);
    }
    // dressed stones at the corners, long and short by turns
    for (int i = 0; i < 36; i++) {
        int right = i & 1, front = i & 2, row = i / 4;
        float cx = right ? x1 : x0, cz = front ? z1 : z0, sx = right ? 1.0f : -1.0f, sz = front ? 1.0f : -1.0f, a = row & 1 ? 0.13f : 0.08f, b = row & 1 ? 0.08f : 0.13f, y = h / 9 * row;
        box(m, fminf(cx + sx * 0.021f, cx - sx * a), y + 0.004f, fminf(cz + sz * 0.021f, cz - sz * b), fmaxf(cx + sx * 0.021f, cx - sx * a), y + h / 9 - 0.004f, fmaxf(cz + sz * 0.021f, cz - sz * b), ROCKY(color_vary(0xdcd6b8, seed + 900u + (unsigned int) i, 0.06f)));
    }
    // slabs along the tops of the four walls
    for (int side = 0; side < 4; side++) {
        float len = side & 1 ? z1 - z0 - 2 * t : x1 - x0, s = 0;
        for (int i = 0; s < len - 0.01f; i++) {
            unsigned int own = seed + 5000u + (unsigned int) (side * 50 + i);
            float w = fminf(len - s, 0.15f + 0.12f * rnd(own, 1));
            if (len - s - w < 0.08f) w = len - s;
            for (int k = 0; k < 2; k++) {
                float a = t / 2 * k, b = a + t / 2, y = h + 0.008f * rnd(own, 2 + k);
                color_t c = ROCKY(color_vary(0xdcd6bc, own + (unsigned int) k, 0.06f));
                if (side & 1) box(m, side == 1 ? x1 - b : x0 + a, h - 0.03f, z0 + t + s, side == 1 ? x1 - a : x0 + b, y, z0 + t + s + w, c);
                else box(m, x0 + s, h - 0.03f, side ? z0 + a : z1 - b, x0 + s + w, y, side ? z0 + b : z1 - a, c);
            }
            s += w;
        }
    }
    // the yard, open to the sky between the galleries
    mesh_flat(m, x0 + t, z0 + t, x1 - t, z1 - t, 0.03f, PATTERN_COLOR(PATTERN_PAVING, 0xa09878));
    patch(m, 1.6f, 0.034f, 1.5f, 0.5f, 0.35f, 11, SANDY(0xb8ac84), seed + 2);
    gallery(m, 0.58f, 2.43f, 2.1f, 2.88f, h + 0.012f, 1.25f, 1.5f, 2.14f, seed + 3);
    gallery(m, 0.58f, 2.43f, 0.28f, 1.1f, h + 0.012f, 1.25f, 1.5f, 1.06f, seed + 4);
    // rooms under them, behind walls of plaster with doors
    for (int k = 0; k < 2; k++) {
        float z = k ? 0.84f : 2.36f;
        box(m, x0 + t - 0.01f, 0, k ? z0 + t - 0.01f : z, x1 - t + 0.01f, h - 0.03f, k ? z : z1 - t + 0.01f, PLASTERED(0xb8a888));
        for (int i = 0; i < 4; i++) {
            float x = 0.8f + 0.44f * i, hw = i & 1 ? 0.045f : 0.06f, y = i & 1 ? 0.35f : 0.03f, top = i & 1 ? 0.5f : 0.45f;
            box(m, x - hw, y, z - 0.004f, x + hw, top, z + 0.004f, i & 1 ? WINDOW : BOARDS(0x6c4430));
            box(m, x - hw - 0.02f, top, z - 0.012f, x + hw + 0.02f, top + 0.03f, z + 0.012f, TIMBER(0x6c4432));
        }
    }
    // stairs of planks from the yard up to the gallery at the back
    for (int i = 0; i < 9; i++) {
        float y = 0.1f + (h - 0.1f) * i / 8.5f, z = 1.78f - 0.083f * i;
        box(m, 0.72f, y - 0.02f, z - 0.05f, 1.04f, y, z + 0.05f, TIMBER(color_vary(0xa87458, seed + (unsigned int) i, 0.08f)));
    }
    for (int k = 0; k < 2; k++) {
        decor_beam(m, v3(k ? 1.03f : 0.73f, 0.04f, 1.82f), v3(k ? 1.03f : 0.73f, h - 0.03f, 1.08f), 0.03f, TIMBER(0x6c4432));
    }
    int first = m->count;
    gateway(m, 0.12f, 0.45f, 1);
    settle(m, first, 0, 1.49f, 0, z1 + 0.012f);
    first = m->count;
    gateway(m, 0.115f, 0.5f, 0);
    settle(m, first, EAST, x1 + 0.012f, 0, 1.52f);
    // the yard's things: racks of shields and spears, barrels, sacks
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        float x = 1.3f + 0.1f * i;
        decor_beam(m, v3(x, 0.035f, 2.06f), v3(x + 0.012f, 0.62f, 2.12f), 0.011f, TIMBER(0xb08c58));
        mesh_blob(m, x + 0.012f, 0.65f, 2.12f, 0.012f, 0.035f, 0.007f, 0xc8ccd0);
    }
    cask(m, 2.2f, 0.03f, 1.2f, 0.15f, 0.06f, 0x8c5a34);
    cask(m, 2.23f, 0.03f, 1.35f, 0.13f, 0.055f, 0x7c5030);
    mesh_set_detail(m, old);
    // where the standard is planted
    stone_block(m, 1.8f, 1.4f, 2.0f, 1.6f, 0.03f, 0.12f, 0xd4ccb4, seed + 5);
    // fallen stones and flags of rock at the foot of the east wall
    static const float RUBBLE[][3] = { { 2.8f, 2.5f, 0.06f }, { 2.77f, 2.36f, 0.075f }, { 2.84f, 2.28f, 0.05f }, { 2.78f, 2.18f, 0.045f }, { 2.79f, 1.86f, 0.05f }, { 2.84f, 1.78f, 0.035f }, { 2.79f, 0.76f, 0.065f }, { 2.84f, 0.64f, 0.05f }, { 2.78f, 0.55f, 0.05f }, { 2.8f, 1.2f, 0.04f } };
    for (int i = 0; i < COUNT(RUBBLE); i++) {
        patch(m, RUBBLE[i][0], 0.01f, RUBBLE[i][1], RUBBLE[i][2] * 1.4f, RUBBLE[i][2] * 1.6f, 7, ROCKY(0xa09a94), seed + 20u + (unsigned int) i);
        rock(m, RUBBLE[i][0], 0, RUBBLE[i][1], RUBBLE[i][2], RUBBLE[i][2] * 0.8f, color_vary(i % 3 ? 0xb0a8a0 : 0xccc4ac, seed + (unsigned int) i, 0.06f), seed + 40u + (unsigned int) i);
    }
    // two sentries at the ends of the galleries
    for (int i = 0; i < 2; i++) {
        person p = person_living(PERSON_ARMOUR, HEAD_CREST, 0xb82818);
        person_build(m, 2.24f, h + 0.02f, i ? 0.62f : 2.44f, 0.24f, i ? 0.9f : 1.7f, &p);
    }
}

/** Worn earth with an uneven edge that wanders with `wild` harmonics, about (cx, cz) */
static void bare(mesh *m, float cx, float cz, float rx, float rz, float y, color_t c, unsigned int shape, float wild)
{
    enum { N = 44 };
    vec3 rim[N];
    for (int i = 0; i < N; i++) {
        float a = 2 * PI * i / N, r = 1;
        for (int k = 2; k < 9; k++) {
            r += wild / k * sinf(k * a + 6.28f * rnd(shape, k)) * (0.5f + rnd(shape, k + 20));
        }
        rim[i] = v3(cx + rx * r * cosf(a), y, cz + rz * r * sinf(a));
    }
    for (int i = 0; i < N; i++) {
        mesh_tri_out(m, v3(cx, y, cz), rim[i], rim[(i + 1) % N], v3(cx, -1, cz), c);
    }
}

void models_fort_ground(mesh *m, int size, unsigned int seed)
{
    const float s = (float) size, u = s / 4;
    mesh_flat(m, 0, 0, s, s, 0.004f, TURFED(color_vary(0x5c7c20, seed, 0.03f)));
    // the grass gives way to bare earth in many small steps, palest and reddest in the middle
    static const color_t TONE[] = { 0x64802a, 0x6c8430, 0x748838, 0x7c8c40, 0x849048, 0x8c9450, 0x969858, 0xa09c62, 0xaaa26a, 0xb4a874, 0xbcac7a, 0xc4b080, 0xccb686, 0xd4bc8c, 0xdac092, 0xe0c498 };
    for (int i = 0; i < COUNT(TONE); i++) {
        float r = 1.88f - 0.072f * i;
        bare(m, s / 2 + 0.01f * i, s / 2 + 0.03f, r * u, r * u * 0.97f, 0.0055f + 0.0009f * i, i < 5 ? TURFED(TONE[i]) : SANDY(TONE[i]), seed + 1 + (unsigned int) i / 6, 0.2f + 0.01f * i);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 230; i++) {
        // spots of every tone break up the edges
        unsigned int own = seed + 100u + (unsigned int) i;
        float a = 2 * PI * rnd(own, 1), q = sqrtf(rnd(own, 2)), r = 1.62f * u * q, x = s / 2 + r * cosf(a), z = s / 2 + r * sinf(a), w = (0.025f + 0.06f * rnd(own, 3)) * u;
        color_t c;
        if (q < 0.62f) c = rnd(own, 4) < 0.5f ? 0xdcac90 : (rnd(own, 4) < 0.85f ? 0xe8d0a4 : 0xcca084);
        else if (q < 0.8f) c = rnd(own, 4) < 0.5f ? 0xc0ac7c : 0xa4a05c;
        else c = rnd(own, 4) < 0.6f ? 0x748a38 : 0x8c9450;
        bare(m, x, z, w * (1 + rnd(own, 5)), w, 0.0185f + 0.00003f * i, SANDY(c), own, 0.35f);
    }
    for (int i = 0; i < 46; i++) {
        // pebbles, and tufts towards the edge
        unsigned int own = seed + 300u + (unsigned int) i;
        float x = 0.2f + (s - 0.4f) * rnd(own, 1), z = 0.2f + (s - 0.4f) * rnd(own, 2), far = fmaxf(fabsf(x - s / 2), fabsf(z - s / 2));
        if (far > 1.35f * u) leaves(m, x, 0.02f, z, 0.035f, 0.03f, 5, own);
        else rock(m, x, 0.01f, z, 0.012f + 0.012f * rnd(own, 3), 0.014f, 0xb0a088, own);
    }
    mesh_set_detail(m, old);
    // a border of little stones, light and dark
    const int n = size * 13;
    for (int side = 0; side < 4; side++) {
        for (int i = 0; i < n; i++) {
            unsigned int own = seed + 500u + (unsigned int) (side * 100 + i);
            float a = 0.02f + (s - 0.04f) * i / n, b = 0.02f + (s - 0.04f) * (i + 1) / n - 0.008f, e = side & 2 ? s - 0.055f : 0.02f, y = 0.022f + 0.01f * rnd(own, 1);
            color_t c = i % 2 ? ROCKY(color_vary(0xf8f0d8, own, 0.05f)) : ROCKY(color_vary(0x5c5444, own, 0.15f));
            if (i % 2 == 0) b -= 0.02f;
            if (side & 1) box(m, e, 0, a, e + 0.035f, y, b, c);
            else box(m, a, 0, e, b, y, e + 0.035f, c);
        }
    }
}
