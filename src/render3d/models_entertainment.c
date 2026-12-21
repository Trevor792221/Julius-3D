// Theaters, amphitheaters, colosseum, hippodrome and the schools of performers

#include "models_internal.h"

enum { COL_TUSCAN, COL_IONIC, COL_CORINTHIAN };

#define TRAVERTINE 0xd9ccaa
#define TRAVERTINE_SHADE 0xc2b48f
#define ARCH_DARK 0x2e261f
#define SEATS 0xcfc6b2
#define LION 0xc89a50
#define MANE 0x8a5a2a
#define MEAT 0xa83a32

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
static float block(mesh *m, float x0, float z0, float x1, float z1, float h, color_t wall, color_t roof,
    shape_roof_type type, float rise)
{
    color_t socle = color_scale(wall, 0.72f);
    mesh_box(m, x0 - 0.01f, 0, z0 - 0.01f, x1 + 0.01f, 0.05f, z1 + 0.01f, socle, socle);
    mesh_box(m, x0, 0.05f, z0, x1, h, z1, wall, wall);
    return shape_roof(m, x0, z0, x1, z1, h, rise, type, 0.04f, roof, wall);
}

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

static void amphitheater(mesh *m, unsigned int seed)
{
    oval o = { 1.5f, 1.5f, 1.34f, 1.2f };
    color_t wall = color_vary(SANDSTONE, seed, 0.03f);
    const int segs = 24;
    const float full = (float) (2 * M_PI);
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.004f, color_vary(PAVING, seed, 0.04f));
    float top = oval_arcades(m, o, 0, full, segs, 2, 0.25f, 0.02f, wall, 1);
    // plinth
    oval_band(m, o, 0, full, segs, 0, 0.02f, 0.012f, color_scale(wall, 0.8f));
    // parapet
    float py = top;
    for (int i = 0; i < segs; i++) {
        float b0 = full * i / segs, b1 = full * (i + 1) / segs;
        vec3 p0 = oval_pt(o, b0, 0, 0), p1 = oval_pt(o, b1, 0, 0);
        attic_bay(m, p0, p1, seg_normal(p0, p1), py, 0.07f, 0, color_scale(wall, 0.97f));
    }
    float rim = py + 0.07f;
    oval_ring_top(m, o, -0.05f, 0.0f, 0, full, segs, rim, color_scale(wall, 1.05f));
    // inner face of the parapet
    oval_inner_wall(m, (oval) { o.cx, o.cz, o.rx - 0.05f, o.rz - 0.05f }, 0, full, segs, top - 0.04f, rim, 0.0f,
        color_scale(wall, 0.9f));
    // seats
    oval arena = { o.cx, o.cz, 0.6f, 0.46f };
    oval_seats(m, o, 0.64f, 0.5f, o.rx - 0.04f, o.rz - 0.04f, 0.12f, top - 0.04f, 6, 0, full, segs, SEATS, seed);
    // sand floor, podium wall and the gates of the arena
    oval_floor(m, arena, 0, full, segs, 0.012f, color_vary(SAND, seed, 0.03f));
    oval_inner_wall(m, (oval) { o.cx, o.cz, 0.64f, 0.5f }, 0, full, segs, 0.0f, 0.12f, 0.0f, MARBLE_SHADE);
    int old = mesh_set_detail(m, 1);
    for (int side = 0; side < 2; side++) {
        float x = side ? o.cx + 0.643f : o.cx - 0.643f;
        mesh_quad_out(m, v3(x, 0.012f, o.cz - 0.06f), v3(x, 0.012f, o.cz + 0.06f), v3(x, 0.1f, o.cz + 0.06f),
            v3(x, 0.1f, o.cz - 0.06f), v3(o.cx * 2 - x, 0.05f, o.cz), ARCH_DARK);
        // gladiators' props in the arena
        mesh_box_c(m, o.cx + (side ? 0.25f : -0.25f), o.cz + 0.1f, 0.018f, 0.018f, 0.012f, 0.1f, WOOD_DARK, WOOD_DARK);
    }
    mesh_blob(m, o.cx, 0.03f, o.cz - 0.12f, 0.03f, 0.02f, 0.03f, BRONZE);
    // aisles: darker steps on the seats
    for (int k = 0; k < 8; k++) {
        float a = full * (k + 0.5f) / 8;
        vec3 p0 = oval_pt((oval) { o.cx, o.cz, 0.66f, 0.52f }, a, 0, 0.13f);
        vec3 p1 = oval_pt((oval) { o.cx, o.cz, o.rx - 0.06f, o.rz - 0.06f }, a, 0, top - 0.03f);
        beam(m, v3_add(p0, v3(0, 0.012f, 0)), v3_add(p1, v3(0, 0.012f, 0)), 0.018f, color_scale(SEATS, 0.72f));
    }
    mesh_set_detail(m, old);
    // gates on the long axis, flags on the rim
    arena_gate(m, o.cx + o.rx, o.cz, FACE_EAST, 0.34f, 0.4f, 0.05f, color_scale(wall, 1.04f));
    arena_gate(m, o.cx - o.rx, o.cz, FACE_WEST, 0.34f, 0.4f, 0.05f, color_scale(wall, 1.04f));
    for (int i = 0; i < 8; i++) {
        float a = full * (i + 0.5f) / 8;
        vec3 p = oval_pt(o, a, -0.025f, rim);
        flag_pole(m, p.x, p.z, rim, 0.16f, (i & 1) ? RED_CLOTH : GOLD);
    }
}

// ---------------------------------------------------------------------------------------------
// Colosseum (5x5)

