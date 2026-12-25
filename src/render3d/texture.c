#include "texture.h"

#include "core/image.h"
#include "core/image_group.h"
#include "game/system.h"
#include "graphics/graphics.h"
#include "graphics/image.h"
#include "render3d/remaster.h"
#include "render3d/texture_ground.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// game-art textures are dropped (and made again when needed) above this many pixels
#define MAX_PIXELS (12 * 1024 * 1024)
#define TABLE_SIZE 8192
#define PATTERN_SIZE 128

// HD versions are dropped, the longest unused first, above this many pixels
#define MAX_HD_PIXELS (16 * 1024 * 1024)
// HD versions made at the same time, each on its own thread
#define MAX_HD_JOBS 3
// an HD version unused for this many frames is dropped when memory is needed
#define HD_UNUSED_FRAMES 300

// marks pixels the game's drawing code did not touch
#define UNTOUCHED 0xfe000000

typedef enum {
    HD_NONE,
    HD_MAKING,
    HD_READY,
    HD_FAILED
} hd_state;

typedef struct {
    int key;          // 0 = empty slot
    int failed;       // no texture could be made
    r3d_texture texture;
    texture3d_info info;
    hd_state hd;
    unsigned int hd_used; // frame the HD version was last wanted in
} entry;

typedef struct {
    system_task *task;   // 0 = made on this thread
    int busy;
    int key;
    unsigned int generation;
    color_t *source;
    int width, height, scale;
    color_t *hd;
    color_t *hd_half;
    int ok;
} hd_job;

static struct {
    int art_enabled;
    entry *table;
    int pixels_in_use;
    int entries;
    r3d_texture patterns[PATTERN_COUNT];
    int patterns_made;
    int hd_enabled;
    int hd_pixels;
    unsigned int frame;
    unsigned int generation; // goes up when the table is emptied, so old jobs are thrown away
    hd_job jobs[MAX_HD_JOBS];
} data = { .hd_enabled = 1 };

void texture3d_set_art_enabled(int enabled)
{
    if (data.art_enabled && !enabled) {
        texture3d_flush();
    }
    data.art_enabled = enabled;
}

int texture3d_art_enabled(void)
{
    return data.art_enabled;
}

int texture3d_pixels_in_use(void)
{
    return data.pixels_in_use;
}

// ---------------------------------------------------------------------------------------------
// Generated patterns (brightness 128 = unchanged colour)

