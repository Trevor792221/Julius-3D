#include "shapes.h"

#include <math.h>

#define MAX_PROFILE 48
#define OPENING_COLOR 0x221c17

static unsigned int shape_hash(unsigned int x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

static float shape_rnd(unsigned int seed, int n)
{
    return (shape_hash(seed * 31u + (unsigned int) n * 7919u) & 0xffff) / 65535.0f;
}

// ---------------------------------------------------------------------------------------------
// Walls: local coordinates s (along the wall), y (up), d (out of the wall)

static vec3 face_normal(shape_face face)
{
    static const float NX[4] = { 0, 1, 0, -1 };
    static const float NZ[4] = { -1, 0, 1, 0 };
    return v3(NX[face & 3], 0, NZ[face & 3]);
}

static vec3 face_tangent(shape_face face)
{
    vec3 n = face_normal(face);
    return v3(-n.z, 0, n.x);
}

static vec3 wall_point(float x, float z, shape_face face, float s, float y, float d)
{
    vec3 n = face_normal(face), t = face_tangent(face);
    return v3(x + t.x * s + n.x * d, y, z + t.z * s + n.z * d);
}

static void wall_box(mesh *m, float x, float z, shape_face face, float s0, float s1, float y0, float y1,
    float d0, float d1, color_t side, color_t top)
{
    vec3 a = wall_point(x, z, face, s0, y0, d0);
    vec3 b = wall_point(x, z, face, s1, y0, d1);
    mesh_box(m, fminf(a.x, b.x), y0, fminf(a.z, b.z), fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z), side, top);
}

static void wall_quad(mesh *m, float x, float z, shape_face face, float s0, float s1, float y0, float y1, float d,
    color_t color)
{
    vec3 inside = wall_point(x, z, face, (s0 + s1) / 2, (y0 + y1) / 2, d - 1);
    mesh_quad_out(m, wall_point(x, z, face, s0, y0, d), wall_point(x, z, face, s1, y0, d),
        wall_point(x, z, face, s1, y1, d), wall_point(x, z, face, s0, y1, d), inside, color);
}

/** Half disc on the wall: centre (s, y), radius r, upper half */
static void wall_half_disc(mesh *m, float x, float z, shape_face face, float s, float y, float r, float d,
    color_t color)
{
    const int segments = 6;
    vec3 inside = wall_point(x, z, face, s, y, d - 1);
    vec3 c = wall_point(x, z, face, s, y, d);
    for (int i = 0; i < segments; i++) {
        float a0 = (float) (M_PI * i / segments), a1 = (float) (M_PI * (i + 1) / segments);
        mesh_tri_out(m, c, wall_point(x, z, face, s + r * cosf(a0), y + r * sinf(a0), d),
            wall_point(x, z, face, s + r * cosf(a1), y + r * sinf(a1), d), inside, color);
    }
}

// ---------------------------------------------------------------------------------------------
// Turned shapes and columns

void shape_lathe(mesh *m, float cx, float y0, float cz, const float *radius, const float *height, int points,
    int segments, color_t color, int caps)
{
    if (points < 2 || segments < 3) {
        return;
    }
    if (points > MAX_PROFILE) {
        points = MAX_PROFILE;
    }
    float nr[MAX_PROFILE], ny[MAX_PROFILE];
    int valid[MAX_PROFILE];
    for (int i = 0; i < points - 1; i++) {
        float dr = radius[i + 1] - radius[i], dy = height[i + 1] - height[i];
        float len = sqrtf(dr * dr + dy * dy);
        valid[i] = len > 1e-6f;
        nr[i] = valid[i] ? dy / len : 1;
        ny[i] = valid[i] ? -dr / len : 0;
    }
    for (int i = 0; i < points - 1; i++) {
        if (!valid[i]) {
            continue;
        }
        // normals at the bottom and top of this band: shared with smooth neighbours
        float br = nr[i], by = ny[i], tr = nr[i], ty = ny[i];
        if (i > 0 && valid[i - 1] && nr[i - 1] * nr[i] + ny[i - 1] * ny[i] > 0.7f) {
            br = nr[i - 1] + nr[i];
            by = ny[i - 1] + ny[i];
        }
        if (i < points - 2 && valid[i + 1] && nr[i + 1] * nr[i] + ny[i + 1] * ny[i] > 0.7f) {
            tr = nr[i + 1] + nr[i];
            ty = ny[i + 1] + ny[i];
        }
        float r0 = radius[i], r1 = radius[i + 1];
        float h0 = y0 + height[i], h1 = y0 + height[i + 1];
        for (int j = 0; j < segments; j++) {
            float a0 = (float) (2 * M_PI * j / segments), a1 = (float) (2 * M_PI * (j + 1) / segments);
            float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
            vec3 p0 = v3(cx + r0 * c0, h0, cz + r0 * s0), p1 = v3(cx + r0 * c1, h0, cz + r0 * s1);
            vec3 p2 = v3(cx + r1 * c1, h1, cz + r1 * s1), p3 = v3(cx + r1 * c0, h1, cz + r1 * s0);
            vec3 n0 = v3(br * c0, by, br * s0), n1 = v3(br * c1, by, br * s1);
            vec3 n2 = v3(tr * c1, ty, tr * s1), n3 = v3(tr * c0, ty, tr * s0);
            if (r0 < 1e-5f) {
                mesh_tri_smooth(m, p0, p2, p3, n0, n2, n3, color);
            } else if (r1 < 1e-5f) {
                mesh_tri_smooth(m, p0, p1, p2, n0, n1, n2, color);
            } else {
                mesh_quad_smooth(m, p0, p1, p2, p3, n0, n1, n2, n3, color);
            }
        }
    }
    for (int end = 0; end < 2; end++) {
        if (!(caps & (end ? 2 : 1))) {
            continue;
        }
        int i = end ? points - 1 : 0;
        float r = radius[i], h = y0 + height[i];
        if (r < 1e-5f) {
            continue;
        }
        vec3 c = v3(cx, h, cz);
        vec3 inside = v3(cx, end ? h - 1 : h + 1, cz);
        for (int j = 0; j < segments; j++) {
            float a0 = (float) (2 * M_PI * j / segments), a1 = (float) (2 * M_PI * (j + 1) / segments);
            mesh_tri_out(m, c, v3(cx + r * cosf(a0), h, cz + r * sinf(a0)), v3(cx + r * cosf(a1), h, cz + r * sinf(a1)),
                inside, color);
        }
    }
}

