#include "remaster.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define LANCZOS_SUPPORT 3
// how far sharpening may push a pixel past the colours of the source pixels around it, as a share
// of their spread: without a limit, grass and other noisy pictures turn into speckles
#define OVERSHOOT 0.25f

int remaster_scale(int width, int height)
{
    if (width <= 0 || height <= 0) {
        return 0;
    }
    long long pixels = (long long) width * height;
    for (int scale = 4; scale >= 2; scale--) {
        if (pixels * scale * scale <= REMASTER_MAX_PIXELS) {
            return scale;
        }
    }
    return 0;
}

static inline float clamp01(float v)
{
    return v < 0 ? 0 : (v > 1 ? 1 : v);
}

/**
 * Gives every transparent pixel the colour of the nearest opaque one (two sweeps over the picture),
 * so the filters see the picture's own colours past its outline, not black.
 * Returns 0 if the picture has no opaque pixel.
 */
static int fill_transparent(float *rgb, const unsigned char *mask, int w, int h)
{
    int n = w * h;
    int *from = malloc((size_t) n * sizeof(int));
    unsigned short *dist = malloc((size_t) n * sizeof(unsigned short));
    if (!from || !dist) {
        free(from);
        free(dist);
        return 0;
    }
    int any = 0;
    for (int i = 0; i < n; i++) {
        if (mask[i]) {
            from[i] = i;
            dist[i] = 0;
            any = 1;
        } else {
            from[i] = -1;
            dist[i] = 0xffff;
        }
    }
    if (!any) {
        free(from);
        free(dist);
        return 0;
    }
    static const int forward[4][2] = { { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };
    for (int pass = 0; pass < 2; pass++) {
        int sign = pass ? -1 : 1;
        for (int k = 0; k < n; k++) {
            int i = pass ? n - 1 - k : k;
            int x = i % w, y = i / w;
            for (int d = 0; d < 4; d++) {
                int nx = x + forward[d][0] * sign, ny = y + forward[d][1] * sign;
                if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                    continue;
                }
                int j = ny * w + nx;
                if (dist[j] != 0xffff && dist[j] + 1 < dist[i]) {
                    dist[i] = (unsigned short) (dist[j] + 1);
                    from[i] = from[j];
                }
            }
        }
    }
    for (int i = 0; i < n; i++) {
        if (!mask[i] && from[i] >= 0) {
            memcpy(&rgb[i * 3], &rgb[from[i] * 3], 3 * sizeof(float));
        }
    }
    free(from);
    free(dist);
    return 1;
}

/**
 * Finds the checkerboard dither (a pixel unlike its side neighbours but like its corner ones) and
 * blends it into the flat colour it stands for; outlines and real edges are left alone.
 */
static int smooth_dither(float *rgb, int w, int h)
{
    int n = w * h;
    float *out = malloc((size_t) n * 3 * sizeof(float));
    float *score = malloc((size_t) n * sizeof(float));
    if (!out || !score) {
        free(out);
        free(score);
        return 0;
    }
    for (int y = 0; y < h; y++) {
        int ym = y > 0 ? y - 1 : 0, yp = y < h - 1 ? y + 1 : h - 1;
        for (int x = 0; x < w; x++) {
            int xm = x > 0 ? x - 1 : 0, xp = x < w - 1 ? x + 1 : w - 1;
            const float *c = &rgb[(y * w + x) * 3];
            const float *l = &rgb[(y * w + xm) * 3], *r = &rgb[(y * w + xp) * 3];
            const float *u = &rgb[(ym * w + x) * 3], *d = &rgb[(yp * w + x) * 3];
            const float *ul = &rgb[(ym * w + xm) * 3], *ur = &rgb[(ym * w + xp) * 3];
            const float *dl = &rgb[(yp * w + xm) * 3], *dr = &rgb[(yp * w + xp) * 3];
            static const float lum[3] = { 0.3f, 0.55f, 0.15f };
            float d_orth = 0, d_diag = 0;
            float *o = &out[(y * w + x) * 3];
            for (int k = 0; k < 3; k++) {
                float orth = (l[k] + r[k] + u[k] + d[k]) * 0.25f;
                float diag = (ul[k] + ur[k] + dl[k] + dr[k]) * 0.25f;
                d_orth += (c[k] - orth) * lum[k];
                d_diag += (c[k] - diag) * lum[k];
                o[k] = (c[k] * 4 + orth * 8 + diag * 4) / 16; // the 1 2 1 / 2 4 2 / 1 2 1 tent
            }
            score[y * w + x] = clamp01((fabsf(d_orth) - fabsf(d_diag) * 1.5f) / 0.05f);
        }
    }
    for (int y = 0; y < h; y++) {
        int ym = y > 0 ? y - 1 : 0, yp = y < h - 1 ? y + 1 : h - 1;
        for (int x = 0; x < w; x++) {
            int xm = x > 0 ? x - 1 : 0, xp = x < w - 1 ? x + 1 : w - 1;
            // the pattern's other pixels too
            float s = score[y * w + x];
            float around = (score[y * w + xm] + score[y * w + xp] + score[ym * w + x] + score[yp * w + x]) * 0.25f;
            float k = clamp01(s > around ? s : around);
            float *c = &rgb[(y * w + x) * 3];
            const float *t = &out[(y * w + x) * 3];
            out[(y * w + x) * 3] = c[0] + (t[0] - c[0]) * k;
            out[(y * w + x) * 3 + 1] = c[1] + (t[1] - c[1]) * k;
            out[(y * w + x) * 3 + 2] = c[2] + (t[2] - c[2]) * k;
        }
    }
    memcpy(rgb, out, (size_t) n * 3 * sizeof(float));
    free(out);
    free(score);
    return 1;
}

