#include "raster.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game/system.h"

typedef struct {
    float x, y, z, w; // clip space
    float r, g, b;    // colour 0..255
    float u, v;       // texel coordinates
    float l, f;       // texel brightness, fog amount
    float sx, sy, sz; // where to look up the shadow map
    float d;          // share of direct sunlight, 0 = no shadows
} clip_vertex;

typedef struct {
    float x, y;   // screen position
    float iw;     // 1 / w, used as depth (larger = nearer)
    float r, g, b;
    float uw, vw; // u / w, v / w
    float l, f;
    float sxw, syw, szw; // shadow map position / w
    float d;
} screen_vertex;

static struct {
    color_t *pixels;
    int stride;
    int x;
    int y;
    int width;
    int height;
    float *depth;
    size_t depth_size;
    mat4 view_projection;
    vec3 eye;
    struct {
        float r, g, b;
        float start;
        float end;
        int enabled;
    } fog;
    r3d_stats stats;
} r3d;

// how triangles are painted
typedef struct {
    const r3d_texture *texture; // none for plain coloured triangles
    int alpha_test;
    int shadows;
    unsigned int glass; // 1-255: flat triangles blended over what is drawn, leaving the depth alone
    color_t alpha;      // top byte of the pixels written: marks what gives its own light at night
} surface;

static surface current = { 0, 0, 0, 0, ALPHA_OPAQUE };

// one call to draw triangles
typedef struct {
    surface look;
    const void *vertices; // r3d_tvertex with a texture, else r3d_vertex
    int count;
    const unsigned char *light; // for each vertex, or 0
    float dx, dy, dz;
    float cos_yaw, sin_yaw;
    int rotate;
    int double_sided;
    float scale;
    color_t tint;
    int reflection;
} draw_call;

// a triangle on the screen, ready to be painted
typedef struct {
    screen_vertex v[3];
    const surface *look;
    int flat;
    int shadows; // looks them up for its pixels
} screen_triangle;

/*
 * Between r3d_share_start() and r3d_share_end() the work is shared by several threads: what is to be
 * drawn is put down first. When there is enough of it, the threads turn pieces of it into triangles
 * on the screen, and then each paint a strip of the picture, going through the triangles in the order
 * they were drawn in: the picture is the same as when one thread does everything.
 */
#define PIECE_VERTICES 768
#define MOST_PIECES 4096
#define MOST_WAITING 600000     // vertices
#define COPIES_SIZE (8 << 20)
#define LEAST_STRIP_ROWS 12

typedef struct {
    screen_triangle *triangles;
    int count;
    int capacity;
} triangle_list;

typedef struct {
    int call;
    int from, to;
    // where its triangles are, and the rows they are on
    int thread, first, count;
    int top, bottom;
    int submitted;
} call_piece;

static struct {
    int on;
    draw_call calls[MOST_PIECES];
    int num_calls;
    call_piece pieces[MOST_PIECES];
    int num_pieces;
    int waiting;           // vertices
    unsigned char *copies; // of vertices that do not stay where they are
    size_t copied;
    int strips;
    triangle_list lists[SYSTEM_MAX_THREADS];
} shared;

static struct {
    const float *map;
    const float *tile_max;
    int width;
    int height;
    int tiles_x;
    int tiles_z;
    float cells_per_unit;
    int use;
} shadow;

// shadow edges are this soft (world units), and shadows a little bluer than they are dark
#define SHADOW_SOFTNESS 0.05f
#define SHADOW_BIAS 0.02f
#define AO_STRENGTH 1.6f
#define AO_MAX 0.42f
#define AO_THRESHOLD 0.015f

void r3d_set_shadow_map(const float *map, int width, int height, float cells_per_unit, const float *tile_max)
{
    r3d_share_flush();
    shadow.map = map;
    shadow.tile_max = tile_max;
    shadow.width = width;
    shadow.height = height;
    shadow.cells_per_unit = cells_per_unit;
    shadow.tiles_x = cells_per_unit > 0 ? (int) (width / cells_per_unit) : 0;
    shadow.tiles_z = cells_per_unit > 0 ? (int) (height / cells_per_unit) : 0;
}

/** Whether points from (x0, z0) to (x1, z1), all at least `y` high, are surely in full light */
static inline int surely_lit(float x0, float z0, float x1, float z1, float y)
{
    int ix0 = (int) (x0 < x1 ? x0 : x1), ix1 = (int) (x0 < x1 ? x1 : x0);
    int iz0 = (int) (z0 < z1 ? z0 : z1), iz1 = (int) (z0 < z1 ? z1 : z0);
    if (ix1 - ix0 > 1 || iz1 - iz0 > 1 || ix0 < 0 || iz0 < 0 || ix1 >= shadow.tiles_x || iz1 >= shadow.tiles_z) {
        return 0;
    }
    for (int iz = iz0; iz <= iz1; iz++) {
        for (int ix = ix0; ix <= ix1; ix++) {
            const float *t = &shadow.tile_max[(iz * shadow.tiles_x + ix) * 2];
            if (y < t[0] + SHADOW_SOFTNESS * 0.5f - SHADOW_BIAS || y < t[1] - AO_THRESHOLD) {
                return 0;
            }
        }
    }
    return 1;
}

static const unsigned char *detail_map;

void r3d_set_detail_map(const unsigned char *map)
{
    r3d_share_flush();
    detail_map = map;
}

static void make_sharpen(void);

void r3d_use_shadows(int use)
{
    shadow.use = use;
}

static const unsigned char *vertex_light;

void r3d_set_vertex_light(const unsigned char *light)
{
    vertex_light = light;
}

/** Light factor (256 = fully lit) for a point at world (x, y, z) with `direct` share of sunlight */
static inline int shadow_factor(float x, float y, float z, float direct)
{
    float fx = x * shadow.cells_per_unit - 0.5f;
    float fz = z * shadow.cells_per_unit - 0.5f;
    float max_x = (float) (shadow.width - 1), max_z = (float) (shadow.height - 1);
    fx = fx < 0 ? 0 : (fx > max_x - 0.001f ? max_x - 0.001f : fx);
    fz = fz < 0 ? 0 : (fz > max_z - 0.001f ? max_z - 0.001f : fz);
    int ix = (int) fx, iz = (int) fz;
    float tx = fx - ix, tz = fz - iz;
    const float *c0 = &shadow.map[(iz * shadow.width + ix) * 2];
    const float *c1 = c0 + shadow.width * 2;
    float s0 = c0[0] + (c0[2] - c0[0]) * tx;
    float s1 = c1[0] + (c1[2] - c1[0]) * tx;
    float a0 = c0[1] + (c0[3] - c0[1]) * tx;
    float a1 = c1[1] + (c1[3] - c1[1]) * tx;
    float sun_height = s0 + (s1 - s0) * tz;
    float around = a0 + (a1 - a0) * tz;
    float lit = (y - sun_height + SHADOW_BIAS) * (1.0f / SHADOW_SOFTNESS) + 0.5f;
    lit = lit < 0 ? 0 : (lit > 1 ? 1 : lit);
    float occlusion = (around - y - AO_THRESHOLD) * AO_STRENGTH;
    occlusion = occlusion < 0 ? 0 : (occlusion > AO_MAX ? AO_MAX : occlusion);
    float f = (1 - direct) * (1 - occlusion) + direct * lit;
    return (int) (f * 256.0f);
}

#define SHADE_OFFSET (0.11f / 127.0f)

float r3d_shadow_at(float x, float y, float z, unsigned int shade)
{
    if (!shadow.map || !shade) {
        return 1;
    }
    return shadow_factor(x + (float) (signed char) (shade >> 8) * SHADE_OFFSET,
        y + (float) (signed char) (shade >> 16) * SHADE_OFFSET,
        z + (float) (signed char) (shade >> 24) * SHADE_OFFSET, (float) (shade & 0xff) * (1.0f / 255.0f)) *
        (1.0f / 256.0f);
}

