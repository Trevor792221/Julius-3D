// Terrain features: rubble, gardens, plazas, aqueducts and overlay columns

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

// Local frame for walls and aqueducts: u runs along the piece, w across it (0 = the
// middle of the tile), y up. axis 0: u along x; axis 1: u along z.
// ---------------------------------------------------------------------------------------------
// Rubble

#define RUIN_STONE 0xa3a26c
#define RUIN_CORE 0x5c5a3a
#define RUIN_WHITE 0xc9c7b4
#define RUIN_DUST 0xab8a58
#define RUIN_GRAVEL 0x8b8272

/** A rough block of a ruined wall: an uneven box with its upper edges worn off */
static void ruin_block(mesh *m, vec3 c, float hx, float hy, float hz, float yaw, float tilt, unsigned int seed, color_t color)
{
    vec3 p[3][4];
    const float cy = cosf(yaw), sy = sinf(yaw), ct = cosf(tilt), st = sinf(tilt);
    static const float LEVEL[3] = { -1, 0.35f, 1 }, WIDTH[3] = { 0.94f, 1, 0.68f };
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < 4; i++) {
            unsigned int k = (unsigned int) (r * 4 + i);
            float x = (i == 1 || i == 2 ? hx : -hx) * WIDTH[r] * (1 + 0.14f * srnd(seed, k));
            float z = (i >= 2 ? hz : -hz) * WIDTH[r] * (1 + 0.14f * srnd(seed, k + 20));
            float y = hy * (LEVEL[r] + (r ? 0.14f * srnd(seed, k + 40) : 0));
            float tx = x * ct - y * st, ty = x * st + y * ct;
            p[r][i] = v3(c.x + tx * cy - z * sy, c.y + ty, c.z + tx * sy + z * cy);
        }
    }
    const color_t low = color_scale(color, 0.72f), top = color_scale(color, 1.16f);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        tri_out_c(m, p[0][i], p[0][j], p[1][i], c, low, low, color);
        tri_out_c(m, p[0][j], p[1][j], p[1][i], c, low, color, color);
        tri_out_c(m, p[1][i], p[1][j], p[2][i], c, color, color, top);
        tri_out_c(m, p[1][j], p[2][j], p[2][i], c, color, top, top);
    }
    mesh_quad_out(m, p[2][0], p[2][1], p[2][2], p[2][3], c, top);
}

/** What is left of a wall of rough stone from one end to the other, h0 and h1 high there */
static void ruin_wall(mesh *m, float x0, float z0, float x1, float z1, float h0, float h1, unsigned int seed)
{
    const float course = 0.075f, half = 0.055f;
    const float dx = x1 - x0, dz = z1 - z0, length = sqrtf(dx * dx + dz * dz), yaw = atan2f(dz, dx);
    int count = (int) (length / 0.135f + 0.5f);
    count = count < 1 ? 1 : count;
    for (int i = 0; i < count; i++) {
        float t = (i + 0.5f) / count, h = h0 + (h1 - h0) * t;
        int rows = (int) (h / course * (1 + 0.22f * srnd(seed, 300 + i)) + 0.5f);
        rows = rows < 1 ? 1 : rows;
        const float hx = 0.5f * length / count;
        // the inside of the wall, all that is drawn of it from afar
        obox(m, v3(x0 + dx * t, rows * course * 0.45f, z0 + dz * t), hx, rows * course * 0.45f, half * 0.86f, yaw, 0, RUIN_CORE,
            RUIN_STONE);
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < rows; k++) {
            unsigned int s = seed * 31u + (unsigned int) (i * 17 + k * 101);
            // every other course is shifted by half a block
            float u = t + ((k & 1) ? 0.5f / count : 0);
            float len = hx * (0.98f + 0.1f * srnd(s, 1));
            if ((k & 1) && i == count - 1) {
                u -= 0.25f / count;
                len *= 0.55f;
            }
            color_t c = rnd(s, 2) < 0.06f ? RUIN_WHITE : color_vary(color_scale(RUIN_STONE, 0.9f + 0.24f * rnd(s, 3)), s, 0.07f);
            int last = k == rows - 1;
            ruin_block(m, v3(x0 + dx * u + 0.008f * srnd(s, 4), course * (k + 0.5f), z0 + dz * u + 0.008f * srnd(s, 5)), len,
                course * 0.54f, half * (1.02f + 0.12f * srnd(s, 6)), yaw + (last ? 0.16f : 0.05f) * srnd(s, 7),
                last ? 0.12f * srnd(s, 8) : 0, s, c);
        }
        mesh_set_detail(m, old);
    }
}

