// Rocks, after the pictures of the game for each climate: heaps of stones on one tile, outcrops with grass, moss
// or sand on their flanks on 2x2 and 3x3 tiles, and the bare crags that stand on the hills

#include "models_plants.h"

#include "models_dwellings.h"
#include "models_internal.h"

#define PI_F 3.14159265f

#define CRAG(c) PATTERN_COLOR(PATTERN_CRAG, c)
#define ACROSS (1 / 42.43f) // see models_plants.c
#define UPWARD (1 / 36.74f)

#define PICTURES 14
#define SINGLE 8 // the first pictures are of one tile, the next four of 2x2 and the last two of 3x3
#define MAX_CELLS 20

typedef struct {
    float x, foot, top, half; // in pixels of the picture, from its middle and from its lowest corner
    color_t color;
} mark;

// heaps of stones, the same in the central and the desert climate
static const mark STONES[SINGLE][5] = {
    { { -2, 22, 29, 8, 0xb4aa94 }, { 11, 15, 23, 7, 0x8a8674 }, { -13, 16, 24, 6, 0x9c947e }, { -4, 11, 20, 9, 0xd0c4aa } },
    { { 4, 20, 34, 6, 0x5e4a36 }, { -11, 19, 25, 6, 0x9a9a8a }, { 8, 13, 23, 9, 0x94948a }, { -6, 10, 20, 7, 0x4e4a42 } },
    { { -2, 20, 26, 6, 0xc0aa8c }, { -9, 14, 23, 8, 0xc4a684 }, { 6, 13, 22, 7, 0xceb08c }, { 0, 7, 14, 5, 0x9a846a } },
    { { 0, 17, 36, 8, 0xd4c4a4 }, { -9, 16, 32, 5, 0xc8b898 }, { 14, 14, 21, 5, 0x8e8c7a }, { 5, 11, 23, 7, 0xb8ae92 }, { -13, 12, 20, 6, 0x9c9a88 } },
    { { 11, 18, 23, 8, 0xa0a08e }, { 0, 14, 20, 6, 0x4a4a46 }, { -9, 12, 20, 7, 0xd2ccb8 }, { 4, 9, 14, 5, 0xb0aa98 } },
    { { -14, 22, 34, 7, 0xc49c70 }, { 5, 20, 31, 9, 0xceaa7c }, { -4, 13, 23, 6, 0xc4a47c }, { 13, 13, 21, 8, 0xc8ae88 } },
    { { 0, 20, 28, 8, 0x524c44 }, { 14, 16, 21, 8, 0xa8a290 }, { -14, 15, 21, 7, 0x9e9a88 }, { 6, 12, 18, 7, 0xaea48e }, { -4, 7, 13, 6, 0xa49c88 } },
    { { 0, 21, 27, 8, 0xaca490 }, { -13, 15, 23, 8, 0xb49a88 }, { 13, 15, 20, 5, 0xa89682 }, { 5, 11, 20, 8, 0xc0a08a } }
};

typedef struct {
    mark peak[4];   // the shape of the ground: where it rises and how high
    mark boulder[4];
} outcrop;