void shape_column(mesh *m, float x, float z, float y0, float y1, float radius, column_style style, color_t color)
{
    float h = y1 - y0;
    float r = radius;
    int segments = radius > 0.03f ? 10 : 8;
    color_t shade = color_scale(color, 0.94f);
    if (style == COLUMN_PLAIN) {
        float pr[] = { r * 1.15f, r * 1.15f, r, r * 0.9f, r * 1.1f, r * 1.1f };
        float ph[] = { 0, h * 0.04f, h * 0.05f, h * 0.93f, h * 0.95f, h };
        shape_lathe(m, x, y0, z, pr, ph, 6, segments, color, 2);
        return;
    }
    // square plinth
    mesh_box_c(m, x, z, r * 1.3f, r * 1.3f, y0, y0 + h * 0.035f, shade, color);
    float base_top = h * 0.035f;
    float cap_bottom = style == COLUMN_CORINTHIAN ? 0.8f : 0.86f;
    // base mouldings, shaft with entasis, capital bell
    float pr[] = { r * 1.2f, r * 1.24f, r * 1.08f, r * 1.0f, r * 0.99f, r * 0.94f, r * 0.86f, r * 0.84f };
    float ph[] = { base_top, base_top + h * 0.02f, base_top + h * 0.04f, base_top + h * 0.05f, h * 0.4f,
        h * 0.7f, h * cap_bottom, h * (cap_bottom + 0.01f) };
    shape_lathe(m, x, y0, z, pr, ph, 8, segments, color, 0);
    int old = mesh_set_detail(m, 1);
    switch (style) {
        case COLUMN_DORIC: {
            float er[] = { r * 0.84f, r * 0.9f, r * 1.12f };
            float eh[] = { h * 0.87f, h * 0.89f, h * 0.93f };
            shape_lathe(m, x, y0, z, er, eh, 3, segments, color, 0);
            mesh_set_detail(m, old);
            mesh_box_c(m, x, z, r * 1.25f, r * 1.25f, y0 + h * 0.93f, y1, shade, color);
            return;
        }
        case COLUMN_IONIC: {
            float er[] = { r * 0.84f, r * 1.05f, r * 1.05f };
            float eh[] = { h * 0.87f, h * 0.9f, h * 0.94f };
            shape_lathe(m, x, y0, z, er, eh, 3, segments, color, 0);
            // volutes on both sides
            mesh_blob(m, x - r * 1.05f, y0 + h * 0.915f, z, r * 0.25f, r * 0.42f, r * 0.55f, shade);
            mesh_blob(m, x + r * 1.05f, y0 + h * 0.915f, z, r * 0.25f, r * 0.42f, r * 0.55f, shade);
            mesh_set_detail(m, old);
            mesh_box_c(m, x, z, r * 1.2f, r * 1.2f, y0 + h * 0.95f, y1, shade, color);
            return;
        }
        case COLUMN_CORINTHIAN:
        default: {
            float er[] = { r * 0.84f, r * 0.95f, r * 1.25f };
            float eh[] = { h * 0.81f, h * 0.88f, h * 0.955f };
            shape_lathe(m, x, y0, z, er, eh, 3, segments, color, 0);
            // two rings of acanthus leaves
            for (int ring = 0; ring < 2; ring++) {
                int leaves = 6;
                float lr = r * (ring ? 1.0f : 0.92f);
                float ly = y0 + h * (ring ? 0.9f : 0.85f);
                for (int i = 0; i < leaves; i++) {
                    float a = (float) (2 * M_PI * (i + 0.5 * ring) / leaves);
                    mesh_blob(m, x + cosf(a) * lr, ly, z + sinf(a) * lr, r * 0.22f, r * 0.5f, r * 0.22f, shade);
                }
            }
            mesh_set_detail(m, old);
            mesh_box_c(m, x, z, r * 1.3f, r * 1.3f, y0 + h * 0.955f, y1, shade, color);
            return;
        }
    }
}

void shape_colonnade(mesh *m, float x0, float z0, float x1, float z1, int count, float y0, float y1, float radius,
    column_style style, color_t color)
{
    for (int i = 0; i < count; i++) {
        float t = count > 1 ? (float) i / (count - 1) : 0.5f;
        shape_column(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, y0, y1, radius, style, color);
    }
}

// ---------------------------------------------------------------------------------------------
// Roofs

// local roof coordinates: u along the ridge, w across it
typedef struct {
    int axis; // 0: u = x, w = z; 1: u = z, w = x
} roof_frame;

static vec3 rp(roof_frame f, float u, float y, float w)
{
    return f.axis ? v3(w, y, u) : v3(u, y, w);
}