static unsigned int hash(unsigned int x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

static float noise_at(int x, int y, int seed)
{
    return (hash((unsigned int) (x & (PATTERN_SIZE - 1)) * 73856093U ^
        (unsigned int) (y & (PATTERN_SIZE - 1)) * 19349663U ^ (unsigned int) seed * 83492791U) & 0xffff) / 65535.0f;
}

// smooth noise that repeats every PATTERN_SIZE pixels
static float smooth_noise(float x, float y, int cell, int seed)
{
    int cells = PATTERN_SIZE / cell;
    float fx = x / cell, fy = y / cell;
    int ix = (int) fx, iy = (int) fy;
    float tx = fx - ix, ty = fy - iy;
    tx = tx * tx * (3 - 2 * tx);
    ty = ty * ty * (3 - 2 * ty);
    float a = noise_at((ix % cells) * cell, (iy % cells) * cell, seed);
    float b = noise_at(((ix + 1) % cells) * cell, (iy % cells) * cell, seed);
    float c = noise_at((ix % cells) * cell, ((iy + 1) % cells) * cell, seed);
    float d = noise_at(((ix + 1) % cells) * cell, ((iy + 1) % cells) * cell, seed);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
}

static float fractal(int x, int y, int seed)
{
    return smooth_noise((float) x, (float) y, 32, seed) * 0.4f +
        smooth_noise((float) x, (float) y, 16, seed + 1) * 0.3f +
        smooth_noise((float) x, (float) y, 8, seed + 2) * 0.2f +
        smooth_noise((float) x, (float) y, 4, seed + 3) * 0.1f;
}

/**
 * Edge shading of a block (brick, stone, slab): light along its top and left edges, shadow along
 * the bottom and right ones, as if each block stood out of the joints a little.
 * (bx, by) is the position inside the block, (w, h) its size, `joint` the width of the joints.
 */
static float block_shade(int bx, int by, int w, int h, int joint, float depth)
{
    if (bx >= w - joint || by >= h - joint) {
        return 1 - depth * 1.6f; // the joint
    }
    if (by == 0 || bx == 0) {
        return 1 + depth * 0.7f;
    }
    if (by == h - joint - 1 || bx == w - joint - 1) {
        return 1 - depth * 0.8f;
    }
    return 1;
}

// Wall patterns repeat once per unit of height, and the walls of models start at height 0 of the
// pattern: rows near the bottom of the pattern are the foot of a wall, where rain splashes dirt.
static float wall_foot(int y, int x, int seed)
{
    float from_bottom = (float) (PATTERN_SIZE - 1 - y) / PATTERN_SIZE; // 0 at the foot
    if (from_bottom > 0.14f) {
        return 1;
    }
    float ragged = 0.14f * (0.55f + 0.45f * smooth_noise((float) x, 0, 8, seed));
    if (from_bottom > ragged) {
        return 1;
    }
    return 0.8f + 0.2f * (from_bottom / ragged);
}

/** The stone a pixel of a stone pattern belongs to */
typedef struct {
    int bx, by, w;      // place in the stone, its width (masonry)
    float edge;         // distance to the edge of the stone (cobbles)
    float tone, hue;    // 0..1, the same for the whole stone
} stone_at;

/** Eight courses a unit; stones 1/8 to 1/4 unit long, cut at different places in each course */
static stone_at masonry_stone(int x, int y)
{
    stone_at st;
    int course = y / 16;
    int sx = (x + (int) (noise_at(course, 3, 101) * 4) * 8) & (PATTERN_SIZE - 1);
    int cell = sx / 32, cx = sx % 32;
    int cut = noise_at(cell, course, 103) < 0.85f ? 12 + (int) (noise_at(cell, course, 105) * 5) * 2 : 32;
    int second = cx >= cut;
    st.bx = second ? cx - cut : cx;
    st.w = second ? 32 - cut : cut;
    st.by = y % 16;
    st.edge = 0;
    st.tone = noise_at(cell * 2 + second, course, 107);
    st.hue = noise_at(cell * 2 + second, course, 109);
    return st;
}

/** Rounded stones about 1/12 unit across, one in each cell of a loose grid */
static stone_at cobble_stone(int x, int y)
{
    const int cell = 8, cells = PATTERN_SIZE / cell;
    float best = 1e9f, second = 1e9f;
    int bi = 0, bj = 0;
    for (int j = y / cell - 1; j <= y / cell + 1; j++) {
        for (int i = x / cell - 1; i <= x / cell + 1; i++) {
            int wi = (i + cells) % cells, wj = (j + cells) % cells;
            float px = (i + 0.15f + 0.7f * noise_at(wi, wj, 121)) * cell;
            float py = (j + 0.15f + 0.7f * noise_at(wi, wj, 123)) * cell;
            float d = sqrtf((px - x) * (px - x) + (py - y) * (py - y));
            if (d < best) {
                second = best;
                best = d;
                bi = wi;
                bj = wj;
            } else if (d < second) {
                second = d;
            }
        }
    }
    stone_at st = { 0, 0, 0, second - best, noise_at(bi, bj, 125), noise_at(bi, bj, 127) };
    return st;
}

/**
 * The leaf that lies on top at a pixel of PATTERN_LEAVES (small: single leaves) or PATTERN_BUSH (tufts of them):
 * how far inside it the pixel is (< 0: between leaves)
 */
static float leaf_at(int x, int y, int small, float *light)
{
    enum { CELL = 8, CELLS = PATTERN_SIZE / CELL };
    const float length = small ? 4.4f : 6.2f, width = small ? 2.1f : 3.4f;
    float best_order = -1, inside = -9;
    for (int k = 0; k < (small ? 18 : 9); k++) {
        int i = k % 3 - 1, j = k / 3 % 3 - 1, own = k / 9 * 10; // two small leaves to a cell
        int cx = (x / CELL + i + CELLS) % CELLS, cy = (y / CELL + j + CELLS) % CELLS;
        float px = (x / CELL + i + noise_at(cx, cy, 301 + own)) * CELL, py = (y / CELL + j + noise_at(cx, cy, 302 + own)) * CELL;
        float a = noise_at(cx, cy, 303 + own) * 6.2832f, order = noise_at(cx, cy, 304 + own);
        float dx = x + 0.5f - px, dy = y + 0.5f - py;
        float along = (dx * cosf(a) + dy * sinf(a)) / length, across = (-dx * sinf(a) + dy * cosf(a)) / width;
        float d = 1 - sqrtf(along * along + across * across) - 0.25f * along * along;
        if (d > 0 ? order > best_order : (best_order < 0 && d > inside)) {
            best_order = d > 0 ? order : best_order;
            inside = d;
            // lit from above, each leaf a little different, the half beyond the rib darker
            *light = 0.78f + 0.5f * noise_at(cx, cy, 305 + own) - 0.035f * dy + (across > 0 ? 0.1f : -0.06f);
        }
    }
    return inside;
}

static int pattern_has_gaps(texture3d_pattern pattern)
{
    return pattern == PATTERN_LEAVES;
}

/** Alpha of a pattern with gaps: 128 at the edges of the leaves, so that they stay smooth when magnified */
static color_t pattern_alpha(texture3d_pattern pattern, int x, int y)
{
    float light;
    if (!pattern_has_gaps(pattern)) {
        return ALPHA_OPAQUE;
    }
    float d = leaf_at(x, y, 1, &light) * 2.4f;
    int alpha = (int) (128 + d * 100);
    return (color_t) (alpha < 0 ? 0 : (alpha > 255 ? 255 : alpha)) << 24;
}

/** Broken rock: each piece is a face with its own tilt, with cracks between them */
static float crag_value(int x, int y)
{
    enum { CELL = 16, CELLS = PATTERN_SIZE / CELL };
    // bent a little, so that the cracks are not straight
    float sx = x + (smooth_noise((float) x, (float) y, 8, 321) - 0.5f) * 9;
    float sy = y + (smooth_noise((float) x, (float) y, 8, 322) - 0.5f) * 9;
    float first = 1e9f, second = 1e9f, v = 1;
    int gx = (int) floorf(sx / CELL), gy = (int) floorf(sy / CELL);
    for (int j = -2; j <= 2; j++) {
        for (int i = -2; i <= 2; i++) {
            int cx = (gx + i + 2 * CELLS) % CELLS, cy = (gy + j + 2 * CELLS) % CELLS;
            float dx = sx - (gx + i + noise_at(cx, cy, 323)) * CELL, dy = sy - (gy + j + noise_at(cx, cy, 324)) * CELL;
            float d = sqrtf(dx * dx * 0.7f + dy * dy * 1.3f); // pieces are wider than tall
            if (d < first) {
                second = first;
                first = d;
                v = 0.95f + 0.34f * (noise_at(cx, cy, 325) - 0.5f) - 0.018f * dy + 0.022f * dx * (noise_at(cx, cy, 326) - 0.7f);
            } else if (d < second) {
                second = d;
            }
        }
    }
    float crack = second - first;
    if (crack < 2.6f) {
        v *= 0.58f + 0.16f * crack;
    }
    return v;
}

static float pattern_value(texture3d_pattern pattern, int x, int y)
{
    float n = noise_at(x, y, pattern);
    float f = fractal(x, y, pattern * 7);
    switch (pattern) {
        case PATTERN_PLASTER: {
            // lime plaster: soft blotches, patches of newer plaster, hairline cracks, rain streaks
            float blotch = smooth_noise((float) x, (float) y, 32, 3);
            float v = 1.0f + (f - 0.5f) * 0.2f + (n - 0.5f) * 0.07f + (blotch - 0.5f) * 0.1f;
            float patch = smooth_noise((float) x, (float) y, 16, 9);
            if (patch > 0.72f) {
                v += 0.05f;
            }
            float crack = smooth_noise((float) x * 2 + f * 20, (float) y, 16, 13);
            if (crack > 0.495f && crack < 0.505f && smooth_noise((float) x, (float) y, 32, 17) > 0.6f) {
                v -= 0.16f;
            }
            float streak = noise_at(x / 3, 0, 29);
            if (streak > 0.82f) {
                v -= 0.05f * (streak - 0.82f) / 0.18f * (0.6f + 0.4f * smooth_noise(0, (float) y, 16, x / 3));
            }
            return v * wall_foot(y, x, 5);
        }
        case PATTERN_BRICK: {
            // Roman brick: long thin bricks, 16 courses per unit, thick mortar
            int course = y / 8;
            int shift = (course & 1) * 16;
            int bx = (x + shift) % 32, by = y % 8;
            float brick = noise_at((x + shift) / 32, course, 99);
            float v = block_shade(bx, by, 32, 8, 2, 0.12f);
            if (bx >= 30 || by >= 6) {
                return (0.78f + (n - 0.5f) * 0.1f) * wall_foot(y, x, 6);
            }
            v *= 0.86f + brick * 0.26f + (n - 0.5f) * 0.1f + (f - 0.5f) * 0.08f;
            return v * wall_foot(y, x, 6);
        }
        case PATTERN_STONE: {
            // ashlar: four courses per unit, blocks of different lengths, bevelled edges
            int course = y / 32;
            int shift = (int) (noise_at(course, 7, 41) * 4) * 16;
            int bx = (x + shift) % 64, by = y % 32;
            int block_w = noise_at((x + shift) / 64, course, 43) < 0.4f ? 32 : 64;
            bx %= block_w;
            float block = noise_at((x + shift) / block_w, course, 41);
            float v = block_shade(bx, by, block_w, 32, 2, 0.1f);
            v *= 0.88f + block * 0.18f + (f - 0.5f) * 0.16f + (n - 0.5f) * 0.07f;
            float pit = smooth_noise((float) x, (float) y, 4, 47);
            if (pit < 0.18f) {
                v -= 0.06f;
            }
            return v * wall_foot(y, x, 7);
        }
        case PATTERN_ROOF_TILES: {
            // Roman tiles: rounded cover tiles (imbrices) over the joints of flat tiles, in
            // courses of 1/16 unit that overlap; the lower edge of each course throws a shadow
            int course = y / 8;
            int ry = y % 8;
            int col = x % 8;
            float across = (col + 0.5f) / 8.0f;                 // 0..1 across one tile pair
            float roll = fabsf(across - 0.5f) * 2;              // 0 at the cover tile's ridge
            float v;
            if (roll < 0.5f) {
                float t = roll / 0.5f;
                v = 1.22f - t * t * 0.36f;                       // the rounded cover tile
            } else {
                v = 0.84f - (roll - 0.5f) * 0.3f;               // the flat tile between
            }
            v *= 1.08f - ry * 0.025f;                            // lighter at the top of a course
            if (ry == 7) {
                v *= 0.6f;                                      // shadow under the next course
            }
            float tile = noise_at(x / 8, course, 51);
            v *= 0.9f + tile * 0.2f + (n - 0.5f) * 0.06f + (f - 0.5f) * 0.14f;
            return v;
        }
        case PATTERN_THATCH: {
            float strand = noise_at(x, y / 10, 5);
            float strand2 = noise_at(x + 1, y / 7, 6);
            int row = y % 24;
            float v = 0.8f + strand * 0.22f + strand2 * 0.12f + (f - 0.5f) * 0.14f;
            if (row >= 21) {
                v -= 0.18f;
            }
            return v;
        }
        case PATTERN_WOOD: {
            // planks, 4 per unit, with grain, knots and dark gaps
            int plank = x / 32;
            int px = x % 32;
            if (px >= 30) {
                return 0.58f;
            }
            float grain = smooth_noise((float) x * 4 + smooth_noise(0, (float) y, 16, plank) * 30,
                (float) y * 0.25f, 16, 11 + plank);
            float v = 0.84f + grain * 0.26f + noise_at(plank, 0, 3) * 0.12f + (n - 0.5f) * 0.05f;
            float kx = noise_at(plank, 1, 4) * 24 + 4, ky = noise_at(plank, 2, 4) * PATTERN_SIZE;
            float d = (px - kx) * (px - kx) + (y - ky) * (y - ky) * 0.3f;
            if (d < 9) {
                v -= 0.2f * (1 - d / 9);
            }
            if (px == 0) {
                v += 0.06f;
            }
            return v;
        }
        case PATTERN_ROCK: {
            float strata = smooth_noise((float) x * 0.5f, (float) y * 2 + f * 16, 16, 71);
            return 0.7f + f * 0.45f + (strata - 0.5f) * 0.2f + (n - 0.5f) * 0.14f;
        }
        case PATTERN_WATER: {
            float wave = smooth_noise((float) x, (float) y * 3, 32, 21);
            float ripple = smooth_noise((float) x * 2, (float) y * 6, 16, 23);
            float v = 0.9f + wave * 0.14f + (ripple - 0.5f) * 0.08f;
            if (ripple > 0.78f) {
                v += 0.12f; // glints
            }
            return v;
        }
        case PATTERN_SAND: {
            float pebble = noise_at(x / 2, y / 2, 81);
            float v = 0.92f + f * 0.14f + (n - 0.5f) * 0.14f;
            if (pebble > 0.95f) {
                v += 0.12f;
            } else if (pebble < 0.04f) {
                v -= 0.12f;
            }
            return v;
        }
        case PATTERN_MARBLE: {
            float vein = smooth_noise((float) x + f * 40, (float) y + f * 12, 32, 31);
            float v = 1.04f + (f - 0.5f) * 0.08f;
            float d = fabsf(vein - 0.5f);
            if (d < 0.03f) {
                v -= 0.18f * (1 - d / 0.03f);
            }
            float vein2 = smooth_noise((float) x * 2 + f * 30, (float) y * 2, 16, 33);
            if (fabsf(vein2 - 0.5f) < 0.012f) {
                v -= 0.08f;
            }
            return v;
        }
        case PATTERN_PAVING: {
            // stone slabs, four per unit, rows staggered, worn and bevelled
            int row = y / 32;
            int shift = (row & 1) * 16;
            int bx = (x + shift) % 32, by = y % 32;
            float slab = noise_at((x + shift) / 32, row, 61);
            float v = block_shade(bx, by, 32, 32, 2, 0.12f);
            v *= 0.88f + slab * 0.18f + (f - 0.5f) * 0.14f + (n - 0.5f) * 0.08f;
            float wear = smooth_noise((float) x, (float) y, 8, 67);
            if (wear < 0.2f) {
                v -= 0.05f;
            }
            return v;
        }
        case PATTERN_FOLIAGE: {
            // clusters of leaves lit from above, dark gaps between them
            float leaves = smooth_noise((float) x, (float) y, 8, 71);
            float small = smooth_noise((float) x, (float) y, 4, 73);
            float v = 0.62f + leaves * 0.42f + small * 0.22f + (n - 0.5f) * 0.12f;
            if (leaves < 0.25f) {
                v -= 0.15f;
            }
            return v;
        }
        case PATTERN_CLOTH: {
            float weave = ((x + y) % 4 < 2 ? 0.05f : -0.03f) + ((x / 2 + y / 2) % 2 ? 0.02f : -0.02f);
            float fold = smooth_noise((float) x, (float) y * 0.2f, 32, 91);
            return 0.95f + weave + (fold - 0.5f) * 0.18f + (f - 0.5f) * 0.05f;
        }
        case PATTERN_WINDOWS: {
            // plaster wall with one window per half unit and floor: frame, sill, dark opening
            int wx = x % 64, wy = y % 64;
            if (wx >= 22 && wx < 42 && wy >= 16 && wy < 44) {
                if (wx < 24 || wx >= 40 || wy < 18) {
                    return 1.15f; // frame
                }
                return wy < 22 ? 0.42f : 0.3f + (n - 0.5f) * 0.04f;
            }
            if (wx >= 20 && wx < 44 && wy >= 44 && wy < 47) {
                return 1.2f; // sill
            }
            if (wy == 63 || wy == 62) {
                return 0.82f; // floor line
            }
            return (1.0f + (f - 0.5f) * 0.18f + (n - 0.5f) * 0.05f) * wall_foot(y, x, 8);
        }
        case PATTERN_MASONRY: {
            stone_at st = masonry_stone(x, y);
            float v = block_shade(st.bx, st.by, st.w, 16, 2, 0.15f);
            v *= 0.84f + st.tone * 0.3f + (f - 0.5f) * 0.16f + (n - 0.5f) * 0.1f;
            return v * wall_foot(y, x, 9);
        }
        case PATTERN_COBBLES: {
            stone_at st = cobble_stone(x, y);
            float edge = st.edge > 2.2f ? 1 : st.edge / 2.2f;
            return 0.4f + edge * (0.36f + st.tone * 0.5f) + (n - 0.5f) * 0.1f;
        }
        case PATTERN_TESSERAE: {
            // rows that are not quite even
            int row = y / 6 < 21 ? y / 6 : 20, by = y - row * 6, sx = (x + (int) (noise_at(row, 1, 131) * 6)) & (PATTERN_SIZE - 1);
            int column = sx / 6 < 21 ? sx / 6 : 20, bx = sx - column * 6;
            float tone = noise_at(column, row, 133);
            if (!by || !bx) {
                return 0.62f + (n - 0.5f) * 0.1f;
            }
            return (0.9f + 0.26f * tone + (n - 0.5f) * 0.06f) * (bx == 5 || by == 5 ? 0.9f : 1);
        }
        case PATTERN_BOARDS: {
            int board = y / 16, by = y % 16;
            int part = (x + (int) (noise_at(board, 0, 111) * 128)) / 64;
            float grain = smooth_noise((float) x * 0.25f, (float) y * 4, 16, 113 + board);
            float v = 0.78f + noise_at(part, board, 115) * 0.26f + grain * 0.18f + (n - 0.5f) * 0.05f;
            if (by >= 13) {
                v *= 0.45f;
            } else if (by == 0) {
                v *= 1.1f;
            }
            return v;
        }
        case PATTERN_LEAVES: {
            float light;
            leaf_at(x, y, 1, &light);
            return light + (n - 0.5f) * 0.08f;
        }
        case PATTERN_BUSH: {
            float light, d = leaf_at(x, y, 0, &light);
            d = d < 0 ? 0 : (d > 0.2f ? 1 : d * 5);
            return 0.42f + (light - 0.42f) * d + (n - 0.5f) * 0.08f;
        }
        case PATTERN_CRAG:
            return crag_value(x, y) + (f - 0.5f) * 0.2f + (n - 0.5f) * 0.12f;
        default:
            return 1;
    }
}

/** How far a pattern's colour leans to yellow (1) or grey-blue (-1) at a pixel, for the patterns with hues */
static float pattern_warmth(texture3d_pattern pattern, int x, int y)
{
    if (pattern == PATTERN_MASONRY) {
        stone_at st = masonry_stone(x, y);
        return st.hue < 0.16f ? 0.9f : (st.hue > 0.75f ? -0.25f : 0.2f);
    }
    if (pattern == PATTERN_COBBLES) {
        stone_at st = cobble_stone(x, y);
        return st.edge < 1.5f ? 0.5f : st.hue * st.hue * 1.25f - 0.4f;
    }
    return 0;
}

static int pattern_has_hues(texture3d_pattern pattern)
{
    return pattern == PATTERN_MASONRY || pattern == PATTERN_COBBLES;
}

static color_t pattern_level(float v)
{
    int k = (int) (v * 128 + 0.5f);
    return (color_t) (k < 0 ? 0 : (k > 255 ? 255 : k));
}

static int is_painted(texture3d_pattern p)
{
    return p == PATTERN_MEADOW || p == PATTERN_GRASS || p == PATTERN_DESERT || p == PATTERN_SEA;
}

/** The patterns that are painted as a whole (see texture_ground.h), each when it is first needed. Others are left alone */
static void paint_pattern(texture3d_pattern pattern)
{
    if (data.patterns[pattern].pixels) {
        return;
    }
    static const struct {
        texture3d_pattern pattern;
        int size, tiles;
    } PAINTED[] = {
        { PATTERN_MEADOW, 1024, 4 }, { PATTERN_GRASS, 512, 2 }, { PATTERN_DESERT, 512, 2 }, { PATTERN_SEA, WAVES_SIZE, 4 }
    };
    for (unsigned int i = 0; i < sizeof(PAINTED) / sizeof(PAINTED[0]); i++) {
        const int size = PAINTED[i].size;
        if (PAINTED[i].pattern != pattern) {
            continue;
        }
        color_t *pixels = malloc((size_t) (size * size + ground_smaller_pixels(size)) * sizeof(color_t));
        if (!pixels) {
            return;
        }
        r3d_texture *t = &data.patterns[pattern];
        if (pattern == PATTERN_SEA) {
            ground_paint_waves(pixels, 0);
        } else {
            ground_paint(pixels, size, pattern == PATTERN_MEADOW ? GROUND_MEADOW : (pattern == PATTERN_GRASS ? GROUND_LAWN : GROUND_DESERT));
        }
        ground_make_smaller(pixels, size, pattern != PATTERN_SEA);
        for (int s = size / 2; s >= 8; s /= 2) {
            t->smaller++;
        }
        t->pixels = pixels;
        t->width = t->height = size;
        t->tint = 2;
        t->ripples = pattern == PATTERN_SEA;
        t->zoom = size / (PAINTED[i].tiles * TEXTURE3D_PATTERN_SCALE);
        return;
    }
}

static void make_patterns(void)
{
    if (data.patterns_made) {
        return;
    }
    for (int p = 0; p < PATTERN_COUNT; p++) {
        const int size = PATTERN_SIZE;
        if (is_painted((texture3d_pattern) p)) {
            continue;
        }
        color_t *pixels = malloc(size * size * sizeof(color_t));
        if (!pixels) {
            continue;
        }
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                float v = pattern_value((texture3d_pattern) p, x, y);
                float warm = pattern_warmth((texture3d_pattern) p, x, y);
                pixels[y * size + x] = pattern_alpha((texture3d_pattern) p, x, y) |
                    (pattern_level(v * (1 + warm * 0.05f)) << 16) |
                    (pattern_level(v) << 8) | pattern_level(v * (1 - warm * 0.2f));
            }
        }
        data.patterns[p].pixels = pixels;
        data.patterns[p].width = size;
        data.patterns[p].height = size;
        data.patterns[p].gaps = pattern_has_gaps((texture3d_pattern) p);
        data.patterns[p].tint = pattern_has_hues((texture3d_pattern) p) ? 2 : 1;
    }
    data.patterns_made = 1;
}