static const outcrop OUTCROPS[3][PICTURES - SINGLE] = {
    {
        { { { 8, 38, 82, 15 }, { -20, 30, 45, 18 }, { 24, 34, 48, 14 } }, { { -8, 13, 27, 9, 0xc0a87c }, { 34, 32, 39, 7, 0x9a9484 }, { -30, 34, 41, 6, 0xa49a86 } } },
        { { { 0, 34, 68, 18 }, { 25, 32, 57, 15 }, { -14, 32, 53, 14 } }, { { 20, 21, 37, 10, 0xb49c7c }, { 6, 27, 42, 6, 0xaa9478 }, { -32, 30, 37, 6, 0x8c8a7a } } },
        { { { -8, 34, 67, 18 }, { 26, 32, 58, 14 } }, { { -10, 20, 34, 6, 0x9e9a82 }, { 12, 15, 23, 6, 0x54402e }, { -34, 29, 36, 5, 0x96947e } } },
        { { { -10, 34, 74, 18 }, { 14, 40, 74, 12 }, { 31, 32, 60, 15 } }, { { -22, 22, 42, 11, 0xbca284 }, { -10, 21, 34, 7, 0xc4aa8a }, { 26, 28, 42, 6, 0xb0ac98 } } },
        { { { 7, 60, 118, 22 }, { 30, 56, 88, 22 }, { -22, 48, 70, 24 }, { 6, 24, 46, 20 } }, { { 24, 46, 64, 13, 0xb09870 }, { -56, 44, 57, 10, 0x8a8472 }, { 4, 30, 44, 11, 0x5a5648 } } },
        { { { 0, 62, 116, 26 }, { -40, 50, 78, 19 }, { 28, 46, 77, 24 } }, { { -10, 15, 35, 16, 0xb8a078 }, { 6, 10, 20, 8, 0xa08a68 }, { -34, 40, 56, 11, 0xa88e6c }, { 26, 22, 42, 12, 0x6c6e5e } } }
    }, {
        { { { 4, 34, 76, 30 }, { -22, 36, 66, 20 }, { 34, 30, 52, 18 } }, { { 6, 10, 32, 8, 0x8e8c80 }, { -15, 58, 72, 5, 0xc4c2b4 }, { 28, 30, 48, 9, 0x7a786c } } },
        { { { 12, 38, 94, 22 }, { -20, 34, 66, 24 }, { 36, 28, 48, 16 } }, { { 20, 44, 72, 10, 0x9e9c90 }, { -14, 40, 52, 6, 0xc8c6b8 }, { 44, 16, 26, 7, 0x8c8a7e } } },
        { { { -10, 36, 88, 26 }, { 18, 30, 68, 24 }, { 40, 24, 46, 14 } }, { { 24, 22, 44, 12, 0x9a988c }, { -40, 50, 62, 5, 0xbcbaac }, { -22, 40, 52, 6, 0xc8c6b8 } } },
        { { { -8, 38, 86, 32 }, { 14, 32, 74, 26 } }, { { 18, 20, 46, 10, 0x86806e }, { -28, 60, 74, 6, 0xccc8ba }, { -34, 22, 36, 7, 0x9c988a } } },
        { { { -8, 50, 130, 44 }, { 34, 46, 112, 34 }, { -44, 44, 92, 28 }, { 0, 24, 62, 36 } }, { { -10, 80, 94, 12, 0xb0ae9e }, { 52, 90, 104, 7, 0xc4c2b2 }, { -42, 40, 54, 9, 0x9a988a }, { 20, 60, 74, 8, 0xa8a698 } } },
        { { { 8, 54, 126, 34 }, { -40, 46, 98, 30 }, { 44, 46, 110, 28 }, { 0, 24, 56, 34 } }, { { 38, 60, 98, 14, 0x908e82 }, { -26, 84, 98, 15, 0xc6c4b6 }, { -34, 36, 52, 9, 0x8a8678 }, { 50, 40, 58, 10, 0x8a887c } } }
    }, {
        { { { -5, 38, 75, 13 }, { -27, 30, 60, 11 }, { 31, 28, 50, 15 } }, { { -10, 10, 21, 7, 0xb49a78 }, { 26, 22, 34, 9, 0x64503e }, { -26, 22, 38, 8, 0xb09478 } } },
        { { { 0, 36, 65, 20 }, { -26, 26, 43, 15 }, { 26, 32, 48, 18 } }, { { 12, 14, 36, 12, 0x8e7c6c }, { -4, 34, 52, 8, 0xb09078 }, { -26, 22, 34, 8, 0x5c4c3a } } },
        { { { -18, 36, 67, 16 }, { 24, 32, 62, 20 }, { 2, 38, 62, 12 } }, { { -18, 42, 58, 9, 0x9c8260 }, { 0, 8, 19, 7, 0xa88862 }, { 22, 28, 46, 9, 0x9a8878 } } },
        { { { 0, 36, 61, 26 }, { 30, 32, 62, 13 }, { -30, 38, 55, 10 } }, { { 0, 10, 24, 14, 0x9e967c }, { -26, 26, 42, 8, 0xa89474 }, { 30, 28, 40, 9, 0xb09672 } } },
        { { { 6, 60, 108, 19 }, { 32, 48, 80, 19 }, { -18, 42, 58, 30 }, { 12, 26, 48, 22 } }, { { 36, 34, 66, 12, 0x9c8264 }, { 18, 18, 38, 12, 0x8c705a }, { -30, 38, 48, 8, 0x5c4a38 } } },
        { { { -6, 58, 100, 27 }, { 32, 50, 81, 25 }, { -4, 28, 58, 26 } }, { { -28, 48, 74, 11, 0xa08668 }, { 34, 44, 66, 13, 0x7a6858 }, { -36, 36, 48, 8, 0xcac4b4 } } }
    }
};