/** An uneven patch on the ground */
static void ruin_patch(mesh *m, float x, float z, float rx, float rz, float y, unsigned int seed, color_t in, color_t out)
{
    vec3 center = v3(x, y + 0.012f, z), first = center, prev = center;
    for (int i = 0; i <= 11; i++) {
        float a = 2 * PI_F * (i % 11) / 11, r = 0.88f + 0.14f * srnd(seed, i % 11);
        vec3 p = v3(fmaxf(0.01f, fminf(0.99f, x + rx * r * cosf(a))), y, fmaxf(0.01f, fminf(0.99f, z + rz * r * sinf(a))));
        if (i) {
            tri_out_c(m, center, prev, i == 11 ? first : p, v3(x, -1, z), in, out, out);
        } else {
            first = p;
        }
        prev = p;
    }
}

typedef struct {
    float x0, z0, x1, z1, h0, h1;
} ruin_line;

typedef struct {
    ruin_line walls[4];     // up to the first of no height
    float dust[4];          // bare floor: x, z and its half sizes
    float gravel[4];        // a patch of grey stones
    float burnt[2];         // charred heap, none if 0
    float pot[2];           // red pot
    float post[2];          // leaning slab and the burnt stump by it
    float planks[4][3];     // x, z and direction
} ruin;