void r3d_begin(color_t *pixels, int stride, int x, int y, int width, int height)
{
    r3d_share_end();
    make_sharpen();
    r3d.pixels = pixels;
    r3d.stride = stride;
    r3d.x = x;
    r3d.y = y;
    r3d.width = width > 0 ? width : 0;
    r3d.height = height > 0 ? height : 0;
    size_t needed = (size_t) r3d.width * r3d.height;
    if (needed > r3d.depth_size) {
        float *depth = realloc(r3d.depth, needed * sizeof(float));
        if (!depth) {
            r3d.width = r3d.height = 0;
            return;
        }
        r3d.depth = depth;
        r3d.depth_size = needed;
    }
    if (needed) {
        memset(r3d.depth, 0, needed * sizeof(float));
    }
    r3d.stats.triangles_submitted = 0;
    r3d.stats.triangles_drawn = 0;
}

void r3d_free(void)
{
    r3d_share_end();
    free(r3d.depth);
    r3d.depth = 0;
    r3d.depth_size = 0;
    free(shared.copies);
    shared.copies = 0;
    for (int i = 0; i < SYSTEM_MAX_THREADS; i++) {
        free(shared.lists[i].triangles);
        shared.lists[i].triangles = 0;
        shared.lists[i].capacity = 0;
    }
}

void r3d_set_camera(const mat4 *view, const mat4 *projection, vec3 eye)
{
    r3d_share_flush();
    r3d.view_projection = m4_mul(projection, view);
    r3d.eye = eye;
}

void r3d_set_emissive(int kind)
{
    current.alpha = kind <= 0 ? ALPHA_OPAQUE : (kind == 1 ? R3D_ALPHA_WINDOW : R3D_ALPHA_FLAME);
}

const float *r3d_depth_buffer(void)
{
    r3d_share_flush();
    return r3d.depth;
}

float r3d_depth_at(float u, float v)
{
    r3d_share_flush();
    if (!r3d.depth || r3d.width <= 0 || r3d.height <= 0 || u < 0 || v < 0 || u >= 1 || v >= 1) {
        return 0;
    }
    int px = (int) (u * r3d.width);
    int py = (int) (v * r3d.height);
    return r3d.depth[py * r3d.width + px];
}

void r3d_set_fog(color_t fog_color, float start, float end)
{
    r3d_share_flush();
    r3d.fog.r = (float) ((fog_color >> 16) & 0xff);
    r3d.fog.g = (float) ((fog_color >> 8) & 0xff);
    r3d.fog.b = (float) (fog_color & 0xff);
    r3d.fog.start = start;
    r3d.fog.end = end;
    r3d.fog.enabled = end > start;
}

const r3d_stats *r3d_get_stats(void)
{
    return &r3d.stats;
}

static inline void transform(const mat4 *m, float x, float y, float z, clip_vertex *out)
{
    out->x = m->m[0] * x + m->m[4] * y + m->m[8] * z + m->m[12];
    out->y = m->m[1] * x + m->m[5] * y + m->m[9] * z + m->m[13];
    out->z = m->m[2] * x + m->m[6] * y + m->m[10] * z + m->m[14];
    out->w = m->m[3] * x + m->m[7] * y + m->m[11] * z + m->m[15];
}

static inline void to_screen(const clip_vertex *c, screen_vertex *s)
{
    float iw = 1.0f / c->w;
    s->x = r3d.x + (c->x * iw * 0.5f + 0.5f) * r3d.width;
    s->y = r3d.y + (0.5f - c->y * iw * 0.5f) * r3d.height;
    s->iw = iw;
    s->r = c->r;
    s->g = c->g;
    s->b = c->b;
    s->uw = c->u * iw;
    s->vw = c->v * iw;
    s->l = c->l;
    s->f = c->f;
    s->sxw = c->sx * iw;
    s->syw = c->sy * iw;
    s->szw = c->sz * iw;
    s->d = c->d;
}

static inline int clamp_color(int value)
{
    return value < 0 ? 0 : (value > 255 ? 255 : value);
}

/** Paints the rows of a triangle from y_min up to y_max */
static void raster_triangle(const surface *look, const screen_vertex *v0, const screen_vertex *v1, const screen_vertex *v2,
    int flat, int y_min, int y_max)
{
    if (look->glass) {
        flat = 1; // see-through triangles take the colour of their first corner
    }
    // sort by y
    const screen_vertex *a = v0, *b = v1, *c = v2, *t;
    if (b->y < a->y) {
        t = a; a = b; b = t;
    }
    if (c->y < a->y) {
        t = a; a = c; c = t;
    }
    if (c->y < b->y) {
        t = b; b = c; c = t;
    }
    float total_height = c->y - a->y;
    if (total_height < 1e-6f) {
        return;
    }
    float denom = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
    if (denom > -1e-6f && denom < 1e-6f) {
        return;
    }
    float inv_denom = 1.0f / denom;
    float e1y = b->y - a->y, e2y = c->y - a->y;
    float e1x = b->x - a->x, e2x = c->x - a->x;
#define GRAD_X(fa, fb, fc) ((((fb) - (fa)) * e2y - ((fc) - (fa)) * e1y) * inv_denom)
#define GRAD_Y(fa, fb, fc) ((((fc) - (fa)) * e1x - ((fb) - (fa)) * e2x) * inv_denom)
    float dzdx = GRAD_X(a->iw, b->iw, c->iw);
    float dzdy = GRAD_Y(a->iw, b->iw, c->iw);
    float drdx = 0, drdy = 0, dgdx = 0, dgdy = 0, dbdx = 0, dbdy = 0;
    color_t flat_color = 0;
    if (flat) {
        flat_color = look->alpha | ((color_t) clamp_color((int) (a->r + 0.5f)) << 16) |
            ((color_t) clamp_color((int) (a->g + 0.5f)) << 8) | (color_t) clamp_color((int) (a->b + 0.5f));
    } else {
        drdx = GRAD_X(a->r, b->r, c->r);
        drdy = GRAD_Y(a->r, b->r, c->r);
        dgdx = GRAD_X(a->g, b->g, c->g);
        dgdy = GRAD_Y(a->g, b->g, c->g);
        dbdx = GRAD_X(a->b, b->b, c->b);
        dbdy = GRAD_Y(a->b, b->b, c->b);
    }
#undef GRAD_X
#undef GRAD_Y

    int x_min = r3d.x;
    int x_max = r3d.x + r3d.width;

    int y_start = (int) ceilf(a->y - 0.5f);
    int y_end = (int) ceilf(c->y - 0.5f);
    if (y_start < y_min) {
        y_start = y_min;
    }
    if (y_end > y_max) {
        y_end = y_max;
    }
    float inv_total = 1.0f / total_height;
    float upper_height = b->y - a->y;
    float lower_height = c->y - b->y;
    float inv_upper = upper_height > 1e-6f ? 1.0f / upper_height : 0;
    float inv_lower = lower_height > 1e-6f ? 1.0f / lower_height : 0;

    for (int y = y_start; y < y_end; y++) {
        float py = y + 0.5f;
        float x_long = a->x + (c->x - a->x) * (py - a->y) * inv_total;
        float x_short;
        if (py < b->y) {
            x_short = a->x + (b->x - a->x) * (py - a->y) * inv_upper;
        } else {
            x_short = b->x + (c->x - b->x) * (py - b->y) * inv_lower;
        }
        float xl = x_long < x_short ? x_long : x_short;
        float xr = x_long < x_short ? x_short : x_long;
        int xs = (int) ceilf(xl - 0.5f);
        int xe = (int) ceilf(xr - 0.5f);
        if (xs < x_min) {
            xs = x_min;
        }
        if (xe > x_max) {
            xe = x_max;
        }
        if (xs >= xe) {
            continue;
        }
        float fx = xs + 0.5f - a->x;
        float fy = py - a->y;
        float z = a->iw + dzdx * fx + dzdy * fy;
        float *depth = &r3d.depth[(y - r3d.y) * r3d.width + (xs - r3d.x)];
        color_t *pixel = &r3d.pixels[y * r3d.stride + xs];
        int count = xe - xs;
        if (flat && look->glass) {
            unsigned int w = look->glass;
            for (int i = 0; i < count; i++) {
                if (z > depth[i]) {
                    color_t p = pixel[i];
                    unsigned int rr = (((p >> 16) & 0xff) * (256 - w) + ((flat_color >> 16) & 0xff) * w) >> 8;
                    unsigned int gg = (((p >> 8) & 0xff) * (256 - w) + ((flat_color >> 8) & 0xff) * w) >> 8;
                    unsigned int bb = ((p & 0xff) * (256 - w) + (flat_color & 0xff) * w) >> 8;
                    pixel[i] = ALPHA_OPAQUE | (rr << 16) | (gg << 8) | bb;
                }
                z += dzdx;
            }
        } else if (flat) {
            for (int i = 0; i < count; i++) {
                if (z > depth[i]) {
                    depth[i] = z;
                    pixel[i] = flat_color;
                }
                z += dzdx;
            }
        } else {
            int r = (int) ((a->r + drdx * fx + drdy * fy) * 65536.0f);
            int g = (int) ((a->g + dgdx * fx + dgdy * fy) * 65536.0f);
            int bl = (int) ((a->b + dbdx * fx + dbdy * fy) * 65536.0f);
            int dr = (int) (drdx * 65536.0f);
            int dg = (int) (dgdx * 65536.0f);
            int db = (int) (dbdx * 65536.0f);
            for (int i = 0; i < count; i++) {
                if (z > depth[i]) {
                    depth[i] = z;
                    pixel[i] = look->alpha |
                        ((color_t) clamp_color(r >> 16) << 16) |
                        ((color_t) clamp_color(g >> 16) << 8) |
                        (color_t) clamp_color(bl >> 16);
                }
                z += dzdx;
                r += dr;
                g += dg;
                bl += db;
            }
        }
    }
}