static float srnd(unsigned int seed, int n)
{
    return rnd(seed, n) * 2 - 1;
}

/** Ground position of a point of the picture (foot: up from the lowest corner of a plot of `size` tiles) */
static void placed(int size, float across, float foot, float *x, float *z)
{
    float towards = 2 * size - foot / 15, side = across / 30;
    *x = (towards + side) / 2;
    *z = (towards - side) / 2;
}

/** Broken boulder with a flat foot: faces of different slopes, taller on one side */
static void crag(mesh *m, float x, float y, float z, float rx, float rz, float h, color_t color, unsigned int seed)
{
    enum { SIDES = 7, RINGS = 3 };
    static const float WIDE[RINGS] = { 1, 0.9f, 0.56f }, TALL[RINGS] = { 0, 0.52f, 0.9f };
    vec3 p[RINGS][SIDES], inside = v3(x, y + h * 0.35f, z);
    float turn = 2 * PI_F * rnd(seed, 1), lean = 2 * PI_F * rnd(seed, 2);
    for (int r = 0; r < RINGS; r++) {
        for (int i = 0; i < SIDES; i++) {
            float a = turn + 2 * PI_F * (i + 0.3f * srnd(seed, 10 + r * SIDES + i)) / SIDES;
            float f = WIDE[r] * (0.82f + 0.32f * rnd(seed, 40 + i + (r ? 0 : 50))) * (r == 2 ? 0.85f + 0.3f * rnd(seed, 60 + i) : 1);
            float up = TALL[r] * (1 + (r ? 0.22f * cosf(a - lean) + 0.14f * srnd(seed, 80 + r * SIDES + i) : 0));
            p[r][i] = v3(x + rx * f * cosf(a), y + h * up, z + rz * f * sinf(a));
        }
    }
    vec3 top = v3(x + rx * 0.2f * cosf(lean), y + h * 1.04f, z + rz * 0.2f * sinf(lean));
    for (int i = 0; i < SIDES; i++) {
        int j = (i + 1) % SIDES;
        for (int r = 0; r + 1 < RINGS; r++) {
            color_t c = CRAG(color_scale(color, 0.9f + 0.22f * rnd(seed, 110 + r * SIDES + i)));
            mesh_tri_out(m, p[r][i], p[r][j], p[r + 1][i], inside, c);
            mesh_tri_out(m, p[r][j], p[r + 1][j], p[r + 1][i], inside, c);
        }
        mesh_tri_out(m, p[RINGS - 1][i], p[RINGS - 1][j], top, inside, CRAG(color_scale(color, 1.02f + 0.12f * rnd(seed, 130 + i))));
    }
}

static float smooth_noise(float x, float z, unsigned int seed)
{
    int ix = (int) floorf(x), iz = (int) floorf(z);
    float fx = x - ix, fz = z - iz;
    fx = fx * fx * (3 - 2 * fx);
    fz = fz * fz * (3 - 2 * fz);
    float v[4];
    for (int k = 0; k < 4; k++) {
        v[k] = rnd(seed, (ix + (k & 1) + 50) * 131 + (iz + (k >> 1) + 50) * 17);
    }
    return (v[0] + (v[1] - v[0]) * fx) + ((v[2] + (v[3] - v[2]) * fx) - (v[0] + (v[1] - v[0]) * fx)) * fz;
}

// heights of the outcrop made last, to stand boulders on it
static struct {
    float h[MAX_CELLS + 1][MAX_CELLS + 1];
    int size, cells;
} ground;