static float lanczos(float x)
{
    if (x == 0) {
        return 1;
    }
    if (x <= -LANCZOS_SUPPORT || x >= LANCZOS_SUPPORT) {
        return 0;
    }
    float px = (float) M_PI * x;
    return LANCZOS_SUPPORT * sinf(px) * sinf(px / LANCZOS_SUPPORT) / (px * px);
}

/** Gaussian blur of `in` into `out` (w x h values, edges repeated) */
static void blur(const float *in, float *out, int w, int h, float sigma)
{
    float kernel[2 * 8 + 1];
    int radius = (int) ceilf(sigma * 3);
    radius = radius > 8 ? 8 : radius;
    float total = 0;
    for (int k = -radius; k <= radius; k++) {
        kernel[k + radius] = expf(-(float) (k * k) / (2 * sigma * sigma));
        total += kernel[k + radius];
    }
    float *tmp = malloc((size_t) w * h * sizeof(float));
    if (!tmp) {
        memcpy(out, in, (size_t) w * h * sizeof(float));
        return;
    }
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float sum = 0;
            for (int k = -radius; k <= radius; k++) {
                int sy = y + k < 0 ? 0 : (y + k >= h ? h - 1 : y + k);
                sum += in[sy * w + x] * kernel[k + radius];
            }
            tmp[y * w + x] = sum / total;
        }
    }
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float sum = 0;
            for (int k = -radius; k <= radius; k++) {
                int sx = x + k < 0 ? 0 : (x + k >= w ? w - 1 : x + k);
                sum += tmp[y * w + sx] * kernel[k + radius];
            }
            out[y * w + x] = sum / total;
        }
    }
    free(tmp);
}

/*
 * The look is: enlarge with Lanczos, then sharpen (a + k * (a - blur(a))) once with a broad blur
 * and twice more with a broad and a fine one. Apart from clamping, all of that is one linear
 * filter, which is worked out once: the sharpening is split into a few parts that each work along
 * rows and columns separately, and each part is combined with the Lanczos weights. Enlarging and
 * sharpening a picture is then a few passes over it that read the small picture directly.
 */
#define KERNEL_RADIUS 16                    // of the sharpening, in HD pixels
#define KERNEL_SIZE (KERNEL_RADIUS * 2 + 1)
#define RANKS 3                             // smooth parts of the sharpening
#define PARTS (RANKS + 1)                   // and the sharp middle
#define MAX_SCALE 4
#define MAX_TAPS 25

typedef struct {
    int made;
    int first[PARTS];                       // offset of the first tap, in source pixels
    int count[PARTS];
    float value[PARTS];                     // the strength of each part
    float weight[PARTS][MAX_SCALE][MAX_TAPS]; // [part][phase][tap]
} polyphase;

static polyphase filters[MAX_SCALE + 1];

// the sharpening applied to a single dot
static void sharpening_kernel(float *k)
{
    static const struct {
        float sigma, amount;
    } passes[] = { { 2.2f, 0.9f }, { 2.2f, 0.9f }, { 1.0f, 0.6f }, { 2.2f, 0.9f }, { 1.0f, 0.6f } };
    float blurred[KERNEL_SIZE * KERNEL_SIZE];
    memset(k, 0, KERNEL_SIZE * KERNEL_SIZE * sizeof(float));
    k[KERNEL_RADIUS * KERNEL_SIZE + KERNEL_RADIUS] = 1;
    for (int p = 0; p < 5; p++) {
        blur(k, blurred, KERNEL_SIZE, KERNEL_SIZE, passes[p].sigma);
        for (int i = 0; i < KERNEL_SIZE * KERNEL_SIZE; i++) {
            k[i] += passes[p].amount * (k[i] - blurred[i]);
        }
    }
}