#define SPAN 16

static inline color_t blend_rgb(color_t a, color_t b, unsigned int w)
{
    unsigned int iw = 256 - w;
    unsigned int rb = (((a & 0xff00ffu) * iw + (b & 0xff00ffu) * w) >> 8) & 0xff00ffu;
    unsigned int g = (((a & 0x00ff00u) * iw + (b & 0x00ff00u) * w) >> 8) & 0x00ff00u;
    return rb | g;
}

/**
 * Bilinear lookup at 16.16 texel coordinates. Patterns (wrap) only keep a brightness in the
 * lowest byte; pictures blend their colours where all four texels are opaque, and take the
 * nearest texel at their see-through edges.
 */
static unsigned char sharpen[256];

static void make_sharpen(void)
{
    if (sharpen[255]) {
        return;
    }
    for (int i = 0; i < 256; i++) {
        float t = (i - 128) * 2.2f / 256 + 0.5f;
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        t = t * t * (3 - 2 * t);
        int k = (int) (t * 255 + 0.5f);
        sharpen[i] = (unsigned char) (k > 255 ? 255 : k);
    }
}

static inline color_t bilinear_texel(const color_t *texels, int tw, int th, int umask, int vmask, int wrap,
    int crisp, int u, int v)
{
    int su = u - 0x8000, sv = v - 0x8000;
    int u0 = su >> 16, v0 = sv >> 16;
    unsigned int fu = (unsigned int) (su >> 8) & 0xff, fv = (unsigned int) (sv >> 8) & 0xff;
    int u1 = u0 + 1, v1 = v0 + 1;
    if (wrap) {
        u0 &= umask;
        u1 &= umask;
        v0 &= vmask;
        v1 &= vmask;
    } else {
        u0 = u0 < 0 ? 0 : (u0 >= tw ? tw - 1 : u0);
        u1 = u1 < 0 ? 0 : (u1 >= tw ? tw - 1 : u1);
        v0 = v0 < 0 ? 0 : (v0 >= th ? th - 1 : v0);
        v1 = v1 < 0 ? 0 : (v1 >= th ? th - 1 : v1);
    }
    if (crisp) {
        // pictures: keep each texel flat in its middle and blend only near its edges, so a
        // magnified picture looks like crisp tiles rather than a blur
        fu = sharpen[fu];
        fv = sharpen[fv];
    }
    color_t t00 = texels[v0 * tw + u0], t10 = texels[v0 * tw + u1];
    color_t t01 = texels[v1 * tw + u0], t11 = texels[v1 * tw + u1];
    if (wrap == 2) {
        return blend_rgb(blend_rgb(t00, t10, fu), blend_rgb(t01, t11, fu), fv);
    }
    if (wrap) {
        unsigned int top = (t00 & 0xff) * (256 - fu) + (t10 & 0xff) * fu;
        unsigned int bottom = (t01 & 0xff) * (256 - fu) + (t11 & 0xff) * fu;
        return ((top * (256 - fv) + bottom * fv) >> 16) & 0xff;
    }
    if (!((t00 >> 24) && (t10 >> 24) && (t01 >> 24) && (t11 >> 24))) {
        int nu = fu < 128 ? u0 : u1, nv = fv < 128 ? v0 : v1;
        return texels[nv * tw + nu];
    }
    return 0xff000000u | blend_rgb(blend_rgb(t00, t10, fu), blend_rgb(t01, t11, fu), fv);
}

/** Whether a pattern with gaps has one at 16.16 texel coordinates */
static inline int in_gap(const color_t *texels, int tw, int umask, int vmask, int smooth, int u, int v)
{
    if (!smooth) {
        return !(texels[((v >> 16) & vmask) * tw + ((u >> 16) & umask)] >> 31);
    }
    int su = u - 0x8000, sv = v - 0x8000;
    int u0 = (su >> 16) & umask, v0 = (sv >> 16) & vmask, u1 = (u0 + 1) & umask, v1 = (v0 + 1) & vmask;
    unsigned int fu = (unsigned int) (su >> 8) & 0xff, fv = (unsigned int) (sv >> 8) & 0xff;
    unsigned int top = (texels[v0 * tw + u0] >> 24) * (256 - fu) + (texels[v0 * tw + u1] >> 24) * fu;
    unsigned int bottom = (texels[v1 * tw + u0] >> 24) * (256 - fu) + (texels[v1 * tw + u1] >> 24) * fu;
    return top * (256 - fv) + bottom * fv < (128u << 16);
}

/** How far to go to the smaller versions of a pattern for steps of `along` and `down` pixels (squared): 16 to a version */
static inline int smaller_level(float along, float down)
{
    union {
        float f;
        int i;
    } bits;
    // between the short and the long side of a pixel's place on the ground: neither blurred nor full of noise
    bits.f = (along > down ? along * along * down : down * down * along) + 1e-20f;
    return (int) ((float) (bits.i - 0x3f800000) * (16.0f / 6 / (1 << 23)));
}