/** Waves over a square of the given size: they fit together at its sides and come back after a cycle */
static void make_waves(color_t *pixels, int size, const signed char (*wave)[4], int waves, int millis, int cycle)
{
    enum { TURN = 256 };
    static signed char wave_at[TURN]; // one period of a sine
    static unsigned char level_at[256];
    static int made;
    if (!made) {
        made = 1;
        for (int i = 0; i < TURN; i++) {
            wave_at[i] = (signed char) (sinf(i * 6.2831853f / TURN) * 120);
        }
        for (int i = 0; i < 256; i++) {
            float h = (i - 128) / 100.0f;
            // broad troughs and narrow bright crests
            level_at[i] = (unsigned char) pattern_level(0.94f + 0.085f * h + (h > 0.4f ? (h - 0.4f) * 0.4f : 0));
        }
    }
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int h = 0;
            for (int w = 0; w < waves; w++) {
                int at = (wave[w][0] * x + wave[w][1] * y) * (TURN / size) + millis * TURN / cycle * wave[w][2] + w * 77;
                h += wave_at[at & (TURN - 1)] * wave[w][3];
            }
            h = h / 100 + 128;
            unsigned int v = level_at[h < 0 ? 0 : (h > 255 ? 255 : h)];
            pixels[y * size + x] = 0xff000000u | (v << 16) | (v << 8) | v;
        }
    }
}

