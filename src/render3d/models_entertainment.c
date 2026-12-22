// Theaters, amphitheaters, colosseum, hippodrome and the schools of performers

#include "models_internal.h"
#include "models_person.h"

enum { COL_TUSCAN, COL_IONIC, COL_CORINTHIAN };

#define PI_F 3.14159265f
#define ARCH_DARK 0x2e261f
#define SEATS 0xcfc6b2
#define LION 0xc89a50
#define MANE 0x8a5a2a

static const float FACE_X[4] = { 0, 1, 0, -1 };
static const float FACE_Z[4] = { -1, 0, 1, 0 };

// ---------------------------------------------------------------------------------------------
// Small helpers

/** Square prism of half-width w from a to b, with or without end caps */
static void beam_caps(mesh *m, vec3 a, vec3 b, float w, color_t c, int caps)
{
    vec3 d = v3_sub(b, a);
    float len = v3_length(d);
    if (len < 1e-5f) {
        return;
    }
    d = v3_scale(d, 1.0f / len);
    vec3 up = fabsf(d.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0);
    vec3 u = v3_scale(v3_normalize(v3_cross(d, up)), w);
    vec3 v = v3_scale(v3_normalize(v3_cross(d, u)), w);
    vec3 mid = v3_scale(v3_add(a, b), 0.5f);
    vec3 pa[4], pb[4];
    for (int i = 0; i < 4; i++) {
        float su = (i == 0 || i == 3) ? 1.0f : -1.0f;
        float sv = i < 2 ? 1.0f : -1.0f;
        vec3 o = v3_add(v3_scale(u, su), v3_scale(v, sv));
        pa[i] = v3_add(a, o);
        pb[i] = v3_add(b, o);
    }
    for (int i = 0; i < 4; i++) {
        mesh_quad_out(m, pa[i], pa[(i + 1) & 3], pb[(i + 1) & 3], pb[i], mid, c);
    }
    if (caps) {
        mesh_quad_out(m, pa[0], pa[1], pa[2], pa[3], mid, c);
        mesh_quad_out(m, pb[0], pb[1], pb[2], pb[3], mid, c);
    }
}

static void beam(mesh *m, vec3 a, vec3 b, float w, color_t c)
{
    beam_caps(m, a, b, w, c, 1);
}

static vec3 wall_pt(float x, float z, int face, float s, float y, float d)
{
    float nx = FACE_X[face & 3], nz = FACE_Z[face & 3];
    return v3(x - nz * s + nx * d, y, z + nx * s + nz * d);
}

static void wall_box(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, float d0, float d1,
    color_t side, color_t top)
{
    vec3 a = wall_pt(x, z, face, s0, y0, d0);
    vec3 b = wall_pt(x, z, face, s1, y0, d1);
    mesh_box(m, fminf(a.x, b.x), y0, fminf(a.z, b.z), fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z), side, top);
}

static void wall_quad(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, float d, color_t c)
{
    vec3 inside = wall_pt(x, z, face, (s0 + s1) / 2, (y0 + y1) / 2, d - 1);
    mesh_quad_out(m, wall_pt(x, z, face, s0, y0, d), wall_pt(x, z, face, s1, y0, d),
        wall_pt(x, z, face, s1, y1, d), wall_pt(x, z, face, s0, y1, d), inside, c);
}

static void window(mesh *m, float x, float z, float y, float w, float h, int face, color_t frame)
{
    wall_quad(m, x, z, face, -w / 2, w / 2, y, y + h, 0.004f, WINDOW);
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(frame, 0.88f);
    wall_box(m, x, z, face, -w / 2 - 0.012f, w / 2 + 0.012f, y - 0.014f, y, 0, 0.018f, shade, frame);
    wall_box(m, x, z, face, -w / 2 - 0.01f, w / 2 + 0.01f, y + h, y + h + 0.014f, 0, 0.012f, shade, frame);
    mesh_set_detail(m, old);
}

static void box_windows(mesh *m, float x0, float z0, float x1, float z1, float y, float w, float h, float spacing,
    int faces, color_t frame)
{
    for (int face = 0; face < 4; face++) {
        if (!(faces & (1 << face))) {
            continue;
        }
        int along_x = face == FACE_NORTH || face == FACE_SOUTH;
        float len = along_x ? x1 - x0 : z1 - z0;
        int count = (int) (len / spacing);
        for (int i = 0; i < count; i++) {
            float t = (i + 0.5f) / count;
            float x = along_x ? x0 + len * t : (face == FACE_EAST ? x1 : x0);
            float z = along_x ? (face == FACE_SOUTH ? z1 : z0) : z0 + len * t;
            window(m, x, z, y, w, h, face, frame);
        }
    }
}

static void door(mesh *m, float x, float z, float y, float w, float h, int face, color_t frame, color_t leaf)
{
    wall_quad(m, x, z, face, -w / 2, w / 2, y, y + h, 0.004f, leaf);
    int old = mesh_set_detail(m, 1);
    color_t shade = color_scale(frame, 0.88f);
    wall_box(m, x, z, face, -w / 2 - 0.016f, -w / 2, y, y + h, 0, 0.014f, shade, frame);
    wall_box(m, x, z, face, w / 2, w / 2 + 0.016f, y, y + h, 0, 0.014f, shade, frame);
    wall_box(m, x, z, face, -w / 2 - 0.022f, w / 2 + 0.022f, y + h, y + h + 0.02f, 0, 0.018f, shade, frame);
    mesh_set_detail(m, old);
}

static void column(mesh *m, float x, float z, float y0, float y1, float r, int style, color_t c)
{
    float h = y1 - y0;
    int seg = r > 0.028f ? 8 : 6;
    color_t shade = color_scale(c, 0.9f);
    if (style == COL_TUSCAN) {
        float pr[] = { r * 1.22f, r, r * 0.86f, r * 1.12f };
        float ph[] = { 0, h * 0.05f, h * 0.88f, h * 0.93f };
        shape_lathe(m, x, y0, z, pr, ph, 4, seg, c, 0);
        mesh_box_c(m, x, z, r * 1.2f, r * 1.2f, y0 + h * 0.93f, y1, shade, c);
        return;
    }
    float b = h * 0.035f;
    mesh_box_c(m, x, z, r * 1.3f, r * 1.3f, y0, y0 + b, shade, c);
    if (style == COL_IONIC) {
        float pr[] = { r * 1.22f, r, r * 0.85f, r * 0.98f };
        float ph[] = { b, b + h * 0.04f, h * 0.87f, h * 0.9f };
        shape_lathe(m, x, y0, z, pr, ph, 4, seg, c, 0);
        mesh_box_c(m, x, z, r * 1.25f, r * 0.9f, y0 + h * 0.9f, y0 + h * 0.955f, shade, c);
        mesh_box_c(m, x, z, r * 1.16f, r * 1.16f, y0 + h * 0.955f, y1, shade, c);
        return;
    }
    float pr[] = { r * 1.22f, r, r * 0.85f, r * 0.95f, r * 1.3f };
    float ph[] = { b, b + h * 0.04f, h * 0.8f, h * 0.88f, h * 0.955f };
    shape_lathe(m, x, y0, z, pr, ph, 5, seg, c, 0);
    mesh_box_c(m, x, z, r * 1.34f, r * 1.34f, y0 + h * 0.955f, y1, shade, c);
    int old = mesh_set_detail(m, 1);
    float lr[] = { r * 0.9f, r * 1.14f, r * 1.02f };
    float lh[] = { h * 0.8f, h * 0.86f, h * 0.89f };
    shape_lathe(m, x, y0, z, lr, lh, 3, seg, shade, 0);
    mesh_set_detail(m, old);
}

static void colonnade(mesh *m, float x0, float z0, float x1, float z1, int count, float y0, float y1, float r,
    int style, color_t c)
{
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0.5f;
        column(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, y0, y1, r, style, c);
    }
}

/** Walls and a tiled roof with eaves, socle, cornice; returns the top */
// ---------------------------------------------------------------------------------------------
// Arena parts: arcaded bays, oval rings and tiers of seats

typedef struct {
    float cx, cz, rx, rz;
} oval;

static vec3 oval_pt(oval o, float a, float grow, float y)
{
    return v3(o.cx + (o.rx + grow) * cosf(a), y, o.cz + (o.rz + grow) * sinf(a));
}

/**
 * One bay of an arcade on the flat wall p0..p1 (outward normal n), from y0 up by h: piers, the
 * wall over the round arch and a dark recess behind the opening (reveals and soffit are detail).
 */
static void bay(mesh *m, vec3 p0, vec3 p1, vec3 n, float y0, float h, float open, float spring, color_t wall,
    color_t dark)
{
    vec3 d = v3_sub(p1, p0);
    float len = v3_length(d);
    vec3 t = v3_scale(d, 1.0f / len);
    float wo = len * open;
    float sa = (len - wo) / 2, sb = sa + wo, r = wo / 2;
    float ys = y0 + h * spring;
    float top = y0 + h;
    if (ys + r > top - h * 0.1f) {
        ys = top - h * 0.1f - r;
    }
    const float dr = 0.03f;
#define BP(s, y, dd) v3(p0.x + t.x * (s) + n.x * (dd), (y), p0.z + t.z * (s) + n.z * (dd))
    vec3 in = BP(len / 2, y0 + h / 2, -1);
    color_t inner = color_scale(wall, 0.78f);
    mesh_quad_out(m, BP(0, y0, 0), BP(sa, y0, 0), BP(sa, top, 0), BP(0, top, 0), in, wall);
    mesh_quad_out(m, BP(sb, y0, 0), BP(len, y0, 0), BP(len, top, 0), BP(sb, top, 0), in, wall);
    mesh_quad_out(m, BP(sa, y0, -dr), BP(sb, y0, -dr), BP(sb, ys, -dr), BP(sa, ys, -dr), in, dark);
    const int seg = 4;
    vec3 cb = BP(sa + r, ys, -dr);
    for (int i = 0; i < seg; i++) {
        float a0 = (float) (M_PI - M_PI * i / seg), a1 = (float) (M_PI - M_PI * (i + 1) / seg);
        float s0 = sa + r + r * cosf(a0), s1 = sa + r + r * cosf(a1);
        float h0 = ys + r * sinf(a0), h1 = ys + r * sinf(a1);
        mesh_quad_out(m, BP(s0, h0, 0), BP(s1, h1, 0), BP(s1, top, 0), BP(s0, top, 0), in, wall);
        mesh_tri_out(m, cb, BP(s0, h0, -dr), BP(s1, h1, -dr), in, dark);
    }
    int old = mesh_set_detail(m, 1);
    mesh_quad_out(m, BP(sa, y0, 0), BP(sa, y0, -dr), BP(sa, ys, -dr), BP(sa, ys, 0), BP(sa - 1, ys, -dr / 2), inner);
    mesh_quad_out(m, BP(sb, y0, 0), BP(sb, y0, -dr), BP(sb, ys, -dr), BP(sb, ys, 0), BP(sb + 1, ys, -dr / 2), inner);
    for (int i = 0; i < seg; i++) {
        float a0 = (float) (M_PI - M_PI * i / seg), a1 = (float) (M_PI - M_PI * (i + 1) / seg);
        float am = (a0 + a1) / 2;
        float s0 = sa + r + r * cosf(a0), s1 = sa + r + r * cosf(a1);
        float h0 = ys + r * sinf(a0), h1 = ys + r * sinf(a1);
        vec3 out = BP(sa + r + (r + 1) * cosf(am), ys + (r + 1) * sinf(am), -dr / 2);
        mesh_quad_out(m, BP(s0, h0, 0), BP(s1, h1, 0), BP(s1, h1, -dr), BP(s0, h0, -dr), out, inner);
    }
    mesh_set_detail(m, old);
#undef BP
}

/** Plain wall face with a small dark window in the middle (attic storeys) */
static void attic_bay(mesh *m, vec3 p0, vec3 p1, vec3 n, float y0, float h, int window_, color_t wall)
{
    vec3 mid = v3_scale(v3_add(p0, p1), 0.5f);
    vec3 in = v3(mid.x - n.x, y0 + h / 2, mid.z - n.z);
    mesh_quad_out(m, v3(p0.x, y0, p0.z), v3(p1.x, y0, p1.z), v3(p1.x, y0 + h, p1.z), v3(p0.x, y0 + h, p0.z), in, wall);
    if (window_) {
        vec3 t = v3_scale(v3_sub(p1, p0), 0.14f);
        vec3 c = v3(mid.x + n.x * 0.004f, y0 + h * 0.35f, mid.z + n.z * 0.004f);
        mesh_quad_out(m, v3_sub(c, t), v3_add(c, t), v3_add(v3_add(c, t), v3(0, h * 0.3f, 0)),
            v3_add(v3_sub(c, t), v3(0, h * 0.3f, 0)), in, ARCH_DARK);
    }
}

static vec3 seg_normal(vec3 p0, vec3 p1)
{
    vec3 t = v3_normalize(v3_sub(p1, p0));
    return v3(t.z, 0, -t.x);
}

/** Projecting band along an oval at height y (front face and top) */
static void oval_band(mesh *m, oval o, float a0, float a1, int segs, float y, float h, float depth, color_t c)
{
    vec3 center = v3(o.cx, y, o.cz);
    color_t shade = color_scale(c, 0.9f);
    for (int i = 0; i < segs; i++) {
        float b0 = a0 + (a1 - a0) * i / segs, b1 = a0 + (a1 - a0) * (i + 1) / segs;
        vec3 f0 = oval_pt(o, b0, depth, y), f1 = oval_pt(o, b1, depth, y);
        vec3 w0 = oval_pt(o, b0, -0.004f, y), w1 = oval_pt(o, b1, -0.004f, y);
        vec3 up = v3(0, h, 0);
        mesh_quad_out(m, f0, f1, v3_add(f1, up), v3_add(f0, up), center, shade);
        mesh_quad_out(m, v3_add(w0, up), v3_add(w1, up), v3_add(f1, up), v3_add(f0, up), v3_add(center, v3(0, -1, 0)), c);
        mesh_quad_out(m, w0, w1, f1, f0, v3_add(center, v3(0, 1, 0)), color_scale(c, 0.7f));
    }
}

/** Storeys of arcades around an oval from angle a0 to a1; returns the top */
static float oval_arcades(mesh *m, oval o, float a0, float a1, int segs, int storeys, float storey_h, float y0,
    color_t wall, int pilasters)
{
    for (int i = 0; i < segs; i++) {
        float b0 = a0 + (a1 - a0) * i / segs, b1 = a0 + (a1 - a0) * (i + 1) / segs;
        vec3 p0 = oval_pt(o, b0, 0, 0), p1 = oval_pt(o, b1, 0, 0);
        vec3 n = seg_normal(p0, p1);
        for (int s = 0; s < storeys; s++) {
            float y = y0 + storey_h * s;
            bay(m, p0, p1, n, y, storey_h, s == 0 ? 0.58f : 0.52f, s == 0 ? 0.5f : 0.42f, wall,
                s == 0 ? ARCH_DARK : color_scale(ARCH_DARK, 1.4f));
        }
        if (pilasters) {
            int old = mesh_set_detail(m, 1);
            vec3 q = oval_pt(o, b0, 0.012f, 0);
            for (int s = 0; s < storeys; s++) {
                float y = y0 + storey_h * s;
                beam(m, v3(q.x, y, q.z), v3(q.x, y + storey_h * 0.92f, q.z), 0.016f, color_scale(wall, 0.95f));
            }
            mesh_set_detail(m, old);
        }
    }
    for (int s = 1; s <= storeys; s++) {
        oval_band(m, o, a0, a1, segs, y0 + storey_h * s - 0.025f, 0.025f, 0.018f, color_scale(wall, 1.03f));
    }
    return y0 + storey_h * storeys;
}

/**
 * Tiers of seats in an oval ring between the inner radii (rx0, rz0) and the outer (rx1, rz1),
 * climbing from y0 to y1 in `rows` rows; every `band` rows a walkway with a taller wall.
 */
static void oval_seats(mesh *m, oval o, float rx0, float rz0, float rx1, float rz1, float y0, float y1, int rows,
    float a0, float a1, int segs, color_t c, unsigned int seed)
{
    oval in = { o.cx, o.cz, 0, 0 };
    vec3 center = v3(o.cx, 0, o.cz);
    for (int k = 0; k < rows; k++) {
        float f0 = (float) k / rows, f1 = (float) (k + 1) / rows;
        float ya = y0 + (y1 - y0) * f0, yb = y0 + (y1 - y0) * f1;
        float ra_x = rx0 + (rx1 - rx0) * f0, ra_z = rz0 + (rz1 - rz0) * f0;
        float rb_x = rx0 + (rx1 - rx0) * f1, rb_z = rz0 + (rz1 - rz0) * f1;
        color_t tread = color_vary(c, seed + (unsigned int) k * 3u, 0.03f);
        color_t riser = color_scale(tread, 0.8f);
        for (int i = 0; i < segs; i++) {
            float b0 = a0 + (a1 - a0) * i / segs, b1 = a0 + (a1 - a0) * (i + 1) / segs;
            in.rx = ra_x; in.rz = ra_z;
            vec3 r0 = oval_pt(in, b0, 0, ya), r1 = oval_pt(in, b1, 0, ya);
            vec3 far = v3(center.x + (r0.x - center.x) * 3, ya, center.z + (r0.z - center.z) * 3);
            mesh_quad_out(m, r0, r1, v3(r1.x, yb, r1.z), v3(r0.x, yb, r0.z), far, riser);
            in.rx = rb_x; in.rz = rb_z;
            vec3 s0 = oval_pt(in, b0, 0, yb), s1 = oval_pt(in, b1, 0, yb);
            mesh_quad_out(m, v3(r0.x, yb, r0.z), v3(r1.x, yb, r1.z), s1, s0, v3(o.cx, yb - 1, o.cz), tread);
        }
    }
}

/** Flat oval floor (fan) */
static void oval_floor(mesh *m, oval o, float a0, float a1, int segs, float y, color_t c)
{
    vec3 center = v3(o.cx, y, o.cz);
    for (int i = 0; i < segs; i++) {
        float b0 = a0 + (a1 - a0) * i / segs, b1 = a0 + (a1 - a0) * (i + 1) / segs;
        mesh_tri_out(m, center, oval_pt(o, b0, 0, y), oval_pt(o, b1, 0, y), v3(o.cx, y - 1, o.cz), c);
    }
}

/** Ring wall facing inward (podium around the arena), with a flat top */
static void oval_inner_wall(mesh *m, oval o, float a0, float a1, int segs, float y0, float y1, float thick, color_t c)
{
    for (int i = 0; i < segs; i++) {
        float b0 = a0 + (a1 - a0) * i / segs, b1 = a0 + (a1 - a0) * (i + 1) / segs;
        vec3 p0 = oval_pt(o, b0, 0, y0), p1 = oval_pt(o, b1, 0, y0);
        vec3 far = v3(o.cx + (p0.x - o.cx) * 3, y0, o.cz + (p0.z - o.cz) * 3);
        mesh_quad_out(m, p0, p1, v3(p1.x, y1, p1.z), v3(p0.x, y1, p0.z), far, c);
        vec3 q0 = oval_pt(o, b0, thick, y1), q1 = oval_pt(o, b1, thick, y1);
        mesh_quad_out(m, v3(p0.x, y1, p0.z), v3(p1.x, y1, p1.z), q1, q0, v3(o.cx, y1 - 1, o.cz), color_scale(c, 1.05f));
    }
}

/** Flat ring between two ovals at height y */
static void oval_ring_top(mesh *m, oval o, float grow0, float grow1, float a0, float a1, int segs, float y, color_t c)
{
    for (int i = 0; i < segs; i++) {
        float b0 = a0 + (a1 - a0) * i / segs, b1 = a0 + (a1 - a0) * (i + 1) / segs;
        mesh_quad_out(m, oval_pt(o, b0, grow0, y), oval_pt(o, b1, grow0, y), oval_pt(o, b1, grow1, y),
            oval_pt(o, b0, grow1, y), v3(o.cx, y - 1, o.cz), c);
    }
}

