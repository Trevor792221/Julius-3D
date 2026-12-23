#include "texture_ground.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265f

typedef struct {
    float r, g, b;
} tone; // what each channel is multiplied by

typedef struct {
    color_t *pixels;
    int size;
    unsigned int random;
} canvas;

static float chance(canvas *c)
{
    c->random ^= c->random << 13;
    c->random ^= c->random >> 17;
    c->random ^= c->random << 5;
    return (c->random & 0xffff) / 65535.0f;
}

static unsigned int scramble(unsigned int x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    return x ^ (x >> 16);
}

/** Smooth noise from 0 to 1, that repeats after `cells` cells: u and v run from 0 to 1 across the picture */
static float cloud(float u, float v, int cells, unsigned int seed)
{
    float fx = u * cells, fy = v * cells;
    int ix = (int) floorf(fx), iy = (int) floorf(fy);
    float tx = fx - ix, ty = fy - iy, corner[4];
    for (int k = 0; k < 4; k++) {
        unsigned int cx = (unsigned int) (ix + (k & 1) + cells * 4) % cells, cy = (unsigned int) (iy + (k >> 1) + cells * 4) % cells;
        corner[k] = (scramble(cx * 73856093U ^ cy * 19349663U ^ seed * 83492791U) & 0xffff) / 65535.0f;
    }
    tx = tx * tx * (3 - 2 * tx);
    ty = ty * ty * (3 - 2 * ty);
    float a = corner[0] + (corner[1] - corner[0]) * tx, b = corner[2] + (corner[3] - corner[2]) * tx;
    return a + (b - a) * ty;
}

static float clouds(float u, float v, int cells, unsigned int seed)
{
    return cloud(u, v, cells, seed) * 0.5f + cloud(u, v, cells * 2, seed + 1) * 0.3f + cloud(u, v, cells * 4, seed + 2) * 0.2f;
}

static float ramp(float v, float from, float to)
{
    float t = (v - from) / (to - from);
    return t < 0 ? 0 : (t > 1 ? 1 : t);
}

static tone mix(tone a, tone b, float t)
{
    return (tone) { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t };
}

static tone scaled(tone a, float s)
{
    return (tone) { a.r * s, a.g * s, a.b * s };
}

static int level(float v)
{
    int k = (int) (v * 128 + 0.5f);
    return k < 0 ? 0 : (k > 255 ? 255 : k);
}

static color_t packed(tone t)
{
    return ALPHA_OPAQUE | ((color_t) level(t.r) << 16) | ((color_t) level(t.g) << 8) | (color_t) level(t.b);
}

/** Lays a colour over a pixel; the picture goes on at the other side */
static void lay(canvas *c, int x, int y, tone t, float cover)
{
    if (cover <= 0) {
        return;
    }
    color_t *p = &c->pixels[(y & (c->size - 1)) * c->size + (x & (c->size - 1))];
    int k = cover >= 1 ? 256 : (int) (cover * 256), r = (*p >> 16) & 0xff, g = (*p >> 8) & 0xff, b = *p & 0xff;
    r += ((level(t.r) - r) * k) >> 8;
    g += ((level(t.g) - g) * k) >> 8;
    b += ((level(t.b) - b) * k) >> 8;
    *p = ALPHA_OPAQUE | ((color_t) r << 16) | ((color_t) g << 8) | (color_t) b;
}

/** A blade of grass, a stalk or a twig from (x, y): pointed, bent, darker at its foot, with a lighter side */
static void stroke(canvas *c, float x, float y, float angle, float bend, float length, float width, tone t)
{
    int steps = (int) length + 1;
    const float step = length / steps, turn_x = cosf(bend / steps), turn_y = sinf(bend / steps);
    float ax = cosf(angle), ay = sinf(angle);
    for (int i = 0; i <= steps; i++) {
        float f = (float) i / steps, half = width * (1 - f * f * 0.85f), light = 0.7f + 0.42f * f;
        // the lighter side is the one towards the upper left
        float slope = (ax - ay) * 0.12f / (half + 0.3f);
        int x0 = (int) floorf(x - half - 0.5f), x1 = (int) floorf(x + half + 1.5f), y0 = (int) floorf(y - half - 0.5f), y1 = (int) floorf(y + half + 1.5f);
        for (int py = y0; py <= y1; py++) {
            for (int px = x0; px <= x1; px++) {
                float dx = px + 0.5f - x, dy = py + 0.5f - y, along = dx * ax + dy * ay, side = dy * ax - dx * ay;
                if (along >= -step * 0.55f && along < step * 0.55f) {
                    lay(c, px, py, scaled(t, light * (1 - side * slope)), half + 0.5f - fabsf(side));
                }
            }
        }
        x += ax * step;
        y += ay * step;
        float bent = ax * turn_x - ay * turn_y;
        ay = ax * turn_y + ay * turn_x;
        ax = bent;
    }
}

