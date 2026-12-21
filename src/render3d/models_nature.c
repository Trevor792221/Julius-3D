// Terrain features: trees, shrubs, rocks, gardens, plazas, walls, aqueducts, bridges and fire

#include "models_internal.h"

#define PI_F 3.14159265f

// ---------------------------------------------------------------------------------------------
// Building blocks

/** Triangle with a shading normal and a colour per vertex, wound to face along the normals */
static void tri_nc(mesh *m, vec3 a, vec3 b, vec3 c, vec3 na, vec3 nb, vec3 nc, color_t ca, color_t cb,
    color_t cc)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(n, v3_add(v3_add(na, nb), nc)) < 0) {
        vec3 t = b; b = c; c = t;
        t = nb; nb = nc; nc = t;
        color_t tc = cb; cb = cc; cc = tc;
    }
    int before = m->count;
    mesh_tri_smooth(m, a, b, c, na, nb, nc, ca);
    if (m->count == before + 3) {
        m->v[before + 1].color = cb;
        m->v[before + 2].color = cc;
    }
}

/** Flat shaded triangle facing away from `inside`, with a colour per vertex */
static void tri_out_c(mesh *m, vec3 a, vec3 b, vec3 c, vec3 inside, color_t ca, color_t cb, color_t cc)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    vec3 center = v3_scale(v3_add(v3_add(a, b), c), 1.0f / 3.0f);
    if (v3_dot(n, v3_sub(center, inside)) < 0) {
        mesh_tri3(m, a, c, b, ca, cc, cb);
    } else {
        mesh_tri3(m, a, b, c, ca, cb, cc);
    }
}

/** Quad facing along `n` */
static void quad_n(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, vec3 n, color_t color)
{
    vec3 f = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(f, f) < 1e-14f) {
        f = v3_cross(v3_sub(c, a), v3_sub(d, a));
    }
    if (v3_dot(f, n) < 0) {
        mesh_quad(m, a, d, c, b, color);
    } else {
        mesh_quad(m, a, b, c, d, color);
    }
}

static float srnd(unsigned int seed, int n)
{
    return rnd(seed, n) * 2.0f - 1.0f;
}

#define LUMP_MAX_SEG 10
#define LUMP_MAX_RING 6
#define LUMP_MAX_V (2 + (LUMP_MAX_RING - 1) * LUMP_MAX_SEG)

/**
 * Soft lumpy ellipsoid for foliage: the surface is pushed in and out at random and the shading
 * normals follow the lumps, so a few triangles read as a leafy clump. Colours go from `bottom`
 * (shaded underside) to `top`. Triangles: 2 * segs * (rings - 1).
 */
static void lump(mesh *m, float cx, float cy, float cz, float rx, float ry, float rz, int segs, int rings,
    float rough, unsigned int seed, color_t top, color_t bottom)
{
    if (segs > LUMP_MAX_SEG) {
        segs = LUMP_MAX_SEG;
    }
    if (rings > LUMP_MAX_RING) {
        rings = LUMP_MAX_RING;
    }
    vec3 p[LUMP_MAX_V], na[LUMP_MAX_V], acc[LUMP_MAX_V];
    color_t col[LUMP_MAX_V];
    int nv = 2 + (rings - 1) * segs;
    p[0] = v3(cx, cy - ry * (1.0f - rough * 0.5f * rnd(seed, 1)), cz);
    na[0] = v3(0, -1, 0);
    col[0] = color_scale(bottom, 0.85f);
    p[1] = v3(cx + rx * 0.1f * srnd(seed, 2), cy + ry * (1.0f + rough * 0.3f * srnd(seed, 3)), cz);
    na[1] = v3(0, 1, 0);
    col[1] = color_scale(top, 1.05f);
    for (int r = 1; r < rings; r++) {
        // more of the rings on the upper half, which is what is seen
        float b = -PI_F / 2 + PI_F * powf((float) r / rings, 0.78f);
        float ey = sinf(b), ec = cosf(b);
        for (int i = 0; i < segs; i++) {
            int k = 2 + (r - 1) * segs + i;
            float a = 2 * PI_F * (i + 0.5f * r + 0.25f * srnd(seed, k * 3 + 7)) / segs;
            float f = 1.0f + rough * srnd(seed, k * 3 + 8);
            float ex = ec * cosf(a), ez = ec * sinf(a);
            p[k] = v3(cx + rx * ex * f, cy + ry * ey * f, cz + rz * ez * f);
            na[k] = v3_normalize(v3(ex / rx, ey / ry, ez / rz));
            float t = (ey + 1) * 0.5f;
            col[k] = color_scale(color_mix(bottom, top, t), 0.93f + 0.14f * rnd(seed, k * 3 + 9));
        }
    }
    // triangles, as vertex indices
    int tris[2 * LUMP_MAX_SEG * (LUMP_MAX_RING - 1)][3];
    int nt = 0;
    for (int i = 0; i < segs; i++) {
        int j = (i + 1) % segs;
        tris[nt][0] = 0; tris[nt][1] = 2 + i; tris[nt][2] = 2 + j; nt++;
        int last = 2 + (rings - 2) * segs;
        tris[nt][0] = 1; tris[nt][1] = last + i; tris[nt][2] = last + j; nt++;
    }
    for (int r = 1; r < rings - 1; r++) {
        int b0 = 2 + (r - 1) * segs, b1 = 2 + r * segs;
        for (int i = 0; i < segs; i++) {
            int j = (i + 1) % segs;
            tris[nt][0] = b0 + i; tris[nt][1] = b0 + j; tris[nt][2] = b1 + i; nt++;
            tris[nt][0] = b0 + j; tris[nt][1] = b1 + j; tris[nt][2] = b1 + i; nt++;
        }
    }
    for (int i = 0; i < nv; i++) {
        acc[i] = v3(0, 0, 0);
    }
    for (int t = 0; t < nt; t++) {
        vec3 a = p[tris[t][0]], b = p[tris[t][1]], c = p[tris[t][2]];
        vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
        if (v3_dot(n, v3_add(v3_add(na[tris[t][0]], na[tris[t][1]]), na[tris[t][2]])) < 0) {
            n = v3_scale(n, -1);
        }
        for (int k = 0; k < 3; k++) {
            acc[tris[t][k]] = v3_add(acc[tris[t][k]], n);
        }
    }
    vec3 n[LUMP_MAX_V];
    for (int i = 0; i < nv; i++) {
        n[i] = v3_normalize(v3_add(v3_scale(v3_normalize(acc[i]), 0.4f), v3_scale(na[i], 0.6f)));
    }
    for (int t = 0; t < nt; t++) {
        int a = tris[t][0], b = tris[t][1], c = tris[t][2];
        tri_nc(m, p[a], p[b], p[c], n[a], n[b], n[c], col[a], col[b], col[c]);
    }
}

typedef struct {
    float y, r;     // height and radius
    float ox, oz;   // offset of the centre (for leaning and curved trunks)
    color_t color;
} lring;

#define LATHE_MAX_RINGS 10
#define LATHE_MAX_SEG 10

/**
 * Smooth surface of revolution through the rings (bottom to top), with a colour per ring and
 * the radius jittered per vertex. A ring of radius 0 is a point. Optionally closes the bottom.
 */
static void lathe(mesh *m, float cx, float cz, const lring *ring, int count, int segs, float jitter,
    float twist, unsigned int seed, int cap_bottom)
{
    if (count > LATHE_MAX_RINGS) {
        count = LATHE_MAX_RINGS;
    }
    if (segs > LATHE_MAX_SEG) {
        segs = LATHE_MAX_SEG;
    }
    vec3 p[LATHE_MAX_RINGS][LATHE_MAX_SEG], n[LATHE_MAX_RINGS][LATHE_MAX_SEG];
    for (int i = 0; i < count; i++) {
        int lo = i > 0 ? i - 1 : 0, hi = i < count - 1 ? i + 1 : count - 1;
        float dr = ring[hi].r - ring[lo].r, dy = ring[hi].y - ring[lo].y;
        float len = sqrtf(dr * dr + dy * dy);
        float nr = len > 1e-6f ? dy / len : 1, ny = len > 1e-6f ? -dr / len : 0;
        for (int j = 0; j < segs; j++) {
            float a = 2 * PI_F * j / segs + twist * i;
            float r = ring[i].r * (1.0f + jitter * srnd(seed, i * 17 + j));
            p[i][j] = v3(cx + ring[i].ox + r * cosf(a), ring[i].y, cz + ring[i].oz + r * sinf(a));
            n[i][j] = v3(nr * cosf(a), ny, nr * sinf(a));
            if (ring[i].r < 1e-5f) {
                n[i][j] = v3(0, 1, 0);
            }
        }
    }
    for (int i = 0; i < count - 1; i++) {
        for (int j = 0; j < segs; j++) {
            int k = (j + 1) % segs;
            color_t c0 = ring[i].color, c1 = ring[i + 1].color;
            if (ring[i].r < 1e-5f) {
                tri_nc(m, p[i][j], p[i + 1][k], p[i + 1][j], n[i][j], n[i + 1][k], n[i + 1][j], c0, c1, c1);
            } else if (ring[i + 1].r < 1e-5f) {
                tri_nc(m, p[i][j], p[i][k], p[i + 1][j], n[i][j], n[i][k], n[i + 1][j], c0, c0, c1);
            } else {
                tri_nc(m, p[i][j], p[i][k], p[i + 1][k], n[i][j], n[i][k], n[i + 1][k], c0, c0, c1);
                tri_nc(m, p[i][j], p[i + 1][k], p[i + 1][j], n[i][j], n[i + 1][k], n[i + 1][j], c0, c1, c1);
            }
        }
    }
    if (cap_bottom && ring[0].r > 1e-5f) {
        vec3 c = v3(cx + ring[0].ox, ring[0].y, cz + ring[0].oz);
        color_t col = color_scale(ring[0].color, 0.7f);
        for (int j = 0; j < segs; j++) {
            int k = (j + 1) % segs;
            tri_out_c(m, c, p[0][j], p[0][k], v3(c.x, c.y + 1, c.z), col, col, col);
        }
    }
}

/** Tapering limb (branch) from a to b, `segs` sided, open at both ends */
static void limb(mesh *m, vec3 a, vec3 b, float ra, float rb, int segs, color_t ca, color_t cb)
{
    vec3 axis = v3_normalize(v3_sub(b, a));
    vec3 ref = fabsf(axis.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0);
    vec3 u = v3_normalize(v3_cross(axis, ref));
    vec3 w = v3_cross(axis, u);
    for (int j = 0; j < segs; j++) {
        float a0 = 2 * PI_F * j / segs, a1 = 2 * PI_F * (j + 1) / segs;
        vec3 d0 = v3_add(v3_scale(u, cosf(a0)), v3_scale(w, sinf(a0)));
        vec3 d1 = v3_add(v3_scale(u, cosf(a1)), v3_scale(w, sinf(a1)));
        vec3 p0 = v3_add(a, v3_scale(d0, ra)), p1 = v3_add(a, v3_scale(d1, ra));
        vec3 p2 = v3_add(b, v3_scale(d1, rb)), p3 = v3_add(b, v3_scale(d0, rb));
        tri_nc(m, p0, p1, p2, d0, d1, d1, ca, ca, cb);
        tri_nc(m, p0, p2, p3, d0, d1, d0, ca, cb, cb);
    }
}

/** Small four-sided pyramid (a flower, a berry, a pebble) */
static void speck(mesh *m, float x, float y, float z, float r, float h, color_t color)
{
    vec3 apex = v3(x, y + h, z);
    vec3 in = v3(x, y + h * 0.3f, z);
    vec3 c[4] = { v3(x - r, y, z), v3(x, y, z - r), v3(x + r, y, z), v3(x, y, z + r) };
    for (int i = 0; i < 4; i++) {
        tri_out_c(m, c[i], c[(i + 1) % 4], apex, in, color_scale(color, 0.85f), color_scale(color, 0.85f), color);
    }
}

/** Box turned by `yaw` around the vertical and tilted by `tilt` around its own z axis; no bottom */
static void obox(mesh *m, vec3 c, float hx, float hy, float hz, float yaw, float tilt, color_t side, color_t top)
{
    vec3 p[8];
    float cy = cosf(yaw), sy = sinf(yaw), ct = cosf(tilt), st = sinf(tilt);
    for (int i = 0; i < 8; i++) {
        float x = (i & 1) ? hx : -hx, y = (i & 2) ? hy : -hy, z = (i & 4) ? hz : -hz;
        float tx = x * ct - y * st, ty = x * st + y * ct;
        p[i] = v3(c.x + tx * cy - z * sy, c.y + ty, c.z + tx * sy + z * cy);
    }
    mesh_quad_out(m, p[2], p[3], p[7], p[6], c, top);
    mesh_quad_out(m, p[0], p[1], p[3], p[2], c, side);
    mesh_quad_out(m, p[4], p[5], p[7], p[6], c, side);
    mesh_quad_out(m, p[0], p[4], p[6], p[2], c, color_scale(side, 0.92f));
    mesh_quad_out(m, p[1], p[5], p[7], p[3], c, color_scale(side, 0.92f));
}

/**
 * Box with only some faces: bits 1 = -x, 2 = +x, 4 = -z, 8 = +z, 16 = top, 32 = bottom.
 */