float shape_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float height, shape_roof_type type,
    float overhang, color_t roof, color_t gable)
{
    const float th = 0.022f; // thickness of the roof
    color_t under = color_scale(roof, 0.62f);
    color_t ridge = color_scale(roof, 0.82f);
    float o = overhang;
    if (type == SHAPE_ROOF_FLAT) {
        mesh_box(m, x0 - o, y, z0 - o, x1 + o, y + th, z1 + o, color_scale(gable, 0.9f), roof);
        float pt = 0.03f, ph = 0.05f;
        shape_low_wall(m, x0 - o, z0 - o, x1 + o, z1 + o, y + th, ph, pt, gable);
        return y + th + ph;
    }
    if (type == SHAPE_ROOF_HIP) {
        float half_w = fminf(x1 - x0, z1 - z0) / 2;
        float s = height / (half_w > 0.01f ? half_w : 0.01f);
        float ye = y - o * s;
        float yr = y + height;
        float X0 = x0 - o, X1 = x1 + o, Z0 = z0 - o, Z1 = z1 + o;
        int along_x = (x1 - x0) >= (z1 - z0);
        float hw = half_w + o;
        vec3 r0, r1;
        if (along_x) {
            float zm = (z0 + z1) / 2;
            r0 = v3(X0 + hw, yr, zm);
            r1 = v3(X1 - hw, yr, zm);
        } else {
            float xm = (x0 + x1) / 2;
            r0 = v3(xm, yr, Z0 + hw);
            r1 = v3(xm, yr, Z1 - hw);
        }
        vec3 inside = v3((x0 + x1) / 2, y, (z0 + z1) / 2);
        vec3 c00 = v3(X0, ye, Z0), c10 = v3(X1, ye, Z0), c11 = v3(X1, ye, Z1), c01 = v3(X0, ye, Z1);
        if (along_x) {
            mesh_quad_out(m, c00, c10, r1, r0, inside, roof);
            mesh_quad_out(m, c01, c11, r1, r0, inside, roof);
            mesh_tri_out(m, c00, c01, r0, inside, roof);
            mesh_tri_out(m, c10, c11, r1, inside, roof);
        } else {
            mesh_quad_out(m, c00, c01, r1, r0, inside, roof);
            mesh_quad_out(m, c10, c11, r1, r0, inside, roof);
            mesh_tri_out(m, c00, c10, r0, inside, roof);
            mesh_tri_out(m, c01, c11, r1, inside, roof);
        }
        // soffit and fascia
        mesh_quad_out(m, v3(X0, ye - th, Z0), v3(X1, ye - th, Z0), v3(X1, ye - th, Z1), v3(X0, ye - th, Z1),
            v3(inside.x, ye + 1, inside.z), under);
        int old = mesh_set_detail(m, 1);
        mesh_box(m, X0, ye - th, Z0, X1, ye, Z0 + 0.004f, under, roof);
        mesh_box(m, X0, ye - th, Z1 - 0.004f, X1, ye, Z1, under, roof);
        mesh_box(m, X0, ye - th, Z0, X0 + 0.004f, ye, Z1, under, roof);
        mesh_box(m, X1 - 0.004f, ye - th, Z0, X1, ye, Z1, under, roof);
        // ridge cap
        if (v3_dot(v3_sub(r1, r0), v3_sub(r1, r0)) > 1e-4f) {
            mesh_box(m, fminf(r0.x, r1.x) - 0.018f, yr - 0.01f, fminf(r0.z, r1.z) - 0.018f,
                fmaxf(r0.x, r1.x) + 0.018f, yr + 0.016f, fmaxf(r0.z, r1.z) + 0.018f, ridge, ridge);
        }
        mesh_set_detail(m, old);
        return yr + 0.016f;
    }
    roof_frame f = { type == SHAPE_ROOF_GABLE_Z };
    float u0 = f.axis ? z0 : x0, u1 = f.axis ? z1 : x1;
    float w0 = f.axis ? x0 : z0, w1 = f.axis ? x1 : z1;
    float wm = (w0 + w1) / 2;
    float half = (w1 - w0) / 2;
    float s = height / (half > 0.01f ? half : 0.01f);
    float ye = y - o * s;
    float yr = y + height;
    float U0 = u0 - o * 0.7f, U1 = u1 + o * 0.7f, W0 = w0 - o, W1 = w1 + o;
    vec3 inside = rp(f, (u0 + u1) / 2, y, wm);
    // slopes, top and underside
    mesh_quad_out(m, rp(f, U0, ye, W0), rp(f, U1, ye, W0), rp(f, U1, yr, wm), rp(f, U0, yr, wm), inside, roof);
    mesh_quad_out(m, rp(f, U0, ye, W1), rp(f, U1, ye, W1), rp(f, U1, yr, wm), rp(f, U0, yr, wm), inside, roof);
    vec3 above = rp(f, (u0 + u1) / 2, yr + 2, wm);
    mesh_quad_out(m, rp(f, U0, ye - th, W0), rp(f, U1, ye - th, W0), rp(f, U1, yr - th, wm), rp(f, U0, yr - th, wm),
        above, under);
    mesh_quad_out(m, rp(f, U0, ye - th, W1), rp(f, U1, ye - th, W1), rp(f, U1, yr - th, wm), rp(f, U0, yr - th, wm),
        above, under);
    // gable walls
    for (int end = 0; end < 2; end++) {
        float u = end ? u1 : u0;
        vec3 out = rp(f, end ? u - 1 : u + 1, y, wm);
        mesh_tri_out(m, rp(f, u, y, w0), rp(f, u, y, w1), rp(f, u, yr - th, wm), out, gable);
    }
    int old = mesh_set_detail(m, 1);
    // fascia along the eaves and the rakes
    for (int side = 0; side < 2; side++) {
        float w = side ? W1 : W0;
        vec3 in = rp(f, (u0 + u1) / 2, ye, wm);
        mesh_quad_out(m, rp(f, U0, ye - th, w), rp(f, U1, ye - th, w), rp(f, U1, ye, w), rp(f, U0, ye, w), in, under);
        for (int end = 0; end < 2; end++) {
            float u = end ? U1 : U0;
            vec3 in2 = rp(f, end ? u - 1 : u + 1, ye, wm);
            mesh_quad_out(m, rp(f, u, ye - th, w), rp(f, u, yr - th, wm), rp(f, u, yr, wm), rp(f, u, ye, w), in2,
                under);
        }
    }
    // ridge cap
    vec3 a = rp(f, U0, yr - 0.01f, wm - 0.02f), b = rp(f, U1, yr + 0.018f, wm + 0.02f);
    mesh_box(m, fminf(a.x, b.x), a.y, fminf(a.z, b.z), fmaxf(a.x, b.x), b.y, fmaxf(a.z, b.z), ridge, ridge);
    mesh_set_detail(m, old);
    return yr + 0.018f;
}

void shape_cornice(mesh *m, float x0, float z0, float x1, float z1, float y, float height, float depth,
    color_t color)
{
    color_t side = color_scale(color, 0.92f);
    float d = depth;
    mesh_box(m, x0 - d, y, z0 - d, x1 + d, y + height, z0, side, color);
    mesh_box(m, x0 - d, y, z1, x1 + d, y + height, z1 + d, side, color);
    mesh_box(m, x0 - d, y, z0, x0, y + height, z1, side, color);
    mesh_box(m, x1, y, z0, x1 + d, y + height, z1, side, color);
}

float shape_temple_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float height, int axis,
    color_t roof, color_t stone)
{
    float band = height * 0.4f;
    color_t shade = color_scale(stone, 0.9f);
    // architrave and frieze
    mesh_box(m, x0, y, z0, x1, y + band * 0.45f, z1, shade, stone);
    mesh_box(m, x0 + 0.005f, y + band * 0.45f, z0 + 0.005f, x1 - 0.005f, y + band, z1 - 0.005f, stone, stone);
    int old = mesh_set_detail(m, 1);
    // triglyph-like rhythm on the frieze
    float len_x = x1 - x0, len_z = z1 - z0;
    int nx = (int) (len_x / 0.12f), nz = (int) (len_z / 0.12f);
    color_t dark = color_scale(stone, 0.8f);
    for (int i = 0; i <= nx; i++) {
        float x = x0 + len_x * i / (nx > 0 ? nx : 1);
        mesh_box(m, x - 0.012f, y + band * 0.5f, z0 - 0.006f, x + 0.012f, y + band * 0.95f, z0, dark, dark);
        mesh_box(m, x - 0.012f, y + band * 0.5f, z1, x + 0.012f, y + band * 0.95f, z1 + 0.006f, dark, dark);
    }
    for (int i = 0; i <= nz; i++) {
        float z = z0 + len_z * i / (nz > 0 ? nz : 1);
        mesh_box(m, x0 - 0.006f, y + band * 0.5f, z - 0.012f, x0, y + band * 0.95f, z + 0.012f, dark, dark);
        mesh_box(m, x1, y + band * 0.5f, z - 0.012f, x1 + 0.006f, y + band * 0.95f, z + 0.012f, dark, dark);
    }
    mesh_set_detail(m, old);
    shape_cornice(m, x0, z0, x1, z1, y + band, 0.025f, 0.03f, stone);
    float top = shape_roof(m, x0 - 0.02f, z0 - 0.02f, x1 + 0.02f, z1 + 0.02f, y + band + 0.025f, height - band,
        axis ? SHAPE_ROOF_GABLE_Z : SHAPE_ROOF_GABLE_X, 0.03f, roof, stone);
    // recessed tympanum in each pediment, framed by the raking cornice
    old = mesh_set_detail(m, 1);
    float yb = y + band + 0.025f;
    float rise = height - band;
    for (int end = 0; end < 2; end++) {
        vec3 a, b, c, out;
        float inset = 0.03f;
        if (axis == 0) {
            float x = end ? x1 + 0.025f : x0 - 0.025f;
            float zm = (z0 + z1) / 2, half = (z1 - z0) / 2 - inset * 2;
            a = v3(x, yb + inset * 0.5f, zm - half);
            b = v3(x, yb + inset * 0.5f, zm + half);
            c = v3(x, yb + rise - inset * 1.6f, zm);
            out = v3(end ? x + 1 : x - 1, yb, zm);
        } else {
            float z = end ? z1 + 0.025f : z0 - 0.025f;
            float xm = (x0 + x1) / 2, half = (x1 - x0) / 2 - inset * 2;
            a = v3(xm - half, yb + inset * 0.5f, z);
            b = v3(xm + half, yb + inset * 0.5f, z);
            c = v3(xm, yb + rise - inset * 1.6f, z);
            out = v3(xm, yb, end ? z + 1 : z - 1);
        }
        vec3 inside = v3_add(c, v3_scale(v3_sub(c, out), 1));
        mesh_tri_out(m, a, b, c, inside, dark);
    }
    mesh_set_detail(m, old);
    return top;
}

