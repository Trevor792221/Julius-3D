#include "raster.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    float x, y, z, w; // clip space
    float r, g, b;    // colour 0..255
    float u, v;       // texel coordinates
    float l, f;       // texel brightness, fog amount
} clip_vertex;

typedef struct {
    float x, y;   // screen position
    float iw;     // 1 / w, used as depth (larger = nearer)
    float r, g, b;
    float uw, vw; // u / w, v / w
    float l, f;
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

// texture of the triangles being drawn (none for plain coloured triangles)
static struct {
    const r3d_texture *texture;
    int alpha_test;
} current;

void r3d_begin(color_t *pixels, int stride, int x, int y, int width, int height)
{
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
    free(r3d.depth);
    r3d.depth = 0;
    r3d.depth_size = 0;
}

void r3d_set_camera(const mat4 *view, const mat4 *projection, vec3 eye)
{
    r3d.view_projection = m4_mul(projection, view);
    r3d.eye = eye;
}

float r3d_depth_at(float u, float v)
{
    if (!r3d.depth || r3d.width <= 0 || r3d.height <= 0 || u < 0 || v < 0 || u >= 1 || v >= 1) {
        return 0;
    }
    int px = (int) (u * r3d.width);
    int py = (int) (v * r3d.height);
    return r3d.depth[py * r3d.width + px];
}

void r3d_set_fog(color_t fog_color, float start, float end)
{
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
}

static inline int clamp_color(int value)
{
    return value < 0 ? 0 : (value > 255 ? 255 : value);
}

static void raster_triangle(const screen_vertex *v0, const screen_vertex *v1, const screen_vertex *v2, int flat)
{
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
        flat_color = ALPHA_OPAQUE | ((color_t) clamp_color((int) (a->r + 0.5f)) << 16) |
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

    int y_min = r3d.y;
    int y_max = r3d.y + r3d.height;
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

    int drawn = 0;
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
        drawn = 1;
        float fx = xs + 0.5f - a->x;
        float fy = py - a->y;
        float z = a->iw + dzdx * fx + dzdy * fy;
        float *depth = &r3d.depth[(y - r3d.y) * r3d.width + (xs - r3d.x)];
        color_t *pixel = &r3d.pixels[y * r3d.stride + xs];
        int count = xe - xs;
        if (flat) {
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
                    pixel[i] = ALPHA_OPAQUE |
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
    if (drawn) {
        r3d.stats.triangles_drawn++;
    }
}


#define SPAN 16

static void raster_triangle_textured(const screen_vertex *v0, const screen_vertex *v1, const screen_vertex *v2)
{
    const r3d_texture *tex = current.texture;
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
#undef GRAD_X
#undef GRAD_Y

    int y_min = r3d.y, y_max = r3d.y + r3d.height;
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
    int umask = tw - 1, vmask = th - 1;
    int fog_r = (int) r3d.fog.r, fog_g = (int) r3d.fog.g, fog_b = (int) r3d.fog.b;
    int alpha_test = current.alpha_test;
    int drawn = 0;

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
        drawn = 1;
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
        for (int i = 0; i < count; ) {
            int n = count - i < SPAN ? count - i : SPAN;
            float iw1 = iw0 + dzdx * n;
            float uw1 = uw + dudx * n, vw1 = vw + dvdx * n;
            float u1 = uw1 / iw1, v1 = vw1 / iw1;
            int u = (int) (u0 * 65536.0f), v = (int) (v0 * 65536.0f);
            int du = (int) ((u1 - u0) * 65536.0f) / n;
            int dv = (int) ((v1 - v0) * 65536.0f) / n;
            for (int k = 0; k < n; k++, i++) {
                if (z > depth[i]) {
                    int tu = u >> 16, tv = v >> 16;
                    if (wrap) {
                        tu &= umask;
                        tv &= vmask;
                    } else {
                        tu = tu < 0 ? 0 : (tu >= tw ? tw - 1 : tu);
                        tv = tv < 0 ? 0 : (tv >= th ? th - 1 : tv);
                    }
                    color_t texel = texels[tv * tw + tu];
                    int cr, cg, cb;
                    if (wrap) {
                        int k2 = (int) (texel & 0xff); // brightness, 128 = unchanged
                        cr = ((r >> 8) * k2) >> 7;
                        cg = ((g >> 8) * k2) >> 7;
                        cb = ((bl >> 8) * k2) >> 7;
                    } else if (texel & 0xff000000) {
                        int lk = l >> 8; // 256 = unchanged
                        cr = (int) (((texel >> 16) & 0xff) * lk) >> 8;
                        cg = (int) (((texel >> 8) & 0xff) * lk) >> 8;
                        cb = (int) ((texel & 0xff) * lk) >> 8;
                    } else if (alpha_test) {
                        goto next;
                    } else {
                        cr = r >> 8;
                        cg = g >> 8;
                        cb = bl >> 8;
                    }
                    if (f > 0) {
                        int fk = f >> 8; // 0..256
                        cr += ((fog_r - cr) * fk) >> 8;
                        cg += ((fog_g - cg) * fk) >> 8;
                        cb += ((fog_b - cb) * fk) >> 8;
                    }
                    depth[i] = z;
                    pixel[i] = ALPHA_OPAQUE | ((color_t) clamp_color(cr) << 16) |
                        ((color_t) clamp_color(cg) << 8) | (color_t) clamp_color(cb);
                }
next:
                z += dzdx;
                u += du;
                v += dv;
                r += dr;
                g += dg;
                bl += db;
                l += dl;
                f += df;
            }
            iw0 = iw1;
            uw = uw1;
            vw = vw1;
            u0 = u1;
            v0 = v1;
        }
    }
    if (drawn) {
        r3d.stats.triangles_drawn++;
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
}

#define NEAR_W 0.001f

static inline float near_distance(const clip_vertex *v)
{
    // inside when z >= -w and w > NEAR_W
    float d1 = v->z + v->w;
    float d2 = v->w - NEAR_W;
    return d1 < d2 ? d1 : d2;
}

static void draw_clip_triangle(clip_vertex *tri, int double_sided)
{
    r3d.stats.triangles_submitted++;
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
    if (current.texture) {
        raster_triangle_textured(&s[0], &s[1], &s[2]);
        if (count == 4) {
            raster_triangle_textured(&s[0], &s[2], &s[3]);
        }
        return;
    }
    int flat = tri[0].r == tri[1].r && tri[0].g == tri[1].g && tri[0].b == tri[1].b &&
        tri[0].r == tri[2].r && tri[0].g == tri[2].g && tri[0].b == tri[2].b;
    raster_triangle(&s[0], &s[1], &s[2], flat);
    if (count == 4) {
        raster_triangle(&s[0], &s[2], &s[3], flat);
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

void r3d_draw_tinted(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, float yaw,
    int double_sided, color_t tint)
{
    if (!r3d.width || !r3d.height) {
        return;
    }
    float cos_yaw = 1, sin_yaw = 0;
    int rotate = yaw != 0;
    if (rotate) {
        cos_yaw = cosf(yaw);
        sin_yaw = sinf(yaw);
    }
    float tr = ((tint >> 16) & 0xff) / 255.0f;
    float tg = ((tint >> 8) & 0xff) / 255.0f;
    float tb = (tint & 0xff) / 255.0f;
    int tinted = (tint & 0xffffff) != 0xffffff;
    const mat4 *m = &r3d.view_projection;
    clip_vertex tri[3];
    for (int i = 0; i + 2 < vertex_count; i += 3) {
        for (int k = 0; k < 3; k++) {
            const r3d_vertex *v = &vertices[i + k];
            float x = v->x, z = v->z;
            if (rotate) {
                float rx = x * cos_yaw + z * sin_yaw;
                float rz = -x * sin_yaw + z * cos_yaw;
                x = rx;
                z = rz;
            }
            transform(m, x + dx, v->y + dy, z + dz, &tri[k]);
            tri[k].r = (float) ((v->color >> 16) & 0xff);
            tri[k].g = (float) ((v->color >> 8) & 0xff);
            tri[k].b = (float) (v->color & 0xff);
            tri[k].u = tri[k].v = tri[k].l = tri[k].f = 0;
            if (tinted) {
                tri[k].r *= tr;
                tri[k].g *= tg;
                tri[k].b *= tb;
            }
            apply_fog(&tri[k]);
        }
        draw_clip_triangle(tri, double_sided);
    }
}

void r3d_draw_textured(const r3d_tvertex *vertices, int vertex_count, const r3d_texture *texture,
    r3d_texture_mode mode, float dx, float dy, float dz, float yaw, int double_sided)
{
    if (!r3d.width || !r3d.height || !texture || !texture->pixels) {
        return;
    }
    float cos_yaw = 1, sin_yaw = 0;
    int rotate = yaw != 0;
    if (rotate) {
        cos_yaw = cosf(yaw);
        sin_yaw = sinf(yaw);
    }
    current.texture = texture;
    current.alpha_test = mode == R3D_TEXTURE_ALPHA_TEST;
    const mat4 *m = &r3d.view_projection;
    clip_vertex tri[3];
    for (int i = 0; i + 2 < vertex_count; i += 3) {
        for (int k = 0; k < 3; k++) {
            const r3d_tvertex *v = &vertices[i + k];
            float x = v->x, z = v->z;
            if (rotate) {
                float rx = x * cos_yaw + z * sin_yaw;
                float rz = -x * sin_yaw + z * cos_yaw;
                x = rx;
                z = rz;
            }
            transform(m, x + dx, v->y + dy, z + dz, &tri[k]);
            tri[k].r = (float) ((v->color >> 16) & 0xff);
            tri[k].g = (float) ((v->color >> 8) & 0xff);
            tri[k].b = (float) (v->color & 0xff);
            tri[k].u = v->u;
            tri[k].v = v->v;
            tri[k].l = v->light;
            tri[k].f = fog_amount(&tri[k]);
        }
        draw_clip_triangle(tri, double_sided);
    }
    current.texture = 0;
}

void r3d_draw(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, float yaw,
    int double_sided)
{
    r3d_draw_tinted(vertices, vertex_count, dx, dy, dz, yaw, double_sided, 0xffffff);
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