/**
 * Splits the (symmetric) kernel into its strongest parts value * v * v^T by power iteration, so
 * kernel ~ sum of value[r] * column[r] x row[r]
 */
static void split_kernel(float *k, float (*vectors)[KERNEL_SIZE], float *values)
{
    for (int r = 0; r < RANKS; r++) {
        float v[KERNEL_SIZE], next[KERNEL_SIZE];
        for (int i = 0; i < KERNEL_SIZE; i++) {
            v[i] = 1.0f / (1 + abs(i - KERNEL_RADIUS) + r * (i & 1));
        }
        float value = 0;
        for (int iteration = 0; iteration < 300; iteration++) {
            float length = 0;
            for (int i = 0; i < KERNEL_SIZE; i++) {
                float sum = 0;
                for (int j = 0; j < KERNEL_SIZE; j++) {
                    sum += k[i * KERNEL_SIZE + j] * v[j];
                }
                next[i] = sum;
                length += sum * sum;
            }
            length = sqrtf(length);
            if (length < 1e-12f) {
                break;
            }
            // the sign of the value: whether the vector came back pointing the same way
            float dot = 0;
            for (int i = 0; i < KERNEL_SIZE; i++) {
                dot += next[i] * v[i];
            }
            value = dot < 0 ? -length : length;
            for (int i = 0; i < KERNEL_SIZE; i++) {
                v[i] = next[i] / length * (dot < 0 ? -1 : 1);
            }
        }
        for (int i = 0; i < KERNEL_SIZE; i++) {
            vectors[r][i] = v[i];
            for (int j = 0; j < KERNEL_SIZE; j++) {
                k[i * KERNEL_SIZE + j] -= value * v[i] * v[j];
            }
        }
        values[r] = value;
    }
}

// the Lanczos weight of source pixel j for HD position y, normalised as Pillow does
static float lanczos_weight(int y, int j, int scale)
{
    float center = (y + 0.5f) / scale;
    int first = (int) floorf(center - LANCZOS_SUPPORT);
    int last = (int) ceilf(center + LANCZOS_SUPPORT);
    if (j < first || j >= last) {
        return 0;
    }
    float total = 0;
    for (int i = first; i < last; i++) {
        total += lanczos(i + 0.5f - center);
    }
    return lanczos(j + 0.5f - center) / total;
}

static const polyphase *filter_for(int scale)
{
    polyphase *f = &filters[scale];
    if (f->made) {
        return f;
    }
    // the sharpening is a sharp middle (what is left of the picture itself: 1.9^3 * 1.6^2) and
    // smooth parts around it, which split well into parts along rows and columns
    float kernel[KERNEL_SIZE * KERNEL_SIZE];
    float vectors[PARTS][KERNEL_SIZE];
    float values[PARTS];
    sharpening_kernel(kernel);
    float middle = 1.9f * 1.9f * 1.9f * 1.6f * 1.6f;
    kernel[KERNEL_RADIUS * KERNEL_SIZE + KERNEL_RADIUS] -= middle;
    split_kernel(kernel, &vectors[1], &values[1]);
    memset(vectors[0], 0, sizeof(vectors[0]));
    vectors[0][KERNEL_RADIUS] = 1;
    values[0] = middle;

    // weights of the source pixels around each HD position, for an HD position far from the edges
    int base = 64;
    int half = MAX_TAPS;
    for (int r = 0; r < PARTS; r++) {
        float full[MAX_SCALE][MAX_TAPS * 2];
        float largest = 0;
        for (int phase = 0; phase < scale; phase++) {
            int y = base * scale + phase;
            for (int m = -half; m < half; m++) {
                float sum = 0;
                for (int t = -KERNEL_RADIUS; t <= KERNEL_RADIUS; t++) {
                    if (vectors[r][t + KERNEL_RADIUS] != 0) {
                        sum += vectors[r][t + KERNEL_RADIUS] * lanczos_weight(y - t, base + m, scale);
                    }
                }
                full[phase][m + half] = sum;
                largest = fabsf(sum) > largest ? fabsf(sum) : largest;
            }
        }
        // keep only the taps that matter
        int lo = half * 2, hi = -1;
        for (int phase = 0; phase < scale; phase++) {
            for (int m = 0; m < half * 2; m++) {
                if (fabsf(full[phase][m]) > largest * 1e-3f) {
                    lo = m < lo ? m : lo;
                    hi = m > hi ? m : hi;
                }
            }
        }
        if (hi < lo) {
            lo = hi = half;
        }
        if (hi - lo + 1 > MAX_TAPS) {
            int center = (lo + hi) / 2;
            lo = center - MAX_TAPS / 2;
            hi = lo + MAX_TAPS - 1;
        }
        f->first[r] = lo - half;
        f->count[r] = hi - lo + 1;
        f->value[r] = values[r];
        for (int phase = 0; phase < scale; phase++) {
            for (int m = 0; m < f->count[r]; m++) {
                f->weight[r][phase][m] = full[phase][lo + m];
            }
        }
    }
    f->made = 1;
    return f;
}