static void colosseum(mesh *m, unsigned int seed)
{
    oval o = { 2.5f, 2.5f, 2.36f, 2.12f };
    color_t wall = color_vary(TRAVERTINE, seed, 0.02f);
    const int segs = 28;
    const float full = (float) (2 * M_PI);
    mesh_flat(m, INSET, INSET, 5 - INSET, 5 - INSET, 0.004f, color_vary(PAVING, seed, 0.04f));
    // travertine pavement ring around the building
    oval_ring_top(m, o, 0.0f, 0.1f, 0, full, segs, 0.008f, color_scale(TRAVERTINE_SHADE, 0.95f));
    float storey = 0.3f;
    float top = oval_arcades(m, o, 0, full, segs, 3, storey, 0.03f, wall, 1);
    oval_band(m, o, 0, full, segs, 0, 0.03f, 0.016f, TRAVERTINE_SHADE);
    // attic with small windows, pilasters and the brackets of the velarium masts
    float attic_h = 0.27f;
    for (int i = 0; i < segs; i++) {
        float b0 = full * i / segs, b1 = full * (i + 1) / segs;
        vec3 p0 = oval_pt(o, b0, 0, 0), p1 = oval_pt(o, b1, 0, 0);
        attic_bay(m, p0, p1, seg_normal(p0, p1), top, attic_h, i & 1, wall);
    }
    float rim = top + attic_h;
    oval_band(m, o, 0, full, segs, rim - 0.03f, 0.03f, 0.022f, color_scale(wall, 1.04f));
    oval_ring_top(m, o, -0.08f, 0.0f, 0, full, segs, rim, color_scale(wall, 0.95f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < segs; i++) {
        float a = full * i / segs;
        vec3 q = oval_pt(o, a, 0.012f, 0);
        beam(m, v3(q.x, top, q.z), v3(q.x, rim - 0.03f, q.z), 0.014f, color_scale(wall, 0.95f));
        // velarium masts
        vec3 p = oval_pt(o, a + full / segs * 0.5f, 0.016f, 0);
        beam(m, v3(p.x, rim - 0.12f, p.z), v3(p.x, rim + 0.2f, p.z), 0.008f, WOOD);
    }
    mesh_set_detail(m, old);
    // inner face of the attic
    oval_inner_wall(m, (oval) { o.cx, o.cz, o.rx - 0.08f, o.rz - 0.08f }, 0, full, segs, top - 0.1f, rim, 0.0f,
        color_scale(wall, 0.86f));
    // tiered seating: three bands separated by walkways
    const int sseg = 24;
    oval arena = { o.cx, o.cz, 0.96f, 0.72f };
    float seat_top = top - 0.06f;
    float rx[4] = { 1.0f, 1.42f, 1.8f, o.rx - 0.06f };
    float rz[4] = { 0.76f, 1.2f, 1.6f, o.rz - 0.06f };
    float ys[4] = { 0.16f, 0.46f, 0.72f, seat_top };
    for (int band = 0; band < 3; band++) {
        float w = 0.04f;
        oval_seats(m, o, rx[band] + (band ? w : 0), rz[band] + (band ? w : 0), rx[band + 1], rz[band + 1],
            ys[band] + (band ? 0.04f : 0), ys[band + 1], band == 2 ? 3 : 4, 0, full, sseg,
            band == 0 ? MARBLE_SHADE : SEATS, seed + (unsigned int) band * 7u);
        if (band) {
            // walkway and wall of the band
            oval ring = { o.cx, o.cz, rx[band], rz[band] };
            oval_ring_top(m, ring, -0.01f, w, 0, full, sseg, ys[band], color_scale(SEATS, 0.9f));
            oval_inner_wall(m, (oval) { o.cx, o.cz, rx[band] + w, rz[band] + w }, 0, full, sseg, ys[band],
                ys[band] + 0.04f, 0.0f, color_scale(wall, 0.85f));
        }
    }
    // arena: sand, podium and the trapdoors of the hypogeum
    oval_floor(m, arena, 0, full, sseg, 0.014f, color_vary(SAND, seed, 0.03f));
    oval_inner_wall(m, (oval) { o.cx, o.cz, rx[0], rz[0] }, 0, full, sseg, 0.0f, ys[0], 0.03f, MARBLE);
    old = mesh_set_detail(m, 1);
    for (int i = -2; i <= 2; i++) {
        mesh_box(m, o.cx + i * 0.26f - 0.05f, 0.014f, o.cz - 0.02f, o.cx + i * 0.26f + 0.05f, 0.018f, o.cz + 0.02f,
            WOOD_DARK, WOOD_DARK);
        mesh_box(m, o.cx + i * 0.26f - 0.02f, 0.014f, o.cz - 0.3f, o.cx + i * 0.26f + 0.02f, 0.018f, o.cz - 0.22f,
            WOOD_DARK, WOOD_DARK);
        mesh_box(m, o.cx + i * 0.26f - 0.02f, 0.014f, o.cz + 0.22f, o.cx + i * 0.26f + 0.02f, 0.018f, o.cz + 0.3f,
            WOOD_DARK, WOOD_DARK);
    }
    // aisles
    for (int k = 0; k < 8; k++) {
        float a = full * (k + 0.5f) / 8;
        for (int band = 0; band < 3; band++) {
            oval ia = { o.cx, o.cz, rx[band] + 0.05f, rz[band] + 0.05f };
            oval oa = { o.cx, o.cz, rx[band + 1] - 0.01f, rz[band + 1] - 0.01f };
            vec3 p0 = oval_pt(ia, a, 0, ys[band] + 0.05f), p1 = oval_pt(oa, a, 0, ys[band + 1] + 0.008f);
            beam(m, p0, p1, 0.02f, color_scale(SEATS, 0.7f));
        }
    }
    mesh_set_detail(m, old);
    // emperor's box on the south side, magistrates' box opposite
    for (int side = 0; side < 2; side++) {
        float z = side ? o.cz + rz[0] + 0.02f : o.cz - rz[0] - 0.02f;
        float d = side ? 1 : -1;
        mesh_box(m, o.cx - 0.2f, 0, fminf(z, z + d * 0.18f), o.cx + 0.2f, ys[0] + 0.05f, fmaxf(z, z + d * 0.18f),
            MARBLE, side ? RED_CLOTH : MARBLE_SHADE);
        old = mesh_set_detail(m, 1);
        for (int c = 0; c < 4; c++) {
            float x = o.cx - 0.18f + c * 0.12f;
            beam(m, v3(x, ys[0] + 0.05f, z + d * 0.02f), v3(x, ys[0] + 0.25f, z + d * 0.02f), 0.01f, MARBLE);
        }
        mesh_set_detail(m, old);
        mesh_box(m, o.cx - 0.22f, ys[0] + 0.25f, fminf(z, z + d * 0.2f), o.cx + 0.22f, ys[0] + 0.28f,
            fmaxf(z, z + d * 0.2f), side ? RED_CLOTH : 0xb8862e, side ? RED_CLOTH : 0xb8862e);
    }
    // four main gates
    arena_gate(m, o.cx + o.rx, o.cz, FACE_EAST, 0.5f, 0.68f, 0.06f, color_scale(wall, 1.03f));
    arena_gate(m, o.cx - o.rx, o.cz, FACE_WEST, 0.5f, 0.68f, 0.06f, color_scale(wall, 1.03f));
    arena_gate(m, o.cx, o.cz + o.rz, FACE_SOUTH, 0.5f, 0.68f, 0.06f, color_scale(wall, 1.03f));
    arena_gate(m, o.cx, o.cz - o.rz, FACE_NORTH, 0.5f, 0.68f, 0.06f, color_scale(wall, 1.03f));
    // banners on the rim
    for (int i = 0; i < 4; i++) {
        float a = (float) (M_PI / 4 + M_PI / 2 * i);
        vec3 p = oval_pt(o, a, -0.04f, rim);
        flag_pole(m, p.x, p.z, rim, 0.3f, RED_CLOTH);
    }
}

// ---------------------------------------------------------------------------------------------
// Theater (2x2): cavea towards -z, stage building at the front (+z)

static void theater(mesh *m, unsigned int seed)
{
    oval o = { 1.0f, 1.34f, 0.9f, 1.2f };
    color_t wall = color_vary(SANDSTONE, seed, 0.03f);
    color_t marble = MARBLE;
    const float a0 = (float) M_PI, a1 = (float) (2 * M_PI);
    const int segs = 12;
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.004f, color_vary(PAVING, seed, 0.04f));
    // the cavea is a half oval clipped to the footprint
    o.rz = 1.24f;
    float top = oval_arcades(m, o, a0, a1, segs, 2, 0.21f, 0.02f, wall, 1);
    oval_band(m, o, a0, a1, segs, 0, 0.02f, 0.01f, color_scale(wall, 0.8f));
    oval_ring_top(m, o, -0.05f, 0.0f, a0, a1, segs, top, color_scale(wall, 1.05f));
    // seats from the orchestra up to the rim
    float orx = 0.32f, orz = 0.36f;
    int rows = 7;
    float y0 = 0.06f, y1 = top - 0.01f;
    oval_seats(m, o, orx, orz, o.rx - 0.05f, o.rz - 0.05f, y0, y1, rows, a0, a1, segs, SEATS, seed);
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
    mesh_box(m, 0.18f, 0, sz0, 1.82f, sh, sz1, marble, color_vary(WOOD, seed, 0.05f));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        float x = 0.35f + i * 0.325f;
        mesh_quad(m, v3(x - 0.04f, 0.015f, sz0 - 0.003f), v3(x + 0.04f, 0.015f, sz0 - 0.003f),
            v3(x + 0.04f, 0.07f, sz0 - 0.003f), v3(x - 0.04f, 0.07f, sz0 - 0.003f), color_scale(marble, 0.7f));
    }
    mesh_set_detail(m, old);
    // scaenae frons: the decorated stage wall facing the audience
    float fz = 1.54f, fh = 0.52f, bz1 = 1.9f;
    color_t frons = color_vary(0xe2d6bc, seed, 0.02f);
    mesh_box(m, 0.14f, 0, fz, 1.86f, fh, bz1, frons, frons);
    // its three doors
    door(m, 1.0f, fz, sh, 0.12f, 0.2f, FACE_NORTH, marble, 0x5a2a2a);
    door(m, 0.55f, fz, sh, 0.08f, 0.15f, FACE_NORTH, marble, WOOD_DARK);
    door(m, 1.45f, fz, sh, 0.08f, 0.15f, FACE_NORTH, marble, WOOD_DARK);
    // two storeys of columns on pedestals with an entablature, statues in niches between them
    static const float CXS[6] = { 0.3f, 0.7f, 0.84f, 1.16f, 1.3f, 1.7f };
    float cz = fz - 0.05f;
    float lv1 = sh + 0.2f;
    for (int i = 0; i < 6; i++) {
        mesh_box_c(m, CXS[i], cz, 0.028f, 0.028f, sh, sh + 0.04f, marble, marble);
        column(m, CXS[i], cz, sh + 0.04f, lv1, 0.018f, COL_CORINTHIAN, marble);
        column(m, CXS[i], cz, lv1 + 0.025f, fh - 0.04f, 0.015f, COL_IONIC, marble);
    }
    mesh_box(m, 0.2f, lv1, fz - 0.075f, 1.8f, lv1 + 0.025f, fz, color_scale(marble, 0.9f), marble);
    mesh_box(m, 0.16f, fh - 0.04f, fz - 0.075f, 1.84f, fh, fz, color_scale(marble, 0.9f), marble);
    old = mesh_set_detail(m, 1);
    static const float NX[5] = { 0.42f, 0.58f, 1.0f, 1.42f, 1.58f };
    for (int i = 0; i < 5; i++) {
        float x = NX[i];
        mesh_quad(m, v3(x - 0.035f, lv1 + 0.05f, fz - 0.003f), v3(x + 0.035f, lv1 + 0.05f, fz - 0.003f),
            v3(x + 0.035f, fh - 0.08f, fz - 0.003f), v3(x - 0.035f, fh - 0.08f, fz - 0.003f), color_scale(frons, 0.7f));
        float r[] = { 0.025f, 0.022f, 0.016f, 0.02f, 0.0f };
        float h[] = { 0, 0.03f, 0.08f, 0.1f, 0.125f };
        shape_lathe(m, x, lv1 + 0.05f, fz - 0.03f, r, h, 5, 6, marble, 0);
        mesh_blob(m, x, lv1 + 0.19f, fz - 0.03f, 0.014f, 0.017f, 0.014f, marble);
    }
    mesh_set_detail(m, old);
    // wooden roof over the stage
    vec3 r0 = v3(0.14f, fh + 0.02f, fz), r1 = v3(1.86f, fh + 0.02f, fz);
    vec3 r2 = v3(1.86f, fh - 0.06f, sz0 + 0.06f), r3 = v3(0.14f, fh - 0.06f, sz0 + 0.06f);
    mesh_quad_out(m, r0, r1, r2, r3, v3(1, 0, fz), color_vary(TERRACOTTA, seed, 0.05f));
    mesh_quad_out(m, v3_add(r0, v3(0, -0.015f, 0)), v3_add(r1, v3(0, -0.015f, 0)), v3_add(r2, v3(0, -0.015f, 0)),
        v3_add(r3, v3(0, -0.015f, 0)), v3(1, 2, fz), WOOD_DARK);
    for (int side = 0; side < 2; side++) {
        float x = side ? 1.86f : 0.14f;
        mesh_tri_out(m, v3(x, fh + 0.02f, fz), v3(x, fh - 0.06f, sz0 + 0.06f), v3(x, fh - 0.06f, fz),
            v3(side ? 0 : 2.0f, fh, fz), frons);
    }
    // the back of the stage building faces the street
    shape_roof(m, 0.14f, fz, 1.86f, bz1, fh, 0.08f, SHAPE_ROOF_GABLE_X, 0.03f, color_vary(TERRACOTTA, seed, 0.05f),
        frons);
    for (int i = 0; i < 4; i++) {
        float x = 0.35f + i * 0.433f;
        if (i == 1 || i == 2) {
            door(m, x, bz1, 0, 0.09f, 0.18f, FACE_SOUTH, marble, ARCH_DARK);
        } else {
            window(m, x, bz1, 0.08f, 0.06f, 0.1f, FACE_SOUTH, marble);
        }
        window(m, x, bz1, 0.32f, 0.06f, 0.1f, FACE_SOUTH, marble);
    }
    box_windows(m, 0.14f, fz, 1.86f, bz1, 0.3f, 0.05f, 0.09f, 0.3f, FACES_EAST | FACES_WEST, marble);
    // posters and flags
    flag_pole(m, 0.2f, bz1 + 0.02f, 0, 0.6f, RED_CLOTH);
    flag_pole(m, 1.8f, bz1 + 0.02f, 0, 0.6f, 0x3e6fa8);
}

