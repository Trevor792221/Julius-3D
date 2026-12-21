#include "mesh.h"

#include <stdlib.h>
#include <string.h>

#define AMBIENT 0.52f
#define DIFFUSE 0.58f

static vec3 sun_direction(void)
{
    static vec3 sun;
    static int initialized;
    if (!initialized) {
        sun = v3_normalize(v3(-0.45f, 0.85f, 0.30f));
        initialized = 1;
    }
    return sun;
}

void mesh_init(mesh *m)
{
    memset(m, 0, sizeof(mesh));
}

void mesh_clear(mesh *m)
{
    m->count = 0;
}

void mesh_free(mesh *m)
{
    free(m->v);
    free(m->normals);
    memset(m, 0, sizeof(mesh));
}

static int reserve(mesh *m, int extra_vertices)
{
    int needed = m->count + extra_vertices;
    if (needed <= m->capacity) {
        return 1;
    }
    int capacity = m->capacity ? m->capacity : 96;
    while (capacity < needed) {
        capacity *= 2;
    }
    r3d_vertex *v = realloc(m->v, capacity * sizeof(r3d_vertex));
    if (!v) {
        return 0;
    }
    m->v = v;
    vec3 *n = realloc(m->normals, (capacity / 3 + 1) * sizeof(vec3));
    if (!n) {
        return 0;
    }
    m->normals = n;
    m->capacity = capacity;
    return 1;
}

color_t color_mix(color_t a, color_t b, float t)
{
    if (t <= 0) {
        return a;
    }
    if (t >= 1) {
        return b;
    }
    int ar = (a >> 16) & 0xff, ag = (a >> 8) & 0xff, ab = a & 0xff;
    int br = (b >> 16) & 0xff, bg = (b >> 8) & 0xff, bb = b & 0xff;
    int r = (int) (ar + (br - ar) * t);
    int g = (int) (ag + (bg - ag) * t);
    int bl = (int) (ab + (bb - ab) * t);
    return ((color_t) r << 16) | ((color_t) g << 8) | (color_t) bl;
}

static int clamp255(float value)
{
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return (int) value;
}

color_t color_scale(color_t c, float f)
{
    return ((color_t) clamp255(((c >> 16) & 0xff) * f) << 16) |
        ((color_t) clamp255(((c >> 8) & 0xff) * f) << 8) |
        (color_t) clamp255((c & 0xff) * f);
}

static unsigned int hash(unsigned int x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

color_t color_vary(color_t c, unsigned int seed, float amount)
{
    unsigned int h = hash(seed);
    float f = 1.0f + amount * (((h & 0xff) / 255.0f) * 2.0f - 1.0f);
    float fr = f + amount * 0.3f * ((((h >> 8) & 0xff) / 255.0f) * 2.0f - 1.0f);
    float fg = f + amount * 0.3f * ((((h >> 16) & 0xff) / 255.0f) * 2.0f - 1.0f);
    return ((color_t) clamp255(((c >> 16) & 0xff) * fr) << 16) |
        ((color_t) clamp255(((c >> 8) & 0xff) * fg) << 8) |
        (color_t) clamp255((c & 0xff) * f);
}

float mesh_light_factor(vec3 normal)
{
    float d = v3_dot(normal, sun_direction());
    if (d < 0) {
        d = 0;
    }
    float f = AMBIENT + DIFFUSE * d;
    if (normal.y < 0) {
        f += normal.y * 0.15f; // faces pointing down are a bit darker
    }
    return f;
}

color_t mesh_light(color_t color, vec3 normal)
{
    return color_scale(color, mesh_light_factor(normal));
}

static void push(mesh *m, vec3 a, vec3 b, vec3 c, color_t ca, color_t cb, color_t cc, vec3 normal)
{
    if (!reserve(m, 3)) {
        return;
    }
    r3d_vertex *v = &m->v[m->count];
    v[0].x = a.x; v[0].y = a.y; v[0].z = a.z; v[0].color = ca;
    v[1].x = b.x; v[1].y = b.y; v[1].z = b.z; v[1].color = cb;
    v[2].x = c.x; v[2].y = c.y; v[2].z = c.z; v[2].color = cc;
    m->normals[m->count / 3] = normal;
    m->count += 3;
}

void mesh_tri3(mesh *m, vec3 a, vec3 b, vec3 c, color_t ca, color_t cb, color_t cc)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(n, n) < 1e-14f) {
        return;
    }
    push(m, a, b, c, ca, cb, cc, v3_normalize(n));
}