static void raster_triangle_textured(const surface *look, const screen_vertex *v0, const screen_vertex *v1,
    const screen_vertex *v2, int shadows, int y_min, int y_max)
{
    const r3d_texture *tex = look->texture;
    const screen_vertex *a = v0, *b = v1, *c = v2, *t;
    if (b->y < a->y) {
        t = a; a = b; b = t;
    }
    if (c->y < a->y) {
        t = a; a = c; c = t;
    }
    if (c->y < b->y) {
        t = b; b = c; c = t;
    }
    float total_height = c->y - a->y;
    if (total_height < 1e-6f) {
        return;
    }
    float denom = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
    if (denom > -1e-6f && denom < 1e-6f) {
        return;
    }
    float inv_denom = 1.0f / denom;
    float e1y = b->y - a->y, e2y = c->y - a->y;
    float e1x = b->x - a->x, e2x = c->x - a->x;
#define GRAD_X(f) ((((b->f) - (a->f)) * e2y - ((c->f) - (a->f)) * e1y) * inv_denom)
#define GRAD_Y(f) ((((c->f) - (a->f)) * e1x - ((b->f) - (a->f)) * e2x) * inv_denom)
    float dzdx = GRAD_X(iw), dzdy = GRAD_Y(iw);
    float dudx = GRAD_X(uw), dudy = GRAD_Y(uw);
    float dvdx = GRAD_X(vw), dvdy = GRAD_Y(vw);
    float drdx = GRAD_X(r), drdy = GRAD_Y(r);
    float dgdx = GRAD_X(g), dgdy = GRAD_Y(g);
    float dbdx = GRAD_X(b), dbdy = GRAD_Y(b);
    float dldx = GRAD_X(l), dldy = GRAD_Y(l);
    float dfdx = GRAD_X(f), dfdy = GRAD_Y(f);
    float dsxdx = 0, dsxdy = 0, dsydx = 0, dsydy = 0, dszdx = 0, dszdy = 0, dddx = 0, dddy = 0;
    if (shadows) {
        dsxdx = GRAD_X(sxw);
        dsxdy = GRAD_Y(sxw);
        dsydx = GRAD_X(syw);
        dsydy = GRAD_Y(syw);
        dszdx = GRAD_X(szw);
        dszdy = GRAD_Y(szw);
        dddx = GRAD_X(d);
        dddy = GRAD_Y(d);
    }
#undef GRAD_X
#undef GRAD_Y

    int x_min = r3d.x, x_max = r3d.x + r3d.width;
    int y_start = (int) ceilf(a->y - 0.5f);
    int y_end = (int) ceilf(c->y - 0.5f);
    if (y_start < y_min) {
        y_start = y_min;
    }
    if (y_end > y_max) {
        y_end = y_max;
    }
    float inv_total = 1.0f / total_height;
    float upper_height = b->y - a->y;
    float lower_height = c->y - b->y;
    float inv_upper = upper_height > 1e-6f ? 1.0f / upper_height : 0;
    float inv_lower = lower_height > 1e-6f ? 1.0f / lower_height : 0;

    const color_t *texels = tex->pixels;
    int tw = tex->width, th = tex->height;
    int wrap = tex->tint;
    int gaps = tex->gaps;
    int umask = tw - 1, vmask = th - 1;
    int fog_r = (int) r3d.fog.r, fog_g = (int) r3d.fog.g, fog_b = (int) r3d.fog.b;
    int alpha_test = look->alpha_test;
    const unsigned char *detail = wrap ? 0 : detail_map;
    const r3d_texture *cover = tex->cover;
    // smaller versions of a pattern: from one to the next by scattered pixels, so that no line shows between them
    static const unsigned char SCATTER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    enum { MOST_SMALLER = 12 };
    const int smaller = tex->smaller < MOST_SMALLER ? tex->smaller : MOST_SMALLER - 1;
    const int most_fine = tex->ripples ? 400 : 192;
    const color_t *versions[MOST_SMALLER];
    if (smaller) {
        const color_t *version = texels;
        for (int k = 0; k <= smaller; k++) {
            versions[k] = version;
            version += (tw >> k) * (th >> k);
        }
    }

    for (int y = y_start; y < y_end; y++) {
        float py = y + 0.5f;
        float x_long = a->x + (c->x - a->x) * (py - a->y) * inv_total;
        float x_short = py < b->y ?
            a->x + (b->x - a->x) * (py - a->y) * inv_upper :
            b->x + (c->x - b->x) * (py - b->y) * inv_lower;
        float xl = x_long < x_short ? x_long : x_short;
        float xr = x_long < x_short ? x_short : x_long;
        int xs = (int) ceilf(xl - 0.5f);
        int xe = (int) ceilf(xr - 0.5f);
        if (xs < x_min) {
            xs = x_min;
        }
        if (xe > x_max) {
            xe = x_max;
        }
        if (xs >= xe) {
            continue;
        }
        float fx = xs + 0.5f - a->x;
        float fy = py - a->y;
        float z = a->iw + dzdx * fx + dzdy * fy;
        float uw = a->uw + dudx * fx + dudy * fy;
        float vw = a->vw + dvdx * fx + dvdy * fy;
        int r = (int) ((a->r + drdx * fx + drdy * fy) * 256.0f);
        int g = (int) ((a->g + dgdx * fx + dgdy * fy) * 256.0f);
        int bl = (int) ((a->b + dbdx * fx + dbdy * fy) * 256.0f);
        int l = (int) ((a->l + dldx * fx + dldy * fy) * 65536.0f);
        int f = (int) ((a->f + dfdx * fx + dfdy * fy) * 65536.0f);
        int dr = (int) (drdx * 256.0f), dg = (int) (dgdx * 256.0f), db = (int) (dbdx * 256.0f);
        int dl = (int) (dldx * 65536.0f), df = (int) (dfdx * 65536.0f);
        float *depth = &r3d.depth[(y - r3d.y) * r3d.width + (xs - r3d.x)];
        color_t *pixel = &r3d.pixels[y * r3d.stride + xs];
        int count = xe - xs;
        float iw0 = z;
        float u0 = uw / iw0, v0 = vw / iw0;
        float sxw = 0, syw = 0, szw = 0, sd = 0, sx0 = 0, sy0 = 0, sz0 = 0;
        if (shadows) {
            sxw = a->sxw + dsxdx * fx + dsxdy * fy;
            syw = a->syw + dsydx * fx + dsydy * fy;
            szw = a->szw + dszdx * fx + dszdy * fy;
            sd = a->d + dddx * fx + dddy * fy;
            sx0 = sxw / iw0;
            sy0 = syw / iw0;
            sz0 = szw / iw0;
        }
        int have_shade = 0, last_shade = 256;
        for (int i = 0; i < count; ) {
            int n = count - i < SPAN ? count - i : SPAN;
            float iw1 = iw0 + dzdx * n;
            float uw1 = uw + dudx * n, vw1 = vw + dvdx * n;
            float u1 = uw1 / iw1, v1 = vw1 / iw1;
            int far_level = 0, fine = 0;
            float back_u = 0, back_v = 0;
            const unsigned char *scatter = 0;
            if (smaller) {
                float w = 1.0f / iw0, per_pixel = 1.0f / n;
                float ax = (u1 - u0) * per_pixel, ay = (v1 - v0) * per_pixel;
                float bx = (dudy - u0 * dzdy) * w, by = (dvdy - v0 * dzdy) * w;
                far_level = smaller_level(ax * ax + ay * ay, bx * bx + by * by);
                if (far_level > 0) {
                    scatter = SCATTER[y & 3];
                }
                // it repeats: near 0 the coordinates fit
                back_u = floorf(u0 / tw) * tw;
                back_v = floorf(v0 / th) * th;
                // seen from very near it shows itself once more, four times as fine
                fine = far_level < -6 ? (-6 - far_level) * 10 : 0;
                fine = fine > most_fine ? most_fine : fine;
            }
            int u = (int) ((u0 - back_u) * 65536.0f), v = (int) ((v0 - back_v) * 65536.0f);
            int du = (int) ((u1 - u0) * 65536.0f) / n;
            int dv = (int) ((v1 - v0) * 65536.0f) / n;
            // magnified textures (less than a texel a pixel): blend the four nearest texels
            int smooth = du < 0xc000 && du > -0xc000 && dv < 0xc000 && dv > -0xc000;
            // pictures seen from very near get fine grain, 8 grains a texel, faded in as they grow
            int grain = 0;
            if (detail && smooth) {
                int mag = (du < 0 ? -du : du) > (dv < 0 ? -dv : dv) ? (du < 0 ? -du : du) : (dv < 0 ? -dv : dv);
                grain = mag <= 0x1000 ? 256 : (mag < 0x2000 ? (0x2000 - mag) >> 4 : 0);
                if (cover) {
                    grain = mag <= 0x3000 ? 256 : (mag < 0x7000 ? (0x7000 - mag) >> 6 : 0);
                }
            }
            float sx1 = 0, sy1 = 0, sz1 = 0;
            if (shadows) {
                sxw += dsxdx * n;
                syw += dsydx * n;
                szw += dszdx * n;
                sx1 = sxw / iw1;
                sy1 = syw / iw1;
                sz1 = szw / iw1;
            }
            // shadows are looked up at both ends of the span and blended into the colours
            int rr = r, gg = g, bb = bl, ll = l, drr = dr, dgg = dg, dbb = db, dll = dl;
            if (shadows) {
                int s0 = 256, s1 = 256;
                if (surely_lit(sx0, sz0, sx1, sz1, sy0 < sy1 ? sy0 : sy1)) {
                    have_shade = 0;
                } else {
                    s0 = have_shade ? last_shade : shadow_factor(sx0, sy0, sz0, sd);
                    s1 = shadow_factor(sx1, sy1, sz1, sd + dddx * n);
                    last_shade = s1;
                    have_shade = 1;
                }
                if (s0 < 256 || s1 < 256) {
                    // shadows are lit by the blue sky: they keep a little more blue
                    int b0 = s0 + ((256 - s0) >> 3), b1 = s1 + ((256 - s1) >> 3);
                    rr = (r * s0) >> 8;
                    gg = (g * s0) >> 8;
                    bb = (bl * b0) >> 8;
                    ll = (int) (((long long) l * s0) >> 8);
                    drr = (((r + dr * n) * s1 >> 8) - rr) / n;
                    dgg = (((g + dg * n) * s1 >> 8) - gg) / n;
                    dbb = (((bl + db * n) * b1 >> 8) - bb) / n;
                    dll = (int) ((((long long) (l + dl * n) * s1 >> 8) - ll) / n);
                }
            }
            // pictures seen from near use their HD versions, the bigger one from nearer
            const color_t *hd = 0;
            int hw = 0, hh = 0, hs = 1;
            if (smooth && !wrap) {
                int mag = (du < 0 ? -du : du) > (dv < 0 ? -dv : dv) ? (du < 0 ? -du : du) : (dv < 0 ? -dv : dv);
                if (mag * 2 <= 0x18000) {
                    if (!tex->hd_wanted) {
                        ((r3d_texture *) tex)->hd_wanted = 1; // several threads may: all the same
                    }
                    if (tex->hd && mag * tex->hd_scale <= 0x18000) {
                        hd = tex->hd;
                        hs = tex->hd_scale;
                    } else if (tex->hd_half) {
                        hd = tex->hd_half;
                        hs = 2;
                    }
                    hw = tw * hs;
                    hh = th * hs;
                }
            }
            for (int k = 0; k < n; k++, i++) {
                if (z > depth[i]) {
                    color_t texel;
                    if (gaps && in_gap(texels, tw, umask, vmask, smooth, u, v)) {
                        goto next;
                    }
                    if (scatter) {
                        int k = (far_level + scatter[(xs + i) & 3]) >> 4;
                        k = k > smaller ? smaller : k;
                        texel = versions[k][(((v >> 16) & vmask) >> k) * (tw >> k) + (((u >> 16) & umask) >> k)];
                    } else if (hd) {
                        texel = bilinear_texel(hd, hw, hh, 0, 0, 0, 0, u * hs, v * hs);
                    } else if (smooth) {
                        texel = bilinear_texel(texels, tw, th, umask, vmask, wrap, !wrap, u, v);
                        if (fine) {
                            // turned a quarter, so that the two do not line up
                            unsigned int fu = (unsigned int) v * 4u + 0x350000u, fv = 0u - (unsigned int) u * 4u;
                            color_t t = bilinear_texel(texels, tw, th, umask, vmask, 2, 0, (int) fu, (int) fv);
                            int tr = (int) ((texel >> 16) & 0xff), tg = (int) ((texel >> 8) & 0xff), tb = (int) (texel & 0xff);
                            if (tex->ripples) {
                                const int calm = fine < 192 ? fine : 192;
                                // small waves on the back of the large ones, which grow calmer
                                tr += (((int) ((t >> 16) & 0xff) - 128) * fine - (tr - 128) * calm) >> 8;
                                tg += (((int) ((t >> 8) & 0xff) - 128) * fine - (tg - 128) * calm) >> 8;
                                tb += (((int) (t & 0xff) - 128) * fine - (tb - 128) * calm) >> 8;
                            } else {
                                int by = (int) ((t >> 8) & 0xff) - 128, k = 256 + ((by > 56 ? 56 : by) * fine >> 7);
                                tr = tr * k >> 8;
                                tg = tg * k >> 8;
                                tb = tb * k >> 8;
                            }
                            texel = ((color_t) clamp_color(tr) << 16) | ((color_t) clamp_color(tg) << 8) | (color_t) clamp_color(tb);
                        }
                    } else {
                        int tu = u >> 16, tv = v >> 16;
                        if (wrap) {
                            tu &= umask;
                            tv &= vmask;
                        } else {
                            tu = tu < 0 ? 0 : (tu >= tw ? tw - 1 : tu);
                            tv = tv < 0 ? 0 : (tv >= th ? th - 1 : tv);
                        }
                        texel = texels[tv * tw + tu];
                    }
                    int cr, cg, cb;
                    if (wrap == 2) {
                        cr = ((rr >> 8) * (int) ((texel >> 16) & 0xff)) >> 7;
                        cg = ((gg >> 8) * (int) ((texel >> 8) & 0xff)) >> 7;
                        cb = ((bb >> 8) * (int) (texel & 0xff)) >> 7;
                    } else if (wrap) {
                        int k2 = (int) (texel & 0xff); // brightness, 128 = unchanged
                        cr = ((rr >> 8) * k2) >> 7;
                        cg = ((gg >> 8) * k2) >> 7;
                        cb = ((bb >> 8) * k2) >> 7;
                    } else if (texel & 0xff000000) {
                        int lk = ll >> 8; // 256 = unchanged
                        if (grain && cover) {
                            // blades of grass, that the small picture does not have: it is half as high as wide
                            color_t t = bilinear_texel(cover->pixels, cover->width, cover->height, cover->width - 1, cover->height - 1, 2, 0, u * 4, v * 8);
                            lk += (lk * (((int) ((t >> 8) & 0xff) - 128) * grain >> 8)) >> 7;
                        } else if (grain) {
                            int dk = detail[((v >> 6) & 0x3f80) | ((u >> 13) & 0x7f)] - 128;
                            lk += (lk * ((dk * grain) >> 8)) >> 7;
                        }
                        cr = (int) (((texel >> 16) & 0xff) * lk) >> 8;
                        cg = (int) (((texel >> 8) & 0xff) * lk) >> 8;
                        cb = (int) ((texel & 0xff) * lk) >> 8;
                    } else if (alpha_test) {
                        goto next;
                    } else {
                        cr = rr >> 8;
                        cg = gg >> 8;
                        cb = bb >> 8;
                    }
                    if (f > 0) {
                        int fk = f >> 8; // 0..256
                        cr += ((fog_r - cr) * fk) >> 8;
                        cg += ((fog_g - cg) * fk) >> 8;
                        cb += ((fog_b - cb) * fk) >> 8;
                    }
                    depth[i] = z;
                    pixel[i] = look->alpha | ((color_t) clamp_color(cr) << 16) |
                        ((color_t) clamp_color(cg) << 8) | (color_t) clamp_color(cb);
                }
next:
                z += dzdx;
                u += du;
                v += dv;
                rr += drr;
                gg += dgg;
                bb += dbb;
                ll += dll;
                f += df;
            }
            r += dr * n;
            g += dg * n;
            bl += db * n;
            l += dl * n;
            sd += dddx * n;
            iw0 = iw1;
            uw = uw1;
            vw = vw1;
            u0 = u1;
            v0 = v1;
            sx0 = sx1;
            sy0 = sy1;
            sz0 = sz1;
        }
    }
}