enum { BF_X0 = 1, BF_X1 = 2, BF_Z0 = 4, BF_Z1 = 8, BF_TOP = 16, BF_BOTTOM = 32, BF_SIDES = 15 };

static void box_faces(mesh *m, float x0, float y0, float z0, float x1, float y1, float z1, int faces,
    color_t side, color_t top)
{
    if (faces & BF_TOP) {
        mesh_flat(m, x0, z0, x1, z1, y1, top);
    }
    if (faces & BF_BOTTOM) {
        quad_n(m, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y0, z1), v3(x0, y0, z1), v3(0, -1, 0), side);
    }
    if (faces & BF_X0) {
        quad_n(m, v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0), v3(-1, 0, 0), side);
    }
    if (faces & BF_X1) {
        quad_n(m, v3(x1, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x1, y1, z0), v3(1, 0, 0), side);
    }
    if (faces & BF_Z0) {
        quad_n(m, v3(x0, y0, z0), v3(x1, y0, z0), v3(x1, y1, z0), v3(x0, y1, z0), v3(0, 0, -1), side);
    }
    if (faces & BF_Z1) {
        quad_n(m, v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1), v3(0, 0, 1), side);
    }
}

// Local frame for walls, aqueducts and bridges: u runs along the piece, w across it (0 = the
// middle of the tile), y up. axis 0: u along x; axis 1: u along z.
static vec3 fp(int axis, float u, float y, float w)
{
    return axis ? v3(0.5f + w, y, u) : v3(u, y, 0.5f + w);
}

static vec3 fn(int axis, float nu, float ny, float nw)
{
    return axis ? v3(nw, ny, nu) : v3(nu, ny, nw);
}

/** Quad in the local frame: the corners are (u, y, w) triples */
static void lquad(mesh *m, int axis, float u0, float y0, float w0, float u1, float y1, float w1,
    float u2, float y2, float w2, float u3, float y3, float w3, vec3 local_normal, color_t color)
{
    quad_n(m, fp(axis, u0, y0, w0), fp(axis, u1, y1, w1), fp(axis, u2, y2, w2), fp(axis, u3, y3, w3),
        fn(axis, local_normal.x, local_normal.y, local_normal.z), color);
}

/** Box in the local frame. Face bits: 1 = -u, 2 = +u, 4 = -w, 8 = +w, 16 = top */
static void lbox(mesh *m, int axis, float u0, float u1, float y0, float y1, float w0, float w1, int faces,
    color_t side, color_t top)
{
    vec3 a = fp(axis, u0, y0, w0), b = fp(axis, u1, y1, w1);
    int f = faces & BF_TOP;
    if (axis == 0) {
        f |= faces & 15;
    } else {
        // u is z and w is x
        if (faces & 1) f |= BF_Z0;
        if (faces & 2) f |= BF_Z1;
        if (faces & 4) f |= BF_X0;
        if (faces & 8) f |= BF_X1;
    }
    box_faces(m, fminf(a.x, b.x), y0, fminf(a.z, b.z), fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z), f, side, top);
}

// ---------------------------------------------------------------------------------------------
// Trees

static color_t shade(color_t c, float f)
{
    return color_scale(c, f);
}

static void tree_broadleaf(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(rnd(seed, 30) < 0.5f ? 0x4f7a32 : 0x5a8034, seed, 0.12f);
    color_t bark = color_vary(0x5e4430, seed + 1, 0.1f);
    float lx = srnd(seed, 10) * 0.05f * s, lz = srnd(seed, 11) * 0.05f * s;
    float trunk_h = (0.26f + 0.06f * rnd(seed, 12)) * s;
    lring trunk[3] = {
        { 0, 0.045f * s, 0, 0, shade(bark, 0.8f) },
        { trunk_h * 0.4f, 0.031f * s, lx * 0.3f, lz * 0.3f, bark },
        { trunk_h + 0.05f * s, 0.022f * s, lx, lz, shade(bark, 0.9f) }
    };
    lathe(m, x, z, trunk, 3, 5, 0.1f, 0.2f, seed, 0);
    float cx = x + lx, cz = z + lz;
    float R = (0.27f + 0.06f * rnd(seed, 13)) * s;
    float H = (0.18f + 0.05f * rnd(seed, 14)) * s;
    float cy = trunk_h + H * 0.9f;
    color_t top = shade(leaf, 1.22f), bottom = shade(leaf, 0.58f);
    lump(m, cx, cy, cz, R, H, R * (0.9f + 0.15f * rnd(seed, 15)), 7, 4, 0.16f, seed, top, bottom);
    float a = rnd(seed, 16) * 2 * PI_F;
    lump(m, cx + cosf(a) * R * 0.62f, cy - H * 0.15f, cz + sinf(a) * R * 0.62f, R * 0.58f, H * 0.75f, R * 0.58f,
        6, 3, 0.14f, seed + 3, shade(leaf, 1.12f), bottom);
    int old = mesh_set_detail(m, 1);
    float b = a + PI_F * (0.7f + 0.6f * rnd(seed, 17));
    lump(m, cx + cosf(b) * R * 0.5f, cy + H * 0.35f, cz + sinf(b) * R * 0.5f, R * 0.55f, H * 0.7f, R * 0.55f,
        6, 3, 0.14f, seed + 5, shade(leaf, 1.3f), shade(leaf, 0.75f));
    // a bough reaching into the crown
    limb(m, v3(x + lx * 0.6f, trunk_h * 0.7f, z + lz * 0.6f),
        v3(cx + cosf(a) * R * 0.5f, cy - H * 0.4f, cz + sinf(a) * R * 0.5f), 0.016f * s, 0.008f * s, 4, bark, bark);
    mesh_set_detail(m, old);
}

static void tree_cypress(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(0x34552c, seed, 0.1f);
    float H = (0.78f + 0.28f * rnd(seed, 20)) * s;
    float R = (0.085f + 0.02f * rnd(seed, 21)) * s;
    float lx = srnd(seed, 22) * 0.02f, lz = srnd(seed, 23) * 0.02f;
    lring trunk[2] = { { 0, 0.02f * s, 0, 0, 0x4a3524 }, { 0.08f * H, 0.016f * s, 0, 0, 0x4a3524 } };
    lathe(m, x, z, trunk, 2, 5, 0, 0, seed, 0);
    lring crown[7] = {
        { 0.05f * H, 0.5f * R, 0, 0, shade(leaf, 0.6f) },
        { 0.18f * H, 0.95f * R, lx * 0.2f, lz * 0.2f, shade(leaf, 0.8f) },
        { 0.36f * H, 1.0f * R, lx * 0.4f, lz * 0.4f, shade(leaf, 0.95f) },
        { 0.56f * H, 0.86f * R, lx * 0.6f, lz * 0.6f, leaf },
        { 0.75f * H, 0.58f * R, lx * 0.8f, lz * 0.8f, shade(leaf, 1.08f) },
        { 0.9f * H, 0.28f * R, lx, lz, shade(leaf, 1.15f) },
        { H, 0, lx * 1.1f, lz * 1.1f, shade(leaf, 1.2f) }
    };
    lathe(m, x, z, crown, 7, 7, 0.14f, 0.35f, seed, 1);
}

static void tree_umbrella_pine(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(0x3f6a2e, seed, 0.1f);
    color_t bark = color_vary(0x6e4a32, seed + 1, 0.1f);
    float H = (0.68f + 0.2f * rnd(seed, 30)) * s;
    float a = rnd(seed, 31) * 2 * PI_F;
    float lean = (0.06f + 0.06f * rnd(seed, 32)) * s;
    float lx = cosf(a) * lean, lz = sinf(a) * lean;
    lring trunk[4] = {
        { 0, 0.034f * s, 0, 0, shade(bark, 0.8f) },
        { 0.3f * H, 0.025f * s, lx * 0.15f, lz * 0.15f, bark },
        { 0.6f * H, 0.021f * s, lx * 0.55f, lz * 0.55f, bark },
        { 0.84f * H, 0.016f * s, lx, lz, shade(bark, 1.1f) }
    };
    lathe(m, x, z, trunk, 4, 5, 0.06f, 0, seed, 0);
    float cx = x + lx, cz = z + lz, cy = 0.88f * H;
    float R = (0.3f + 0.05f * rnd(seed, 33)) * s;
    lump(m, cx, cy, cz, R, 0.085f * s, R * 0.92f, 8, 4, 0.13f, seed, shade(leaf, 1.25f), shade(leaf, 0.5f));
    float b = a + PI_F * (0.8f + 0.4f * rnd(seed, 34));
    lump(m, cx + cosf(b) * R * 0.55f, cy - 0.07f * s, cz + sinf(b) * R * 0.55f, R * 0.5f, 0.06f * s, R * 0.5f,
        6, 3, 0.12f, seed + 2, shade(leaf, 1.15f), shade(leaf, 0.5f));
    int old = mesh_set_detail(m, 1);
    limb(m, v3(x + lx * 0.7f, 0.7f * H, z + lz * 0.7f), v3(cx + cosf(b) * R * 0.5f, cy - 0.1f * s,
        cz + sinf(b) * R * 0.5f), 0.012f * s, 0.007f * s, 4, bark, bark);
    mesh_set_detail(m, old);
}

static void tree_olive(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(0x76875a, seed, 0.08f);
    color_t bark = color_vary(0x6a5d4e, seed + 1, 0.08f);
    float H = (0.44f + 0.1f * rnd(seed, 40)) * s;
    lring trunk[3] = {
        { 0, 0.045f * s, 0, 0, shade(bark, 0.8f) },
        { 0.1f * H, 0.036f * s, srnd(seed, 41) * 0.015f, srnd(seed, 42) * 0.015f, bark },
        { 0.32f * H, 0.03f * s, srnd(seed, 43) * 0.02f, srnd(seed, 44) * 0.02f, bark }
    };
    lathe(m, x, z, trunk, 3, 5, 0.15f, 0.5f, seed, 0);
    vec3 fork = v3(x + trunk[2].ox, trunk[2].y, z + trunk[2].oz);
    float a = rnd(seed, 45) * 2 * PI_F;
    color_t top = shade(leaf, 1.25f), bottom = shade(leaf, 0.62f);
    float R = 0.16f * s;
    for (int i = 0; i < 3; i++) {
        float ai = a + i * 2.1f + 0.3f * srnd(seed, 46 + i);
        float d = 0.1f * s;
        float cy = H * (0.78f + 0.1f * rnd(seed, 50 + i));
        vec3 c = v3(fork.x + cosf(ai) * d, cy, fork.z + sinf(ai) * d);
        if (i < 2) {
            limb(m, fork, v3(c.x, cy - 0.05f * s, c.z), 0.02f * s, 0.011f * s, 4, bark, shade(bark, 1.1f));
        }
        float r = R * (0.85f + 0.3f * rnd(seed, 55 + i));
        lump(m, c.x, c.y, c.z, r, r * 0.6f, r, 6, 3, 0.15f, seed + (unsigned int) i * 7, top, bottom);
    }
}

static void tree_spruce(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(rnd(seed, 60) < 0.5f ? 0x2c4f30 : 0x34583a, seed, 0.1f);
    float H = (0.72f + 0.3f * rnd(seed, 61)) * s;
    float R = (0.25f + 0.05f * rnd(seed, 62)) * s;
    int tiers = rnd(seed, 63) < 0.5f ? 4 : 5;
    lring trunk[2] = { { 0, 0.026f * s, 0, 0, 0x4a3424 }, { 0.22f * H, 0.018f * s, 0, 0, 0x4a3424 } };
    lathe(m, x, z, trunk, 2, 5, 0, 0, seed, 0);
    float lx = srnd(seed, 64) * 0.015f, lz = srnd(seed, 65) * 0.015f;
    for (int t = 0; t < tiers; t++) {
        float f = (float) t / tiers;
        float yb = H * (0.1f + 0.74f * f);
        float yt = t == tiers - 1 ? H : yb + H * (0.36f - 0.1f * f);
        float r = R * (1.0f - 0.78f * f) * (0.92f + 0.16f * rnd(seed, 70 + t));
        float rot = rnd(seed, 80 + t) * PI_F;
        vec3 apex = v3(x + lx * (f + 0.2f), yt, z + lz * (f + 0.2f));
        vec3 under = v3(x, yb + 0.05f * s, z);
        vec3 rim[8];
        vec3 rn[8];
        for (int i = 0; i < 8; i++) {
            float ai = rot + i * PI_F / 4;
            float ri = r * ((i & 1) ? 0.72f : 1.0f) * (0.92f + 0.16f * rnd(seed, 90 + t * 8 + i));
            float droop = (i & 1) ? 0.012f * s : -0.022f * s;
            rim[i] = v3(x + ri * cosf(ai), yb + droop, z + ri * sinf(ai));
            rn[i] = v3_normalize(v3(cosf(ai) * (yt - yb), r * 0.8f, sinf(ai) * (yt - yb)));
        }
        color_t ct = shade(leaf, 1.12f + 0.04f * t), cr = shade(leaf, 0.82f), cu = shade(leaf, 0.45f);
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            vec3 mid = v3_normalize(v3_add(rn[i], rn[j]));
            tri_nc(m, rim[i], rim[j], apex, rn[i], rn[j], v3_normalize(v3_add(mid, v3(0, 1.5f, 0))), cr, cr, ct);
            tri_nc(m, rim[i], under, rim[j], v3(0, -1, 0), v3(0, -1, 0), v3(0, -1, 0), cu, shade(cu, 0.7f), cu);
        }
    }
}