void texture3d_move_water(unsigned int millis)
{
    enum { CYCLE = 12000, SEA_CYCLE = 24000, STEP = 60 };
    // waves across the square in x and y, how often each passes in a cycle, and its height in percent
    static const signed char BASIN[6][4] = {
        { -2, 3, -4, 20 }, { 3, 5, 5, 20 }, { -4, 7, 6, 18 }, { 6, 8, -7, 14 }, { -9, 11, 9, 11 }, { 8, 15, 11, 8 }
    };
    static int made = -1;
    int now = (int) (millis % CYCLE) / STEP * STEP;
    make_patterns();
    paint_pattern(PATTERN_SEA);
    if (now == made || !data.patterns[PATTERN_WATER].pixels || !data.patterns[PATTERN_SEA].pixels) {
        return;
    }
    made = now;
    make_waves((color_t *) data.patterns[PATTERN_WATER].pixels, PATTERN_SIZE, BASIN, 6, now, CYCLE);
    ground_paint_waves(data.patterns[PATTERN_SEA].pixels, (float) (millis / STEP * STEP % SEA_CYCLE) / SEA_CYCLE);
    ground_make_smaller(data.patterns[PATTERN_SEA].pixels, WAVES_SIZE, 0);
}

const unsigned char *texture3d_detail_map(void)
{
    static unsigned char map[PATTERN_SIZE * PATTERN_SIZE];
    static int made;
    if (!made) {
        for (int y = 0; y < PATTERN_SIZE; y++) {
            for (int x = 0; x < PATTERN_SIZE; x++) {
                // grit: fine noise, small blotches and a few pebbles
                float v = (noise_at(x, y, 201) - 0.5f) * 0.12f + (smooth_noise((float) x, (float) y, 4, 203) - 0.5f) * 0.14f +
                    (smooth_noise((float) x, (float) y, 16, 205) - 0.5f) * 0.08f;
                float pebble = smooth_noise((float) x, (float) y, 4, 207);
                if (pebble > 0.8f) {
                    v += 0.08f;
                } else if (pebble < 0.15f) {
                    v -= 0.06f;
                }
                int k = (int) (128 + v * 128 + 0.5f);
                map[y * PATTERN_SIZE + x] = (unsigned char) (k < 0 ? 0 : (k > 255 ? 255 : k));
            }
        }
        made = 1;
    }
    return map;
}

