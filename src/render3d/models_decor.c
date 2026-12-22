// Carvings, mouldings, inscriptions and other ornaments shared by the model files

#include "models_internal.h"

#define PI_F 3.14159265f
#define TOP_FACE 16

/** Box with only the faces in `faces` (FACES_* bits, TOP_FACE for the top) */
static void box_faces(mesh *m, float x0, float y0, float z0, float x1, float y1, float z1, color_t side, color_t top,
    int faces)
{
    vec3 in = v3((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2);
    if (faces & TOP_FACE) {
        mesh_flat(m, x0, z0, x1, z1, y1, top);
    }
    if (faces & FACES_NORTH) {
        mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y1, z0), v3(x0, y1, z0), in, side);
    }
    if (faces & FACES_SOUTH) {
        mesh_quad_out(m, v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1), in, side);
    }
    if (faces & FACES_WEST) {
        mesh_quad_out(m, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), in, side);
    }
    if (faces & FACES_EAST) {
        mesh_quad_out(m, v3(x1, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x1, y1, z0), in, side);
    }
}

static vec3 face_n(int face)
{
    static const float NX[4] = { 0, 1, 0, -1 };
    static const float NZ[4] = { -1, 0, 1, 0 };
    return v3(NX[face & 3], 0, NZ[face & 3]);
}

/** Point on a wall: s along the wall, y up, d out of the wall */
static vec3 wpt(float x, float z, int face, float s, float y, float d)
{
    vec3 n = face_n(face);
    return v3(x - n.z * s + n.x * d, y, z + n.x * s + n.z * d);
}

/** Box standing out of a wall, without the face against the wall */
static void wbox(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, float d0, float d1,
    color_t side, color_t top)
{
    vec3 a = wpt(x, z, face, s0, y0, d0), b = wpt(x, z, face, s1, y0, d1);
    int faces = (FACES_ALL & ~(1 << ((face + 2) & 3))) | TOP_FACE;
    box_faces(m, fminf(a.x, b.x), y0, fminf(a.z, b.z), fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z), side, top, faces);
}

static void wquad(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, float d, color_t c)
{
    vec3 inside = wpt(x, z, face, (s0 + s1) / 2, (y0 + y1) / 2, d - 1);
    mesh_quad_out(m, wpt(x, z, face, s0, y0, d), wpt(x, z, face, s1, y0, d), wpt(x, z, face, s1, y1, d),
        wpt(x, z, face, s0, y1, d), inside, c);
}

/** Upper half disc on a wall */
static void whalf_disc(mesh *m, float x, float z, int face, float s, float y, float r, float d, int segments,
    color_t c)
{
    vec3 inside = wpt(x, z, face, s, y, d - 1);
    vec3 centre = wpt(x, z, face, s, y, d);
    for (int i = 0; i < segments; i++) {
        float a0 = PI_F * i / segments, a1 = PI_F * (i + 1) / segments;
        mesh_tri_out(m, centre, wpt(x, z, face, s + r * cosf(a0), y + r * sinf(a0), d),
            wpt(x, z, face, s + r * cosf(a1), y + r * sinf(a1), d), inside, c);
    }
}

/** Square-section beam from a to b */
void decor_board(mesh *m, vec3 a, vec3 b, float w, float h, color_t c)
{
    vec3 d = v3_sub(b, a);
    float len = v3_length(d);
    if (len < 1e-5f) {
        return;
    }
    d = v3_scale(d, 1.0f / len);
    vec3 ref = fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
    vec3 s = v3_scale(v3_normalize(v3_cross(d, ref)), w / 2);
    vec3 u = v3_scale(v3_normalize(v3_cross(s, d)), h / 2);
    vec3 p[8];
    for (int e = 0; e < 2; e++) {
        vec3 c0 = e ? b : a;
        p[e * 4 + 0] = v3_sub(v3_sub(c0, s), u);
        p[e * 4 + 1] = v3_sub(v3_add(c0, s), u);
        p[e * 4 + 2] = v3_add(v3_add(c0, s), u);
        p[e * 4 + 3] = v3_add(v3_sub(c0, s), u);
    }
    vec3 mid = v3_lerp(a, b, 0.5f);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        mesh_quad_out(m, p[i], p[j], p[4 + j], p[4 + i], mid, c);
    }
    mesh_quad_out(m, p[0], p[1], p[2], p[3], mid, c);
    mesh_quad_out(m, p[4], p[5], p[6], p[7], mid, c);
}