// ---------------------------------------------------------------------------------------------
// Openings

void shape_window(mesh *m, float x, float z, float y, float width, float height, shape_face face, int arched,
    color_t frame, color_t shutters)
{
    float hw = width / 2;
    float rect_top = arched ? y + height - hw : y + height;
    wall_quad(m, x, z, face, -hw, hw, y, rect_top, 0.004f, OPENING_COLOR);
    if (arched) {
        wall_half_disc(m, x, z, face, 0, rect_top, hw, 0.004f, OPENING_COLOR);
    }
    int old = mesh_set_detail(m, 1);
    float fw = width * 0.16f;
    fw = fw < 0.008f ? 0.008f : (fw > 0.02f ? 0.02f : fw);
    color_t shade = color_scale(frame, 0.9f);
    wall_box(m, x, z, face, -hw - fw, -hw, y, rect_top, 0, 0.012f, shade, frame);
    wall_box(m, x, z, face, hw, hw + fw, y, rect_top, 0, 0.012f, shade, frame);
    if (!arched) {
        wall_box(m, x, z, face, -hw - fw, hw + fw, y + height, y + height + fw, 0, 0.014f, shade, frame);
    } else {
        // keystone
        wall_box(m, x, z, face, -fw * 0.6f, fw * 0.6f, y + height - fw * 0.3f, y + height + fw, 0, 0.014f, shade, frame);
    }
    wall_box(m, x, z, face, -hw - fw * 1.6f, hw + fw * 1.6f, y - fw * 0.8f, y, 0, 0.02f, shade, frame);
    if (shutters) {
        color_t dark = color_scale(shutters, 0.85f);
        wall_box(m, x, z, face, -hw - fw - hw * 0.9f, -hw - fw, y, rect_top, 0, 0.007f, dark, shutters);
        wall_box(m, x, z, face, hw + fw, hw + fw + hw * 0.9f, y, rect_top, 0, 0.007f, dark, shutters);
    }
    mesh_set_detail(m, old);
}

void shape_windows_box(mesh *m, float x0, float z0, float x1, float z1, float y0, int floors, float floor_height,
    float spacing, int faces, color_t frame, color_t shutters)
{
    float w = spacing * 0.36f;
    w = w > 0.075f ? 0.075f : (w < 0.035f ? 0.035f : w);
    float h = floor_height * 0.42f;
    for (int face = 0; face < 4; face++) {
        if (!(faces & (1 << face))) {
            continue;
        }
        int along_x = face == FACE_NORTH || face == FACE_SOUTH;
        float len = along_x ? x1 - x0 : z1 - z0;
        int count = (int) (len / spacing);
        if (count < 1) {
            count = 1;
        }
        for (int f = 0; f < floors; f++) {
            float y = y0 + floor_height * f + floor_height * 0.32f;
            for (int i = 0; i < count; i++) {
                float t = (i + 0.5f) / count;
                float x, z;
                switch (face) {
                    case FACE_NORTH: x = x0 + len * t; z = z0; break;
                    case FACE_SOUTH: x = x0 + len * t; z = z1; break;
                    case FACE_EAST: x = x1; z = z0 + len * t; break;
                    default: x = x0; z = z0 + len * t; break;
                }
                shape_window(m, x, z, y, w, h, (shape_face) face, f == floors - 1 && floors > 2, frame, shutters);
            }
        }
    }
}

void shape_door(mesh *m, float x, float z, float y, float width, float height, shape_face face, int arched,
    color_t frame, color_t door)
{
    float hw = width / 2;
    float rect_top = arched ? y + height - hw : y + height;
    wall_quad(m, x, z, face, -hw, hw, y, rect_top, 0.004f, door);
    if (arched) {
        wall_half_disc(m, x, z, face, 0, rect_top, hw, 0.004f, door);
    }
    int old = mesh_set_detail(m, 1);
    float fw = width * 0.14f;
    fw = fw < 0.01f ? 0.01f : (fw > 0.025f ? 0.025f : fw);
    color_t shade = color_scale(frame, 0.9f);
    wall_box(m, x, z, face, -hw - fw, -hw, y, rect_top, 0, 0.014f, shade, frame);
    wall_box(m, x, z, face, hw, hw + fw, y, rect_top, 0, 0.014f, shade, frame);
    wall_box(m, x, z, face, -hw - fw, hw + fw, y + height, y + height + fw, 0, 0.016f, shade, frame);
    // step
    wall_box(m, x, z, face, -hw - fw, hw + fw, y, y + 0.012f, 0, 0.035f, shade, frame);
    mesh_set_detail(m, old);
}