// ---------------------------------------------------------------------------------------------
// Hippodrome (three parts of 5x5 along x; the first has the starting gates, the last the curve)

/** Straight stand along x from x0 to x1: seats rising away from the track, arcaded outer wall */
static void stand(mesh *m, float x0, float x1, int north, int bays, color_t wall, unsigned int seed)
{
    float zt = north ? 0.9f : 4.1f;      // edge of the track
    float zo = north ? 0.08f : 4.92f;    // outer wall
    float d = north ? -1.0f : 1.0f;      // direction away from the track
    float h = 0.56f;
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
        bay(m, p0, p1, n, 0.02f, 0.27f, 0.58f, 0.5f, wall, ARCH_DARK);
        bay(m, p0, p1, n, 0.29f, 0.27f, 0.5f, 0.42f, wall, color_scale(ARCH_DARK, 1.4f));
        attic_bay(m, p0, p1, n, 0.56f, 0.04f, 0, wall);
        int old = mesh_set_detail(m, 1);
        beam(m, v3(xa, 0.02f, zo + d * 0.01f), v3(xa, 0.58f, zo + d * 0.01f), 0.014f, color_scale(wall, 0.95f));
        mesh_set_detail(m, old);
    }
    mesh_box(m, x0, 0.27f, fminf(zo, zo + d * 0.018f), x1, 0.295f, fmaxf(zo, zo + d * 0.018f), wall, wall);
    mesh_box(m, x0, 0, fminf(zo, zo + d * 0.014f), x1, 0.02f, fmaxf(zo, zo + d * 0.014f), color_scale(wall, 0.8f),
        color_scale(wall, 0.8f));
    mesh_box(m, x0, 0.57f, fminf(zo, zo + d * 0.02f), x1, 0.6f, fmaxf(zo, zo + d * 0.02f), wall, wall);
}

/** Closing wall at the end of a straight stand */
static void stand_end(mesh *m, float x, int north, int facing_plus_x, color_t wall)
{
    float zt = north ? 0.9f : 4.1f, zo = north ? 0.08f : 4.92f;
    vec3 out = v3(facing_plus_x ? x + 1 : x - 1, 0.2f, (zt + zo) / 2);
    float z0 = fminf(zt, zo), z1 = fmaxf(zt, zo);
    mesh_quad_out(m, v3(x, 0, z0), v3(x, 0, z1), v3(x, 0.6f, z1), v3(x, 0.6f, z0), out, wall);
}

static void meta(mesh *m, float x, float z, float dir)
{
    // turning posts: three gilded cones on a half-round base
    float r[] = { 0.2f, 0.2f, 0.18f };
    float h[] = { 0, 0.12f, 0.15f };
    shape_lathe(m, x, 0, z, r, h, 3, 10, MARBLE_SHADE, 2);
    for (int i = -1; i <= 1; i++) {
        float cx = x + dir * 0.06f * (1 - (float) (i * i)), cz = z + i * 0.11f;
        mesh_cylinder(m, cx, cz, 0.035f, 0.15f, 0.45f, 6, BRONZE, 0);
        mesh_cone(m, cx, cz, 0.045f, 0.45f, 0.62f, 6, GOLD);
    }
}