void decor_beam(mesh *m, vec3 a, vec3 b, float w, color_t c)
{
    vec3 d = v3_normalize(v3_sub(b, a));
    vec3 up = fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
    vec3 u = v3_scale(v3_normalize(v3_cross(d, up)), w);
    vec3 v = v3_scale(v3_normalize(v3_cross(u, d)), w);
    vec3 mid = v3_scale(v3_add(a, b), 0.5f);
    vec3 pa[4] = { v3_add(a, v3_add(u, v)), v3_add(a, v3_sub(u, v)), v3_sub(a, v3_add(u, v)), v3_sub(a, v3_sub(u, v)) };
    vec3 pb[4] = { v3_add(b, v3_add(u, v)), v3_add(b, v3_sub(u, v)), v3_sub(b, v3_add(u, v)), v3_sub(b, v3_sub(u, v)) };
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        mesh_quad_out(m, pa[i], pa[j], pb[j], pb[i], mid, c);
    }
    mesh_quad_out(m, pb[0], pb[1], pb[2], pb[3], mid, c);
}

/** Horizontal cylinder along x (axis 0) or z (axis 1) from a0 to a1, centre height cy, centre cw across */
static void hcyl(mesh *m, int axis, float a0, float a1, float cy, float cw, float r, int segments, color_t side,
    color_t cap)
{
#define HP(a, y, w) (axis ? v3((w), (y), (a)) : v3((a), (y), (w)))
    for (int i = 0; i < segments; i++) {
        float t0 = 2 * PI_F * i / segments, t1 = 2 * PI_F * (i + 1) / segments;
        float y0 = cosf(t0) * r, w0 = sinf(t0) * r, y1 = cosf(t1) * r, w1 = sinf(t1) * r;
        vec3 n0 = HP(0, cosf(t0), sinf(t0)), n1 = HP(0, cosf(t1), sinf(t1));
        mesh_quad_smooth(m, HP(a0, cy + y0, cw + w0), HP(a1, cy + y0, cw + w0), HP(a1, cy + y1, cw + w1),
            HP(a0, cy + y1, cw + w1), n0, n0, n1, n1, side);
        if (cap) {
            mesh_tri_out(m, HP(a0, cy, cw), HP(a0, cy + y0, cw + w0), HP(a0, cy + y1, cw + w1), HP(a0 + 1, cy, cw), cap);
            mesh_tri_out(m, HP(a1, cy, cw), HP(a1, cy + y0, cw + w0), HP(a1, cy + y1, cw + w1), HP(a1 - 1, cy, cw), cap);
        }
    }
#undef HP
}

/** Flat strip on a wall through `count` points (s, y): w wide in the wall's plane, d out of it */
void decor_ribbon(mesh *m, float x, float z, int face, const float (*pt)[2], int count, float w, float d, color_t c)
{
    for (int i = 0; i + 1 < count; i++) {
        float ds = pt[i + 1][0] - pt[i][0], dy = pt[i + 1][1] - pt[i][1];
        float l = sqrtf(ds * ds + dy * dy);
        if (l < 0.0001f) {
            continue;
        }
        float ns = -dy / l * w / 2, ny = ds / l * w / 2;
        mesh_quad_out(m, wpt(x, z, face, pt[i][0] + ns, pt[i][1] + ny, d), wpt(x, z, face, pt[i][0] - ns, pt[i][1] - ny, d),
            wpt(x, z, face, pt[i + 1][0] - ns, pt[i + 1][1] - ny, d), wpt(x, z, face, pt[i + 1][0] + ns, pt[i + 1][1] + ny, d),
            wpt(x, z, face, pt[i][0], pt[i][1], d - 1), c);
    }
}

/** One tendril: from (s, y) it curls inwards round a flower, r its radius; turn: 1 or -1, flip: 1 = up, -1 = down */
void decor_tendril(mesh *m, float x, float z, int face, float s, float y, float r, float turn, float flip, float d, color_t c)
{
    float pt[10][2];
    for (int i = 0; i < 10; i++) {
        float a = PI_F - 1.55f * PI_F * i / 9, q = r * (1 - 0.055f * i);
        pt[i][0] = s + turn * q * cosf(a);
        pt[i][1] = y + flip * q * sinf(a);
    }
    decor_ribbon(m, x, z, face, (const float (*)[2]) pt, 10, r * 0.3f, d, c);
    wquad(m, x, z, face, s - r * 0.24f, s + r * 0.24f, y - r * 0.24f, y + r * 0.24f, d, c);
}