/** Arched gateway block on the axis of an arena, facing `face` */
static void arena_gate(mesh *m, float x, float z, int face, float w, float h, float depth, color_t c)
{
    color_t shade = color_scale(c, 0.88f);
    wall_box(m, x, z, face, -w / 2, w / 2, 0, h, -0.06f, depth, c, c);
    // dark arched opening
    float ow = w * 0.5f, oh = h * 0.62f;
    wall_quad(m, x, z, face, -ow / 2, ow / 2, 0, oh - ow / 2, depth + 0.004f, ARCH_DARK);
    vec3 cc = wall_pt(x, z, face, 0, oh - ow / 2, depth + 0.004f);
    vec3 in = wall_pt(x, z, face, 0, oh / 2, depth - 1);
    for (int i = 0; i < 4; i++) {
        float a0 = (float) (M_PI * i / 4), a1 = (float) (M_PI * (i + 1) / 4);
        mesh_tri_out(m, cc, wall_pt(x, z, face, ow / 2 * cosf(a0), oh - ow / 2 + ow / 2 * sinf(a0), depth + 0.004f),
            wall_pt(x, z, face, ow / 2 * cosf(a1), oh - ow / 2 + ow / 2 * sinf(a1), depth + 0.004f), in, ARCH_DARK);
    }
    int old = mesh_set_detail(m, 1);
    // pilasters, cornice and a small pediment
    wall_box(m, x, z, face, -w / 2, -w / 2 + 0.03f, 0, h, depth, depth + 0.012f, shade, c);
    wall_box(m, x, z, face, w / 2 - 0.03f, w / 2, 0, h, depth, depth + 0.012f, shade, c);
    wall_box(m, x, z, face, -w / 2 - 0.01f, w / 2 + 0.01f, h - 0.03f, h, -0.06f, depth + 0.018f, shade, c);
    vec3 pa = wall_pt(x, z, face, -w / 2, h, depth + 0.01f), pb = wall_pt(x, z, face, w / 2, h, depth + 0.01f);
    vec3 pc = wall_pt(x, z, face, 0, h + w * 0.18f, depth + 0.01f);
    mesh_tri_out(m, pa, pb, pc, in, c);
    vec3 qa = wall_pt(x, z, face, -w / 2, h, -0.06f), qb = wall_pt(x, z, face, w / 2, h, -0.06f);
    vec3 qc = wall_pt(x, z, face, 0, h + w * 0.18f, -0.06f);
    mesh_quad_out(m, pa, pc, qc, qa, v3_add(in, v3(0, -2, 0)), TERRACOTTA);
    mesh_quad_out(m, pb, pc, qc, qb, v3_add(in, v3(0, -2, 0)), TERRACOTTA);
    mesh_set_detail(m, old);
}

static void flag_pole(mesh *m, float x, float z, float y, float h, color_t cloth)
{
    int old = mesh_set_detail(m, 1);
    beam(m, v3(x, y, z), v3(x, y + h, z), 0.007f, WOOD_DARK);
    vec3 a = v3(x, y + h * 0.95f, z), b = v3(x, y + h * 0.62f, z);
    vec3 c = v3(x + h * 0.22f, y + h * 0.84f, z + 0.015f), d = v3(x + h * 0.24f, y + h * 0.7f, z + 0.015f);
    mesh_quad_out(m, a, b, d, c, v3(x + 0.05f, y + h * 0.8f, z - 1), cloth);
    mesh_quad_out(m, a, b, d, c, v3(x + 0.05f, y + h * 0.8f, z + 1), color_scale(cloth, 0.8f));
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Amphitheater (3x3)

/** Height of the amphitheater's rim: low at the front (south-east), rising towards the back */
static float amphi_rim(float a)
{
    return 0.8f - 0.16f * cosf(a - PI_F / 4);
}

/** Row of columns with a beam along the straight line (x0, z0)-(x1, z1) */
static void stage_columns(mesh *m, float x0, float z0, float x1, float z1, int count, float y0, float y1, color_t c)
{
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0;
        column(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, y0, y1, 0.042f, COL_TUSCAN, c);
    }
}

/**
 * Amphitheater as the game draws it: a round of white seats that is low at the front and higher
 * at the back, over one row of small reddish arches; a stage under a curved colonnade at the
 * north-east, a tall stage building with a flat sandy roof on columns along the north, a straight
 * side with one big arch on the east, stone slabs round the plot.
 */
static void amphitheater(mesh *m, unsigned int seed)
{
    const float cx = 1.4f, cz = 1.5f;
    oval o = { cx, cz, 1.32f, 1.32f };
    color_t wall = color_vary(0xd8c8a4, seed, 0.03f);
    color_t light = color_scale(wall, 1.12f);
    color_t red = color_vary(0xa8685c, seed + 1, 0.04f);
    color_t dark_red = 0x7a1c18;
    const int segs = 26;
    const float full = 2 * PI_F;
    mesh_flat(m, 0.02f, 0.02f, 2.98f, 2.98f, 0.004f, color_vary(0xd8cca0, seed + 2, 0.04f));
    // the round wall: arches at its foot, a band of corbels, the sloping rim
    for (int i = 0; i < segs; i++) {
        float a0 = full * i / segs, a1 = full * (i + 1) / segs, am = (a0 + a1) / 2;
        vec3 p0 = oval_pt(o, a0, 0, 0), p1 = oval_pt(o, a1, 0, 0);
        if (p0.x > 2.56f && p1.x > 2.56f && p0.z < 1.9f) {
            continue; // behind the straight east side
        }
        vec3 n = seg_normal(p0, p1);
        float h0 = amphi_rim(a0), h1 = amphi_rim(a1);
        vec3 in = v3(cx, 0.4f, cz);
        bay(m, p0, p1, n, 0, 0.4f, 0.66f, 0.4f, i & 1 ? red : color_scale(red, 1.06f), ARCH_DARK);
        mesh_quad_out(m, v3(p0.x, 0.4f, p0.z), v3(p1.x, 0.4f, p1.z), v3(p1.x, h1, p1.z), v3(p0.x, h0, p0.z), in, wall);
        // pale pillar between two arches
        shape_sector_block(m, cx, cz, o.rx - 0.02f, o.rx + 0.035f, a0 - 0.022f, a0 + 0.022f, 0, 0.42f, light, light);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 3; k++) {
            float b = a0 + (a1 - a0) * (k + 0.5f) / 3;
            shape_sector_block(m, cx, cz, o.rx, o.rx + 0.045f, b - 0.014f, b + 0.014f, amphi_rim(b) - 0.17f,
                amphi_rim(b) - 0.09f, color_scale(wall, 0.85f), light);
        }
        mesh_set_detail(m, old);
        // the rim: a broad pale walk that stands out over the wall
        vec3 q0 = oval_pt(o, a0, 0.05f, h0), q1 = oval_pt(o, a1, 0.05f, h1);
        vec3 r0 = oval_pt(o, a0, -0.15f, h0), r1 = oval_pt(o, a1, -0.15f, h1);
        mesh_quad_out(m, q0, q1, r1, r0, v3(cx, -5, cz), light);
        mesh_quad_out(m, v3(q0.x, h0 - 0.09f, q0.z), v3(q1.x, h1 - 0.09f, q1.z), q1, q0, in, light);
        mesh_quad_out(m, v3(q0.x, h0 - 0.09f, q0.z), v3(q1.x, h1 - 0.09f, q1.z), v3(p1.x, h1 - 0.09f, p1.z),
            v3(p0.x, h0 - 0.09f, p0.z), v3(cx, 5, cz), color_scale(wall, 0.7f));
        mesh_quad_out(m, v3(r0.x, h0 - 0.12f, r0.z), v3(r1.x, h1 - 0.12f, r1.z), r1, r0,
            v3(cx + 4 * cosf(am), 0.6f, cz + 4 * sinf(am)), color_scale(wall, 0.8f));
    }
    // seats all round but for the stage, in white marble with dark gangways
    const float s0 = -0.35f, s1 = 4.3f;
    const int blocks = 9;
    for (int k = 0; k < blocks; k++) {
        float a0 = s0 + (s1 - s0) * k / blocks, a1 = s0 + (s1 - s0) * (k + 1) / blocks;
        float top = amphi_rim((a0 + a1) / 2) - 0.1f;
        color_t seat = k == 5 ? 0xd8c8a0 : 0xe8e4e4;
        oval_seats(m, o, 0.62f, 0.62f, 1.18f, 1.18f, 0.2f, top, 6, a0 + 0.02f, a1 - 0.02f, 3, seat, seed + (unsigned int) k);
        shape_sector_block(m, cx, cz, 0.62f, 1.18f, a0 - 0.021f, a0 + 0.021f, 0, top - 0.1f, 0x6a6058, 0x6a6058);
    }
    // the sand and the podium
    oval_floor(m, (oval) { cx, cz, 0.64f, 0.64f }, 0, full, 24, 0.012f, color_vary(0xb09a6c, seed + 3, 0.03f));
    oval_inner_wall(m, (oval) { cx, cz, 0.62f, 0.62f }, s0, s1, 24, 0, 0.2f, 0, 0x6e6258);
    // the stage: boards over the north-east of the sand, a red cloth along its edge
    const float t0 = s1 - full, t1 = s0;
    for (int i = 0; i < 8; i++) {
        float a0 = t0 + (t1 - t0) * i / 8, a1 = t0 + (t1 - t0) * (i + 1) / 8;
        shape_sector_block(m, cx, cz, 0.5f, 1.22f, a0, a1, 0, 0.16f, 0x5a4432, PATTERN_COLOR(PATTERN_WOOD, 0x94785a));
        shape_sector_block(m, cx, cz, 0.485f, 0.51f, a0, a1, 0.1f, 0.18f, RED_CLOTH, RED_CLOTH);
        // the wall behind the stage: dark red panels
        float y = amphi_rim((a0 + a1) / 2);
        shape_sector_block(m, cx, cz, 1.2f, 1.26f, a0, a1, 0.16f, y, i & 1 ? dark_red : color_scale(wall, 0.72f), wall);
    }
    // the curved colonnade over it, from the west round the back to the east side
    const float g0 = -2.95f, g1 = -0.5f, gh = 1.3f;
    const int gs = 14;
    for (int i = 0; i < gs; i++) {
        float a0 = g0 + (g1 - g0) * i / gs, a1 = g0 + (g1 - g0) * (i + 1) / gs;
        shape_sector_block(m, cx, cz, 1.0f, 1.38f, a0, a1, gh - 0.07f, gh, light, light);
        if (!(i & 1)) {
            vec3 p = oval_pt(o, a0 + 0.04f, -0.14f, 0);
            column(m, p.x, p.z, amphi_rim(a0), gh - 0.07f, 0.045f, COL_TUSCAN, wall);
        }
        if (i > 4) {
            vec3 q = oval_pt(o, a0, -0.28f, 0); // inner row by the stage, standing on it
            if (i & 1) {
                column(m, q.x, q.z, 0.16f, gh - 0.07f, 0.045f, COL_TUSCAN, wall);
            }
        }
    }
    // the stage building along the north: two storeys of dark wall, an open loft, a flat roof
    const float bx0 = 0.72f, bx1 = 2.6f, bz0 = 0.05f, bz1 = 0.46f, by = 1.3f, bt = 1.66f;
    mesh_box(m, bx0, 0, bz0, bx1, by, bz1, wall, light);
    mesh_box(m, bx0 - 0.03f, by - 0.06f, bz0 - 0.03f, bx1 + 0.03f, by, bz1 + 0.03f, light, light);
    stage_columns(m, bx0 + 0.05f, bz1 - 0.05f, bx1 - 0.05f, bz1 - 0.05f, 6, by, bt, wall);
    stage_columns(m, bx0 + 0.05f, bz0 + 0.05f, bx1 - 0.05f, bz0 + 0.05f, 6, by, bt, wall);
    mesh_box(m, bx0 + 0.1f, by, bz0 + 0.16f, bx1 - 0.1f, bt, bz0 + 0.2f, color_scale(wall, 0.6f), wall);
    mesh_box(m, bx0 - 0.05f, bt, bz0 - 0.05f, bx1 + 0.05f, bt + 0.1f, bz1 + 0.05f, light, light);
    mesh_box(m, bx0 - 0.07f, bt + 0.05f, bz0 - 0.07f, bx1 + 0.07f, bt + 0.1f, bz1 + 0.07f, light, light);
    mesh_flat(m, bx0 + 0.03f, bz0 + 0.03f, bx1 - 0.03f, bz1 - 0.03f, bt + 0.103f, PATTERN_COLOR(PATTERN_SAND, 0xe0b888));
    // its front: columns between dark red panels, two storeys high
    for (int i = 0; i < 6; i++) {
        float x = bx0 + 0.16f + 0.312f * i;
        column(m, x, bz1 + 0.05f, 0.16f, 0.7f, 0.036f, COL_TUSCAN, light);
        column(m, x, bz1 + 0.05f, 0.78f, by - 0.06f, 0.032f, COL_TUSCAN, light);
        if (i < 5) {
            wall_quad(m, x + 0.156f, bz1, FACE_SOUTH, -0.1f, 0.1f, 0.18f, 0.66f, 0.004f, i & 1 ? ARCH_DARK : dark_red);
            wall_quad(m, x + 0.156f, bz1, FACE_SOUTH, -0.1f, 0.1f, 0.82f, 1.18f, 0.004f, i & 1 ? dark_red : 0x4a2a1c);
        }
    }
    mesh_box(m, bx0, 0.7f, bz1, bx1, 0.78f, bz1 + 0.1f, light, light);
    for (int i = 0; i < 5; i++) {
        float x = bx0 + 0.2f + 0.37f * i;
        door(m, x, bz0, 0.02f, 0.2f, 0.36f, FACE_NORTH, light, ARCH_DARK);
        window(m, x, bz0, 0.72f, 0.14f, 0.24f, FACE_NORTH, light);
    }
    window(m, bx1, 0.26f, 0.75f, 0.14f, 0.24f, FACE_EAST, light);
    // the straight east side steps down from the stage building to the front, with a big arch
    static const float EZ[6] = { 0.46f, 0.72f, 1.0f, 1.34f, 1.7f, 2.0f };
    static const float EH[5] = { 1.12f, 1.0f, 0.9f, 0.8f, 0.7f };
    for (int i = 0; i < 5; i++) {
        float inner = cx + sqrtf(fmaxf(0, 1.3f * 1.3f - (EZ[i + 1] - cz) * (EZ[i + 1] - cz))) - 0.12f;
        mesh_box(m, fminf(inner, 2.5f), 0, EZ[i], 2.68f, EH[i], EZ[i + 1], wall, light);
        mesh_box(m, 2.62f, EH[i] - 0.05f, EZ[i], 2.72f, EH[i] + 0.02f, EZ[i + 1], light, light);
        mesh_box(m, 2.66f, 0, EZ[i] - 0.03f, 2.71f, EH[i], EZ[i] + 0.03f, light, light);
    }
    door(m, 2.68f, 1.36f, 0.02f, 0.4f, 0.6f, FACE_EAST, light, ARCH_DARK);
    door(m, 2.68f, 0.73f, 0.02f, 0.2f, 0.42f, FACE_EAST, light, ARCH_DARK);
    // statues on the rim, slabs round the plot
    vec3 st = oval_pt(o, -2.95f, -0.05f, 0);
    statue_figure(m, st.x, st.z, amphi_rim(-2.95f), 0.85f, 0xe8e4dc);
    st = oval_pt(o, 0.05f, -0.06f, 0);
    statue_figure(m, st.x, st.z, amphi_rim(0.05f), 0.6f, 0xe8e4dc);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float t = 0.15f + 0.33f * i;
        color_t slab = color_vary(0xe0d8b8, seed + 20u + (unsigned int) i, 0.05f);
        mesh_box(m, t, 0, 2.8f, t + 0.2f, 0.03f, 2.93f, 0x6a6250, slab);
        mesh_box(m, 2.82f, 0, t, 2.95f, 0.03f, t + 0.2f, 0x6a6250, slab);
        mesh_box(m, 0.05f, 0, t, 0.17f, 0.03f, t + 0.2f, 0x6a6250, slab);
    }
    mesh_set_detail(m, old);
}

/** A low niche statue: a robed figure of a few triangles */
static void niche_statue(mesh *m, vec3 p, float h, color_t c)
{
    const float r[] = { h * 0.2f, h * 0.15f, h * 0.19f, h * 0.07f };
    const float y[] = { 0, h * 0.4f, h * 0.68f, h * 0.78f };
    shape_lathe(m, p.x, p.y, p.z, r, y, 4, 5, c, 0);
    mesh_blob(m, p.x, p.y + h * 0.88f, p.z, h * 0.1f, h * 0.13f, h * 0.1f, c);
}

// ---------------------------------------------------------------------------------------------
// Colosseum (5x5)

#define COLOSSEUM_SAND 0.82f // the picture looks down on the arena over the rim: the floor lies high
#define COLOSSEUM_RIM 2.04f

static const float COLOSSEUM_ROW[4] = { 1.26f, 1.56f, 1.86f, 2.24f };  // walls of the bands of seats
static const float COLOSSEUM_ROW_Y[4] = { COLOSSEUM_SAND + 0.16f, 1.14f, 1.32f, 1.5f };

/** One storey of the outer wall: arches between pairs of engaged columns, a statue in each, a broad ledge above */
static void colosseum_storey(mesh *m, oval o, int storey, float y, float h, color_t wall, color_t brick, unsigned int seed)
{
    const int segs = 28;
    const float full = 2 * PI_F, da = full / segs;
    const float ledge = 0.075f;
    color_t shaft = color_scale(wall, 1.08f), statue = 0xf0ece2;
    for (int i = 0; i < segs; i++) {
        float b0 = da * i, b1 = da * (i + 1), bm = (b0 + b1) / 2;
        vec3 p0 = oval_pt(o, b0, 0, 0), p1 = oval_pt(o, b1, 0, 0), n = seg_normal(p0, p1);
        bay(m, p0, p1, n, y, h - 0.07f, 0.4f, storey ? 0.5f : 0.46f, brick, ARCH_DARK);
        // a pair of columns between two arches, on a common foot, with capitals under the ledge
        for (int k = -1; k <= 1; k += 2) {
            vec3 q = oval_pt(o, b0 + k * da * 0.115f, 0.034f, 0);
            float r[] = { 0.036f, 0.03f, 0.027f, 0.038f }, hh[] = { 0, 0.05f, h - 0.15f, h - 0.1f };
            shape_lathe(m, q.x, y, q.z, r, hh, 4, 6, shaft, 0);
            int old = mesh_set_detail(m, 1);
            shape_sector_block(m, o.cx, o.cz, o.rx, o.rx + 0.075f, b0 + k * da * 0.115f - 0.018f, b0 + k * da * 0.115f + 0.018f,
                y + h - 0.105f, y + h - 0.07f, shaft, shaft);
            shape_sector_block(m, o.cx, o.cz, o.rx, o.rx + 0.075f, b0 + k * da * 0.115f - 0.018f, b0 + k * da * 0.115f + 0.018f,
                y, y + 0.03f, color_scale(wall, 0.9f), shaft);
            mesh_set_detail(m, old);
        }
        int old = mesh_set_detail(m, 1);
        if (storey) {
            // a white statue on a foot in the arch
            vec3 q = oval_pt(o, bm, 0.012f, y);
            shape_sector_block(m, o.cx, o.cz, o.rx - 0.02f, o.rx + 0.05f, bm - 0.028f, bm + 0.028f, y, y + 0.05f, wall, shaft);
            niche_statue(m, v3(q.x, y + 0.05f, q.z), h * 0.5f, color_vary(statue, seed + (unsigned int) i, 0.03f));
        }
        // keystone and the moulding round the arch
        shape_sector_block(m, o.cx, o.cz, o.rx, o.rx + 0.025f, bm - 0.012f, bm + 0.012f, y + h * 0.72f, y + h - 0.07f, shaft, shaft);
        for (int k = 0; k < 6; k++) {
            float c0 = PI_F * k / 6, c1 = PI_F * (k + 1) / 6, w = da * 0.225f, rise = o.rx * w;
            float ys = y + (h - 0.07f) * (storey ? 0.5f : 0.46f);
            vec3 a = oval_pt(o, bm + w * cosf(c0), 0.008f, ys + rise * sinf(c0));
            vec3 b = oval_pt(o, bm + w * cosf(c1), 0.008f, ys + rise * sinf(c1));
            beam_caps(m, a, b, 0.012f, shaft, 0);
        }
        mesh_set_detail(m, old);
    }
    // architrave, and the ledge that throws the storey below into shade
    oval_band(m, o, 0, full, 56, y + h - 0.07f, 0.045f, 0.05f, wall);
    oval_band(m, o, 0, full, 56, y + h - 0.025f, 0.035f, ledge, color_scale(wall, 1.12f));
}