texture3d_pattern texture3d_pattern_for(color_t color, int is_vertical, int is_roof)
{
    int r = (color >> 16) & 0xff, g = (color >> 8) & 0xff, b = color & 0xff;
    int max = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int min = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int saturation = max ? (max - min) * 255 / max : 0;
    if (saturation < 40) {
        // greys and whites
        if (max > 200) {
            return is_vertical ? PATTERN_PLASTER : PATTERN_MARBLE;
        }
        if (max > 150) {
            return is_vertical ? PATTERN_PLASTER : PATTERN_PAVING;
        }
        return is_vertical ? PATTERN_STONE : PATTERN_ROCK;
    }
    if (g >= r && g >= b) {
        return is_vertical ? PATTERN_FOLIAGE : PATTERN_GRASS;
    }
    if (b >= r && b >= g) {
        return is_vertical ? PATTERN_CLOTH : PATTERN_WATER;
    }
    // reds, oranges, browns, yellows
    if (r > 150 && g < r * 6 / 10) {
        return is_roof || !is_vertical ? PATTERN_ROOF_TILES : PATTERN_BRICK;
    }
    if (r > 170 && g > r * 3 / 4 && b < g * 3 / 4) {
        // straw yellow / sand
        return is_roof ? PATTERN_THATCH : (is_vertical ? PATTERN_PLASTER : PATTERN_SAND);
    }
    if (max < 150) {
        return PATTERN_WOOD;
    }
    return is_vertical ? PATTERN_PLASTER : PATTERN_SAND;
}