/** A band of carved tendrils on a wall, from s0 to s1 and y0 to y1: a panel of a darker stone, the carving on it */
void decor_carved_band(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, color_t panel, color_t relief)
{
    wquad(m, x, z, face, s0, s1, y0, y1, 0.004f, panel);
    int old = mesh_set_detail(m, 1);
    float h = y1 - y0, r = h * 0.29f, ym = (y0 + y1) / 2;
    int n = (int) ((s1 - s0) / (h * 0.86f) + 0.5f);
    if (n < 1) {
        n = 1;
    }
    float step = (s1 - s0) / n;
    // a stem that winds along the band
    enum { STEM_POINTS = 7 };
    for (int i = 0; i < n; i++) {
        float flip = (i & 1) ? -1.0f : 1.0f, s = s0 + step * i;
        float pt[STEM_POINTS][2];
        for (int k = 0; k < STEM_POINTS; k++) {
            float t = (float) k / (STEM_POINTS - 1);
            pt[k][0] = s + step * t;
            pt[k][1] = ym + flip * h * 0.4f * sinf(PI_F * t);
        }
        decor_ribbon(m, x, z, face, (const float (*)[2]) pt, STEM_POINTS, h * 0.085f, 0.008f, relief);
        // in each bend a tendril that curls round a flower, and two leaves outside it
        decor_tendril(m, x, z, face, s + step * 0.52f, ym - flip * h * 0.06f, r, 1, flip, 0.01f, relief);
        for (int side = -1; side <= 1; side += 2) {
            float e = s + step * (0.5f + 0.42f * side), tip = e + side * step * 0.02f, w = h * 0.075f;
            vec3 in = wpt(x, z, face, e, ym, -1);
            mesh_quad_out(m, wpt(x, z, face, e, ym + flip * h * 0.12f, 0.009f), wpt(x, z, face, e - w, ym + flip * h * 0.28f, 0.009f),
                wpt(x, z, face, tip, ym + flip * h * 0.44f, 0.009f), wpt(x, z, face, e + w, ym + flip * h * 0.28f, 0.009f), in, relief);
        }
    }
    color_t edge = color_scale(relief, 0.96f);
    wbox(m, x, z, face, s0, s1, y1, y1 + 0.014f, 0, 0.014f, edge, edge);
    wbox(m, x, z, face, s0, s1, y0 - 0.014f, y0, 0, 0.014f, edge, edge);
    mesh_set_detail(m, old);
}

/** Moulding round an arched opening: from y0 up to its springing, round it with radius r and down again; w wide */
void decor_arch_frame(mesh *m, float x, float z, int face, float s, float y0, float spring, float r, float w, float d, color_t c)
{
    enum { ARC = 11 };
    int old = mesh_set_detail(m, 1);
    float pt[ARC + 2][2];
    pt[0][0] = s - r;
    pt[0][1] = y0;
    for (int i = 0; i < ARC; i++) {
        float a = PI_F - PI_F * i / (ARC - 1);
        pt[i + 1][0] = s + r * cosf(a);
        pt[i + 1][1] = spring + r * sinf(a);
    }
    pt[ARC + 1][0] = s + r;
    pt[ARC + 1][1] = y0;
    decor_ribbon(m, x, z, face, (const float (*)[2]) pt, ARC + 2, w, d, c);
    mesh_set_detail(m, old);
}

/** Lines of writing on a wall, in words of different lengths */
void decor_writing(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, int rows, float height, float d,
    color_t ink, unsigned int seed)
{
    for (int row = 0; row < rows; row++) {
        float y = y1 - height - (y1 - y0 - height) * row / (rows > 1 ? rows - 1 : 1), s = s0;
        for (int k = 0; s < s1 - 0.01f; k++) {
            float e = fminf(s + 0.03f + 0.05f * rnd(seed + row * 13u, k), s1);
            wquad(m, x, z, face, s, e, y, y + height, d, ink);
            s = e + 0.018f;
        }
    }
}