/** A pebble or a crumb of earth: lit from the upper left, with its shadow */
static void pebble(canvas *c, float x, float y, float size, float angle, tone t)
{
    int reach = (int) (size * 1.6f + 2);
    float ca = cosf(angle), sa = sinf(angle);
    for (int pass = 0; pass < 2; pass++) {
        float shift = pass ? 0 : size * 0.4f + 0.6f;
        for (int j = -reach; j <= reach; j++) {
            for (int i = -reach; i <= reach; i++) {
                float dx = i - shift, dy = j - shift, u = (dx * ca + dy * sa) / (size * 1.25f), v = (dy * ca - dx * sa) / (size * 0.8f);
                float d = sqrtf(u * u + v * v), cover = (1 - d) * size + 0.5f;
                if (pass) {
                    lay(c, (int) x + i, (int) y + j, scaled(t, 1.02f - (dx + dy) / size * 0.2f), cover);
                } else {
                    lay(c, (int) x + i, (int) y + j, (tone) { 0.42f, 0.42f, 0.45f }, cover * 0.55f);
                }
            }
        }
    }
}

/** On average the picture leaves the colours as they are */
static void balance(canvas *c)
{
    const int count = c->size * c->size;
    float sum[3] = { 0, 0, 0 };
    for (int i = 0; i < count; i++) {
        sum[0] += (float) ((c->pixels[i] >> 16) & 0xff);
        sum[1] += (float) ((c->pixels[i] >> 8) & 0xff);
        sum[2] += (float) (c->pixels[i] & 0xff);
    }
    unsigned char to[3][256];
    for (int k = 0; k < 3; k++) {
        for (int v = 0; v < 256; v++) {
            float n = v * 128.0f * count / (sum[k] > 0 ? sum[k] : 1);
            to[k][v] = (unsigned char) (n > 255 ? 255 : n);
        }
    }
    for (int i = 0; i < count; i++) {
        color_t p = c->pixels[i];
        c->pixels[i] = ALPHA_OPAQUE | ((color_t) to[0][(p >> 16) & 0xff] << 16) | ((color_t) to[1][(p >> 8) & 0xff] << 8) | to[2][p & 0xff];
    }
}

// as parts of the average colour of the game's own grass, 0x677429
static const tone SHADE = { 0.46f, 0.52f, 0.5f }, EARTH = { 1.12f, 0.88f, 1.26f }, LEAF = { 0.98f, 1.04f, 0.95f }, FRESH = { 0.82f, 1.12f, 0.8f },
    STRAW = { 1.72f, 1.42f, 1.6f }, DRY = { 1.32f, 1.14f, 1.3f };