// ---------------------------------------------------------------------------------------------
// Game art

static entry *find_slot(int key)
{
    if (!data.table) {
        data.table = calloc(TABLE_SIZE, sizeof(entry));
        if (!data.table) {
            return 0;
        }
    }
    unsigned int index = hash((unsigned int) key) & (TABLE_SIZE - 1);
    for (int i = 0; i < TABLE_SIZE; i++) {
        entry *e = &data.table[(index + i) & (TABLE_SIZE - 1)];
        if (e->key == key || e->key == 0) {
            return e;
        }
    }
    return 0;
}

static void make_image_texture(entry *e)
{
    int enemy = (e->key & TEXTURE3D_ENEMY) != 0;
    int id = e->key & 0xffffff;
    const image *img = enemy ? image_get_enemy(id) : image_get(id);
    const color_t *source = img ? (enemy ? image_data_enemy(id) : image_data(id)) : 0;
    if (!img || !source || img->width <= 0 || img->height <= 0 || img->width > 1024 || img->height > 1024) {
        e->failed = 1;
        return;
    }
    int w = img->width, h = img->height;
    color_t *pixels = malloc((size_t) w * h * sizeof(color_t));
    if (!pixels) {
        e->failed = 1;
        return;
    }
    for (int i = 0; i < w * h; i++) {
        pixels[i] = UNTOUCHED;
    }
    int is_iso = img->draw.type == IMAGE_TYPE_ISOMETRIC;
    int size = is_iso ? (w + 2) / 60 : 0;
    graphics_push_canvas(pixels, w, h);
    if (is_iso) {
        int x = 30 * (size - 1);
        int y = h - 30 * size;
        image_draw_isometric_footprint(id, x, y, 0);
        image_draw_isometric_top(id, x, y, 0);
    } else if (enemy) {
        image_draw_enemy(id, 0, 0);
    } else {
        image_draw(id, 0, 0);
    }
    graphics_pop_canvas();

    int top = h;
    long long sr = 0, sg = 0, sb = 0, n = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            color_t p = pixels[y * w + x];
            if ((p & 0xff000000) == UNTOUCHED || (p & 0xffffff) == COLOR_SG2_TRANSPARENT) {
                pixels[y * w + x] = 0;
                continue;
            }
            pixels[y * w + x] = ALPHA_OPAQUE | (p & 0xffffff);
            if (y < top) {
                top = y;
            }
            sr += (p >> 16) & 0xff;
            sg += (p >> 8) & 0xff;
            sb += p & 0xff;
            n++;
        }
    }
    e->texture.pixels = pixels;
    e->texture.width = w;
    e->texture.height = h;
    e->texture.tint = 0;
    e->texture.gaps = 0;
    e->info.width = w;
    e->info.height = h;
    e->info.opaque_top = top;
    e->info.average = n ? (color_t) (((sr / n) << 16) | ((sg / n) << 8) | (sb / n)) : 0x808080;
    e->info.is_isometric = is_iso;
    e->info.footprint_size = size;
    data.pixels_in_use += w * h;
}