static void obelisk(mesh *m, float x, float z, float y)
{
    mesh_box_c(m, x, z, 0.12f, 0.12f, y, y + 0.08f, MARBLE_SHADE, MARBLE);
    mesh_box_c(m, x, z, 0.1f, 0.1f, y + 0.08f, y + 0.12f, BRONZE, BRONZE);
    // tapering shaft
    float b = 0.07f, t = 0.045f, y0 = y + 0.12f, y1 = y + 1.12f;
    color_t c = 0xc8a878;
    vec3 in = v3(x, (y0 + y1) / 2, z);
    for (int k = 0; k < 4; k++) {
        float sx0 = (k == 0 || k == 3) ? -1.0f : 1.0f, sz0 = k < 2 ? -1.0f : 1.0f;
        float sx1 = (k == 0 || k == 1) ? 1.0f : -1.0f, sz1 = (k == 1 || k == 2) ? 1.0f : -1.0f;
        (void) sz1;
        int j = (k + 1) & 3;
        float jx = (j == 0 || j == 3) ? -1.0f : 1.0f, jz = j < 2 ? -1.0f : 1.0f;
        (void) sx1;
        mesh_quad_out(m, v3(x + sx0 * b, y0, z + sz0 * b), v3(x + jx * b, y0, z + jz * b),
            v3(x + jx * t, y1, z + jz * t), v3(x + sx0 * t, y1, z + sz0 * t), in, c);
    }
    vec3 apex = v3(x, y1 + 0.08f, z);
    for (int k = 0; k < 4; k++) {
        int j = (k + 1) & 3;
        float kx = (k == 0 || k == 3) ? -1.0f : 1.0f, kz = k < 2 ? -1.0f : 1.0f;
        float jx = (j == 0 || j == 3) ? -1.0f : 1.0f, jz = j < 2 ? -1.0f : 1.0f;
        mesh_tri_out(m, v3(x + kx * t, y1, z + kz * t), v3(x + jx * t, y1, z + jz * t), apex, in, GOLD);
    }
    int old = mesh_set_detail(m, 1);
    // hieroglyph bands
    for (int i = 0; i < 4; i++) {
        float yy = y0 + 0.15f + i * 0.2f;
        float w = b - (b - t) * (yy - y0) / (y1 - y0) + 0.002f;
        mesh_box_c(m, x, z, w, w, yy, yy + 0.012f, color_scale(c, 0.75f), c);
    }
    mesh_set_detail(m, old);
}