static void paint_grass(canvas *c, int lawn)
{
    const int size = c->size, tiles = size / 256;
    // the earth between the blades
    for (int y = 0; y < size; y++) {
        float worn = 0;
        for (int x = 0; x < size; x++) {
            float u = (float) x / size, v = (float) y / size;
            if (!lawn && !(x & 3)) {
                worn = ramp(clouds(u, v, tiles * 2, 11), 0.63f, 0.75f); // smooth enough for steps of a few pixels
            }
            float grit = 0.72f + 0.56f * cloud(u, v, size / 4, 13);
            tone t = scaled(mix(SHADE, EARTH, worn), grit);
            c->pixels[y * size + x] = packed(t);
        }
    }
    if (!lawn) {
        for (int i = 0; i < tiles * tiles * 60; i++) {
            float x = chance(c) * size, y = chance(c) * size;
            if (clouds(x / size, y / size, tiles * 2, 11) > 0.6f) {
                float s = chance(c), grey = 0.85f + 0.7f * chance(c);
                pebble(c, x, y, 1.2f + 2.6f * s * s, chance(c) * PI, (tone) { grey, grey * 0.86f, grey * 1.3f });
            }
        }
    }
    // the blades, from the low dark ones to the tips in the sun
    const int layers = 5, blades = tiles * tiles * (lawn ? 1500 : 1250);
    for (int l = 0; l < layers; l++) {
        const float height = (float) l / (layers - 1);
        for (int i = 0; i < blades; i++) {
            float x = chance(c) * size, y = chance(c) * size, u = x / size, v = y / size;
            float worn = lawn ? 0 : ramp(clouds(u, v, tiles * 2, 11), 0.61f, 0.74f), dry = lawn ? 0 : ramp(clouds(u, v, tiles * 2, 31), 0.5f, 0.72f);
            if (chance(c) < worn * (0.72f + 0.3f * height)) {
                continue;
            }
            // tufts lean the same way
            float angle = cloud(u, v, tiles * 5, 17) * 4 * PI + (chance(c) - 0.5f) * (lawn ? 5 : 2.2f);
            float length = (lawn ? 7 : 9) + (lawn ? 7 : 15) * chance(c), width = 0.55f + 0.75f * chance(c);
            tone t = mix(LEAF, FRESH, cloud(u, v, tiles * 3, 23) * (0.5f + chance(c) * 0.5f));
            float stalk = chance(c);
            if (stalk < 0.03f + 0.5f * dry * height) {
                t = mix(DRY, STRAW, chance(c) * (0.4f + 0.6f * height));
                length *= 1.25f;
                width *= 0.8f;
            }
            t = scaled(t, (0.56f + 0.62f * height) * (0.84f + 0.32f * chance(c)));
            stroke(c, x, y, angle, (chance(c) - 0.5f) * 1.6f, length, width, t);
        }
    }
    if (lawn) {
        return;
    }
    // broad low leaves of weeds here and there, a few small yellow flowers
    for (int i = 0; i < tiles * tiles * 3; i++) {
        float x = chance(c) * size, y = chance(c) * size, turn = chance(c) * PI, big = 5 + 6 * chance(c);
        int leaves = 5 + (int) (chance(c) * 4);
        for (int k = 0; k < leaves; k++) {
            stroke(c, x, y, turn + 2 * PI * k / leaves + 0.3f * chance(c), 0.4f, big, 2.1f, scaled(FRESH, 0.75f + 0.4f * chance(c)));
        }
    }
    for (int i = 0; i < tiles * tiles * 2; i++) {
        float x = chance(c) * size, y = chance(c) * size;
        for (int k = 0; k < 3; k++) {
            pebble(c, x + chance(c) * 26, y + chance(c) * 26, 1.1f, 0, (tone) { 1.9f, 1.55f, 0.9f });
        }
    }
}

static void paint_desert(canvas *c)
{
    const int size = c->size, tiles = size / 256;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float u = (float) x / size, v = (float) y / size;
            float drift = clouds(u, v, tiles * 2, 41), grit = cloud(u, v, size / 2, 43), lumps = cloud(u, v, size / 8, 45);
            // small ridges that the wind left
            float ridge = sinf((v * tiles * 9 + clouds(u, v, tiles * 2, 47) * 2.2f) * 2 * PI) * ramp(drift, 0.35f, 0.7f);
            float t = 0.78f + 0.24f * drift + 0.16f * (grit - 0.5f) + 0.16f * (lumps - 0.5f) + 0.045f * ridge;
            float warm = clouds(u, v, tiles * 3, 49) - 0.5f;
            c->pixels[y * size + x] = packed((tone) { t * (1 + warm * 0.12f), t, t * (1 - warm * 0.22f) });
        }
    }
    for (int i = 0; i < tiles * tiles * 420; i++) {
        float x = chance(c) * size, y = chance(c) * size, s = chance(c), v = 0.62f + 0.6f * chance(c), warm = chance(c) * 0.12f;
        if (chance(c) < 0.25f + cloud(x / size, y / size, tiles * 4, 51)) {
            pebble(c, x, y, 0.8f + 1.2f * s + 3.2f * s * s * s * s * s * s, chance(c) * PI, (tone) { v * (1 + warm), v, v * (1 - warm) });
        }
    }
    // dry stalks and cracks
    for (int i = 0; i < tiles * tiles * 34; i++) {
        float x = chance(c) * size, y = chance(c) * size, angle = chance(c) * 2 * PI;
        int straw = chance(c) < 0.6f;
        stroke(c, x, y, angle, (chance(c) - 0.5f) * 2, 8 + 18 * chance(c), 0.5f + 0.4f * chance(c), straw ? (tone) { 1.22f, 1.18f, 0.95f } : (tone) { 0.62f, 0.55f, 0.48f });
    }
}