static void colosseum(mesh *m, unsigned int seed)
{
    oval o = { 2.5f, 2.5f, 2.26f, 2.26f };
    color_t wall = color_vary(0xe6d4ae, seed, 0.02f);
    color_t brick = PATTERN_COLOR(PATTERN_STONE, color_vary(0x9c7c5c, seed + 1, 0.03f));
    const float full = 2 * PI_F;
    // the ground: a pale kerb round the square, dark paving, a ring of slabs and a pale step
    mesh_box(m, 0.03f, 0, 0.03f, 4.97f, 0.02f, 4.97f, 0xd8ccb0, 0xe8dcc0);
    mesh_flat(m, 0.13f, 0.13f, 4.87f, 4.87f, 0.022f, COBBLES(color_vary(0x86807a, seed + 3, 0.03f)));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 36; i++) {
        float a = full * i / 36;
        if (i % 9 == 4 || i % 3 == 0) {
            shape_sector_block(m, o.cx, o.cz, 2.44f, 2.54f, a, a + 0.12f, 0.02f, 0.035f, 0xd8c89c, 0xe4d6ac);
        }
    }
    mesh_set_detail(m, old);
    for (int k = 0; k < 2; k++) {
        oval step = { o.cx, o.cz, 2.42f - 0.06f * k, 2.42f - 0.06f * k };
        oval_band(m, step, 0, full, 40, 0.02f * k, 0.02f + 0.01f * k, 0, 0xe8dca8);
        oval_ring_top(m, step, -0.2f, 0, 0, full, 40, 0.02f + 0.03f * k, k ? 0xf0e6b8 : 0xc8b890);
    }
    // three storeys of arches
    const float storey = 0.5f, y0 = 0.05f;
    for (int s = 0; s < 3; s++) {
        colosseum_storey(m, o, s, y0 + storey * s, storey, wall, brick, seed + (unsigned int) s * 31u);
    }
    // the attic: brackets over the last ledge, courses of blocks, a second moulding and the coping
    const float top = y0 + 3 * storey, rim = COLOSSEUM_RIM;
    color_t blocks = MASONRY(color_vary(0xc8ae88, seed + 2, 0.02f));
    const int segs = 56;
    for (int i = 0; i < segs; i++) {
        float b0 = full * i / segs, b1 = full * (i + 1) / segs, bm = (b0 + b1) / 2;
        vec3 p0 = oval_pt(o, b0, 0.03f, 0), p1 = oval_pt(o, b1, 0.03f, 0);
        attic_bay(m, p0, p1, seg_normal(p0, p1), top, rim - top, (i & 3) == 1, blocks);
        old = mesh_set_detail(m, 1);
        for (int k = 0; k < 2; k++) {
            float a = b0 + (b1 - b0) * (0.25f + 0.5f * k);
            shape_sector_block(m, o.cx, o.cz, o.rx, o.rx + 0.08f, a - 0.012f, a + 0.012f, top + 0.012f, top + 0.06f,
                color_scale(wall, 0.92f), color_scale(wall, 1.1f));
        }
        if (!(i & 1)) {
            shape_sector_block(m, o.cx, o.cz, o.rx, o.rx + 0.05f, b0 - 0.012f, b0 + 0.012f, top + 0.06f, rim - 0.06f, wall, wall);
        }
        // masts of the awning, each held by a bracket on the wall
        vec3 p = oval_pt(o, bm, 0.075f, 0);
        mesh_set_detail(m, 0);
        beam_caps(m, v3(p.x, rim - 0.16f, p.z), v3(p.x, rim + 0.24f, p.z), 0.017f, i & 1 ? 0xd8382a : 0xc83022, 1);
        mesh_set_detail(m, 1);
        shape_sector_block(m, o.cx, o.cz, o.rx, o.rx + 0.1f, bm - 0.016f, bm + 0.016f, rim - 0.18f, rim - 0.14f, wall, wall);
        mesh_set_detail(m, old);
    }
    oval_band(m, o, 0, full, segs, top + 0.06f, 0.03f, 0.09f, color_scale(wall, 1.12f));
    oval_band(m, o, 0, full, segs, rim - 0.05f, 0.05f, 0.055f, 0xd8b088);
    // the flat roof of the gallery: slabs of many-coloured marble, on columns before a dark wall
    static const color_t SLAB[5] = { 0xe8dcb8, 0xe0c0a0, 0xd8dcae, 0xecd0b4, 0xe4e0c4 };
    const float inner = 1.98f;
    oval_ring_top(m, o, -0.12f, 0.055f, 0, full, segs, rim, 0xdcb890);
    for (int i = 0; i < 20; i++) {
        float a0 = full * i / 20, a1 = full * (i + 1) / 20;
        color_t c = PATTERN_COLOR(PATTERN_MARBLE, SLAB[(i * 7) % 5]);
        for (int k = 0; k < 3; k++) {
            float b0 = a0 + (a1 - a0) * k / 3, b1 = a0 + (a1 - a0) * (k + 1) / 3;
            shape_sector_block(m, o.cx, o.cz, inner - 0.05f, 2.16f, b0, b1, rim - 0.06f, rim + 0.004f, 0xc8b088, c);
        }
    }
    oval_inner_wall(m, (oval) { o.cx, o.cz, 2.22f, 2.22f }, 0, full, 40, 1.4f, rim - 0.02f, 0.0f, 0x4a3626);
    for (int i = 0; i < 40; i++) {
        float a = full * i / 40;
        vec3 p = oval_pt((oval) { o.cx, o.cz, inner, inner }, a, 0, 0);
        float r[] = { 0.036f, 0.027f, 0.024f, 0.036f }, hh[] = { 0, 0.04f, 0.38f, 0.48f };
        shape_lathe(m, p.x, 1.5f, p.z, r, hh, 4, 6, 0xf0e4c8, 0);
    }
    // the seats: three bands of grey stone parted by dark gangways and walks
    oval arena = { o.cx, o.cz, 1.24f, 1.24f };
    const int sseg = 32;
    for (int band = 0; band < 3; band++) {
        float w = band ? 0.04f : 0;
        const float *rx = COLOSSEUM_ROW, *ys = COLOSSEUM_ROW_Y;
        oval_seats(m, o, rx[band] + w, rx[band] + w, rx[band + 1], rx[band + 1], ys[band] + w, ys[band + 1], 3, 0, full, sseg,
            band == 0 ? 0xc8c4bc : 0xa8a49e, seed + (unsigned int) band * 7u);
        if (band) {
            oval ring = { o.cx, o.cz, rx[band], rx[band] };
            oval_ring_top(m, ring, -0.01f, w, 0, full, sseg, ys[band], 0xc8c0b0);
            oval_inner_wall(m, (oval) { o.cx, o.cz, rx[band] + w, rx[band] + w }, 0, full, sseg, ys[band], ys[band] + 0.05f, 0.0f,
                0x5a5048);
        }
        for (int k = 0; k < 12; k++) {
            float a = full * (k + 0.5f) / 12;
            vec3 p0 = oval_pt((oval) { o.cx, o.cz, rx[band] + 0.04f, rx[band] + 0.04f }, a, 0, ys[band] + 0.05f);
            vec3 p1 = oval_pt((oval) { o.cx, o.cz, rx[band + 1] - 0.01f, rx[band + 1] - 0.01f }, a, 0, ys[band + 1] + 0.006f);
            beam_caps(m, p0, p1, 0.022f, 0x3a322c, 0);
        }
    }
    // arena: sand, the podium wall with its rail, trapdoors
    oval_floor(m, arena, 0, full, sseg, COLOSSEUM_SAND, PATTERN_COLOR(PATTERN_SAND, color_vary(0xc8a040, seed, 0.03f)));
    oval_inner_wall(m, (oval) { o.cx, o.cz, 1.26f, 1.26f }, 0, full, sseg, COLOSSEUM_SAND, COLOSSEUM_ROW_Y[0], 0.03f, 0xe8dcc0);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < sseg; i++) {
        float a = full * i / sseg;
        vec3 p = oval_pt((oval) { o.cx, o.cz, 1.24f, 1.24f }, a, 0, COLOSSEUM_ROW_Y[0]);
        beam_caps(m, p, v3(p.x, p.y + 0.05f, p.z), 0.008f, BRONZE, 0);
    }
    for (int i = -2; i <= 2; i++) {
        mesh_flat(m, o.cx + i * 0.36f - 0.06f, o.cz - 0.8f, o.cx + i * 0.36f + 0.06f, o.cz - 0.7f, COLOSSEUM_SAND + 0.005f, WOOD_DARK);
        mesh_flat(m, o.cx + i * 0.36f - 0.06f, o.cz + 0.7f, o.cx + i * 0.36f + 0.06f, o.cz + 0.8f, COLOSSEUM_SAND + 0.005f, WOOD_DARK);
    }
    mesh_set_detail(m, old);
    // the winners' statues at the corners of the square, arms raised, a cloak behind them
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? 4.72f : 0.28f, z = (i & 2) ? 4.72f : 0.28f;
        mesh_box_c(m, x, z, 0.16f, 0.16f, 0, 0.05f, 0xd8ccb0, 0xf0e8d0);
        mesh_box_c(m, x, z, 0.11f, 0.11f, 0.05f, 0.11f, 0xe8e0d0, 0xf8f4ec);
        person p = person_statue(i & 1 ? PERSON_LOIN : PERSON_TOGA, HEAD_CURLS, 0xf6f2ea);
        p.hand_r = v3(0.1f, 1.0f, 0.24f);
        p.hand_l = i & 1 ? v3(0.16f, 0.72f, -0.24f) : v3(0.12f, 0.6f, -0.16f);
        p.foot_l = v3(-0.08f, 0, -0.08f);
        p.cape = i & 1;
        p.wreath = 1;
        person_build(m, x, 0.11f, z, 0.6f, atan2f(x - 2.5f, z - 2.5f), &p);
    }
}

/** Rows of spectators on seats that rise in a round, some of them on their feet */
static void round_crowd(mesh *m, float cx, float cz, float r0, float y0, float r1, float y1, int rows, float a0, float a1,
    float gap, float h, float share, float t, unsigned int seed)
{
    static const color_t CLOTH[8] = { 0xe8dcc0, 0xb84a34, 0xd8b040, 0x5a7aa8, 0xf0ece0, 0x8a5a3a, 0xc89050, 0x7a9a5a };
    int n = 0;
    for (int k = 0; k < rows; k++) {
        float f = (k + 0.55f) / rows, r = r0 + (r1 - r0) * f, y = y0 + (y1 - y0) * (float) (k + 1) / rows;
        int count = (int) (r * (a1 - a0) / gap);
        for (int i = 0; i < count; i++, n++) {
            if (rnd(seed, n) > share) {
                continue;
            }
            float a = a0 + (a1 - a0) * (i + 0.5f + 0.3f * (rnd(seed + 1, n) - 0.5f)) / count;
            // some cheer, each in its own time
            float cheer = rnd(seed + 2, n) > 0.6f ? models_swing(t * 2 + rnd(seed + 3, n)) : 0;
            person_spectator(m, cx + r * cosf(a), y + 0.02f * cheer, cz + r * sinf(a), h * (0.92f + 0.16f * rnd(seed + 4, n)),
                atan2f(-cosf(a), -sinf(a)), CLOTH[(int) (rnd(seed + 5, n) * 7.99f)], cheer);
        }
    }
}

/** Two gladiators fight in the arena: one swings the sword from above, the other parries and thrusts back */
static void colosseum_moving(mesh *m, float t)
{
    const float cx = 2.5f, cz = 2.5f, y = COLOSSEUM_SAND, h = 0.52f;
    static const vec3 SWING[8] = { { 0.18f, 0.6f, 0.18f }, { 0.02f, 0.95f, 0.2f }, { -0.02f, 1.04f, 0.14f }, { 0.28f, 0.82f, 0.05f },
        { 0.3f, 0.6f, 0.02f }, { 0.16f, 0.5f, 0.18f }, { 0.1f, 0.56f, 0.2f }, { 0.16f, 0.58f, 0.2f } };
    static const vec3 SWING_AIM[8] = { { 0.6f, 1, 0 }, { -0.3f, 1, 0.1f }, { -0.7f, 0.9f, 0 }, { 1, 0.6f, -0.1f }, { 1, -0.2f, -0.1f },
        { 0.8f, 0.5f, 0 }, { 0.5f, 1, 0 }, { 0.5f, 1, 0 } };
    static const vec3 COVER[8] = { { 0.18f, 0.6f, -0.1f }, { 0.16f, 0.58f, -0.12f }, { 0.12f, 0.58f, -0.15f }, { 0.12f, 0.55f, -0.17f },
        { 0.2f, 0.6f, -0.1f }, { 0.27f, 0.68f, -0.03f }, { 0.26f, 0.64f, -0.04f }, { 0.2f, 0.6f, -0.1f } };
    static const float LEAN[8] = { 0.05f, -0.08f, -0.14f, 0.26f, 0.3f, 0.02f, -0.1f, 0 };
    static const float STEP[8] = { 0.04f, 0.03f, 0.06f, 0.16f, 0.18f, 0.1f, 0.02f, 0.03f };
    static const vec3 THRUST[8] = { { 0.1f, 0.5f, 0.2f }, { 0.08f, 0.52f, 0.2f }, { 0.06f, 0.54f, 0.2f }, { 0.02f, 0.56f, 0.2f },
        { 0.06f, 0.56f, 0.2f }, { 0.31f, 0.64f, 0.06f }, { 0.28f, 0.62f, 0.08f }, { 0.14f, 0.54f, 0.2f } };
    static const vec3 PARRY[8] = { { 0.18f, 0.58f, -0.1f }, { 0.2f, 0.64f, -0.08f }, { 0.22f, 0.76f, -0.05f }, { 0.24f, 0.82f, -0.03f },
        { 0.24f, 0.76f, -0.04f }, { 0.14f, 0.56f, -0.17f }, { 0.14f, 0.55f, -0.16f }, { 0.17f, 0.57f, -0.12f } };
    static const float LEAN2[8] = { 0, 0, -0.06f, -0.16f, -0.1f, 0.24f, 0.2f, 0.04f };
    const float turn = 0.5f * sinf(2 * PI_F * t) * 0.35f; // they circle a little
    for (int k = 0; k < 2; k++) {
        float away = 0.27f - 0.03f * person_key1(k ? LEAN2 : LEAN, 8, t) * 4;
        float at = PI_F / 4 + turn + (k ? PI_F : 0); // round the middle
        float x = cx - away * sinf(at + PI_F / 2), z = cz - away * cosf(at + PI_F / 2);
        float heading = at + PI_F / 2;
        person p = person_living(PERSON_LOIN, k ? HEAD_BRIM : HEAD_CREST, k ? 0xe8e4dc : 0xb83020);
        p.hair = k ? 0xf0f0ec : 0xc89838;
        p.trim = k ? 0xe8e8e4 : 0xc02820;
        p.hand_r = person_key(k ? THRUST : SWING, 8, t);
        p.hand_l = person_key(k ? PARRY : COVER, 8, t);
        p.bend = person_key1(k ? LEAN2 : LEAN, 8, t);
        p.foot_l = v3(person_key1(STEP, 8, k ? t + 0.75f : t) + 0.06f, 0, -0.08f);
        p.foot_r = v3(-0.11f, 0, 0.09f);
        p.sink = 0.04f;
        person_joints j = person_build(m, x, y, z, h, heading, &p);
        vec3 zero = person_point(0, 0, 0, 1, heading, v3(0, 0, 0));
        vec3 aim = k ? v3(1, 0.12f + 0.5f * (1 - models_ease(p.hand_r.x, 0.1f, 0.28f)), 0) : person_key(SWING_AIM, 8, t);
        person_sword(m, j.hand_r, v3_sub(person_point(0, 0, 0, 1, heading, aim), zero), h * 0.36f, 0xd8dce0, BRONZE);
        vec3 out = v3_sub(person_point(0, 0, 0, 1, heading, v3(1, 0.1f, -0.3f)), zero);
        person_shield(m, v3_add(j.hand_l, v3_scale(out, h * 0.04f)), out, h * (k ? 0.15f : 0.14f), h * (k ? 0.15f : 0.22f), !k,
            k ? 0x3a6aa8 : 0xc02a20, GOLD, 0xd8d8d0);
    }
    for (int band = 0; band < 3; band++) {
        round_crowd(m, cx, cz, COLOSSEUM_ROW[band] + 0.03f, COLOSSEUM_ROW_Y[band] + 0.02f, COLOSSEUM_ROW[band + 1],
            COLOSSEUM_ROW_Y[band + 1], 3, 0, 2 * PI_F, 0.26f, 0.16f, 0.4f, t, 70u + (unsigned int) band);
    }
}

/** A juggler on the stage keeps three red balls in the air, people on the seats */
static void amphitheater_moving(mesh *m, float t)
{
    const float cx = 1.4f, cz = 1.5f, h = 0.4f;
    const float x = cx + 0.36f, z = cz - 0.54f, y = 0.16f, heading = PI_F / 8;
    person p = person_living(PERSON_TUNIC, HEAD_CURLS, 0x2a9a30);
    p.trim = 0xd8b040;
    // the hands throw in turns: two throws of three in each round keep the pattern
    const float beat = t * 3;
    p.hand_r = v3(0.2f, 0.6f + 0.07f * sinf(2 * PI_F * beat), 0.13f + 0.03f * cosf(2 * PI_F * beat));
    p.hand_l = v3(0.2f, 0.6f - 0.07f * sinf(2 * PI_F * beat), -0.13f + 0.03f * cosf(2 * PI_F * beat));
    p.foot_l = v3(0.05f, 0, -0.08f);
    p.bend = -0.06f;
    p.tilt = 0.05f * sinf(2 * PI_F * beat);
    p.sink = 0.012f + 0.01f * sinf(4 * PI_F * beat);
    person_build(m, x, y, z, h, heading, &p);
    for (int i = 0; i < 3; i++) {
        float f = t * 1.5f + i / 3.0f;
        f -= floorf(f);
        int back = f >= 0.5f;
        float g = back ? f * 2 - 1 : f * 2;
        float side = (back ? -1 : 1) * (0.14f - 0.28f * g);
        vec3 b = person_point(x, y, z, h, heading, v3(0.24f, 0.62f + 2.6f * g * (1 - g), side));
        person_ball(m, b, 0.02f, 0.02f, 0.02f, 7, 4, 0xe03020, 0xa01c14);
    }
    round_crowd(m, cx, cz, 0.64f, 0.2f, 1.18f, 0.72f, 6, -0.3f, 4.25f, 0.19f, 0.13f, 0.3f, t, 31u);
}

// ---------------------------------------------------------------------------------------------
// Theater (2x2): cavea towards -z, stage building at the front (+z)