static inline void lerp_clip(const clip_vertex *a, const clip_vertex *b, float t, clip_vertex *out)
{
    out->x = a->x + (b->x - a->x) * t;
    out->y = a->y + (b->y - a->y) * t;
    out->z = a->z + (b->z - a->z) * t;
    out->w = a->w + (b->w - a->w) * t;
    out->r = a->r + (b->r - a->r) * t;
    out->g = a->g + (b->g - a->g) * t;
    out->b = a->b + (b->b - a->b) * t;
    out->u = a->u + (b->u - a->u) * t;
    out->v = a->v + (b->v - a->v) * t;
    out->l = a->l + (b->l - a->l) * t;
    out->f = a->f + (b->f - a->f) * t;
    out->sx = a->sx + (b->sx - a->sx) * t;
    out->sy = a->sy + (b->sy - a->sy) * t;
    out->sz = a->sz + (b->sz - a->sz) * t;
    out->d = a->d + (b->d - a->d) * t;
}

#define NEAR_W 0.001f

/** Which side of the near plane a corner is on: one plane only, or cuts through long edges end up in the wrong place */
static inline float near_distance(const clip_vertex *v)
{
    // the plane lies before the eye, so every point beyond it has w above zero
    return v->z + v->w;
}

/**
 * Cheap test on the corners alone, before their colours and texture are worked out:
 * leaves out triangles that are off the screen or face away
 */