void remaster_prepare(void)
{
    for (int scale = 2; scale <= MAX_SCALE; scale++) {
        filter_for(scale);
    }
}

/**
 * Enlarges and sharpens: `rgb` is the w x h source, `hd_row` receives each HD row in turn,
 * handed to `emit` together with its number
 */
static int enlarge_sharpened(const float *rgb, int w, int h, int scale,
    void (*emit)(const float *row, int y, void *context), void *context)
{
    const polyphase *f = filter_for(scale);
    int ow = w * scale, oh = h * scale;
    int pad = MAX_TAPS + 1;
    size_t column_size = (size_t) w * 3;
    float *columns = malloc(column_size * PARTS * sizeof(float));      // one HD row, source wide
    float *padded = malloc((size_t) (w + pad * 2) * 3 * sizeof(float));
    float *phase_out = malloc(column_size * sizeof(float));
    float *row = malloc((size_t) ow * 3 * sizeof(float));
    if (!columns || !padded || !phase_out || !row) {
        free(columns);
        free(padded);
        free(phase_out);
        free(row);
        return 0;
    }
    for (int y = 0; y < oh; y++) {
        int phase = y % scale, b = y / scale;
        // down the columns: each part's column weights, times the part's value
        for (int r = 0; r < PARTS; r++) {
            float *dst = &columns[column_size * r];
            memset(dst, 0, column_size * sizeof(float));
            float value = f->value[r];
            for (int m = 0; m < f->count[r]; m++) {
                int sy = b + f->first[r] + m;
                sy = sy < 0 ? 0 : (sy >= h ? h - 1 : sy);
                const float *src = &rgb[(size_t) sy * column_size];
                float wgt = f->weight[r][phase][m] * value;
                for (size_t i = 0; i < column_size; i++) {
                    dst[i] += src[i] * wgt;
                }
            }
        }
        // then along the row, one HD phase at a time
        memset(row, 0, (size_t) ow * 3 * sizeof(float));
        for (int r = 0; r < PARTS; r++) {
            const float *src = &columns[column_size * r];
            for (int x = -pad; x < w + pad; x++) {
                int sx = x < 0 ? 0 : (x >= w ? w - 1 : x);
                memcpy(&padded[(x + pad) * 3], &src[sx * 3], 3 * sizeof(float));
            }
            for (int p = 0; p < scale; p++) {
                memset(phase_out, 0, column_size * sizeof(float));
                for (int m = 0; m < f->count[r]; m++) {
                    const float *s = &padded[(pad + f->first[r] + m) * 3];
                    float wgt = f->weight[r][p][m];
                    for (size_t i = 0; i < column_size; i++) {
                        phase_out[i] += s[i] * wgt;
                    }
                }
                for (int x = 0; x < w; x++) {
                    float *d = &row[(x * scale + p) * 3];
                    d[0] += phase_out[x * 3];
                    d[1] += phase_out[x * 3 + 1];
                    d[2] += phase_out[x * 3 + 2];
                }
            }
        }
        emit(row, y, context);
    }
    free(columns);
    free(padded);
    free(phase_out);
    free(row);
    return 1;
}

typedef struct {
    const unsigned char *mask;
    const float *rgb;       // the source after smoothing the dither
    int w, h, scale;
    float limit;            // how far past its source pixels' colours an HD pixel may go, 0..
    color_t *result;
} output;