/** A great unrolled scroll that stands on a roof, seen from both sides; (x, y, z) the middle of its lower edge */
void decor_scroll(mesh *m, float x, float y, float z, float w, float h, color_t gold)
{
    const color_t paper = 0xe4c696, ink = 0x3a2a1c;
    const float hw = w / 2, r = 0.032f, d = 0.014f;
    box_faces(m, x - hw + 0.015f, y + r, z - d, x + hw - 0.015f, y + h - r, z + d, paper, paper, FACES_ALL);
    for (int i = 0; i < 2; i++) {
        float cy = i ? y + h - r : y + r;
        hcyl(m, 0, x - hw, x + hw, cy, z + 0.008f, r, 10, color_scale(paper, 1.06f), color_scale(paper, 0.8f));
        hcyl(m, 0, x - hw - 0.03f, x + hw + 0.03f, cy, z + 0.008f, 0.011f, 6, gold, gold);
    }
    int old = mesh_set_detail(m, 1);
    for (int side = 0; side < 2; side++) {
        int face = side ? FACE_NORTH : FACE_SOUTH;
        decor_writing(m, x, side ? z - d : z + d, face, -hw + 0.05f, hw - 0.045f, y + r * 2 + 0.02f, y + h - r * 2 - 0.02f, 4, 0.022f, 0.003f,
            ink, 977u);
    }
    mesh_set_detail(m, old);
}

/** Dish of a sundial that leans back to the sky, on a marble foot */
void decor_sundial(mesh *m, float x, float z, float y, float r, color_t marble)
{
    const int segments = 16;
    color_t shade = color_scale(marble, 0.84f);
    vec3 n = v3_normalize(v3(0.1f, 0.78f, 0.6f)), u = v3_normalize(v3_cross(v3(0, 1, 0), n)), v = v3_cross(n, u);
    vec3 centre = v3(x, y + r * 0.72f, z);
    mesh_box_c(m, x, z - r * 0.15f, r * 0.62f, r * 0.5f, y, y + r * 0.42f, shade, marble);
#define DIAL(a, q, d) v3_add(centre, v3_add(v3_scale(n, (d)), v3_add(v3_scale(u, (q) * cosf(a)), v3_scale(v, (q) * sinf(a)))))
    for (int i = 0; i < segments; i++) {
        float a0 = 2 * PI_F * i / segments, a1 = 2 * PI_F * (i + 1) / segments;
        vec3 under = v3_sub(centre, v3_scale(n, 0.5f));
        mesh_quad_out(m, DIAL(a0, r * 0.7f, -0.045f), DIAL(a1, r * 0.7f, -0.045f), DIAL(a1, r, 0), DIAL(a0, r, 0), centre, shade);
        mesh_quad_out(m, DIAL(a0, r, 0), DIAL(a1, r, 0), DIAL(a1, r * 0.78f, 0.004f), DIAL(a0, r * 0.78f, 0.004f), under, marble);
        mesh_tri_out(m, centre, DIAL(a0, r * 0.78f, -0.004f), DIAL(a1, r * 0.78f, -0.004f), under, 0xe8b880);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 7; i++) {
        float a = PI_F * (0.1f + 0.8f * i / 6) + PI_F, w = 0.05f;
        mesh_tri_out(m, DIAL(a, r * 0.2f, 0.003f), DIAL(a - w, r * 0.72f, 0.003f), DIAL(a + w, r * 0.72f, 0.003f),
            v3_sub(centre, n), 0x8a5a34);
    }
    decor_beam(m, centre, v3_add(centre, v3_scale(n, r * 0.7f)), 0.006f, 0x5a4a30);
    mesh_set_detail(m, old);
#undef DIAL
}

void decor_lattice_window(mesh *m, float x, float z, int face, float s, float y, float w, float h, color_t frame)
{
    float hw = w / 2, spring = y + h - hw;
    wquad(m, x, z, face, s - hw, s + hw, y, spring, 0.004f, WINDOW_GLASS);
    whalf_disc(m, x, z, face, s, spring, hw, 0.004f, 8, WINDOW_GLASS);
    decor_arch_frame(m, x, z, face, s, y, spring, hw + 0.01f, 0.022f, 0.012f, frame);
    int old = mesh_set_detail(m, 1);
    const color_t bar = 0x33403f;
    for (int i = -1; i <= 1; i++) {
        float q = i * hw * 0.5f;
        wquad(m, x, z, face, s + q - 0.004f, s + q + 0.004f, y, spring + sqrtf(hw * hw - q * q) - 0.003f, 0.007f, bar);
    }
    int rows = (int) (h / 0.085f + 0.5f);
    for (int i = 1; i < rows; i++) {
        float yy = y + h * i / rows, half = yy > spring ? sqrtf(fmaxf(hw * hw - (yy - spring) * (yy - spring), 0)) : hw;
        wquad(m, x, z, face, s - half, s + half, yy - 0.004f, yy + 0.004f, 0.007f, bar);
    }
    wbox(m, x, z, face, s - hw - 0.02f, s + hw + 0.02f, y - 0.022f, y, 0, 0.026f, color_scale(frame, 0.86f), frame);
    mesh_set_detail(m, old);
}