static float ground_height(float x, float z)
{
    float u = x * ground.cells / ground.size, v = z * ground.cells / ground.size;
    int i = (int) u, j = (int) v;
    i = i < 0 ? 0 : (i >= ground.cells ? ground.cells - 1 : i);
    j = j < 0 ? 0 : (j >= ground.cells ? ground.cells - 1 : j);
    u -= i;
    v -= j;
    return (ground.h[j][i] * (1 - u) + ground.h[j][i + 1] * u) * (1 - v) + (ground.h[j + 1][i] * (1 - u) + ground.h[j + 1][i + 1] * u) * v;
}

/** The ground of an outcrop: hills at the peaks, bare rock where it is steep and in patches (`bare`: how much) */
static void hill(mesh *m, int size, const mark *peak, int peaks, float height, float roundness, float bare, color_t flank, color_t low_flank, int flank_pattern,
    color_t stone, unsigned int seed)
{
    static vec3 at[MAX_CELLS + 1][MAX_CELLS + 1], normal[MAX_CELLS + 1][MAX_CELLS + 1];
    const int cells = size == 1 ? 8 : (size == 2 ? 14 : 20);
    float px[4], pz[4], ph[4], pr[4];
    ground.size = size;
    ground.cells = cells;
    for (int i = 0; i < peaks; i++) {
        placed(size, peak[i].x, peak[i].foot, &px[i], &pz[i]);
        ph[i] = (peak[i].top - peak[i].foot) * UPWARD * height;
        pr[i] = peak[i].half * ACROSS * 1.45f;
    }
    for (int j = 0; j <= cells; j++) {
        for (int i = 0; i <= cells; i++) {
            float x = (float) size * i / cells, z = (float) size * j / cells;
            int rim = !i || !j || i == cells || j == cells;
            if (!rim) {
                x += 0.36f * size / cells * srnd(seed, i * 37 + j * 91);
                z += 0.36f * size / cells * srnd(seed, i * 53 + j * 71 + 7);
            }
            float up = 0, sum = 0;
            for (int k = 0; k < peaks; k++) {
                float dx = x - px[k], dz = z - pz[k];
                // spurs run down from the peak
                float a = atan2f(dz, dx), d = sqrtf(dx * dx + dz * dz) / (pr[k] * (1 + 0.24f * sinf(a * 3 + 6 * rnd(seed, k)) + 0.1f * sinf(a * 5 + k)));
                if (d < 1) {
                    float v = ph[k] * (1 - powf(d, roundness));
                    up = v > up ? v : up;
                    sum += v;
                }
            }
            up = up * 0.92f + sum * 0.08f;
            float edge = fminf(fminf(x, size - x), fminf(z, size - z)) / (size * (0.1f + 0.16f * smooth_noise(x * 2.7f, z * 2.7f, seed + 41)));
            edge = edge > 1 ? 1 : edge;
            up *= 1 + 0.45f * (smooth_noise(x * 4.3f, z * 4.3f, seed) - 0.5f) + 0.2f * (smooth_noise(x * 9, z * 9, seed + 5) - 0.5f);
            ground.h[j][i] = rim ? 0.002f : 0.004f + up * edge;
            at[j][i] = v3(x, ground.h[j][i], z);
        }
    }
    for (int j = 0; j <= cells; j++) {
        for (int i = 0; i <= cells; i++) {
            vec3 u = v3_sub(at[j][i < cells ? i + 1 : i], at[j][i ? i - 1 : i]), v = v3_sub(at[j < cells ? j + 1 : j][i], at[j ? j - 1 : j][i]);
            normal[j][i] = v3_normalize(v3_cross(v, u));
        }
    }
    for (int j = 0; j < cells; j++) {
        for (int i = 0; i < cells; i++) {
            const vec3 soft[4] = { normal[j][i], normal[j + 1][i], normal[j + 1][i + 1], normal[j][i + 1] };
            vec3 q[4] = { at[j][i], at[j + 1][i], at[j + 1][i + 1], at[j][i + 1] };
            int flip = (i + j) & 1;
            for (int t = 0; t < 2; t++) {
                const int ia = flip ? 1 : 0, ib = t ? (flip ? 3 : 2) : (flip ? 2 : 1), ic = t ? (flip ? 0 : 3) : (flip ? 3 : 2);
                vec3 a = q[ia], b = q[ib], c = q[ic];
                vec3 n = v3_normalize(v3_cross(v3_sub(b, a), v3_sub(c, a)));
                float up = (a.y + b.y + c.y) / 3;
                if (up < 0.03f) {
                    continue; // the ground of the map does
                }
                float mx = (a.x + b.x + c.x) / 3, mz = (a.z + b.z + c.z) / 3;
                float rocky = (1 - n.y) * 0.75f + smooth_noise(mx * 3.1f, mz * 3.1f, seed + 9) * 0.8f;
                int id = (j * cells + i) * 2 + t;
                if (rocky > 1.3f - bare && up > 0.05f) {
                    mesh_tri(m, a, b, c, CRAG(color_scale(stone, 0.82f + 0.36f * rnd(seed, id + 900))));
                } else {
                    float s = fminf(up / 0.35f, 1);
                    // streaked down the slope, darker where it is steep
                    color_t own = color_scale(color_mix(low_flank, flank, s), (0.62f + 0.42f * n.y) * (0.84f + 0.32f * smooth_noise(mx * 7, mz * 7, seed + 21)));
                    if (flank_pattern == PATTERN_GRASS && flank != low_flank && roundness > 1.9f) {
                        // moss and dry grass in turn
                        own = color_mix(own, color_scale(0x3c6a1c, 0.5f + 0.5f * n.y), smooth_noise(mx * 5, mz * 5, seed + 31) > 0.5f ? 0.8f : 0.1f);
                    }
                    mesh_tri_smooth(m, a, b, c, soft[ia], soft[ib], soft[ic], PATTERN_COLOR(flank_pattern, own));
                    if (flank_pattern == PATTERN_GRASS && id % 3 == 0) {
                        int old = mesh_set_detail(m, 1);
                        plant_reeds(m, mx, up - 0.02f, mz, 0.05f, 0.16f + 0.12f * rnd(seed, id), 2, color_scale(own, 1.05f), seed + (unsigned int) id);
                        mesh_set_detail(m, old);
                    }
                }
            }
        }
    }
}