// stores an HD row: the outline is where the enlarged opaque area covers at least half of a pixel
static void store_row(const float *row, int y, void *context)
{
    const output *o = context;
    int w = o->w, h = o->h, scale = o->scale, ow = w * scale;
    float sy = (y + 0.5f) / scale - 0.5f;
    int y0 = (int) floorf(sy);
    float fy = sy - y0;
    int y1 = y0 + 1;
    y0 = y0 < 0 ? 0 : (y0 >= h ? h - 1 : y0);
    y1 = y1 < 0 ? 0 : (y1 >= h ? h - 1 : y1);
    const unsigned char *m0 = &o->mask[y0 * w], *m1 = &o->mask[y1 * w];
    color_t *dst = &o->result[(size_t) y * ow];
    for (int x = 0; x < ow; x++) {
        float sx = (x + 0.5f) / scale - 0.5f;
        int x0 = (int) floorf(sx);
        float fx = sx - x0;
        int x1 = x0 + 1;
        x0 = x0 < 0 ? 0 : (x0 >= w ? w - 1 : x0);
        x1 = x1 < 0 ? 0 : (x1 >= w ? w - 1 : x1);
        float cover = (m0[x0] * (1 - fx) + m0[x1] * fx) * (1 - fy) + (m1[x0] * (1 - fx) + m1[x1] * fx) * fy;
        if (cover < 0.5f) {
            dst[x] = 0;
            continue;
        }
        // sharpening may not make a pixel darker or brighter than the four source pixels around
        // it (plus a little): edges stay crisp, but noise and halos do not blow up
        float v[3];
        const float *p00 = &o->rgb[(y0 * w + x0) * 3], *p10 = &o->rgb[(y0 * w + x1) * 3];
        const float *p01 = &o->rgb[(y1 * w + x0) * 3], *p11 = &o->rgb[(y1 * w + x1) * 3];
        for (int c = 0; c < 3; c++) {
            float lo = p00[c], hi = p00[c];
            lo = p10[c] < lo ? p10[c] : lo;
            hi = p10[c] > hi ? p10[c] : hi;
            lo = p01[c] < lo ? p01[c] : lo;
            hi = p01[c] > hi ? p01[c] : hi;
            lo = p11[c] < lo ? p11[c] : lo;
            hi = p11[c] > hi ? p11[c] : hi;
            float margin = (hi - lo) * o->limit;
            float k = row[x * 3 + c];
            k = k < lo - margin ? lo - margin : (k > hi + margin ? hi + margin : k);
            v[c] = clamp01(k);
        }
        int r = (int) (v[0] * 255 + 0.5f);
        int g = (int) (v[1] * 255 + 0.5f);
        int b = (int) (v[2] * 255 + 0.5f);
        dst[x] = ALPHA_OPAQUE | ((color_t) r << 16) | ((color_t) g << 8) | (color_t) b;
    }
}

int remaster_picture(const color_t *source, int width, int height, int scale, color_t *result)
{
    int w = width, h = height;
    if (w <= 0 || h <= 0 || scale < 2 || scale > MAX_SCALE) {
        return 0;
    }
    float *rgb = malloc((size_t) w * h * 3 * sizeof(float));
    unsigned char *mask = malloc((size_t) w * h);
    int ok = rgb && mask;
    if (ok) {
        for (int i = 0; i < w * h; i++) {
            color_t c = source[i];
            mask[i] = (c & 0xff000000) != 0;
            rgb[i * 3] = ((c >> 16) & 0xff) / 255.0f;
            rgb[i * 3 + 1] = ((c >> 8) & 0xff) / 255.0f;
            rgb[i * 3 + 2] = (c & 0xff) / 255.0f;
        }
        output o = { mask, rgb, w, h, scale, OVERSHOOT, result };
        ok = fill_transparent(rgb, mask, w, h) && smooth_dither(rgb, w, h) &&
            enlarge_sharpened(rgb, w, h, scale, store_row, &o);
    }
    free(rgb);
    free(mask);
    return ok;
}

void remaster_halve(const color_t *source, int width, int height, color_t *result)
{
    int ow = width / 2, oh = height / 2;
    for (int y = 0; y < oh; y++) {
        for (int x = 0; x < ow; x++) {
            const color_t *p = &source[(y * 2) * width + x * 2];
            color_t q[4] = { p[0], p[1], p[width], p[width + 1] };
            int r = 0, g = 0, b = 0, n = 0;
            for (int k = 0; k < 4; k++) {
                if (q[k] & 0xff000000) {
                    r += (q[k] >> 16) & 0xff;
                    g += (q[k] >> 8) & 0xff;
                    b += q[k] & 0xff;
                    n++;
                }
            }
            result[y * ow + x] = n >= 2 ?
                ALPHA_OPAQUE | ((color_t) (r / n) << 16) | ((color_t) (g / n) << 8) | (color_t) (b / n) : 0;
        }
    }
}