void shape_arcade(mesh *m, float x0, float z0, float x1, float z1, float y0, float height, float thickness,
    int arches, float pier, color_t color)
{
    if (arches < 1) {
        arches = 1;
    }
    int along_x = fabsf(x1 - x0) >= fabsf(z1 - z0);
    float s0 = along_x ? fminf(x0, x1) : fminf(z0, z1);
    float s1 = along_x ? fmaxf(x0, x1) : fmaxf(z0, z1);
    float dc = along_x ? (z0 + z1) / 2 : (x0 + x1) / 2;
    float half_t = thickness / 2;
    float bay = (s1 - s0) / arches;
    float pier_w = bay * pier;
    float r = (bay - pier_w) / 2;
    float top = y0 + height;
    float spring = top - r - fmaxf(0.03f, height * 0.12f);
    if (spring < y0 + 0.02f) {
        spring = y0 + 0.02f;
        r = fminf(r, top - spring - 0.02f);
    }
    color_t inner = color_scale(color, 0.78f);
#define AP(s, y, d) (along_x ? v3((s), (y), dc + (d)) : v3(dc + (d), (y), (s)))
    const int segments = 6;
    for (int b = 0; b < arches; b++) {
        float b0 = s0 + bay * b, b1 = b0 + bay;
        float o0 = b0 + pier_w / 2, o1 = b1 - pier_w / 2;
        float c = (o0 + o1) / 2;
        float rr = (o1 - o0) / 2;
        for (int side = 0; side < 2; side++) {
            float d = side ? half_t : -half_t;
            vec3 in = AP(c, (y0 + top) / 2, side ? d - 1 : d + 1);
            // piers
            mesh_quad_out(m, AP(b0, y0, d), AP(o0, y0, d), AP(o0, top, d), AP(b0, top, d), in, color);
            mesh_quad_out(m, AP(o1, y0, d), AP(b1, y0, d), AP(b1, top, d), AP(o1, top, d), in, color);
            // above the arch
            for (int i = 0; i < segments; i++) {
                float a0 = (float) (M_PI - M_PI * i / segments), a1 = (float) (M_PI - M_PI * (i + 1) / segments);
                float sa = c + rr * cosf(a0), sb = c + rr * cosf(a1);
                float ya = spring + rr * sinf(a0), yb = spring + rr * sinf(a1);
                mesh_quad_out(m, AP(sa, ya, d), AP(sb, yb, d), AP(sb, top, d), AP(sa, top, d), in, color);
            }
        }
        // inner faces of the piers and the arch soffit
        mesh_quad_out(m, AP(o0, y0, -half_t), AP(o0, y0, half_t), AP(o0, spring, half_t), AP(o0, spring, -half_t),
            AP(o0 - 1, spring, 0), inner);
        mesh_quad_out(m, AP(o1, y0, -half_t), AP(o1, y0, half_t), AP(o1, spring, half_t), AP(o1, spring, -half_t),
            AP(o1 + 1, spring, 0), inner);
        for (int i = 0; i < segments; i++) {
            float a0 = (float) (M_PI - M_PI * i / segments), a1 = (float) (M_PI - M_PI * (i + 1) / segments);
            float am = (a0 + a1) / 2;
            float sa = c + rr * cosf(a0), sb = c + rr * cosf(a1);
            float ya = spring + rr * sinf(a0), yb = spring + rr * sinf(a1);
            vec3 out_of_opening = AP(c + (rr + 1) * cosf(am), spring + (rr + 1) * sinf(am), 0);
            mesh_quad_out(m, AP(sa, ya, -half_t), AP(sb, yb, -half_t), AP(sb, yb, half_t), AP(sa, ya, half_t),
                out_of_opening, inner);
        }
    }
    // top and ends
    vec3 a = AP(s0, top, -half_t), bb = AP(s1, top, half_t);
    mesh_flat(m, fminf(a.x, bb.x), fminf(a.z, bb.z), fmaxf(a.x, bb.x), fmaxf(a.z, bb.z), top, color);
    mesh_quad_out(m, AP(s0, y0, -half_t), AP(s0, y0, half_t), AP(s0, top, half_t), AP(s0, top, -half_t),
        AP(s0 + 1, top, 0), color);
    mesh_quad_out(m, AP(s1, y0, -half_t), AP(s1, y0, half_t), AP(s1, top, half_t), AP(s1, top, -half_t),
        AP(s1 - 1, top, 0), color);
#undef AP
}

void shape_stairs(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, shape_face front, int steps,
    color_t color)
{
    if (steps < 1) {
        steps = 1;
    }
    float step_h = (y1 - y0) / steps;
    color_t side = color_scale(color, 0.88f);
    for (int i = 0; i < steps; i++) {
        float f = (float) i / steps;
        float bx0 = x0, bz0 = z0, bx1 = x1, bz1 = z1;
        switch (front) {
            case FACE_NORTH: bz0 = z0 + (z1 - z0) * f; break;
            case FACE_SOUTH: bz1 = z1 - (z1 - z0) * f; break;
            case FACE_WEST: bx0 = x0 + (x1 - x0) * f; break;
            default: bx1 = x1 - (x1 - x0) * f; break;
        }
        mesh_box(m, bx0, y0 + step_h * i, bz0, bx1, y0 + step_h * (i + 1), bz1, side, color);
    }
}

void shape_awning(mesh *m, float x0, float z0, float x1, float z1, float y, float depth, float drop,
    shape_face face, color_t a, color_t b)
{
    vec3 n = face_normal(face);
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    int stripes = (int) (len / 0.07f);
    if (stripes < 2) {
        stripes = 2;
    }
    for (int i = 0; i < stripes; i++) {
        float t0 = (float) i / stripes, t1 = (float) (i + 1) / stripes;
        vec3 p0 = v3(x0 + (x1 - x0) * t0, y, z0 + (z1 - z0) * t0);
        vec3 p1 = v3(x0 + (x1 - x0) * t1, y, z0 + (z1 - z0) * t1);
        vec3 q0 = v3(p0.x + n.x * depth, y - drop, p0.z + n.z * depth);
        vec3 q1 = v3(p1.x + n.x * depth, y - drop, p1.z + n.z * depth);
        color_t c = (i & 1) ? b : a;
        mesh_quad_out(m, p0, p1, q1, q0, v3(p0.x, y - 1, p0.z), c);
        mesh_quad_out(m, p0, p1, q1, q0, v3(p0.x, y + 1, p0.z), color_scale(c, 0.8f));
        int old = mesh_set_detail(m, 1);
        vec3 r0 = v3(q0.x, q0.y - 0.03f, q0.z), r1 = v3(q1.x, q1.y - 0.03f, q1.z);
        vec3 out = v3(q0.x + n.x, q0.y, q0.z + n.z), in = v3(q0.x - n.x, q0.y, q0.z - n.z);
        mesh_quad_out(m, q0, q1, r1, r0, in, c);
        mesh_quad_out(m, q0, q1, r1, r0, out, color_scale(c, 0.8f));
        mesh_set_detail(m, old);
    }
}

void shape_fence(mesh *m, float x0, float z0, float x1, float z1, float height, color_t color)
{
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    int posts = (int) (len / 0.18f) + 1;
    if (posts < 2) {
        posts = 2;
    }
    color_t dark = color_scale(color, 0.8f);
    for (int i = 0; i < posts; i++) {
        float t = (float) i / (posts - 1);
        mesh_box_c(m, x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, 0.01f, 0.01f, 0, height, dark, color);
    }
    float hx = fabsf(x1 - x0) > fabsf(z1 - z0) ? 0 : 0.005f;
    float hz = hx > 0 ? 0 : 0.005f;
    for (int r = 0; r < 2; r++) {
        float y = height * (r ? 0.8f : 0.4f);
        mesh_box(m, fminf(x0, x1) - hx, y - 0.008f, fminf(z0, z1) - hz, fmaxf(x0, x1) + hx, y + 0.008f,
            fmaxf(z0, z1) + hz, color, color);
    }
}

void shape_low_wall(mesh *m, float x0, float z0, float x1, float z1, float y, float height, float thickness,
    color_t color)
{
    color_t side = color_scale(color, 0.92f);
    float t = thickness, top = y + height;
    mesh_box(m, x0, y, z0, x1, top, z0 + t, side, color);
    mesh_box(m, x0, y, z1 - t, x1, top, z1, side, color);
    mesh_box(m, x0, y, z0 + t, x0 + t, top, z1 - t, side, color);
    mesh_box(m, x1 - t, y, z0 + t, x1, top, z1 - t, side, color);
}