void mesh_tri(mesh *m, vec3 a, vec3 b, vec3 c, color_t color)
{
    mesh_tri3(m, a, b, c, color, color, color);
}

void mesh_quad(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, color_t color)
{
    mesh_tri(m, a, b, c, color);
    mesh_tri(m, a, c, d, color);
}

void mesh_quad_out(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, vec3 inside, color_t color)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(n, n) < 1e-14f) {
        n = v3_cross(v3_sub(c, a), v3_sub(d, a));
    }
    vec3 center = v3_scale(v3_add(v3_add(a, b), v3_add(c, d)), 0.25f);
    if (v3_dot(n, v3_sub(center, inside)) < 0) {
        mesh_quad(m, a, d, c, b, color);
    } else {
        mesh_quad(m, a, b, c, d, color);
    }
}

void mesh_tri_out(mesh *m, vec3 a, vec3 b, vec3 c, vec3 inside, color_t color)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    vec3 center = v3_scale(v3_add(v3_add(a, b), c), 1.0f / 3.0f);
    if (v3_dot(n, v3_sub(center, inside)) < 0) {
        mesh_tri(m, a, c, b, color);
    } else {
        mesh_tri(m, a, b, c, color);
    }
}

void mesh_flat(mesh *m, float x0, float z0, float x1, float z1, float y, color_t color)
{
    mesh_quad(m, v3(x0, y, z0), v3(x0, y, z1), v3(x1, y, z1), v3(x1, y, z0), color);
}

void mesh_box(mesh *m, float x0, float y0, float z0, float x1, float y1, float z1, color_t side, color_t top)
{
    vec3 inside = v3((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2);
    mesh_flat(m, x0, z0, x1, z1, y1, top);
    mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y1, z0), v3(x0, y1, z0), inside, side);
    mesh_quad_out(m, v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1), inside, side);
    mesh_quad_out(m, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), inside, side);
    mesh_quad_out(m, v3(x1, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x1, y1, z0), inside, side);
}

void mesh_box_c(mesh *m, float cx, float cz, float half_x, float half_z, float y0, float y1,
    color_t side, color_t top)
{
    mesh_box(m, cx - half_x, y0, cz - half_z, cx + half_x, y1, cz + half_z, side, top);
}

void mesh_gable_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float height, int axis,
    color_t roof, color_t gable)
{
    vec3 inside = v3((x0 + x1) / 2, y, (z0 + z1) / 2);
    float top = y + height;
    if (axis == 0) {
        float zm = (z0 + z1) / 2;
        mesh_quad_out(m, v3(x0, y, z0), v3(x1, y, z0), v3(x1, top, zm), v3(x0, top, zm), inside, roof);
        mesh_quad_out(m, v3(x0, y, z1), v3(x1, y, z1), v3(x1, top, zm), v3(x0, top, zm), inside, roof);
        mesh_tri_out(m, v3(x0, y, z0), v3(x0, y, z1), v3(x0, top, zm), inside, gable);
        mesh_tri_out(m, v3(x1, y, z0), v3(x1, y, z1), v3(x1, top, zm), inside, gable);
    } else {
        float xm = (x0 + x1) / 2;
        mesh_quad_out(m, v3(x0, y, z0), v3(x0, y, z1), v3(xm, top, z1), v3(xm, top, z0), inside, roof);
        mesh_quad_out(m, v3(x1, y, z0), v3(x1, y, z1), v3(xm, top, z1), v3(xm, top, z0), inside, roof);
        mesh_tri_out(m, v3(x0, y, z0), v3(x1, y, z0), v3(xm, top, z0), inside, gable);
        mesh_tri_out(m, v3(x0, y, z1), v3(x1, y, z1), v3(xm, top, z1), inside, gable);
    }
}

