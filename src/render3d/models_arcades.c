// Walls with arches and bands of seats along a curve, for the theatres and the racing track

#include "models_arcades.h"

#define PI ((float) M_PI)
#define CURVE 10

vec3 arcade_oval_line(const void *oval, float s, float d)
{
    const arcade_oval *o = oval;
    return v3(o->cx + (o->rx + d) * cosf(s), 0, o->cz + (o->rz + d) * sinf(s));
}

vec3 arcade_straight_line(const void *straight, float s, float d)
{
    const arcade_straight *o = straight;
    const float dx = o->x1 - o->x0, dz = o->z1 - o->z0, len = sqrtf(dx * dx + dz * dz);
    return v3(o->x0 + (dx * s - dz * d) / len, 0, o->z0 + (dz * s + dx * d) / len);
}

float arcade_horseshoe_length(const arcade_horseshoe *shoe)
{
    return 2 * (shoe->cz - shoe->z0) + PI * shoe->r;
}

vec3 arcade_horseshoe_line(const void *shoe, float s, float d)
{
    const arcade_horseshoe *o = shoe;
    const float side = o->cz - o->z0, bend = PI * o->r;
    if (s <= side) {
        return v3(o->cx - o->r - d, 0, o->z0 + s);
    }
    if (s >= side + bend) {
        return v3(o->cx + o->r + d, 0, o->cz - (s - side - bend));
    }
    const float a = PI - (s - side) / o->r;
    return v3(o->cx + (o->r + d) * cosf(a), 0, o->cz + (o->r + d) * sinf(a));
}

static vec3 on_line(arcade_line at, const void *line, float s, float d, float y)
{
    vec3 p = at(line, s, d);
    p.y = y;
    return p;
}

void arcade_wall(mesh *m, arcade_line at, const void *line, float s0, float s1, float y0, float y1, float d, int n, color_t c)
{
    for (int i = 0; i < n; i++) {
        const float a = s0 + (s1 - s0) * i / n, b = s0 + (s1 - s0) * (i + 1) / n;
        mesh_quad_out(m, on_line(at, line, a, d, y0), on_line(at, line, b, d, y0), on_line(at, line, b, d, y1), on_line(at, line, a, d, y1),
            on_line(at, line, (a + b) / 2, d - 1, (y0 + y1) / 2), c);
    }
}