void ground_paint(color_t *pixels, int size, ground_kind kind)
{
    canvas c = { pixels, size, 0x9e3779b9u + (unsigned int) kind * 77 };
    if (kind == GROUND_DESERT) {
        paint_desert(&c);
    } else {
        paint_grass(&c, kind == GROUND_LAWN);
    }
    balance(&c);
}

// ---------------------------------------------------------------------------------------------
// Water

enum { LEVELS = 512 };

static struct {
    int made;
    signed char slope[2][WAVES_SIZE * WAVES_SIZE]; // how steeply two sets of waves rise towards the light
    color_t shade[LEVELS];
} waves;

/** One set of waves that run about the way of the wind, with narrow crests and broad troughs */
static void make_wave_set(signed char *slope, float wind, unsigned int seed)
{
    enum { WAVES = 44 };
    float *height = calloc(WAVES_SIZE * WAVES_SIZE, sizeof(float)), sine[WAVES_SIZE];
    canvas c = { 0, 0, seed };
    if (!height) {
        memset(slope, 0, WAVES_SIZE * WAVES_SIZE);
        return;
    }
    for (int i = 0; i < WAVES_SIZE; i++) {
        sine[i] = sinf(2 * PI * i / WAVES_SIZE);
    }
    for (int w = 0; w < WAVES; w++) {
        // from long to short, each fitting a whole number of times
        float count = 3.0f * powf(18, (w + chance(&c)) / WAVES), angle = wind + (chance(&c) + chance(&c) - 1) * 1.35f;
        int kx = (int) lroundf(cosf(angle) * count), ky = (int) lroundf(sinf(angle) * count), phase = (int) (chance(&c) * WAVES_SIZE);
        float amplitude = 1 / powf(sqrtf((float) (kx * kx + ky * ky)) + 1, 0.92f);
        for (int y = 0; y < WAVES_SIZE; y++) {
            for (int x = 0; x < WAVES_SIZE; x++) {
                height[y * WAVES_SIZE + x] += amplitude * sine[(kx * x + ky * y + phase) & (WAVES_SIZE - 1)];
            }
        }
    }
    float square = 0;
    for (int i = 0; i < WAVES_SIZE * WAVES_SIZE; i++) {
        square += height[i] * height[i];
    }
    float unit = 1 / sqrtf(square / (WAVES_SIZE * WAVES_SIZE));
    for (int i = 0; i < WAVES_SIZE * WAVES_SIZE; i++) {
        height[i] = expf(height[i] * unit * 0.62f);
    }
    for (int y = 0; y < WAVES_SIZE; y++) {
        for (int x = 0; x < WAVES_SIZE; x++) {
            const int m = WAVES_SIZE - 1;
            float dx = height[y * WAVES_SIZE + ((x + 1) & m)] - height[y * WAVES_SIZE + ((x - 1) & m)];
            float dy = height[((y + 1) & m) * WAVES_SIZE + x] - height[((y - 1) & m) * WAVES_SIZE + x];
            float s = (dx * 0.6f + dy * 0.8f) * 300;
            slope[y * WAVES_SIZE + x] = (signed char) (s < -127 ? -127 : (s > 127 ? 127 : s));
        }
    }
    free(height);
}

