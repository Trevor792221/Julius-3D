#include "texture.h"

#include "core/image.h"
#include "graphics/graphics.h"
#include "graphics/image.h"

#include <stdlib.h>
#include <string.h>

// game-art textures are dropped (and made again when needed) above this many pixels
#define MAX_PIXELS (12 * 1024 * 1024)
#define TABLE_SIZE 8192
#define PATTERN_SIZE 64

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
    return smooth_noise((float) x, (float) y, 16, seed) * 0.5f +
        smooth_noise((float) x, (float) y, 8, seed + 1) * 0.3f +
        smooth_noise((float) x, (float) y, 4, seed + 2) * 0.2f;
}

static float pattern_value(texture3d_pattern pattern, int x, int y)
{
    float n = noise_at(x, y, pattern);
    float f = fractal(x, y, pattern * 7);
    switch (pattern) {
        case PATTERN_PLASTER:
            return 1.0f + (f - 0.5f) * 0.16f + (n - 0.5f) * 0.05f;
        case PATTERN_BRICK: {
            // 4 courses per tile, bricks 16 wide, every other course shifted
            int course = y / 8;
            int bx = (x + (course & 1) * 8) % 16;
            if (y % 8 == 7 || bx == 15) {
                return 0.72f;
            }
            float brick = noise_at((x + (course & 1) * 8) / 16, course, 99);
            return 0.9f + brick * 0.22f + (n - 0.5f) * 0.08f;
        }
        case PATTERN_STONE: {
            // large ashlar blocks, 2 courses per tile
            int course = y / 16;
            int bx = (x + (course & 1) * 16) % 32;
            if (y % 16 == 15 || bx == 31) {
                return 0.7f;
            }
            float block = noise_at((x + (course & 1) * 16) / 32, course, 41);
            return 0.88f + block * 0.2f + (f - 0.5f) * 0.12f + (n - 0.5f) * 0.05f;
        }
        case PATTERN_ROOF_TILES: {
            // rows of rounded tiles: bright at the top of each row, shadow under it
            int row = y % 8;
            int col = (x + ((y / 8) & 1) * 4) % 8;
            float shade = 1.12f - row * 0.06f;
            float curve = col < 4 ? 1.06f - col * 0.015f : 0.94f + (col - 4) * 0.03f;
            if (row == 7) {
                shade = 0.68f;
            }
            return shade * curve + (n - 0.5f) * 0.06f;
        }
        case PATTERN_THATCH: {
            float streak = noise_at(x, y / 6, 5);
            int row = y % 12;
            return 0.82f + streak * 0.3f - (row == 11 ? 0.15f : 0) + (n - 0.5f) * 0.06f;
        }
        case PATTERN_WOOD: {
            // vertical planks, 4 per tile, with grain
            int plank = x / 16;
            if (x % 16 == 15) {
                return 0.65f;
            }
            float grain = smooth_noise((float) x * 4, (float) y * 0.5f, 16, 11 + plank);
            return 0.86f + grain * 0.24f + noise_at(plank, 0, 3) * 0.1f;
        }
        case PATTERN_GRASS:
            return 0.86f + f * 0.22f + (n - 0.5f) * 0.18f;
        case PATTERN_ROCK:
            return 0.72f + f * 0.5f + (n - 0.5f) * 0.12f;
        case PATTERN_WATER: {
            float wave = smooth_noise((float) x, (float) y * 3, 16, 21);
            return 0.92f + wave * 0.16f + (n - 0.5f) * 0.03f;
        }
        case PATTERN_SAND:
            return 0.92f + f * 0.12f + (n - 0.5f) * 0.12f;
        case PATTERN_MARBLE: {
            float vein = smooth_noise((float) x + f * 24, (float) y, 16, 31);
            float v = vein > 0.47f && vein < 0.53f ? 0.85f : 1.04f;
            return v + (f - 0.5f) * 0.06f;
        }
        case PATTERN_PAVING: {
            // slabs of half a tile
            if (x % 32 == 31 || y % 32 == 31) {
                return 0.74f;
            }
            float slab = noise_at(x / 32, y / 32, 61);
            return 0.9f + slab * 0.16f + (n - 0.5f) * 0.07f;
        }
        case PATTERN_FOLIAGE: {
            float leaves = smooth_noise((float) x, (float) y, 4, 71);
            return 0.7f + leaves * 0.5f + (f - 0.5f) * 0.2f;
        }
        case PATTERN_CLOTH:
            return 0.96f + ((x + y) % 4 < 2 ? 0.05f : -0.03f) + (f - 0.5f) * 0.06f;
        case PATTERN_WINDOWS: {
            // plaster wall with one window per half tile and floor
            int wx = x % 32, wy = y % 32;
            if (wx >= 11 && wx < 21 && wy >= 8 && wy < 22) {
                return wy < 10 ? 0.55f : 0.32f; // lintel shadow, dark opening
            }
            if (wy == 31) {
                return 0.8f; // floor line
            }
            return 1.0f + (f - 0.5f) * 0.14f + (n - 0.5f) * 0.04f;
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