void arcade_bay(mesh *m, arcade_line at, const void *line, float s0, float s1, float y0, float y1, const arcade_arch *arch, int steps)
{
    const float mid = (s0 + s1) / 2, spring = arch->spring;
    // how much of s is one unit of length here (s may be an angle)
    const vec3 p = at(line, mid - 0.01f, 0), q = at(line, mid + 0.01f, 0);
    const float unit = 0.02f / sqrtf((p.x - q.x) * (p.x - q.x) + (p.z - q.z) * (p.z - q.z));
    const float half = arch->half * unit;
#define AT(s, d, y) on_line(at, line, s, d, y)
    const vec3 in = AT(mid, -1.5f, (y0 + y1) / 2);
    arcade_wall(m, at, line, s0, mid - half, y0, y1, 0, steps, arch->wall);
    arcade_wall(m, at, line, mid + half, s1, y0, y1, 0, steps, arch->wall);
    const color_t inside = color_scale(arch->wall, 0.72f);
    const vec3 middle = AT(mid, -arch->depth / 2, spring);
    for (int side = -1; side <= 1; side += 2) {
        // the jambs, seen from the opening
        const vec3 a = AT(mid + side * half, 0, y0), b = AT(mid + side * half, -arch->depth, y0);
        const vec3 away = v3(2 * a.x - middle.x, spring, 2 * a.z - middle.z);
        mesh_quad_out(m, a, b, v3(b.x, spring, b.z), v3(a.x, spring, a.z), away, inside);
    }
    for (int k = 0; k < CURVE; k++) {
        const float a = PI * k / CURVE, b = PI * (k + 1) / CURVE;
        const float sa = mid - half * cosf(a), sb = mid - half * cosf(b), ya = spring + arch->half * sinf(a), yb = spring + arch->half * sinf(b);
        mesh_quad_out(m, AT(sa, 0, ya), AT(sb, 0, yb), AT(sb, 0, y1), AT(sa, 0, y1), in, arch->wall);
        const vec3 above = AT((sa + sb) / 2, -arch->depth / 2, 5);
        mesh_quad_out(m, AT(sa, 0, ya), AT(sb, 0, yb), AT(sb, -arch->depth, yb), AT(sa, -arch->depth, ya), above, inside);
        if (arch->back) {
            mesh_quad_out(m, AT(sa, -arch->depth, y0), AT(sb, -arch->depth, y0), AT(sb, -arch->depth, yb), AT(sa, -arch->depth, ya), in, arch->back);
        }
    }
    if (arch->trim_width > 0) {
        // the stones round the arch stand out a little
        const float d = 0.012f, w = arch->trim_width;
        const int stones = 9, old = mesh_set_detail(m, 1);
        for (int k = 0; k < stones; k++) {
            const float a = PI * k / stones, b = PI * (k + 1) / stones;
            const float ia = mid - half * cosf(a), ib = mid - half * cosf(b), oa = mid - (half + w * unit) * cosf(a), ob = mid - (half + w * unit) * cosf(b);
            const float ya = spring + arch->half * sinf(a), yb = spring + arch->half * sinf(b), za = spring + (arch->half + w) * sinf(a), zb = spring + (arch->half + w) * sinf(b);
            const color_t c = k & 1 ? arch->trim : color_scale(arch->trim, k == stones / 2 ? 1.15f : 0.87f);
            mesh_quad_out(m, AT(ia, d, ya), AT(ib, d, yb), AT(ob, d, zb), AT(oa, d, za), in, c);
            mesh_quad_out(m, AT(oa, 0, za), AT(ob, 0, zb), AT(ob, d, zb), AT(oa, d, za), v3(middle.x, spring - 1, middle.z), color_scale(c, 1.05f));
            mesh_quad_out(m, AT(ia, 0, ya), AT(ib, 0, yb), AT(ib, d, yb), AT(ia, d, ya), v3(middle.x, 9, middle.z), color_scale(c, 0.7f));
        }
        for (int side = -1; side <= 1; side += 2) {
            const float a = mid + side * half, b = mid + side * (half + w * unit);
            for (int k = 0; k < 3; k++) {
                const float ya = y0 + (spring - y0) * k / 3, yb = y0 + (spring - y0) * (k + 1) / 3;
                const color_t c = k & 1 ? arch->trim : color_scale(arch->trim, 0.87f);
                mesh_quad_out(m, AT(a, d, ya), AT(b, d, ya), AT(b, d, yb), AT(a, d, yb), in, c);
                mesh_quad_out(m, AT(b, 0, ya), AT(b, d, ya), AT(b, d, yb), AT(b, 0, yb), v3(middle.x, ya, middle.z), color_scale(c, 0.8f));
            }
        }
        mesh_set_detail(m, old);
    }
#undef AT
}

void arcade_bar(mesh *m, arcade_line at, const void *line, float s0, float s1, float y0, float y1, float d0, float d1, int n, color_t side, color_t top, int caps)
{
    for (int i = 0; i < n; i++) {
        const float a = s0 + (s1 - s0) * i / n, b = s0 + (s1 - s0) * (i + 1) / n;
        const vec3 in = on_line(at, line, (a + b) / 2, (d0 + d1) / 2, (y0 + y1) / 2);
        const vec3 a0 = at(line, a, d0), a1 = at(line, a, d1), b0 = at(line, b, d0), b1 = at(line, b, d1);
#define UP(p, h) v3((p).x, h, (p).z)
        mesh_quad_out(m, UP(a1, y0), UP(b1, y0), UP(b1, y1), UP(a1, y1), in, side);
        mesh_quad_out(m, UP(a0, y0), UP(b0, y0), UP(b0, y1), UP(a0, y1), in, side);
        mesh_quad_out(m, UP(a0, y1), UP(b0, y1), UP(b1, y1), UP(a1, y1), in, top);
        if (y0 > 0.03f) {
            mesh_quad_out(m, UP(a0, y0), UP(b0, y0), UP(b1, y0), UP(a1, y0), in, color_scale(side, 0.7f));
        }
        if (caps && i == 0) mesh_quad_out(m, UP(a0, y0), UP(a1, y0), UP(a1, y1), UP(a0, y1), in, side);
        if (caps && i == n - 1) mesh_quad_out(m, UP(b0, y0), UP(b1, y0), UP(b1, y1), UP(b0, y1), in, side);
    }
}

