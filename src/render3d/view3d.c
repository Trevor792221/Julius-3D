#include "view3d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "render3d/mesh.h"
#include "render3d/raster.h"
#include "render3d/scene.h"
#include "core/time.h"

#define SKY_ZENITH 0x5b8fd0
#define SKY_HORIZON 0xcddbe6

static float hash_noise(int x, int y)
{
    unsigned int h = (unsigned int) x * 374761393u + (unsigned int) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 0xffff) * (1.0f / 65535.0f);
}

/** Smooth value noise, 0..1 */
static float value_noise(float x, float y)
{
    float fx = floorf(x), fy = floorf(y);
    int ix = (int) fx, iy = (int) fy;
    float tx = x - fx, ty = y - fy;
    tx = tx * tx * (3 - 2 * tx);
    ty = ty * ty * (3 - 2 * ty);
    float a = hash_noise(ix, iy), b = hash_noise(ix + 1, iy);
    float c = hash_noise(ix, iy + 1), d = hash_noise(ix + 1, iy + 1);
    return a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty;
}

static color_t mix(color_t a, color_t b, float t)
{
    return color_mix(a, b, t < 0 ? 0 : (t > 1 ? 1 : t));
}

#define SKY_STEP 4

/** Colour of the sky at column `i` of a row looking along `row_dir` */
static color_t sky_color(vec3 f, vec3 right, vec3 up, vec3 sun, vec3 row_dir, float half_width, int i, int width,
    vec3 eye)
{
    (void) f;
    (void) up;
    float sx = (2.0f * (i + 0.5f) / width - 1.0f) * half_width;
    vec3 d = v3_normalize(v3_add(row_dir, v3_scale(right, sx)));
    float elevation = d.y > 0 ? d.y : 0;
    color_t c = mix(SKY_HORIZON, SKY_ZENITH, sqrtf(elevation * 1.15f));
    // the sun's glow
    float s = v3_dot(d, sun);
    if (s > 0.6f) {
        float glow = (s - 0.6f) * 2.5f;
        glow = glow * glow * glow * 0.55f;
        if (s > 0.9985f) {
            glow = 1;
        } else if (s > 0.995f) {
            glow = glow + (s - 0.995f) * (1 / 0.0035f) * (1 - glow);
        }
        c = mix(c, 0xfff6e0, glow);
    }
    // clouds on a plane high above, fading towards the horizon
    if (d.y > 0.02f) {
        const float cloud_height = 60.0f;
        float k = cloud_height / d.y;
        float cx = (eye.x + d.x * k) * 0.012f, cz = (eye.z + d.z * k) * 0.012f;
        float n = value_noise(cx, cz) * 0.55f + value_noise(cx * 2.3f + 5.1f, cz * 2.3f + 1.7f) * 0.3f +
            value_noise(cx * 5.1f + 9.3f, cz * 5.1f + 3.1f) * 0.15f;
        float cover = (n - 0.52f) * 3.2f;
        if (cover > 0) {
            float fade = (d.y - 0.02f) * 6;
            fade = fade > 1 ? 1 : fade;
            // lit tops, a little grey where they are thick
            color_t cloud = mix(0xffffff, 0xd4dae3, (cover - 0.4f) * 0.8f);
            c = mix(c, cloud, (cover > 1 ? 1 : cover) * 0.85f * fade);
        }
    }
    return c;
}