static void theater(mesh *m, unsigned int seed)
{
    oval o = { 1.0f, 1.34f, 0.9f, 1.2f };
    color_t wall = PATTERN_COLOR(PATTERN_STONE, color_vary(0xc4b69c, seed, 0.02f));
    color_t marble = MARBLE;
    const float a0 = (float) M_PI, a1 = (float) (2 * M_PI);
    const int segs = 10;
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.004f, color_vary(PAVING, seed, 0.04f));
    // steps of pale and dark stone round it
    for (int k = 0; k < 4; k++) {
        float r = 0.99f - 0.03f * k;
        color_t c = k & 1 ? 0x9a8a6c : 0xe4d8b8;
        for (int i = 0; i < 14; i++) {
            float b0 = a0 + (a1 - a0) * i / 14, b1 = a0 + (a1 - a0) * (i + 1) / 14;
            shape_sector_block(m, o.cx, 1.0f, 0.5f, r, b0, b1, 0, 0.012f + 0.01f * k, c, c);
        }
    }
    // the cavea is a half oval clipped to the footprint
    o.rz = 1.24f;
    float top = oval_arcades(m, o, a0, a1, segs, 1, 0.42f, 0.04f, wall, 1);
    oval_band(m, o, a0, a1, segs, 0, 0.02f, 0.01f, color_scale(wall, 0.8f));
    oval_ring_top(m, o, -0.06f, 0.012f, a0, a1, segs, top + 0.012f, 0xf0e4c4);
    oval_band(m, o, a0, a1, segs, top - 0.03f, 0.04f, 0.012f, 0xf0e4c4);
    // seats from the orchestra up to the rim
    float orx = 0.32f, orz = 0.36f;
    int rows = 7;
    float y0 = 0.06f, y1 = top - 0.01f;
    oval_seats(m, o, orx, orz, o.rx - 0.05f, o.rz - 0.05f, y0, y1, rows, a0, a1, segs, 0x77767a, seed);
    // orchestra floor and the low wall around it
    oval_floor(m, (oval) { o.cx, o.cz, orx, orz }, a0, a1, segs, 0.01f, MARBLE_SHADE);
    mesh_flat(m, 0.14f, o.cz, 1.86f, o.cz + 0.06f, 0.01f, MARBLE_SHADE);
    oval_inner_wall(m, (oval) { o.cx, o.cz, orx, orz }, a0, a1, segs, 0.0f, y0, 0.0f, marble);
    // closing walls at the ends of the cavea (analemmata)
    for (int side = 0; side < 2; side++) {
        float sx = side ? 1 : -1;
        vec3 out = v3(o.cx + sx * 0.6f, 0.2f, o.cz + 1);
        for (int k = 0; k < rows; k++) {
            float f0 = (float) k / rows, f1 = (float) (k + 1) / rows;
            float xa = o.cx + sx * (orx + (o.rx - 0.05f - orx) * f0), xb = o.cx + sx * (orx + (o.rx - 0.05f - orx) * f1);
            float yb = y0 + (y1 - y0) * f1;
            mesh_quad_out(m, v3(xa, 0, o.cz), v3(xb, 0, o.cz), v3(xb, yb, o.cz), v3(xa, yb, o.cz), out, wall);
        }
        float xo0 = o.cx + sx * (o.rx - 0.05f), xo1 = o.cx + sx * o.rx;
        mesh_quad_out(m, v3(xo0, 0, o.cz), v3(xo1, 0, o.cz), v3(xo1, top, o.cz), v3(xo0, top, o.cz), out, wall);
        // entrance passages (parodoi) under vaults
        door(m, o.cx + sx * 0.62f, o.cz, 0.0f, 0.1f, 0.14f, FACE_SOUTH, wall, ARCH_DARK);
    }
    int old = mesh_set_detail(m, 1);
    for (int k = 0; k < 5; k++) {
        float a = a0 + (a1 - a0) * (k + 0.5f) / 5;
        vec3 p0 = oval_pt((oval) { o.cx, o.cz, orx + 0.03f, orz + 0.03f }, a, 0, y0 + 0.01f);
        vec3 p1 = oval_pt((oval) { o.cx, o.cz, o.rx - 0.07f, o.rz - 0.07f }, a, 0, y1 + 0.004f);
        beam(m, p0, p1, 0.014f, color_scale(SEATS, 0.72f));
    }
    mesh_set_detail(m, old);
    // stage (pulpitum) with a wooden floor and niches on its front
    float sz0 = o.cz + 0.06f, sz1 = 1.5f, sh = 0.09f;
    mesh_box(m, 0.18f, 0, sz0, 1.82f, sh, sz1, marble, color_vary(0xd08a3a, seed, 0.05f));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float x = 0.35f + i * 0.325f;
        mesh_quad(m, v3(x - 0.04f, 0.015f, sz0 - 0.003f), v3(x + 0.04f, 0.015f, sz0 - 0.003f),
            v3(x + 0.04f, 0.07f, sz0 - 0.003f), v3(x - 0.04f, 0.07f, sz0 - 0.003f), color_scale(marble, 0.7f));
    }
    mesh_set_detail(m, old);
    // scaenae frons: the stage wall in steps, higher towards the middle, with a tower at each end
    const float fz = 1.56f, bz1 = 1.9f, lv1 = sh + 0.4f;
    color_t frons = PATTERN_COLOR(PATTERN_STONE, color_vary(0xc8baa0, seed, 0.02f));
    color_t shaft = color_vary(0xb0906c, seed + 2, 0.03f), cap = color_vary(0xe8e0cc, seed + 4, 0.02f), dim = color_scale(frons, 0.8f);
    mesh_box(m, 0.3f, 0, fz, 1.7f, 0.9f, bz1, frons, cap);
    mesh_box(m, 0.5f, 0.9f, fz + 0.04f, 1.5f, 1.06f, bz1, frons, cap);
    mesh_box(m, 0.28f, 0.9f, fz - 0.02f, 1.72f, 0.93f, bz1 + 0.02f, dim, cap);
    // its doors and the red hangings between the columns of the upper floor
    door(m, 1.0f, fz, sh, 0.16f, 0.28f, FACE_NORTH, cap, ARCH_DARK);
    door(m, 0.6f, fz, sh, 0.1f, 0.2f, FACE_NORTH, cap, ARCH_DARK);
    door(m, 1.4f, fz, sh, 0.1f, 0.2f, FACE_NORTH, cap, ARCH_DARK);
    static const float HX[4] = { 0.5f, 0.84f, 1.16f, 1.5f };
    for (int i = 0; i < 4; i++) {
        wall_quad(m, HX[i], fz, FACE_NORTH, -0.075f, 0.075f, lv1 + 0.06f, 0.9f, 0.006f, 0x241a16);
        wall_box(m, HX[i], fz, FACE_NORTH, -0.055f, 0.055f, lv1 + 0.12f + 0.04f * (i & 1), 0.88f, 0.01f, 0.025f, 0xb8241a, 0xb8241a);
    }
    // two floors of columns in pairs, with a ledge over each
    static const float CXS[6] = { 0.42f, 0.7f, 0.92f, 1.08f, 1.3f, 1.58f };
    for (int i = 0; i < 6; i++) {
        float z = fz - 0.07f;
        mesh_box_c(m, CXS[i], z, 0.035f, 0.035f, sh, sh + 0.05f, cap, cap);
        column(m, CXS[i], z, sh + 0.05f, lv1, 0.024f, COL_CORINTHIAN, shaft);
        column(m, CXS[i], z, lv1 + 0.05f, 0.92f, 0.022f, COL_CORINTHIAN, shaft);
    }
    mesh_box(m, 0.34f, lv1, fz - 0.12f, 1.66f, lv1 + 0.05f, fz, dim, cap);
    mesh_box(m, 0.34f, 0.92f, fz - 0.11f, 1.66f, 0.97f, fz + 0.04f, dim, cap);
    // the middle stands out: its own roof slab on four taller columns, a crest with statues behind it
    mesh_box(m, 0.62f, 1.06f, fz - 0.18f, 1.38f, 1.12f, fz + 0.12f, dim, cap);
    for (int i = 0; i < 4; i++) {
        column(m, 0.67f + 0.22f * i, fz - 0.14f, 0.97f - 0.4f * (i == 0 || i == 3), 1.06f, 0.024f, COL_CORINTHIAN, shaft);
    }
    mesh_box(m, 0.7f, 1.06f, fz + 0.12f, 1.3f, 1.2f, bz1 - 0.02f, frons, cap);
    mesh_box(m, 0.86f, 1.2f, fz + 0.15f, 1.14f, 1.27f, bz1 - 0.05f, dim, cap);
    statue_figure(m, 1.0f, fz + 0.22f, 1.27f, 0.7f, marble);
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 2; i++) {
        statue_figure(m, i ? 1.44f : 0.56f, fz + 0.18f, 1.06f, 0.55f, marble);
        // volutes that lead up to the crest: a scroll seen from the front
        for (int k = 0; k < 9; k++) {
            float a = 0.5f * PI_F + 0.62f * k, r = 0.07f - 0.006f * k, sx = i ? 1 : -1;
            float a1 = a + 0.62f, r1 = r - 0.006f;
            beam_caps(m, v3(1.0f + sx * (0.36f + r * cosf(a)), 1.13f + r * sinf(a), fz + 0.2f),
                v3(1.0f + sx * (0.36f + r1 * cosf(a1)), 1.13f + r1 * sinf(a1), fz + 0.2f), 0.018f, cap, 0);
        }
    }
    // the curtain in the middle
    wall_box(m, 1.0f, fz, FACE_NORTH, -0.1f, 0.1f, sh, sh + 0.3f, 0.02f, 0.035f, 0xe87a1c, 0xe87a1c);
    mesh_set_detail(m, old);
    for (int side = 0; side < 2; side++) {
        // the towers: columns at their corners, a cornice, a statue
        float x0 = side ? 1.62f : 0.1f, x1 = x0 + 0.28f, z0 = fz - 0.1f;
        mesh_box(m, x0 + 0.03f, 0, z0 + 0.03f, x1 - 0.03f, 1.0f, bz1, frons, frons);
        mesh_box(m, x0, 0, z0, x1, 0.08f, bz1 + 0.02f, dim, cap);
        mesh_box(m, x0, 0.5f, z0, x1, 0.55f, bz1 + 0.02f, dim, cap);
        mesh_box(m, x0 - 0.01f, 0.98f, z0 - 0.01f, x1 + 0.01f, 1.04f, bz1 + 0.03f, dim, cap);
        for (int i = 0; i < 4; i++) {
            float x = i & 1 ? x1 - 0.03f : x0 + 0.03f, z = i & 2 ? bz1 - 0.01f : z0 + 0.03f;
            column(m, x, z, 0.08f, 0.5f, 0.022f, COL_CORINTHIAN, shaft);
            column(m, x, z, 0.55f, 0.98f, 0.022f, COL_CORINTHIAN, shaft);
        }
        statue_figure(m, (x0 + x1) / 2, (z0 + bz1) / 2, 1.04f, 0.75f, marble);
    }
    // the plain outer side
    for (int i = 0; i < 4; i++) {
        float x = 0.5f + i * 0.333f;
        if (i == 1 || i == 2) {
            door(m, x, bz1, 0, 0.11f, 0.24f, FACE_SOUTH, cap, ARCH_DARK);
        } else {
            window(m, x, bz1, 0.12f, 0.07f, 0.14f, FACE_SOUTH, cap);
        }
        window(m, x, bz1, 0.58f, 0.07f, 0.16f, FACE_SOUTH, cap);
    }
    mesh_box(m, 0.38f, 0.46f, bz1, 1.62f, 0.5f, bz1 + 0.02f, dim, cap);
    flag_pole(m, 0.46f, bz1 + 0.03f, 0, 0.6f, RED_CLOTH);
    flag_pole(m, 1.54f, bz1 + 0.03f, 0, 0.6f, 0x3e6fa8);
}