/** Pale stones, moss and reeds all over a northern outcrop */
static void overgrown(mesh *m, int size, unsigned int seed)
{
    static const color_t PALE[3] = { 0xc6c4b6, 0x9c9a8e, 0x8a7a64 }, MOSS[4] = { 0x4a6426, 0x5e5e24, 0x2e5a22, 0x6e5c2a };
    const int count = size == 1 ? 12 : (size == 2 ? 36 : 66);
    for (int i = 0; i < count; i++) {
        float x = size * (0.12f + 0.76f * rnd(seed, 300 + i)), z = size * (0.12f + 0.76f * rnd(seed, 400 + i)), y = ground_height(x, z);
        if (y < 0.05f && i % 3) {
            continue;
        }
        const unsigned int own = seed + (unsigned int) i;
        float r = 0.05f + 0.06f * rnd(seed, 500 + i);
        int old = mesh_set_detail(m, i % 3 == 2 || i & 1);
        if (i % 3 == 0) {
            r *= 0.9f + 0.25f * size;
            crag(m, x, y - r * 0.5f, z, r, r, r * 1.5f, color_vary(PALE[i / 3 % 3], own, 0.08f), own);
        } else if (i % 3 == 1) {
            plant_crown(m, CROWN_DOME, x, y - 0.03f, z, r * 1.4f, r * 1.4f, r * 1.2f + 0.03f, color_vary(MOSS[i / 3 & 3], own, 0.1f), own);
        } else {
            plant_reeds(m, x, y - 0.02f, z, r, 0.25f, 3, 0x7c7a2a, own);
        }
        mesh_set_detail(m, old);
    }
}