static void tree_scots_pine(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(0x365c34, seed, 0.1f);
    float H = (0.82f + 0.22f * rnd(seed, 100)) * s;
    float lx = srnd(seed, 101) * 0.05f * s, lz = srnd(seed, 102) * 0.05f * s;
    lring trunk[3] = {
        { 0, 0.03f * s, 0, 0, 0x5a4030 },
        { 0.4f * H, 0.022f * s, lx * 0.4f, lz * 0.4f, 0x8a5636 },
        { 0.8f * H, 0.015f * s, lx, lz, 0xa8683e }
    };
    lathe(m, x, z, trunk, 3, 5, 0.05f, 0, seed, 0);
    float cx = x + lx, cz = z + lz;
    float R = (0.2f + 0.04f * rnd(seed, 103)) * s;
    color_t top = shade(leaf, 1.2f), bottom = shade(leaf, 0.5f);
    lump(m, cx, 0.86f * H, cz, R, 0.11f * s, R * 0.9f, 7, 4, 0.16f, seed, top, bottom);
    float a = rnd(seed, 104) * 2 * PI_F;
    vec3 c2 = v3(x + lx * 0.6f + cosf(a) * R * 0.75f, 0.68f * H, z + lz * 0.6f + sinf(a) * R * 0.75f);
    lump(m, c2.x, c2.y, c2.z, R * 0.6f, 0.07f * s, R * 0.6f, 6, 3, 0.15f, seed + 3, top, bottom);
    int old = mesh_set_detail(m, 1);
    float b = a + PI_F * (0.8f + 0.4f * rnd(seed, 105));
    vec3 c3 = v3(x + lx * 0.8f + cosf(b) * R * 0.7f, 0.78f * H, z + lz * 0.8f + sinf(b) * R * 0.7f);
    lump(m, c3.x, c3.y, c3.z, R * 0.55f, 0.065f * s, R * 0.55f, 6, 3, 0.15f, seed + 5, top, bottom);
    limb(m, v3(x + lx * 0.55f, 0.6f * H, z + lz * 0.55f), c2, 0.01f * s, 0.006f * s, 3, 0x8a5636, 0x8a5636);
    mesh_set_detail(m, old);
}

static void tree_birch(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(rnd(seed, 110) < 0.5f ? 0x7ea245 : 0x8aa64a, seed, 0.1f);
    float H = (0.7f + 0.22f * rnd(seed, 111)) * s;
    float lx = srnd(seed, 112) * 0.06f * s, lz = srnd(seed, 113) * 0.06f * s;
    lring trunk[4] = {
        { 0, 0.026f * s, 0, 0, 0x4e463e },
        { 0.12f * H, 0.02f * s, lx * 0.1f, lz * 0.1f, 0xe0dbcf },
        { 0.45f * H, 0.016f * s, lx * 0.5f, lz * 0.5f, 0xc9c3b6 },
        { 0.82f * H, 0.01f * s, lx, lz, 0xe6e1d6 }
    };
    lathe(m, x, z, trunk, 4, 5, 0.05f, 0, seed, 0);
    color_t top = shade(leaf, 1.22f), bottom = shade(leaf, 0.6f);
    float a = rnd(seed, 114) * 2 * PI_F;
    for (int i = 0; i < 3; i++) {
        float ai = a + i * 2.3f;
        float d = (i == 2 ? 0.015f : 0.06f) * s;
        float cy = H * (0.56f + 0.15f * i);
        float f = cy / H;
        float r = (0.125f - 0.022f * i) * s;
        lump(m, x + lx * f / 0.82f + cosf(ai) * d, cy, z + lz * f / 0.82f + sinf(ai) * d, r, r * 1.45f, r, 6, 3,
            0.15f, seed + (unsigned int) i * 5, top, bottom);
    }
}

/** One frond of a palm: an arched leaf with a raised spine, closed underneath */
static void palm_frond(mesh *m, vec3 base, float a, float len, float droop, float width, color_t leaf, color_t tip)
{
    vec3 dir = v3(cosf(a), 0, sinf(a));
    vec3 side = v3(-sinf(a), 0, cosf(a));
    vec3 up = v3(0, 1, 0);
    vec3 p0 = v3_add(base, v3_scale(dir, 0.012f));
    vec3 p1 = v3_add(base, v3_add(v3_scale(dir, len * 0.5f), v3_scale(up, len * (0.2f - droop * 0.25f))));
    vec3 p2 = v3_add(base, v3_add(v3_scale(dir, len * (1.0f - droop * 0.15f)), v3_scale(up, -len * (0.05f + droop * 0.5f))));
    float w0 = width * 0.25f, w1 = width;
    vec3 s0 = v3_add(p0, v3_scale(up, w0 * 0.5f));
    vec3 l0 = v3_add(p0, v3_scale(side, w0)), r0 = v3_sub(p0, v3_scale(side, w0));
    vec3 s1 = v3_add(p1, v3_scale(up, w1 * 0.35f));
    vec3 l1 = v3_add(v3_add(p1, v3_scale(side, w1)), v3_scale(up, -w1 * 0.15f));
    vec3 r1 = v3_add(v3_sub(p1, v3_scale(side, w1)), v3_scale(up, -w1 * 0.15f));
    vec3 in0 = v3_scale(v3_add(v3_add(v3_add(s0, l0), v3_add(r0, s1)), v3_add(l1, r1)), 1.0f / 6.0f);
    color_t under = shade(leaf, 0.62f);
    tri_out_c(m, s0, l0, l1, in0, leaf, leaf, leaf);
    tri_out_c(m, s0, l1, s1, in0, leaf, leaf, leaf);
    tri_out_c(m, s0, s1, r1, in0, shade(leaf, 0.92f), shade(leaf, 0.92f), shade(leaf, 0.92f));
    tri_out_c(m, s0, r1, r0, in0, shade(leaf, 0.92f), shade(leaf, 0.92f), shade(leaf, 0.92f));
    tri_out_c(m, l0, r0, r1, in0, under, under, under);
    tri_out_c(m, l0, r1, l1, in0, under, under, under);
    vec3 in1 = v3_scale(v3_add(v3_add(s1, l1), v3_add(r1, p2)), 0.25f);
    tri_out_c(m, s1, l1, p2, in1, leaf, leaf, tip);
    tri_out_c(m, s1, p2, r1, in1, shade(leaf, 0.92f), tip, shade(leaf, 0.92f));
    tri_out_c(m, l1, r1, p2, in1, under, under, shade(tip, 0.7f));
}

static void tree_palm(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(0x5e8a34, seed, 0.12f);
    color_t bark = color_vary(0x8a6c4c, seed + 1, 0.08f);
    float H = (0.62f + 0.22f * rnd(seed, 120)) * s;
    float a = rnd(seed, 121) * 2 * PI_F;
    float bend = (0.04f + 0.08f * rnd(seed, 122)) * s;
    float bx = cosf(a) * bend, bz = sinf(a) * bend;
    lring trunk[5];
    for (int i = 0; i < 5; i++) {
        float t = i / 4.0f;
        trunk[i].y = H * t;
        trunk[i].r = (0.034f - 0.012f * t) * s * (i == 0 ? 1.3f : 1.0f);
        trunk[i].ox = bx * t * t;
        trunk[i].oz = bz * t * t;
        trunk[i].color = shade(bark, (i & 1) ? 0.82f : 1.0f);
    }
    lathe(m, x, z, trunk, 5, 5, 0.06f, 0.4f, seed, 0);
    vec3 top = v3(x + bx, H, z + bz);
    color_t tip = color_mix(leaf, 0xa8a050, 0.55f);
    const int fronds = 7;
    for (int i = 0; i < fronds; i++) {
        float fa = 2 * PI_F * (i + 0.35f * rnd(seed, 123 + i)) / fronds;
        float len = (0.3f + 0.09f * rnd(seed, 130 + i)) * s;
        float droop = 0.35f + 0.65f * rnd(seed, 140 + i);
        palm_frond(m, top, fa, len, droop, 0.05f * s, shade(leaf, 0.92f + 0.18f * rnd(seed, 150 + i)), tip);
    }
    // crown shaft
    speck(m, top.x, H - 0.035f * s, top.z, 0.03f * s, 0.05f * s, shade(bark, 0.8f));
    int old = mesh_set_detail(m, 1);
    // hanging clusters of dates
    for (int i = 0; i < 2; i++) {
        float da = a + PI_F * (0.5f + i);
        vec3 c = v3(top.x + cosf(da) * 0.03f * s, H - 0.06f * s, top.z + sinf(da) * 0.03f * s);
        speck(m, c.x, c.y, c.z, 0.018f * s, 0.035f * s, 0xc8822e);
    }
    mesh_set_detail(m, old);
}

static void tree_acacia(mesh *m, float x, float z, float s, unsigned int seed)
{
    color_t leaf = color_vary(0x7a8a46, seed, 0.1f);
    color_t bark = color_vary(0x5e4a38, seed + 1, 0.08f);
    float H = (0.42f + 0.14f * rnd(seed, 160)) * s;
    float a = rnd(seed, 161) * 2 * PI_F;
    float lx = cosf(a) * 0.04f * s, lz = sinf(a) * 0.04f * s;
    lring trunk[3] = {
        { 0, 0.032f * s, 0, 0, shade(bark, 0.8f) },
        { 0.25f * H, 0.024f * s, lx * 0.5f, lz * 0.5f, bark },
        { 0.5f * H, 0.02f * s, lx, lz, bark }
    };
    lathe(m, x, z, trunk, 3, 5, 0.1f, 0.3f, seed, 0);
    vec3 fork = v3(x + lx, 0.5f * H, z + lz);
    color_t top = color_mix(shade(leaf, 1.2f), 0xb8b060, 0.2f), bottom = shade(leaf, 0.55f);
    for (int i = 0; i < 2; i++) {
        float ai = a + PI_F * (0.5f + i) + 0.4f * srnd(seed, 162 + i);
        float d = 0.12f * s;
        vec3 c = v3(fork.x + cosf(ai) * d, H * (0.88f + 0.12f * rnd(seed, 164 + i)), fork.z + sinf(ai) * d);
        limb(m, fork, v3(c.x, c.y - 0.03f * s, c.z), 0.016f * s, 0.009f * s, 4, bark, bark);
        float r = (0.15f + 0.04f * rnd(seed, 166 + i)) * s;
        lump(m, c.x, c.y, c.z, r, 0.05f * s, r * 0.85f, 7, 3, 0.2f, seed + (unsigned int) i * 9, top, bottom);
    }
    int old = mesh_set_detail(m, 1);
    lump(m, fork.x + cosf(a) * 0.03f * s, H * 1.02f, fork.z + sinf(a) * 0.03f * s, 0.11f * s, 0.045f * s, 0.11f * s,
        6, 3, 0.2f, seed + 21, top, bottom);
    mesh_set_detail(m, old);
}