// after the eight pictures of rubble; +x goes to the lower right on them and +z to the lower left
static const ruin RUINS[8] = {
    { { { 0.6f, 0.92f, 0.52f, 0.28f, 0.14f, 0.1f }, { 0.84f, 0.8f, 0.78f, 0.24f, 0.1f, 0.13f }, { 0.08f, 0.94f, 0.09f, 0.58f, 0.13f, 0.08f },
        { 0.1f, 0.2f, 0.22f, 0.1f, 0.14f, 0.15f } }, { 0.36f, 0.42f, 0.22f, 0.24f }, { 0.72f, 0.12f, 0.2f, 0.1f }, { 0 }, { 0 }, { 0 },
        { { 0.3f, 0.75f, 1.2f }, { 0.68f, 0.55f, 1.5f } } },
    { { { 0.04f, 0.62f, 0.93f, 0.62f, 0.24f, 0.16f }, { 0.09f, 0.52f, 0.09f, 0.1f, 0.24f, 0.36f }, { 0.2f, 0.09f, 0.42f, 0.09f, 0.36f, 0.2f } },
        { 0.62f, 0.3f, 0.32f, 0.22f }, { 0.5f, 0.85f, 0.4f, 0.1f }, { 0 }, { 0 }, { 0 },
        { { 0.25f, 0.8f, 0.1f }, { 0.55f, 0.86f, -0.1f }, { 0.8f, 0.78f, 0.25f } } },
    { { { 0.06f, 0.72f, 0.88f, 0.76f, 0.14f, 0.12f }, { 0.93f, 0.7f, 0.92f, 0.08f, 0.1f, 0.08f }, { 0.08f, 0.6f, 0.08f, 0.34f, 0.1f, 0.12f },
        { 0.06f, 0.12f, 0.18f, 0.07f, 0.12f, 0.1f } }, { 0.7f, 0.42f, 0.2f, 0.26f }, { 0.42f, 0.88f, 0.36f, 0.08f }, { 0.4f, 0.42f },
        { 0.64f, 0.2f }, { 0 }, { { 0.42f, 0.08f, 0.1f } } },
    { { { 0.05f, 0.86f, 0.9f, 0.84f, 0.2f, 0.17f }, { 0.24f, 0.1f, 0.82f, 0.18f, 0.46f, 0.18f }, { 0.07f, 0.76f, 0.07f, 0.22f, 0.13f, 0.16f },
        { 0.92f, 0.28f, 0.92f, 0.7f, 0.14f, 0.1f } }, { 0.45f, 0.45f, 0.26f, 0.24f }, { 0.58f, 0.6f, 0.17f, 0.13f }, { 0 }, { 0 },
        { 0.27f, 0.3f }, { { 0.72f, 0.5f, 1.1f }, { 0.68f, 0.66f, 0.7f } } },
    { { { 0.2f, 0.09f, 0.8f, 0.13f, 0.48f, 0.2f }, { 0.07f, 0.86f, 0.07f, 0.2f, 0.12f, 0.17f }, { 0.93f, 0.2f, 0.93f, 0.86f, 0.18f, 0.09f } },
        { 0.42f, 0.5f, 0.28f, 0.28f }, { 0.6f, 0.6f, 0.18f, 0.16f }, { 0 }, { 0 }, { 0.27f, 0.32f },
        { { 0.24f, 0.72f, 0.15f }, { 0.34f, 0.82f, 0.05f }, { 0.2f, 0.52f, 0.4f }, { 0.78f, 0.5f, 1.45f } } },
    { { { 0.66f, 0.9f, 0.6f, 0.12f, 0.24f, 0.44f }, { 0.08f, 0.24f, 0.32f, 0.09f, 0.17f, 0.2f }, { 0.1f, 0.93f, 0.52f, 0.94f, 0.08f, 0.1f },
        { 0.74f, 0.08f, 0.94f, 0.1f, 0.16f, 0.1f } }, { 0.33f, 0.5f, 0.22f, 0.26f }, { 0.32f, 0.62f, 0.18f, 0.14f }, { 0 }, { 0 }, { 0 },
        { { 0.36f, 0.78f, 0.1f }, { 0.4f, 0.34f, 0.9f }, { 0.86f, 0.62f, 1.5f } } },
    { { { 0.07f, 0.9f, 0.07f, 0.16f, 0.13f, 0.18f }, { 0.15f, 0.08f, 0.72f, 0.08f, 0.2f, 0.12f }, { 0.93f, 0.12f, 0.93f, 0.86f, 0.1f, 0.13f } },
        { 0.32f, 0.36f, 0.2f, 0.22f }, { 0.5f, 0.9f, 0.3f, 0.07f }, { 0.62f, 0.52f }, { 0.36f, 0.72f }, { 0 }, { { 0.8f, 0.8f, 1.0f } } },
    { { { 0.2f, 0.09f, 0.56f, 0.09f, 0.42f, 0.48f }, { 0.66f, 0.12f, 0.62f, 0.8f, 0.4f, 0.24f }, { 0.04f, 0.82f, 0.52f, 0.84f, 0.18f, 0.22f },
        { 0.07f, 0.72f, 0.07f, 0.5f, 0.17f, 0.1f } }, { 0.34f, 0.5f, 0.22f, 0.24f }, { 0.84f, 0.5f, 0.1f, 0.34f }, { 0 }, { 0 },
        { 0.26f, 0.3f }, { { 0.42f, 0.52f, 0.9f }, { 0.84f, 0.76f, 1.3f }, { 0.86f, 0.5f, 1.7f } } },
};