/** Plants that grow round the rocks of the northern and the desert climate */
static void growth(mesh *m, int climate, int size, unsigned int seed)
{
    static const color_t MOSS[3] = { 0x5c7030, 0x3e5a2a, 0x7a7434 };
    const int count = climate == CLIMATE_NORTHERN ? 1 + size * 2 : size;
    for (int i = 0; i < count; i++) {
        float a = 2 * PI_F * (i + 0.6f * rnd(seed, i)) / count, r = 0.36f * size;
        float x = size * 0.5f + r * cosf(a), z = size * 0.5f + r * sinf(a);
        if (climate == CLIMATE_DESERT) {
            plant_crown(m, CROWN_DOME, x, 0, z, 0.13f, 0.13f, 0.14f, color_vary(0x3a6a24, seed + (unsigned int) i, 0.1f), seed + (unsigned int) i);
        } else if (i & 1) {
            plant_reeds(m, x, 0, z, 0.17f, 0.42f, 5, 0x767428, seed + (unsigned int) i);
        } else {
            plant_crown(m, CROWN_DOME, x, 0, z, 0.15f, 0.15f, 0.2f, color_vary(MOSS[i / 2 % 3], seed + (unsigned int) i, 0.1f), seed + (unsigned int) i);
        }
    }
}