void mesh_pyramid(mesh *m, float x0, float z0, float x1, float z1, float y, float height, color_t color)
{
    vec3 inside = v3((x0 + x1) / 2, y, (z0 + z1) / 2);
    vec3 apex = v3((x0 + x1) / 2, y + height, (z0 + z1) / 2);
    vec3 p0 = v3(x0, y, z0), p1 = v3(x1, y, z0), p2 = v3(x1, y, z1), p3 = v3(x0, y, z1);
    mesh_tri_out(m, p0, p1, apex, inside, color);
    mesh_tri_out(m, p1, p2, apex, inside, color);
    mesh_tri_out(m, p2, p3, apex, inside, color);
    mesh_tri_out(m, p3, p0, apex, inside, color);
}

void mesh_cylinder(mesh *m, float cx, float cz, float radius, float y0, float y1, int segments,
    color_t side, color_t top)
{
    vec3 inside = v3(cx, (y0 + y1) / 2, cz);
    vec3 top_center = v3(cx, y1, cz);
    for (int i = 0; i < segments; i++) {
        float a0 = (float) (2 * M_PI * i / segments);
        float a1 = (float) (2 * M_PI * (i + 1) / segments);
        float x0 = cx + radius * cosf(a0), z0 = cz + radius * sinf(a0);
        float x1 = cx + radius * cosf(a1), z1 = cz + radius * sinf(a1);
        mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z0), inside, side);
        if (top) {
            mesh_tri_out(m, top_center, v3(x0, y1, z0), v3(x1, y1, z1), v3(cx, y1 - 1, cz), top);
        }
    }
}

void mesh_cone(mesh *m, float cx, float cz, float radius, float y0, float y1, int segments, color_t color)
{
    vec3 inside = v3(cx, y0, cz);
    vec3 apex = v3(cx, y1, cz);
    for (int i = 0; i < segments; i++) {
        float a0 = (float) (2 * M_PI * i / segments);
        float a1 = (float) (2 * M_PI * (i + 1) / segments);
        mesh_tri_out(m, v3(cx + radius * cosf(a0), y0, cz + radius * sinf(a0)),
            v3(cx + radius * cosf(a1), y0, cz + radius * sinf(a1)), apex, inside, color);
    }
}

void mesh_dome(mesh *m, float cx, float cz, float radius, float y, float height, int segments, color_t color)
{
    const int rings = 3;
    vec3 inside = v3(cx, y, cz);
    for (int r = 0; r < rings; r++) {
        float b0 = (float) (M_PI / 2 * r / rings);
        float b1 = (float) (M_PI / 2 * (r + 1) / rings);
        float r0 = radius * cosf(b0), r1 = radius * cosf(b1);
        float h0 = y + height * sinf(b0), h1 = y + height * sinf(b1);
        for (int i = 0; i < segments; i++) {
            float a0 = (float) (2 * M_PI * i / segments);
            float a1 = (float) (2 * M_PI * (i + 1) / segments);
            vec3 p0 = v3(cx + r0 * cosf(a0), h0, cz + r0 * sinf(a0));
            vec3 p1 = v3(cx + r0 * cosf(a1), h0, cz + r0 * sinf(a1));
            vec3 p2 = v3(cx + r1 * cosf(a1), h1, cz + r1 * sinf(a1));
            vec3 p3 = v3(cx + r1 * cosf(a0), h1, cz + r1 * sinf(a0));
            if (r == rings - 1) {
                mesh_tri_out(m, p0, p1, p2, inside, color);
            } else {
                mesh_quad_out(m, p0, p1, p2, p3, inside, color);
            }
        }
    }
}