void model_rubble(mesh *out, int kind, unsigned int seed)
{
    const ruin *r = &RUINS[kind & 7];
    ruin_patch(out, r->dust[0], r->dust[1], r->dust[2], r->dust[3], 0.006f, seed, color_vary(RUIN_DUST, seed, 0.05f), 0x927f58);
    for (int i = 0; i < 4 && r->walls[i].h0 > 0; i++) {
        const ruin_line *w = &r->walls[i];
        ruin_wall(out, w->x0, w->z0, w->x1, w->z1, w->h0, w->h1, seed + 77u * (unsigned int) i);
    }
    if (r->burnt[0] > 0) {
        // charred timber and roof tiles in a heap
        const float x = r->burnt[0], z = r->burnt[1];
        lump(out, x, 0.02f, z, 0.17f, 0.07f, 0.14f, 9, 4, 0.18f, seed, 0x4a1a10, 0x1e100a);
        int old = mesh_set_detail(out, 1);
        for (int i = 0; i < 16; i++) {
            float a = 2 * PI_F * rnd(seed, 400 + i), d = 0.17f * sqrtf(rnd(seed, 420 + i));
            float y = 0.02f + 0.068f * (1 - d * d / 0.034f);
            int tile = i % 4 != 0;
            obox(out, v3(x + cosf(a) * d, y, z + sinf(a) * d * 0.85f), tile ? 0.034f : 0.07f, 0.007f, tile ? 0.024f : 0.01f,
                2 * PI_F * rnd(seed, 440 + i), 0.45f * srnd(seed, 460 + i), tile ? 0x54200f : 0x1c130e,
                tile ? (i & 1 ? 0x7a2c18 : 0x9a4a30) : 0x2c1e17);
        }
        mesh_set_detail(out, old);
    }
    if (r->pot[0] > 0) {
        const float x = r->pot[0], z = r->pot[1];
        const float pr[] = { 0.035f, 0.07f, 0.076f, 0.055f, 0.032f, 0.044f, 0.03f }, ph[] = { 0, 0.04f, 0.075f, 0.115f, 0.13f, 0.142f, 0.142f };
        shape_lathe(out, x, 0, z, pr, ph, 7, 12, 0xc8503a, 0);
        mesh_flat(out, x - 0.02f, z - 0.02f, x + 0.02f, z + 0.02f, 0.143f, 0x2a1410);
    }
    if (r->post[0] > 0) {
        // a slab left leaning and the burnt stump of a post behind it
        const float x = r->post[0], z = r->post[1];
        ruin_block(out, v3(x + 0.03f, 0.1f, z + 0.03f), 0.055f, 0.11f, 0.026f, -PI_F / 4, 0.28f, seed + 5, 0x8c8a8a);
        limb(out, v3(x, 0, z), v3(x - 0.02f, 0.36f, z + 0.01f), 0.028f, 0.018f, 6, 0x33201a, 0x57261a);
    }
    int old = mesh_set_detail(out, 1);
    for (int i = 0; i < 4 && r->planks[i][0] > 0; i++) {
        const float *q = r->planks[i];
        obox(out, v3(q[0], 0.03f, q[1]), 0.15f, 0.009f, 0.02f, q[2] + 0.12f * srnd(seed, 500 + i), 0.1f * srnd(seed, 510 + i), 0x7a5f4c,
            i & 1 ? 0xa58a78 : 0xb89a86);
    }
    // grey stones, thickest on the patch, and a few that fell from the walls
    for (int i = 0; i < 26; i++) {
        unsigned int s = seed + 900u + (unsigned int) i * 13u;
        float a = 2 * PI_F * rnd(s, 1), d = sqrtf(rnd(s, 2)), x, z;
        if (i < 15) {
            x = r->gravel[0] + r->gravel[2] * d * cosf(a);
            z = r->gravel[1] + r->gravel[3] * d * sinf(a);
        } else {
            x = 0.05f + 0.9f * rnd(s, 3);
            z = 0.05f + 0.9f * rnd(s, 4);
        }
        float size = i < 20 ? 0.016f + 0.018f * rnd(s, 5) : 0.035f + 0.015f * rnd(s, 5);
        color_t c = i < 15 ? (i & 1 ? 0xa09a94 : RUIN_GRAVEL) : (i & 1 ? RUIN_STONE : 0x8a8658);
        c = color_vary(c, s, 0.08f);
        if (i < 20) {
            obox(out, v3(x, size * 0.45f, z), size * 1.2f, size * 0.6f, size, 2 * PI_F * rnd(s, 6), 0.35f * srnd(s, 7), c,
                color_scale(c, 1.12f));
        } else {
            ruin_block(out, v3(x, size * 0.55f, z), size * 1.2f, size * 0.7f, size, 2 * PI_F * rnd(s, 6), 0.2f * srnd(s, 7), s, c);
        }
    }
    mesh_set_detail(out, old);
}

// ---------------------------------------------------------------------------------------------
// Gardens and plazas

// ---------------------------------------------------------------------------------------------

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