void model_tree(mesh *out, float cx, float cz, int climate, unsigned int seed)
{
    float s = 0.92f + 0.34f * rnd(seed, 1);
    float x = cx + srnd(seed, 2) * 0.1f, z = cz + srnd(seed, 3) * 0.1f;
    float kind = rnd(seed, 7);
    if (climate == CLIMATE_NORTHERN) {
        if (kind < 0.5f) {
            tree_spruce(out, x, z, s, seed);
        } else if (kind < 0.72f) {
            tree_scots_pine(out, x, z, s, seed);
        } else {
            tree_birch(out, x, z, s, seed);
        }
    } else if (climate == CLIMATE_DESERT) {
        if (kind < 0.62f) {
            tree_palm(out, x, z, s, seed);
        } else {
            tree_acacia(out, x, z, s, seed);
        }
    } else {
        if (kind < 0.45f) {
            tree_broadleaf(out, x, z, s, seed);
        } else if (kind < 0.62f) {
            tree_cypress(out, x, z, s, seed);
        } else if (kind < 0.82f) {
            tree_umbrella_pine(out, x, z, s, seed);
        } else {
            tree_olive(out, x, z, s, seed);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Shrubs, rocks and rubble

void model_shrub(mesh *out, float cx, float cz, unsigned int seed)
{
    static const color_t GREENS[] = { 0x5a7a32, 0x4a6e2e, 0x6e8040, 0x587a3e };
    static const color_t FLOWERS[] = { FLOWER_RED, FLOWER_YELLOW, 0xeeeae6, 0x9a5ab0 };
    color_t leaf = color_vary(GREENS[hash(seed) & 3], seed, 0.1f);
    color_t top = shade(leaf, 1.22f), bottom = shade(leaf, 0.55f);
    float x = cx + srnd(seed, 1) * 0.12f, z = cz + srnd(seed, 2) * 0.12f;
    float r = 0.12f + 0.05f * rnd(seed, 3);
    float a = rnd(seed, 4) * 2 * PI_F;
    float x2 = x + cosf(a) * r * 1.1f, z2 = z + sinf(a) * r * 1.1f;
    int variant = (int) (hash(seed + 7) % 3);
    if (variant == 0) {
        // a big clump and a small one, and grass
        lump(out, x, r * 0.62f, z, r * 1.05f, r * 0.78f, r, 7, 3, 0.12f, seed, top, bottom);
        float r2 = r * 0.7f;
        lump(out, x2, r2 * 0.6f, z2, r2, r2 * 0.8f, r2, 6, 3, 0.12f, seed + 1, shade(top, 1.05f), bottom);
        int old = mesh_set_detail(out, 1);
        for (int i = 0; i < 2; i++) {
            float ga = a + PI_F + 0.9f * i;
            speck(out, x + cosf(ga) * r * 1.25f, 0, z + sinf(ga) * r * 1.25f, 0.02f, 0.05f, shade(leaf, 1.1f));
        }
        mesh_set_detail(out, old);
        return;
    }
    if (variant == 1) {
        // one big rounded bush
        lump(out, x, r * 0.62f, z, r * 1.15f, r * 0.75f, r * 1.05f, 8, 4, 0.12f, seed, top, bottom);
    } else {
        // two clumps
        lump(out, x, r * 0.6f, z, r, r * 0.72f, r * 0.95f, 6, 3, 0.14f, seed, top, bottom);
        float r2 = r * (0.65f + 0.2f * rnd(seed, 5));
        lump(out, x2, r2 * 0.6f, z2, r2, r2 * 0.75f, r2, 6, 3, 0.14f, seed + 1, shade(top, 1.05f), bottom);
    }
    int old = mesh_set_detail(out, 1);
    if (variant == 2) {
        // flowers or berries
        color_t flower = FLOWERS[(hash(seed + 3) >> 4) & 3];
        for (int i = 0; i < 3; i++) {
            float fa = a + 2.1f * i + 0.5f;
            float fr = r * (0.45f + 0.3f * rnd(seed, 10 + i));
            speck(out, x + cosf(fa) * fr, r * 1.08f, z + sinf(fa) * fr, 0.02f, 0.022f, flower);
        }
    } else {
        // a tuft of grass at the foot
        for (int i = 0; i < 3; i++) {
            float ga = a + PI_F + 0.7f * i;
            speck(out, x + cosf(ga) * r * 1.25f, 0, z + sinf(ga) * r * 1.25f, 0.02f, 0.05f, shade(leaf, 1.1f));
        }
    }
    mesh_set_detail(out, old);
}

/**
 * A faceted boulder: rings of jittered points, flat shaded so the facets catch the light, darker
 * at the foot and weathered (sometimes mossy) on top. Triangles: 5 * segs.
 */
static void boulder(mesh *m, float x, float z, float rx, float rz, float h, float yaw, float shear,
    int segs, unsigned int seed, color_t color, int mossy)
{
    if (segs > 9) {
        segs = 9;
    }
    static const float RING_Y[3] = { -0.04f, 0.34f, 0.76f };
    static const float RING_R[3] = { 0.92f, 1.0f, 0.62f };
    vec3 p[3][9];
    color_t c[3][9];
    color_t moss = 0x6f7d48;
    float cy = cosf(yaw), sy = sinf(yaw);
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < segs; i++) {
            int k = r * 9 + i;
            float a = 2 * PI_F * (i + 0.35f * srnd(seed, k * 4) + 0.5f * r) / segs;
            float rr = RING_R[r] * (1.0f + 0.2f * srnd(seed, k * 4 + 1));
            if (r == 1) {
                rr += 0.1f * rnd(seed, 200);
            }
            float y = h * (RING_Y[r] + (r ? 0.1f * srnd(seed, k * 4 + 2) : 0));
            float lx = cosf(a) * rr * rx, lz = sinf(a) * rr * rz;
            p[r][i] = v3(x + lx * cy - lz * sy + shear * y, y, z + lx * sy + lz * cy);
            float f = (r == 0 ? 0.78f : (r == 1 ? 0.95f : 1.06f)) + 0.08f * srnd(seed, k * 4 + 3);
            c[r][i] = color_scale(color, f);
            if (mossy && r == 2 && rnd(seed, k + 50) < 0.6f) {
                c[r][i] = color_mix(c[r][i], moss, 0.45f);
            }
        }
    }
    vec3 top = v3(x + rx * 0.15f * srnd(seed, 210) + shear * h, h * (0.95f + 0.1f * rnd(seed, 211)),
        z + rz * 0.15f * srnd(seed, 212));
    color_t ctop = color_scale(color, 1.1f);
    if (mossy) {
        ctop = color_mix(ctop, moss, 0.5f);
    }
    vec3 in = v3(x + shear * h * 0.4f, h * 0.4f, z);
    for (int r = 0; r < 2; r++) {
        for (int i = 0; i < segs; i++) {
            int j = (i + 1) % segs;
            tri_out_c(m, p[r][i], p[r][j], p[r + 1][i], in, c[r][i], c[r][j], c[r + 1][i]);
            tri_out_c(m, p[r][j], p[r + 1][j], p[r + 1][i], in, c[r][j], c[r + 1][j], c[r + 1][i]);
        }
    }
    for (int i = 0; i < segs; i++) {
        int j = (i + 1) % segs;
        tri_out_c(m, p[2][i], p[2][j], top, in, c[2][i], c[2][j], ctop);
    }
}

void model_rock(mesh *out, float cx, float cz, unsigned int seed, int large)
{
    static const color_t ROCKS[] = { ROCK, 0x958d80, 0x8a8478, 0x9c9282 };
    color_t color = color_vary(ROCKS[hash(seed) & 3], seed, 0.06f);
    int mossy = rnd(seed, 1) < 0.4f;
    float yaw = rnd(seed, 2) * 2 * PI_F;
    float x = cx + srnd(seed, 3) * 0.08f, z = cz + srnd(seed, 4) * 0.08f;
    if (large) {
        float w = 0.25f + 0.05f * rnd(seed, 5);
        float h = 0.28f + 0.1f * rnd(seed, 6);
        boulder(out, x, z, w, w * (0.7f + 0.2f * rnd(seed, 7)), h, yaw, 0.12f * srnd(seed, 8), 8, seed, color,
            mossy);
        float a = yaw + PI_F * (0.6f + 0.5f * rnd(seed, 9));
        float w2 = w * 0.55f;
        boulder(out, x + cosf(a) * w * 0.95f, z + sinf(a) * w * 0.95f, w2, w2 * 0.8f, h * 0.55f, yaw + 1.3f,
            -0.25f * cosf(a), 5, seed + 11, color_scale(color, 0.95f), mossy);
        a += PI_F * 0.9f;
        boulder(out, x + cosf(a) * w * 1.15f, z + sinf(a) * w * 1.15f, 0.06f, 0.05f, 0.06f, yaw, 0, 3, seed + 23,
            color_scale(color, 1.04f), 0);
    } else {
        float w = 0.15f + 0.05f * rnd(seed, 5);
        float h = 0.13f + 0.08f * rnd(seed, 6);
        boulder(out, x, z, w, w * (0.7f + 0.2f * rnd(seed, 7)), h, yaw, 0.08f * srnd(seed, 8), 7, seed, color,
            mossy);
        float a = yaw + PI_F * (0.5f + 0.6f * rnd(seed, 9));
        float w2 = w * 0.6f;
        boulder(out, x + cosf(a) * w * 1.2f, z + sinf(a) * w * 1.2f, w2, w2 * 0.8f, h * 0.6f, yaw + 2.1f, 0, 5,
            seed + 13, color_scale(color, 0.97f), mossy);
        a += PI_F * 0.85f;
        boulder(out, x + cosf(a) * w * 1.3f, z + sinf(a) * w * 1.3f, 0.045f, 0.04f, 0.045f, yaw, 0, 3, seed + 29,
            color_scale(color, 1.05f), 0);
    }
}

void model_rubble(mesh *out, float cx, float cz, unsigned int seed)
{
    // a patch of dust and broken stone
    vec3 center = v3(cx, 0.004f, cz);
    color_t dust = color_vary(0x9a8a72, seed, 0.05f);
    vec3 prev = v3(0, 0, 0);
    for (int i = 0; i <= 8; i++) {
        float a = 2 * PI_F * (i % 8) / 8;
        float r = 0.36f + 0.08f * srnd(seed, 40 + (i % 8));
        vec3 p = v3(cx + cosf(a) * r, 0.004f, cz + sinf(a) * r);
        if (i > 0) {
            tri_out_c(out, center, prev, p, v3(cx, -1, cz), dust, color_scale(dust, 1.05f), color_scale(dust, 1.05f));
        }
        prev = p;
    }
    // a broken stub of wall
    float wa = rnd(seed, 90) * PI_F;
    obox(out, v3(cx + 0.18f * cosf(wa + 2), 0.05f, cz + 0.18f * sinf(wa + 2)), 0.12f, 0.05f, 0.03f, wa, 0,
        color_vary(PLASTER, seed, 0.05f), color_vary(0xc8bca4, seed, 0.05f));
    obox(out, v3(cx + 0.18f * cosf(wa + 2) + 0.05f * cosf(wa), 0.11f, cz + 0.18f * sinf(wa + 2) + 0.05f * sinf(wa)),
        0.06f, 0.03f, 0.028f, wa, 0.15f, color_vary(PLASTER, seed + 1, 0.05f), color_vary(0xc8bca4, seed, 0.05f));
    // stone blocks and bricks
    static const color_t PIECES[3] = { STONE, 0xb8ae9c, 0xa8644a };
    for (int i = 0; i < 7; i++) {
        float a = 2 * PI_F * (i + 0.5f * rnd(seed, i)) / 7;
        float d = 0.08f + 0.24f * rnd(seed, i + 10);
        float sz = 0.025f + 0.03f * rnd(seed, i + 20);
        color_t c = color_vary(PIECES[i % 3], seed + (unsigned int) i, 0.08f);
        obox(out, v3(cx + cosf(a) * d, sz * 0.6f, cz + sinf(a) * d), sz * 1.3f, sz * 0.75f, sz,
            rnd(seed, i + 30) * PI_F, 0.5f * srnd(seed, i + 40), c, color_scale(c, 1.08f));
    }
    // a fallen column drum
    float a = rnd(seed, 50) * PI_F;
    vec3 col = v3(cx + 0.08f * srnd(seed, 51), 0.05f, cz + 0.08f * srnd(seed, 52));
    limb(out, v3(col.x - cosf(a) * 0.11f, col.y, col.z - sinf(a) * 0.11f),
        v3(col.x + cosf(a) * 0.11f, col.y, col.z + sinf(a) * 0.11f), 0.05f, 0.048f, 6, MARBLE_SHADE, MARBLE);
    // its end faces
    for (int e = 0; e < 2; e++) {
        float sgn = e ? 1.0f : -1.0f;
        vec3 ce = v3(col.x + cosf(a) * 0.11f * sgn, col.y, col.z + sinf(a) * 0.11f * sgn);
        vec3 axis = v3(cosf(a) * sgn, 0, sinf(a) * sgn);
        vec3 u = v3(0, 1, 0), w = v3_cross(axis, u);
        float r = e ? 0.048f : 0.05f;
        for (int j = 0; j < 6; j++) {
            float a0 = 2 * PI_F * j / 6, a1 = 2 * PI_F * (j + 1) / 6;
            vec3 p0 = v3_add(ce, v3_add(v3_scale(u, cosf(a0) * r), v3_scale(w, sinf(a0) * r)));
            vec3 p1 = v3_add(ce, v3_add(v3_scale(u, cosf(a1) * r), v3_scale(w, sinf(a1) * r)));
            tri_out_c(out, ce, p0, p1, v3_sub(ce, axis), MARBLE_SHADE, MARBLE_SHADE, MARBLE_SHADE);
        }
    }
    int old = mesh_set_detail(out, 1);
    // broken roof tiles and a charred beam
    for (int i = 0; i < 4; i++) {
        float ta = rnd(seed, 60 + i) * 2 * PI_F;
        float td = 0.08f + 0.22f * rnd(seed, 64 + i);
        obox(out, v3(cx + cosf(ta) * td, 0.012f, cz + sinf(ta) * td), 0.03f, 0.008f, 0.022f, ta, 0.3f * srnd(seed, 70 + i),
            TERRACOTTA_DARK, TERRACOTTA);
    }
    float ba = rnd(seed, 80) * PI_F;
    obox(out, v3(cx - 0.12f * cosf(ba + 1.5f), 0.025f, cz - 0.12f * sinf(ba + 1.5f)), 0.15f, 0.018f, 0.018f, ba, 0.12f,
        0x3a2e26, 0x4a3a2e);
    mesh_set_detail(out, old);
}

// ---------------------------------------------------------------------------------------------
// Gardens and plazas

/** Clipped box hedge around the rectangle: outer, inner and top faces */
static void hedge_ring(mesh *m, float x0, float z0, float x1, float z1, float h, float t, color_t side, color_t top)
{
    float ix0 = x0 + t, iz0 = z0 + t, ix1 = x1 - t, iz1 = z1 - t;
    box_faces(m, x0, 0, z0, x1, h, z1, BF_SIDES, side, top);
    quad_n(m, v3(ix0, 0, iz0), v3(ix1, 0, iz0), v3(ix1, h, iz0), v3(ix0, h, iz0), v3(0, 0, 1), shade(side, 0.85f));
    quad_n(m, v3(ix0, 0, iz1), v3(ix1, 0, iz1), v3(ix1, h, iz1), v3(ix0, h, iz1), v3(0, 0, -1), shade(side, 0.85f));
    quad_n(m, v3(ix0, 0, iz0), v3(ix0, 0, iz1), v3(ix0, h, iz1), v3(ix0, h, iz0), v3(1, 0, 0), shade(side, 0.85f));
    quad_n(m, v3(ix1, 0, iz0), v3(ix1, 0, iz1), v3(ix1, h, iz1), v3(ix1, h, iz0), v3(-1, 0, 0), shade(side, 0.85f));
    // top: four strips
    mesh_flat(m, x0, z0, x1, iz0, h, top);
    mesh_flat(m, x0, iz1, x1, z1, h, top);
    mesh_flat(m, x0, iz0, ix0, iz1, h, top);
    mesh_flat(m, ix1, iz0, x1, iz1, h, top);
}

static void garden_statue(mesh *m, float x, float z, float y, float h, color_t color)
{
    // robed figure: flared robe, torso, head and a raised arm
    lring body[5] = {
        { y, 0.032f * h / 0.2f, 0, 0, shade(color, 0.85f) },
        { y + h * 0.3f, 0.026f * h / 0.2f, 0, 0, color },
        { y + h * 0.62f, 0.022f * h / 0.2f, 0, 0, color },
        { y + h * 0.78f, 0.026f * h / 0.2f, 0, 0, color },
        { y + h * 0.84f, 0.008f * h / 0.2f, 0, 0, color }
    };
    lathe(m, x, z, body, 5, 6, 0, 0, 0, 0);
    lump(m, x, y + h * 0.91f, z, 0.018f * h / 0.2f, 0.022f * h / 0.2f, 0.018f * h / 0.2f, 5, 3, 0, 1, color,
        shade(color, 0.9f));
    limb(m, v3(x, y + h * 0.76f, z + 0.022f * h / 0.2f), v3(x + 0.02f * h / 0.2f, y + h * 1.02f, z + 0.03f * h / 0.2f),
        0.007f * h / 0.2f, 0.005f * h / 0.2f, 4, color, color);
}

static void garden_fountain(mesh *m, float x, float z, color_t stone)
{
    lring basin[4] = {
        { 0, 0.13f, 0, 0, shade(stone, 0.85f) },
        { 0.045f, 0.13f, 0, 0, stone },
        { 0.055f, 0.122f, 0, 0, shade(stone, 1.08f) },
        { 0.055f, 0.105f, 0, 0, shade(stone, 1.08f) }
    };
    lathe(m, x, z, basin, 4, 8, 0, 0, 0, 0);
    // water
    vec3 c = v3(x, 0.05f, z);
    for (int j = 0; j < 8; j++) {
        float a0 = 2 * PI_F * j / 8, a1 = 2 * PI_F * (j + 1) / 8;
        tri_out_c(m, c, v3(x + 0.106f * cosf(a0), 0.05f, z + 0.106f * sinf(a0)),
            v3(x + 0.106f * cosf(a1), 0.05f, z + 0.106f * sinf(a1)), v3(x, -1, z), 0x5a9ac8, WATER, WATER);
    }
    // pedestal with a bowl and a jet of water
    lring bowl[4] = {
        { 0.05f, 0.02f, 0, 0, stone },
        { 0.1f, 0.015f, 0, 0, stone },
        { 0.125f, 0.05f, 0, 0, shade(stone, 1.1f) },
        { 0.125f, 0, 0, 0, 0x6aa8d8 }
    };
    lathe(m, x, z, bowl, 4, 6, 0, 0, 0, 0);
    int old = mesh_set_detail(m, 1);
    lring jet[3] = {
        { 0.12f, 0.012f, 0, 0, 0x8ac0e8 },
        { 0.17f, 0.006f, 0, 0, 0xb8dcf4 },
        { 0.2f, 0, 0, 0, 0xe0f0fa }
    };
    lathe(m, x, z, jet, 3, 5, 0, 0, 0, 0);
    mesh_set_detail(m, old);
}

void model_garden(mesh *out, unsigned int seed)
{
    static const color_t FLOWERS[] = { FLOWER_RED, FLOWER_YELLOW, 0xf0ecf4, 0x9a5ab0, 0xd8709a };
    int variant = (int) (hash(seed) % 3);
    color_t grass = color_vary(0x6a9a40, seed, 0.05f);
    color_t gravel = color_vary(0xcdbf9c, seed + 1, 0.04f);
    color_t hedge = color_vary(0x3f6a2c, seed + 2, 0.06f);
    color_t hedge_top = shade(hedge, 1.25f);
    color_t stone = color_vary(MARBLE_SHADE, seed + 3, 0.04f);
    // lawn and gravel paths
    mesh_flat(out, 0, 0, 1, 1, 0.004f, grass);
    if (variant == 2) {
        // paths around the edge of the tile and a round bed in the middle
        mesh_flat(out, 0, 0, 1, 0.09f, 0.01f, gravel);
        mesh_flat(out, 0, 0.91f, 1, 1, 0.01f, gravel);
        mesh_flat(out, 0, 0.09f, 0.09f, 0.91f, 0.01f, gravel);
        mesh_flat(out, 0.91f, 0.09f, 1, 0.91f, 0.01f, gravel);
    } else {
        mesh_flat(out, 0.43f, 0, 0.57f, 1, 0.01f, gravel);
        mesh_flat(out, 0, 0.43f, 0.43f, 0.57f, 0.01f, gravel);
        mesh_flat(out, 0.57f, 0.43f, 1, 0.57f, 0.01f, gravel);
    }
    // four beds framed by box hedges
    for (int q = 0; q < 4; q++) {
        float x0 = (q & 1) ? 0.6f : 0.08f, z0 = (q & 2) ? 0.6f : 0.08f;
        float x1 = x0 + 0.32f, z1 = z0 + 0.32f;
        if (variant == 2) {
            x0 = (q & 1) ? 0.55f : 0.12f;
            z0 = (q & 2) ? 0.55f : 0.12f;
            x1 = x0 + 0.33f;
            z1 = z0 + 0.33f;
        }
        hedge_ring(out, x0, z0, x1, z1, 0.05f, 0.032f, hedge, hedge_top);
        float bx = (x0 + x1) / 2, bz = (z0 + z1) / 2;
        int topiary = ((q ^ (q >> 1)) & 1) == (int) (seed & 1);
        if (topiary) {
            // a clipped ball of box on a bed of soil
            mesh_flat(out, x0 + 0.03f, z0 + 0.03f, x1 - 0.03f, z1 - 0.03f, 0.012f, 0x6a5238);
            lump(out, bx, 0.07f, bz, 0.07f, 0.065f, 0.07f, 6, 3, 0.05f, seed + (unsigned int) q, hedge_top,
                shade(hedge, 0.7f));
        } else {
            // rows of flowers
            mesh_flat(out, x0 + 0.03f, z0 + 0.03f, x1 - 0.03f, z1 - 0.03f, 0.012f, 0x6a5238);
            color_t f0 = FLOWERS[(hash(seed + (unsigned int) q * 5) >> 3) % 5];
            color_t f1 = FLOWERS[(hash(seed + (unsigned int) q * 5 + 1) >> 3) % 5];
            for (int row = 0; row < 3; row++) {
                float rz = z0 + 0.075f + row * 0.085f;
                float rx0 = x0 + 0.05f, rx1 = x1 - 0.05f, w = 0.032f, h = 0.045f;
                color_t f = row == 1 ? f1 : f0;
                vec3 a0 = v3(rx0, 0.012f, rz - w), a1 = v3(rx1, 0.012f, rz - w);
                vec3 b0 = v3(rx0, 0.012f, rz + w), b1 = v3(rx1, 0.012f, rz + w);
                vec3 t0 = v3(rx0 + 0.01f, h, rz), t1 = v3(rx1 - 0.01f, h, rz);
                vec3 in = v3(bx, 0.02f, rz);
                color_t g = 0x4e7a30;
                tri_out_c(out, a0, a1, t1, in, g, g, f);
                tri_out_c(out, a0, t1, t0, in, g, f, f);
                tri_out_c(out, b0, b1, t1, in, g, g, shade(f, 1.1f));
                tri_out_c(out, b0, t1, t0, in, g, shade(f, 1.1f), shade(f, 1.1f));
                tri_out_c(out, a0, b0, t0, in, g, g, f);
                tri_out_c(out, a1, b1, t1, in, g, g, f);
            }
        }
    }
    // the centre piece
    if (variant == 0) {
        garden_fountain(out, 0.5f, 0.5f, stone);
    } else if (variant == 1) {
        box_faces(out, 0.45f, 0, 0.45f, 0.55f, 0.025f, 0.55f, BF_SIDES | BF_TOP, shade(stone, 0.9f), stone);
        box_faces(out, 0.465f, 0.025f, 0.465f, 0.535f, 0.11f, 0.535f, BF_SIDES | BF_TOP, stone, stone);
        garden_statue(out, 0.5f, 0.5f, 0.11f, 0.17f, MARBLE);
    } else {
        // round bed with a cypress
        lring bed[3] = {
            { 0, 0.1f, 0, 0, stone }, { 0.03f, 0.1f, 0, 0, stone }, { 0.03f, 0, 0, 0, 0x6a5238 }
        };
        lathe(out, 0.5f, 0.5f, bed, 3, 8, 0, 0, 0, 0);
        color_t leaf = color_vary(0x34552c, seed, 0.08f);
        lring crown[5] = {
            { 0.03f, 0.035f, 0, 0, shade(leaf, 0.6f) },
            { 0.12f, 0.055f, 0, 0, shade(leaf, 0.85f) },
            { 0.26f, 0.05f, 0, 0, leaf },
            { 0.38f, 0.028f, 0, 0, shade(leaf, 1.1f) },
            { 0.45f, 0, 0, 0, shade(leaf, 1.2f) }
        };
        lathe(out, 0.5f, 0.5f, crown, 5, 7, 0.12f, 0.3f, seed, 0);
    }
    // stone benches facing the centre
    int old = mesh_set_detail(out, 1);
    if (variant != 2) {
        box_faces(out, 0.3f, 0.028f, 0.585f, 0.4f, 0.04f, 0.615f, BF_SIDES | BF_TOP, stone, MARBLE);
        box_faces(out, 0.31f, 0, 0.59f, 0.32f, 0.028f, 0.61f, BF_SIDES, shade(stone, 0.85f), stone);
        box_faces(out, 0.38f, 0, 0.59f, 0.39f, 0.028f, 0.61f, BF_SIDES, shade(stone, 0.85f), stone);
        box_faces(out, 0.6f, 0.028f, 0.385f, 0.7f, 0.04f, 0.415f, BF_SIDES | BF_TOP, stone, MARBLE);
        box_faces(out, 0.61f, 0, 0.39f, 0.62f, 0.028f, 0.41f, BF_SIDES, shade(stone, 0.85f), stone);
        box_faces(out, 0.68f, 0, 0.39f, 0.69f, 0.028f, 0.41f, BF_SIDES, shade(stone, 0.85f), stone);
    } else {
        // urns at the corners of the round bed
        for (int i = 0; i < 4; i++) {
            float ux = (i & 1) ? 0.64f : 0.36f, uz = (i & 2) ? 0.64f : 0.36f;
            lring urn[4] = {
                { 0.01f, 0.012f, 0, 0, stone }, { 0.035f, 0.022f, 0, 0, stone },
                { 0.06f, 0.016f, 0, 0, shade(stone, 1.05f) }, { 0.065f, 0, 0, 0, 0x4a7a32 }
            };
            lathe(out, ux, uz, urn, 4, 5, 0, 0, 0, 0);
        }
    }
    mesh_set_detail(out, old);
}

void model_plaza(mesh *out, unsigned int seed)
{
    color_t light = color_vary(0xcfc8b8, seed, 0.03f);
    color_t dark = color_vary(0xa8a090, seed + 1, 0.03f);
    color_t accent = color_vary(0xc4a68a, seed + 2, 0.03f);
    color_t kerb = color_vary(0x9a9284, seed + 3, 0.03f);
    const float y = 0.012f, ky = 0.02f, k = 0.05f;
    // kerb: a raised stone border
    mesh_flat(out, 0, 0, 1, k, ky, kerb);
    mesh_flat(out, 0, 1 - k, 1, 1, ky, kerb);
    mesh_flat(out, 0, k, k, 1 - k, ky, kerb);
    mesh_flat(out, 1 - k, k, 1, 1 - k, ky, kerb);
    quad_n(out, v3(k, y, k), v3(1 - k, y, k), v3(1 - k, ky, k), v3(k, ky, k), v3(0, 0, 1), shade(kerb, 0.85f));
    quad_n(out, v3(k, y, 1 - k), v3(1 - k, y, 1 - k), v3(1 - k, ky, 1 - k), v3(k, ky, 1 - k), v3(0, 0, -1),
        shade(kerb, 0.85f));
    quad_n(out, v3(k, y, k), v3(k, y, 1 - k), v3(k, ky, 1 - k), v3(k, ky, k), v3(1, 0, 0), shade(kerb, 0.85f));
    quad_n(out, v3(1 - k, y, k), v3(1 - k, y, 1 - k), v3(1 - k, ky, 1 - k), v3(1 - k, ky, k), v3(-1, 0, 0),
        shade(kerb, 0.85f));
    box_faces(out, 0, 0, 0, 1, ky, 1, BF_SIDES, shade(kerb, 0.8f), kerb);
    int variant = (int) (hash(seed) % 3);
    float a = k, b = 1 - k;
    if (variant == 0) {
        // chequered slabs
        float step = (b - a) / 4;
        for (int i = 0; i < 16; i++) {
            float x0 = a + (i & 3) * step, z0 = a + (i >> 2) * step;
            mesh_flat(out, x0, z0, x0 + step, z0 + step, y, ((i ^ (i >> 2)) & 1) ? light : dark);
        }
    } else if (variant == 1) {
        // a diamond inside the square, a smaller square inside the diamond
        float m = 0.5f, h = (b - a) / 2;
        vec3 n = v3(0, 1, 0);
        vec3 c0 = v3(a, y, a), c1 = v3(b, y, a), c2 = v3(b, y, b), c3 = v3(a, y, b);
        vec3 d0 = v3(m, y, a), d1 = v3(b, y, m), d2 = v3(m, y, b), d3 = v3(a, y, m);
        tri_nc(out, c0, d0, d3, n, n, n, dark, dark, dark);
        tri_nc(out, c1, d1, d0, n, n, n, dark, dark, dark);
        tri_nc(out, c2, d2, d1, n, n, n, dark, dark, dark);
        tri_nc(out, c3, d3, d2, n, n, n, dark, dark, dark);
        float s = h * 0.5f;
        vec3 e0 = v3(m - s, y, m - s), e1 = v3(m + s, y, m - s), e2 = v3(m + s, y, m + s), e3 = v3(m - s, y, m + s);
        tri_nc(out, d0, e1, e0, n, n, n, light, light, light);
        tri_nc(out, d1, e2, e1, n, n, n, light, light, light);
        tri_nc(out, d2, e3, e2, n, n, n, light, light, light);
        tri_nc(out, d3, e0, e3, n, n, n, light, light, light);
        mesh_flat(out, m - s, m - s, m + s, m + s, y, accent);
    } else {
        // rosette: an octagon in a ring of slabs, the field around it out to the square
        vec3 n = v3(0, 1, 0);
        vec3 c = v3(0.5f, y, 0.5f);
        const float r0 = 0.15f, r1 = 0.3f, e = 0.5f - k;
        vec3 p[8], q[8], o[8];
        for (int i = 0; i < 8; i++) {
            float ai = 2 * PI_F * (i + 0.5f) / 8;
            float ex = cosf(ai), ez = sinf(ai);
            float t = e / fmaxf(fabsf(ex), fabsf(ez));
            p[i] = v3(0.5f + r0 * ex, y, 0.5f + r0 * ez);
            q[i] = v3(0.5f + r1 * ex, y, 0.5f + r1 * ez);
            o[i] = v3(0.5f + t * ex, y, 0.5f + t * ez);
        }
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            color_t petal = (i & 1) ? light : accent;
            tri_nc(out, c, p[i], p[j], n, n, n, petal, petal, petal);
            tri_nc(out, p[i], q[i], q[j], n, n, n, dark, dark, dark);
            tri_nc(out, p[i], q[j], p[j], n, n, n, dark, dark, dark);
            // between the ring and the square: a corner lies between o[i] and o[j] for even i
            float am = 2 * PI_F * (i + 1) / 8;
            if ((i & 1) == 0) {
                vec3 corner = v3(0.5f + (cosf(am) > 0 ? e : -e), y, 0.5f + (sinf(am) > 0 ? e : -e));
                tri_nc(out, q[i], o[i], corner, n, n, n, light, light, light);
                tri_nc(out, q[i], corner, q[j], n, n, n, light, light, light);
                tri_nc(out, q[j], corner, o[j], n, n, n, light, light, light);
            } else {
                tri_nc(out, q[i], o[i], o[j], n, n, n, light, light, light);
                tri_nc(out, q[i], o[j], q[j], n, n, n, light, light, light);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// City walls

#define WALL_COLOR 0x8e8a80
#define WALL_DARK 0x7a756a
#define WALL_TOP 0xaca698
#define TOWER_COLOR 0x8a8478

// cross-section of a wall (half widths and heights)
#define WALL_BASE 0.31f    // half width at the foot
#define WALL_HALF 0.27f    // half width of the face
#define WALL_BATTER 0.10f  // top of the battered foot
#define WALL_PARAPET 0.72f // top of the parapet
#define WALL_WALK 0.64f    // walkway
#define WALL_INNER 0.20f   // inner face of the parapet
#define WALL_MERLON 0.80f  // top of the merlons

/** Merlon on a wall run (side s = -1 or 1) centred at u */
static void wall_merlon(mesh *m, int axis, float u, float len, int s)
{
    float w0 = s > 0 ? WALL_INNER : -WALL_HALF, w1 = s > 0 ? WALL_HALF : -WALL_INNER;
    lbox(m, axis, u - len / 2, u + len / 2, WALL_PARAPET, WALL_MERLON, w0, w1, 1 | 2 | 4 | 8 | BF_TOP,
        WALL_COLOR, WALL_TOP);
}

/**
 * A run of wall from u0 to u1 along the axis. cap0/cap1 close the ends, merlons per side,
 * buttress adds a buttress in the middle of each face, string a moulding.
 */
static void wall_run(mesh *m, int axis, float u0, float u1, int cap0, int cap1, int merlons, int buttress,
    int string)
{
    for (int side = 0; side < 2; side++) {
        float s = side ? 1.0f : -1.0f;
        // battered foot, face, parapet top, parapet inner face
        lquad(m, axis, u0, 0, s * WALL_BASE, u1, 0, s * WALL_BASE, u1, WALL_BATTER, s * WALL_HALF,
            u0, WALL_BATTER, s * WALL_HALF, v3(0, 0.4f, s), WALL_DARK);
        lquad(m, axis, u0, WALL_BATTER, s * WALL_HALF, u1, WALL_BATTER, s * WALL_HALF, u1, WALL_PARAPET, s * WALL_HALF,
            u0, WALL_PARAPET, s * WALL_HALF, v3(0, 0, s), WALL_COLOR);
        lquad(m, axis, u0, WALL_PARAPET, s * WALL_HALF, u1, WALL_PARAPET, s * WALL_HALF, u1, WALL_PARAPET,
            s * WALL_INNER, u0, WALL_PARAPET, s * WALL_INNER, v3(0, 1, 0), WALL_TOP);
        lquad(m, axis, u0, WALL_WALK, s * WALL_INNER, u1, WALL_WALK, s * WALL_INNER, u1, WALL_PARAPET, s * WALL_INNER,
            u0, WALL_PARAPET, s * WALL_INNER, v3(0, 0, -s), shade(WALL_COLOR, 0.9f));
        if (merlons > 0) {
            float step = (u1 - u0) / merlons;
            float len = fminf(0.11f, step * 0.5f);
            for (int i = 0; i < merlons; i++) {
                wall_merlon(m, axis, u0 + (i + 0.5f) * step, len, (int) s);
            }
        }
        if (buttress) {
            float c = (u0 + u1) / 2, h = 0.065f;
            float wf = s * (WALL_HALF + 0.11f), wt = s * (WALL_HALF + 0.06f), ww = s * WALL_HALF;
            lquad(m, axis, c - h, 0, wf, c + h, 0, wf, c + h, 0.46f, wt, c - h, 0.46f, wt, v3(0, 0.12f, s), TOWER_COLOR);
            lquad(m, axis, c - h, 0.46f, wt, c + h, 0.46f, wt, c + h, 0.58f, ww, c - h, 0.58f, ww, v3(0, 0.6f, s),
                WALL_TOP);
            lquad(m, axis, c - h, 0, ww, c - h, 0, wf, c - h, 0.46f, wt, c - h, 0.58f, ww, v3(-1, 0, 0),
                shade(TOWER_COLOR, 0.88f));
            lquad(m, axis, c + h, 0, ww, c + h, 0, wf, c + h, 0.46f, wt, c + h, 0.58f, ww, v3(1, 0, 0),
                shade(TOWER_COLOR, 0.88f));
        }
        if (string) {
            int old = mesh_set_detail(m, 1);
            float ws = s * (WALL_HALF + 0.014f);
            lquad(m, axis, u0, 0.57f, ws, u1, 0.57f, ws, u1, 0.6f, ws, u0, 0.6f, ws, v3(0, 0, s), WALL_TOP);
            lquad(m, axis, u0, 0.6f, ws, u1, 0.6f, ws, u1, 0.6f, s * WALL_HALF, u0, 0.6f, s * WALL_HALF, v3(0, 1, 0),
                WALL_TOP);
            mesh_set_detail(m, old);
        }
    }
    // walkway
    lquad(m, axis, u0, WALL_WALK, -WALL_INNER, u1, WALL_WALK, -WALL_INNER, u1, WALL_WALK, WALL_INNER,
        u0, WALL_WALK, WALL_INNER, v3(0, 1, 0), PAVING);
    for (int end = 0; end < 2; end++) {
        if (!(end ? cap1 : cap0)) {
            continue;
        }
        float u = end ? u1 : u0;
        vec3 n = v3(end ? 1.0f : -1.0f, 0, 0);
        lquad(m, axis, u, 0, -WALL_BASE, u, 0, WALL_BASE, u, WALL_BATTER, WALL_HALF, u, WALL_BATTER, -WALL_HALF, n,
            WALL_DARK);
        lquad(m, axis, u, WALL_BATTER, -WALL_HALF, u, WALL_BATTER, WALL_HALF, u, WALL_WALK, WALL_HALF, u, WALL_WALK,
            -WALL_HALF, n, WALL_COLOR);
        lquad(m, axis, u, WALL_WALK, WALL_INNER, u, WALL_WALK, WALL_HALF, u, WALL_PARAPET, WALL_HALF, u, WALL_PARAPET,
            WALL_INNER, n, WALL_COLOR);
        lquad(m, axis, u, WALL_WALK, -WALL_HALF, u, WALL_WALK, -WALL_INNER, u, WALL_PARAPET, -WALL_INNER, u,
            WALL_PARAPET, -WALL_HALF, n, WALL_COLOR);
    }
}

/** Square band around the tile centre from half size hb at y0 to ht at y1, facing out or in */
static void band4(mesh *m, float hb, float ht, float y0, float y1, int inward, color_t color)
{
    static const float DX[4] = { 0, 1, 0, -1 }, DZ[4] = { -1, 0, 1, 0 };
    for (int i = 0; i < 4; i++) {
        float dx = DX[i], dz = DZ[i];
        float tx = -dz, tz = dx; // along the side
        vec3 a = v3(0.5f + dx * hb - tx * hb, y0, 0.5f + dz * hb - tz * hb);
        vec3 b = v3(0.5f + dx * hb + tx * hb, y0, 0.5f + dz * hb + tz * hb);
        vec3 c = v3(0.5f + dx * ht + tx * ht, y1, 0.5f + dz * ht + tz * ht);
        vec3 d = v3(0.5f + dx * ht - tx * ht, y1, 0.5f + dz * ht - tz * ht);
        vec3 n;
        if (y1 - y0 < 1e-5f) {
            n = v3(0, 1, 0);
        } else {
            float out = inward ? -1.0f : 1.0f;
            n = v3(dx * out, (hb - ht) * out * 2, dz * out);
        }
        quad_n(m, a, b, c, d, n, color);
    }
}

void model_wall(mesh *out, int connections)
{
    int ew = MODEL_CONNECT_EAST | MODEL_CONNECT_WEST, ns = MODEL_CONNECT_NORTH | MODEL_CONNECT_SOUTH;
    if (connections == ew || connections == ns) {
        // straight wall: merlons, buttresses and a moulding
        int axis = connections == ns;
        wall_run(out, axis, 0, 1, 0, 0, 4, 1, 1);
        return;
    }
    // a tower where walls meet, turn or end
    const float h = 0.33f, base = 0.38f, top = 0.86f, walk = 0.78f, inner = 0.26f, merlon = 0.94f;
    int arms = 0;
    for (int i = 0; i < 4; i++) {
        arms += (connections >> i) & 1;
    }
    for (int d = 0; d < 4; d++) {
        if (!(connections & (1 << d))) {
            continue;
        }
        // N = -z, E = +x, S = +z, W = -x
        int axis = (d == 0 || d == 2);
        int positive = (d == 1 || d == 2);
        float u0 = positive ? 0.5f + h : 0, u1 = positive ? 1 : 0.5f - h;
        wall_run(out, axis, u0, u1, 0, 0, arms <= 1 ? 1 : 0, 0, arms <= 3);
    }
    band4(out, base, h, 0, 0.12f, 0, WALL_DARK);
    band4(out, h, h, 0.12f, top, 0, TOWER_COLOR);
    band4(out, h, inner, top, top, 0, WALL_TOP);
    band4(out, inner, inner, walk, top, 1, shade(TOWER_COLOR, 0.9f));
    mesh_flat(out, 0.5f - inner, 0.5f - inner, 0.5f + inner, 0.5f + inner, walk, PAVING);
    // merlons on the corners and in the middle of the free sides
    for (int i = 0; i < 4; i++) {
        float x0 = (i & 1) ? 0.5f + inner : 0.5f - h, z0 = (i & 2) ? 0.5f + inner : 0.5f - h;
        box_faces(out, x0, top, z0, x0 + (h - inner), merlon, z0 + (h - inner), BF_SIDES | BF_TOP, TOWER_COLOR,
            WALL_TOP);
    }
    for (int d = 0; d < 4; d++) {
        if (connections & (1 << d)) {
            continue;
        }
        float l = 0.06f;
        if (d == 0) {
            box_faces(out, 0.5f - l, top, 0.5f - h, 0.5f + l, merlon, 0.5f - inner, BF_SIDES | BF_TOP, WALL_COLOR, WALL_TOP);
        } else if (d == 2) {
            box_faces(out, 0.5f - l, top, 0.5f + inner, 0.5f + l, merlon, 0.5f + h, BF_SIDES | BF_TOP, WALL_COLOR, WALL_TOP);
        } else if (d == 1) {
            box_faces(out, 0.5f + inner, top, 0.5f - l, 0.5f + h, merlon, 0.5f + l, BF_SIDES | BF_TOP, WALL_COLOR, WALL_TOP);
        } else {
            box_faces(out, 0.5f - h, top, 0.5f - l, 0.5f - inner, merlon, 0.5f + l, BF_SIDES | BF_TOP, WALL_COLOR, WALL_TOP);
        }
    }
    // moulding below the tower's parapet, and arrow slits in the free sides
    int old = mesh_set_detail(out, 1);
    band4(out, h + 0.014f, h + 0.014f, 0.74f, 0.77f, 0, WALL_TOP);
    band4(out, h + 0.014f, h, 0.77f, 0.77f, 0, WALL_TOP);
    for (int d = 0; d < 4; d++) {
        if (connections & (1 << d)) {
            continue;
        }
        static const float DX[4] = { 0, 1, 0, -1 }, DZ[4] = { -1, 0, 1, 0 };
        float o = h + 0.003f, sw = 0.014f;
        vec3 n = v3(DX[d], 0, DZ[d]);
        for (int k = 0; k < 2; k++) {
            float y0 = k ? 0.52f : 0.3f, y1 = y0 + 0.11f;
            vec3 c = v3(0.5f + DX[d] * o, 0, 0.5f + DZ[d] * o);
            vec3 t = v3(-DZ[d] * sw, 0, DX[d] * sw);
            quad_n(out, v3(c.x - t.x, y0, c.z - t.z), v3(c.x + t.x, y0, c.z + t.z), v3(c.x + t.x, y1, c.z + t.z),
                v3(c.x - t.x, y1, c.z - t.z), n, 0x2e2a26);
        }
    }
    mesh_set_detail(out, old);
}

// ---------------------------------------------------------------------------------------------
// Aqueducts

#define AQ_HALF 0.15f      // half width
#define AQ_CHANNEL 0.09f   // half width of the channel
#define AQ_PIER 0.06f      // half width of a pier in a run of arches
#define AQ_COLOR 0x968e80
#define AQ_DARK 0x86786a
#define AQ_TOP 0xc8bca4

/**
 * One arched bay of an arcade between the pier centres pl and pr (pier half widths wl, wr), the
 * arch springing at `spring`, the wall going up to `top`. Both faces, the arch's soffit and the
 * sides of the piers. half = half width of the arcade.
 */
static void arch_bay(mesh *m, int axis, float pl, float pr, float wl, float wr, float spring, float top, float half,
    int segs, float ground, color_t color, color_t soffit)
{
    float a = pl + wl, b = pr - wr;
    float c = (a + b) / 2, r = (b - a) / 2;
    if (segs > 12) {
        segs = 12;
    }
    float qu[13], qy[13];
    for (int k = 0; k <= segs; k++) {
        float t = PI_F * k / segs;
        qu[k] = c - r * cosf(t);
        qy[k] = spring + r * sinf(t);
    }
    int half_segs = segs / 2;
    for (int side = 0; side < 2; side++) {
        float w = side ? half : -half;
        vec3 n = fn(axis, 0, 0, side ? 1.0f : -1.0f);
        vec3 tl = fp(axis, pl, top, w), tr = fp(axis, pr, top, w);
        vec3 sl = fp(axis, pl, spring, w), sr = fp(axis, pr, spring, w);
        vec3 q[13];
        for (int k = 0; k <= segs; k++) {
            q[k] = fp(axis, qu[k], qy[k], w);
        }
        vec3 inside = v3_sub(fp(axis, c, spring, w), n);
        if (wl > 0) {
            mesh_tri_out(m, tl, sl, q[0], inside, color);
        }
        for (int k = 0; k < half_segs; k++) {
            mesh_tri_out(m, tl, q[k], q[k + 1], inside, color);
        }
        mesh_tri_out(m, tl, q[half_segs], tr, inside, color);
        for (int k = half_segs; k < segs; k++) {
            mesh_tri_out(m, tr, q[k], q[k + 1], inside, color);
        }
        if (wr > 0) {
            mesh_tri_out(m, tr, q[segs], sr, inside, color);
        }
        // the piers below the springing
        if (wl > 0) {
            quad_n(m, fp(axis, pl, ground, w), fp(axis, a, ground, w), fp(axis, a, spring, w), sl, n, color);
        }
        if (wr > 0) {
            quad_n(m, fp(axis, b, ground, w), fp(axis, pr, ground, w), sr, fp(axis, b, spring, w), n, color);
        }
    }
    // soffit of the arch, facing its centre
    for (int k = 0; k < segs; k++) {
        float mu = (qu[k] + qu[k + 1]) / 2, my = (qy[k] + qy[k + 1]) / 2;
        vec3 n = fn(axis, c - mu, spring - my, 0);
        quad_n(m, fp(axis, qu[k], qy[k], -half), fp(axis, qu[k + 1], qy[k + 1], -half),
            fp(axis, qu[k + 1], qy[k + 1], half), fp(axis, qu[k], qy[k], half), n, soffit);
    }
    // sides of the piers facing the opening
    lquad(m, axis, a, ground, -half, a, ground, half, a, spring, half, a, spring, -half, v3(1, 0, 0), shade(color, 0.9f));
    lquad(m, axis, b, ground, -half, b, ground, half, b, spring, half, b, spring, -half, v3(-1, 0, 0), shade(color, 0.9f));
}

/** Keystone and voussoir ring of an arch, as detail */
static void arch_ring(mesh *m, int axis, float a, float b, float spring, float half, int segs, float depth,
    color_t color)
{
    float c = (a + b) / 2, r = (b - a) / 2, R = r + 0.035f;
    for (int side = 0; side < 2; side++) {
        float w = side ? half + depth : -half - depth;
        vec3 n = fn(axis, 0, 0, side ? 1.0f : -1.0f);
        for (int k = 0; k < segs; k++) {
            float t0 = PI_F * k / segs, t1 = PI_F * (k + 1) / segs;
            quad_n(m, fp(axis, c - r * cosf(t0), spring + r * sinf(t0), w), fp(axis, c - r * cosf(t1), spring + r * sinf(t1), w),
                fp(axis, c - R * cosf(t1), spring + R * sinf(t1), w), fp(axis, c - R * cosf(t0), spring + R * sinf(t0), w),
                n, (k & 1) ? color : shade(color, 0.94f));
        }
    }
}

/** The channel on top of a run from u0 to u1 */
static void aq_channel(mesh *m, int axis, float u0, float u1, float top, float water_y, color_t water)
{
    for (int side = 0; side < 2; side++) {
        float s = side ? 1.0f : -1.0f;
        lquad(m, axis, u0, top, s * AQ_CHANNEL, u1, top, s * AQ_CHANNEL, u1, top, s * AQ_HALF, u0, top, s * AQ_HALF,
            v3(0, 1, 0), AQ_TOP);
        lquad(m, axis, u0, water_y, s * AQ_CHANNEL, u1, water_y, s * AQ_CHANNEL, u1, top, s * AQ_CHANNEL,
            u0, top, s * AQ_CHANNEL, v3(0, 0, -s), AQ_DARK);
    }
    lquad(m, axis, u0, water_y, -AQ_CHANNEL, u1, water_y, -AQ_CHANNEL, u1, water_y, AQ_CHANNEL, u0, water_y,
        AQ_CHANNEL, v3(0, 1, 0), water);
}

/** Moulding along both faces just below the channel */
static void aq_cornice(mesh *m, int axis, float u0, float u1, float y)
{
    int old = mesh_set_detail(m, 1);
    for (int side = 0; side < 2; side++) {
        float s = side ? 1.0f : -1.0f, w = s * (AQ_HALF + 0.016f);
        lquad(m, axis, u0, y, w, u1, y, w, u1, y + 0.03f, w, u0, y + 0.03f, w, v3(0, 0, s), AQ_TOP);
        lquad(m, axis, u0, y + 0.03f, w, u1, y + 0.03f, w, u1, y + 0.03f, s * AQ_HALF, u0, y + 0.03f, s * AQ_HALF,
            v3(0, 1, 0), AQ_TOP);
        lquad(m, axis, u0, y, w, u1, y, w, u1, y, s * AQ_HALF, u0, y, s * AQ_HALF, v3(0, -1, 0), AQ_DARK);
    }
    mesh_set_detail(m, old);
}

/** End of a run: the cross-section at u, facing `dir` (-1 or 1) */
static void aq_cap(mesh *m, int axis, float u, float dir, float top, float water_y)
{
    vec3 n = v3(dir, 0, 0);
    lquad(m, axis, u, 0, -AQ_HALF, u, 0, AQ_HALF, u, water_y, AQ_HALF, u, water_y, -AQ_HALF, n, AQ_COLOR);
    lquad(m, axis, u, water_y, AQ_CHANNEL, u, water_y, AQ_HALF, u, top, AQ_HALF, u, top, AQ_CHANNEL, n, AQ_COLOR);
    lquad(m, axis, u, water_y, -AQ_HALF, u, water_y, -AQ_CHANNEL, u, top, -AQ_CHANNEL, u, top, -AQ_HALF, n, AQ_COLOR);
}

void model_aqueduct(mesh *out, int connections, int has_water, float height)
{
    float top = height;
    float water_y = has_water ? top - 0.03f : top - 0.07f;
    color_t water = has_water ? WATER : 0x8a7a62;
    float crown = top - 0.16f;
    if (crown < 0.12f) {
        crown = 0.12f;
    }
    int ew = MODEL_CONNECT_EAST | MODEL_CONNECT_WEST, ns = MODEL_CONNECT_NORTH | MODEL_CONNECT_SOUTH;
    int straight = (connections & ew) == 0 || (connections & ns) == 0;
    if (straight) {
        // a run of two arches across the tile
        int axis = (connections & ns) != 0;
        int cap0 = axis ? !(connections & MODEL_CONNECT_NORTH) : !(connections & MODEL_CONNECT_WEST);
        int cap1 = axis ? !(connections & MODEL_CONNECT_SOUTH) : !(connections & MODEL_CONNECT_EAST);
        for (int bay = 0; bay < 2; bay++) {
            float pl = bay * 0.5f, pr = pl + 0.5f;
            // a solid abutment where the aqueduct ends
            float wl = (bay == 0 && cap0) ? 0.13f : AQ_PIER, wr = (bay == 1 && cap1) ? 0.13f : AQ_PIER;
            float r = (0.5f - wl - wr) / 2;
            if (r > crown - 0.05f) {
                float extra = r - (crown - 0.05f);
                r -= extra;
                wl += extra;
                wr += extra;
            }
            float spring = crown - r;
            arch_bay(out, axis, pl, pr, wl, wr, spring, top, AQ_HALF, 6, 0, AQ_COLOR, AQ_DARK);
            int old = mesh_set_detail(out, 1);
            arch_ring(out, axis, pl + wl, pr - wr, spring, AQ_HALF, 5, 0.006f, AQ_TOP);
            mesh_set_detail(out, old);
        }
        aq_channel(out, axis, 0, 1, top, water_y, water);
        aq_cornice(out, axis, 0, 1, top - 0.125f);
        if (cap0) {
            aq_cap(out, axis, 0, -1, top, water_y);
        }
        if (cap1) {
            aq_cap(out, axis, 1, 1, top, water_y);
        }
        // pier footings
        int old = mesh_set_detail(out, 1);
        for (int p = 0; p < 3; p++) {
            float u = p * 0.5f;
            float pw = (p == 0 && cap0) || (p == 2 && cap1) ? 0.13f : AQ_PIER;
            float u0 = fmaxf(0, u - pw - 0.015f), u1 = fminf(1, u + pw + 0.015f);
            int faces = 4 | 8 | BF_TOP | (p > 0 || cap0 ? 1 : 0) | (p < 2 || cap1 ? 2 : 0);
            lbox(out, axis, u0, u1, 0, 0.06f, -AQ_HALF - 0.015f, AQ_HALF + 0.015f, faces, AQ_DARK, AQ_TOP);
        }
        mesh_set_detail(out, old);
        return;
    }
    // a pier where the aqueduct turns or branches, with an arch towards each neighbour
    int arms = 0;
    for (int i = 0; i < 4; i++) {
        arms += (connections >> i) & 1;
    }
    int segs = arms > 2 ? 4 : 6;
    for (int d = 0; d < 4; d++) {
        if (!(connections & (1 << d))) {
            continue;
        }
        int axis = (d == 0 || d == 2);
        int positive = (d == 1 || d == 2);
        float pl = positive ? 0.5f + AQ_HALF : 0, pr = positive ? 1 : 0.5f - AQ_HALF;
        float wl = positive ? 0 : AQ_PIER, wr = positive ? AQ_PIER : 0;
        float r = (pr - pl - AQ_PIER) / 2;
        float spring = crown - r;
        arch_bay(out, axis, pl, pr, wl, wr, spring, top, AQ_HALF, segs, 0, AQ_COLOR, AQ_DARK);
        aq_channel(out, axis, pl, pr, top, water_y, water);
        if (arms <= 2) {
            aq_cornice(out, axis, pl, pr, top - 0.125f);
        }
    }
    // the central pier and the channels meeting on it
    const float lo = 0.5f - AQ_HALF, hi = 0.5f + AQ_HALF, cl = 0.5f - AQ_CHANNEL, ch = 0.5f + AQ_CHANNEL;
    int faces = 0;
    if (!(connections & MODEL_CONNECT_NORTH)) faces |= BF_Z0;
    if (!(connections & MODEL_CONNECT_SOUTH)) faces |= BF_Z1;
    if (!(connections & MODEL_CONNECT_WEST)) faces |= BF_X0;
    if (!(connections & MODEL_CONNECT_EAST)) faces |= BF_X1;
    box_faces(out, lo, 0, lo, hi, top, hi, faces, AQ_COLOR, AQ_TOP);
    mesh_flat(out, cl, cl, ch, ch, water_y, water);
    for (int i = 0; i < 4; i++) {
        // corner blocks of the channel walls
        float x0 = (i & 1) ? ch : lo, z0 = (i & 2) ? ch : lo;
        mesh_flat(out, x0, z0, x0 + (AQ_HALF - AQ_CHANNEL), z0 + (AQ_HALF - AQ_CHANNEL), top, AQ_TOP);
    }
    // channel walls along the closed sides, inner faces facing the water
    for (int d = 0; d < 4; d++) {
        int open = connections & (1 << d);
        if (d == 0) {
            if (!open) {
                mesh_flat(out, cl, lo, ch, cl, top, AQ_TOP);
                quad_n(out, v3(cl, water_y, cl), v3(ch, water_y, cl), v3(ch, top, cl), v3(cl, top, cl), v3(0, 0, 1), AQ_DARK);
            } else {
                quad_n(out, v3(lo, water_y, cl), v3(cl, water_y, cl), v3(cl, top, cl), v3(lo, top, cl), v3(0, 0, 1), AQ_DARK);
                quad_n(out, v3(ch, water_y, cl), v3(hi, water_y, cl), v3(hi, top, cl), v3(ch, top, cl), v3(0, 0, 1), AQ_DARK);
            }
        } else if (d == 2) {
            if (!open) {
                mesh_flat(out, cl, ch, ch, hi, top, AQ_TOP);
                quad_n(out, v3(cl, water_y, ch), v3(ch, water_y, ch), v3(ch, top, ch), v3(cl, top, ch), v3(0, 0, -1), AQ_DARK);
            }
        } else if (d == 3) {
            if (!open) {
                mesh_flat(out, lo, cl, cl, ch, top, AQ_TOP);
                quad_n(out, v3(cl, water_y, cl), v3(cl, water_y, ch), v3(cl, top, ch), v3(cl, top, cl), v3(1, 0, 0), AQ_DARK);
            }
        } else {
            if (!open) {
                mesh_flat(out, ch, cl, hi, ch, top, AQ_TOP);
                quad_n(out, v3(ch, water_y, cl), v3(ch, water_y, ch), v3(ch, top, ch), v3(ch, top, cl), v3(-1, 0, 0), AQ_DARK);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Bridges

static void bridge_timber(mesh *m, int axis, float y)
{
    const float half = 0.38f;
    color_t plank = 0x8a6440, beam = WOOD_DARK, post = 0x5e4228;
    // deck
    lbox(m, axis, 0, 1, y - 0.035f, y, -half, half, 4 | 8 | BF_TOP, shade(plank, 0.8f), plank);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        float u = 0.08f + i * 0.17f;
        lquad(m, axis, u, y + 0.002f, -half, u + 0.012f, y + 0.002f, -half, u + 0.012f, y + 0.002f, half, u,
            y + 0.002f, half, v3(0, 1, 0), 0x5e4228);
    }
    mesh_set_detail(m, old);
    // beams under the deck
    for (int side = 0; side < 2; side++) {
        float w = side ? 0.26f : -0.3f;
        lbox(m, axis, 0, 1, y - 0.085f, y - 0.035f, w, w + 0.04f, 4 | 8, beam, beam);
    }
    // a trestle of piles in the middle
    for (int i = 0; i < 3; i++) {
        float w = -0.28f + i * 0.28f;
        lbox(m, axis, 0.47f, 0.53f, -0.4f, y - 0.085f, w - 0.028f, w + 0.028f, 1 | 2 | 4 | 8, post, post);
    }
    lbox(m, axis, 0.46f, 0.54f, y - 0.13f, y - 0.085f, -0.34f, 0.34f, 1 | 2 | 4 | 8 | BF_TOP, beam, beam);
    // railings: posts and two rails a side
    for (int side = 0; side < 2; side++) {
        float s = side ? 1.0f : -1.0f;
        float w0 = s * (half - 0.03f), w1 = s * half;
        float lo = fminf(w0, w1), hi = fmaxf(w0, w1);
        for (int i = 0; i < 3; i++) {
            float u = 0.08f + i * 0.42f;
            lbox(m, axis, u - 0.018f, u + 0.018f, y, y + 0.13f, lo, hi, 1 | 2 | 4 | 8 | BF_TOP, post, beam);
        }
        lbox(m, axis, 0, 1, y + 0.11f, y + 0.14f, lo - 0.004f, hi + 0.004f, 4 | 8 | BF_TOP, plank, shade(plank, 1.1f));
        old = mesh_set_detail(m, 1);
        lbox(m, axis, 0, 1, y + 0.055f, y + 0.075f, lo + 0.006f, hi - 0.006f, 4 | 8 | BF_TOP, plank, plank);
        mesh_set_detail(m, old);
    }
}

static void bridge_stone(mesh *m, int axis, float y)
{
    const float half = 0.4f, inner = 0.34f, pier = 0.07f;
    color_t stone = 0xb8ae9a, dark = 0x948a78, top = 0xc8bfac;
    float ground = -0.4f;
    float parapet = y + 0.09f;
    float r = 0.5f - pier;
    float crown = y - 0.07f;
    float spring = crown - r;
    if (spring < ground + 0.1f) {
        spring = ground + 0.1f;
        r = crown - spring;
    }
    float wl = 0.5f - r;
    arch_bay(m, axis, 0, 1, wl, wl, spring, parapet, half, 8, ground, stone, dark);
    // deck and parapets
    lquad(m, axis, 0, y, -inner, 1, y, -inner, 1, y, inner, 0, y, inner, v3(0, 1, 0), PAVING);
    for (int side = 0; side < 2; side++) {
        float s = side ? 1.0f : -1.0f;
        lquad(m, axis, 0, parapet, s * inner, 1, parapet, s * inner, 1, parapet, s * half, 0, parapet, s * half,
            v3(0, 1, 0), top);
        lquad(m, axis, 0, y, s * inner, 1, y, s * inner, 1, parapet, s * inner, 0, parapet, s * inner, v3(0, 0, -s),
            shade(stone, 0.9f));
        // cutwaters on the piers, pointing up and down the river
        for (int p = 0; p < 2; p++) {
            float u0 = p ? 1 - pier : 0, u1 = p ? 1 : pier;
            float ue = p ? 1 : 0; // the pier's centre line
            float tip = s * (half + 0.12f);
            vec3 base_a = fp(axis, p ? u0 : u1, ground, s * half);
            vec3 base_t = fp(axis, ue, ground, tip);
            vec3 top_a = fp(axis, p ? u0 : u1, spring + 0.04f, s * half);
            vec3 top_t = fp(axis, ue, spring - 0.02f, tip);
            vec3 top_c = fp(axis, ue, spring + 0.08f, s * half);
            vec3 in = fp(axis, ue, spring, 0);
            mesh_quad_out(m, base_a, base_t, top_t, top_a, in, stone);
            mesh_tri_out(m, top_a, top_t, top_c, in, top);
        }
    }
    int old = mesh_set_detail(m, 1);
    arch_ring(m, axis, wl, 1 - wl, spring, half, 8, 0.006f, top);
    for (int side = 0; side < 2; side++) {
        float s = side ? 1.0f : -1.0f, w = s * (half + 0.015f);
        // string course at the deck and a coping on the parapet
        lquad(m, axis, 0, y - 0.03f, w, 1, y - 0.03f, w, 1, y, w, 0, y, w, v3(0, 0, s), top);
        lquad(m, axis, 0, y, w, 1, y, w, 1, y, s * half, 0, y, s * half, v3(0, 1, 0), top);
        lquad(m, axis, 0, parapet, w, 1, parapet, w, 1, parapet + 0.02f, w, 0, parapet + 0.02f, w, v3(0, 0, s), top);
        lquad(m, axis, 0, parapet + 0.02f, w, 1, parapet + 0.02f, w, 1, parapet + 0.02f, s * (inner - 0.01f), 0,
            parapet + 0.02f, s * (inner - 0.01f), v3(0, 1, 0), shade(top, 1.05f));
        lquad(m, axis, 0, parapet, s * (inner - 0.01f), 1, parapet, s * (inner - 0.01f), 1, parapet + 0.02f,
            s * (inner - 0.01f), 0, parapet + 0.02f, s * (inner - 0.01f), v3(0, 0, -s), top);
    }
    mesh_set_detail(m, old);
}

void model_bridge(mesh *out, int along_x, int high, float deck_height)
{
    int axis = along_x ? 0 : 1;
    if (high) {
        bridge_stone(out, axis, deck_height);
    } else {
        bridge_timber(out, axis, deck_height);
    }
}

// ---------------------------------------------------------------------------------------------
// Fire

void model_fire(mesh *out, float cx, float cz, float size, unsigned int seed, int phase)
{
    // glowing embers
    vec3 c = v3(cx, 0.012f, cz);
    for (int j = 0; j < 8; j++) {
        float a0 = 2 * PI_F * j / 8, a1 = 2 * PI_F * (j + 1) / 8;
        float r0 = size * (0.36f + 0.06f * srnd(seed, j)), r1 = size * (0.36f + 0.06f * srnd(seed, (j + 1) % 8));
        tri_out_c(out, c, v3(cx + r0 * cosf(a0), 0.008f, cz + r0 * sinf(a0)), v3(cx + r1 * cosf(a1), 0.008f,
            cz + r1 * sinf(a1)), v3(cx, -1, cz), 0xffb040, 0x8a2010, 0x8a2010);
    }
    // tongues of flame: a tall one in the middle, others leaning out around it
    for (int i = 0; i < 7; i++) {
        float a = 2 * PI_F * (i + 0.4f * rnd(seed, i)) / 6;
        float d = (i == 0 ? 0.0f : 0.13f + 0.12f * rnd(seed, i + 10)) * size;
        float x = cx + cosf(a) * d, z = cz + sinf(a) * d;
        float t = phase * 0.9f + i * 1.7f + rnd(seed, i + 8) * 6;
        float flicker = 0.78f + 0.22f * sinf(t);
        float h = (i == 0 ? 0.7f : 0.34f + 0.26f * rnd(seed, i + 12)) * flicker * size;
        float r = (i == 0 ? 0.14f : 0.08f + 0.05f * rnd(seed, i + 14)) * size;
        float sway = 0.04f * size * sinf(t * 0.7f + 1.3f);
        float lean = i == 0 ? 0 : 0.05f * size;
        float sx = cosf(a + 1.5f) * sway + cosf(a) * lean, sz = sinf(a + 1.5f) * sway + sinf(a) * lean;
        lring outer[5] = {
            { 0.01f, r, 0, 0, 0xb83010 },
            { 0.2f * h, r * 1.05f, sx * 0.15f, sz * 0.15f, 0xe85a18 },
            { 0.5f * h, r * 0.7f, sx * 0.5f, sz * 0.5f, 0xff8a24 },
            { 0.78f * h, r * 0.32f, sx * 1.1f, sz * 1.1f, 0xffb840 },
            { h, 0, sx * 1.8f, sz * 1.8f, 0xffe080 }
        };
        lathe(out, x, z, outer, 5, i == 0 ? 6 : 5, 0.18f, 0.5f, seed + (unsigned int) i, 0);
        if (i < 4) {
            // a bright core showing through the gaps
            lring inner[3] = {
                { 0.01f, r * 0.7f, 0, 0, 0xffd050 },
                { 0.45f * h, r * 0.45f, sx * 0.5f, sz * 0.5f, 0xffe890 },
                { 0.82f * h, 0, sx * 1.3f, sz * 1.3f, 0xfff6d0 }
            };
            lathe(out, x, z, inner, 3, 4, 0, 0.3f, seed, 0);
        }
    }
}

void model_overlay_column(mesh *out, int height, int is_risk)
{
    // like the 2D overlay columns: a plinth, a fluted shaft one drum per point and a capital
    color_t main = is_risk ? 0xc8402e : 0x3f74c8;
    color_t light = color_scale(main, 1.25f), dark = color_scale(main, 0.7f);
    mesh_box_c(out, 0, 0, 0.2f, 0.2f, 0, 0.07f, 0xb8b0a0, 0xd8d0c0);
    if (height <= 0) {
        return;
    }
    const float drum = 0.13f;
    float y = 0.07f;
    for (int i = 0; i < height; i++) {
        mesh_cylinder(out, 0, 0, 0.11f, y, y + drum - 0.014f, 10, i & 1 ? main : light, main);
        mesh_cylinder(out, 0, 0, 0.1f, y + drum - 0.014f, y + drum, 10, dark, dark);
        y += drum;
    }
    mesh_box_c(out, 0, 0, 0.16f, 0.16f, y, y + 0.06f, dark, light);
}