static void lap_counter(mesh *m, float x, float z, float y, int dolphins)
{
    int old = mesh_set_detail(m, 1);
    beam(m, v3(x - 0.2f, y, z), v3(x - 0.2f, y + 0.3f, z), 0.014f, MARBLE);
    beam(m, v3(x + 0.2f, y, z), v3(x + 0.2f, y + 0.3f, z), 0.014f, MARBLE);
    beam(m, v3(x - 0.22f, y + 0.3f, z), v3(x + 0.22f, y + 0.3f, z), 0.016f, MARBLE);
    for (int i = 0; i < 7; i++) {
        float px = x - 0.18f + i * 0.06f;
        if (dolphins) {
            beam(m, v3(px - 0.012f, y + 0.36f, z), v3(px + 0.012f, y + 0.31f, z), 0.01f, BRONZE);
            beam(m, v3(px - 0.012f, y + 0.36f, z), v3(px - 0.02f, y + 0.4f, z), 0.007f, BRONZE);
        } else {
            mesh_blob(m, px, y + 0.34f, z, 0.016f, 0.024f, 0.016f, GOLD);
        }
    }
    mesh_set_detail(m, old);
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
    stand(m, stx0, sx1, 1, bays, wall, seed);
    stand(m, stx0, sx1, 0, bays, wall, seed + 1);
    if (first) {
        stand_end(m, stx0, 1, 0, wall);
        stand_end(m, stx0, 0, 0, wall);
    }
    if (last) {
        // curved end (sphendone)
        oval c = { curve, 2.5f, 2.42f, 2.42f };
        float a0 = (float) (-M_PI / 2), a1 = (float) (M_PI / 2);
        const int segs = 10;
        oval_seats(m, c, 1.64f, 1.64f, 2.37f, 2.37f, 0.1f, 0.52f, 6, a0, a1, segs, SEATS, seed);
        oval_inner_wall(m, (oval) { curve, 2.5f, 1.6f, 1.6f }, a0, a1, segs, 0.0f, 0.1f, 0.04f, MARBLE_SHADE);
        float top = oval_arcades(m, c, a0, a1, segs, 2, 0.27f, 0.02f, wall, 1);
        oval_ring_top(m, c, -0.05f, 0.0f, a0, a1, segs, top + 0.04f, color_scale(wall, 1.05f));
        oval_inner_wall(m, (oval) { curve, 2.5f, 2.37f, 2.37f }, a0, a1, segs, top - 0.04f, top + 0.04f, 0.0f,
            color_scale(wall, 0.9f));
        for (int i = 0; i < segs; i++) {
            float b0 = a0 + (a1 - a0) * i / segs, b1 = a0 + (a1 - a0) * (i + 1) / segs;
            vec3 p0 = oval_pt(c, b0, 0, 0), p1 = oval_pt(c, b1, 0, 0);
            attic_bay(m, p0, p1, seg_normal(p0, p1), top, 0.04f, 0, wall);
        }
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
        for (int side = 0; side < 2; side++) {
            float z0 = side ? 3.9f : 0.08f, z1 = side ? 4.92f : 1.1f;
            mesh_box(m, INSET, 0, z0, stx0 + 0.04f, 0.66f, z1, color_scale(wall, 0.96f), wall);
            shape_roof(m, INSET, z0, stx0 + 0.04f, z1, 0.66f, 0.1f, SHAPE_ROOF_HIP, 0.03f, TERRACOTTA, wall);
            window(m, stx0 + 0.04f, (z0 + z1) / 2, 0.42f, 0.06f, 0.1f, FACE_EAST, wall);
            window(m, INSET, (z0 + z1) / 2, 0.42f, 0.06f, 0.1f, FACE_WEST, wall);
            flag_pole(m, (INSET + stx0) / 2, (z0 + z1) / 2, 0.76f, 0.3f, side ? 0x3e6fa8 : 0x3f8a3a);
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
    // spina with its water channel, monuments and the turning posts
    float spx0 = first ? 1.3f : 0.0f, spx1 = last ? curve - 0.2f : 5.0f;
    if (spx1 > spx0) {
        mesh_box(m, spx0, 0, 2.36f, spx1, 0.1f, 2.64f, MARBLE_SHADE, MARBLE);
        mesh_flat(m, spx0 + (first ? 0.05f : 0), 2.42f, spx1 - (last ? 0.05f : 0), 2.58f, 0.104f, WATER);
    }
    if (first) {
        meta(m, 1.15f, 2.5f, -1);
        lap_counter(m, 2.2f, 2.5f, 0.1f, 0);
        // a shrine on the spina
        if (!last) {
            colonnade(m, 3.3f, 2.42f, 3.6f, 2.42f, 2, 0.1f, 0.34f, 0.015f, COL_TUSCAN, MARBLE);
            colonnade(m, 3.3f, 2.58f, 3.6f, 2.58f, 2, 0.1f, 0.34f, 0.015f, COL_TUSCAN, MARBLE);
            shape_roof(m, 3.27f, 2.39f, 3.63f, 2.61f, 0.34f, 0.08f, SHAPE_ROOF_GABLE_X, 0.02f, TERRACOTTA, MARBLE);
        }
    }
    if (last) {
        meta(m, curve - 0.05f, 2.5f, 1);
        lap_counter(m, first ? 1.75f : 1.2f, 2.5f, 0.1f, 1);
    }
    if (!first && !last) {
        obelisk(m, 2.5f, 2.5f, 0.1f);
        // statues and a temple on the spina
        for (int side = -1; side <= 1; side += 2) {
            float x = 2.5f + side * 1.2f;
            mesh_box_c(m, x, 2.5f, 0.05f, 0.05f, 0.1f, 0.24f, MARBLE, MARBLE);
            int old = mesh_set_detail(m, 1);
            mesh_blob(m, x, 0.33f, 2.5f, 0.035f, 0.09f, 0.035f, BRONZE);
            mesh_blob(m, x, 0.44f, 2.5f, 0.022f, 0.026f, 0.022f, BRONZE);
            mesh_set_detail(m, old);
        }
        // emperor's box (pulvinar) on the north stand
        float px = 2.5f;
        mesh_box(m, px - 0.36f, 0.1f, 0.62f, px + 0.36f, 0.36f, 0.92f, MARBLE, MARBLE);
        colonnade(m, px - 0.32f, 0.9f, px + 0.32f, 0.9f, 4, 0.36f, 0.66f, 0.02f, COL_CORINTHIAN, MARBLE);
        shape_temple_roof(m, px - 0.36f, 0.4f, px + 0.36f, 0.94f, 0.66f, 0.18f, 1, TERRACOTTA, MARBLE);
        int old = mesh_set_detail(m, 1);
        mesh_box(m, px - 0.3f, 0.36f, 0.86f, px + 0.3f, 0.42f, 0.92f, 0x6a2a8a, 0x6a2a8a);
        mesh_set_detail(m, old);
    }
}

// ---------------------------------------------------------------------------------------------
// Schools and workshops of the performers

static void lion(mesh *m, float x, float z, float y, float s, int face, int lying)
{
    float fx = FACE_X[face & 3], fz = FACE_Z[face & 3];
#define LP(fw, up, sd) v3(x + fx * (fw) * s + fz * (sd) * s, y + (up) * s, z + fz * (fw) * s - fx * (sd) * s)
    float body_y = lying ? 0.1f : 0.2f;
    float rxb = fabsf(fx) * 0.17f + fabsf(fz) * 0.07f, rzb = fabsf(fz) * 0.17f + fabsf(fx) * 0.07f;
    mesh_blob(m, x, y + body_y * s, z, rxb * s, 0.065f * s, rzb * s, LION);
    vec3 head = LP(0.17f, body_y + 0.07f, 0);
    mesh_blob(m, head.x, head.y, head.z, 0.075f * s, 0.08f * s, 0.075f * s, MANE);
    int old = mesh_set_detail(m, 1);
    beam(m, LP(0.2f, body_y + 0.05f, 0), LP(0.26f, body_y + 0.04f, 0), 0.025f * s, LION);
    for (int k = 0; k < 4; k++) {
        float fw = (k & 2) ? 0.11f : -0.11f, sd = (k & 1) ? 0.045f : -0.045f;
        if (lying) {
            beam(m, LP(fw, 0.03f, sd), LP(fw + 0.08f, 0.02f, sd), 0.02f * s, LION);
        } else {
            beam(m, LP(fw, body_y, sd), LP(fw, 0.0f, sd), 0.022f * s, LION);
        }
    }
    beam(m, LP(-0.16f, body_y + 0.02f, 0), LP(-0.27f, body_y - 0.06f, 0.03f), 0.012f * s, LION);
    beam(m, LP(-0.27f, body_y - 0.06f, 0.03f), LP(-0.3f, body_y - 0.08f, 0.03f), 0.016f * s, MANE);
    mesh_set_detail(m, old);
#undef LP
}

/** Bars from (x0, z0) to (x1, z1) between the heights y0 and y1, with top and bottom rails */
static void bars(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, float spacing)
{
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    int n = (int) (len / spacing);
    float tx = (x1 - x0) / len * 0.006f, tz = (z1 - z0) / len * 0.006f;
    for (int i = 1; i < n; i++) {
        float t = (float) i / n;
        float x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t;
        vec3 a = v3(x - tx, y0, z - tz), b = v3(x + tx, y0, z + tz), c = v3(x + tx, y1, z + tz), d = v3(x - tx, y1, z - tz);
        mesh_quad_out(m, a, b, c, d, v3(x + tz, y0, z - tx), IRON);
        mesh_quad_out(m, a, b, c, d, v3(x - tz, y0, z + tx), IRON);
    }
    beam(m, v3(x0, y1, z0), v3(x1, y1, z1), 0.012f, IRON);
    beam(m, v3(x0, y0 + 0.02f, z0), v3(x1, y0 + 0.02f, z1), 0.01f, IRON);
}

/** Cage with a stone back wall on the east (x1), barred on the other sides and open to the sky */
static void cage(mesh *m, float x0, float z0, float x1, float z1, float h, unsigned int seed)
{
    color_t stone = color_vary(SANDSTONE, seed, 0.03f);
    mesh_box(m, x0, 0, z0, x1, 0.05f, z1, STONE, color_vary(SAND, seed, 0.04f));
    // back wall with a door to the den, low curbs, bars
    mesh_box(m, x1 - 0.06f, 0.05f, z0, x1, h + 0.06f, z1, stone, stone);
    door(m, x1 - 0.06f, (z0 + z1) / 2, 0.05f, 0.12f, 0.16f, FACE_WEST, STONE, ARCH_DARK);
    mesh_box(m, x0, 0.05f, z0, x1 - 0.06f, 0.1f, z0 + 0.04f, stone, stone);
    mesh_box(m, x0, 0.05f, z1 - 0.04f, x1 - 0.06f, 0.1f, z1, stone, stone);
    mesh_box(m, x0, 0.05f, z0 + 0.04f, x0 + 0.04f, 0.1f, z1 - 0.04f, stone, stone);
    bars(m, x0 + 0.02f, z0 + 0.02f, x0 + 0.02f, z1 - 0.02f, 0.1f, h, 0.08f);
    bars(m, x0 + 0.02f, z0 + 0.02f, x1 - 0.06f, z0 + 0.02f, 0.1f, h, 0.08f);
    bars(m, x0 + 0.02f, z1 - 0.02f, x1 - 0.06f, z1 - 0.02f, 0.1f, h, 0.08f);
    // iron bars across the top, a shade roof along the back wall
    int old = mesh_set_detail(m, 1);
    for (int i = 1; i < 5; i++) {
        float z = z0 + (z1 - z0) * i / 5;
        beam(m, v3(x0 + 0.02f, h, z), v3(x1 - 0.06f, h, z), 0.006f, IRON);
    }
    mesh_set_detail(m, old);
    float sx = x1 - 0.06f - (x1 - x0) * 0.35f;
    vec3 a = v3(x1 - 0.06f, h + 0.06f, z0), b = v3(x1 - 0.06f, h + 0.06f, z1);
    vec3 c = v3(sx, h + 0.01f, z1), d = v3(sx, h + 0.01f, z0);
    color_t roof = color_vary(TERRACOTTA, seed, 0.05f);
    mesh_quad_out(m, a, b, c, d, v3(x1, 0, (z0 + z1) / 2), roof);
    mesh_quad_out(m, a, b, c, d, v3(x1, 2, (z0 + z1) / 2), WOOD_DARK);
    shape_cornice(m, x1 - 0.06f, z0, x1, z1, h + 0.06f, 0.02f, 0.008f, stone);
    // rocks to lie on and a water basin
    mesh_blob(m, x1 - 0.25f, 0.07f, z0 + 0.22f, 0.14f, 0.07f, 0.1f, ROCK);
    mesh_box(m, x0 + 0.08f, 0.05f, z1 - 0.2f, x0 + 0.24f, 0.09f, z1 - 0.08f, STONE, WATER);
}

static void lion_house(mesh *m, unsigned int seed)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.004f, color_vary(SAND, seed, 0.04f));
    // keeper's house
    color_t wall = color_vary(SANDSTONE, seed, 0.03f);
    block(m, 0.1f, 0.1f, 1.3f, 1.3f, 0.4f, wall, color_vary(TERRACOTTA, seed + 1, 0.05f), SHAPE_ROOF_GABLE_X, 0.2f);
    box_windows(m, 0.1f, 0.1f, 1.3f, 1.3f, 0.2f, 0.06f, 0.1f, 0.4f, FACES_NORTH | FACES_WEST | FACES_EAST,
        MARBLE_SHADE);
    door(m, 0.7f, 1.3f, 0.05f, 0.12f, 0.2f, FACE_SOUTH, MARBLE_SHADE, WOOD_DARK);
    window(m, 0.33f, 1.3f, 0.2f, 0.06f, 0.1f, FACE_SOUTH, MARBLE_SHADE);
    window(m, 1.07f, 1.3f, 0.2f, 0.06f, 0.1f, FACE_SOUTH, MARBLE_SHADE);
    int old = mesh_set_detail(m, 1);
    // a gilded lion head over the door
    mesh_blob(m, 0.7f, 0.33f, 1.31f, 0.05f, 0.05f, 0.02f, GOLD);
    mesh_set_detail(m, old);
    // two big cages along the east side, a small one along the south
    cage(m, 1.5f, 0.1f, 2.92f, 1.4f, 0.34f, seed);
    cage(m, 1.5f, 1.58f, 2.92f, 2.9f, 0.34f, seed + 1);
    lion(m, 2.1f, 0.7f, 0.05f, 1.25f, FACE_WEST, 0);
    lion(m, 2.55f, 0.35f, 0.12f, 1.1f, FACE_SOUTH, 1);
    lion(m, 2.25f, 2.25f, 0.05f, 1.2f, FACE_NORTH, 1);
    old = mesh_set_detail(m, 1);
    mesh_blob(m, 1.8f, 0.08f, 1.0f, 0.045f, 0.03f, 0.035f, MEAT);
    mesh_blob(m, 1.75f, 0.08f, 1.95f, 0.045f, 0.03f, 0.035f, MEAT);
    mesh_set_detail(m, old);
    // yard: a transport cage on a cart, water trough, meat on a block, a palm
    float cx = 0.55f, cz = 2.1f;
    mesh_box(m, cx - 0.25f, 0.1f, cz - 0.16f, cx + 0.25f, 0.14f, cz + 0.16f, WOOD, WOOD);
    for (int side = -1; side <= 1; side += 2) {
        mesh_blob(m, cx - 0.12f, 0.08f, cz + side * 0.18f, 0.08f, 0.08f, 0.015f, WOOD_DARK);
        mesh_blob(m, cx + 0.14f, 0.08f, cz + side * 0.18f, 0.08f, 0.08f, 0.015f, WOOD_DARK);
    }
    bars(m, cx - 0.22f, cz - 0.13f, cx + 0.22f, cz - 0.13f, 0.14f, 0.36f, 0.07f);
    bars(m, cx - 0.22f, cz + 0.13f, cx + 0.22f, cz + 0.13f, 0.14f, 0.36f, 0.07f);
    mesh_box(m, cx - 0.25f, 0.36f, cz - 0.16f, cx + 0.25f, 0.38f, cz + 0.16f, WOOD_DARK, WOOD);
    lion(m, cx, cz, 0.14f, 0.9f, FACE_EAST, 1);
    mesh_box(m, 0.2f, 0, 2.72f, 0.6f, 0.07f, 2.84f, STONE, WATER);
    mesh_box_c(m, 1.15f, 1.6f, 0.06f, 0.06f, 0, 0.12f, WOOD_DARK, WOOD);
    old = mesh_set_detail(m, 1);
    mesh_blob(m, 1.15f, 0.14f, 1.6f, 0.05f, 0.025f, 0.04f, MEAT);
    mesh_set_detail(m, old);
    shape_barrel(m, 1.2f, 1.42f, 0, 0.035f, 0.08f, WOOD);
    shape_palm(m, 1.2f, 2.7f, 0, 0.45f, LEAF, WOOD_DARK, seed);
}