static void make_waves(void)
{
    make_wave_set(waves.slope[0], 0.9f, 0x1b873593u);
    make_wave_set(waves.slope[1], 2.3f, 0xcc9e2d51u);
    float sum[3] = { 0, 0, 0 };
    tone tones[LEVELS];
    int count[LEVELS] = { 0 };
    for (int i = 0; i < WAVES_SIZE * WAVES_SIZE; i++) {
        count[waves.slope[0][i] + waves.slope[1][(i * 7 + 131) & (WAVES_SIZE * WAVES_SIZE - 1)] + LEVELS / 2]++;
    }
    for (int i = 0; i < LEVELS; i++) {
        // away from the light: the deep colour; towards it: the sky, and at last the sun itself
        float s = (i - LEVELS / 2) / 60.0f, sky = ramp(s, -0.4f, 2.2f), sun = ramp(s, 1.7f, 2.6f), deep = ramp(-s, 0, 2.2f);
        tone t = { 1 + 0.42f * sky * sky - 0.24f * deep, 1 + 0.36f * sky * sky - 0.17f * deep, 1 + 0.2f * sky * sky - 0.13f * deep };
        t = mix(t, (tone) { 1.99f, 1.99f, 1.6f }, sun * sun * 0.75f);
        tones[i] = t;
        sum[0] += t.r * count[i], sum[1] += t.g * count[i], sum[2] += t.b * count[i];
    }
    const float all = WAVES_SIZE * WAVES_SIZE;
    for (int i = 0; i < LEVELS; i++) {
        waves.shade[i] = packed((tone) { tones[i].r * all / sum[0], tones[i].g * all / sum[1], tones[i].b * all / sum[2] });
    }
    waves.made = 1;
}

void ground_paint_waves(color_t *pixels, float moment)
{
    enum { MASK = WAVES_SIZE - 1 };
    if (!waves.made) {
        make_waves();
    }
    // the two sets run across each other, gliding from pixel to pixel; after a cycle both are back where they began
    const int step = (int) (moment * WAVES_SIZE * 8), pixel = step >> 3, part = step & 7;
    for (int y = 0; y < WAVES_SIZE; y++) {
        const signed char *a = &waves.slope[0][y * WAVES_SIZE];
        const signed char *b = &waves.slope[1][((y + pixel) & MASK) * WAVES_SIZE], *next = &waves.slope[1][((y + pixel + 1) & MASK) * WAVES_SIZE];
        for (int x = 0; x < WAVES_SIZE; x++) {
            int s = (a[(x + pixel) & MASK] + b[x]) * (8 - part) + (a[(x + pixel + 1) & MASK] + next[x]) * part;
            pixels[y * WAVES_SIZE + x] = waves.shade[(s >> 3) + LEVELS / 2];
        }
    }
}

// ---------------------------------------------------------------------------------------------

int ground_smaller_pixels(int size)
{
    int count = 0;
    for (size /= 2; size >= 8; size /= 2) {
        count += size * size;
    }
    return count;
}

void ground_make_smaller(color_t *pixels, int size, int even)
{
    for (int made = 1; size >= 16; size /= 2, made++) {
        const int half = size / 2;
        color_t *out = pixels + size * size;
        for (int y = 0; y < half; y++) {
            const color_t *p = &pixels[y * 2 * size], *q = p + size;
            for (int x = 0; x < half; x++, p += 2, q += 2) {
                // red and blue together, then green
                color_t rb = (p[0] & 0xff00ff) + (p[1] & 0xff00ff) + (q[0] & 0xff00ff) + (q[1] & 0xff00ff) + 0x20002;
                color_t g = (p[0] & 0xff00) + (p[1] & 0xff00) + (q[0] & 0xff00) + (q[1] & 0xff00) + 0x200;
                out[y * half + x] = ALPHA_OPAQUE | ((rb >> 2) & 0xff00ff) | ((g >> 2) & 0xff00);
            }
        }
        if (even && made >= 3) {
            for (int i = 0; i < half * half; i++) {
                // a quarter of the way to 128 in each channel
                color_t p = out[i];
                out[i] = ALPHA_OPAQUE | ((((p & 0xff00ff) * 3 + 0x800080) >> 2) & 0xff00ff) | ((((p & 0xff00) * 3 + 0x8000) >> 2) & 0xff00);
            }
        }
        pixels = out;
    }
}