static inline int early_reject(const clip_vertex *tri, int double_sided)
{
    if ((tri[0].x > tri[0].w && tri[1].x > tri[1].w && tri[2].x > tri[2].w) ||
        (tri[0].x < -tri[0].w && tri[1].x < -tri[1].w && tri[2].x < -tri[2].w) ||
        (tri[0].y > tri[0].w && tri[1].y > tri[1].w && tri[2].y > tri[2].w) ||
        (tri[0].y < -tri[0].w && tri[1].y < -tri[1].w && tri[2].y < -tri[2].w)) {
        return 1;
    }
    if (double_sided || tri[0].w <= NEAR_W || tri[1].w <= NEAR_W || tri[2].w <= NEAR_W) {
        return 0;
    }
    // with every w above zero, this has the sign of the area on the screen (y points up here)
    float det = tri[0].x * (tri[1].y * tri[2].w - tri[2].y * tri[1].w) -
        tri[1].x * (tri[0].y * tri[2].w - tri[2].y * tri[0].w) +
        tri[2].x * (tri[0].y * tri[1].w - tri[1].y * tri[0].w);
    return det <= 0;
}

static inline float least(float a, float b, float c)
{
    float m = a < b ? a : b;
    return m < c ? m : c;
}

static inline float most(float a, float b, float c)
{
    float m = a > b ? a : b;
    return m > c ? m : c;
}

/** Paints a triangle now, or adds it to the list */
static void put_triangle(const surface *look, const screen_vertex *a, const screen_vertex *b, const screen_vertex *c,
    int flat, triangle_list *list, r3d_stats *stats)
{
    const float top = least(a->y, b->y, c->y), bottom = most(a->y, b->y, c->y);
    const float left = least(a->x, b->x, c->x), right = most(a->x, b->x, c->x);
    // most triangles far away lie between the middles of the pixels
    if (ceilf(top - 0.5f) >= ceilf(bottom - 0.5f) || ceilf(left - 0.5f) >= ceilf(right - 0.5f) ||
        bottom <= r3d.y || top >= r3d.y + r3d.height || right <= r3d.x || left >= r3d.x + r3d.width) {
        return;
    }
    stats->triangles_drawn++;
    screen_triangle here, *t = &here;
    if (list) {
        if (list->count >= list->capacity) {
            int capacity = list->capacity ? list->capacity * 2 : 4096;
            screen_triangle *more = realloc(list->triangles, (size_t) capacity * sizeof(screen_triangle));
            if (!more) {
                return;
            }
            list->triangles = more;
            list->capacity = capacity;
        }
        t = &list->triangles[list->count++];
    }
    t->v[0] = *a;
    t->v[1] = *b;
    t->v[2] = *c;
    t->look = look;
    t->flat = flat;
    t->shadows = look->shadows && (a->d > 0 || b->d > 0 || c->d > 0);
    if (t->shadows && bottom - top < 12 && right - left < 24) {
        // small: shadows at the corners are enough
        for (int k = 0; k < 3; k++) {
            screen_vertex *v = &t->v[k];
            float w = 1.0f / v->iw;
            int sf = shadow_factor(v->sxw * w, v->syw * w, v->szw * w, v->d);
            float lit = sf * (1.0f / 256.0f);
            v->r *= lit;
            v->g *= lit;
            v->b *= (sf + ((256 - sf) >> 3)) * (1.0f / 256.0f);
            v->l *= lit;
        }
        t->shadows = 0;
    }
    if (list) {
        return;
    }
    if (look->texture) {
        raster_triangle_textured(look, &t->v[0], &t->v[1], &t->v[2], t->shadows, r3d.y, r3d.y + r3d.height);
    } else {
        raster_triangle(look, &t->v[0], &t->v[1], &t->v[2], flat, r3d.y, r3d.y + r3d.height);
    }
}

static void draw_clip_triangle(const surface *look, clip_vertex *tri, int double_sided, triangle_list *list, r3d_stats *stats)
{
    // trivial reject against the side planes
    if ((tri[0].x > tri[0].w && tri[1].x > tri[1].w && tri[2].x > tri[2].w) ||
        (tri[0].x < -tri[0].w && tri[1].x < -tri[1].w && tri[2].x < -tri[2].w) ||
        (tri[0].y > tri[0].w && tri[1].y > tri[1].w && tri[2].y > tri[2].w) ||
        (tri[0].y < -tri[0].w && tri[1].y < -tri[1].w && tri[2].y < -tri[2].w)) {
        return;
    }
    float d[3] = { near_distance(&tri[0]), near_distance(&tri[1]), near_distance(&tri[2]) };
    clip_vertex poly[4];
    int count = 0;
    if (d[0] >= 0 && d[1] >= 0 && d[2] >= 0) {
        poly[0] = tri[0];
        poly[1] = tri[1];
        poly[2] = tri[2];
        count = 3;
    } else if (d[0] < 0 && d[1] < 0 && d[2] < 0) {
        return;
    } else {
        for (int i = 0; i < 3; i++) {
            int j = (i + 1) % 3;
            if (d[i] >= 0) {
                poly[count++] = tri[i];
            }
            if ((d[i] >= 0) != (d[j] >= 0)) {
                float t = d[i] / (d[i] - d[j]);
                lerp_clip(&tri[i], &tri[j], t, &poly[count++]);
            }
        }
    }
    if (count < 3) {
        return;
    }
    screen_vertex s[4];
    for (int i = 0; i < count; i++) {
        to_screen(&poly[i], &s[i]);
    }
    // back-face culling on the (possibly clipped) polygon
    float area = (s[1].x - s[0].x) * (s[2].y - s[0].y) - (s[2].x - s[0].x) * (s[1].y - s[0].y);
    if (count == 4 && area > -1e-6f && area < 1e-6f) {
        area = (s[2].x - s[0].x) * (s[3].y - s[0].y) - (s[3].x - s[0].x) * (s[2].y - s[0].y);
    }
    if (area >= 0 && !double_sided) {
        return;
    }
    int flat = tri[0].r == tri[1].r && tri[0].g == tri[1].g && tri[0].b == tri[1].b &&
        tri[0].r == tri[2].r && tri[0].g == tri[2].g && tri[0].b == tri[2].b;
    put_triangle(look, &s[0], &s[1], &s[2], flat, list, stats);
    if (count == 4) {
        put_triangle(look, &s[0], &s[2], &s[3], flat, list, stats);
    }
}

static inline float fog_amount(const clip_vertex *v)
{
    if (!r3d.fog.enabled) {
        return 0;
    }
    float f = (v->w - r3d.fog.start) / (r3d.fog.end - r3d.fog.start);
    return f <= 0 ? 0 : (f > 1 ? 1 : f);
}

static inline void apply_fog(clip_vertex *v)
{
    if (!r3d.fog.enabled) {
        return;
    }
    float f = (v->w - r3d.fog.start) / (r3d.fog.end - r3d.fog.start);
    if (f <= 0) {
        return;
    }
    if (f > 1) {
        f = 1;
    }
    v->r += (r3d.fog.r - v->r) * f;
    v->g += (r3d.fog.g - v->g) * f;
    v->b += (r3d.fog.b - v->b) * f;
}