void shape_pool(mesh *m, float x0, float z0, float x1, float z1, float y, float rim_height, color_t rim,
    color_t water)
{
    float t = fminf(0.04f, (x1 - x0) * 0.15f);
    color_t side = color_scale(rim, 0.92f);
    mesh_box(m, x0, y, z0, x1, y + rim_height, z0 + t, side, rim);
    mesh_box(m, x0, y, z1 - t, x1, y + rim_height, z1, side, rim);
    mesh_box(m, x0, y, z0 + t, x0 + t, y + rim_height, z1 - t, side, rim);
    mesh_box(m, x1 - t, y, z0 + t, x1, y + rim_height, z1 - t, side, rim);
    mesh_flat(m, x0 + t, z0 + t, x1 - t, z1 - t, y + rim_height * 0.65f, water);
}

// ---------------------------------------------------------------------------------------------
// Props

void shape_barrel(mesh *m, float x, float z, float y, float radius, float height, color_t color)
{
    float r[] = { radius * 0.86f, radius, radius * 0.86f };
    float h[] = { 0, height * 0.5f, height };
    shape_lathe(m, x, y, z, r, h, 3, 8, color, 2);
    int old = mesh_set_detail(m, 1);
    color_t hoop = color_scale(color, 0.55f);
    for (int i = 0; i < 2; i++) {
        float yc = y + height * (i ? 0.78f : 0.22f);
        float rr = radius * 0.97f + 0.003f;
        float hr[] = { rr, rr };
        float hh[] = { 0, height * 0.06f };
        shape_lathe(m, x, yc, z, hr, hh, 2, 8, hoop, 0);
    }
    mesh_set_detail(m, old);
}

void shape_amphora(mesh *m, float x, float z, float y, float height, color_t color)
{
    float s = height;
    float r[] = { 0.0f, s * 0.05f, s * 0.16f, s * 0.2f, s * 0.17f, s * 0.07f, s * 0.06f, s * 0.08f, s * 0.07f };
    float h[] = { 0.0f, s * 0.04f, s * 0.25f, s * 0.48f, s * 0.68f, s * 0.8f, s * 0.9f, s * 0.95f, s };
    shape_lathe(m, x, y, z, r, h, 9, 8, color, 2);
    int old = mesh_set_detail(m, 1);
    color_t dark = color_scale(color, 0.85f);
    mesh_box(m, x - s * 0.15f, y + s * 0.7f, z - s * 0.015f, x - s * 0.07f, y + s * 0.88f, z + s * 0.015f, dark, dark);
    mesh_box(m, x + s * 0.07f, y + s * 0.7f, z - s * 0.015f, x + s * 0.15f, y + s * 0.88f, z + s * 0.015f, dark, dark);
    mesh_set_detail(m, old);
}

void shape_crate(mesh *m, float x, float z, float y, float size, color_t color)
{
    float h = size / 2;
    mesh_box_c(m, x, z, h, h, y, y + size, color_scale(color, 0.9f), color);
    int old = mesh_set_detail(m, 1);
    color_t dark = color_scale(color, 0.7f);
    float e = size * 0.12f;
    for (int i = 0; i < 4; i++) {
        float cx = x + ((i & 1) ? h - e / 2 : -h + e / 2);
        float cz = z + ((i & 2) ? h - e / 2 : -h + e / 2);
        mesh_box_c(m, cx, cz, e / 2 + 0.002f, e / 2 + 0.002f, y, y + size + 0.002f, dark, dark);
    }
    mesh_set_detail(m, old);
}

void shape_sack(mesh *m, float x, float z, float y, float size, color_t color)
{
    mesh_blob(m, x, y + size * 0.4f, z, size * 0.45f, size * 0.42f, size * 0.4f, color);
    int old = mesh_set_detail(m, 1);
    mesh_blob(m, x, y + size * 0.85f, z, size * 0.15f, size * 0.12f, size * 0.15f, color_scale(color, 0.85f));
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Plants

/** A low-poly smooth clump for foliage */
static void clump(mesh *m, float cx, float cy, float cz, float rx, float ry, float rz, color_t color)
{
    const int segments = 6, rings = 3;
    for (int r = 0; r < rings; r++) {
        float b0 = (float) (-M_PI / 2 + M_PI * r / rings);
        float b1 = (float) (-M_PI / 2 + M_PI * (r + 1) / rings);
        for (int i = 0; i < segments; i++) {
            float a0 = (float) (2 * M_PI * (i + 0.5 * r) / segments);
            float a1 = (float) (2 * M_PI * (i + 1 + 0.5 * r) / segments);
            float ua[4] = { a0, a1, a1, a0 };
            float ub[4] = { b0, b0, b1, b1 };
            vec3 p[4], n[4];
            for (int k = 0; k < 4; k++) {
                float ex = cosf(ub[k]) * cosf(ua[k]), ey = sinf(ub[k]), ez = cosf(ub[k]) * sinf(ua[k]);
                p[k] = v3(cx + rx * ex, cy + ry * ey, cz + rz * ez);
                n[k] = v3(ex / rx, ey / ry, ez / rz);
            }
            // the underside is darker: leaves shade each other
            color_t c = r == 0 ? color_scale(color, 0.78f) : color;
            if (r == 0) {
                mesh_tri_smooth(m, p[0], p[2], p[3], n[0], n[2], n[3], c);
            } else if (r == rings - 1) {
                mesh_tri_smooth(m, p[0], p[1], p[2], n[0], n[1], n[2], c);
            } else {
                mesh_quad_smooth(m, p[0], p[1], p[2], p[3], n[0], n[1], n[2], n[3], c);
            }
        }
    }
}

void shape_tree_crown(mesh *m, float cx, float cy, float cz, float radius_x, float radius_y, color_t color,
    unsigned int seed)
{
    // the core is always drawn; the clumps around it are detail
    clump(m, cx, cy, cz, radius_x * 0.78f, radius_y * 0.8f, radius_x * 0.78f, color_scale(color, 0.9f));
    int old = mesh_set_detail(m, 1);
    int count = 6 + (int) (shape_rnd(seed, 0) * 3);
    for (int i = 0; i < count; i++) {
        float a = (float) (2 * M_PI * (i + (double) shape_rnd(seed, i + 1) * 0.6) / count);
        float up = -0.2f + shape_rnd(seed, i + 20) * 0.9f;
        float out = 0.55f + shape_rnd(seed, i + 40) * 0.2f;
        float r = 0.42f + shape_rnd(seed, i + 60) * 0.18f;
        color_t c = color_scale(color, 0.92f + shape_rnd(seed, i + 80) * 0.22f);
        clump(m, cx + cosf(a) * radius_x * out, cy + up * radius_y * 0.6f, cz + sinf(a) * radius_x * out,
            radius_x * r, radius_y * r * 1.05f, radius_x * r, c);
    }
    clump(m, cx, cy + radius_y * 0.45f, cz, radius_x * 0.45f, radius_y * 0.42f, radius_x * 0.45f,
        color_scale(color, 1.1f));
    mesh_set_detail(m, old);
}

void shape_trunk(mesh *m, float x, float z, float y, float height, float radius, color_t color, unsigned int seed)
{
    float lean_x = (shape_rnd(seed, 3) - 0.5f) * height * 0.15f;
    float lean_z = (shape_rnd(seed, 4) - 0.5f) * height * 0.15f;
    // two stacked tapering pieces, the upper one leaning
    float r1[] = { radius * 1.3f, radius, radius * 0.85f };
    float h1[] = { 0, height * 0.15f, height * 0.5f };
    shape_lathe(m, x, y, z, r1, h1, 3, 6, color, 0);
    float r2[] = { radius * 0.85f, radius * 0.6f };
    float h2[] = { 0, height * 0.5f };
    float tx = x + lean_x * 0.5f, tz = z + lean_z * 0.5f;
    shape_lathe(m, tx, y + height * 0.5f, tz, r2, h2, 2, 6, color, 2);
    int old = mesh_set_detail(m, 1);
    // a branch
    float a = shape_rnd(seed, 5) * 6.28f;
    vec3 b0 = v3(tx, y + height * 0.62f, tz);
    vec3 b1 = v3(tx + cosf(a) * height * 0.3f, y + height * 0.92f, tz + sinf(a) * height * 0.3f);
    vec3 side = v3_scale(v3_normalize(v3(-sinf(a), 0, cosf(a))), radius * 0.45f);
    vec3 in = v3(tx, y + height * 0.6f, tz);
    mesh_quad_out(m, v3_sub(b0, side), v3_add(b0, side), v3_add(b1, side), v3_sub(b1, side), v3_add(in, v3(0, 1, 0)), color);
    mesh_quad_out(m, v3_sub(b0, side), v3_add(b0, side), v3_add(b1, side), v3_sub(b1, side), v3_add(in, v3(0, -1, 0)), color);
    mesh_set_detail(m, old);
}

void shape_cypress(mesh *m, float x, float z, float y, float height, float radius, color_t color)
{
    float tr[] = { radius * 0.2f, radius * 0.18f };
    float th[] = { 0, height * 0.1f };
    shape_lathe(m, x, y, z, tr, th, 2, 5, 0x4a3524, 0);
    float r[] = { radius * 0.5f, radius * 0.95f, radius, radius * 0.8f, radius * 0.45f, 0 };
    float h[] = { height * 0.06f, height * 0.22f, height * 0.4f, height * 0.62f, height * 0.85f, height };
    shape_lathe(m, x, y, z, r, h, 6, 7, color, 1);
}

void shape_umbrella_pine(mesh *m, float x, float z, float y, float height, float radius, color_t leaf,
    color_t bark, unsigned int seed)
{
    float lean = (shape_rnd(seed, 1) - 0.5f) * 0.12f;
    float tr[] = { radius * 0.12f, radius * 0.08f, radius * 0.06f };
    float th[] = { 0, height * 0.4f, height * 0.72f };
    shape_lathe(m, x, y, z, tr, th, 3, 6, bark, 0);
    float cx = x + lean, cz = z + lean * 0.5f, cy = y + height * 0.8f;
    clump(m, cx, cy, cz, radius, height * 0.13f, radius, leaf);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 4; i++) {
        float a = (float) (M_PI / 2 * i + (double) shape_rnd(seed, i + 2));
        clump(m, cx + cosf(a) * radius * 0.55f, cy + height * 0.04f, cz + sinf(a) * radius * 0.55f, radius * 0.55f,
            height * 0.1f, radius * 0.55f, color_scale(leaf, 0.95f + shape_rnd(seed, i + 7) * 0.15f));
    }
    mesh_set_detail(m, old);
}

