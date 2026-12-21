#include "texture.h"

#include "core/image.h"
#include "graphics/graphics.h"
#include "graphics/image.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// game-art textures are dropped (and made again when needed) above this many pixels
#define MAX_PIXELS (12 * 1024 * 1024)
#define TABLE_SIZE 8192
#define PATTERN_SIZE 128

// marks pixels the game's drawing code did not touch
#define UNTOUCHED 0xfe000000

typedef struct {
    int key;          // 0 = empty slot
    int failed;       // no texture could be made
    r3d_texture texture;
    texture3d_info info;
} entry;

static struct {
    int art_enabled;
    entry *table;
    int pixels_in_use;
    int entries;
    r3d_texture patterns[PATTERN_COUNT];
    int patterns_made;
} data;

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
        case PATTERN_GRASS: {
            // tufts: blades as short vertical streaks, clover patches, bare spots
            float blade = noise_at(x, y / 3, 61);
            float tuft = smooth_noise((float) x, (float) y, 8, 63);
            float v = 0.84f + f * 0.22f + (blade - 0.5f) * 0.22f + (tuft - 0.5f) * 0.12f;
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
        default:
            return 1;
    }
}

static void make_patterns(void)
{
    if (data.patterns_made) {
        return;
    }
    for (int p = 0; p < PATTERN_COUNT; p++) {
        color_t *pixels = malloc(PATTERN_SIZE * PATTERN_SIZE * sizeof(color_t));
        if (!pixels) {
            continue;
        }
        for (int y = 0; y < PATTERN_SIZE; y++) {
            for (int x = 0; x < PATTERN_SIZE; x++) {
                int k = (int) (pattern_value((texture3d_pattern) p, x, y) * 128 + 0.5f);
                k = k < 0 ? 0 : (k > 255 ? 255 : k);
                pixels[y * PATTERN_SIZE + x] = ALPHA_OPAQUE | ((color_t) k << 16) | ((color_t) k << 8) | (color_t) k;
            }
        }
        data.patterns[p].pixels = pixels;
        data.patterns[p].width = PATTERN_SIZE;
        data.patterns[p].height = PATTERN_SIZE;
        data.patterns[p].tint = 1;
    }
    data.patterns_made = 1;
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
    }
    return e->failed ? 0 : e;
}

const r3d_texture *texture3d_get(int key)
{
    if (key & TEXTURE3D_PATTERN) {
        make_patterns();
        int p = key & 0xff;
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

void texture3d_flush(void)
{
    if (!data.table) {
        return;
    }
    for (int i = 0; i < TABLE_SIZE; i++) {
        free(data.table[i].texture.pixels);
    }
    memset(data.table, 0, TABLE_SIZE * sizeof(entry));
    data.pixels_in_use = 0;
    data.entries = 0;
}

void texture3d_free(void)
{
    texture3d_flush();
    free(data.table);
    data.table = 0;
    for (int p = 0; p < PATTERN_COUNT; p++) {
        free(data.patterns[p].pixels);
        data.patterns[p].pixels = 0;
    }
    data.patterns_made = 0;
}