static entry *get_entry(int key)
{
    if (!data.art_enabled || key <= 0) {
        return 0;
    }
    entry *e = find_slot(key);
    if (e && e->key == 0 && (data.pixels_in_use > MAX_PIXELS || data.entries > TABLE_SIZE * 3 / 4)) {
        // only when a new texture is needed, so pointers handed out for existing ones stay valid
        texture3d_flush();
        e = find_slot(key);
    }
    if (!e) {
        return 0;
    }
    if (e->key == 0) {
        e->key = key;
        data.entries++;
        make_image_texture(e);
        const int grass = key - image_group(GROUP_TERRAIN_GRASS_1), wild = key - image_group(GROUP_TERRAIN_GRASS_2);
        if (!e->failed && ((grass >= 0 && grass < 58) || (wild >= 0 && wild < 8))) {
            // sand is more red than green
            const color_t c = e->info.average;
            const texture3d_pattern cover = ((c >> 16) & 0xff) > ((c >> 8) & 0xff) ? PATTERN_DESERT : PATTERN_MEADOW;
            paint_pattern(cover);
            e->texture.cover = data.patterns[cover].pixels ? &data.patterns[cover] : 0;
        }
    }
    return e->failed ? 0 : e;
}

const r3d_texture *texture3d_get(int key)
{
    if (key & TEXTURE3D_PATTERN) {
        make_patterns();
        int p = key & 0xff;
        if (p < PATTERN_COUNT) {
            paint_pattern((texture3d_pattern) p);
        }
        return p < PATTERN_COUNT && data.patterns[p].pixels ? &data.patterns[p] : 0;
    }
    entry *e = get_entry(key);
    return e ? &e->texture : 0;
}

int texture3d_info_get(int key, texture3d_info *info)
{
    entry *e = get_entry(key);
    if (!e) {
        return 0;
    }
    *info = e->info;
    return 1;
}

// pixels of the HD versions of a picture: the big one, and the half-size one with 4 times enlarged
static int hd_size(int width, int height, int scale)
{
    return width * height * (scale * scale + (scale == 4 ? 4 : 0));
}

static void free_hd(entry *e)
{
    if (e->texture.hd) {
        data.hd_pixels -= hd_size(e->texture.width, e->texture.height, e->texture.hd_scale);
    }
    free((void *) e->texture.hd);
    free((void *) e->texture.hd_half);
    e->texture.hd = 0;
    e->texture.hd_half = 0;
    e->texture.hd_scale = 0;
    e->hd = HD_NONE;
}

void texture3d_flush(void)
{
    r3d_share_flush(); // may be drawn from
    data.generation++;
    if (!data.table) {
        return;
    }
    for (int i = 0; i < TABLE_SIZE; i++) {
        free(data.table[i].texture.pixels);
        free_hd(&data.table[i]);
    }
    memset(data.table, 0, TABLE_SIZE * sizeof(entry));
    data.pixels_in_use = 0;
    data.hd_pixels = 0;
    data.entries = 0;
}

static void wait_for_jobs(void);

void texture3d_free(void)
{
    data.generation++; // what is being made is thrown away
    wait_for_jobs();
    texture3d_flush();
    free(data.table);
    data.table = 0;
    for (int p = 0; p < PATTERN_COUNT; p++) {
        free(data.patterns[p].pixels);
        data.patterns[p].pixels = 0;
        data.patterns[p].smaller = 0;
    }
    data.patterns_made = 0;
}