static void gladiator(mesh *m, float x, float z, float s, color_t tunic, float yaw_s, float yaw_c)
{
    // a small fighter with shield and sword (facing yaw)
    float r[] = { 0.03f * s, 0.028f * s, 0.035f * s, 0.032f * s };
    float h[] = { 0.0f, 0.09f * s, 0.1f * s, 0.17f * s };
    shape_lathe(m, x, 0, z, r, h, 4, 6, SKIN, 0);
    mesh_box_c(m, x, z, 0.04f * s, 0.04f * s, 0.07f * s, 0.11f * s, tunic, tunic);
    mesh_box_c(m, x, z, 0.02f * s, 0.02f * s, 0.17f * s, 0.215f * s, IRON, IRON);
    int old = mesh_set_detail(m, 1);
    vec3 sh = v3(x + yaw_c * 0.035f * s - yaw_s * 0.03f * s, 0.12f * s, z + yaw_s * 0.035f * s + yaw_c * 0.03f * s);
    mesh_blob(m, sh.x, sh.y, sh.z, 0.012f * s + fabsf(yaw_s) * 0.03f * s, 0.05f * s, 0.012f * s + fabsf(yaw_c) * 0.03f * s,
        RED_CLOTH);
    vec3 hand = v3(x + yaw_c * 0.04f * s + yaw_s * 0.04f * s, 0.13f * s, z + yaw_s * 0.04f * s - yaw_c * 0.04f * s);
    beam(m, hand, v3(hand.x + yaw_c * 0.08f * s, hand.y + 0.04f * s, hand.z + yaw_s * 0.08f * s), 0.005f * s, 0xc8c8cc);
    mesh_set_detail(m, old);
}

static void gladiator_school(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(SANDSTONE, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.004f, color_vary(0xa8946c, seed, 0.04f));
    // barracks along the back with a colonnade in front of the cells
    float bz1 = 0.82f;
    block(m, 0.1f, 0.1f, 2.9f, bz1, 0.42f, wall, roof, SHAPE_ROOF_GABLE_X, 0.2f);
    box_windows(m, 0.1f, 0.1f, 2.9f, bz1, 0.24f, 0.05f, 0.08f, 0.35f, FACES_NORTH, MARBLE_SHADE);
    box_windows(m, 0.1f, 0.1f, 2.9f, bz1, 0.2f, 0.05f, 0.1f, 0.3f, FACES_EAST | FACES_WEST, MARBLE_SHADE);
    for (int i = 0; i < 7; i++) {
        float x = 0.3f + i * 0.4f;
        if (i & 1) {
            door(m, x, bz1, 0.05f, 0.08f, 0.17f, FACE_SOUTH, MARBLE_SHADE, WOOD_DARK);
        } else {
            wall_quad(m, x, bz1, FACE_SOUTH, -0.04f, 0.04f, 0.05f, 0.22f, 0.004f, WOOD_DARK);
        }
    }
    colonnade(m, 0.16f, bz1 + 0.17f, 2.84f, bz1 + 0.17f, 8, 0.0f, 0.34f, 0.02f, COL_TUSCAN, PLASTER);
    mesh_box(m, 0.12f, 0.34f, bz1 + 0.14f, 2.88f, 0.37f, bz1 + 0.2f, PLASTER, PLASTER);
    vec3 a = v3(0.1f, 0.44f, bz1), b = v3(2.9f, 0.44f, bz1), c = v3(2.9f, 0.37f, bz1 + 0.22f), d = v3(0.1f, 0.37f, bz1 + 0.22f);
    mesh_quad_out(m, a, b, c, d, v3(1.5f, 0, bz1), roof);
    mesh_quad_out(m, a, b, c, d, v3(1.5f, 2, bz1), color_scale(roof, 0.6f));
    // side wing with the trainer's house
    block(m, 2.2f, bz1 + 0.24f, 2.9f, 1.9f, 0.4f, color_scale(wall, 1.03f), roof, SHAPE_ROOF_HIP, 0.18f);
    box_windows(m, 2.2f, bz1 + 0.24f, 2.9f, 1.9f, 0.2f, 0.05f, 0.1f, 0.3f, FACES_EAST | FACES_SOUTH, MARBLE_SHADE);
    door(m, 2.2f, 1.5f, 0.05f, 0.08f, 0.17f, FACE_WEST, MARBLE_SHADE, WOOD_DARK);
    // oval practice arena with a wooden barrier
    oval ar = { 1.1f, 1.95f, 0.85f, 0.7f };
    oval_floor(m, ar, 0, (float) (2 * M_PI), 16, 0.01f, color_vary(SAND, seed, 0.03f));
    for (int i = 0; i < 16; i++) {
        float a0 = (float) (2 * M_PI * i / 16), a1 = (float) (2 * M_PI * (i + 1) / 16);
        vec3 p0 = oval_pt(ar, a0, 0, 0), p1 = oval_pt(ar, a1, 0, 0);
        vec3 n = seg_normal(p0, p1);
        vec3 q0 = v3(p0.x + n.x * 0.025f, 0, p0.z + n.z * 0.025f), q1 = v3(p1.x + n.x * 0.025f, 0, p1.z + n.z * 0.025f);
        color_t wc = color_vary(WOOD, seed + (unsigned int) i, 0.06f);
        vec3 up = v3(0, 0.1f, 0);
        mesh_quad_out(m, p0, p1, v3_add(p1, up), v3_add(p0, up), v3(ar.cx, 0.05f, ar.cz), wc);
        mesh_quad_out(m, q0, q1, v3_add(q1, up), v3_add(q0, up), v3(ar.cx, 0.05f, ar.cz), color_scale(wc, 0.8f));
        mesh_quad_out(m, v3_add(p0, up), v3_add(p1, up), v3_add(q1, up), v3_add(q0, up), v3(ar.cx, -1, ar.cz), wc);
        if (i % 4 == 0) {
            int old = mesh_set_detail(m, 1);
            beam(m, v3(q0.x, 0, q0.z), v3(q0.x, 0.14f, q0.z), 0.012f, WOOD_DARK);
            mesh_set_detail(m, old);
        }
    }
    // training posts and fighters
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        float x = 0.6f + i * 0.5f, z = 1.75f + (i & 1) * 0.12f;
        beam(m, v3(x, 0, z), v3(x, 0.2f, z), 0.016f, WOOD_DARK);
        beam(m, v3(x - 0.05f, 0.15f, z), v3(x + 0.05f, 0.15f, z), 0.01f, WOOD_DARK);
    }
    mesh_set_detail(m, old);
    gladiator(m, 0.95f, 2.2f, 1.0f, RED_CLOTH, 0, 1);
    gladiator(m, 1.15f, 2.2f, 1.0f, 0x3e6fa8, 0, -1);
    gladiator(m, 1.45f, 1.85f, 1.0f, 0x6e5a3a, 1, 0);
    // weapon racks with shields and spears, a water trough
    old = mesh_set_detail(m, 1);
    for (int k = 0; k < 2; k++) {
        float z = 2.25f + k * 0.35f;
        float x = 2.6f;
        beam(m, v3(x - 0.15f, 0, z), v3(x - 0.15f, 0.22f, z), 0.01f, WOOD_DARK);
        beam(m, v3(x + 0.15f, 0, z), v3(x + 0.15f, 0.22f, z), 0.01f, WOOD_DARK);
        beam(m, v3(x - 0.17f, 0.2f, z), v3(x + 0.17f, 0.2f, z), 0.01f, WOOD_DARK);
        for (int s = 0; s < 3; s++) {
            float sx = x - 0.1f + s * 0.1f;
            if (k == 0) {
                mesh_box_c(m, sx, z + 0.02f, 0.035f, 0.008f, 0.06f, 0.18f, s == 1 ? 0xb8862e : RED_CLOTH, RED_CLOTH);
            } else {
                beam(m, v3(sx, 0, z + 0.03f), v3(sx + 0.03f, 0.3f, z - 0.01f), 0.006f, WOOD);
            }
        }
    }
    mesh_set_detail(m, old);
    mesh_box(m, 0.15f, 0, 2.7f, 0.5f, 0.08f, 2.82f, STONE, WATER);
    flag_pole(m, 2.85f, 2.85f, 0, 0.6f, RED_CLOTH);
}