void decor_arcade(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, int count, float hw,
    float sill, float spring, float depth, color_t wall, color_t inside)
{
    enum { ARC = 8 };
    float bay = (s1 - s0) / count;
    color_t reveal = color_scale(wall, 0.94f);
    wquad(m, x, z, face, s0, s1, sill, y1, -depth, inside);
    for (int i = 0; i < count; i++) {
        float a = s0 + bay * i, b = a + bay, c = (a + b) / 2, l = c - hw, r = c + hw;
        wquad(m, x, z, face, a, l, y0, y1, 0, wall);
        wquad(m, x, z, face, r, b, y0, y1, 0, wall);
        if (sill > y0) {
            wquad(m, x, z, face, l, r, y0, sill, 0, wall);
        }
        vec3 mid = wpt(x, z, face, c, spring, -depth / 2);
        // floor of the opening, its jambs, the curve and the wall over it: all seen from inside the opening
#define INWARD(p) v3(2 * (p).x - mid.x, 2 * (p).y - mid.y, 2 * (p).z - mid.z)
        vec3 q = wpt(x, z, face, c, sill, -depth / 2);
        mesh_quad_out(m, wpt(x, z, face, l, sill, 0), wpt(x, z, face, r, sill, 0), wpt(x, z, face, r, sill, -depth),
            wpt(x, z, face, l, sill, -depth), INWARD(q), wall);
        for (int side = 0; side < 2; side++) {
            float s = side ? r : l;
            q = wpt(x, z, face, s, spring, -depth / 2);
            mesh_quad_out(m, wpt(x, z, face, s, sill, 0), wpt(x, z, face, s, spring, 0), wpt(x, z, face, s, spring, -depth),
                wpt(x, z, face, s, sill, -depth), INWARD(q), reveal);
        }
        for (int k = 0; k < ARC; k++) {
            float a0 = PI_F * k / ARC, a1 = PI_F * (k + 1) / ARC;
            float sa = c + hw * cosf(a0), sb = c + hw * cosf(a1), ya = spring + hw * sinf(a0), yb = spring + hw * sinf(a1);
            vec3 in = wpt(x, z, face, c, spring, -1);
            mesh_quad_out(m, wpt(x, z, face, sa, ya, 0), wpt(x, z, face, sb, yb, 0), wpt(x, z, face, sb, y1, 0),
                wpt(x, z, face, sa, y1, 0), in, wall);
            q = wpt(x, z, face, (sa + sb) / 2, (ya + yb) / 2, -depth / 2);
            mesh_quad_out(m, wpt(x, z, face, sa, ya, 0), wpt(x, z, face, sb, yb, 0), wpt(x, z, face, sb, yb, -depth),
                wpt(x, z, face, sa, ya, -depth), INWARD(q), reveal);
        }
#undef INWARD
        decor_arch_frame(m, x, z, face, c, spring, spring, hw + 0.006f, 0.018f, 0.008f, color_scale(wall, 1.05f));
    }
}

void decor_potted_plant(mesh *m, float x, float z, float y, float s, unsigned int seed)
{
    float pr[] = { 0.4f * s, 0.62f * s, 0.66f * s, 0.74f * s, 0.55f * s };
    float ph[] = { 0, 0.3f * s, 0.62f * s, 0.72f * s, 0.68f * s };
    shape_lathe(m, x, y, z, pr, ph, 5, 9, 0xd99c62, 2);
    for (int i = 0; i < 11; i++) {
        float a = 2.4f * i, lean = 0.35f + 0.5f * rnd(seed, i), r = s * 0.1f;
        vec3 foot = v3(x + cosf(a) * r, y + 0.66f * s, z + sinf(a) * r);
        vec3 tip = v3(x + cosf(a) * s * 1.3f * lean, y + (1.9f - 0.8f * lean) * s, z + sinf(a) * s * 1.3f * lean);
        vec3 side = v3(-sinf(a) * s * 0.13f, 0, cosf(a) * s * 0.13f);
        color_t leaf = color_scale(0x3a8a5a, 0.8f + 0.4f * rnd(seed, i + 20));
        mesh_tri_out(m, v3_sub(foot, side), v3_add(foot, side), tip, v3(x, y, z), leaf);
        mesh_tri_out(m, v3_sub(foot, side), v3_add(foot, side), tip, v3(foot.x * 2 - x, y + 3 * s, foot.z * 2 - z), leaf);
    }
}