/** Sky: blue gradient, a glow around the sun and soft clouds */
static void draw_sky(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d_frame *frame)
{
    float t = tanf(frame->fov_y / 2);
    float aspect = (float) width / height;
    vec3 f = frame->forward;
    vec3 right = v3_normalize(v3_cross(f, v3(0, 1, 0)));
    vec3 up = v3_cross(right, f);
    vec3 sun = mesh_sun_direction();
    int sky_row_done = 0;
    for (int row = 0; row < height; row++) {
        float sy = (1.0f - 2.0f * (row + 0.5f) / height) * t;
        vec3 row_dir = v3_add(f, v3_scale(up, sy));
        color_t *p = &pixels[(y + row) * stride + x];
        // rows that look down everywhere show only the horizon colour
        float max_y = row_dir.y + fabsf(right.y) * t * aspect;
        if (max_y <= 0) {
            color_t c = ALPHA_OPAQUE | SKY_HORIZON;
            for (int i = 0; i < width; i++) {
                p[i] = c;
            }
            sky_row_done = 0;
            continue;
        }
        // soft enough to work out every other row, every 4 pixels, and blend between
        if ((row & 1) && row > 0 && sky_row_done) {
            memcpy(p, p - stride, (size_t) width * sizeof(color_t));
            continue;
        }
        sky_row_done = 1;
        color_t previous = sky_color(f, right, up, sun, row_dir, t * aspect, 0, width, frame->eye);
        for (int i = 0; i < width; i += SKY_STEP) {
            int next_i = i + SKY_STEP < width ? i + SKY_STEP : width;
            color_t next = sky_color(f, right, up, sun, row_dir, t * aspect, next_i, width, frame->eye);
            for (int k = i; k < next_i; k++) {
                p[k] = ALPHA_OPAQUE | color_mix(previous, next, (float) (k - i) / (next_i - i));
            }
            previous = next;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Time of day: a pass over the finished day picture

typedef struct {
    float ambient[3];      // the day picture times this where no lamp shines
    float lamps;           // strength of the lamps (0 = none)
    float windows;         // strength of lit windows (0 = off)
    float lit_share;       // share of the windows that are lit
    int festive;           // more lanterns, in colours
    color_t zenith, horizon, glow; // sky
    float glow_strength;   // warm glow of the city (or the setting sun) along the horizon
    float stars;           // 0..1
    float moon;            // 0..1
    float bloom;           // how much bright things spill light around them
    float grade[3];        // golden hour: warm the lit parts
    float shadow_tint[3];  // golden hour: cool the shadows
    float vignette;
    float desaturate;      // night: colours fade where only the moon lights them
} time_style;

static const time_style STYLES[VIEW3D_TIME_COUNT] = {
    [VIEW3D_TIME_GOLDEN] = { { 1, 1, 1 }, 0, 0, 0, 0, 0x4a74b8, 0xf2b27a, 0xffc070, 0.9f, 0, 0, 0.35f,
        { 1.24f, 0.99f, 0.72f }, { 0.7f, 0.79f, 1.08f }, 0.22f, 0 },
    [VIEW3D_TIME_DUSK] = { { 0.46f, 0.45f, 0.64f }, 0.85f, 0.9f, 0.7f, 0, 0x1c2a58, 0xc07a6a, 0xf09860, 0.8f, 0.25f,
        0, 0.7f, { 1, 1, 1 }, { 1, 1, 1 }, 0.25f, 0.2f },
    [VIEW3D_TIME_NIGHT] = { { 0.21f, 0.27f, 0.45f }, 1.0f, 1.0f, 0.78f, 0, 0x060a1c, 0x1c2a48, 0x3a3450, 0.5f, 1.0f,
        1.0f, 1.0f, { 1, 1, 1 }, { 1, 1, 1 }, 0.35f, 0.5f },
    [VIEW3D_TIME_FESTIVAL] = { { 0.13f, 0.14f, 0.27f }, 1.15f, 1.15f, 0.92f, 1, 0x070818, 0x221c34, 0x804028, 0.75f,
        0.7f, 0.6f, 1.25f, { 1, 1, 1 }, { 1, 1, 1 }, 0.3f, 0.55f },
};

static int time_of_day = VIEW3D_TIME_DAY;
static float frame_clock; // extra seconds, for pictures of the flicker in tests

void view3d_add_seconds(float seconds)
{
    frame_clock += seconds;
}

void view3d_set_time(int time)
{
    time_of_day = time >= 0 && time < VIEW3D_TIME_COUNT ? time : VIEW3D_TIME_DAY;
}

int view3d_time(void)
{
    return time_of_day;
}

static unsigned int hash3(int x, int y, int z)
{
    unsigned int h = (unsigned int) x * 73856093u ^ (unsigned int) y * 19349663u ^ (unsigned int) z * 83492791u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/** Candle or torch light: a slow sway with quick flutters, different for each seed (0.7 .. 1.1) */
static float candle_flicker(unsigned int seed, float t)
{
    float p = (float) (seed & 0xffff) * 0.00037f;
    float speed = 0.8f + (float) ((seed >> 16) & 0xff) / 255.0f * 0.5f;
    t *= speed;
    float f = 0.9f + 0.06f * sinf(t * 2.3f + p) + 0.05f * sinf(t * 7.9f + p * 2.1f) +
        0.04f * sinf(t * 13.7f + p * 3.7f);
    // now and then the flame gutters
    float g = sinf(t * 0.71f + p * 5.3f);
    if (g > 0.93f) {
        f -= (g - 0.93f) * 2.5f;
    }
    return f;
}

static float clamp01(float v)
{
    return v < 0 ? 0 : (v > 1 ? 1 : v);
}

/** Soft shoulder: values above 0.7 roll off towards 1 instead of clipping */
static float tonemap(float v)
{
    if (v <= 0.7f) {
        return v < 0 ? 0 : v;
    }
    return 0.7f + 0.3f * (1 - expf(-(v - 0.7f) / 0.3f));
}

static float channel(color_t c, int shift)
{
    return (float) ((c >> shift) & 0xff) * (1.0f / 255.0f);
}

/** Sky for the time of day in direction d (normalized) */
static void time_sky(const time_style *st, vec3 d, vec3 moon_dir, vec3 sun_flat, float out[3])
{
    float e = d.y > 0 ? d.y : 0;
    float k = sqrtf(e * 1.2f);
    k = k > 1 ? 1 : k;
    for (int c = 0; c < 3; c++) {
        int shift = 16 - c * 8;
        out[c] = channel(st->horizon, shift) + (channel(st->zenith, shift) - channel(st->horizon, shift)) * k;
    }
    // glow along the horizon: the city's lights, or the low sun
    float g = expf(-e * 9) * st->glow_strength;
    if (st->grade[0] != 1) {
        float towards = v3_dot(v3_normalize(v3(d.x, 0, d.z)), sun_flat);
        g *= 0.35f + 0.65f * clamp01(towards * 0.5f + 0.5f);
        float s = v3_dot(d, v3_normalize(v3(sun_flat.x, 0.08f, sun_flat.z)));
        if (s > 0.9f) {
            float sun = (s - 0.9f) * 10;
            g += sun * sun * sun * 1.3f;
            if (s > 0.9992f) {
                g += 2;
            }
        }
    }
    for (int c = 0; c < 3; c++) {
        out[c] += channel(st->glow, 16 - c * 8) * g;
    }
    if (st->stars > 0 && e > 0.04f) {
        float u = d.x / (d.y + 0.2f) * 260, v = d.z / (d.y + 0.2f) * 260;
        int iu = (int) floorf(u), iv = (int) floorf(v);
        unsigned int h = hash3(iu, iv, 7);
        if ((h & 0x3ff) < 5) {
            float fu = u - iu - 0.5f, fv = v - iv - 0.5f;
            float b = (1 - (fu * fu + fv * fv) * 4) * (0.35f + (float) ((h >> 10) & 0xff) / 255.0f * 0.65f);
            b *= st->stars * clamp01((e - 0.04f) * 8);
            if (b > 0) {
                out[0] += b * 0.9f;
                out[1] += b * 0.92f;
                out[2] += b;
            }
        }
    }
    if (st->moon > 0) {
        float m = v3_dot(d, moon_dir);
        if (m > 0.9988f) {
            // the disc, with darker seas
            float n = value_noise(d.x * 900, d.z * 900 + d.y * 400);
            float b = st->moon * (0.82f + 0.18f * n);
            out[0] = out[0] * 0.1f + b * 0.95f;
            out[1] = out[1] * 0.1f + b * 0.95f;
            out[2] = out[2] * 0.1f + b * 0.9f;
        } else if (m > 0.97f) {
            float halo = (m - 0.97f) / 0.0288f;
            halo = halo * halo * halo * 0.35f * st->moon;
            out[0] += halo * 0.7f;
            out[1] += halo * 0.78f;
            out[2] += halo * 0.95f;
        }
    }
    // soft clouds, lit by the moon or the glow
    if (d.y > 0.02f) {
        float kk = 60.0f / d.y;
        float cx = d.x * kk * 0.012f, cz = d.z * kk * 0.012f;
        float n = value_noise(cx, cz) * 0.55f + value_noise(cx * 2.3f + 5.1f, cz * 2.3f + 1.7f) * 0.3f +
            value_noise(cx * 5.1f + 9.3f, cz * 5.1f + 3.1f) * 0.15f;
        float cover = clamp01((n - 0.55f) * 3) * clamp01((d.y - 0.02f) * 6) * 0.6f;
        if (cover > 0) {
            float lit[3] = { out[0] * 0.6f + 0.05f, out[1] * 0.6f + 0.055f, out[2] * 0.6f + 0.07f };
            if (st->grade[0] != 1) {
                lit[0] = 1.0f;
                lit[1] = 0.72f;
                lit[2] = 0.55f;
            }
            for (int c = 0; c < 3; c++) {
                out[c] += (lit[c] - out[c]) * cover;
            }
        }
    }
}

#define MAX_LIGHTS 6000
#define WINDOW_CELLS 2.5f   // windows are told apart by cells this many to a tile
#define MAX_WINDOWS 8192    // size of the table of windows in the picture (a power of 2)

typedef struct {
    int x, y, z;            // cell
    int count;              // pixels; 0 = empty slot
    float px, py, pz;       // sum of positions
    float nx, ny, nz;       // sum of surface directions
} window_cell;
#define BLOOM_SHIFT 2

static struct {
    float *position;  // world position of each pixel (x, y, z)
    float *normal;
    float *light;     // lamp light falling on each pixel (r, g, b)
    float *bloom;     // bright light to spill around, at a quarter of the size
    float *bloom_tmp;
    int size;
    scene3d_light lights[MAX_LIGHTS];
    window_cell windows[MAX_WINDOWS];
} night;

static unsigned int window_hash(int x, int y, int z)
{
    return hash3(x, y, z);
}

/** Whether the window in this cell has a light on, and how bright (with its flicker) */
static float window_brightness(const time_style *st, unsigned int h, float t)
{
    if ((float) (h & 0xff) >= st->lit_share * 256) {
        return 0;
    }
    return st->windows * (0.75f + 0.4f * (float) ((h >> 8) & 0xff) / 255.0f) * candle_flicker(h, t);
}

/** Finds the windows in the picture and adds the light that each throws out into the street */
static int add_window_lights(const time_style *st, const color_t *pixels, int stride, int x, int y, int width,
    int height, const float *depth, int count, float t)
{
    memset(night.windows, 0, sizeof(night.windows));
    for (int row = 0; row < height; row++) {
        const color_t *line = &pixels[(y + row) * stride + x];
        for (int col = 0; col < width; col++) {
            int i = row * width + col;
            if ((line[col] & 0xff000000) != R3D_ALPHA_WINDOW || depth[i] <= 0) {
                continue;
            }
            const float *p = &night.position[i * 3];
            int cx = (int) floorf(p[0] * WINDOW_CELLS), cy = (int) floorf(p[1] * WINDOW_CELLS);
            int cz = (int) floorf(p[2] * WINDOW_CELLS);
            unsigned int slot = window_hash(cx, cy, cz) & (MAX_WINDOWS - 1);
            for (int probe = 0; probe < 16; probe++, slot = (slot + 1) & (MAX_WINDOWS - 1)) {
                window_cell *w = &night.windows[slot];
                if (w->count && (w->x != cx || w->y != cy || w->z != cz)) {
                    continue;
                }
                if (!w->count) {
                    w->x = cx;
                    w->y = cy;
                    w->z = cz;
                }
                const float *n = &night.normal[i * 3];
                w->count++;
                w->px += p[0];
                w->py += p[1];
                w->pz += p[2];
                w->nx += n[0];
                w->ny += n[1];
                w->nz += n[2];
                break;
            }
        }
    }
    for (int k = 0; k < MAX_WINDOWS && count < MAX_LIGHTS; k++) {
        const window_cell *w = &night.windows[k];
        if (w->count < 2) {
            continue;
        }
        float b = window_brightness(st, window_hash(w->x, w->y, w->z), t);
        if (b <= 0) {
            continue;
        }
        float inv = 1.0f / w->count;
        vec3 n = v3(w->nx * inv, w->ny * inv * 0.3f, w->nz * inv); // light spills out and down
        float len = sqrtf(v3_dot(n, n));
        n = len > 1e-4f ? v3_scale(n, 1 / len) : v3(0, 0, 0);
        scene3d_light *l = &night.lights[count++];
        l->x = w->px * inv + n.x * 0.14f;
        l->y = w->py * inv - 0.02f;
        l->z = w->pz * inv + n.z * 0.14f;
        l->radius = 1.1f;
        l->r = 1.0f * b * 0.65f;
        l->g = 0.56f * b * 0.65f;
        l->b = 0.22f * b * 0.65f;
        l->kind = SCENE3D_LIGHT_WINDOW;
    }
    return count;
}

static int ensure_night_buffers(int width, int height)
{
    int size = width * height;
    if (size <= night.size) {
        return 1;
    }
    free(night.position);
    free(night.normal);
    free(night.light);
    free(night.bloom);
    free(night.bloom_tmp);
    night.position = malloc(sizeof(float) * 3 * size);
    night.normal = malloc(sizeof(float) * 3 * size);
    night.light = malloc(sizeof(float) * 3 * size);
    night.bloom = malloc(sizeof(float) * 3 * size);
    night.bloom_tmp = malloc(sizeof(float) * 3 * size);
    if (!night.position || !night.normal || !night.light || !night.bloom || !night.bloom_tmp) {
        night.size = 0;
        return 0;
    }
    night.size = size;
    return 1;
}

static void add_bloom(int bw, int bh, float bx, float by, float radius, float r, float g, float b)
{
    int x0 = (int) floorf(bx - radius), x1 = (int) ceilf(bx + radius);
    int y0 = (int) floorf(by - radius), y1 = (int) ceilf(by + radius);
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    x1 = x1 >= bw ? bw - 1 : x1;
    y1 = y1 >= bh ? bh - 1 : y1;
    float inv = 1.0f / (radius * radius);
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            float dx = x + 0.5f - bx, dy = y + 0.5f - by;
            float f = 1 - (dx * dx + dy * dy) * inv;
            if (f > 0) {
                f *= f;
                float *p = &night.bloom[(y * bw + x) * 3];
                p[0] += r * f;
                p[1] += g * f;
                p[2] += b * f;
            }
        }
    }
}

static void blur_bloom(int bw, int bh, int radius)
{
    float *a = night.bloom, *t = night.bloom_tmp;
    float norm = 1.0f / (2 * radius + 1);
    for (int y = 0; y < bh; y++) {
        for (int x = 0; x < bw; x++) {
            float s[3] = { 0, 0, 0 };
            for (int k = -radius; k <= radius; k++) {
                int xx = x + k < 0 ? 0 : (x + k >= bw ? bw - 1 : x + k);
                const float *p = &a[(y * bw + xx) * 3];
                s[0] += p[0];
                s[1] += p[1];
                s[2] += p[2];
            }
            float *o = &t[(y * bw + x) * 3];
            o[0] = s[0] * norm;
            o[1] = s[1] * norm;
            o[2] = s[2] * norm;
        }
    }
    for (int y = 0; y < bh; y++) {
        for (int x = 0; x < bw; x++) {
            float s[3] = { 0, 0, 0 };
            for (int k = -radius; k <= radius; k++) {
                int yy = y + k < 0 ? 0 : (y + k >= bh ? bh - 1 : y + k);
                const float *p = &t[(yy * bw + x) * 3];
                s[0] += p[0];
                s[1] += p[1];
                s[2] += p[2];
            }
            float *o = &a[(y * bw + x) * 3];
            o[0] = s[0] * norm;
            o[1] = s[1] * norm;
            o[2] = s[2] * norm;
        }
    }
}

static void time_of_day_pass(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d_frame *frame)
{
    const time_style *st = &STYLES[time_of_day];
    const float *depth = r3d_depth_buffer();
    if (!depth || !ensure_night_buffers(width, height)) {
        return;
    }
    float t = tanf(frame->fov_y / 2);
    float aspect = (float) width / height;
    vec3 f = frame->forward;
    vec3 right = v3_normalize(v3_cross(f, v3(0, 1, 0)));
    vec3 up = v3_cross(right, f);
    vec3 eye = frame->eye;
    vec3 sun = mesh_sun_direction();
    vec3 sun_flat = v3_normalize(v3(sun.x, 0, sun.z));
    vec3 moon_dir = v3_normalize(v3(-sun.x * 0.6f + 0.3f, 0.42f, -sun.z * 0.6f - 0.4f));
    int use_lamps = st->lamps > 0;
    float now = (float) (time_get_millis() % 10000000) * 0.001f + frame_clock;
    // where each pixel is in the world
    for (int row = 0; row < height; row++) {
        float sy = (1.0f - 2.0f * (row + 0.5f) / height) * t;
        for (int col = 0; col < width; col++) {
            int i = row * width + col;
            float iw = depth[i];
            float *p = &night.position[i * 3];
            if (iw <= 0) {
                p[0] = p[1] = p[2] = 0;
                continue;
            }
            float sx = (2.0f * (col + 0.5f) / width - 1.0f) * t * aspect;
            float dist = 1.0f / iw;
            p[0] = eye.x + (f.x + right.x * sx + up.x * sy) * dist;
            p[1] = eye.y + (f.y + right.y * sx + up.y * sy) * dist;
            p[2] = eye.z + (f.z + right.z * sx + up.z * sy) * dist;
        }
    }
    int bw = (width >> BLOOM_SHIFT) + 1, bh = (height >> BLOOM_SHIFT) + 1;
    memset(night.bloom, 0, sizeof(float) * 3 * bw * bh);
    if (use_lamps) {
        // surface direction from the neighbours, choosing the side that is on the same surface
        for (int row = 0; row < height; row++) {
            for (int col = 0; col < width; col++) {
                int i = row * width + col;
                float *n = &night.normal[i * 3];
                n[0] = 0;
                n[1] = 1;
                n[2] = 0;
                if (depth[i] <= 0 || col == 0 || row == 0 || col == width - 1 || row == height - 1) {
                    continue;
                }
                const float *p = &night.position[i * 3];
                int hx = fabsf(depth[i + 1] - depth[i]) < fabsf(depth[i - 1] - depth[i]) ? i + 1 : i - 1;
                int hy = fabsf(depth[i + width] - depth[i]) < fabsf(depth[i - width] - depth[i]) ? i + width : i - width;
                if (depth[hx] <= 0 || depth[hy] <= 0) {
                    continue;
                }
                const float *px = &night.position[hx * 3], *py = &night.position[hy * 3];
                vec3 a = v3(px[0] - p[0], px[1] - p[1], px[2] - p[2]);
                vec3 b = v3(py[0] - p[0], py[1] - p[1], py[2] - p[2]);
                vec3 c = v3_cross(a, b);
                float len = sqrtf(v3_dot(c, c));
                if (len < 1e-9f) {
                    continue;
                }
                c = v3_scale(c, 1 / len);
                if (c.x * (eye.x - p[0]) + c.y * (eye.y - p[1]) + c.z * (eye.z - p[2]) < 0) {
                    c = v3_scale(c, -1);
                }
                n[0] = c.x;
                n[1] = c.y;
                n[2] = c.z;
            }
        }
        memset(night.light, 0, sizeof(float) * 3 * width * height);
        float reach = frame->far_distance < 110 ? frame->far_distance : 110;
        int count = scene3d_lights(night.lights, MAX_LIGHTS, (int) (eye.x - reach), (int) (eye.z - reach),
            (int) (eye.x + reach), (int) (eye.z + reach), st->festive);
        int scene_lights = count;
        if (st->windows > 0) {
            count = add_window_lights(st, pixels, stride, x, y, width, height, depth, count, now);
        }
        float focal = height * 0.5f / t;
        for (int li = 0; li < count; li++) {
            const scene3d_light *l = &night.lights[li];
            vec3 v = v3(l->x - eye.x, l->y - eye.y, l->z - eye.z);
            float dz = v3_dot(v, f);
            if (dz < -l->radius) {
                continue;
            }
            float r = l->radius;
            int x0 = 0, x1 = width - 1, y0 = 0, y1 = height - 1;
            float cx = 0, cy = 0;
            int on_screen = 0;
            if (dz > r + 0.05f) {
                cx = width * 0.5f + v3_dot(v, right) / dz * focal;
                cy = height * 0.5f - v3_dot(v, up) / dz * focal;
                float pr = r / (dz - r * 0.7f) * focal * 1.1f;
                x0 = (int) (cx - pr);
                x1 = (int) (cx + pr);
                y0 = (int) (cy - pr);
                y1 = (int) (cy + pr);
                if (x1 < 0 || y1 < 0 || x0 >= width || y0 >= height) {
                    continue;
                }
                x0 = x0 < 0 ? 0 : x0;
                y0 = y0 < 0 ? 0 : y0;
                x1 = x1 >= width ? width - 1 : x1;
                y1 = y1 >= height ? height - 1 : y1;
                on_screen = cx >= 0 && cy >= 0 && cx < width && cy < height;
            } else if (dz > 0.05f) {
                cx = width * 0.5f + v3_dot(v, right) / dz * focal;
                cy = height * 0.5f - v3_dot(v, up) / dz * focal;
                on_screen = cx >= 0 && cy >= 0 && cx < width && cy < height;
            }
            float flicker = l->kind == SCENE3D_LIGHT_COOL || l->kind == SCENE3D_LIGHT_WINDOW ? 1.0f :
                candle_flicker(hash3((int) (l->x * 16), (int) (l->y * 16), (int) (l->z * 16)), now * 1.3f);
            float strength = l->kind == SCENE3D_LIGHT_WINDOW ? 1.0f : st->lamps * flicker *
                (l->kind == SCENE3D_LIGHT_FIRE ? 2.2f : (l->kind == SCENE3D_LIGHT_BRAZIER ? 1.15f : 1.0f));
            float lr = l->r * strength, lg = l->g * strength, lb = l->b * strength;
            float inv_r2 = 1.0f / (r * r);
            for (int row = y0; row <= y1; row++) {
                for (int col = x0; col <= x1; col++) {
                    int i = row * width + col;
                    if (depth[i] <= 0) {
                        continue;
                    }
                    const float *p = &night.position[i * 3];
                    float dx = l->x - p[0], dy = l->y - p[1], dzz = l->z - p[2];
                    float d2 = dx * dx + dy * dy + dzz * dzz;
                    if (d2 >= r * r) {
                        continue;
                    }
                    float att = 1 - d2 * inv_r2;
                    att *= att;
                    const float *n = &night.normal[i * 3];
                    float inv_d = 1.0f / sqrtf(d2 + 1e-4f);
                    float ndl = (n[0] * dx + n[1] * dy + n[2] * dzz) * inv_d;
                    ndl = (ndl + 0.2f) * (1 / 1.2f);
                    if (ndl <= 0) {
                        continue;
                    }
                    float k = att * ndl;
                    float *o = &night.light[i * 3];
                    o[0] += lr * k;
                    o[1] += lg * k;
                    o[2] += lb * k;
                }
            }
            // a soft halo around the flame (the flame itself is drawn by the scene), unless something hides it
            if (on_screen && li < scene_lights && l->kind != SCENE3D_LIGHT_COOL) {
                int i = (int) cy * width + (int) cx;
                float iw = 1.0f / dz;
                if (depth[i] <= iw * 1.03f + 0.002f) {
                    float size = focal / dz;
                    float halo = (l->kind == SCENE3D_LIGHT_FIRE ? 0.6f : 0.12f) * size + 1.5f;
                    halo = halo > 40 ? 40 : halo;
                    float k = 0.55f * flicker * st->lamps;
                    add_bloom(bw, bh, cx / (1 << BLOOM_SHIFT), cy / (1 << BLOOM_SHIFT), halo / (1 << BLOOM_SHIFT),
                        l->r * k, l->g * k, l->b * k);
                }
            }
        }
    }
    // put it together
    float bloom_scale = st->bloom;
    for (int row = 0; row < height; row++) {
        float sy = (1.0f - 2.0f * (row + 0.5f) / height) * t;
        color_t *line = &pixels[(y + row) * stride + x];
        for (int col = 0; col < width; col++) {
            int i = row * width + col;
            color_t c = line[col];
            float rgb[3] = { channel(c, 16), channel(c, 8), channel(c, 0) };
            float out[3];
            if (depth[i] <= 0) {
                float sx = (2.0f * (col + 0.5f) / width - 1.0f) * t * aspect;
                vec3 d = v3_normalize(v3(f.x + right.x * sx + up.x * sy, f.y + right.y * sx + up.y * sy,
                    f.z + right.z * sx + up.z * sy));
                time_sky(st, d, moon_dir, sun_flat, out);
            } else {
                const float *p = &night.position[i * 3];
                color_t mark = c & 0xff000000;
                float dist2 = (p[0] - eye.x) * (p[0] - eye.x) + (p[2] - eye.z) * (p[2] - eye.z);
                if (st->grade[0] != 1) {
                    // golden hour: warm light, cool shadows
                    float lum = rgb[0] * 0.3f + rgb[1] * 0.55f + rgb[2] * 0.15f;
                    float k = clamp01((lum - 0.15f) * 2.2f);
                    for (int ch = 0; ch < 3; ch++) {
                        out[ch] = rgb[ch] * (st->shadow_tint[ch] + (st->grade[ch] - st->shadow_tint[ch]) * k);
                    }
                } else {
                    const float *l = &night.light[i * 3];
                    float lum = rgb[0] * 0.3f + rgb[1] * 0.55f + rgb[2] * 0.15f;
                    for (int ch = 0; ch < 3; ch++) {
                        // moonlight washes the colours out; lamplight shows them as they are by day
                        float moonlit = rgb[ch] + (lum - rgb[ch]) * st->desaturate;
                        out[ch] = moonlit * st->ambient[ch] + rgb[ch] * l[ch] * 1.1f;
                    }
                    if (mark == R3D_ALPHA_WINDOW && st->windows > 0) {
                        int cell_x = (int) floorf(p[0] * WINDOW_CELLS), cell_y = (int) floorf(p[1] * WINDOW_CELLS);
                        int cell_z = (int) floorf(p[2] * WINDOW_CELLS);
                        unsigned int h = window_hash(cell_x, cell_y, cell_z);
                        float b = window_brightness(st, h, now);
                        if (b > 0) {
                            // candle light: deep orange, a little brighter low down where the flame is
                            float warm = (float) ((h >> 16) & 0xff) / 255.0f;
                            float low = 1.0f - (p[1] * WINDOW_CELLS - cell_y) * 0.35f;
                            b *= low;
                            out[0] = b * 1.0f;
                            out[1] = b * (0.5f + 0.12f * warm);
                            out[2] = b * (0.16f + 0.1f * warm);
                            // fade far away so the city does not sparkle
                            float fade = dist2 < 900 ? 1 : sqrtf(900 / dist2);
                            float *bp = &night.bloom[(((row >> BLOOM_SHIFT) * bw) + (col >> BLOOM_SHIFT)) * 3];
                            float share = 0.08f * fade;
                            bp[0] += out[0] * share;
                            bp[1] += out[1] * share;
                            bp[2] += out[2] * share;
                        }
                    } else if (mark == R3D_ALPHA_FLAME) {
                        out[0] = rgb[0] * 1.25f + 0.1f;
                        out[1] = rgb[1] * 1.1f + 0.05f;
                        out[2] = rgb[2] * 0.9f;
                        float *bp = &night.bloom[(((row >> BLOOM_SHIFT) * bw) + (col >> BLOOM_SHIFT)) * 3];
                        bp[0] += out[0] * 0.1f;
                        bp[1] += out[1] * 0.1f;
                        bp[2] += out[2] * 0.1f;
                    }
                }
            }
            night.light[i * 3 + 0] = out[0];
            night.light[i * 3 + 1] = out[1];
            night.light[i * 3 + 2] = out[2];
        }
    }
    if (bloom_scale > 0) {
        blur_bloom(bw, bh, 2);
        blur_bloom(bw, bh, 3);
    }
    if (!use_lamps) {
        // the light buffer was not cleared: nothing else wrote to it
    }
    float half_w = width * 0.5f, half_h = height * 0.5f;
    for (int row = 0; row < height; row++) {
        color_t *line = &pixels[(y + row) * stride + x];
        float fy = (row + 0.5f) / (1 << BLOOM_SHIFT) - 0.5f;
        int by0 = (int) floorf(fy);
        float ty = fy - by0;
        by0 = by0 < 0 ? 0 : by0;
        int by1 = by0 + 1 >= bh ? bh - 1 : by0 + 1;
        float vy = (row - half_h) / half_h;
        for (int col = 0; col < width; col++) {
            int i = row * width + col;
            float *o = &night.light[i * 3];
            float fx = (col + 0.5f) / (1 << BLOOM_SHIFT) - 0.5f;
            int bx0 = (int) floorf(fx);
            float tx = fx - bx0;
            bx0 = bx0 < 0 ? 0 : bx0;
            int bx1 = bx0 + 1 >= bw ? bw - 1 : bx0 + 1;
            float vx = (col - half_w) / half_w;
            float vig = 1 - st->vignette * (vx * vx + vy * vy) * 0.5f;
            color_t result = ALPHA_OPAQUE;
            for (int ch = 0; ch < 3; ch++) {
                float b00 = night.bloom[(by0 * bw + bx0) * 3 + ch], b10 = night.bloom[(by0 * bw + bx1) * 3 + ch];
                float b01 = night.bloom[(by1 * bw + bx0) * 3 + ch], b11 = night.bloom[(by1 * bw + bx1) * 3 + ch];
                float b = (b00 + (b10 - b00) * tx) + ((b01 + (b11 - b01) * tx) - (b00 + (b10 - b00) * tx)) * ty;
                float v = tonemap((o[ch] + b * bloom_scale) * vig);
                result |= (color_t) (v * 255.0f + 0.5f) << (16 - ch * 8);
            }
            line[col] = result;
        }
    }
}

void view3d_render(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d *camera, camera3d_frame *frame_out)
{
    if (width <= 0 || height <= 0) {
        return;
    }
    scene3d_update();
    camera3d_frame frame;
    camera3d_compute(camera, (float) width / height, &frame);
    draw_sky(pixels, stride, x, y, width, height, &frame);
    r3d_begin(pixels, stride, x, y, width, height);
    r3d_set_camera(&frame.view, &frame.projection, frame.eye);
    color_t fog = SKY_HORIZON;
    if (time_of_day != VIEW3D_TIME_DAY) {
        // fog that the pass turns into the colour of the sky at the horizon
        const time_style *st = &STYLES[time_of_day];
        fog = 0;
        for (int ch = 0; ch < 3; ch++) {
            float k = st->grade[0] != 1 ? st->grade[ch] : st->ambient[ch];
            float target = channel(st->horizon, 16 - ch * 8) + channel(st->glow, 16 - ch * 8) * st->glow_strength * 0.6f;
            float v = clamp01(target / k);
            fog |= (color_t) (v * 255) << (16 - ch * 8);
        }
    }
    r3d_set_fog(fog, frame.fog_start, frame.far_distance);
    scene3d_set_night(time_of_day == VIEW3D_TIME_DUSK || time_of_day == VIEW3D_TIME_NIGHT ||
        time_of_day == VIEW3D_TIME_FESTIVAL ? (time_of_day == VIEW3D_TIME_FESTIVAL ? 2 : 1) : 0);
    scene3d_draw(frame.eye, frame.far_distance, 1);
    scene3d_set_night(0);
    if (time_of_day != VIEW3D_TIME_DAY) {
        time_of_day_pass(pixels, stride, x, y, width, height, &frame);
    }
    if (frame_out) {
        *frame_out = frame;
    }
}