void shape_fir(mesh *m, float x, float z, float y, float height, float radius, color_t leaf, color_t bark)
{
    float tr[] = { radius * 0.12f, radius * 0.1f };
    float th[] = { 0, height * 0.25f };
    shape_lathe(m, x, y, z, tr, th, 2, 5, bark, 0);
    for (int i = 0; i < 3; i++) {
        float base = y + height * (0.15f + 0.25f * i);
        float r = radius * (1.0f - 0.25f * i);
        mesh_cone(m, x, z, r, base, base + height * (0.45f - 0.05f * i), 7, color_scale(leaf, 0.9f + 0.07f * i));
        // the underside of each tier
        mesh_cylinder(m, x, z, r, base - 0.001f, base, 7, color_scale(leaf, 0.6f), 0);
    }
}

void shape_palm(mesh *m, float x, float z, float y, float height, color_t leaf, color_t bark, unsigned int seed)
{
    float bend = (shape_rnd(seed, 1) - 0.5f) * 0.25f;
    float bend_z = (shape_rnd(seed, 2) - 0.5f) * 0.25f;
    const int pieces = 4;
    float px = x, pz = z;
    for (int i = 0; i < pieces; i++) {
        float t = (float) (i + 1) / pieces;
        float nx = x + bend * t * t, nz = z + bend_z * t * t;
        float r[] = { 0.03f - 0.004f * i, 0.026f - 0.004f * i };
        float h[] = { 0, height / pieces + 0.005f };
        shape_lathe(m, (px + nx) / 2, y + height * i / pieces, (pz + nz) / 2, r, h, 2, 6,
            color_scale(bark, (i & 1) ? 0.9f : 1.0f), 0);
        px = nx;
        pz = nz;
    }
    vec3 top = v3(px, y + height, pz);
    const int fronds = 8;
    for (int i = 0; i < fronds; i++) {
        float a = (float) (2 * M_PI * (i + (double) shape_rnd(seed, i + 3) * 0.4) / fronds);
        float len = height * (0.45f + shape_rnd(seed, i + 13) * 0.12f);
        vec3 dir = v3(cosf(a), 0, sinf(a));
        vec3 side = v3(-sinf(a) * 0.05f, 0, cosf(a) * 0.05f);
        vec3 mid = v3(top.x + dir.x * len * 0.5f, top.y + len * 0.12f, top.z + dir.z * len * 0.5f);
        vec3 tip = v3(top.x + dir.x * len, top.y - len * 0.35f, top.z + dir.z * len);
        color_t c = color_scale(leaf, 0.9f + shape_rnd(seed, i + 23) * 0.2f);
        vec3 up = v3(mid.x, mid.y + 1, mid.z), down = v3(mid.x, mid.y - 1, mid.z);
        mesh_tri_out(m, top, v3_add(mid, side), v3_sub(mid, side), down, c);
        mesh_tri_out(m, top, v3_add(mid, side), v3_sub(mid, side), up, color_scale(c, 0.75f));
        mesh_tri_out(m, v3_add(mid, side), tip, v3_sub(mid, side), down, c);
        mesh_tri_out(m, v3_add(mid, side), tip, v3_sub(mid, side), up, color_scale(c, 0.75f));
    }
    clump(m, top.x, top.y - 0.02f, top.z, 0.05f, 0.04f, 0.05f, color_scale(bark, 0.8f));
}