// ---------------------------------------------------------------------------------------------
// HD versions of the game art, made on the player's device from their own game files

void texture3d_set_hd_enabled(int enabled)
{
    enabled = !!enabled;
    if (data.hd_enabled == enabled) {
        return;
    }
    data.hd_enabled = enabled;
    if (!enabled && data.table) {
        for (int i = 0; i < TABLE_SIZE; i++) {
            free_hd(&data.table[i]);
        }
        data.generation++; // jobs still running are thrown away when they finish
    }
}

int texture3d_hd_enabled(void)
{
    return data.hd_enabled;
}

int texture3d_hd_pixels_in_use(void)
{
    return data.hd_pixels;
}

// runs on a background thread: touches only the job
static void make_hd(void *job_data)
{
    hd_job *job = job_data;
    int w = job->width, h = job->height, scale = job->scale;
    job->ok = 0;
    job->hd = malloc((size_t) w * h * scale * scale * sizeof(color_t));
    if (job->hd && remaster_picture(job->source, w, h, scale, job->hd)) {
        if (scale == 4) {
            job->hd_half = malloc((size_t) w * h * 4 * sizeof(color_t));
            if (job->hd_half) {
                remaster_halve(job->hd, w * 4, h * 4, job->hd_half);
            }
        }
        job->ok = 1;
    }
}

static entry *find_existing(int key)
{
    entry *e = data.table ? find_slot(key) : 0;
    return e && e->key == key ? e : 0;
}

// puts a finished HD version in place, if its picture is still there
static void finish_job(hd_job *job)
{
    entry *e = job->generation == data.generation ? find_existing(job->key) : 0;
    if (e && e->hd == HD_MAKING) {
        if (job->ok) {
            e->texture.hd = job->hd;
            e->texture.hd_half = job->hd_half;
            e->texture.hd_scale = job->scale;
            e->hd = HD_READY;
            data.hd_pixels += hd_size(job->width, job->height, job->scale);
            job->hd = 0;
            job->hd_half = 0;
        } else {
            e->hd = HD_FAILED;
        }
    }
    free(job->hd);
    free(job->hd_half);
    free(job->source);
    memset(job, 0, sizeof(hd_job));
}

static int start_job(entry *e)
{
    hd_job *job = 0;
    for (int i = 0; i < MAX_HD_JOBS && !job; i++) {
        if (!data.jobs[i].busy) {
            job = &data.jobs[i];
        }
    }
    if (!job) {
        return 0;
    }
    int w = e->texture.width, h = e->texture.height;
    int scale = remaster_scale(w, h);
    if (!scale) {
        e->hd = HD_FAILED;
        return 1;
    }
    // the job gets its own copy, so the picture may be dropped meanwhile
    job->source = malloc((size_t) w * h * sizeof(color_t));
    if (!job->source) {
        return 0;
    }
    memcpy(job->source, e->texture.pixels, (size_t) w * h * sizeof(color_t));
    job->busy = 1;
    job->key = e->key;
    job->generation = data.generation;
    job->width = w;
    job->height = h;
    job->scale = scale;
    e->hd = HD_MAKING;
    remaster_prepare();
    job->task = system_task_start(make_hd, job);
    if (!job->task) {
        // no threads here: make it now
        make_hd(job);
        finish_job(job);
    }
    return 1;
}

// frees the HD versions that have not been wanted for the longest, until below the limit
static void make_room(void)
{
    unsigned int unused = HD_UNUSED_FRAMES;
    while (data.hd_pixels > MAX_HD_PIXELS && unused > 0) {
        for (int i = 0; i < TABLE_SIZE && data.hd_pixels > MAX_HD_PIXELS; i++) {
            entry *e = &data.table[i];
            if (e->hd == HD_READY && data.frame - e->hd_used >= unused) {
                free_hd(e);
            }
        }
        unused /= 2;
    }
}

// waits for the HD versions being made and puts them in place
static void wait_for_jobs(void)
{
    for (int i = 0; i < MAX_HD_JOBS; i++) {
        hd_job *job = &data.jobs[i];
        if (job->busy) {
            if (job->task) {
                system_task_wait(job->task);
                job->task = 0;
            }
            finish_job(job);
        }
    }
}

static int update_hd(int all_now)
{
    data.frame++;
    for (int i = 0; i < MAX_HD_JOBS; i++) {
        hd_job *job = &data.jobs[i];
        if (job->busy && (!job->task || system_task_finished(job->task))) {
            job->task = 0;
            finish_job(job);
        }
    }
    if (!data.table) {
        return 0;
    }
    int started = 0;
    int may_start = data.hd_enabled && data.art_enabled;
    for (int i = 0; i < TABLE_SIZE; i++) {
        entry *e = &data.table[i];
        if (!e->key || !e->texture.hd_wanted) {
            continue;
        }
        e->texture.hd_wanted = 0;
        e->hd_used = data.frame;
        if (e->hd == HD_NONE && may_start && e->texture.pixels) {
            started++;
            if (!start_job(e)) {
                if (all_now) {
                    wait_for_jobs();
                    start_job(e);
                } else {
                    may_start = 0; // all threads are busy: the rest wait for the next frame
                }
            }
        } else if (e->hd == HD_MAKING) {
            started++;
        }
    }
    make_room();
    return started;
}

void texture3d_update_hd(void)
{
    update_hd(0);
}

int texture3d_finish_hd(void)
{
    int started = update_hd(1);
    wait_for_jobs();
    return started;
}
