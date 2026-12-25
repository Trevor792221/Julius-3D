#include "view3d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "render3d/mesh.h"
#include "render3d/raster.h"
#include "render3d/scene.h"
#include "render3d/texture.h"
#include "core/time.h"
#include "game/system.h"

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
#define BAND_ROWS 16 // each thread takes so many rows at a time; even, for what is worked out every other row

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
typedef struct {
    color_t *pixels;
    int stride, x, y, width, height;
    const camera3d_frame *frame;
} sky_work;

static void draw_sky_band(void *data, int index, int thread)
{
    (void) thread;
    const sky_work *w = data;
    color_t *pixels = w->pixels;
    const int stride = w->stride, x = w->x, y = w->y, width = w->width, height = w->height;
    const camera3d_frame *frame = w->frame;
    float t = tanf(frame->fov_y / 2);
    float aspect = (float) width / height;
    vec3 f = frame->forward;
    vec3 right = v3_normalize(v3_cross(f, v3(0, 1, 0)));
    vec3 up = v3_cross(right, f);
    vec3 sun = mesh_sun_direction();
    int sky_row_done = 0;
    for (int row = index * BAND_ROWS; row < (index + 1) * BAND_ROWS && row < height; row++) {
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

static int bands(int rows)
{
    return (rows + BAND_ROWS - 1) / BAND_ROWS;
}

static void draw_sky(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d_frame *frame)
{
    sky_work w = { pixels, stride, x, y, width, height, frame };
    system_parallel(bands(height), draw_sky_band, &w);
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
    float sky_mix;         // 0: the day sky as drawn, 1: the sky of this time of day
    float sun_glow;        // the low sun on the horizon (golden hour)
} time_style;

static const time_style STYLES[VIEW3D_TIME_COUNT] = {
    [VIEW3D_TIME_DAY] = { { 1, 1, 1 }, 0, 0, 0.78f, 0, SKY_ZENITH, SKY_HORIZON, 0xffc070, 0, 0, 0, 0,
        { 1, 1, 1 }, { 1, 1, 1 }, 0, 0, 0, 0 },
    [VIEW3D_TIME_GOLDEN] = { { 1, 1, 1 }, 0, 0, 0.78f, 0, 0x4a74b8, 0xf2b27a, 0xffc070, 0.9f, 0, 0, 0.35f,
        { 1.24f, 0.99f, 0.72f }, { 0.7f, 0.79f, 1.08f }, 0.22f, 0, 1, 1 },
    [VIEW3D_TIME_DUSK] = { { 0.46f, 0.45f, 0.64f }, 0.85f, 0.9f, 0.78f, 0, 0x1c2a58, 0xc07a6a, 0xf09860, 0.8f, 0.25f,
        0, 0.7f, { 1, 1, 1 }, { 1, 1, 1 }, 0.25f, 0.2f, 1, 0 },
    [VIEW3D_TIME_NIGHT] = { { 0.21f, 0.27f, 0.45f }, 1.0f, 1.0f, 0.78f, 0, 0x060a1c, 0x1c2a48, 0x3a3450, 0.5f, 1.0f,
        1.0f, 1.0f, { 1, 1, 1 }, { 1, 1, 1 }, 0.35f, 0.5f, 1, 0 },
    [VIEW3D_TIME_FESTIVAL] = { { 0.13f, 0.14f, 0.27f }, 1.15f, 1.15f, 0.92f, 1, 0x070818, 0x221c34, 0x804028, 0.75f,
        0.7f, 0.6f, 1.25f, { 1, 1, 1 }, { 1, 1, 1 }, 0.3f, 0.55f, 1, 0 },
};

// the look now: one of the styles, or a blend of two during the day and night cycle
static time_style active;
static int active_on;      // something to do: not plain day
static int lamp_posts;     // lanterns and braziers stand in the city (the cycle is on)
static int fixed_time = VIEW3D_TIME_DAY;
static float frame_clock; // extra seconds, for pictures of the flicker in tests

void view3d_add_seconds(float seconds)
{
    frame_clock += seconds;
}

void view3d_set_time(int time)
{
    fixed_time = time >= 0 && time < VIEW3D_TIME_COUNT ? time : VIEW3D_TIME_DAY;
    active = STYLES[fixed_time];
    active_on = fixed_time != VIEW3D_TIME_DAY;
    lamp_posts = active_on;
}

int view3d_time(void)
{
    return fixed_time;
}

static float clamp01(float v);

static float mixf(float a, float b, float t)
{
    return a + (b - a) * t;
}

static void blend_styles(const time_style *a, const time_style *b, float t, time_style *out)
{
    for (int ch = 0; ch < 3; ch++) {
        out->ambient[ch] = mixf(a->ambient[ch], b->ambient[ch], t);
        out->grade[ch] = mixf(a->grade[ch], b->grade[ch], t);
        out->shadow_tint[ch] = mixf(a->shadow_tint[ch], b->shadow_tint[ch], t);
    }
    out->lamps = mixf(a->lamps, b->lamps, t);
    out->windows = mixf(a->windows, b->windows, t);
    out->lit_share = mixf(a->lit_share, b->lit_share, t);
    out->festive = a->festive || b->festive;
    out->zenith = color_mix(a->zenith, b->zenith, t);
    out->horizon = color_mix(a->horizon, b->horizon, t);
    out->glow = color_mix(a->glow, b->glow, t);
    out->glow_strength = mixf(a->glow_strength, b->glow_strength, t);
    out->stars = mixf(a->stars, b->stars, t);
    out->moon = mixf(a->moon, b->moon, t);
    out->bloom = mixf(a->bloom, b->bloom, t);
    out->vignette = mixf(a->vignette, b->vignette, t);
    out->desaturate = mixf(a->desaturate, b->desaturate, t);
    out->sky_mix = mixf(a->sky_mix, b->sky_mix, t);
    out->sun_glow = mixf(a->sun_glow, b->sun_glow, t);
}

void view3d_set_cycle(float phase, int festive)
{
    if (phase < 0) {
        view3d_set_time(VIEW3D_TIME_DAY);
        lamp_posts = 0;
        return;
    }
    // dawn, a long day, the sun going down, dusk, night, and dusk again before dawn
    static const struct {
        float at;
        int style;
    } KEYS[] = {
        { 0.0f, VIEW3D_TIME_GOLDEN }, { 0.06f, VIEW3D_TIME_DAY }, { 0.46f, VIEW3D_TIME_DAY },
        { 0.52f, VIEW3D_TIME_GOLDEN }, { 0.58f, VIEW3D_TIME_DUSK }, { 0.66f, VIEW3D_TIME_NIGHT },
        { 0.90f, VIEW3D_TIME_NIGHT }, { 0.95f, VIEW3D_TIME_DUSK }, { 1.0f, VIEW3D_TIME_GOLDEN }
    };
    phase -= floorf(phase);
    int k = 0;
    while (k < (int) (sizeof(KEYS) / sizeof(KEYS[0])) - 2 && phase >= KEYS[k + 1].at) {
        k++;
    }
    int sa = KEYS[k].style, sb = KEYS[k + 1].style;
    if (festive) {
        sa = sa == VIEW3D_TIME_NIGHT ? VIEW3D_TIME_FESTIVAL : sa;
        sb = sb == VIEW3D_TIME_NIGHT ? VIEW3D_TIME_FESTIVAL : sb;
    }
    float t = (phase - KEYS[k].at) / (KEYS[k + 1].at - KEYS[k].at);
    t = clamp01(t);
    t = t * t * (3 - 2 * t);
    blend_styles(&STYLES[sa], &STYLES[sb], t, &active);
    active_on = !(sa == VIEW3D_TIME_DAY && sb == VIEW3D_TIME_DAY);
    lamp_posts = 1;
    fixed_time = VIEW3D_TIME_DAY;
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
    float e = v - 0.7f;
    return 0.7f + 0.3f * e / (e + 0.3f); // rolls off like 1 - exp, without the cost
}

// the tone curve as a table: value * TONE_STEPS -> 0..255
#define TONE_STEPS 256
#define TONE_MAX 8
static unsigned char tone_table[TONE_STEPS * TONE_MAX + 1];

static void make_tone_table(void)
{
    if (tone_table[TONE_STEPS * TONE_MAX]) {
        return;
    }
    for (int i = 0; i <= TONE_STEPS * TONE_MAX; i++) {
        tone_table[i] = (unsigned char) (tonemap((float) i / TONE_STEPS) * 255.0f + 0.5f);
    }
}

static inline color_t tone(float v)
{
    // never below 0 here: lights and colours only add up
    return v < TONE_MAX ? tone_table[(int) (v * TONE_STEPS)] : tone_table[TONE_STEPS * TONE_MAX];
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
    if (st->sun_glow > 0) {
        float towards = v3_dot(v3_normalize(v3(d.x, 0, d.z)), sun_flat);
        g *= 1 - st->sun_glow + st->sun_glow * (0.35f + 0.65f * clamp01(towards * 0.5f + 0.5f));
        float s = v3_dot(d, v3_normalize(v3(sun_flat.x, 0.08f, sun_flat.z)));
        if (s > 0.9f) {
            float sun = (s - 0.9f) * 10;
            g += (sun * sun * sun * 1.3f + (s > 0.9992f ? 2 : 0)) * st->sun_glow;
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
            float lit[3] = { mixf(out[0] * 0.6f + 0.05f, 1.0f, st->sun_glow),
                mixf(out[1] * 0.6f + 0.055f, 0.72f, st->sun_glow), mixf(out[2] * 0.6f + 0.07f, 0.55f, st->sun_glow) };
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
#define BLOOM_SHIFT 2 // on the screen: the bloom is worked out at a quarter of the size
#define MAX_BLOOM_SHIFT 5

static struct {
    color_t background;
    int finer;       // pixels where the screen has one
    int bloom_shift; // the bloom's cells: as large on the thing shown as on the screen
    int collect;     // remember the lights of the windows in this picture
    int remembered;  // that many are kept
    scene3d_light *windows;
} photo = { .finer = 1, .bloom_shift = BLOOM_SHIFT };

void view3d_set_photo(color_t background, int finer)
{
    photo.background = background & 0xffffff;
    photo.finer = 1;
    photo.bloom_shift = BLOOM_SHIFT;
    while (photo.finer < finer && photo.bloom_shift < MAX_BLOOM_SHIFT) {
        photo.finer *= 2;
        photo.bloom_shift++;
    }
}

void view3d_photo_windows(int collect)
{
    photo.collect = collect;
}


// The lighting is worked out at half the size of the picture (light changes slowly) and blended up
typedef struct {
    vec3 eye, forward, right, up;
    float tan_x, tan_y; // half the view, as a slope
    float mid_x, mid_y; // the middle of the view, as a slope: 0 unless this is a part of a picture
    int width, height;  // of the picture
} view_basis;

/** A light in the picture: where it is, how far it reaches and what it can fall on */
typedef struct {
    float x, y, z, radius;
    float r, g, b;
    float near_d, far_d;    // from here to there along the view
    float cx, cy, reach;    // the circle of light in the picture, in pixels
    int x0, x1, y0, y1;     // the part of the lighting it is in
} falling_light;

static struct {
    float *depth;     // half size: depth
    float *distance;  // half size: distance along the view (1 / depth)
    unsigned char *bloom_mask; // bloom cells with something in them or next to them
    float *position;  // half size: world position (x, y, z)
    float *normal;    // half size: direction of the surface
    float *light;     // half size: lamp light falling there (r, g, b)
    float *glow;      // half size: the bloom, blown up from the quarter size
    float *color;     // two rows of the sky colours for each thread
    float *bloom;     // bright light to spill around, at a quarter of the size
    float *bloom_tmp;
    int width, height; // there is room for a picture of this size
    scene3d_light lights[MAX_LIGHTS];
    falling_light falling[MAX_LIGHTS];
    window_cell windows[MAX_WINDOWS];
} night;

/** World position of the picture point (px, py) (pixels, may be fractional) at depth iw */
static inline vec3 world_at(const view_basis *v, float px, float py, float iw)
{
    float sx = v->mid_x + (2.0f * px / v->width - 1.0f) * v->tan_x;
    float sy = v->mid_y + (1.0f - 2.0f * py / v->height) * v->tan_y;
    float dist = 1.0f / iw;
    return v3(v->eye.x + (v->forward.x + v->right.x * sx + v->up.x * sy) * dist,
        v->eye.y + (v->forward.y + v->right.y * sx + v->up.y * sy) * dist,
        v->eye.z + (v->forward.z + v->right.z * sx + v->up.z * sy) * dist);
}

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
static int add_window_lights(const time_style *st, const view_basis *v, const color_t *pixels, int stride, int x,
    int y, const float *depth, int lw, int lh, int count, float t)
{
    int width = v->width, height = v->height;
    memset(night.windows, 0, sizeof(night.windows));
    for (int row = 0; row < height; row++) {
        const color_t *line = &pixels[(y + row) * stride + x];
        for (int col = 0; col < width; col++) {
            int i = row * width + col;
            if ((line[col] & 0xff000000) != R3D_ALPHA_WINDOW || depth[i] <= 0) {
                continue;
            }
            vec3 p = world_at(v, col + 0.5f, row + 0.5f, depth[i]);
            int cx = (int) floorf(p.x * WINDOW_CELLS), cy = (int) floorf(p.y * WINDOW_CELLS);
            int cz = (int) floorf(p.z * WINDOW_CELLS);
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
                int lx = col >> 1, ly = row >> 1;
                lx = lx >= lw ? lw - 1 : lx;
                ly = ly >= lh ? lh - 1 : ly;
                const float *n = &night.normal[(ly * lw + lx) * 3];
                w->count++;
                w->px += p.x;
                w->py += p.y;
                w->pz += p.z;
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
        l->radius = 0.9f;
        l->r = 1.0f * b * 0.75f;
        l->g = 0.56f * b * 0.75f;
        l->b = 0.22f * b * 0.75f;
        l->kind = SCENE3D_LIGHT_WINDOW;
    }
    return count;
}

static void free_night_buffers(void)
{
    free(night.depth);
    free(night.distance);
    free(night.bloom_mask);
    free(night.position);
    free(night.normal);
    free(night.light);
    free(night.glow);
    free(night.color);
    free(night.bloom);
    free(night.bloom_tmp);
    night.depth = night.distance = night.position = night.normal = night.light = night.glow = 0;
    night.color = night.bloom = night.bloom_tmp = 0;
    night.bloom_mask = 0;
    night.width = night.height = 0;
}

static int ensure_night_buffers(int width, int height)
{
    if (width <= night.width && height <= night.height) {
        return 1;
    }
    width = width > night.width ? width : night.width;
    height = height > night.height ? height : night.height;
    free_night_buffers();
    size_t low = (size_t) (width / 2 + 2) * (height / 2 + 2);
    size_t quarter = (size_t) (width / 4 + 2) * (height / 4 + 2);
    night.depth = malloc(sizeof(float) * low);
    night.distance = malloc(sizeof(float) * low);
    night.bloom_mask = malloc(quarter);
    night.position = malloc(sizeof(float) * 3 * low);
    night.normal = malloc(sizeof(float) * 3 * low);
    night.light = malloc(sizeof(float) * 3 * low);
    night.glow = malloc(sizeof(float) * 3 * low);
    night.color = malloc(sizeof(float) * 2 * 3 * width * SYSTEM_MAX_THREADS);
    night.bloom = malloc(sizeof(float) * 3 * quarter);
    night.bloom_tmp = malloc(sizeof(float) * 3 * quarter);
    if (!night.glow || !night.distance || !night.bloom_mask || !night.depth ||
        !night.position || !night.normal || !night.light || !night.color || !night.bloom || !night.bloom_tmp) {
        free_night_buffers();
        return 0;
    }
    night.width = width;
    night.height = height;
    return 1;
}

void view3d_photo_end(void)
{
    free(photo.windows);
    photo.windows = 0;
    photo.remembered = 0;
    photo.collect = 0;
    view3d_set_photo(0, 1);
    free_night_buffers(); // they may have become big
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

/** What the threads need to know for the pass, one band of rows each at a time */
typedef struct {
    const time_style *st;
    const view_basis *v;
    const float *depth;
    color_t *pixels;
    int stride, x, y;
    int lw, lh, bw, bh; // size of the lighting and of the bloom
    float bloom_step, bloom_scale;
    int use_lamps, in_photo, graded, bloom_used;
    int falling;        // lights in night.falling
    float now;
    vec3 moon_dir, sun_flat;
} night_work;

/** Finds the place in the world of each spot of the lighting */
static void light_positions_band(void *data, int index, int thread)
{
    (void) thread;
    const night_work *w = data;
    const view_basis *v = w->v;
    const float *depth = w->depth;
    const int width = v->width, height = v->height, lw = w->lw, lh = w->lh;
    for (int ly = index * BAND_ROWS; ly < (index + 1) * BAND_ROWS && ly < lh; ly++) {
        int row = ly * 2 + 1 < height ? ly * 2 + 1 : height - 1;
        for (int lx = 0; lx < lw; lx++) {
            int col = lx * 2 + 1 < width ? lx * 2 + 1 : width - 1;
            int j = ly * lw + lx;
            // the nearest of the four pixels, so that edges keep to the thing in front
            float iw = depth[row * width + col];
            float iw2 = depth[(row - 1) * width + col], iw3 = depth[row * width + col - 1];
            float iw4 = depth[(row - 1) * width + col - 1];
            iw = iw2 > iw ? iw2 : iw;
            iw = iw3 > iw ? iw3 : iw;
            iw = iw4 > iw ? iw4 : iw;
            night.depth[j] = iw;
            float *p = &night.position[j * 3];
            if (iw <= 0) {
                p[0] = p[1] = p[2] = 0;
                night.distance[j] = 1e9f;
                continue;
            }
            night.distance[j] = 1.0f / iw;
            vec3 at = world_at(v, (float) col, (float) row, iw);
            p[0] = at.x;
            p[1] = at.y;
            p[2] = at.z;
        }
    }
}

/** Finds which way the surface looks at each spot of the lighting */
static void light_normals_band(void *data, int index, int thread)
{
    (void) thread;
    const night_work *w = data;
    const view_basis *v = w->v;
    const int lw = w->lw, lh = w->lh;
    // surface direction from the neighbours, choosing the side that is on the same surface
    const float *ld = night.depth;
    for (int ly = index * BAND_ROWS; ly < (index + 1) * BAND_ROWS && ly < lh; ly++) {
        for (int lx = 0; lx < lw; lx++) {
            int j = ly * lw + lx;
            float *n = &night.normal[j * 3];
            n[0] = 0;
            n[1] = 1;
            n[2] = 0;
            if (ld[j] <= 0 || lx == 0 || ly == 0 || lx == lw - 1 || ly == lh - 1) {
                continue;
            }
            const float *p = &night.position[j * 3];
            int hx = fabsf(ld[j + 1] - ld[j]) < fabsf(ld[j - 1] - ld[j]) ? j + 1 : j - 1;
            int hy = fabsf(ld[j + lw] - ld[j]) < fabsf(ld[j - lw] - ld[j]) ? j + lw : j - lw;
            if (ld[hx] <= 0 || ld[hy] <= 0) {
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
            if (c.x * (v->eye.x - p[0]) + c.y * (v->eye.y - p[1]) + c.z * (v->eye.z - p[2]) < 0) {
                c = v3_scale(c, -1);
            }
            n[0] = c.x;
            n[1] = c.y;
            n[2] = c.z;
        }
    }
}

/** Lets the lights fall on a band of the lighting */
static void light_band(void *data, int index, int thread)
{
    (void) thread;
    const night_work *w = data;
    const int lw = w->lw, from = index * BAND_ROWS, to = from + BAND_ROWS < w->lh ? from + BAND_ROWS : w->lh;
    for (int i = 0; i < w->falling; i++) {
        const falling_light *l = &night.falling[i];
        if (l->y1 < from || l->y0 >= to) {
            continue;
        }
        const float r = l->radius, r2 = r * r, inv_r2 = 1.0f / r2, near_d = l->near_d, far_d = l->far_d;
        const float lr = l->r, lg = l->g, lb = l->b, cx = l->cx, cy = l->cy, pr = l->reach;
        const int x0 = l->x0, x1 = l->x1, y0 = l->y0, y1 = l->y1;
        for (int ly = y0 > from ? y0 : from; ly <= y1 && ly < to; ly++) {
            const float *dist_row = &night.distance[ly * lw];
            int row_x0 = x0, row_x1 = x1;
            if (pr < 1e8f) {
                // only the pixels inside the circle of light
                float dyp = ly * 2 + 1 - cy;
                float span2 = pr * pr - dyp * dyp;
                if (span2 <= 0) {
                    continue;
                }
                float span = sqrtf(span2);
                int a = (int) ((cx - span) * 0.5f), b = (int) ((cx + span) * 0.5f);
                row_x0 = a > x0 ? a : x0;
                row_x1 = b < x1 ? b : x1;
            }
            for (int lx = row_x0; lx <= row_x1; lx++) {
                float pd = dist_row[lx];
                // too near or too far along the view to be within reach (the sky is very far)
                if (pd < near_d || pd > far_d) {
                    continue;
                }
                int j = ly * lw + lx;
                const float *p = &night.position[j * 3];
                float dx = l->x - p[0], dy = l->y - p[1], dzz = l->z - p[2];
                float d2 = dx * dx + dy * dy + dzz * dzz;
                if (d2 >= r2) {
                    continue;
                }
                const float *n = &night.normal[j * 3];
                float facing = n[0] * dx + n[1] * dy + n[2] * dzz;
                if (facing < -0.2f * r) {
                    continue;
                }
                float att = 1 - d2 * inv_r2;
                att *= att;
                float ndl = (facing / sqrtf(d2 + 1e-4f) + 0.2f) * (1 / 1.2f);
                if (ndl <= 0) {
                    continue;
                }
                float k = att * ndl;
                float *o = &night.light[j * 3];
                o[0] += lr * k;
                o[1] += lg * k;
                o[2] += lb * k;
            }
        }
    }
}

/** Blows the bloom up to half the size of the picture */
static void glow_band(void *data, int index, int thread)
{
    (void) thread;
    const night_work *w = data;
    const int lw = w->lw, lh = w->lh, bw = w->bw, bh = w->bh;
    for (int ly = index * BAND_ROWS; ly < (index + 1) * BAND_ROWS && ly < lh; ly++) {
        float gy = (ly * 2 + 1.0f) / w->bloom_step - 0.5f;
        int by0 = (int) floorf(gy);
        float tby = gy - by0;
        by0 = by0 < 0 ? 0 : by0;
        int by1 = by0 + 1 >= bh ? bh - 1 : by0 + 1;
        for (int lx = 0; lx < lw; lx++) {
            float *g = &night.glow[(ly * lw + lx) * 3];
            float gx = (lx * 2 + 1.0f) / w->bloom_step - 0.5f;
            int bx0 = (int) floorf(gx);
            float tbx = gx - bx0;
            bx0 = bx0 < 0 ? 0 : bx0;
            if (!night.bloom_mask[by0 * bw + bx0]) {
                g[0] = g[1] = g[2] = 0;
                continue;
            }
            int bx1 = bx0 + 1 >= bw ? bw - 1 : bx0 + 1;
            const float *p00 = &night.bloom[(by0 * bw + bx0) * 3], *p10 = &night.bloom[(by0 * bw + bx1) * 3];
            const float *p01 = &night.bloom[(by1 * bw + bx0) * 3], *p11 = &night.bloom[(by1 * bw + bx1) * 3];
            for (int ch = 0; ch < 3; ch++) {
                float top = p00[ch] + (p10[ch] - p00[ch]) * tbx;
                float bottom = p01[ch] + (p11[ch] - p01[ch]) * tbx;
                g[ch] = (top + (bottom - top) * tby) * w->bloom_scale;
            }
        }
    }
}

/** Puts the light, the sky and the bloom together */
static void finish_band(void *data, int index, int thread)
{
    const night_work *w = data;
    const time_style *st = w->st;
    const view_basis *v = w->v;
    const float *depth = w->depth;
    const int width = v->width, height = v->height, lw = w->lw;
    float half_w = width * 0.5f, half_h = height * 0.5f;
    float *sky_rows[2] = { night.color + thread * width * 6, night.color + (thread * 2 + 1) * width * 3 }; // the sky of this row and the one above
    for (int row = index * BAND_ROWS; row < (index + 1) * BAND_ROWS && row < height; row++) {
        float sy = v->mid_y + (1.0f - 2.0f * (row + 0.5f) / height) * v->tan_y;
        color_t *line = &w->pixels[(w->y + row) * w->stride + w->x];
        float *sky = sky_rows[row & 1], *sky_above = sky_rows[(row & 1) ^ 1];
        // where this row falls between the rows of the half size lighting and of the bloom
        int light_row = (row >> 1) * lw;
        float vy = (row - half_h) / half_h;
        float vignette = w->in_photo ? 0 : st->vignette; // photos keep their corners
        float vig_row = vignette * vy * vy * 0.5f;
        float vig_x = vignette * 0.5f / (half_w * half_w);
        for (int col = 0; col < width; col++) {
            int i = row * width + col;
            color_t c = line[col];
            float rgb[3] = { channel(c, 16), channel(c, 8), channel(c, 0) };
            float out[3];
            if (depth[i] <= 0) {
                // the sky is soft: worked out for one pixel in four, the others copy it
                float *s_out = &sky[col * 3];
                if ((col & 1) && col > 0 && depth[i - 1] <= 0) {
                    s_out[0] = s_out[-3];
                    s_out[1] = s_out[-2];
                    s_out[2] = s_out[-1];
                } else if ((row & 1) && depth[i - width] <= 0) {
                    s_out[0] = sky_above[col * 3];
                    s_out[1] = sky_above[col * 3 + 1];
                    s_out[2] = sky_above[col * 3 + 2];
                } else {
                    float sx = v->mid_x + (2.0f * (col + 0.5f) / width - 1.0f) * v->tan_x;
                    vec3 d = v3_normalize(v3(v->forward.x + v->right.x * sx + v->up.x * sy, v->forward.y + v->right.y * sx + v->up.y * sy,
                        v->forward.z + v->right.z * sx + v->up.z * sy));
                    time_sky(st, d, w->moon_dir, w->sun_flat, s_out);
                    for (int ch = 0; ch < 3; ch++) {
                        s_out[ch] = mixf(rgb[ch], s_out[ch], st->sky_mix);
                    }
                }
                out[0] = s_out[0];
                out[1] = s_out[1];
                out[2] = s_out[2];
            } else {
                float l[3] = { 0, 0, 0 };
                if (w->use_lamps) {
                    const float *a = &night.light[(light_row + (col >> 1)) * 3];
                    l[0] = a[0];
                    l[1] = a[1];
                    l[2] = a[2];
                }
                float lum = rgb[0] * 0.3f + rgb[1] * 0.55f + rgb[2] * 0.15f;
                float tint[3] = { st->ambient[0], st->ambient[1], st->ambient[2] };
                if (w->graded) {
                    // golden hour: warm light, cool shadows
                    float sunlit = clamp01((lum - 0.15f) * 2.2f);
                    for (int ch = 0; ch < 3; ch++) {
                        tint[ch] *= st->shadow_tint[ch] + (st->grade[ch] - st->shadow_tint[ch]) * sunlit;
                    }
                }
                for (int ch = 0; ch < 3; ch++) {
                    // moonlight washes the colours out; lamplight shows them as they are by day
                    float moonlit = rgb[ch] + (lum - rgb[ch]) * st->desaturate;
                    out[ch] = moonlit * tint[ch] + rgb[ch] * l[ch] * 1.1f;
                }
                color_t mark = c & 0xff000000;
                if (mark == R3D_ALPHA_WINDOW && st->windows > 0.01f) {
                    vec3 p = world_at(v, col + 0.5f, row + 0.5f, depth[i]);
                    int cell_y = (int) floorf(p.y * WINDOW_CELLS);
                    unsigned int h = window_hash((int) floorf(p.x * WINDOW_CELLS), cell_y,
                        (int) floorf(p.z * WINDOW_CELLS));
                    float b = window_brightness(st, h, w->now);
                    if (b > 0) {
                        // candle light: deep orange, a little brighter low down where the flame is
                        float warm = (float) ((h >> 16) & 0xff) / 255.0f;
                        b *= 1.0f - (p.y * WINDOW_CELLS - cell_y) * 0.35f;
                        out[0] = b;
                        out[1] = b * (0.5f + 0.12f * warm);
                        out[2] = b * (0.16f + 0.1f * warm);
                    }
                } else if (mark == R3D_ALPHA_FLAME) {
                    out[0] = rgb[0] * 1.25f + 0.1f;
                    out[1] = rgb[1] * 1.1f + 0.05f;
                    out[2] = rgb[2] * 0.9f;
                }
            }
            if (w->bloom_used) {
                const float *g = &night.glow[(light_row + (col >> 1)) * 3];
                out[0] += g[0];
                out[1] += g[1];
                out[2] += g[2];
            }
            float dx = col - half_w;
            float vig = 1 - vig_row - vig_x * dx * dx;
            line[col] = ALPHA_OPAQUE | tone(out[0] * vig) << 16 | tone(out[1] * vig) << 8 | tone(out[2] * vig);
        }
    }
}

static void time_of_day_pass(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d_frame *frame)
{
    const time_style *st = &active;
    const float *depth = r3d_depth_buffer();
    if (!depth || !ensure_night_buffers(width, height)) {
        return;
    }
    float t = tanf(frame->fov_y / 2);
    float aspect = (float) width / height;
    view_basis v;
    v.eye = frame->eye;
    v.forward = frame->forward;
    v.right = v3_normalize(v3_cross(v.forward, v3(0, 1, 0)));
    v.up = v3_cross(v.right, v.forward);
    float whole = aspect * frame->part_height / frame->part_width; // shape of the whole picture
    v.tan_x = t * whole * frame->part_width;
    v.tan_y = t * frame->part_height;
    v.mid_x = t * whole * frame->part_x;
    v.mid_y = t * frame->part_y;
    v.width = width;
    v.height = height;
    vec3 f = v.forward, right = v.right, up = v.up, eye = v.eye;
    vec3 sun = mesh_sun_direction();
    vec3 sun_flat = v3_normalize(v3(sun.x, 0, sun.z));
    vec3 moon_dir = v3_normalize(v3(-sun.x * 0.6f + 0.3f, 0.42f, -sun.z * 0.6f - 0.4f));
    int in_photo = scene3d_photo() != 0;
    int use_lamps = st->lamps > 0.01f || st->windows > 0.01f, falling = 0;
    float now = (float) (time_get_millis() % 10000000) * 0.001f + frame_clock;
    const int bloom_shift = photo.bloom_shift;
    const float bloom_step = (float) (1 << bloom_shift), finer = (float) photo.finer;
    const float share_scale = 1.0f / (finer * finer); // more pixels show the same window
    int bw = (width >> bloom_shift) + 1, bh = (height >> bloom_shift) + 1;
    memset(night.bloom, 0, sizeof(float) * 3 * bw * bh);
    int bloom_used = 0;
    make_tone_table();
    // the lighting, at half size
    int lw = (width + 1) / 2, lh = (height + 1) / 2;
    night_work w = { .st = st, .v = &v, .depth = depth, .pixels = pixels, .stride = stride, .x = x, .y = y,
        .lw = lw, .lh = lh, .bw = bw, .bh = bh, .bloom_step = bloom_step, .bloom_scale = st->bloom,
        .use_lamps = use_lamps, .in_photo = in_photo, .now = now, .moon_dir = moon_dir, .sun_flat = sun_flat };
    if (use_lamps) {
        system_parallel(bands(lh), light_positions_band, &w);
        system_parallel(bands(lh), light_normals_band, &w);
        memset(night.light, 0, sizeof(float) * 3 * lw * lh);
        // the lights stand still: look them up again only now and then, or when the view moves a lot
        static int cached_count, cached_x, cached_z, cached_festive;
        static time_millis cached_at;
        float reach = frame->far_distance < 110 ? frame->far_distance : 110;
        // the lights near the camera, or near what it looks at if that is far away
        vec3 middle = v3_length(v3_sub(frame->focus, eye)) > 110 ? frame->focus : eye;
        int cx0 = (int) (middle.x - reach), cz0 = (int) (middle.z - reach);
        time_millis now_millis = time_get_millis();
        if (!cached_at || now_millis - cached_at > 1000 || abs(cx0 - cached_x) > 4 || abs(cz0 - cached_z) > 4 ||
            cached_festive != st->festive) {
            cached_count = scene3d_lights(night.lights, MAX_LIGHTS, cx0 - 4, cz0 - 4, (int) (middle.x + reach) + 4,
                (int) (middle.z + reach) + 4, st->festive);
            cached_x = cx0;
            cached_z = cz0;
            cached_festive = st->festive;
            cached_at = now_millis ? now_millis : 1;
        }
        int count = cached_count;
        int scene_lights = count;
        if (st->windows > 0.01f && photo.remembered) {
            for (int i = 0; i < photo.remembered && count < MAX_LIGHTS; i++) {
                night.lights[count++] = photo.windows[i];
            }
        } else if (st->windows > 0.01f) {
            count = add_window_lights(st, &v, pixels, stride, x, y, depth, lw, lh, count, now);
            if (photo.collect && count > scene_lights) {
                free(photo.windows);
                photo.windows = malloc(sizeof(scene3d_light) * (count - scene_lights));
                if (photo.windows) {
                    photo.remembered = count - scene_lights;
                    memcpy(photo.windows, &night.lights[scene_lights], sizeof(scene3d_light) * photo.remembered);
                }
            }
        }
        float focal = height * 0.5f / v.tan_y;
        for (int li = 0; li < count; li++) {
            const scene3d_light *l = &night.lights[li];
            vec3 d = v3(l->x - eye.x, l->y - eye.y, l->z - eye.z);
            float dz = v3_dot(d, f);
            if (dz < -l->radius) {
                continue;
            }
            float r = l->radius;
            int x0 = 0, x1 = lw - 1, y0 = 0, y1 = lh - 1;
            float cx = 0, cy = 0;
            int on_screen = 0;
            if (dz > 0.05f) {
                cx = width * 0.5f + (v3_dot(d, right) / dz - v.mid_x) * focal;
                cy = height * 0.5f - (v3_dot(d, up) / dz - v.mid_y) * focal;
                on_screen = cx >= 0 && cy >= 0 && cx < width && cy < height;
            }
            float pr = 1e9f; // reach on the picture, pixels
            if (dz > r + 0.05f) {
                pr = r / sqrtf(dz * dz - r * r) * focal + 2;
                if (pr < 3 && l->kind == SCENE3D_LIGHT_WINDOW) {
                    continue; // a dot of light far away: the glow of the window says enough
                }
                x0 = (int) ((cx - pr) * 0.5f);
                x1 = (int) ((cx + pr) * 0.5f);
                y0 = (int) ((cy - pr) * 0.5f);
                y1 = (int) ((cy + pr) * 0.5f);
                if (x1 < 0 || y1 < 0 || x0 >= lw || y0 >= lh) {
                    continue;
                }
                x0 = x0 < 0 ? 0 : x0;
                y0 = y0 < 0 ? 0 : y0;
                x1 = x1 >= lw ? lw - 1 : x1;
                y1 = y1 >= lh ? lh - 1 : y1;
            }
            float flicker = l->kind == SCENE3D_LIGHT_COOL || l->kind == SCENE3D_LIGHT_WINDOW ? 1.0f :
                candle_flicker(hash3((int) (l->x * 16), (int) (l->y * 16), (int) (l->z * 16)), now * 1.3f);
            float strength = l->kind == SCENE3D_LIGHT_WINDOW ? 1.0f : st->lamps * flicker *
                (l->kind == SCENE3D_LIGHT_FIRE ? 2.2f : (l->kind == SCENE3D_LIGHT_BRAZIER ? 1.15f : 1.0f));
            falling_light *fall = &night.falling[falling++];
            *fall = (falling_light) { l->x, l->y, l->z, r, l->r * strength, l->g * strength, l->b * strength,
                dz - r, dz + r, cx, cy, pr, x0, x1, y0, y1 };
            // a soft halo around the flame (the flame itself is drawn by the scene), unless something hides it
            if (on_screen && li < scene_lights && l->kind != SCENE3D_LIGHT_COOL) {
                int i = (int) cy * width + (int) cx;
                float iw = 1.0f / dz;
                if (depth[i] <= iw * 1.03f + 0.002f) {
                    float size = focal / dz;
                    float halo = (l->kind == SCENE3D_LIGHT_FIRE ? 0.6f : 0.12f) * size + 1.5f * finer;
                    halo = halo > 40 * finer ? 40 * finer : halo;
                    float k = 0.55f * flicker * st->lamps;
                    add_bloom(bw, bh, cx / bloom_step, cy / bloom_step, halo / bloom_step,
                        l->r * k, l->g * k, l->b * k);
                    bloom_used = 1;
                }
            }
        }
    }
    if (falling) {
        w.falling = falling;
        system_parallel(bands(lh), light_band, &w);
    }
    // what glows by itself spills light around it: lit windows and flames
    float bloom_scale = st->bloom;
    int marks = st->windows > 0.01f || use_lamps;
    if (marks) {
        for (int row = 0; row < height; row++) {
            const color_t *line = &pixels[(y + row) * stride + x];
            float *bloom_row = &night.bloom[(row >> bloom_shift) * bw * 3];
            for (int col = 0; col < width; col++) {
                color_t c = line[col];
                color_t mark = c & 0xff000000;
                if (mark == ALPHA_OPAQUE) {
                    continue;
                }
                int i = row * width + col;
                float *bp = &bloom_row[(col >> bloom_shift) * 3];
                if (mark == R3D_ALPHA_WINDOW && depth[i] > 0) {
                    vec3 p = world_at(&v, col + 0.5f, row + 0.5f, depth[i]);
                    unsigned int h = window_hash((int) floorf(p.x * WINDOW_CELLS), (int) floorf(p.y * WINDOW_CELLS),
                        (int) floorf(p.z * WINDOW_CELLS));
                    float b = window_brightness(st, h, now);
                    if (b > 0) {
                        // fade far away so the city does not sparkle
                        float dist2 = (p.x - eye.x) * (p.x - eye.x) + (p.z - eye.z) * (p.z - eye.z);
                        float share = 0.08f * b * share_scale * (dist2 < 900 || in_photo ? 1 : sqrtf(900 / dist2));
                        bp[0] += share;
                        bp[1] += share * 0.55f;
                        bp[2] += share * 0.2f;
                        bloom_used = 1;
                    }
                } else if (mark == R3D_ALPHA_FLAME) {
                    bp[0] += (channel(c, 16) * 1.25f + 0.1f) * 0.1f * share_scale;
                    bp[1] += (channel(c, 8) * 1.1f + 0.05f) * 0.1f * share_scale;
                    bp[2] += channel(c, 0) * 0.09f * share_scale;
                    bloom_used = 1;
                }
            }
        }
    }
    if (bloom_scale <= 0.01f) {
        bloom_used = 0;
    }
    if (bloom_used) {
        blur_bloom(bw, bh, 2);
        blur_bloom(bw, bh, 3);
        // a cell is looked at only if it or the cells right and below have any glow in them
        for (int by = 0; by < bh; by++) {
            for (int bx = 0; bx < bw; bx++) {
                int on = 0;
                for (int k = 0; k < 4 && !on; k++) {
                    int xx = bx + (k & 1), yy = by + (k >> 1);
                    xx = xx >= bw ? bw - 1 : xx;
                    yy = yy >= bh ? bh - 1 : yy;
                    const float *q = &night.bloom[(yy * bw + xx) * 3];
                    on = q[0] + q[1] + q[2] > 0.004f;
                }
                night.bloom_mask[by * bw + bx] = (unsigned char) on;
            }
        }
        // blown up to half size once, so that each pixel only looks up its own block
        system_parallel(bands(lh), glow_band, &w);
    }
    int graded = 0;
    for (int ch = 0; ch < 3; ch++) {
        graded |= fabsf(st->grade[ch] - 1) > 0.002f || fabsf(st->shadow_tint[ch] - 1) > 0.002f;
    }
    w.graded = graded;
    w.bloom_used = bloom_used;
    // put it together, in one go
    system_parallel(bands(height), finish_band, &w);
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
    // photos wait for the HD pictures they need, and are then drawn again with them
    int more = scene3d_photo() ? 4 : 0;
again:
    if (scene3d_photo() & SCENE3D_PHOTO_MAP_ONLY) {
        // the map alone, like a model on paper
        for (int row = 0; row < height; row++) {
            for (int col = 0; col < width; col++) {
                pixels[(y + row) * stride + x + col] = ALPHA_OPAQUE | photo.background;
            }
        }
    } else {
        draw_sky(pixels, stride, x, y, width, height, &frame);
    }
    r3d_begin(pixels, stride, x, y, width, height);
    r3d_set_camera(&frame.view, &frame.projection, frame.eye);
    color_t fog = SKY_HORIZON;
    if (active_on) {
        // fog that the pass turns into the colour of the sky at the horizon
        const time_style *st = &active;
        fog = 0;
        for (int ch = 0; ch < 3; ch++) {
            int shift = 16 - ch * 8;
            float k = st->ambient[ch] * st->grade[ch];
            float sky = channel(st->horizon, shift) + channel(st->glow, shift) * st->glow_strength * 0.6f;
            float target = mixf(channel(SKY_HORIZON, shift), sky, st->sky_mix);
            float v = clamp01(target / k);
            fog |= (color_t) (v * 255) << shift;
        }
    }
    r3d_set_fog(fog, frame.fog_start, frame.far_distance);
    int night_mode = active_on && (active.lamps > 0.01f || active.windows > 0.01f) ? (active.festive ? 2 : 1) : 0;
    scene3d_set_night(night_mode);
    scene3d_set_lamp_posts(lamp_posts, active.festive);
    if (!scene3d_photo()) {
        scene3d_build_view(frame.eye, frame.far_distance);
    }
    r3d_share_start();
    scene3d_draw(frame.eye, frame.far_distance, 1);
    r3d_share_end();
    scene3d_set_night(0);
    if (!scene3d_photo()) {
        texture3d_update_hd();
    } else if (texture3d_finish_hd() && more-- > 0) {
        goto again;
    }
    if (active_on) {
        time_of_day_pass(pixels, stride, x, y, width, height, &frame);
    }
    if (frame_out) {
        *frame_out = frame;
    }
}