void shape_bush(mesh *m, float x, float z, float y, float radius, color_t color, unsigned int seed)
{
    clump(m, x, y + radius * 0.6f, z, radius, radius * 0.7f, radius, color);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        float a = (float) (2 * M_PI * i / 3 + (double) shape_rnd(seed, i));
        clump(m, x + cosf(a) * radius * 0.6f, y + radius * 0.45f, z + sinf(a) * radius * 0.6f, radius * 0.6f,
            radius * 0.5f, radius * 0.6f, color_scale(color, 0.9f + shape_rnd(seed, i + 5) * 0.2f));
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// Ornaments

void shape_statue_figure(mesh *m, float x, float z, float y, float height, color_t color)
{
    float h = height;
    float r[] = { h * 0.16f, h * 0.15f, h * 0.11f, h * 0.12f, h * 0.13f, h * 0.06f, h * 0.05f };
    float hh[] = { 0, h * 0.08f, h * 0.45f, h * 0.62f, h * 0.7f, h * 0.76f, h * 0.8f };
    shape_lathe(m, x, y, z, r, hh, 7, 7, color, 1);
    mesh_blob(m, x, y + h * 0.88f, z, h * 0.07f, h * 0.09f, h * 0.07f, color);
    int old = mesh_set_detail(m, 1);
    // raised right arm
    mesh_box(m, x + h * 0.1f, y + h * 0.66f, z - h * 0.025f, x + h * 0.16f, y + h * 0.98f, z + h * 0.025f, color, color);
    mesh_box(m, x - h * 0.15f, y + h * 0.4f, z - h * 0.025f, x - h * 0.1f, y + h * 0.66f, z + h * 0.025f, color, color);
    mesh_set_detail(m, old);
}

void shape_flag(mesh *m, float x, float z, float y, float height, color_t pole, color_t cloth)
{
    float r[] = { 0.008f, 0.006f };
    float h[] = { 0, height };
    shape_lathe(m, x, y, z, r, h, 2, 5, pole, 2);
    int old = mesh_set_detail(m, 1);
    mesh_blob(m, x, y + height + 0.01f, z, 0.012f, 0.012f, 0.012f, 0xd9b23c);
    mesh_set_detail(m, old);
    float top = y + height - 0.01f, bottom = top - height * 0.32f, w = height * 0.45f;
    vec3 a = v3(x, bottom, z), b = v3(x + w * 0.5f, bottom - 0.01f, z + 0.02f), c = v3(x + w, bottom, z);
    vec3 d = v3(x + w, top, z), e = v3(x + w * 0.5f, top - 0.01f, z + 0.02f), f = v3(x, top, z);
    vec3 front = v3(x + w / 2, (top + bottom) / 2, z - 1), back = v3(x + w / 2, (top + bottom) / 2, z + 1);
    mesh_quad_out(m, a, b, e, f, back, cloth);
    mesh_quad_out(m, b, c, d, e, back, cloth);
    mesh_quad_out(m, a, b, e, f, front, color_scale(cloth, 0.8f));
    mesh_quad_out(m, b, c, d, e, front, color_scale(cloth, 0.8f));
}

/** Block on a circle round (cx, cz): radius r0..r1, angles a0..a1 (radians), heights y0..y1 */
void shape_sector_block(mesh *m, float cx, float cz, float r0, float r1, float a0, float a1, float y0, float y1,
    color_t side, color_t top)
{
    // wide arcs are split so that they stay round
    int segments = (int) ceilf(fabsf(a1 - a0) / ((float) M_PI / 12) - 0.01f);
    if (segments < 1) {
        segments = 1;
    }
    vec3 up = v3(0, y1 - y0, 0);
    float rm = (r0 + r1) / 2;
    for (int i = 0; i < segments; i++) {
        float b0 = a0 + (a1 - a0) * i / segments, b1 = a0 + (a1 - a0) * (i + 1) / segments;
        float c0 = cosf(b0), s0 = sinf(b0), c1 = cosf(b1), s1 = sinf(b1);
        vec3 in0 = v3(cx + r0 * c0, y0, cz + r0 * s0), in1 = v3(cx + r0 * c1, y0, cz + r0 * s1);
        vec3 out0 = v3(cx + r1 * c0, y0, cz + r1 * s0), out1 = v3(cx + r1 * c1, y0, cz + r1 * s1);
        float bm = (b0 + b1) / 2;
        vec3 mid = v3(cx + rm * cosf(bm), (y0 + y1) / 2, cz + rm * sinf(bm));
        mesh_quad_out(m, out0, out1, v3_add(out1, up), v3_add(out0, up), mid, side);
        if (segments > 1 && r0 > 0.01f) {
            mesh_quad_out(m, in0, in1, v3_add(in1, up), v3_add(in0, up), mid, side);
        }
        if (i == 0) {
            mesh_quad_out(m, in0, out0, v3_add(out0, up), v3_add(in0, up), mid, side);
        }
        if (i == segments - 1) {
            mesh_quad_out(m, in1, out1, v3_add(out1, up), v3_add(in1, up), mid, side);
        }
        if (r0 > 0.001f) {
            mesh_quad_out(m, v3_add(in0, up), v3_add(in1, up), v3_add(out1, up), v3_add(out0, up), mid, top);
        } else {
            mesh_tri_out(m, v3_add(in0, up), v3_add(out1, up), v3_add(out0, up), v3_sub(mid, up), top);
        }
    }
}

/**
 * Round wall of `bays` stone piers with recessed panels between them (the granary's drums).
 * The first pier stands at angle `phase`.
 */
void shape_bay_drum(mesh *m, float cx, float cz, float r, float y0, float y1, int bays, float phase,
    float pier_width, color_t pier, color_t panel)
{
    // the panels: a slightly smaller cylinder
    mesh_cylinder(m, cx, cz, r - 0.03f, y0, y1, bays * 4, panel, 0);
    float half = pier_width / (2 * r);
    for (int i = 0; i < bays; i++) {
        float a = phase + 2 * (float) M_PI * i / bays;
        shape_sector_block(m, cx, cz, r - 0.05f, r + 0.01f, a - half, a + half, y0, y1, pier, pier);
    }
}

void shape_drum_arch(mesh *m, float cx, float cz, float r, float a, float w, float y0, float y1, color_t c)
{
    float ca = cosf(a), sa = sinf(a), hw = w / 2;
    vec3 t = v3(-sa, 0, ca);
    vec3 o = v3(cx + ca * r, 0, cz + sa * r);
    vec3 inside = v3(cx, (y0 + y1) / 2, cz);
    vec3 p0 = v3(o.x - t.x * hw, y0, o.z - t.z * hw), p1 = v3(o.x + t.x * hw, y0, o.z + t.z * hw);
    vec3 p2 = v3(p1.x, y1, p1.z), p3 = v3(p0.x, y1, p0.z);
    mesh_quad_out(m, p0, p1, p2, p3, inside, c);
    vec3 top = v3(o.x, y1, o.z);
    for (int i = 0; i < 6; i++) {
        float b0 = (float) M_PI * i / 6, b1 = (float) M_PI * (i + 1) / 6;
        vec3 q0 = v3(o.x + t.x * hw * cosf(b0), y1 + hw * sinf(b0), o.z + t.z * hw * cosf(b0));
        vec3 q1 = v3(o.x + t.x * hw * cosf(b1), y1 + hw * sinf(b1), o.z + t.z * hw * cosf(b1));
        mesh_tri_out(m, top, q0, q1, inside, c);
    }
}