/** An actor in an orange robe declaims, bows and turns before the people on the seats */
static void theater_moving(mesh *m, float t)
{
    // stand, reach out, both arms wide, hand on the heart, bow, deep bow, up again, turn
    static const vec3 RIGHT[8] = { { 0.08f, 0.5f, 0.18f }, { 0.24f, 0.86f, 0.2f }, { 0.12f, 0.88f, 0.28f }, { 0.12f, 0.7f, 0.02f },
        { 0.14f, 0.62f, 0.02f }, { 0.12f, 0.64f, 0.04f }, { 0.1f, 1.02f, 0.18f }, { 0.2f, 0.7f, 0.22f } };
    static const vec3 LEFT[8] = { { 0.08f, 0.5f, -0.18f }, { 0.04f, 0.52f, -0.18f }, { 0.12f, 0.88f, -0.28f }, { 0.06f, 0.5f, -0.18f },
        { -0.02f, 0.56f, -0.24f }, { -0.1f, 0.6f, -0.26f }, { 0.08f, 0.6f, -0.2f }, { 0.22f, 0.8f, -0.2f } };
    static const float BOW[8] = { 0, 0.1f, -0.08f, 0.05f, 0.7f, 1.0f, -0.05f, 0 };
    static const float TURN[8] = { 0, 0.5f, 0, -0.5f, 0, 0, 0.35f, -0.35f };
    static const float WALK[8] = { 0, 0.1f, 0.05f, -0.08f, 0, 0, 0.04f, -0.05f };
    person p = person_living(PERSON_ROBE, HEAD_CURLS, 0xf08018);
    p.mantle = 0xf8d060;
    p.trim = 0xc03020;
    p.wreath = 1;
    p.hand_r = person_key(RIGHT, 8, t);
    p.hand_l = person_key(LEFT, 8, t);
    p.bend = person_key1(BOW, 8, t);
    p.twist = 0.3f * person_key1(TURN, 8, t);
    person_build(m, 1.0f + person_key1(WALK, 8, t), 0.092f, 1.4f, 0.36f, PI_F + person_key1(TURN, 8, t), &p);
    // the chorus listens at either side
    for (int k = 0; k < 2; k++) {
        person c = person_living(PERSON_TOGA, HEAD_BUN, k ? 0xe8d8b0 : 0xd8b060);
        c.mantle = k ? 0x9a5a7a : 0x5a7a9a;
        c.hand_r = v3(0.14f, 0.62f + 0.03f * models_swing(t + 0.3f * k), 0.04f);
        c.hand_l = v3(0.14f, 0.58f, -0.04f);
        person_build(m, k ? 1.42f : 0.58f, 0.092f, 1.44f, 0.31f, PI_F + (k ? 0.6f : -0.6f), &c);
    }
    // the people on the seats, which climb in an oval
    static const color_t CLOTH[6] = { 0xe8dcc0, 0xb84a34, 0xd8b040, 0x5a7aa8, 0xf0ece0, 0x7a9a5a };
    int n = 0;
    for (int k = 1; k < 7; k++) {
        float f = (k + 0.5f) / 7, rx = 0.32f + 0.53f * f, rz = 0.36f + 0.83f * f, y = 0.06f + 0.39f * (k + 1) / 7;
        int count = 5 + 2 * k;
        for (int i = 0; i < count; i++, n++) {
            if (rnd(19u, n) > 0.45f) {
                continue;
            }
            float a = PI_F * (1 + (i + 0.5f) / count);
            float cheer = rnd(23u, n) > 0.65f ? models_swing(t * 2 + rnd(29u, n)) * models_ease(t, 0.5f, 0.6f) : 0;
            person_spectator(m, 1.0f + rx * cosf(a), y, 1.34f + rz * sinf(a), 0.13f, atan2f(-cosf(a), -sinf(a)),
                CLOTH[(int) (rnd(31u, n) * 5.99f)], cheer);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Hippodrome (three parts of 5x5 along x; the first has the starting gates, the last the curve)

/** Straight stand along x from x0 to x1: seats rising away from the track, arcaded outer wall */
static void stand(mesh *m, float x0, float x1, int north, int bays, float h, color_t wall, unsigned int seed)
{
    float zt = north ? 0.9f : 4.1f;      // edge of the track
    float zo = north ? 0.08f : 4.92f;    // outer wall
    float d = north ? -1.0f : 1.0f;      // direction away from the track
    float k_h = h / 0.56f;               // the arcades grow with the stand
    // podium wall at the track
    float py = 0.1f;
    mesh_quad_out(m, v3(x0, 0, zt), v3(x1, 0, zt), v3(x1, py, zt), v3(x0, py, zt), v3((x0 + x1) / 2, py, zt + d),
        MARBLE_SHADE);
    // seats
    int rows = 6;
    float zs0 = zt + d * 0.04f, zs1 = zo - d * 0.05f;
    mesh_flat(m, x0, fminf(zt, zs0), x1, fmaxf(zt, zs0), py, MARBLE);
    for (int k = 0; k < rows; k++) {
        float f0 = (float) k / rows, f1 = (float) (k + 1) / rows;
        float za = zs0 + (zs1 - zs0) * f0, zb = zs0 + (zs1 - zs0) * f1;
        float ya = py + (h - 0.04f - py) * f0, yb = py + (h - 0.04f - py) * f1;
        color_t tread = color_vary(SEATS, seed + (unsigned int) k * 3u, 0.03f);
        mesh_quad_out(m, v3(x0, ya, za), v3(x1, ya, za), v3(x1, yb, za), v3(x0, yb, za), v3((x0 + x1) / 2, ya, za + d),
            color_scale(tread, 0.8f));
        mesh_flat(m, x0, fminf(za, zb), x1, fmaxf(za, zb), yb, tread);
    }
    // parapet at the top and the outer arcades
    mesh_quad_out(m, v3(x0, h - 0.04f, zs1), v3(x1, h - 0.04f, zs1), v3(x1, h + 0.04f, zs1), v3(x0, h + 0.04f, zs1),
        v3((x0 + x1) / 2, h, zs1 + d), color_scale(wall, 0.9f));
    mesh_flat(m, x0, fminf(zs1, zo), x1, fmaxf(zs1, zo), h + 0.04f, color_scale(wall, 1.05f));
    vec3 n = v3(0, 0, d);
    for (int i = 0; i < bays; i++) {
        float xa = x0 + (x1 - x0) * i / bays, xb = x0 + (x1 - x0) * (i + 1) / bays;
        vec3 p0 = v3(north ? xb : xa, 0, zo), p1 = v3(north ? xa : xb, 0, zo);
        bay(m, p0, p1, n, 0.02f, 0.27f * k_h, 0.58f, 0.5f, wall, ARCH_DARK);
        bay(m, p0, p1, n, 0.02f + 0.27f * k_h, 0.27f * k_h, 0.5f, 0.42f, wall, color_scale(ARCH_DARK, 1.4f));
        attic_bay(m, p0, p1, n, h, 0.04f, 0, wall);
        int old = mesh_set_detail(m, 1);
        beam(m, v3(xa, 0.02f, zo + d * 0.01f), v3(xa, h + 0.02f, zo + d * 0.01f), 0.014f, color_scale(wall, 0.95f));
        mesh_set_detail(m, old);
    }
    float ym = 0.02f + 0.27f * k_h;
    mesh_box(m, x0, ym - 0.025f, fminf(zo, zo + d * 0.018f), x1, ym, fmaxf(zo, zo + d * 0.018f), wall, wall);
    mesh_box(m, x0, 0, fminf(zo, zo + d * 0.014f), x1, 0.02f, fmaxf(zo, zo + d * 0.014f), color_scale(wall, 0.8f),
        color_scale(wall, 0.8f));
    mesh_box(m, x0, h + 0.01f, fminf(zo, zo + d * 0.02f), x1, h + 0.04f, fmaxf(zo, zo + d * 0.02f), wall, wall);
}

/** Closing wall at the end of a straight stand */
static void stand_end(mesh *m, float x, int north, int facing_plus_x, float h, color_t wall)
{
    float zt = north ? 0.9f : 4.1f, zo = north ? 0.08f : 4.92f;
    vec3 out = v3(facing_plus_x ? x + 1 : x - 1, 0.2f, (zt + zo) / 2);
    float z0 = fminf(zt, zo), z1 = fmaxf(zt, zo);
    mesh_quad_out(m, v3(x, 0, z0), v3(x, 0, z1), v3(x, h + 0.04f, z1), v3(x, h + 0.04f, z0), out, wall);
}

/** Turning post at the end of the spina, as the game draws it: a round white drum */
static void meta(mesh *m, float x, float z, float dir)
{
    float r[] = { 0.26f, 0.26f, 0.24f, 0.24f };
    float h[] = { 0, 0.04f, 0.05f, 0.2f };
    shape_lathe(m, x + dir * 0.05f, 0, z, r, h, 4, 12, MARBLE, 2);
}

/** Height of the curved end at angle b: the tall north stand comes down to the low south one */
static float curve_height(float b, float north_h, float south_h)
{
    float t = (b + PI_F / 2) / (PI_F * 0.5f);
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    t = t * t * (3 - 2 * t);
    return north_h + (south_h - north_h) * t;
}

/**
 * Curved end of the hippodrome (sphendone) round the oval c from angle a0 to a1, its height
 * following curve_height so that it meets both straight stands without a step.
 */
static void curve_stand(mesh *m, oval c, float a0, float a1, int segs, float north_h, float south_h, color_t wall,
    unsigned int seed)
{
    const float py = 0.1f, r_in = 1.64f, r_out = 2.37f;
    const int rows = 6;
    oval ring = { c.cx, c.cz, 0, 0 };
    for (int i = 0; i < segs; i++) {
        float b[2] = { a0 + (a1 - a0) * i / segs, a0 + (a1 - a0) * (i + 1) / segs };
        float h[2] = { curve_height(b[0], north_h, south_h), curve_height(b[1], north_h, south_h) };
        // seats
        for (int k = 0; k < rows; k++) {
            float f0 = (float) k / rows, f1 = (float) (k + 1) / rows;
            float ya[2], yb[2];
            for (int j = 0; j < 2; j++) {
                ya[j] = py + (h[j] - 0.04f - py) * f0;
                yb[j] = py + (h[j] - 0.04f - py) * f1;
            }
            color_t tread = color_vary(SEATS, seed + (unsigned int) k * 3u, 0.03f);
            ring.rx = ring.rz = r_in + (r_out - r_in) * f0;
            vec3 r0 = oval_pt(ring, b[0], 0, ya[0]), r1 = oval_pt(ring, b[1], 0, ya[1]);
            vec3 far = v3(c.cx + (r0.x - c.cx) * 3, ya[0], c.cz + (r0.z - c.cz) * 3);
            mesh_quad_out(m, r0, r1, v3(r1.x, yb[1], r1.z), v3(r0.x, yb[0], r0.z), far, color_scale(tread, 0.8f));
            ring.rx = ring.rz = r_in + (r_out - r_in) * f1;
            vec3 s0 = oval_pt(ring, b[0], 0, yb[0]), s1 = oval_pt(ring, b[1], 0, yb[1]);
            mesh_quad_out(m, v3(r0.x, yb[0], r0.z), v3(r1.x, yb[1], r1.z), s1, s0, v3(c.cx, yb[0] - 1, c.cz), tread);
        }
        // parapet behind the top row and the flat top of the outer wall
        ring.rx = ring.rz = r_out;
        vec3 q0 = oval_pt(ring, b[0], 0, 0), q1 = oval_pt(ring, b[1], 0, 0);
        mesh_quad_out(m, v3(q0.x, h[0] - 0.04f, q0.z), v3(q1.x, h[1] - 0.04f, q1.z), v3(q1.x, h[1] + 0.04f, q1.z),
            v3(q0.x, h[0] + 0.04f, q0.z), v3(c.cx + (q0.x - c.cx) * 3, h[0], c.cz + (q0.z - c.cz) * 3),
            color_scale(wall, 0.9f));
        vec3 o0 = oval_pt(c, b[0], 0, h[0] + 0.04f), o1 = oval_pt(c, b[1], 0, h[1] + 0.04f);
        mesh_quad_out(m, v3(q0.x, h[0] + 0.04f, q0.z), v3(q1.x, h[1] + 0.04f, q1.z), o1, o0,
            v3(c.cx, h[0] - 1, c.cz), color_scale(wall, 1.05f));
        // outer wall: two storeys of arcades scaled to the height here, a plain band up to the top
        vec3 p0 = oval_pt(c, b[0], 0, 0), p1 = oval_pt(c, b[1], 0, 0);
        vec3 n = seg_normal(p0, p1);
        float storey = 0.27f * (h[0] + h[1]) / 2 / 0.56f;
        for (int st = 0; st < 2; st++) {
            bay(m, p0, p1, n, 0.02f + storey * st, storey, st == 0 ? 0.58f : 0.52f, st == 0 ? 0.5f : 0.42f, wall,
                st == 0 ? ARCH_DARK : color_scale(ARCH_DARK, 1.4f));
        }
        float yt = 0.02f + storey * 2;
        vec3 in = v3(c.cx, yt, c.cz);
        mesh_quad_out(m, v3(p0.x, yt, p0.z), v3(p1.x, yt, p1.z), v3(p1.x, h[1] + 0.04f, p1.z),
            v3(p0.x, h[0] + 0.04f, p0.z), in, wall);
        int old = mesh_set_detail(m, 1);
        vec3 pl = oval_pt(c, b[0], 0.012f, 0);
        beam(m, v3(pl.x, 0.02f, pl.z), v3(pl.x, h[0] + 0.02f, pl.z), 0.016f, color_scale(wall, 0.95f));
        mesh_set_detail(m, old);
        oval_band(m, c, b[0], b[1], 1, 0.02f + storey - 0.025f, 0.025f, 0.018f, color_scale(wall, 1.03f));
    }
}

static void hippodrome(mesh *m, const building *b, unsigned int seed)
{
    int first = b->prev_part_building_id == 0;
    int last = b->next_part_building_id == 0;
    color_t wall = color_vary(SANDSTONE, seed, 0.02f);
    float x0 = first ? INSET : 0.0f;
    float curve = 2.5f; // the last part curves from here
    float sx1 = last ? curve : 5.0f;
    // track
    mesh_flat(m, x0, 0.9f, sx1, 4.1f, 0.008f, color_vary(SAND, seed, 0.03f));
    if (last) {
        oval t = { curve, 2.5f, 1.6f, 1.6f };
        oval_floor(m, t, (float) (-M_PI / 2), (float) (M_PI / 2), 12, 0.008f, color_vary(SAND, seed, 0.03f));
        mesh_flat(m, curve, INSET, 5 - INSET, 0.9f, 0.004f, color_vary(PAVING, seed, 0.04f));
        mesh_flat(m, curve, 4.1f, 5 - INSET, 5 - INSET, 0.004f, color_vary(PAVING, seed, 0.04f));
    }
    // straight stands
    float stx0 = first ? 0.55f : 0.0f;
    if (first) {
        mesh_flat(m, INSET, INSET, stx0, 0.9f, 0.004f, color_vary(PAVING, seed, 0.04f));
        mesh_flat(m, INSET, 4.1f, stx0, 5 - INSET, 0.004f, color_vary(PAVING, seed, 0.04f));
    }
    int bays = (int) ((sx1 - stx0) / 0.42f + 0.5f);
    // the game draws the north stand tall and the south one low
    const float north_h = 0.86f, south_h = 0.56f;
    stand(m, stx0, sx1, 1, bays, north_h, wall, seed);
    stand(m, stx0, sx1, 0, bays, south_h, wall, seed + 1);
    if (first) {
        stand_end(m, stx0, 1, 0, north_h, wall);
        stand_end(m, stx0, 0, 0, south_h, wall);
    }
    if (last) {
        // curved end (sphendone), coming down from the tall north stand to the low south one
        oval c = { curve, 2.5f, 2.42f, 2.42f };
        float a0 = (float) (-M_PI / 2), a1 = (float) (M_PI / 2);
        oval_inner_wall(m, (oval) { curve, 2.5f, 1.6f, 1.6f }, a0, a1, 16, 0.0f, 0.1f, 0.04f, MARBLE_SHADE);
        curve_stand(m, c, a0, a1, 16, north_h, south_h, wall, seed);
        // triumphal gate in the curve
        arena_gate(m, curve + 2.42f, 2.5f, FACE_EAST, 0.4f, 0.46f, 0.04f, color_scale(wall, 1.04f));
    }
    // starting gates (carceres) across the open end of the first part
    if (first) {
        float gx0 = INSET + 0.02f, gx1 = 0.5f, gh = 0.36f;
        mesh_box(m, gx0, 0, 0.9f, gx1 - 0.035f, gh, 4.1f, wall, color_scale(wall, 1.05f));
        mesh_box(m, gx1 - 0.035f, gh * 0.82f, 0.9f, gx1 + 0.003f, gh, 4.1f, wall, color_scale(wall, 1.05f));
        int n = 12;
        for (int i = 0; i < n; i++) {
            float za = 0.9f + 3.2f * i / n, zb = 0.9f + 3.2f * (i + 1) / n;
            bay(m, v3(gx1 + 0.003f, 0, zb), v3(gx1 + 0.003f, 0, za), v3(1, 0, 0), 0.0f, gh * 0.82f, 0.66f, 0.55f, wall,
                0x6a4a2a);
        }
        // towers at the ends and the magistrate's box over the middle
        // tall towers of rubble stone at the two corners, with two tiers of tiled roof and a pole
        color_t rubble = color_vary(0x9a9488, seed + 5, 0.03f);
        for (int side = 0; side < 2; side++) {
            float z0 = side ? 4.0f : 0.06f, z1 = side ? 4.94f : 1.0f;
            float tx0 = INSET, tx1 = INSET + 0.94f, th = 1.3f;
            mesh_box(m, tx0, 0, z0, tx1, th, z1, rubble, rubble);
            mesh_box(m, tx0 - 0.03f, th - 0.14f, z0 - 0.03f, tx1 + 0.03f, th - 0.1f, z1 + 0.03f, wall, wall);
            for (int k = 0; k < 2; k++) {
                window(m, tx1, (z0 + z1) / 2 + (k ? 0.2f : -0.2f), th - 0.36f, 0.08f, 0.16f, FACE_EAST, wall);
                window(m, (tx0 + tx1) / 2 + (k ? 0.2f : -0.2f), side ? z1 : z0, th - 0.36f, 0.08f, 0.16f,
                    side ? FACE_SOUTH : FACE_NORTH, wall);
            }
            shape_roof(m, tx0 - 0.1f, z0 - 0.1f, tx1 + 0.1f, z1 + 0.1f, th, 0.16f, SHAPE_ROOF_HIP, 0.0f,
                TERRACOTTA, wall);
            float cxm = (tx0 + tx1) / 2, czm = (z0 + z1) / 2;
            mesh_box(m, cxm - 0.25f, th + 0.1f, czm - 0.25f, cxm + 0.25f, th + 0.3f, czm + 0.25f, wall, wall);
            shape_roof(m, cxm - 0.32f, czm - 0.32f, cxm + 0.32f, czm + 0.32f, th + 0.3f, 0.16f, SHAPE_ROOF_HIP, 0.0f,
                TERRACOTTA, wall);
            beam(m, v3(cxm, th + 0.46f, czm), v3(cxm, th + 0.95f, czm), 0.012f, 0xe8e4dc);
        }
        mesh_box(m, gx0 + 0.04f, gh, 2.2f, gx1 + 0.02f, gh + 0.2f, 2.8f, color_scale(wall, 1.03f), wall);
        shape_roof(m, gx0 + 0.04f, 2.2f, gx1 + 0.02f, 2.8f, gh + 0.2f, 0.1f, SHAPE_ROOF_GABLE_Z, 0.03f, TERRACOTTA,
            wall);
        colonnade(m, gx1 + 0.04f, 2.24f, gx1 + 0.04f, 2.76f, 4, gh, gh + 0.2f, 0.012f, COL_TUSCAN, MARBLE);
        mesh_box(m, gx1, gh - 0.01f, 2.2f, gx1 + 0.07f, gh + 0.012f, 2.8f, MARBLE_SHADE, MARBLE);
        int old = mesh_set_detail(m, 1);
        mesh_box(m, gx1 + 0.02f, gh + 0.012f, 2.25f, gx1 + 0.07f, gh + 0.06f, 2.75f, RED_CLOTH, RED_CLOTH);
        mesh_set_detail(m, old);
        box_windows(m, gx0, 0.9f, gx1, 4.1f, 0.12f, 0.06f, 0.12f, 0.4f, FACES_WEST, wall);
    }
    // spina: as the game draws it, two long white blocks with a short one between them
    float off = first ? 0.0f : (last ? 10.0f : 5.0f);
    float spina_end = 10.0f + curve - 0.25f;
    const float runs[3][2] = { { 1.75f, 6.9f }, { 7.15f, 8.35f }, { 8.6f, 0.0f } };
    for (int r = 0; r < 3; r++) {
        float a = runs[r][0] - off, b = (r == 2 ? spina_end : runs[r][1]) - off;
        if (a < 0.0f) a = 0.0f;
        if (b > 5.0f) b = 5.0f;
        if (b - a < 0.02f) continue;
        mesh_box(m, a, 0, 2.3f, b, 0.07f, 2.7f, MARBLE_SHADE, MARBLE);
        mesh_box(m, a + (a > 0.0f ? 0.03f : 0.0f), 0.07f, 2.33f, b - (b < 5.0f ? 0.03f : 0.0f), 0.24f, 2.67f,
            MARBLE_SHADE, MARBLE);
    }
    if (first) {
        meta(m, 1.45f, 2.5f, -1);
        // the emperor's box near the gates, high on the north stand
        float px = 3.3f;
        mesh_box(m, px - 0.4f, 0.1f, 0.3f, px + 0.4f, 0.62f, 0.96f, MARBLE, MARBLE);
        colonnade(m, px - 0.36f, 0.94f, px + 0.36f, 0.94f, 5, 0.62f, 0.92f, 0.022f, COL_TUSCAN, MARBLE);
        shape_roof(m, px - 0.46f, 0.26f, px + 0.46f, 1.02f, 0.92f, 0.2f, SHAPE_ROOF_HIP, 0.0f, TERRACOTTA, MARBLE);
        int old = mesh_set_detail(m, 1);
        mesh_box(m, px - 0.34f, 0.62f, 0.88f, px + 0.34f, 0.68f, 0.96f, RED_CLOTH, RED_CLOTH);
        mesh_set_detail(m, old);
    }
    if (last) {
        meta(m, curve - 0.05f, 2.5f, 1);
    }
    if (!first && !last) {
        // the judges' booth with a tiled roof by the south stand
        colonnade(m, 2.8f, 3.8f, 3.3f, 3.8f, 2, 0.0f, 0.3f, 0.02f, COL_TUSCAN, MARBLE);
        mesh_box(m, 2.8f, 0, 3.98f, 3.3f, 0.3f, 4.08f, wall, wall);
        shape_roof(m, 2.74f, 3.74f, 3.36f, 4.1f, 0.3f, 0.12f, SHAPE_ROOF_GABLE_X, 0.02f, TERRACOTTA, MARBLE);
    }
}

/** The people on the stands of one part during a race; a wave of raised arms runs along them */
static void hippodrome_moving(mesh *m, int part, float t)
{
    static const color_t CLOTH[8] = { 0xe8dcc0, 0xb84a34, 0xd8b040, 0x4a78b0, 0xf0ece0, 0x3a8a4a, 0xc89050, 0xd84a3a };
    const float x0 = part == 0 ? 0.65f : 0.0f, x1 = part == 2 ? 2.5f : 5.0f;
    int n = part * 1000;
    for (int side = 0; side < 2; side++) {
        const float h = side ? 0.86f : 0.56f; // the north stand is the high one
        for (int k = 0; k < 6; k++) {
            float f = (k + 0.5f) / 6, z = side ? 0.86f - 0.73f * f : 4.14f + 0.73f * f;
            float y = 0.1f + (h - 0.14f) * (k + 1) / 6;
            int count = (int) ((x1 - x0) / 0.19f);
            for (int i = 0; i < count; i++, n++) {
                float x = x0 + (x1 - x0) * (i + 0.5f + 0.4f * (rnd(41u, n) - 0.5f)) / count;
                if (rnd(43u, n) > 0.42f || (side && part == 0 && x > 2.8f && x < 3.8f)) {
                    continue; // the emperor's box is there
                }
                float wave = models_swing(t + x * 0.4f);
                person_spectator(m, x, y, z, 0.15f, side ? 0 : PI_F, CLOTH[(int) (rnd(47u, n) * 7.99f)],
                    rnd(53u, n) > 0.4f ? wave * wave : 0);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Schools and workshops of the performers

/**
 * A lion of length s from nose to rump, heading like a person (0 = +z). step is the phase of its walk
 * (radians); lying: at rest with its paws before it.
 */
static void lion(mesh *m, float x, float y, float z, float s, float heading, float step, int lying)
{
#define LP(fw, up, sd) person_point(x, y, z, s, heading, v3(fw, up, sd))
    const float hip = lying ? 0.17f : 0.36f, bob = lying ? 0 : 0.008f * sinf(2 * step);
    color_t dark = color_scale(LION, 0.82f);
    const vec3 body[6] = { LP(-0.36f, hip, 0), LP(-0.28f, hip + 0.02f, 0), LP(-0.08f, hip - 0.01f + bob, 0), LP(0.12f, hip + bob, 0),
        LP(0.24f, hip + 0.03f + bob, 0), LP(0.34f, hip + 0.09f + bob, 0) };
    const float br[6] = { s * 0.04f, s * 0.1f, s * 0.09f, s * 0.115f, s * 0.115f, s * 0.07f };
    person_tube(m, body, br, 6, 9, LION);
    // mane, head, muzzle, ears
    const vec3 neck[4] = { LP(0.19f, hip + 0.04f + bob, 0), LP(0.27f, hip + 0.09f + bob, 0), LP(0.35f, hip + 0.14f + bob, 0),
        LP(0.4f, hip + 0.16f + bob, 0) };
    const float nr[4] = { s * 0.1f, s * 0.16f, s * 0.15f, s * 0.07f };
    person_tube(m, neck, nr, 4, 10, MANE);
    const vec3 face[4] = { LP(0.37f, hip + 0.16f + bob, 0), LP(0.42f, hip + 0.16f + bob, 0), LP(0.48f, hip + 0.13f + bob, 0),
        LP(0.52f, hip + 0.12f + bob, 0) };
    const float fr[4] = { s * 0.075f, s * 0.075f, s * 0.048f, s * 0.03f };
    person_tube(m, face, fr, 4, 8, LION);
    int old = mesh_set_detail(m, 1);
    person_ball(m, LP(0.535f, hip + 0.13f + bob, 0), s * 0.017f, s * 0.015f, s * 0.02f, 6, 3, 0x3a241a, 0x3a241a);
    for (int k = -1; k <= 1; k += 2) {
        person_ball(m, LP(0.36f, hip + 0.27f + bob, k * 0.07f), s * 0.024f, s * 0.026f, s * 0.018f, 6, 3, LION, dark);
        person_ball(m, LP(0.468f, hip + 0.175f + bob, k * 0.04f), s * 0.011f, s * 0.011f, s * 0.011f, 5, 3, 0x2a1c14, 0x2a1c14);
    }
    mesh_set_detail(m, old);
    for (int k = 0; k < 4; k++) {
        int front = k & 2;
        float sd = (k & 1) ? 0.06f : -0.06f, fw = front ? 0.2f : -0.27f;
        // legs across from each other move together
        float a = step + ((k == 1 || k == 2) ? PI_F : 0);
        float swing = lying ? 0 : 0.13f * sinf(a), lift = lying ? 0 : 0.05f * fmaxf(0, cosf(a));
        vec3 foot = lying ? LP(fw + (front ? 0.24f : 0.16f), 0.03f, sd * 1.3f) : LP(fw + swing, 0.03f + lift, sd);
        vec3 knee = lying ? LP(fw + (front ? 0.02f : 0.1f), front ? 0.05f : 0.16f, sd * 1.5f)
            : LP(fw + swing * 0.4f + (front ? 0.02f : -0.045f), 0.18f + lift * 0.6f, sd);
        const vec3 leg[3] = { LP(fw, hip - 0.02f, sd), knee, foot };
        const float lr[3] = { s * 0.055f, s * 0.036f, s * 0.026f };
        person_tube(m, leg, lr, 3, 6, LION);
        old = mesh_set_detail(m, 1);
        vec3 paw = v3_add(foot, v3_sub(LP(0.02f, -0.012f, 0), LP(0, 0, 0)));
        person_ball(m, paw, s * 0.036f, s * 0.02f, s * 0.036f, 6, 3, LION, dark);
        mesh_set_detail(m, old);
    }
    float wag = 0.05f * sinf(step * 0.5f);
    const vec3 tail[4] = { LP(-0.36f, hip + 0.03f, 0), LP(-0.44f, hip - 0.05f, wag * 0.4f), LP(-0.5f, hip - 0.16f, wag),
        LP(-0.58f, hip - 0.18f + (lying ? 0.05f : 0), wag * 1.8f) };
    const float tr[4] = { s * 0.02f, s * 0.014f, s * 0.012f, s * 0.012f };
    person_tube(m, tail, tr, 4, 5, LION);
    person_ball(m, tail[3], s * 0.03f, s * 0.024f, s * 0.03f, 6, 3, MANE, MANE);
#undef LP
}

// How deep the lions' pit is, the thickness of the cage's floor and roof, and the cage in the pit
#define PIT_DEPTH 0.66f
#define CAGE_SLAB 0.06f
#define CAGE_X0 1.14f
#define CAGE_X1 1.94f
#define CAGE_Z0 1.2f
#define CAGE_Z1 1.74f
#define CAGE_TOP (-0.18f)
#define CAGE_BAR 0x355a78

// the block the crane's ropes run through
static const vec3 LION_BLOCK = { 1.4f, 1.5f, 1.84f };

/** Wall of rough-hewn blocks from a to b (its upper edge), down to `floor`; it is seen from the side of `front` */
static void rough_wall(mesh *m, vec3 a, vec3 b, float floor, vec3 front, int rows, color_t c, unsigned int seed)
{
    vec3 along = v3_sub(b, a);
    float len = v3_length(along);
    along = v3_scale(along, 1 / len);
    vec3 out = v3(-along.z, 0, along.x);
    if (v3_dot(out, v3_sub(front, a)) < 0) {
        out = v3_scale(out, -1);
    }
    float height = (a.y - floor) / rows;
    // joints
    mesh_quad_out(m, v3(a.x, floor, a.z), v3(b.x, floor, b.z), b, a, v3_sub(v3_lerp(a, b, 0.5f), out), color_scale(c, 0.45f));
#define P(s, y, d) v3(a.x + along.x * (s) + out.x * (d), (y), a.z + along.z * (s) + out.z * (d))
    for (int row = 0; row < rows; row++) {
        float y0 = floor + height * row + 0.006f, y1 = y0 + height - 0.012f, s = 0;
        for (int i = 0; s < len - 0.01f; i++) {
            unsigned int own = seed + (unsigned int) (row * 41 + i);
            float w = 0.15f + 0.16f * rnd(own, 1);
            if (i == 0 && (row & 1)) {
                w *= 0.6f;
            }
            if (s + w > len - 0.1f) {
                w = len - s;
            }
            float s0 = s + 0.006f, s1 = s + w - 0.006f, d = 0.025f + 0.03f * rnd(own, 2), bevel = 0.018f;
            color_t col = PATTERN_COLOR(PATTERN_ROCK, color_scale(color_vary(c, own, 0.05f), 0.8f + 0.36f * rnd(own, 3)));
            vec3 in = P((s0 + s1) / 2, (y0 + y1) / 2, -0.2f);
            // the face, a little askew, and its worn edges
            vec3 f0 = P(s0 + bevel, y0 + bevel, d), f1 = P(s1 - bevel, y0 + bevel, d + 0.012f * rnd(own, 4));
            vec3 f2 = P(s1 - bevel, y1 - bevel, d), f3 = P(s0 + bevel, y1 - bevel, d + 0.012f * rnd(own, 5));
            vec3 e0 = P(s0, y0, 0.004f), e1 = P(s1, y0, 0.004f), e2 = P(s1, y1, 0.004f), e3 = P(s0, y1, 0.004f);
            mesh_quad_out(m, f0, f1, f2, f3, in, col);
            mesh_quad_out(m, e0, e1, f1, f0, in, color_scale(col, 0.7f));
            mesh_quad_out(m, e1, e2, f2, f1, in, color_scale(col, 0.88f));
            mesh_quad_out(m, e3, e2, f2, f3, in, color_scale(col, 1.12f));
            mesh_quad_out(m, e0, e3, f3, f0, in, color_scale(col, 0.88f));
            s += w;
        }
    }
#undef P
}

/** Stout round bars of a cage from (x0, z0) to (x1, z1); they stick out of its floor and its roof */
static void cage_bars(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, int count)
{
    for (int i = 0; i < count; i++) {
        float t = (float) i / (count - 1), x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t;
        mesh_cylinder(m, x, z, 0.014f, y0, y1, 6, CAGE_BAR, color_scale(CAGE_BAR, 1.2f));
    }
}

/** Slab of timbers side by side, held by two beams across: floor or roof of the cage */
static void cage_slab(mesh *m, float y, color_t c, unsigned int seed)
{
    const float x0 = CAGE_X0 - 0.05f, x1 = CAGE_X1 + 0.05f, z0 = CAGE_Z0 - 0.05f, z1 = CAGE_Z1 + 0.05f;
    for (int i = 0; i < 8; i++) {
        float a = x0 + (x1 - x0) * i / 8, b = x0 + (x1 - x0) * (i + 1) / 8;
        color_t own = color_scale(c, 0.86f + 0.24f * rnd(seed, i));
        mesh_box(m, a + 0.004f, y + 0.012f, z0 + 0.02f, b - 0.004f, y + CAGE_SLAB, z1 - 0.02f, color_scale(own, 0.85f), own);
    }
    for (int i = 0; i < 2; i++) {
        float z = i ? z1 - 0.045f : z0 + 0.045f;
        mesh_box(m, x0 - 0.02f, y, z - 0.045f, x1 + 0.02f, y + CAGE_SLAB + 0.015f, z + 0.045f, color_scale(c, 0.8f), c);
    }
}

/** Short stone post with a white cap */
static void rope_post(mesh *m, float x, float z)
{
    mesh_box_c(m, x, z, 0.033f, 0.033f, 0, 0.2f, 0x77746a, 0x77746a);
    mesh_box_c(m, x, z, 0.044f, 0.044f, 0.2f, 0.225f, 0xe9e5d8, 0xf6f3ea);
    mesh_cone(m, x, z, 0.044f, 0.225f, 0.26f, 6, 0xf6f3ea);
}

/** Two ropes that sag a little between two posts */
static void post_ropes(mesh *m, const float *a, const float *b)
{
    for (int k = 0; k < 2; k++) {
        float y = k ? 0.17f : 0.09f, sag = 0.02f;
        vec3 last = v3(a[0], y, a[1]);
        for (int i = 1; i <= 4; i++) {
            float t = i / 4.0f;
            vec3 p = v3(a[0] + (b[0] - a[0]) * t, y - sag * 4 * t * (1 - t), a[1] + (b[1] - a[1]) * t);
            beam(m, last, p, 0.007f, 0x23594a);
            last = p;
        }
    }
}

/**
 * Lion house as the game draws it: a deep pit with walls of rough stone sunk into the plot, yellow sand on its
 * floor, a cage of stout blue bars between two slabs of timber in it. The keeper's narrow yellow house stands on the edge at the
 * back, a great timber crane on a white base at the west corner: a tapering tower weighed down with a
 * boulder, a round turning head, a jib stayed with ropes. Stone posts with ropes keep people from falling in.
 */
static void lion_house(mesh *m, unsigned int seed)
{
    color_t rock = color_vary(0xaea698, seed, 0.03f);
    color_t gravel = PATTERN_COLOR(PATTERN_ROCK, color_vary(0xb3a596, seed + 1, 0.03f));
    color_t coping = color_vary(0xe6e0cf, seed + 2, 0.02f);
    color_t sand = PATTERN_COLOR(PATTERN_SAND, color_vary(0xfabd60, seed + 3, 0.03f));
    color_t yellow = PATTERN_COLOR(PATTERN_PLASTER, color_vary(0xe6dc8e, seed + 4, 0.03f));
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(0xcc6034, seed + 5, 0.04f));
    color_t timber = PATTERN_COLOR(PATTERN_WOOD, color_vary(0x9c5c1e, seed + 6, 0.05f));
    color_t dark = color_scale(timber, 0.8f);
    color_t plank = PATTERN_COLOR(PATTERN_WOOD, color_vary(0xe8bd84, seed + 7, 0.04f));
    const float g = 0;

    // the edge of the pit, clockwise from the corner by the keeper's house
    enum { EDGE = 16 };
    static const float RIM[EDGE][2] = { { 0.15f, 1.46f }, { 0.47f, 1.46f }, { 0.58f, 1.17f }, { 0.82f, 1.12f }, { 0.78f, 0.44f },
        { 0.98f, 0.23f }, { 1.36f, 0.13f }, { 2.42f, 0.1f }, { 2.87f, 0.55f }, { 2.87f, 1.5f }, { 2.87f, 2.44f },
        { 2.56f, 2.86f }, { 1.8f, 2.87f }, { 1.1f, 2.87f }, { 0.86f, 2.17f }, { 0.15f, 2.15f } };
    // the ground round it, as fans of triangles: each a corner of the plot and the edge it sees
    static const struct {
        float x, z;
        int count;
        float p[7][2];
    } GROUND[9] = {
        { 0, 0, 5, { { 0.58f, 0 }, { 0.58f, 1.17f }, { 0.47f, 1.46f }, { 0.15f, 1.46f }, { 0, 1.46f } } },
        { 0.58f, 0, 5, { { 0.98f, 0 }, { 0.98f, 0.23f }, { 0.78f, 0.44f }, { 0.82f, 1.12f }, { 0.58f, 1.17f } } },
        { 0.98f, 0, 4, { { 2.42f, 0 }, { 2.42f, 0.1f }, { 1.36f, 0.13f }, { 0.98f, 0.23f } } },
        { 3, 0, 4, { { 3, 0.55f }, { 2.87f, 0.55f }, { 2.42f, 0.1f }, { 2.42f, 0 } } },
        { 3, 0.55f, 3, { { 3, 2.44f }, { 2.87f, 2.44f }, { 2.87f, 0.55f } } },
        { 3, 3, 4, { { 2.56f, 3 }, { 2.56f, 2.86f }, { 2.87f, 2.44f }, { 3, 2.44f } } },
        { 1.1f, 3, 4, { { 1.1f, 2.87f }, { 1.8f, 2.87f }, { 2.56f, 2.86f }, { 2.56f, 3 } } },
        { 0, 3, 5, { { 0, 2.15f }, { 0.15f, 2.15f }, { 0.86f, 2.17f }, { 1.1f, 2.87f }, { 1.1f, 3 } } },
        { 0, 1.46f, 3, { { 0.15f, 1.46f }, { 0.15f, 2.15f }, { 0, 2.15f } } },
    };
    for (int i = 0; i < 9; i++) {
        for (int k = 0; k + 1 < GROUND[i].count; k++) {
            const float *p = GROUND[i].p[k], *q = GROUND[i].p[k + 1];
            mesh_tri_out(m, v3(GROUND[i].x, g, GROUND[i].z), v3(p[0], g, p[1]), v3(q[0], g, q[1]), v3(1.5f, -1, 1.5f), gravel);
        }
    }
    // small squares: from far away shadows are looked up at the corners only
    for (int i = 0; i < 14; i++) {
        for (int k = 0; k < 14; k++) {
            float x = 0.12f + 0.2f * i, z = 0.08f + 0.2f * k;
            if (x < 0.65f && (z < 1.2f || z > 2.15f)) {
                continue; // under the ground
            }
            mesh_flat(m, x, z, x + 0.2f, z + 0.2f, -PIT_DEPTH, sand);
        }
    }
    const vec3 middle = v3(1.6f, 0, 1.65f);
    for (int i = 0; i < EDGE; i++) {
        const float *p = RIM[i], *q = RIM[(i + 1) % EDGE];
        vec3 a = v3(p[0], 0, p[1]), b = v3(q[0], 0, q[1]);
        rough_wall(m, a, b, -PIT_DEPTH, middle, 3, rock, seed + 100u * (unsigned int) i);
        // pale slabs along the edge
        float len = v3_length(v3_sub(b, a));
        int slabs = (int) (len / 0.24f) + 1;
        for (int k = 0; k < slabs; k++) {
            vec3 s0 = v3_lerp(a, b, (k + 0.03f) / slabs), s1 = v3_lerp(a, b, (k + 0.97f) / slabs);
            float y = 0.004f + 0.012f * rnd(seed + (unsigned int) i, k);
            s0.y = s1.y = y;
            beam(m, s0, s1, 0.042f, PATTERN_COLOR(PATTERN_ROCK, color_scale(coping, 0.9f + 0.16f * rnd(seed + 7u * (unsigned int) i, k))));
        }
    }
    // stones and bones on the sand
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 26; i++) {
        float x = 1.0f + 1.75f * rnd(seed + 40, i), z = 0.35f + 2.3f * rnd(seed + 41, i), r = 0.01f + 0.016f * rnd(seed + 42, i);
        mesh_blob(m, x, -PIT_DEPTH, z, r, r * 0.8f, r, color_scale(rock, 0.7f + 0.4f * rnd(seed + 43, i)));
    }
    for (int i = 0; i < 4; i++) {
        float x = 2.35f + 0.12f * (i % 2) + 0.05f * i, z = 0.42f + 0.09f * i, a = 1.3f * i;
        vec3 p = v3(x - cosf(a) * 0.05f, -PIT_DEPTH + 0.015f, z - sinf(a) * 0.05f), q = v3(x + cosf(a) * 0.05f, p.y, z + sinf(a) * 0.05f);
        beam(m, p, q, 0.007f, 0xf0ead8);
        mesh_blob(m, p.x, p.y, p.z, 0.014f, 0.012f, 0.014f, 0xf0ead8);
        mesh_blob(m, q.x, q.y, q.z, 0.014f, 0.012f, 0.014f, 0xf0ead8);
    }
    mesh_set_detail(m, old);

    // posts with ropes round the pit
    static const float POST[11][2] = { { 0.74f, 1.03f }, { 0.7f, 0.42f }, { 1.3f, 0.06f }, { 2.46f, 0.05f }, { 2.94f, 0.6f }, { 2.94f, 1.47f },
        { 2.94f, 2.42f }, { 2.6f, 2.93f }, { 1.85f, 2.94f }, { 1.08f, 2.94f }, { 0.87f, 2.25f } };
    for (int i = 0; i < 11; i++) {
        rope_post(m, POST[i][0], POST[i][1]);
        if (i) {
            post_ropes(m, POST[i - 1], POST[i]);
        }
    }
    // the ladder down to the lions
    vec3 lt = v3(0.71f, 0.1f, 1.17f), lf = v3(0.76f, -PIT_DEPTH, 1.42f);
    for (int side = -1; side <= 1; side += 2) {
        beam(m, v3(lt.x + side * 0.06f, lt.y, lt.z), v3(lf.x + side * 0.06f, lf.y, lf.z), 0.012f, plank);
    }
    for (int i = 1; i < 9; i++) {
        vec3 p = v3_lerp(lf, lt, i / 9.0f);
        beam(m, v3(p.x - 0.06f, p.y, p.z), v3(p.x + 0.06f, p.y, p.z), 0.009f, plank);
    }

    // the keeper's house
    const float hx0 = 0.045f, hx1 = 0.41f, hz0 = 0.06f, hz1 = 1.38f, eave = 0.4f;
    mesh_box(m, hx0, 0, hz0, hx1, eave, hz1, yellow, yellow);
    mesh_box(m, hx0 - 0.02f, 0, hz0 - 0.02f, hx1 + 0.025f, 0.035f, hz1 + 0.025f, color_scale(coping, 0.85f), coping);
    shape_roof(m, hx0, hz0, hx1, hz1, eave, 0.13f, SHAPE_ROOF_GABLE_Z, 0.045f, roof, yellow);
    window(m, hx1, 1.12f, 0.19f, 0.09f, 0.11f, FACE_EAST, coping);
    window(m, hx1, 0.8f, 0.19f, 0.09f, 0.11f, FACE_EAST, coping);
    door(m, hx1, 0.5f, 0.02f, 0.15f, 0.29f, FACE_EAST, coping, WOOD_DARK);
    window(m, hx1, 0.22f, 0.19f, 0.09f, 0.11f, FACE_EAST, coping);
    window(m, (hx0 + hx1) / 2, hz1, 0.19f, 0.1f, 0.12f, FACE_SOUTH, coping);
    window(m, (hx0 + hx1) / 2, hz0, 0.19f, 0.1f, 0.12f, FACE_NORTH, coping);
    for (int i = 0; i < 4; i++) {
        window(m, hx0, 0.24f + 0.32f * i, 0.19f, 0.09f, 0.11f, FACE_WEST, coping);
    }

    // the crane: white base, tower with a boulder in its foot
    const float cx = 0.44f, cz = 2.57f, base = 0.2f, head = 1.5f;
    mesh_box(m, 0.08f, 0, 2.21f, 0.8f, base - 0.05f, 2.93f, PATTERN_COLOR(PATTERN_STONE, 0xb5b09f), coping);
    mesh_box(m, 0.06f, base - 0.05f, 2.19f, 0.82f, base, 2.95f, 0xe9e5d8, PATTERN_COLOR(PATTERN_STONE, 0xf4f0e2));
#define LEG(i, q, y) v3(cx + ((i) & 1 ? (q) : -(q)), (y), cz + ((i) & 2 ? (q) : -(q)))
    for (int i = 0; i < 4; i++) {
        beam(m, LEG(i, 0.255f, base), LEG(i, 0.13f, head), 0.032f, timber);
        mesh_box_c(m, LEG(i, 0.255f, 0).x, LEG(i, 0.255f, 0).z, 0.05f, 0.05f, base, base + 0.04f, dark, timber);
    }
    static const int NEXT[4] = { 1, 3, 0, 2 };
    for (int i = 0; i < 4; i++) {
        // frames at the foot, half way up and under the head; their timbers cross at the legs
        static const float FRAME[3][3] = { { 0.34f, 0.245f, 0.09f }, { 1.0f, 0.18f, 0.085f }, { 1.44f, 0.14f, 0.03f } };
        for (int f = 0; f < 3; f++) {
            vec3 a = LEG(i, FRAME[f][1], FRAME[f][0]), b = LEG(NEXT[i], FRAME[f][1], FRAME[f][0]);
            vec3 d = v3_scale(v3_normalize(v3_sub(b, a)), FRAME[f][2]);
            beam(m, v3_sub(a, d), v3_add(b, d), 0.03f, i & 1 ? timber : dark);
        }
        beam(m, LEG(i, 0.18f, 1.02f), LEG(NEXT[i], 0.137f, 1.4f), 0.015f, dark);
    }
#undef LEG
    for (int i = -1; i <= 1; i++) {
        beam(m, v3(cx - 0.25f, 0.35f, cz + i * 0.13f), v3(cx + 0.25f, 0.35f, cz + i * 0.13f), 0.022f, dark);
    }
    color_t boulder = PATTERN_COLOR(PATTERN_ROCK, 0x7a756a);
    mesh_blob(m, cx, 0.5f, cz, 0.2f, 0.17f, 0.19f, boulder);
    mesh_blob(m, cx + 0.05f, 0.47f, cz + 0.07f, 0.14f, 0.12f, 0.13f, color_scale(boulder, 1.1f));
    mesh_blob(m, cx - 0.08f, 0.48f, cz + 0.02f, 0.12f, 0.12f, 0.15f, color_scale(boulder, 0.88f));
    mesh_box_c(m, cx, cz, 0.19f, 0.19f, head, head + 0.05f, dark, timber);
    // the turning head, the mast, the jib and its stays
    const float jy = 1.8f;
    float hr[] = { 0.1f, 0.15f, 0.2f, 0.215f, 0.2f, 0.15f, 0.07f };
    float hh[] = { 0, 0.05f, 0.14f, 0.24f, 0.34f, 0.43f, 0.48f };
    shape_lathe(m, cx, head + 0.05f, cz, hr, hh, 7, 10, timber, 0);
    for (int i = 0; i < 2; i++) {
        float br[] = { 0.206f, 0.216f, 0.206f }, bh[] = { 0, 0.02f, 0.04f };
        shape_lathe(m, cx, head + 0.17f + 0.18f * i, cz, br, bh, 3, 10, 0x5a4a3a, 0);
    }
    vec3 tip = v3(1.52f, jy, 1.75f), tail = v3(0.05f, jy, 2.87f), top = v3(cx, 2.38f, cz);
#define JIB(t) v3_lerp(v3(cx, jy, cz), tip, t)
    beam(m, tail, tip, 0.036f, timber);
    beam(m, v3(cx, jy, cz), top, 0.03f, timber);
    color_t stay = 0x23594a;
    beam(m, v3(top.x, top.y - 0.03f, top.z), v3(tail.x + 0.05f, jy + 0.03f, tail.z - 0.04f), 0.013f, stay);
    beam(m, v3(top.x, top.y - 0.03f, top.z), v3_add(JIB(0.72f), v3(0, 0.03f, 0)), 0.013f, stay);
    static const float WRAP[4] = { 0.72f, 0.81f, 0.92f, -0.33f };
    for (int i = 0; i < 4; i++) {
        beam(m, JIB(WRAP[i]), JIB(WRAP[i] + 0.022f), 0.046f, 0x2f6284);
        beam(m, JIB(WRAP[i] + 0.022f), JIB(WRAP[i] + 0.036f), 0.048f, 0xe2b03e);
    }
#undef JIB
    // the block on its strap, a rope from it to the winch at the foot of the tower
    vec3 block = LION_BLOCK;
    beam(m, v3(block.x, jy, block.z), v3(block.x, block.y + 0.03f, block.z), 0.02f, 0x22262e);
    mesh_box_c(m, block.x, block.z, 0.04f, 0.055f, block.y - 0.09f, block.y + 0.07f, 0xc88e34, 0xe2ac48);
    mesh_box_c(m, block.x, block.z, 0.045f, 0.03f, block.y - 0.05f, block.y + 0.03f, 0x22262e, 0x22262e);
    beam(m, v3(block.x, block.y - 0.06f, block.z), v3(0.72f, 0.47f, 2.57f), 0.008f, 0xe9e5da);
    for (int side = -1; side <= 1; side += 2) {
        beam(m, v3(0.72f, base, cz + side * 0.17f), v3(0.72f, 0.48f, cz + side * 0.17f), 0.02f, dark);
    }

    // the cage: its bars go through the timbers of floor and roof; the west side is the grating that moves
    const float cf = -PIT_DEPTH, y0 = cf + 0.03f, y1 = CAGE_TOP + CAGE_SLAB + 0.045f;
    cage_slab(m, cf, plank, seed + 20);
    cage_slab(m, CAGE_TOP, plank, seed + 21);
    cage_bars(m, CAGE_X0, CAGE_Z1, CAGE_X1, CAGE_Z1, y0, y1, 8);
    cage_bars(m, CAGE_X0, CAGE_Z0, CAGE_X1, CAGE_Z0, y0, y1, 8);
    cage_bars(m, CAGE_X1, CAGE_Z0, CAGE_X1, CAGE_Z1, y0, y1, 6);
}

/** The grating of the cage goes up on its rope, the lion walks round the pit and back in, the grating falls */
static void lion_house_moving(mesh *m, int state, float t)
{
    // the lion's way: out of the cage, through the bay by the crane, round the pit, in again
    enum { STEPS = 18 };
    static const float WAY[STEPS + 1][2] = { { 1.52f, 1.47f }, { 1.2f, 1.47f }, { 0.92f, 1.52f }, { 0.6f, 1.68f }, { 0.48f, 1.88f }, { 0.75f, 2.0f },
        { 1.1f, 2.12f }, { 1.45f, 2.45f }, { 1.95f, 2.6f }, { 2.4f, 2.45f }, { 2.6f, 2.0f }, { 2.55f, 1.4f }, { 2.48f, 0.8f },
        { 2.05f, 0.48f }, { 1.5f, 0.52f }, { 1.1f, 0.78f }, { 0.99f, 1.18f }, { 1.16f, 1.44f }, { 1.52f, 1.47f } };
    const int work = state & MODEL_WORKING;
    float walk = work ? (t - 0.08f) / 0.8f : 0; // it waits while the grating goes up
    walk = walk < 0 ? 0 : (walk > 1 ? 1 : walk);
    float up = work ? models_ease(t, 0.02f, 0.09f) - models_ease(t, 0.87f, 0.94f) : 0;
    float gate = 0.36f * up, y0 = -PIT_DEPTH + 0.07f + gate, y1 = CAGE_TOP + 0.07f + gate;
    cage_bars(m, CAGE_X0 - 0.075f, CAGE_Z0 + 0.05f, CAGE_X0 - 0.075f, CAGE_Z1 - 0.05f, y0, y1, 6);
    float x = CAGE_X0 - 0.075f, zm = (CAGE_Z0 + CAGE_Z1) / 2;
    beam(m, v3(x, y0 + 0.04f, CAGE_Z0 + 0.02f), v3(x, y0 + 0.04f, CAGE_Z1 - 0.02f), 0.018f, CAGE_BAR);
    beam(m, v3(x, y1, CAGE_Z0 + 0.02f), v3(x, y1, CAGE_Z1 - 0.02f), 0.02f, CAGE_BAR);
    vec3 block = v3(LION_BLOCK.x, LION_BLOCK.y - 0.06f, LION_BLOCK.z), ring = v3(x, y1 + 0.1f, zm);
    beam(m, block, ring, 0.008f, 0xe9e5da);
    beam(m, ring, v3(x, y1, zm - 0.12f), 0.007f, 0xe9e5da);
    beam(m, ring, v3(x, y1, zm + 0.12f), 0.007f, 0xe9e5da);
    // the winch: a drum with rope on it, four spokes at its end
    float turn = up * PI_F * 3;
    beam(m, v3(0.72f, 0.47f, 2.36f), v3(0.72f, 0.47f, 2.78f), 0.026f, 0x8a5a2a);
    beam(m, v3(0.72f, 0.47f, 2.5f), v3(0.72f, 0.47f, 2.64f), 0.034f, 0xd9d2bf);
    for (int i = 0; i < 2; i++) {
        float a = turn + i * PI_F / 2, c = cosf(a) * 0.11f, s = sinf(a) * 0.11f;
        beam(m, v3(0.72f - c, 0.47f - s, 2.36f), v3(0.72f + c, 0.47f + s, 2.36f), 0.01f, 0x8a5a2a);
    }
    float at = walk * STEPS, f;
    int i = (int) at;
    if (i >= STEPS) {
        i = STEPS - 1;
    }
    f = at - i;
    // Catmull-Rom curve through the places
    float p[2], d[2];
    for (int c = 0; c < 2; c++) {
        float a1 = WAY[i][c], a2 = WAY[i + 1][c];
        float a0 = i ? WAY[i - 1][c] : 2 * a1 - a2, a3 = i + 2 <= STEPS ? WAY[i + 2][c] : 2 * a2 - a1;
        float b1 = 0.5f * (a2 - a0), b2 = a0 - 2.5f * a1 + 2 * a2 - 0.5f * a3, b3 = 0.5f * (a3 - a0) + 1.5f * (a1 - a2);
        p[c] = a1 + f * (b1 + f * (b2 + f * b3));
        d[c] = b1 + f * (2 * b2 + 3 * f * b3);
    }
    // back in its cage it turns round to the grating
    float turned = work ? models_ease(t, 0.89f, 0.99f) : 0;
    float heading = walk >= 1 ? PI_F / 2 + PI_F * turned : atan2f(d[0], d[1]);
    float in = (p[0] - (CAGE_X0 - 0.22f)) / 0.14f;
    in = p[1] < CAGE_Z0 - 0.02f || p[1] > CAGE_Z1 || in < 0 ? 0 : (in > 1 ? 1 : in);
    lion(m, p[0], -PIT_DEPTH + (CAGE_SLAB + 0.012f) * in, p[1], 0.52f, heading, (walk * 16 + turned * 2) * 2 * PI_F, !work);
}

/** Stone gladiator of height h: helmet with a crest, shield on his left arm, sword raised or held low */
static void gladiator_statue(mesh *m, float x, float z, float y, float h, color_t c, int raised, float angle)
{
    person p = person_statue(PERSON_LOIN, HEAD_BRIM, c);
    p.hand_r = raised ? v3(0.08f, 1.02f, 0.2f) : v3(0.2f, 0.56f, 0.17f);
    p.hand_l = v3(0.17f, 0.56f, -0.14f);
    p.foot_r = v3(-0.07f, 0, 0.09f);
    p.foot_l = v3(0.1f, 0, -0.07f);
    p.twist = raised ? 0.25f : -0.1f;
    person_joints j = person_build(m, x, y, z, h, angle, &p);
    vec3 zero = person_point(0, 0, 0, 1, angle, v3(0, 0, 0));
    vec3 blade = v3_sub(person_point(0, 0, 0, 1, angle, raised ? v3(-0.15f, 1, 0.45f) : v3(1, 0.25f, 0)), zero);
    person_sword(m, j.hand_r, blade, h * 0.36f, color_scale(c, 1.06f), c);
    vec3 out = v3_sub(person_point(0, 0, 0, 1, angle, v3(1, 0.05f, -0.35f)), zero);
    person_shield(m, v3_add(j.hand_l, v3_scale(out, h * 0.03f)), out, h * 0.15f, h * 0.2f, 0, c, color_scale(c, 0.92f),
        color_scale(c, 1.05f));
}

/**
 * Gladiator school as the game draws it: a yard of red gravel inside thick walls of squared stone.
 * Two great gladiators guard the opening in the south wall; a tiled shelter runs along the west
 * wall, a training pit ringed with rough blocks lies in the middle, stone benches hung with cloths
 * stand on the north under a wooden frame.
 */
static void gladiator_school(mesh *m, unsigned int seed)
{
    color_t stone = MASONRY(color_vary(0xd0c4a0, seed, 0.02f));
    color_t coping = PATTERN_COLOR(PATTERN_STONE, color_vary(0xf0e4bc, seed + 5, 0.02f));
    color_t course = color_scale(stone, 0.85f);
    color_t roof = PATTERN_COLOR(PATTERN_ROOF_TILES, color_vary(TERRACOTTA, seed + 1, 0.05f));
    color_t statue = PATTERN_COLOR(PATTERN_STONE, color_vary(0xc4bca0, seed + 2, 0.03f));
    const float wh = 0.42f, t = 0.2f, a = 0.05f, b = 2.95f, gap0 = 0.78f, gap1 = 1.88f;
    mesh_flat(m, a, a, b, b, 0.006f, PATTERN_COLOR(PATTERN_SAND, color_vary(0xc89a78, seed + 3, 0.03f)));
    // the walls with a broad coping, open between the statues
    const float w[5][4] = { { a, a, b, a + t }, { a, a + t, a + t, b - t }, { b - t, a + t, b, b - t }, { a, b - t, gap0, b },
        { gap1, b - t, b, b } };
    for (int i = 0; i < 5; i++) {
        mesh_box(m, w[i][0], 0, w[i][1], w[i][2], wh, w[i][3], stone, stone);
        mesh_box(m, w[i][0] - 0.02f, wh, w[i][1] - 0.02f, w[i][2] + 0.02f, wh + 0.05f, w[i][3] + 0.02f, course, coping);
    }
    // the shelter: a tiled lean-to on posts against the west wall over a dark store
    mesh_box(m, a + t, 0, 0.8f, 0.4f, 0.5f, 2.0f, color_scale(coping, 0.8f), course);
    door(m, 0.4f, 1.1f, 0.0f, 0.36f, 0.38f, FACE_EAST, WOOD_DARK, ARCH_DARK);
    door(m, 0.4f, 1.65f, 0.0f, 0.36f, 0.38f, FACE_EAST, WOOD_DARK, ARCH_DARK);
    vec3 r0 = v3(0.03f, 0.76f, 0.7f), r1 = v3(0.03f, 0.76f, 2.1f), r2 = v3(0.6f, 0.55f, 2.1f), r3 = v3(0.6f, 0.55f, 0.7f);
    mesh_quad_out(m, r0, r1, r2, r3, v3(0.3f, 0, 1.4f), roof);
    mesh_quad_out(m, r0, r1, r2, r3, v3(0.3f, 2, 1.4f), WOOD_DARK);
    beam(m, r2, r3, 0.022f, WOOD_DARK);
    beam(m, r0, r1, 0.02f, WOOD_DARK);
    for (int i = 0; i < 4; i++) {
        float z = 0.76f + 0.427f * i;
        beam(m, v3(0.57f, 0, z), v3(0.57f, 0.55f, z), 0.022f, WOOD);
    }
    for (int i = 0; i < 2; i++) {
        beam(m, v3(0.06f, wh, i ? 2.06f : 0.74f), v3(0.06f, 0.75f, i ? 2.06f : 0.74f), 0.02f, WOOD);
    }
    // the two gladiators
    mesh_box(m, 0.48f, 0, 2.5f, 0.94f, 0.1f, 2.95f, course, coping);
    gladiator_statue(m, 0.7f, 2.72f, 0.1f, 1.1f, statue, 1, -PI_F / 4);
    mesh_box(m, 1.72f, 0, 2.5f, 2.18f, 0.1f, 2.95f, course, coping);
    gladiator_statue(m, 1.95f, 2.72f, 0.1f, 1.05f, statue, 0, PI_F / 5);
    // the training pit: rough blocks round a floor of dark earth, a stout post with arms
    const float px = 1.55f, pz = 1.5f, pr = 0.64f;
    mesh_cylinder(m, px, pz, pr + 0.02f, 0.0f, 0.01f, 20, 0x5a3018, PATTERN_COLOR(PATTERN_WOOD, 0x7a4220));
    for (int i = 0; i < 16; i++) {
        float b0 = 2 * PI_F * i / 16, h = 0.13f + 0.13f * rnd(seed, i + 40);
        color_t c = PATTERN_COLOR(PATTERN_ROCK, color_vary(0xc8c0a4, seed + (unsigned int) i, 0.1f));
        shape_sector_block(m, px, pz, pr, pr + 0.13f + 0.04f * rnd(seed, i + 60), b0 + 0.02f, b0 + 2 * PI_F / 16 - 0.02f, 0, h, c,
            color_scale(c, 1.08f));
    }
    beam(m, v3(px, 0, pz), v3(px, 0.85f, pz), 0.045f, color_vary(0x8a4a2a, seed + 4, 0.05f));
    // benches in two steps along the north wall, cloths on them, the frame over them
    mesh_box(m, 0.85f, 0, a + t, 2.3f, 0.2f, 0.62f, stone, coping);
    mesh_box(m, 0.85f, 0.2f, a + t, 2.3f, 0.38f, 0.42f, stone, coping);
    shape_stairs(m, 2.02f, 0.62f, 2.3f, 0.86f, 0, 0.2f, FACE_SOUTH, 3, coping);
    mesh_box(m, 2.3f, 0, a + t, 2.44f, 0.46f, 0.6f, stone, coping);
    int old = mesh_set_detail(m, 1);
    static const color_t CLOTH[4] = { 0x5a6ec8, 0xc83a3a, 0xe8e4f0, 0x6a8ad8 };
    for (int i = 0; i < 6; i++) {
        float x = 0.95f + 0.18f * i;
        mesh_box(m, x, 0.2f, 0.44f, x + 0.14f, 0.24f, 0.6f, CLOTH[i & 3], CLOTH[(i + 1) & 3]);
        mesh_box(m, x, 0.38f, 0.3f, x + 0.13f, 0.42f, 0.43f, CLOTH[(i + 2) & 3], CLOTH[(i + 3) & 3]);
    }
    mesh_set_detail(m, old);
    for (int i = 0; i < 2; i++) {
        float x = i ? 2.2f : 0.82f;
        beam(m, v3(x, 0.2f, 0.16f), v3(x, 1.02f, 0.16f), 0.022f, WOOD);
        beam(m, v3(x, 0.2f, 0.5f), v3(x, 1.0f, 0.5f), 0.022f, WOOD);
        beam(m, v3(x, 0.92f, 0.12f), v3(x, 0.92f, 0.54f), 0.016f, WOOD);
    }
    beam(m, v3(0.76f, 0.95f, 0.16f), v3(2.26f, 0.95f, 0.16f), 0.018f, WOOD);
    beam(m, v3(0.76f, 0.95f, 0.5f), v3(2.26f, 0.95f, 0.5f), 0.018f, WOOD);
}

/** The arms of the training post whirl round */
static void gladiator_school_moving(mesh *m, float t)
{
    const float px = 1.55f, pz = 1.5f;
    int first = m->count;
    // two arms with padded ends and blunt blades, one above the other
    for (int k = 0; k < 2; k++) {
        float y = k ? 0.6f : 0.4f, s = k ? -1 : 1;
        beam(m, v3(px - s * 0.12f, y, pz), v3(px + s * 0.4f, y, pz), 0.022f, 0xe8dcc0);
        person_ball(m, v3(px + s * 0.4f, y, pz), 0.045f, 0.045f, 0.045f, 8, 5, 0xc89a6a, 0x9a6a40);
        beam(m, v3(px - s * 0.12f, y, pz), v3(px - s * 0.3f, y, pz), 0.02f, 0xd8ccb0);
        beam(m, v3(px - s * 0.3f, y - 0.05f, pz), v3(px - s * 0.3f, y + 0.05f, pz), 0.02f, WOOD_DARK);
    }
    mesh_cylinder(m, px, pz, 0.07f, 0.36f, 0.64f, 10, WOOD_DARK, WOOD_DARK);
    mesh_rotate(m, first, 2 * PI_F * t, px, pz);
}

/** A theatre mask as high as 2s that looks along the heading, laughing or weeping */
static void mask(mesh *m, vec3 at, float s, float heading, color_t c, int sad)
{
#define MP(f, u, r) person_point(at.x, at.y, at.z, s, heading, v3(f, u, r))
    int first = m->count;
    person_ball(m, v3(0, 0, 0), 0.3f, 1.0f, 0.78f, 10, 6, c, color_scale(c, 0.9f));
    // hair in a raised roll, brows, nose, cheeks
    person_ball(m, v3(0.02f, 0.72f, 0), 0.32f, 0.36f, 0.8f, 10, 4, color_scale(c, 0.62f), color_scale(c, 0.55f));
    person_ball(m, v3(0.3f, 0.06f, 0), 0.14f, 0.26f, 0.12f, 6, 4, color_scale(c, 1.1f), c);
    for (int k = -1; k <= 1; k += 2) {
        person_ball(m, v3(0.24f, 0.2f, k * 0.32f), 0.08f, 0.13f, 0.2f, 7, 4, 0x1a1412, 0x1a1412);
        const vec3 brow[3] = { v3(0.27f, sad ? 0.5f : 0.4f, k * 0.12f), v3(0.29f, 0.47f, k * 0.32f), v3(0.22f, sad ? 0.32f : 0.4f, k * 0.54f) };
        const float br[3] = { 0.04f, 0.06f, 0.03f };
        person_tube(m, brow, br, 3, 5, color_scale(c, 0.6f));
        person_ball(m, v3(0.2f, -0.16f, k * 0.42f), 0.12f, 0.16f, 0.18f, 6, 4, color_scale(c, 1.08f), c);
    }
    // the open mouth: corners up or down
    const float curve = sad ? 0.16f : -0.16f;
    const vec3 mouth[5] = { v3(0.17f, -0.45f - curve, -0.38f), v3(0.27f, -0.45f + curve * 0.3f, -0.2f), v3(0.3f, -0.45f + curve, 0),
        v3(0.27f, -0.45f + curve * 0.3f, 0.2f), v3(0.17f, -0.45f - curve, 0.38f) };
    const float mr[5] = { 0.03f, 0.09f, 0.11f, 0.09f, 0.03f };
    person_tube(m, mouth, mr, 5, 6, 0x1a1412);
    vec3 zero = person_point(0, 0, 0, 1, heading, v3(0, 0, 0));
    for (int i = first; i < m->count; i++) {
        vec3 q = MP(m->v[i].x, m->v[i].y, m->v[i].z);
        m->v[i].x = q.x;
        m->v[i].y = q.y;
        m->v[i].z = q.z;
        m->vertex_normals[i] = v3_sub(person_point(0, 0, 0, 1, heading, m->vertex_normals[i]), zero);
        if (i % 3 == 2) {
            m->normals[i / 3] = m->vertex_normals[i];
        }
    }
#undef MP
}

/**
 * One arched bay of a round arcade, between angles a0 and a1 at radius r, from the ground to h:
 * slender columns in two rows carry it
 */
static void ring_bay(mesh *m, float cx, float cz, float r, float w, float a0, float a1, float h, color_t pier,
    color_t top_c)
{
    float am = (a0 + a1) / 2, da = (a1 - a0) * 0.1f;
    for (int row = 0; row < 2; row++) {
        float cr = row ? r + w - 0.04f : r - w + 0.04f;
        column(m, cx + cr * cosf(a0), cz + cr * sinf(a0), 0, h * 0.64f, 0.034f, COL_TUSCAN, pier);
    }
    shape_sector_block(m, cx, cz, r - w, r + w, a0, a0 + da, h * 0.62f, h, pier, pier);
    shape_sector_block(m, cx, cz, r - w, r + w, a1 - da, a1, h * 0.62f, h, pier, pier);
    // the walk on top, in two pieces for a smoother curve
    shape_sector_block(m, cx, cz, r - w - 0.01f, r + w + 0.01f, a0, am, h * 0.84f, h, pier, top_c);
    shape_sector_block(m, cx, cz, r - w - 0.01f, r + w + 0.01f, am, a1, h * 0.84f, h, pier, top_c);
    // the haunches of the arch under it
    shape_sector_block(m, cx, cz, r - w + 0.01f, r + w - 0.01f, a0 + da, am - (a1 - a0) * 0.16f, h * 0.72f, h * 0.85f,
        pier, pier);
    shape_sector_block(m, cx, cz, r - w + 0.01f, r + w - 0.01f, am + (a1 - a0) * 0.16f, a1 - da, h * 0.72f, h * 0.85f,
        pier, pier);
}

/**
 * Actor colony as the game draws it: a pink paved yard with grass in its corners, a round arcade
 * of slender white columns under a flat terracotta walk with dark red ribs, open at the
 * south-west behind a thin white arch, the players' house like a small temple at the back with
 * its tiled roof and pediment to the south, a terrace and a columned stage before it, masks hung
 * in the arches.
 */
static void actor_colony(mesh *m, unsigned int seed)
{
    color_t white = color_vary(0xeae6dc, seed, 0.02f);
    color_t walk = color_vary(0xe0a67c, seed + 1, 0.04f);
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    color_t grey = color_vary(0x9a9894, seed + 5, 0.03f);
    const float cx = 1.5f, cz = 1.6f, r = 1.1f, w = 0.17f, h = 0.58f;
    mesh_flat(m, 0.0f, 0.0f, 3.0f, 3.0f, 0.004f, color_vary(0xece0c8, seed + 3, 0.03f));
    mesh_flat(m, 0.14f, 0.14f, 2.86f, 2.86f, 0.007f, PATTERN_COLOR(PATTERN_PAVING, color_vary(0xe09c94, seed + 4, 0.04f)));
    mesh_flat(m, 0.12f, 2.42f, 0.58f, 2.88f, 0.01f, 0x6e9a40);
    mesh_flat(m, 2.42f, 2.42f, 2.88f, 2.88f, 0.01f, 0x6e9a40);
    mesh_flat(m, 2.42f, 0.12f, 2.88f, 0.58f, 0.01f, 0x6e9a40);
    // the players' house: ridge along z, pediments to the south and the north
    const float hx0 = 0.96f, hx1 = 2.2f, hz0 = 0.12f, hz1 = 0.8f, hh = 0.8f;
    mesh_box(m, hx0, 0, hz0, hx1, hh, hz1, grey, white);
    mesh_box(m, hx0 - 0.02f, 0, hz0 - 0.02f, hx1 + 0.02f, 0.12f, hz1 + 0.02f, color_scale(grey, 0.85f), white);
    shape_temple_roof(m, hx0, hz0, hx1, hz1, hh, 0.27f, 1, roof, white);
    door(m, hx1, 0.45f, 0, 0.18f, 0.36f, FACE_EAST, white, ARCH_DARK);
    door(m, hx0, 0.45f, 0, 0.18f, 0.36f, FACE_WEST, white, ARCH_DARK);
    window(m, 1.35f, hz0, 0.4f, 0.12f, 0.2f, FACE_NORTH, white);
    window(m, 1.8f, hz0, 0.4f, 0.12f, 0.2f, FACE_NORTH, white);
    door(m, 1.4f, hz1, 0, 0.2f, 0.4f, FACE_SOUTH, white, ARCH_DARK);
    door(m, 1.85f, hz1, 0, 0.2f, 0.4f, FACE_SOUTH, white, ARCH_DARK);
    // the terrace before it, on columns, joins the walk
    mesh_box(m, hx0, h - 0.12f, hz1, hx1, h, hz1 + 0.32f, white, walk);
    for (int i = 0; i < 5; i++) {
        column(m, hx0 + 0.06f + (hx1 - hx0 - 0.12f) * i / 4, hz1 + 0.27f, 0, h - 0.12f, 0.034f, COL_TUSCAN, white);
    }
    // the round arcade, leaving out what lies inside the house
    const int bays = 18;
    for (int i = 0; i < bays; i++) {
        float a0 = 2 * PI_F * i / bays, a1 = 2 * PI_F * (i + 1) / bays, am = (a0 + a1) / 2;
        float x = cx + cosf(am) * r, z = cz + sinf(am) * r;
        if (x > hx0 - 0.1f && x < hx1 + 0.02f && z < hz1 + 0.05f) {
            continue;
        }
        if (am > 1.95f && am < 2.75f) {
            continue; // the entrance
        }
        ring_bay(m, cx, cz, r, w, a0, a1, h, white, walk);
        int old = mesh_set_detail(m, 1);
        shape_sector_block(m, cx, cz, r - w - 0.02f, r + w + 0.02f, a0 - 0.016f, a0 + 0.016f, h - 0.03f, h + 0.012f, 0x8a3428,
            0x8a3428);
        mesh_set_detail(m, old);
    }
    // a thin arch bridges the entrance
    vec3 prev = v3(0, 0, 0);
    for (int i = 0; i <= 8; i++) {
        float t = i / 8.0f, a = 1.9f + (2.8f - 1.9f) * t;
        vec3 p = v3(cx + (r - w) * cosf(a), h * 0.8f + 0.12f * sinf(PI_F * t), cz + (r - w) * sinf(a));
        if (i) {
            beam(m, prev, p, 0.05f, white);
        }
        prev = p;
    }
    // the players' stage on the rehearsal floor: steps to the south, columns round it
    const float sx0 = 1.32f, sx1 = 1.86f, sz0 = 1.12f, sz1 = 1.6f;
    mesh_box(m, sx0, 0, sz0, sx1, 0.2f, sz1, white, PATTERN_COLOR(PATTERN_MARBLE, white));
    shape_stairs(m, sx0 + 0.04f, sz1, sx1 - 0.04f, sz1 + 0.26f, 0, 0.2f, FACE_SOUTH, 4, white);
    for (int k = 0; k < 4; k++) {
        column(m, (k & 1) ? sx1 - 0.05f : sx0 + 0.05f, (k & 2) ? sz1 - 0.05f : sz0 + 0.05f, 0.2f, 0.56f, 0.034f, COL_TUSCAN,
            white);
    }
    mesh_box(m, sx0, 0.56f, sz1 - 0.1f, sx1, 0.63f, sz1, white, white);
    mesh_box(m, sx0, 0.56f, sz0, sx1, 0.63f, sz0 + 0.1f, white, white);
    statue_figure(m, 1.6f, 1.3f, 0.2f, 0.7f, white);
    shape_column(m, 1.02f, 1.5f, 0, 0.42f, 0.04f, COLUMN_DORIC, white);
    // a cypress in the south-west corner
    shape_cypress(m, 0.38f, 2.62f, 0, 0.72f, 0.1f, color_vary(0x2e5a2a, seed + 7, 0.08f));
}

/** Masks on blue ribbons go up and down in the arches that face the visitor */
static void actor_colony_moving(mesh *m, float t)
{
    const float cx = 1.5f, cz = 1.6f, r = 1.27f, h = 0.58f;
    static const color_t MASKS[4] = { 0xf0ece0, 0x8a9a4a, 0x3a9a9a, 0xe0a070 };
    const int bays = 18;
    for (int i = 0; i < bays; i++) {
        float am = 2 * PI_F * (i + 0.5f) / bays;
        if (cosf(am - PI_F / 4) <= 0.1f || (am > 1.95f && am < 2.75f)) {
            continue;
        }
        float x = cx + cosf(am) * r, z = cz + sinf(am) * r;
        if (x > 0.86f && x < 2.22f && z < 0.85f) {
            continue; // the house
        }
        float down = models_swing(t + (i % 3) / 3.0f);
        float y = h * 0.64f - 0.24f * down;
        int old = mesh_set_detail(m, 1);
        for (int k = -1; k <= 1; k += 2) {
            float ox = -sinf(am) * 0.035f * k, oz = cosf(am) * 0.035f * k;
            beam_caps(m, v3(x + ox, h * 0.84f, z + oz), v3(x + ox, y + 0.06f, z + oz), 0.007f, 0x3a5ac8, 0);
        }
        mesh_set_detail(m, old);
        // it sways a little on the way
        mask(m, v3(x, y, z), 0.08f, atan2f(cosf(am), sinf(am)) + 0.18f * sinf(2 * PI_F * (t + i * 0.2f)), MASKS[i & 3], i & 1);
    }
}

/** Spoked wheel with its axle along x (axis 0) or z (axis 1), turned by `turn` radians */
static void wheel_at(mesh *m, float x, float y, float z, float r, int axis, color_t c, float turn)
{
    const int n = 12;
    vec3 prev = v3(0, 0, 0);
    for (int i = 0; i <= n; i++) {
        float a = (float) (2 * M_PI * i / n) + turn;
        float u = cosf(a) * r, v = sinf(a) * r;
        vec3 p = axis ? v3(x + u, y + v, z) : v3(x, y + v, z + u);
        if (i > 0) {
            beam_caps(m, prev, p, r * 0.07f, c, 0);
        }
        if (i < 6 && !(i & 1)) {
            int old = mesh_set_detail(m, 1);
            vec3 q = axis ? v3(x - u, y - v, z) : v3(x, y - v, z - u);
            beam_caps(m, q, p, r * 0.035f, c, 0);
            mesh_set_detail(m, old);
        }
        prev = p;
    }
    vec3 a0 = axis ? v3(x, y, z - r * 0.15f) : v3(x - r * 0.15f, y, z);
    vec3 a1 = axis ? v3(x, y, z + r * 0.15f) : v3(x + r * 0.15f, y, z);
    beam(m, a0, a1, r * 0.12f, color_scale(c, 0.8f));
}

static void wheel(mesh *m, float x, float y, float z, float r, int axis, color_t c)
{
    wheel_at(m, x, y, z, r, axis, c, 0);
}

/** wheels = 0: without them */
static void chariot(mesh *m, float x, float z, float s, color_t body, color_t wheels)
{
    // facing +z, wheels on axles along x
    float wr = 0.1f * s;
    mesh_box_c(m, x, z, 0.1f * s, 0.07f * s, wr * 0.8f, wr * 0.8f + 0.04f * s, WOOD_DARK, WOOD);
    // the body: a round screen, high at the front and lower along the sides
    for (int i = 0; i < 6; i++) {
        float a0 = PI_F * i / 6, a1 = PI_F * (i + 1) / 6;
        float y0 = wr * 0.8f + 0.03f * s, y1 = wr * 0.8f + (i == 0 || i == 5 ? 0.1f : (i == 1 || i == 4 ? 0.135f : 0.155f)) * s;
        shape_sector_block(m, x, z, 0.085f * s, 0.102f * s, a0, a1, y0, y1, body, GOLD);
    }
    mesh_box_c(m, x - 0.093f * s, z - 0.035f * s, 0.008f * s, 0.035f * s, wr * 0.8f + 0.03f * s, wr * 0.8f + 0.08f * s,
        body, GOLD);
    mesh_box_c(m, x + 0.093f * s, z - 0.035f * s, 0.008f * s, 0.035f * s, wr * 0.8f + 0.03f * s, wr * 0.8f + 0.08f * s,
        body, GOLD);
    if (wheels) {
        wheel(m, x - 0.13f * s, wr, z, wr, 0, wheels);
        wheel(m, x + 0.13f * s, wr, z, wr, 0, wheels);
    }
    beam(m, v3(x - 0.15f * s, wr, z), v3(x + 0.15f * s, wr, z), 0.008f * s, IRON);
    // draught pole
    beam(m, v3(x, wr * 0.8f, z + 0.06f * s), v3(x, 0.03f * s, z + 0.3f * s), 0.01f * s, WOOD);
}

/** Wing of the chariot maker's house: grey stone below, white plaster above, a low tiled roof */
static void maker_wing(mesh *m, float x0, float z0, float x1, float z1, float h, int along_z, color_t plaster,
    color_t stone, color_t roof)
{
    mesh_box(m, x0, 0, z0, x1, 0.46f, z1, stone, stone);
    mesh_box(m, x0, 0.46f, z0, x1, h, z1, plaster, plaster);
    shape_roof(m, x0, z0, x1, z1, h, 0.2f, along_z ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.05f, roof, plaster);
}

/**
 * Chariot maker as the game draws it: a two-storey house with a tiled roof round three sides of a
 * yard (a short wing on the west, a longer one on the east), stone below and plaster above, a
 * wooden gallery along the upper floor with stairs down on the west, low stone walls that go on
 * along both sides, the yard open to the south with chariots being built in it.
 */
static void chariot_maker(mesh *m, unsigned int seed)
{
    color_t plaster = color_vary(0xe8e2d0, seed, 0.02f);
    color_t stone = PATTERN_COLOR(PATTERN_STONE, color_vary(0xa49c8a, seed + 1, 0.03f));
    color_t roof = color_vary(TERRACOTTA, seed + 2, 0.05f);
    color_t pale = color_vary(0xe4d8b0, seed + 3, 0.03f);
    color_t boards = PATTERN_COLOR(PATTERN_WOOD, 0xa8683c);
    const float wh = 0.88f, gy = 0.46f;
    mesh_flat(m, 0.0f, 0.0f, 3.0f, 3.0f, 0.004f, color_vary(0xf0e8d8, seed + 5, 0.02f));
    mesh_flat(m, 0.08f, 0.08f, 2.92f, 2.92f, 0.008f, PATTERN_COLOR(PATTERN_PAVING, color_vary(0xe0b8a0, seed + 4, 0.04f)));
    maker_wing(m, 0.14f, 0.12f, 2.84f, 0.74f, wh, 0, plaster, stone, roof);
    maker_wing(m, 0.14f, 0.74f, 0.66f, 1.44f, wh, 1, plaster, stone, roof);
    maker_wing(m, 2.24f, 0.74f, 2.84f, 1.3f, wh, 1, plaster, stone, roof);
    // the outer walls on the north and east are bare stone up to the roof
    mesh_box(m, 2.83f, 0.4f, 0.12f, 2.845f, wh, 1.3f, stone, stone);
    mesh_box(m, 0.14f, 0.4f, 0.115f, 2.84f, wh, 0.13f, stone, stone);
    // the gallery along the yard, on posts, with its rail
    mesh_box(m, 0.66f, gy - 0.05f, 0.74f, 2.24f, gy, 1.02f, WOOD_DARK, boards);
    mesh_box(m, 0.66f, gy - 0.05f, 1.02f, 0.9f, gy, 1.44f, WOOD_DARK, boards);
    beam(m, v3(0.9f, gy + 0.14f, 1.02f), v3(2.24f, gy + 0.14f, 1.02f), 0.014f, WOOD);
    beam(m, v3(0.9f, gy + 0.14f, 1.02f), v3(0.9f, gy + 0.14f, 1.44f), 0.014f, WOOD);
    for (int i = 0; i < 6; i++) {
        float x = 0.9f + 0.262f * i;
        beam(m, v3(x, 0, 1.01f), v3(x, gy + 0.15f, 1.01f), 0.016f, WOOD_DARK);
    }
    beam(m, v3(0.9f, 0, 1.43f), v3(0.9f, gy + 0.15f, 1.43f), 0.016f, WOOD_DARK);
    // stairs down to the south, beside the west wing
    shape_stairs(m, 0.66f, 1.44f, 0.88f, 2.02f, 0, gy, FACE_SOUTH, 8, WOOD);
    beam(m, v3(0.89f, gy + 0.12f, 1.44f), v3(0.89f, 0.14f, 2.0f), 0.014f, WOOD);
    // doors and windows: wide workshop doors below, doors and shutters on the gallery
    door(m, 1.12f, 0.74f, 0, 0.3f, 0.38f, FACE_SOUTH, pale, ARCH_DARK);
    door(m, 1.75f, 0.74f, 0, 0.34f, 0.38f, FACE_SOUTH, pale, ARCH_DARK);
    door(m, 2.24f, 1.12f, 0, 0.2f, 0.38f, FACE_WEST, pale, ARCH_DARK);
    door(m, 0.98f, 0.74f, gy, 0.18f, 0.3f, FACE_SOUTH, WOOD_DARK, ARCH_DARK);
    door(m, 1.6f, 0.74f, gy, 0.18f, 0.3f, FACE_SOUTH, WOOD_DARK, ARCH_DARK);
    window(m, 1.3f, 0.74f, gy + 0.14f, 0.14f, 0.16f, FACE_SOUTH, WOOD_DARK);
    window(m, 1.95f, 0.74f, gy + 0.14f, 0.14f, 0.16f, FACE_SOUTH, WOOD_DARK);
    window(m, 0.36f, 1.44f, 0.52f, 0.12f, 0.2f, FACE_SOUTH, plaster);
    window(m, 2.55f, 1.3f, 0.5f, 0.16f, 0.24f, FACE_SOUTH, plaster);
    for (int i = 0; i < 4; i++) {
        window(m, 0.5f + 0.65f * i, 0.115f, 0.55f, 0.12f, 0.18f, FACE_NORTH, plaster);
    }
    window(m, 0.14f, 0.8f, 0.55f, 0.12f, 0.18f, FACE_WEST, plaster);
    window(m, 2.845f, 0.7f, 0.55f, 0.12f, 0.18f, FACE_EAST, plaster);
    // the low walls: pale on the west, a higher one on the east
    mesh_box(m, 0.14f, 0, 1.44f, 0.32f, 0.36f, 2.5f, pale, color_scale(pale, 1.06f));
    mesh_box(m, 0.11f, 0, 2.42f, 0.35f, 0.4f, 2.62f, pale, color_scale(pale, 1.06f));
    mesh_box(m, 2.66f, 0, 1.3f, 2.84f, 0.48f, 2.3f, stone, color_scale(pale, 1.04f));
    mesh_box(m, 2.63f, 0, 2.2f, 2.87f, 0.52f, 2.4f, pale, color_scale(pale, 1.06f));
    // chariots at work: a pale one by the west wall, a red one, one by the east wall, spare wheels
    chariot(m, 0.8f, 2.36f, 2.5f, color_vary(0xe8e0d0, seed, 0.03f), 0xf0ead0);
    chariot(m, 1.32f, 1.95f, 2.2f, color_vary(0xc02a20, seed, 0.04f), 0);
    // it stands on blocks: its wheels turn freely (chariot_maker_moving)
    mesh_box_c(m, 1.32f, 1.95f, 0.06f, 0.1f, 0, 0.17f, WOOD_DARK, WOOD);
    chariot(m, 2.2f, 2.2f, 2.5f, color_vary(0xe0d8c4, seed + 1, 0.03f), 0xf0ead0);
    wheel(m, 1.55f, 0.22f, 1.3f, 0.2f, 1, 0xe8e0c8);
    int old = mesh_set_detail(m, 1);
    wheel(m, 1.98f, 0.17f, 1.12f, 0.16f, 1, 0xd8ccb0);
    // a workbench, timber and tools
    mesh_box(m, 1.9f, 0.13f, 1.4f, 2.12f, 0.16f, 1.68f, WOOD_DARK, WOOD);
    for (int k = 0; k < 4; k++) {
        beam(m, v3((k & 1) ? 2.1f : 1.92f, 0, (k & 2) ? 1.66f : 1.42f), v3((k & 1) ? 2.1f : 1.92f, 0.14f, (k & 2) ? 1.66f : 1.42f),
            0.012f, WOOD_DARK);
    }
    for (int k = 0; k < 4; k++) {
        beam(m, v3(1.1f + 0.05f * k, 0.03f + 0.03f * (k & 1), 1.2f), v3(1.12f + 0.05f * k, 0.03f + 0.03f * (k & 1), 1.62f), 0.022f, WOOD);
    }
    mesh_set_detail(m, old);
}

/** The wheels of the red chariot are tried out */
static void chariot_maker_moving(mesh *m, float t)
{
    const float x = 1.32f, z = 1.95f, s = 2.2f, wr = 0.1f * s;
    for (int k = -1; k <= 1; k += 2) {
        wheel_at(m, x + k * 0.13f * s, wr + 0.012f, z, wr, 0, 0xe0d4b0, 2 * PI_F * t);
    }
}

void models_entertainment_moving(mesh *out, const building *b, int state, float t)
{
    int working = state & MODEL_WORKING;
    switch (b->type) {
        case BUILDING_THEATER: if (working) theater_moving(out, t); break;
        case BUILDING_AMPHITHEATER: if (working) amphitheater_moving(out, t); break;
        case BUILDING_COLOSSEUM: if (working) colosseum_moving(out, t); break;
        case BUILDING_HIPPODROME: if (working) hippodrome_moving(out, state >> 1, t); break;
        case BUILDING_GLADIATOR_SCHOOL: gladiator_school_moving(out, t); break;
        case BUILDING_LION_HOUSE: lion_house_moving(out, state, t); break;
        case BUILDING_ACTOR_COLONY: actor_colony_moving(out, t); break;
        case BUILDING_CHARIOT_MAKER: chariot_maker_moving(out, t); break;
        default: break;
    }
}

int models_entertainment(mesh *out, const building *b)
{
    unsigned int seed = hash((unsigned int) b->id * 11u + 5u);
    switch (b->type) {
        case BUILDING_AMPHITHEATER: amphitheater(out, seed); return MODEL_FIXED;
        case BUILDING_THEATER: theater(out, seed); return MODEL_FIXED_TURNS + 2;
        case BUILDING_HIPPODROME:
            // the same seed for all three parts, so that they match
            hippodrome(out, b, hash(BUILDING_HIPPODROME * 977u));
            return MODEL_FIXED;
        case BUILDING_COLOSSEUM: colosseum(out, seed); return MODEL_FIXED;
        case BUILDING_GLADIATOR_SCHOOL: gladiator_school(out, seed); return MODEL_FIXED;
        case BUILDING_LION_HOUSE: lion_house(out, seed); return MODEL_FIXED;
        case BUILDING_ACTOR_COLONY: actor_colony(out, seed); return MODEL_FIXED;
        case BUILDING_CHARIOT_MAKER: chariot_maker(out, seed); return MODEL_FIXED;
        default:
            return -1;
    }
}