static float model_scale = 1;

void r3d_set_scale(float scale)
{
    model_scale = scale;
}

/** Works out where the triangles of a call are on the screen: those of the vertices from `from` up to `to` */
static void draw_plain(const draw_call *c, int from, int to, triangle_list *list, r3d_stats *stats)
{
    const r3d_vertex *vertices = c->vertices;
    float tr = ((c->tint >> 16) & 0xff) / 255.0f;
    float tg = ((c->tint >> 8) & 0xff) / 255.0f;
    float tb = (c->tint & 0xff) / 255.0f;
    int tinted = (c->tint & 0xffffff) != 0xffffff;
    const mat4 *m = &r3d.view_projection;
    const float scale = c->scale;
    clip_vertex tri[3];
    for (int i = from; i + 2 < to; i += 3) {
        for (int k = 0; k < 3; k++) {
            const r3d_vertex *v = &vertices[i + k];
            float x = v->x * scale, z = v->z * scale;
            if (c->rotate) {
                float rx = x * c->cos_yaw + z * c->sin_yaw;
                float rz = -x * c->sin_yaw + z * c->cos_yaw;
                x = rx;
                z = rz;
            }
            transform(m, x + c->dx, v->y * scale + c->dy, z + c->dz, &tri[k]);
        }
        stats->triangles_submitted++;
        if (early_reject(tri, c->double_sided)) {
            continue;
        }
        for (int k = 0; k < 3; k++) {
            const r3d_vertex *v = &vertices[i + k];
            tri[k].r = (float) ((v->color >> 16) & 0xff);
            tri[k].g = (float) ((v->color >> 8) & 0xff);
            tri[k].b = (float) (v->color & 0xff);
            tri[k].u = tri[k].v = tri[k].l = tri[k].f = 0;
            tri[k].sx = tri[k].sy = tri[k].sz = tri[k].d = 0;
            if (tinted) {
                tri[k].r *= tr;
                tri[k].g *= tg;
                tri[k].b *= tb;
            }
            apply_fog(&tri[k]);
        }
        draw_clip_triangle(&c->look, tri, c->double_sided, list, stats);
    }
}

static int reflection;

void r3d_set_reflection(int on)
{
    reflection = on;
}

/** Share of the sky in the colour of water at a point */
static float sky_share(float x, float y, float z)
{
    float dx = x - r3d.eye.x, dy = r3d.eye.y - y, dz = z - r3d.eye.z;
    float down = dy > 0 ? dy / sqrtf(dx * dx + dy * dy + dz * dz + 0.0001f) : 0;
    float f = 1 - down;
    return f * f * f * f * 0.62f;
}

static void draw_painted(const draw_call *c, int from, int to, triangle_list *list, r3d_stats *stats)
{
    const r3d_tvertex *vertices = c->vertices;
    const r3d_texture *texture = c->look.texture;
    const mat4 *m = &r3d.view_projection;
    const float scale = c->scale, zoom = texture->zoom > 0 ? texture->zoom : 1;
    clip_vertex tri[3];
    for (int i = from; i + 2 < to; i += 3) {
        for (int k = 0; k < 3; k++) {
            const r3d_tvertex *v = &vertices[i + k];
            float x = v->x * scale, z = v->z * scale;
            if (c->rotate) {
                float rx = x * c->cos_yaw + z * c->sin_yaw;
                float rz = -x * c->sin_yaw + z * c->cos_yaw;
                x = rx;
                z = rz;
            }
            transform(m, x + c->dx, v->y * scale + c->dy, z + c->dz, &tri[k]);
        }
        stats->triangles_submitted++;
        if (early_reject(tri, c->double_sided)) {
            continue;
        }
        for (int k = 0; k < 3; k++) {
            const r3d_tvertex *v = &vertices[i + k];
            tri[k].r = (float) ((v->color >> 16) & 0xff);
            tri[k].g = (float) ((v->color >> 8) & 0xff);
            tri[k].b = (float) (v->color & 0xff);
            tri[k].u = v->u * zoom;
            tri[k].v = v->v * zoom;
            tri[k].l = v->light;
            tri[k].f = fog_amount(&tri[k]);
            if (c->reflection) {
                float share = sky_share(v->x + c->dx, v->y + c->dy, v->z + c->dz);
                tri[k].r += (r3d.fog.r - tri[k].r) * share;
                tri[k].g += (r3d.fog.g - tri[k].g) * share;
                tri[k].b += (r3d.fog.b - tri[k].b) * share;
            }
            if (c->light) {
                float lit = c->light[i + k] * (1.0f / 255.0f);
                float lit_blue = lit + (1 - lit) * 0.125f;
                tri[k].r *= lit;
                tri[k].g *= lit;
                tri[k].b *= lit_blue;
                tri[k].l *= lit;
            }
            if (c->look.shadows && v->shade) {
                tri[k].d = (float) (v->shade & 0xff) * (1.0f / 255.0f);
                tri[k].sx = v->x + (float) (signed char) (v->shade >> 8) * SHADE_OFFSET;
                tri[k].sy = v->y + (float) (signed char) (v->shade >> 16) * SHADE_OFFSET;
                tri[k].sz = v->z + (float) (signed char) (v->shade >> 24) * SHADE_OFFSET;
            } else {
                tri[k].d = tri[k].sx = tri[k].sy = tri[k].sz = 0;
            }
        }
        draw_clip_triangle(&c->look, tri, c->double_sided, list, stats);
    }
}

/** Turns a piece of what waits into triangles on the screen */
static void place_piece(void *data, int index, int thread)
{
    (void) data;
    call_piece *p = &shared.pieces[index];
    const draw_call *c = &shared.calls[p->call];
    // counted in memory of its own: threads that write next to each other hold each other up
    triangle_list own = shared.lists[thread], *list = &own;
    r3d_stats stats = { 0, 0 };
    p->thread = thread;
    p->first = list->count;
    if (c->look.texture) {
        draw_painted(c, p->from, p->to, list, &stats);
    } else {
        draw_plain(c, p->from, p->to, list, &stats);
    }
    shared.lists[thread] = own;
    p->submitted = stats.triangles_submitted;
    p->count = list->count - p->first;
    float top = 1e9f, bottom = -1e9f;
    for (int i = p->first; i < list->count; i++) {
        const screen_vertex *v = list->triangles[i].v;
        float t = least(v[0].y, v[1].y, v[2].y), b = most(v[0].y, v[1].y, v[2].y);
        top = t < top ? t : top;
        bottom = b > bottom ? b : bottom;
    }
    // corners may be very far off the screen
    const float highest = (float) r3d.y - 1, lowest = (float) (r3d.y + r3d.height) + 1;
    p->top = (int) floorf(top < highest ? highest : (top > lowest ? lowest : top));
    p->bottom = (int) ceilf(bottom < highest ? highest : (bottom > lowest ? lowest : bottom));
}

/** Paints one strip of the picture */
static void paint_strip(void *data, int index, int thread)
{
    (void) data;
    (void) thread;
    const int y_min = r3d.y + (int) ((long long) r3d.height * index / shared.strips);
    const int y_max = r3d.y + (int) ((long long) r3d.height * (index + 1) / shared.strips);
    for (int i = 0; i < shared.num_pieces; i++) {
        const call_piece *p = &shared.pieces[i];
        if (p->bottom < y_min || p->top > y_max) {
            continue;
        }
        const screen_triangle *t = &shared.lists[p->thread].triangles[p->first];
        for (int k = 0; k < p->count; k++, t++) {
            if ((t->v[0].y < y_min && t->v[1].y < y_min && t->v[2].y < y_min) ||
                (t->v[0].y > y_max && t->v[1].y > y_max && t->v[2].y > y_max)) {
                continue;
            }
            if (t->look->texture) {
                raster_triangle_textured(t->look, &t->v[0], &t->v[1], &t->v[2], t->shadows, y_min, y_max);
            } else {
                raster_triangle(t->look, &t->v[0], &t->v[1], &t->v[2], t->flat, y_min, y_max);
            }
        }
    }
}