static void mask(mesh *m, float x, float y, float z, float s, color_t c, int sad)
{
    mesh_blob(m, x, y, z, 0.03f * s, 0.038f * s, 0.01f * s, c);
    color_t dark = 0x2a2020;
    mesh_box_c(m, x - 0.011f * s, z + 0.008f * s, 0.006f * s, 0.004f, y + 0.008f * s, y + 0.016f * s, dark, dark);
    mesh_box_c(m, x + 0.011f * s, z + 0.008f * s, 0.006f * s, 0.004f, y + 0.008f * s, y + 0.016f * s, dark, dark);
    float my = sad ? y - 0.02f * s : y - 0.016f * s;
    mesh_box_c(m, x, z + 0.008f * s, 0.012f * s, 0.004f, my, my + 0.008f * s, dark, dark);
}

static void actor_colony(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.004f, color_vary(PAVING, seed, 0.04f));
    // the troupe's house: two storeys with a balcony
    float hx1 = 1.75f;
    block(m, 0.1f, 0.1f, hx1, 2.9f, 0.5f, wall, roof, SHAPE_ROOF_GABLE_Z, 0.22f);
    box_windows(m, 0.1f, 0.1f, hx1, 2.9f, 0.08f, 0.06f, 0.1f, 0.42f, FACES_WEST | FACES_NORTH | FACES_SOUTH,
        MARBLE_SHADE);
    box_windows(m, 0.1f, 0.1f, hx1, 2.9f, 0.32f, 0.06f, 0.1f, 0.42f, FACES_ALL, MARBLE_SHADE);
    door(m, hx1, 1.5f, 0.05f, 0.1f, 0.19f, FACE_EAST, MARBLE_SHADE, 0x7a2a3a);
    door(m, hx1, 0.6f, 0.05f, 0.08f, 0.17f, FACE_EAST, MARBLE_SHADE, WOOD_DARK);
    // balcony along the yard
    mesh_box(m, hx1, 0.28f, 0.3f, hx1 + 0.12f, 0.3f, 2.7f, WOOD, WOOD);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i <= 8; i++) {
        float z = 0.3f + 2.4f * i / 8;
        beam(m, v3(hx1 + 0.11f, 0, z), v3(hx1 + 0.11f, 0.28f, z), 0.008f, WOOD_DARK);
    }
    mesh_box(m, hx1 + 0.105f, 0.36f, 0.3f, hx1 + 0.12f, 0.375f, 2.7f, WOOD_DARK, WOOD_DARK);
    // comedy and tragedy masks over the door
    mask(m, hx1 + 0.012f, 0.32f, 1.42f, 1.4f, 0xe8d8a8, 0);
    mask(m, hx1 + 0.012f, 0.32f, 1.58f, 1.4f, 0xd8c0c0, 1);
    mesh_set_detail(m, old);
    // rehearsal stage in the yard
    float sx0 = 2.02f, sx1 = 2.9f, sz0 = 0.5f, sz1 = 2.4f, sh = 0.16f;
    mesh_box(m, sx0, 0, sz0, sx1, sh, sz1, color_vary(WOOD_DARK, seed, 0.05f), color_vary(WOOD, seed, 0.05f));
    shape_stairs(m, sx0 - 0.1f, 1.3f, sx0, 1.6f, 0, sh, FACE_WEST, 3, WOOD);
    // painted backdrop with columns and a curtain
    mesh_box(m, sx1 - 0.05f, sh, sz0, sx1, 0.62f, sz1, 0x5a7fb0, 0x5a7fb0);
    old = mesh_set_detail(m, 1);
    mesh_quad_out(m, v3(sx1 - 0.054f, sh + 0.1f, 0.9f), v3(sx1 - 0.054f, sh + 0.1f, 2.0f),
        v3(sx1 - 0.054f, 0.5f, 2.0f), v3(sx1 - 0.054f, 0.5f, 0.9f), v3(3, 0.3f, 1.4f), 0x7aa05a);
    for (int i = 0; i < 4; i++) {
        float z = 0.8f + i * 0.43f;
        mesh_box_c(m, sx1 - 0.06f, z, 0.008f, 0.025f, sh, 0.58f, MARBLE, MARBLE);
    }
    mesh_set_detail(m, old);
    for (int side = 0; side < 2; side++) {
        float z0 = side ? sz1 - 0.3f : sz0, z1 = side ? sz1 : sz0 + 0.3f;
        mesh_box(m, sx1 - 0.12f, sh, z0, sx1 - 0.07f, 0.6f, z1, RED_CLOTH, RED_CLOTH);
    }
    // striped awning over the stage on poles
    colonnade(m, sx0 + 0.04f, sz0 + 0.02f, sx0 + 0.04f, sz1 - 0.02f, 4, sh, 0.66f, 0.014f, COL_TUSCAN, WOOD);
    shape_awning(m, sx1, sz0, sx1, sz1, 0.7f, 0.86f, 0.1f, FACE_WEST, 0xc8a040, RED_CLOTH);
    // costume rack, chests and benches for an audience
    old = mesh_set_detail(m, 1);
    beam(m, v3(1.95f, 0, 2.6f), v3(1.95f, 0.22f, 2.6f), 0.008f, WOOD_DARK);
    beam(m, v3(2.4f, 0, 2.6f), v3(2.4f, 0.22f, 2.6f), 0.008f, WOOD_DARK);
    beam(m, v3(1.95f, 0.22f, 2.6f), v3(2.4f, 0.22f, 2.6f), 0.006f, WOOD_DARK);
    static const color_t COSTUMES[4] = { 0xa83232, 0x3e6fa8, 0xd8b64a, 0x6a2a8a };
    for (int i = 0; i < 4; i++) {
        mesh_box_c(m, 2.03f + i * 0.1f, 2.6f, 0.035f, 0.012f, 0.06f, 0.21f, COSTUMES[i], COSTUMES[i]);
    }
    mesh_set_detail(m, old);
    shape_crate(m, 2.65f, 2.65f, 0, 0.12f, 0x8a3a2a);
    shape_crate(m, 2.8f, 2.6f, 0, 0.09f, WOOD);
    for (int i = 0; i < 3; i++) {
        mesh_box(m, 1.86f, 0, 0.75f + i * 0.5f, 1.94f, 0.05f, 1.05f + i * 0.5f, WOOD, WOOD);
    }
    shape_amphora(m, 2.0f, 0.3f, 0, 0.14f, CLAY);
    shape_amphora(m, 2.1f, 0.25f, 0, 0.12f, CLAY);
    flag_pole(m, 2.88f, 0.2f, 0, 0.75f, 0xd8b64a);
}