void arcade_seats(mesh *m, arcade_line at, const void *line, float s0, float s1, float d0, float y0, float d1, float y1, int rows, int n, color_t riser, color_t tread, unsigned int seed)
{
    const float d = (d1 - d0) / rows, h = (y1 - y0) / rows, lip = d * 0.24f;
    for (int k = 0; k < rows; k++) {
        const float da = d0 + d * k, ya = y0 + h * k, yb = ya + h;
        for (int i = 0; i < n; i++) {
            const float a = s0 + (s1 - s0) * i / n, b = s0 + (s1 - s0) * (i + 1) / n;
            const color_t v = color_vary(tread, seed + (unsigned int) (k * 31 + i * 7), 0.05f);
            const vec3 far_out = on_line(at, line, (a + b) / 2, da + 2, ya), below = on_line(at, line, (a + b) / 2, da, -5);
            const vec3 p = at(line, a, da), q = at(line, b, da), r = at(line, b, da + d), t = at(line, a, da + d), e = at(line, b, da + lip), f = at(line, a, da + lip);
            mesh_quad_out(m, UP(p, ya), UP(q, ya), UP(q, yb), UP(p, yb), far_out, color_scale(riser, 0.94f + 0.1f * rnd(seed, k * 13 + i)));
            // a pale worn edge, the seat behind it a little darker
            mesh_quad_out(m, UP(p, yb), UP(q, yb), UP(e, yb), UP(f, yb), below, color_scale(v, 1.12f));
            mesh_quad_out(m, UP(f, yb), UP(e, yb), UP(r, yb), UP(t, yb), below, color_scale(v, 0.9f));
        }
        for (int end = 0; end < 2; end++) {
            const float s = end ? s1 : s0;
            const vec3 p = at(line, s, da), q = at(line, s, da + d), in = on_line(at, line, (s0 + s1) / 2, da, ya);
            mesh_quad_out(m, UP(p, 0), UP(q, 0), UP(q, yb), UP(p, yb), in, color_scale(riser, 0.85f));
        }
    }
}

void arcade_stairs(mesh *m, arcade_line at, const void *line, float s, float half, float d0, float y0, float d1, float y1, int count, color_t c)
{
    const vec3 p = at(line, s - 0.01f, d0), q = at(line, s + 0.01f, d0);
    const float unit = 0.02f / sqrtf((p.x - q.x) * (p.x - q.x) + (p.z - q.z) * (p.z - q.z));
    for (int k = 0; k < count; k++) {
        const float da = d0 + (d1 - d0) * k / count, db = d0 + (d1 - d0) * (k + 1) / count;
        const float yb = y0 + (y1 - y0) * (k + 1) / count;
        arcade_bar(m, at, line, s - half * unit, s + half * unit, fmaxf(0, yb - 2 * (y1 - y0) / count), yb + 0.004f, da, db, 1, color_scale(c, 0.72f), c, 1);
    }
}

void arcade_crowd(mesh *m, arcade_line at, const void *line, float s0, float s1, float unit, float d0, float y0, float d1, float y1, int rows, float gap,
    float h, float share, float t, unsigned int seed)
{
    static const color_t WORN[10] = { 0xe8dcc0, 0xb84a34, 0xd8b040, 0x5a7aa8, 0xf0ece0, 0x8a5a3a, 0xc89050, 0x7a9a5a, 0xf4f0e8, 0xd8cdb0 };
    int n = 0;
    for (int k = 0; k < rows; k++) {
        const float f = (k + 0.62f) / rows, d = d0 + (d1 - d0) * f, y = y0 + (y1 - y0) * (float) (k + 1) / rows;
        const vec3 a = at(line, (s0 + s1) / 2 - 0.01f, d), b = at(line, (s0 + s1) / 2 + 0.01f, d);
        const float scale = unit > 0 ? unit : sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)) / 0.02f;
        const int count = (int) ((s1 - s0) * scale / gap);
        for (int i = 0; i < count; i++, n++) {
            if (rnd(seed, n) > share) {
                continue;
            }
            const float s = s0 + (s1 - s0) * (i + 0.5f + 0.3f * (rnd(seed + 1, n) - 0.5f)) / count;
            const vec3 p = at(line, s, d), down = at(line, s, d - 0.1f);
            // some cheer, each in its own time
            const float cheer = rnd(seed + 2, n) > 0.6f ? models_swing(t * 2 + rnd(seed + 3, n)) : 0;
            person_spectator(m, p.x, y + 0.02f * cheer, p.z, h * (0.92f + 0.16f * rnd(seed + 4, n)), atan2f(down.x - p.x, down.z - p.z),
                WORN[(int) (rnd(seed + 5, n) * 9.99f)], cheer);
        }
    }
}
#undef UP