void model_rock(mesh *out, int climate, int on_hill, int picture, unsigned int seed)
{
    static const color_t FLANK[3] = { 0x86982c, 0x68622e, 0xd0c6ac }, LOW_FLANK[3] = { 0x6a8c34, 0x4a6a24, 0xb8ae94 };
    static const color_t STONE_COLOR[3] = { 0xa49680, 0x96948a, 0xa89480 };
    static const color_t HILL_STONE[3] = { 0x9a8678, 0x8c8a7e, 0xa88e7c };
    picture = picture < 0 || picture >= PICTURES ? 0 : picture;
    climate = climate < 0 || climate > 2 ? 0 : climate;
    const int size = picture < SINGLE ? 1 : (picture < 12 ? 2 : 3);
    const int flank_pattern = climate == CLIMATE_DESERT ? PATTERN_SAND : PATTERN_GRASS;
    if (on_hill || (size == 1 && climate == CLIMATE_NORTHERN)) {
        // broad crags that fill their tiles
        const float middle = 15.0f * size, high = middle + (size == 1 ? 17 : (size == 2 ? 31 : 48));
        const float lift = high + 6 * srnd(seed, 3);
        mark peak[3] = { { -4.0f * size, middle * 1.08f, lift, 15.0f * size, 0 }, { 12.0f * size, middle, lift - 3 * size, 12.0f * size, 0 },
            { 0, middle * 0.66f, lift - 9 * size, 12.0f * size, 0 } };
        int turn = picture % 4;
        for (int i = 0; i < 3 && turn & 1; i++) {
            peak[i].x = -peak[i].x;
        }
        hill(out, size, peak, 3, 1, on_hill ? 2.2f : 2, on_hill ? 1.12f : 0.3f, color_scale(FLANK[climate], 0.92f), LOW_FLANK[climate], flank_pattern,
            on_hill ? HILL_STONE[climate] : STONE_COLOR[climate], hash(seed + (unsigned int) picture * 7));
        if (on_hill) {
            // great broken blocks lean against each other all over it
            const int blocks = size == 1 ? 6 : (size == 2 ? 19 : 38);
            for (int i = 0; i < blocks; i++) {
                float a = i * 2.4f + rnd(seed, 20), d = size * 0.45f * sqrtf((i + 0.5f) / blocks), r = (0.12f + 0.12f * rnd(seed, 30 + i)) * (size == 1 ? 1 : 1.25f);
                float x = fminf(fmaxf(size * 0.5f + d * cosf(a), 0.14f), size - 0.14f), z = fminf(fmaxf(size * 0.5f + d * sinf(a), 0.14f), size - 0.14f);
                color_t c = rnd(seed, 80 + i) < 0.3f ? color_mix(HILL_STONE[climate], 0xe0d2c0, 0.5f) : (rnd(seed, 80 + i) > 0.75f ? color_scale(HILL_STONE[climate], 0.62f) : HILL_STONE[climate]);
                crag(out, x, ground_height(x, z) - r * 0.8f, z, r * (0.9f + 0.4f * rnd(seed, 130 + i)), r, r * (1.3f + 0.4f * rnd(seed, 180 + i)), color_vary(c, seed + (unsigned int) i, 0.08f), seed + (unsigned int) i * 3);
            }
        }
        if (climate != CLIMATE_CENTRAL && (!on_hill || picture & 1)) {
            growth(out, climate, size, seed);
        }
        if (!on_hill) {
            overgrown(out, size, seed);
        }
        return;
    }
    if (size == 1) {
        for (int i = 0; i < 5 && STONES[picture][i].half > 0; i++) {
            const mark *s = &STONES[picture][i];
            float x, z, r = s->half * ACROSS * 1.05f, h = (s->top - s->foot) * UPWARD * (0.95f + 0.15f * rnd(seed, i));
            placed(1, s->x, s->foot, &x, &z);
            crag(out, x, -0.015f, z, r, r * 0.85f, h + 0.015f, color_vary(s->color, seed + (unsigned int) i, 0.05f), hash((unsigned int) (picture * 16 + i)));
        }
        int old = mesh_set_detail(out, 1);
        for (int i = 0; i < 5; i++) {
            // chips round them, and grass between
            float a = 2 * PI_F * rnd(seed, 50 + i), d = 0.24f + 0.16f * rnd(seed, 60 + i), r = 0.02f + 0.022f * rnd(seed, 70 + i);
            rock(out, 0.5f + d * cosf(a), -0.004f, 0.5f + d * sinf(a), r, r, CRAG(color_vary(STONE_COLOR[climate], seed + (unsigned int) i, 0.12f)), seed + (unsigned int) i);
        }
        if (climate == CLIMATE_CENTRAL) {
            plant_reeds(out, 0.5f, 0, 0.5f, 0.3f, 0.17f, 5, 0x6a8a30, seed);
        }
        mesh_set_detail(out, old);
        return;
    }
    const outcrop *o = &OUTCROPS[climate][picture - SINGLE];
    int peaks = 0;
    while (peaks < 4 && o->peak[peaks].half > 0) peaks++;
    // always the same for a picture: its boulders lie on its slopes
    const unsigned int own = hash((unsigned int) (climate * 64 + picture));
    hill(out, size, o->peak, peaks, climate == CLIMATE_NORTHERN ? 0.74f : 0.92f, climate == CLIMATE_NORTHERN ? 2.4f : (climate == CLIMATE_CENTRAL ? 1.3f : 1.5f),
        climate == CLIMATE_CENTRAL ? 0.5f : (climate == CLIMATE_NORTHERN ? 0.42f : 0.56f), FLANK[climate], LOW_FLANK[climate], flank_pattern, STONE_COLOR[climate], own);
    for (int i = 0; i < 4 && o->boulder[i].half > 0; i++) {
        // each mark is a heap: a large one with others against it
        const mark *b = &o->boulder[i];
        const int stones = b->half > 9 ? 7 : (b->half > 7 ? 5 : 3);
        for (int k = 0; k < stones; k++) {
            const int id = i * 16 + k;
            float a = k * 2.4f + rnd(own, id), wide = b->half * (k ? 0.42f + 0.2f * rnd(own, id + 100) : 0.72f), high = (b->top - b->foot) * (k ? 0.46f + 0.24f * rnd(own, id + 200) : 0.8f);
            float across = b->x + (k ? cosf(a) * b->half * 0.72f : 0), foot = b->foot + (k ? (0.3f + 0.42f * sinf(a)) * (b->top - b->foot) : 0);
            // where the slope is seen at that height of the picture
            float x, z, y = 0;
            for (float up = 0; up < 30.0f * size; up += 1.5f) {
                placed(size, across, up, &x, &z);
                if (x < 0.1f || z < 0.1f || x > size - 0.1f || z > size - 0.1f) {
                    continue;
                }
                y = ground_height(x, z);
                if (up + y / UPWARD >= foot) {
                    break;
                }
            }
            placed(size, across, fminf(foot - y / UPWARD, 30.0f * size), &x, &z);
            x = fminf(fmaxf(x, 0.1f), size - 0.1f);
            z = fminf(fmaxf(z, 0.1f), size - 0.1f);
            float r = wide * ACROSS;
            crag(out, x, y - 0.35f * r, z, r * 1.1f, r * 1.1f, high * UPWARD + 0.35f * r, color_vary(b->color, own + (unsigned int) id, 0.09f), own + (unsigned int) id);
        }
    }
    if (climate == CLIMATE_NORTHERN) {
        overgrown(out, size, own);
    }
    if (climate != CLIMATE_CENTRAL) {
        growth(out, climate, size, seed);
    }
}