/** Spoked wheel with its axle along x (axis 0) or z (axis 1) */
static void wheel(mesh *m, float x, float y, float z, float r, int axis, color_t c)
{
    const int n = 8;
    vec3 prev = v3(0, 0, 0);
    vec3 center = v3(x, y, z);
    for (int i = 0; i <= n; i++) {
        float a = (float) (2 * M_PI * i / n);
        float u = cosf(a) * r, v = sinf(a) * r;
        vec3 p = axis ? v3(x + u, y + v, z) : v3(x, y + v, z + u);
        if (i > 0) {
            beam_caps(m, prev, p, r * 0.07f, c, 0);
        }
        if (i == 0 || i == 2) {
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
    (void) center;
}

static void chariot(mesh *m, float x, float z, float s, color_t body, unsigned int seed)
{
    // facing +z, wheels on axles along x
    float wr = 0.1f * s;
    mesh_box_c(m, x, z, 0.1f * s, 0.07f * s, wr * 0.8f, wr * 0.8f + 0.04f * s, WOOD_DARK, WOOD);
    // curved front screen
    mesh_box_c(m, x, z + 0.06f * s, 0.1f * s, 0.012f * s, wr * 0.8f + 0.04f * s, wr * 0.8f + 0.15f * s, body, GOLD);
    mesh_box_c(m, x - 0.095f * s, z + 0.01f * s, 0.008f * s, 0.05f * s, wr * 0.8f + 0.04f * s, wr * 0.8f + 0.11f * s,
        body, body);
    mesh_box_c(m, x + 0.095f * s, z + 0.01f * s, 0.008f * s, 0.05f * s, wr * 0.8f + 0.04f * s, wr * 0.8f + 0.11f * s,
        body, body);
    wheel(m, x - 0.13f * s, wr, z, wr, 0, WOOD_DARK);
    wheel(m, x + 0.13f * s, wr, z, wr, 0, WOOD_DARK);
    beam(m, v3(x - 0.15f * s, wr, z), v3(x + 0.15f * s, wr, z), 0.008f * s, IRON);
    // draught pole
    beam(m, v3(x, wr * 0.8f, z + 0.06f * s), v3(x, 0.14f * s, z + 0.4f * s), 0.01f * s, WOOD);
    (void) seed;
}

static void chariot_maker(mesh *m, unsigned int seed)
{
    color_t wall = color_vary(PLASTER_WARM, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.004f, color_vary(0xa8946c, seed, 0.04f));
    // workshop with a large open bay onto the yard
    float x1 = 1.75f;
    block(m, 0.1f, 0.1f, x1, 2.0f, 0.42f, wall, roof, SHAPE_ROOF_GABLE_Z, 0.2f);
    box_windows(m, 0.1f, 0.1f, x1, 2.0f, 0.2f, 0.06f, 0.1f, 0.4f, FACES_WEST | FACES_NORTH, MARBLE_SHADE);
    door(m, 0.6f, 2.0f, 0.05f, 0.1f, 0.18f, FACE_SOUTH, MARBLE_SHADE, WOOD_DARK);
    window(m, 1.25f, 2.0f, 0.2f, 0.06f, 0.1f, FACE_SOUTH, MARBLE_SHADE);
    // the open bay: dark interior with a wide timber lintel
    mesh_quad_out(m, v3(x1 + 0.004f, 0.05f, 0.5f), v3(x1 + 0.004f, 0.05f, 1.6f), v3(x1 + 0.004f, 0.34f, 1.6f),
        v3(x1 + 0.004f, 0.34f, 0.5f), v3(0, 0.2f, 1), 0x3a3028);
    mesh_box(m, x1, 0.34f, 0.45f, x1 + 0.02f, 0.38f, 1.65f, WOOD_DARK, WOOD_DARK);
    // lean-to shed on posts in front of the bay
    colonnade(m, x1 + 0.4f, 0.45f, x1 + 0.4f, 1.65f, 4, 0.0f, 0.32f, 0.016f, COL_TUSCAN, WOOD);
    vec3 a = v3(x1, 0.4f, 0.4f), b = v3(x1, 0.4f, 1.7f), c = v3(x1 + 0.46f, 0.32f, 1.7f), d = v3(x1 + 0.46f, 0.32f, 0.4f);
    mesh_quad_out(m, a, b, c, d, v3(x1, 0, 1), roof);
    mesh_quad_out(m, a, b, c, d, v3(x1, 2, 1), WOOD_DARK);
    // workbench, tools, wheels leaning on the wall
    int old = mesh_set_detail(m, 1);
    mesh_box(m, x1 + 0.1f, 0.1f, 0.6f, x1 + 0.3f, 0.13f, 1.0f, WOOD, WOOD);
    for (int i = 0; i < 4; i++) {
        beam(m, v3(x1 + 0.12f + (i & 1) * 0.16f, 0, 0.62f + (i >> 1) * 0.36f),
            v3(x1 + 0.12f + (i & 1) * 0.16f, 0.1f, 0.62f + (i >> 1) * 0.36f), 0.008f, WOOD_DARK);
    }
    shape_crate(m, x1 + 0.2f, 1.4f, 0, 0.1f, WOOD);
    mesh_set_detail(m, old);
    wheel(m, x1 + 0.03f, 0.11f, 1.2f, 0.1f, 1, WOOD_DARK);
    wheel(m, x1 + 0.05f, 0.11f, 1.38f, 0.1f, 1, WOOD_DARK);
    // a finished chariot in the yard and one being built
    chariot(m, 2.45f, 1.0f, 1.3f, color_vary(RED_CLOTH, seed, 0.06f), seed);
    chariot(m, 2.45f, 2.2f, 1.2f, color_vary(0x3e6fa8, seed, 0.06f), seed + 1);
    // timber stack and a fence around the yard
    for (int i = 0; i < 5; i++) {
        float y = 0.025f + (i / 3) * 0.04f, z = 2.55f + (i % 3) * 0.06f + (i / 3) * 0.03f;
        beam(m, v3(0.3f, y, z), v3(1.2f, y, z), 0.022f, color_vary(WOOD, seed + (unsigned int) i, 0.08f));
    }
    shape_fence(m, 2.92f, 0.12f, 2.92f, 2.88f, 0.16f, WOOD);
    shape_fence(m, x1 + 0.05f, 2.9f, 2.92f, 2.9f, 0.16f, WOOD);
    shape_fence(m, x1 + 0.05f, 0.1f, 2.92f, 0.1f, 0.16f, WOOD);
}

int models_entertainment(mesh *out, const building *b)
{
    unsigned int seed = hash((unsigned int) b->id * 11u + 5u);
    switch (b->type) {
        case BUILDING_AMPHITHEATER: amphitheater(out, seed); return MODEL_ROTATABLE;
        case BUILDING_THEATER: theater(out, seed); return MODEL_ROTATABLE;
        case BUILDING_HIPPODROME:
            // the same seed for all three parts, so that they match
            hippodrome(out, b, hash(BUILDING_HIPPODROME * 977u));
            return MODEL_FIXED;
        case BUILDING_COLOSSEUM: colosseum(out, seed); return MODEL_ROTATABLE;
        case BUILDING_GLADIATOR_SCHOOL: gladiator_school(out, seed); return MODEL_ROTATABLE;
        case BUILDING_LION_HOUSE: lion_house(out, seed); return MODEL_ROTATABLE;
        case BUILDING_ACTOR_COLONY: actor_colony(out, seed); return MODEL_ROTATABLE;
        case BUILDING_CHARIOT_MAKER: chariot_maker(out, seed); return MODEL_ROTATABLE;
        default:
            return -1;
    }
}