void mesh_blob(mesh *m, float cx, float cy, float cz, float rx, float ry, float rz, color_t color)
{
    const int segments = 6;
    const int rings = 4;
    vec3 inside = v3(cx, cy, cz);
    for (int r = 0; r < rings; r++) {
        float b0 = (float) (-M_PI / 2 + M_PI * r / rings);
        float b1 = (float) (-M_PI / 2 + M_PI * (r + 1) / rings);
        for (int i = 0; i < segments; i++) {
            float a0 = (float) (2 * M_PI * (i + 0.5 * r) / segments);
            float a1 = (float) (2 * M_PI * (i + 1 + 0.5 * r) / segments);
            vec3 p0 = v3(cx + rx * cosf(b0) * cosf(a0), cy + ry * sinf(b0), cz + rz * cosf(b0) * sinf(a0));
            vec3 p1 = v3(cx + rx * cosf(b0) * cosf(a1), cy + ry * sinf(b0), cz + rz * cosf(b0) * sinf(a1));
            vec3 p2 = v3(cx + rx * cosf(b1) * cosf(a1), cy + ry * sinf(b1), cz + rz * cosf(b1) * sinf(a1));
            vec3 p3 = v3(cx + rx * cosf(b1) * cosf(a0), cy + ry * sinf(b1), cz + rz * cosf(b1) * sinf(a0));
            if (r == 0) {
                mesh_tri_out(m, p0, p2, p3, inside, color);
            } else if (r == rings - 1) {
                mesh_tri_out(m, p0, p1, p2, inside, color);
            } else {
                mesh_quad_out(m, p0, p1, p2, p3, inside, color);
            }
        }
    }
}

void mesh_columns(mesh *m, float x0, float z0, float x1, float z1, int count, float radius,
    float y0, float y1, color_t color)
{
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0.5f;
        float x = x0 + (x1 - x0) * t;
        float z = z0 + (z1 - z0) * t;
        mesh_box_c(m, x, z, radius, radius, y0, y1, color, color);
    }
}

void mesh_steps(mesh *m, float x0, float z0, float x1, float z1, float y, int steps, float step_height,
    float inset, color_t color)
{
    for (int i = 0; i < steps; i++) {
        float d = inset * i;
        mesh_box(m, x0 + d, y + step_height * i, z0 + d, x1 - d, y + step_height * (i + 1), z1 - d,
            color_scale(color, 0.92f), color);
    }
}

static void emit_transformed(mesh *dst, const mesh *src, float cos_a, float sin_a,
    float px, float pz, float dx, float dy, float dz)
{
    if (!src->count || !reserve(dst, src->count)) {
        return;
    }
    for (int t = 0; t < src->count / 3; t++) {
        vec3 n = src->normals[t];
        vec3 rn = v3(n.x * cos_a + n.z * sin_a, n.y, -n.x * sin_a + n.z * cos_a);
        for (int k = 0; k < 3; k++) {
            const r3d_vertex *s = &src->v[t * 3 + k];
            r3d_vertex *d = &dst->v[dst->count + t * 3 + k];
            float x = s->x - px;
            float z = s->z - pz;
            d->x = x * cos_a + z * sin_a + px + dx;
            d->y = s->y + dy;
            d->z = -x * sin_a + z * cos_a + pz + dz;
            d->color = mesh_light(s->color, rn);
        }
        dst->normals[dst->count / 3 + t] = rn;
    }
    dst->count += src->count;
}

void mesh_emit(mesh *dst, const mesh *src, float dx, float dy, float dz, int quarter_turns,
    float pivot_x, float pivot_z)
{
    static const float COS[4] = {1, 0, -1, 0};
    static const float SIN[4] = {0, 1, 0, -1};
    int q = ((quarter_turns % 4) + 4) % 4;
    emit_transformed(dst, src, COS[q], SIN[q], pivot_x, pivot_z, dx, dy, dz);
}

void mesh_emit_yaw(mesh *dst, const mesh *src, float dx, float dy, float dz, float yaw)
{
    emit_transformed(dst, src, cosf(yaw), sinf(yaw), 0, 0, dx, dy, dz);
}

void mesh_append(mesh *dst, const mesh *src, float dx, float dy, float dz)
{
    if (!src->count || !reserve(dst, src->count)) {
        return;
    }
    for (int i = 0; i < src->count; i++) {
        r3d_vertex v = src->v[i];
        v.x += dx;
        v.y += dy;
        v.z += dz;
        dst->v[dst->count + i] = v;
    }
    for (int t = 0; t < src->count / 3; t++) {
        dst->normals[dst->count / 3 + t] = src->normals[t];
    }
    dst->count += src->count;
}