void r3d_share_flush(void)
{
    if (!shared.num_pieces) {
        return;
    }
    int threads = system_parallel_threads();
    system_parallel(shared.num_pieces, place_piece, 0);
    shared.strips = r3d.height / LEAST_STRIP_ROWS;
    if (shared.strips > threads * 4) {
        shared.strips = threads * 4;
    }
    if (shared.strips < 1) {
        shared.strips = 1;
    }
    system_parallel(shared.strips, paint_strip, 0);
    for (int i = 0; i < SYSTEM_MAX_THREADS; i++) {
        shared.lists[i].count = 0;
    }
    for (int i = 0; i < shared.num_pieces; i++) {
        r3d.stats.triangles_submitted += shared.pieces[i].submitted;
        r3d.stats.triangles_drawn += shared.pieces[i].count;
    }
    shared.num_pieces = 0;
    shared.num_calls = 0;
    shared.waiting = 0;
    shared.copied = 0;
}

void r3d_share_start(void)
{
    if (system_parallel_threads() < 2) {
        return;
    }
    if (!shared.copies) {
        shared.copies = malloc(COPIES_SIZE);
    }
    shared.on = shared.copies != 0;
}

void r3d_share_end(void)
{
    r3d_share_flush();
    shared.on = 0;
}

static int vertices_stay;

void r3d_vertices_stay(int stay)
{
    vertices_stay = stay;
}

static const void *copy_of(const void *what, size_t size)
{
    void *copy = shared.copies + shared.copied;
    memcpy(copy, what, size);
    shared.copied += (size + 15) & ~(size_t) 15;
    return copy;
}

/** Draws what a call asks for, now or together with other calls */
static void draw(draw_call *c)
{
    if (!r3d.width || !r3d.height || c->count < 3) {
        return;
    }
    const size_t vertices = (size_t) c->count * (c->look.texture ? sizeof(r3d_tvertex) : sizeof(r3d_vertex));
    const size_t light = c->light ? (size_t) c->count : 0;
    const size_t copied = vertices_stay ? 0 : vertices + light + 32;
    const int pieces = (c->count + PIECE_VERTICES - 1) / PIECE_VERTICES;
    if (!shared.on || copied > COPIES_SIZE || pieces > MOST_PIECES) {
        r3d_share_flush();
        if (c->look.texture) {
            draw_painted(c, 0, c->count, 0, &r3d.stats);
        } else {
            draw_plain(c, 0, c->count, 0, &r3d.stats);
        }
        return;
    }
    if (shared.copied + copied > COPIES_SIZE || shared.num_pieces + pieces > MOST_PIECES || shared.waiting > MOST_WAITING) {
        r3d_share_flush();
    }
    if (copied) {
        c->vertices = copy_of(c->vertices, vertices);
        if (light) {
            c->light = copy_of(c->light, light);
        }
    }
    const int number = shared.num_calls++;
    shared.calls[number] = *c;
    for (int from = 0; from < c->count; from += PIECE_VERTICES) {
        call_piece *p = &shared.pieces[shared.num_pieces++];
        p->call = number;
        p->from = from;
        p->to = from + PIECE_VERTICES < c->count ? from + PIECE_VERTICES : c->count;
    }
    shared.waiting += c->count;
}

static draw_call make_call(const void *vertices, int count, float dx, float dy, float dz, float yaw, int double_sided)
{
    draw_call c;
    memset(&c, 0, sizeof(c));
    c.look = current;
    c.vertices = vertices;
    c.count = count;
    c.dx = dx;
    c.dy = dy;
    c.dz = dz;
    c.rotate = yaw != 0;
    c.cos_yaw = c.rotate ? cosf(yaw) : 1;
    c.sin_yaw = c.rotate ? sinf(yaw) : 0;
    c.double_sided = double_sided;
    c.scale = model_scale;
    c.tint = 0xffffff;
    return c;
}

void r3d_draw_tinted(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, float yaw,
    int double_sided, color_t tint)
{
    draw_call c = make_call(vertices, vertex_count, dx, dy, dz, yaw, double_sided);
    c.tint = tint;
    draw(&c);
}

void r3d_draw_textured(const r3d_tvertex *vertices, int vertex_count, const r3d_texture *texture,
    r3d_texture_mode mode, float dx, float dy, float dz, float yaw, int double_sided)
{
    if (!texture || !texture->pixels) {
        return;
    }
    draw_call c = make_call(vertices, vertex_count, dx, dy, dz, yaw, double_sided);
    c.look.texture = texture;
    c.look.alpha_test = mode == R3D_TEXTURE_ALPHA_TEST;
    c.look.shadows = shadow.use && shadow.map && !c.rotate && model_scale == 1 && dx == 0 && dy == 0 && dz == 0;
    c.light = vertex_light;
    c.reflection = reflection;
    draw(&c);
    vertex_light = 0;
}

void r3d_draw(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, float yaw,
    int double_sided)
{
    r3d_draw_tinted(vertices, vertex_count, dx, dy, dz, yaw, double_sided, 0xffffff);
}

void r3d_draw_glass(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, int double_sided,
    color_t tint, int opacity)
{
    current.glass = opacity < 1 ? 1 : (opacity > 255 ? 255 : (unsigned int) opacity);
    r3d_draw_tinted(vertices, vertex_count, dx, dy, dz, 0, double_sided, tint);
    current.glass = 0;
}

int r3d_project(vec3 p, float *screen_x, float *screen_y)
{
    clip_vertex c;
    transform(&r3d.view_projection, p.x, p.y, p.z, &c);
    if (c.w <= NEAR_W) {
        return 0;
    }
    screen_vertex s;
    c.r = c.g = c.b = c.u = c.v = c.l = c.f = 0;
    to_screen(&c, &s);
    *screen_x = s.x;
    *screen_y = s.y;
    return 1;
}

static void plot(int x, int y, color_t color)
{
    if (x >= r3d.x && x < r3d.x + r3d.width && y >= r3d.y && y < r3d.y + r3d.height) {
        r3d.pixels[y * r3d.stride + x] = ALPHA_OPAQUE | color;
    }
}

void r3d_draw_line(vec3 a, vec3 b, color_t color)
{
    r3d_share_flush();
    clip_vertex ca, cb;
    transform(&r3d.view_projection, a.x, a.y, a.z, &ca);
    transform(&r3d.view_projection, b.x, b.y, b.z, &cb);
    float da = near_distance(&ca);
    float db = near_distance(&cb);
    if (da < 0 && db < 0) {
        return;
    }
    if (da < 0) {
        lerp_clip(&ca, &cb, da / (da - db), &ca);
    } else if (db < 0) {
        lerp_clip(&cb, &ca, db / (db - da), &cb);
    }
    screen_vertex sa, sb;
    to_screen(&ca, &sa);
    to_screen(&cb, &sb);
    float dx = sb.x - sa.x;
    float dy = sb.y - sa.y;
    float steps = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy);
    if (steps > 4000) {
        steps = 4000;
    }
    if (steps < 1) {
        plot((int) sa.x, (int) sa.y, color);
        return;
    }
    for (int i = 0; i <= (int) steps; i++) {
        float t = i / steps;
        plot((int) (sa.x + dx * t), (int) (sa.y + dy * t), color);
    }
}

int r3d_box_visible(vec3 min, vec3 max)
{
    int out_left = 0, out_right = 0, out_bottom = 0, out_top = 0, out_near = 0;
    for (int i = 0; i < 8; i++) {
        clip_vertex c;
        transform(&r3d.view_projection,
            (i & 1) ? max.x : min.x, (i & 2) ? max.y : min.y, (i & 4) ? max.z : min.z, &c);
        out_left += c.x < -c.w;
        out_right += c.x > c.w;
        out_bottom += c.y < -c.w;
        out_top += c.y > c.w;
        out_near += c.z < -c.w;
    }
    return !(out_left == 8 || out_right == 8 || out_bottom == 8 || out_top == 8 || out_near == 8);
}
