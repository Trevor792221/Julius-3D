// The governor's house and villa, from the game's pictures

#include "models_yards.h"
#include "models_person.h"
#include "models_sacred.h"

#define PI ((float) M_PI)
#define WHITEWASH 0xf6f2e6
#define RED_BAND 0xc0706a
#define EDGING 0xeee6b0
#define PINK 0xe49a94
#define ROUGH 0xb2ac9e

static vec3 around(float cx, float cz, float r, float a, float y)
{
    return v3(cx + r * cosf(a), y, cz + r * sinf(a));
}

/** Plaster wall of thickness t from (ax, az) to (bx, bz) with n arches in it that spring at y0, under a red band */
static void arcade(mesh *m, float ax, float az, float bx, float bz, int n, float pier, float spring, float rise, float top, float t, color_t wall)
{
    enum { N = 8 };
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz), w = len / n, half = w / 2 - pier;
    dx /= len, dz /= len;
    int old = mesh_set_detail(m, 0);
#define AT(s, y, d) v3(ax + dx * (s) - dz * (d), y, az + dz * (s) + dx * (d))
    for (int side = 0; side < 2; side++) {
        float d = side ? t / 2 : -t / 2, o = side ? -1 : 1;
        vec3 in = AT(len / 2, spring, o);
        for (int i = 0; i < n; i++) {
            float mid = w * (i + 0.5f);
            mesh_quad_out(m, AT(mid - w / 2, spring, d), AT(mid - half, spring, d), AT(mid - half, top, d), AT(mid - w / 2, top, d), in, wall);
            mesh_quad_out(m, AT(mid + half, spring, d), AT(mid + w / 2, spring, d), AT(mid + w / 2, top, d), AT(mid + half, top, d), in, wall);
            for (int k = 0; k < N; k++) {
                float u0 = -1 + 2.0f * k / N, u1 = -1 + 2.0f * (k + 1) / N, y0 = spring + rise * sqrtf(1 - u0 * u0), y1 = spring + rise * sqrtf(1 - u1 * u1);
                mesh_quad_out(m, AT(mid + u0 * half, y0, d), AT(mid + u1 * half, y1, d), AT(mid + u1 * half, top, d), AT(mid + u0 * half, top, d), in, wall);
                if (side) {
                    mesh_quad_out(m, AT(mid + u0 * half, y0, -d), AT(mid + u1 * half, y1, -d), AT(mid + u1 * half, y1, d), AT(mid + u0 * half, y0, d), AT(mid, 9, 0), color_scale(wall, 0.8f));
                }
                mesh_set_detail(m, 1);
                decor_beam(m, AT(mid + u0 * half, y0 + 0.012f, d - o * 0.003f), AT(mid + u1 * half, y1 + 0.012f, d - o * 0.003f), 0.014f, PLASTERED(RED_BAND));
                mesh_set_detail(m, 0);
            }
        }
    }
    for (int end = 0; end < 2; end++) {
        float s = end ? len : 0;
        mesh_quad_out(m, AT(s, spring, -t / 2), AT(s, spring, t / 2), AT(s, top, t / 2), AT(s, top, -t / 2), AT(len / 2, spring, 0), wall);
    }
#undef AT
    mesh_set_detail(m, old);
}

/** White fence of upright balusters between a foot and a rail, on a low plinth, from (ax, az) to (bx, bz) along x or z */
static void fence(mesh *m, float ax, float az, float bx, float bz, float h, int posts, color_t c)
{
    const int along = fabsf(bx - ax) > fabsf(bz - az);
    const float a = along ? fminf(ax, bx) : fminf(az, bz), b = along ? fmaxf(ax, bx) : fmaxf(az, bz), at = along ? az : ax;
#define BAR(s0, s1, y0, y1, half, k) do { if (along) box(m, s0, y0, at - (half), s1, y1, at + (half), k); else box(m, at - (half), y0, s0, at + (half), y1, s1, k); } while (0)
    BAR(a, b, 0, 0.07f, 0.03f, PLASTERED(color_scale(c, 0.95f)));
    BAR(a, b, h - 0.035f, h, 0.032f, PLASTERED(c));
    for (int i = 0; i <= posts; i++) {
        float s = a + (b - a) * i / posts;
        BAR(s - 0.028f, s + 0.028f, 0, h + 0.015f, 0.036f, PLASTERED(c));
    }
    int old = mesh_set_detail(m, 1), n = (int) ((b - a) / 0.052f);
    for (int i = 0; i < n; i++) {
        float s = a + (b - a) * (i + 0.5f) / n;
        vec3 p = along ? v3(s, 0, at) : v3(at, 0, s);
        static const float R[] = { 0.012f, 0.017f, 0.009f, 0.012f };
        const float y[] = { 0.07f, 0.07f + 0.35f * (h - 0.105f), 0.07f + 0.8f * (h - 0.105f), h - 0.035f };
        shape_lathe(m, p.x, 0, p.z, R, y, 4, 5, c, 0);
    }
    mesh_set_detail(m, old);
#undef BAR
}

/** Round gate pillar with rings and a pot of green on it */
static void gate_pillar(mesh *m, float x, float z, float h, unsigned int seed)
{
    const float r[] = { 0.085f, 0.085f, 0.062f, 0.062f, 0.075f, 0.075f, 0.062f, 0.062f, 0.09f, 0.09f, 0.03f };
    const float y[] = { 0, 0.1f * h, 0.14f * h, 0.42f * h, 0.46f * h, 0.54f * h, 0.58f * h, 0.84f * h, 0.88f * h, h, h };
    shape_lathe(m, x, 0, z, r, y, 11, 12, ROCKY(0xf2eee4), 0);
    disc(m, x, h, z, 0.088f, 12, ROCKY(0xfcf8ee));
    static const float R[] = { 0.03f, 0.055f, 0.06f }, Y[] = { 0, 0.05f, 0.07f };
    shape_lathe(m, x, h, z, R, Y, 3, 9, 0xe8e0cc, 0);
    mesh_blob(m, x, h + 0.09f, z, 0.05f, 0.035f, 0.05f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x2c6c28));
    leaves(m, x, h + 0.095f, z, 0.07f, 0.045f, 16, seed);
}

/** Bushy dark cypress with a wide foot */
static void garden_cypress(mesh *m, float x, float z, float y, float h, unsigned int seed)
{
    const float r = 0.17f * h;
    const float rr[] = { r * 0.55f, r * 0.95f, r, r * 0.74f, r * 0.42f, 0.004f }, hh[] = { 0.06f * h, h * 0.16f, h * 0.36f, h * 0.62f, h * 0.84f, h };
    mesh_cylinder(m, x, z, 0.022f, y, y + 0.1f * h, 6, 0x5a4028, 0);
    shape_lathe(m, x, y, z, rr, hh, 6, 9, PATTERN_COLOR(PATTERN_FOLIAGE, color_vary(0x24602a, seed, 0.06f)), 1);
    int old = mesh_set_detail(m, 1);
    static const color_t GREENS[3] = { 0x1e6024, 0x3c8434, 0x14481c };
    for (int i = 0; i < 120; i++) {
        float t = 0.06f + 0.88f * rnd(seed, i), a = 2.39996f * i, f = r * (t < 0.3f ? 0.75f + 1.1f * t : 1.36f - 1.25f * t) + 0.004f, s = (0.045f + 0.04f * (1 - t)) * (0.6f + 0.4f * h);
        vec3 p = v3(x + cosf(a) * f, y + h * t, z + sinf(a) * f), side = v3(-sinf(a) * s, 0, cosf(a) * s), tip = v3(p.x + cosf(a) * s * 0.9f, p.y + s * 1.7f, p.z + sinf(a) * s * 0.9f);
        mesh_tri_out(m, v3_sub(p, side), v3_add(p, side), tip, v3(x, y + h * t - 0.2f, z), PATTERN_COLOR(PATTERN_FOLIAGE, GREENS[i % 3]));
    }
    mesh_set_detail(m, old);
}

/** Roof slope: a flat sheet of tiles with ribs down it and a thick dark lower edge; a-b is the eave, d-c the upper edge */
void models_tiles(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, color_t k)
{
    vec3 mid = v3((a.x + b.x + c.x + d.x) / 4, -9, (a.z + b.z + c.z + d.z) / 4), down = v3(0, -0.035f, 0);
    mesh_quad_out(m, a, b, c, d, mid, k);
    mesh_quad_out(m, a, b, c, d, v3(mid.x, 19, mid.z), TIMBER(0x6a4428));
    mesh_quad_out(m, a, b, v3_add(b, down), v3_add(a, down), v3((c.x + d.x) / 2, a.y, (c.z + d.z) / 2), color_scale(k, 0.5f));
    int old = mesh_set_detail(m, 1), n = (int) (v3_length(v3_sub(b, a)) / 0.085f);
    for (int i = 0; i <= n; i++) {
        float t = i / (float) n;
        vec3 p = v3_add(a, v3_scale(v3_sub(b, a), t)), q = v3_add(d, v3_scale(v3_sub(c, d), t));
        p.y += 0.004f, q.y += 0.004f;
        decor_beam(m, p, q, 0.01f, color_scale(k, i & 1 ? 1.1f : 0.88f));
    }
    mesh_set_detail(m, old);
}

/** Three-cornered roof slope from the eave a-b up to c */
static void tiles3(mesh *m, vec3 a, vec3 b, vec3 c, color_t k)
{
    models_tiles(m, a, b, v3(c.x + (b.x - a.x) * 0.002f, c.y, c.z + (b.z - a.z) * 0.002f), c, k);
}

/** Hipped roof with its ridge along z; a gable of dark wood at the south end if `cut` */
static void hip_z(mesh *m, float x0, float z0, float x1, float z1, float y, float rise, int cut, color_t k)
{
    const float half = (x1 - x0) / 2, xm = (x0 + x1) / 2, top = y + rise, r0 = z0 + half, r1 = cut ? z1 : z1 - half;
    models_tiles(m, v3(x1, y, z1), v3(x1, y, z0), v3(xm, top, r0), v3(xm, top, r1), k);
    models_tiles(m, v3(x0, y, z0), v3(x0, y, z1), v3(xm, top, r1), v3(xm, top, r0), k);
    tiles3(m, v3(x1, y, z0), v3(x0, y, z0), v3(xm, top, r0), k);
    if (cut) {
        mesh_tri_out(m, v3(x0 + 0.04f, y, z1 - 0.03f), v3(x1 - 0.04f, y, z1 - 0.03f), v3(xm, top - 0.03f, z1 - 0.03f), v3(xm, y, z0), BOARDS(0x6a3c20));
    } else {
        tiles3(m, v3(x0, y, z1), v3(x1, y, z1), v3(xm, top, r1), k);
    }
    int old = mesh_set_detail(m, 1);
    decor_beam(m, v3(xm, top + 0.008f, r0), v3(xm, top + 0.008f, r1), 0.02f, color_scale(k, 0.85f));
    for (int i = 0; i < 4; i++) {
        float ex = i & 1 ? x1 : x0;
        if (i < 2 || !cut) {
            decor_beam(m, v3(ex, y + 0.008f, i < 2 ? z0 : z1), v3(xm, top + 0.008f, i < 2 ? r0 : r1), 0.018f, color_scale(k, 0.9f));
        }
    }
    mesh_set_detail(m, old);
}

/** Edging of pale stones round the plot, n to a side, open between s0 and s1 on the east side */
static void edging(mesh *m, float size, int n, unsigned int seed)
{
    for (int side = 0; side < 4; side++) {
        int first = m->count;
        for (int i = 0; i < n; i++) {
            float half = size / 2 - 0.01f, a = -half + 2 * half * i / n, b = -half + 2 * half * (i + 1) / n - 0.006f;
            box(m, a, 0, half - 0.075f, i == n - 1 ? b - 0.075f : b, 0.028f + 0.004f * rnd(seed, i + side * n), half, ROCKY(color_vary(EDGING, seed + (unsigned int) (i + side * n), 0.05f)));
        }
        settle(m, first, EAST * side, size / 2, 0, size / 2);
    }
}

/** Flat ground of one kind: its height comes from the order in which it is laid */
static void ground(mesh *m, float x0, float z0, float x1, float z1, int layer, color_t c)
{
    mesh_flat(m, x0, z0, x1, z1, 0.004f + 0.003f * layer, c);
}

/** Half-round picture of coloured stones on a floor: rays, rings and a border */
static void half_mosaic(mesh *m, float cx, float cz, float r, float a0, float y, const color_t *colors, int count, unsigned int seed)
{
    enum { RINGS = 6 };
    for (int k = 0; k < RINGS; k++) {
        int n = 4 + 4 * k;
        for (int i = 0; i < n; i++) {
            float r0 = r * k / RINGS, r1 = r * (k + 1) / RINGS, a = a0 + PI * i / n, b = a0 + PI * (i + 1) / n;
            // patches that hang together: the colour turns slowly with the angle and the ring
            int which = (int) (3 * (1 + sinf(a * 2.6f + k * 0.8f + rnd(seed, 7))) + 1.6f * rnd(seed, k * 31 + i)) % count;
            mesh_quad_out(m, around(cx, cz, r0, a, y), around(cx, cz, r1, a, y), around(cx, cz, r1, b, y), around(cx, cz, r0, b, y), v3(cx, y - 1, cz), color_vary(colors[which], seed + (unsigned int) (k * 31 + i), 0.05f));
        }
    }
}

/** Potted green plant */
static void potted(mesh *m, float x, float y, float z, float r, color_t clay, unsigned int seed)
{
    const float R[] = { 0.45f * r, 0.75f * r, 0.8f * r, 0.65f * r }, H[] = { 0, 0.8f * r, 0.95f * r, 0.9f * r };
    shape_lathe(m, x, y, z, R, H, 4, 9, clay, 0);
    mesh_blob(m, x, y + 1.35f * r, z, 0.8f * r, 0.65f * r, 0.8f * r, PATTERN_COLOR(PATTERN_FOLIAGE, color_vary(0x2c6c28, seed, 0.1f)));
    leaves(m, x, y + 1.4f * r, z, 0.95f * r, 0.75f * r, 22, seed);
}

/** Round-headed window of blue glass with white bars on a wall facing yaw at (x, z), with a hood in red */
static void blue_window(mesh *m, float x, float z, float yaw, float y, float half, float h, int red)
{
    int first = m->count;
    enum { N = 7 };
    const float spring = y + h - half;
    vec3 mid = v3(0, y, -1);
    mesh_quad_out(m, v3(-half, y, 0.004f), v3(half, y, 0.004f), v3(half, spring, 0.004f), v3(-half, spring, 0.004f), mid, WINDOW_GLASS);
    int old = mesh_set_detail(m, 0);
    for (int i = 0; i < N; i++) {
        float a = PI * i / N, b = PI * (i + 1) / N;
        mesh_tri_out(m, v3(0, spring, 0.004f), v3(half * cosf(a), spring + half * sinf(a), 0.004f), v3(half * cosf(b), spring + half * sinf(b), 0.004f), mid, WINDOW_GLASS);
        mesh_set_detail(m, 1);
        const float o = half + 0.012f, q = half + 0.034f;
        decor_beam(m, v3(o * cosf(a), spring + o * sinf(a), 0.006f), v3(o * cosf(b), spring + o * sinf(b), 0.006f), 0.01f, 0xffffff);
        if (red) {
            decor_beam(m, v3(q * cosf(a), spring + q * sinf(a), 0.006f), v3(q * cosf(b), spring + q * sinf(b), 0.006f), 0.015f, PLASTERED(RED_BAND));
        }
        mesh_set_detail(m, 0);
    }
    mesh_set_detail(m, 1);
    for (int k = -1; k <= 1; k++) {
        box(m, k * half * 0.96f - 0.006f, y, 0, k * half * 0.96f + 0.006f, k ? spring : y + h, 0.012f, 0xffffff);
    }
    box(m, -half, spring - 0.006f, 0, half, spring + 0.006f, 0.012f, 0xffffff);
    box(m, -half, (y + spring) / 2 - 0.005f, 0, half, (y + spring) / 2 + 0.005f, 0.011f, 0xffffff);
    box(m, -half - 0.02f, y - 0.022f, 0, half + 0.02f, y, 0.025f, 0xffffff);
    mesh_set_detail(m, old);
    settle(m, first, yaw, x, 0, z);
}

// ---------------------------------------------------------------------------------------------
// Governor's house

void models_governors_house(mesh *m, unsigned int seed)
{
    const color_t white = PLASTERED(color_vary(WHITEWASH, seed, 0.015f)), side_wall = PLASTERED(color_vary(0xd8d2c2, seed, 0.02f)), tile = TILED(color_vary(0xdc7c48, seed + 1, 0.03f));
    // the land: edging, pink paving, a sandy court, lawns and the cobbled drive
    ground(m, 0.03f, 0.03f, 2.97f, 2.97f, 0, SANDY(0xc8bc88));
    edging(m, 3, 18, seed + 2);
    ground(m, 0.085f, 0.085f, 0.34f, 2.915f, 1, PATTERN_COLOR(PATTERN_PAVING, PINK));
    ground(m, 0.34f, 2.68f, 0.5f, 2.915f, 1, PATTERN_COLOR(PATTERN_PAVING, PINK));
    ground(m, 2.7f, 2.14f, 2.915f, 2.915f, 1, PATTERN_COLOR(PATTERN_PAVING, PINK));
    ground(m, 2.7f, 0.085f, 2.915f, 0.85f, 1, PATTERN_COLOR(PATTERN_PAVING, PINK));
    ground(m, 1.6f, 0.92f, 3.0f, 2.08f, 2, COBBLES(color_vary(0xd0c890, seed + 3, 0.02f)));
    ground(m, 1.34f, 2.0f, 2.62f, 2.86f, 3, TURFED(color_vary(0x6c8c2c, seed + 4, 0.03f)));
    ground(m, 1.75f, 0.1f, 2.66f, 0.94f, 3, TURFED(color_vary(0x6c8c2c, seed + 5, 0.03f)));
    // white kerbs along the drive
    box(m, 1.9f, 0, 0.92f, 2.72f, 0.04f, 0.97f, ROCKY(0xf6f2dc));
    box(m, 1.98f, 0, 2.02f, 2.62f, 0.04f, 2.07f, ROCKY(0xf6f2dc));
    ground(m, 0.3f, 0.1f, 1.75f, 2.66f, 4, COBBLES(0x6c665a));
    // the main house, two storeys under a hipped roof
    const float mx0 = 0.2f, mx1 = 1.22f, mz0 = 0.36f, mz1 = 1.85f, eave = 0.86f;
    box(m, mx0, 0, mz0, mx1, eave, mz1, white);
    box(m, mx1 - 0.01f, 0.002f, mz0 + 0.002f, mx1 + 0.002f, eave, mz1 - 0.002f, side_wall);
    box(m, mx0 - 0.02f, 0, mz0 - 0.02f, mx1 + 0.02f, 0.06f, mz1 + 0.02f, ROCKY(0xe8e2d0));
    hip_z(m, mx0 - 0.09f, mz0 - 0.09f, mx1 + 0.08f, mz1 + 0.09f, eave, 0.46f, 0, tile);
    // a small niche with a plant to the south, a wide pair of windows over the porch
    blue_window(m, 0.62f, mz1, 0, 0.62f, 0.035f, 0.13f, 0);
    potted(m, 0.62f, 0.585f, mz1 + 0.035f, 0.032f, 0xb8503c, seed + 6);
    for (int k = -1; k <= 1; k += 2) {
        for (int i = 0; i < 2; i++) {
            blue_window(m, mx1, 1.12f + 0.11f * k + 0.07f * (i ? 1 : -1), EAST, 0.665f, 0.03f, 0.14f, 0);
        }
        blue_window(m, 0.38f + 0.08f * k, mz0, PI, 0.6f, 0.035f, 0.14f, 0);
    }
    // the back: five windows in each storey, a door between two of them, a red band
    for (int i = 0; i < 5; i++) {
        float z = mz0 + 0.17f + 0.28f * i;
        blue_window(m, mx0, z, -EAST, 0.6f, 0.05f, 0.17f, 1);
        if (i == 2) {
            int first = m->count;
            boarded(m, 0, 0, 0, 0, 0.06f, 0.07f, 0.3f, 0x5c3a24, ROCKY(0xf0ead8));
            box(m, -0.12f, 0, 0, 0.12f, 0.03f, 0.1f, ROCKY(0xf0ead8));
            settle(m, first, -EAST, mx0, 0, z);
        } else {
            blue_window(m, mx0, z, -EAST, 0.17f, 0.055f, 0.23f, 0);
        }
    }
    box(m, mx0 - 0.012f, 0.47f, mz0, mx0, 0.5f, mz1, PLASTERED(RED_BAND));
    box(m, mx0, 0.47f, mz0 - 0.012f, 0.62f, 0.5f, mz0, PLASTERED(RED_BAND));
    blue_window(m, 0.38f, mz0, PI, 0.17f, 0.055f, 0.23f, 0);
    // the block at the back with its open hall under a red arch
    const float bx1 = 1.62f, bz0 = 0.12f, bz1 = 0.52f;
    box(m, 0.62f, 0, bz0, 1.3f, eave, bz1, side_wall);
    box(m, 1.3f, 0.5f, bz0, bx1, eave, bz1, side_wall);
    box(m, 1.3f, 0, bz0, bx1, 0.05f, bz1, ROCKY(0xd8d2c0));
    mesh_quad_out(m, v3(1.302f, 0.05f, bz0 + 0.02f), v3(1.302f, 0.05f, bz1), v3(1.302f, 0.5f, bz1), v3(1.302f, 0.5f, bz0 + 0.02f), v3(0, 0.3f, 0.3f), PLASTERED(0x9a9484));
    arcade(m, bx1 - 0.02f, bz0, bx1 - 0.02f, bz1, 1, 0.03f, 0.36f, 0.13f, 0.52f, 0.05f, side_wall);
    arcade(m, 1.3f, bz1 - 0.025f, bx1, bz1 - 0.025f, 1, 0.03f, 0.36f, 0.12f, 0.52f, 0.05f, side_wall);
    box(m, 1.3f, 0.05f, bz0, bx1, 0.5f, bz0 + 0.04f, side_wall);
    for (int i = 0; i < 4; i++) {
        blue_window(m, 0.76f + 0.23f * i, bz0, PI, 0.6f, 0.05f, 0.17f, 1);
        if (i < 3) {
            blue_window(m, 0.76f + 0.23f * i, bz0, PI, 0.17f, 0.055f, 0.23f, 0);
        }
    }
    box(m, 0.62f, 0.47f, bz0 - 0.012f, bx1, 0.5f, bz0, PLASTERED(RED_BAND));
    column(m, bx1 - 0.02f, bz1 - 0.03f, 0.05f, 0.37f, 0.03f, COL_TUSCAN, 0xf0ece0);
    column(m, bx1 - 0.02f, bz0 + 0.04f, 0.05f, 0.37f, 0.03f, COL_TUSCAN, 0xf0ece0);
    hip_z(m, 0.56f, 0.03f, 1.7f, 0.62f, eave, 0.46f, 1, tile);
    // the low wing in front: closed at the left, an open hall with arches at the right
    const float wx0 = 0.32f, wx1 = 1.26f, wz1 = 2.62f, low = 0.49f, hx = 0.84f, hz = 1.95f;
    box(m, wx0, 0, mz1, hx, low, wz1, white);
    box(m, hx, 0, mz1, wx1, low, hz, white);
    box(m, hx, 0, hz, wx1, 0.05f, wz1, ROCKY(0x8c8678));
    box(m, hx, low - 0.03f, hz, wx1, low, wz1, white);
    mesh_quad_out(m, v3(hx + 0.002f, 0.05f, hz), v3(hx + 0.002f, 0.05f, wz1), v3(hx + 0.002f, low - 0.03f, wz1), v3(hx + 0.002f, low - 0.03f, hz), v3(0, 0.3f, 2.2f), PLASTERED(0x9a9484));
    arcade(m, hx, wz1 - 0.025f, wx1, wz1 - 0.025f, 1, 0.045f, 0.24f, 0.14f, low, 0.05f, white);
    arcade(m, wx1 - 0.025f, wz1, wx1 - 0.025f, hz, 2, 0.03f, 0.24f, 0.13f, low, 0.05f, side_wall);
    box(m, hx, 0.05f, wz1 - 0.05f, hx + 0.045f, 0.24f, wz1, white);
    column(m, wx1 - 0.03f, wz1 - 0.03f, 0.05f, 0.25f, 0.033f, COL_TUSCAN, 0xf8f4ec);
    column(m, wx1 - 0.025f, (wz1 + hz) / 2, 0.05f, 0.25f, 0.026f, COL_TUSCAN, 0xf0ece0);
    box(m, wx1 - 0.05f, 0.05f, hz, wx1, 0.24f, hz + 0.03f, side_wall);
    blue_window(m, 0.56f, wz1, 0, 0.21f, 0.075f, 0.18f, 1);
    for (int i = 0; i < 2; i++) {
        blue_window(m, wx0, 2.05f + 0.33f * i, -EAST, 0.2f, 0.06f, 0.18f, 1);
    }
    hip_z(m, wx0 - 0.08f, mz1 - 0.42f, wx1 + 0.07f, wz1 + 0.08f, low, 0.26f, 0, tile);
    // the round porch: a paved floor, three white steps that open to the drive
    const float cx = mx1, cz = 1.19f, r = 0.66f, head = 0.53f;
    for (int i = 0; i < 3; i++) {
        float rr = r + 0.36f - 0.12f * i, h = 0.035f + 0.032f * i;
        shape_sector_block(m, cx, cz, 0, rr, -0.62f, 1.02f, 0, h, ROCKY(0xe8e4d8), ROCKY(0xfffdf6));
    }
    shape_sector_block(m, cx, cz, 0, r + 0.06f, -PI / 2, PI / 2, 0, 0.12f, ROCKY(0xe4e0d4), COBBLES(0x7a7466));
    for (int i = 0; i < 12; i++) {
        // a white rim on the floor
        float a = -PI / 2 + PI * i / 12;
        mesh_quad_out(m, around(cx, cz, r - 0.02f, a, 0.124f), around(cx, cz, r + 0.06f, a, 0.124f), around(cx, cz, r + 0.06f, a + PI / 12, 0.124f), around(cx, cz, r - 0.02f, a + PI / 12, 0.124f), v3(cx, -1, cz), ROCKY(0xfffdf6));
    }
    static const float STANDS[5] = { -1.36f, -0.68f, 0, 0.68f, 1.36f };
    for (int i = 0; i < 5; i++) {
        vec3 p = around(cx, cz, r - 0.045f, STANDS[i], 0);
        column(m, p.x, p.z, 0.12f, head, 0.036f, COL_IONIC, 0xf4f2ee);
    }
    // arches of the wall behind the columns
    arcade(m, mx1 + 0.03f, cz - 0.6f, mx1 + 0.03f, cz + 0.6f, 3, 0.03f, 0.3f, 0.14f, head, 0.05f, side_wall);
    for (int i = 0; i < 4; i++) {
        box(m, mx1, 0.12f, cz - 0.6f + 0.4f * i - 0.03f, mx1 + 0.05f, 0.31f, cz - 0.6f + 0.4f * i + 0.03f, side_wall);
    }
    for (int i = 0; i < 3; i++) {
        boarded(m, 1, mx1 + 0.002f, 0, cz - 0.4f + 0.4f * i, 0.12f, 0.06f, 0.24f, 0x5c3a24, ROCKY(0xd8d0bc));
    }
    // its roof: a broad white rim round a picture of coloured stones
    shape_sector_block(m, cx, cz, 0, r - 0.02f, -PI / 2, PI / 2, head, head + 0.03f, 0xf0ece0, 0xf0ece0);
    shape_sector_block(m, cx, cz, 0, r + 0.03f, -PI / 2, PI / 2, head + 0.03f, head + 0.05f, 0xf8f4ea, 0xf8f4ea);
    shape_sector_block(m, cx, cz, r - 0.13f, r + 0.015f, -PI / 2, PI / 2, head + 0.05f, head + 0.095f, ROCKY(0xfcfaf2), ROCKY(0xffffff));
    static const color_t PICTURE[7] = { 0xe87c24, 0xf0c060, 0xd8c890, 0x4c9470, 0xe8dcb0, 0xd85c28, 0x7ca864 };
    half_mosaic(m, cx, cz, r - 0.13f, -PI / 2, head + 0.054f, PICTURE, 7, seed + 8);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 26; i++) {
        // dentils under the rim
        float a = -PI / 2 + PI * (i + 0.5f) / 26;
        vec3 p = around(cx, cz, r - 0.012f, a, 0);
        int first = m->count;
        box(m, -0.014f, head + 0.008f, -0.01f, 0.014f, head + 0.03f, 0.02f, 0xe4e0d4);
        settle(m, first, PI / 2 - a, p.x, 0, p.z);
    }
    mesh_set_detail(m, old);
    // white fences with the gate between two pillars
    const color_t rail = 0xfaf6ea;
    fence(m, 0.46f, 2.88f, 2.66f, 2.88f, 0.27f, 5, rail);
    fence(m, 2.66f, 2.18f, 2.66f, 2.88f, 0.27f, 1, rail);
    fence(m, 2.7f, 0.12f, 2.7f, 0.85f, 0.27f, 1, rail);
    fence(m, 1.72f, 0.12f, 2.7f, 0.12f, 0.27f, 3, rail);
    fence(m, 0.46f, 2.64f, 0.46f, 2.88f, 0.27f, 1, rail);
    gate_pillar(m, 2.67f, 2.12f, 0.34f, seed + 9);
    gate_pillar(m, 2.7f, 0.9f, 0.34f, seed + 10);
    // the garden
    garden_cypress(m, 1.98f, 2.42f, 0.01f, 0.98f, seed + 11);
    garden_cypress(m, 2.08f, 0.5f, 0.01f, 1.04f, seed + 12);
    shrub(m, 2.42f, 0.01f, 0.36f, 0.1f, 0, seed + 13);
    shrub(m, 2.4f, 0.01f, 2.62f, 0.08f, 0, seed + 14);
    potted(m, 2.81f, 0.013f, 2.36f, 0.075f, 0xd0683c, seed + 15);
    potted(m, 2.81f, 0.013f, 0.62f, 0.06f, 0xd0683c, seed + 16);
    box(m, 1.44f, 0, 2.6f, 1.62f, 0.07f, 2.68f, ROCKY(0xffffff));
    box(m, 1.62f, 0, 2.18f, 1.72f, 0.12f, 2.28f, ROCKY(0xfcfaf2));
    statue_fig(m, 1.67f, 2.23f, 0.12f, 0.26f, 0xf8f6f0, POSE_PLAIN, FACE_EAST, 0);
}

// ---------------------------------------------------------------------------------------------
// Governor's villa

/** Wall of grey rubble between white piers from the origin along +x, `len` long, looking to +z, with plants at its foot */
static void rubble_wall(mesh *m, float len, int bays, float h, float thick, unsigned int seed)
{
    const color_t white = PLASTERED(WHITEWASH), grey = ROCKY(ROUGH);
    box(m, 0, 0, -thick, len, h, 0, grey);
    box(m, 0, 0, 0, len, 0.17f, 0.055f, white);
    box(m, 0, 0.17f, 0, len, 0.2f, 0.035f, white);
    box(m, 0, h - 0.035f, 0, len, h, 0.02f, white);
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < (int) (len * 170); i++) {
        // stones, light and dark, packed in the panels
        unsigned int own = seed + 1000u + (unsigned int) i;
        float x = 0.03f + (len - 0.06f) * rnd(own, 1), y = 0.22f + (h - 0.28f) * rnd(own, 2), s = 0.011f + 0.011f * rnd(own, 3);
        box(m, x - s * 1.2f, y - s * 0.7f, -0.01f, x + s * 1.2f, y + s * 0.7f, 0.006f + 0.006f * rnd(own, 4), color_vary(i & 1 ? 0xccc6b6 : 0x9c968a, own, 0.1f));
    }
    mesh_set_detail(m, old);
    for (int i = 0; i <= bays; i++) {
        float x = 0.05f + (len - 0.1f) * i / bays;
        box(m, x - 0.05f, 0.2f, 0, x + 0.05f, h, 0.028f, white);
        // a half-round trough with green in it
        shape_sector_block(m, x, 0.03f, 0, 0.075f, 0, PI, 0.17f, 0.24f, ROCKY(0xe0dccc), 0x5a4a30);
        mesh_blob(m, x, 0.265f, 0.05f, 0.055f, 0.035f, 0.035f, PATTERN_COLOR(PATTERN_FOLIAGE, 0x2c6c28));
        leaves(m, x, 0.275f, 0.055f, 0.06f, 0.045f, 14, seed + (unsigned int) i);
        if (i < bays) {
            box(m, x + (len - 0.1f) / bays / 2 - 0.004f, 0, 0.055f, x + (len - 0.1f) / bays / 2 + 0.004f, 0.17f, 0.057f, 0xc4bea8);
        }
    }
}

void models_governors_villa(mesh *m, unsigned int seed)
{
    const color_t white = PLASTERED(color_vary(WHITEWASH, seed, 0.015f)), grey = ROCKY(color_vary(ROUGH, seed + 1, 0.02f)), tile = TILED(color_vary(0xdc7c48, seed + 2, 0.03f)), dark_tile = TILED(color_vary(0xb85c34, seed + 3, 0.03f));
    int first, old;
    ground(m, 0.03f, 0.03f, 3.97f, 3.97f, 0, SANDY(0xc8bc88));
    edging(m, 4, 22, seed + 4);
    ground(m, 0.6f, 0.5f, 2.4f, 3.4f, 1, COBBLES(0x7a7466));
    ground(m, 3.45f, 2.0f, 3.9f, 3.85f, 1, PATTERN_COLOR(PATTERN_PAVING, PINK));
    ground(m, 2.5f, 0.085f, 3.9f, 1.0f, 1, PATTERN_COLOR(PATTERN_PAVING, PINK));
    ground(m, 2.4f, 0.95f, 4.0f, 1.94f, 2, COBBLES(color_vary(0xd0c890, seed + 5, 0.02f)));
    ground(m, 2.5f, 1.95f, 3.62f, 3.36f, 3, TURFED(color_vary(0x6c8c2c, seed + 6, 0.03f)));
    ground(m, 2.7f, 0.2f, 3.62f, 0.95f, 3, TURFED(color_vary(0x6c8c2c, seed + 7, 0.03f)));
    ground(m, 3.62f, 2.0f, 3.68f, 3.36f, 3, ROCKY(0xf6f2dc));
    box(m, 2.9f, 0, 0.95f, 3.9f, 0.04f, 1.0f, ROCKY(0xf6f2dc));
    // the low gallery along the front and the west side: rough walls outside, tiles that fall to the court
    const float wall_h = 0.58f, in_h = 0.46f, out = 3.76f, inner = 3.38f, west = 0.12f, west_in = 0.6f;
    first = m->count;
    rubble_wall(m, 3.76f, 3, wall_h, 0.05f, seed + 8);
    settle(m, first, 0, 0.12f, 0, out);
    first = m->count;
    rubble_wall(m, 3.56f, 3, wall_h, 0.05f, seed + 9);
    settle(m, first, -EAST, west, 0, 0.2f);
    box(m, 0.6f, 0, inner, 3.88f, in_h, inner + 0.03f, white);
    box(m, west_in - 0.03f, 0, 0.2f, west_in, in_h, inner, white);
    first = m->count;
    walls(m, 0.36f, 0.05f, 0, 0.5f, ROUGH, 0, 0, seed + 10);
    settle(m, first, EAST, 3.86f, 0, 3.57f);
    mesh_quad_out(m, v3(3.885f, 0.4f, inner), v3(3.885f, 0.4f, out), v3(3.885f, wall_h, out), v3(3.885f, in_h, inner), v3(3, 0.4f, 3.5f), grey);
    box(m, west, 0, 0.2f, west_in, 0.5f, 0.25f, white);
    models_tiles(m, v3(west_in - 0.02f, in_h + 0.03f, inner - 0.05f), v3(3.95f, in_h + 0.03f, inner - 0.05f), v3(3.95f, wall_h + 0.05f, out + 0.05f), v3(west - 0.04f, wall_h + 0.05f, out + 0.05f), dark_tile);
    models_tiles(m, v3(west_in + 0.05f, in_h + 0.03f, 0.14f), v3(west_in + 0.05f, in_h + 0.03f, inner), v3(west - 0.02f, wall_h + 0.05f, out + 0.02f), v3(west - 0.02f, wall_h + 0.05f, 0.14f), dark_tile);
    for (int i = 0; i < 24; i++) {
        // a row of white antefixes along the west edge
        float z = 0.2f + 3.5f * i / 23;
        box(m, west - 0.045f, wall_h + 0.03f, z - 0.03f, west - 0.01f, wall_h + 0.13f, z + 0.03f, white);
    }
    for (int i = 0; i < 5; i++) {
        // doors and windows to the court
        blue_window(m, west_in, 0.5f + 0.42f * i, EAST, 0.14f, 0.06f, 0.24f, 0);
        blue_window(m, 2.75f + 0.24f * i, inner, PI, 0.14f, 0.055f, 0.24f, 0);
    }
    // the great hall under its long roof, white in front and rough stone at the side
    const float hx0 = 0.66f, hx1 = 2.52f, hz0 = 0.14f, hz1 = 2.32f, eave = 1.37f, rise = 0.43f, xm = (hx0 + hx1) / 2, half = 1.02f, rz0 = 0.04f, rz1 = 2.42f;
    box(m, hx0, 0, hz0, hx1, eave, hz1, white);
    box(m, hx1 - 0.02f, 0, hz0 - 0.004f, hx1 + 0.012f, eave - 0.03f, hz1 + 0.004f, grey);
    box(m, hx0 - 0.025f, 0, hz0 - 0.025f, hx1 + 0.03f, 0.09f, hz1, ROCKY(0xc8c2b2));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 190; i++) {
        unsigned int own = seed + 2000u + (unsigned int) i;
        float z = hz0 + 0.03f + (hz1 - hz0 - 0.06f) * rnd(own, 1), y = 0.12f + 1.16f * rnd(own, 2), s = 0.018f + 0.02f * rnd(own, 3);
        box(m, hx1, y - s * 0.6f, z - s * 1.2f, hx1 + 0.018f + 0.006f * rnd(own, 4), y + s * 0.6f, z + s * 1.2f, ROCKY(color_vary(i % 3 ? 0x8c867a : 0xc8c2b4, own, 0.1f)));
    }
    mesh_set_detail(m, old);
    // cornice, gables with their gilded leaves
    box(m, hx0 - 0.05f, eave - 0.05f, hz0 - 0.05f, hx1 + 0.06f, eave, hz1 + 0.05f, ROCKY(0xf4f0e4));
    for (int end = 0; end < 2; end++) {
        float z = end ? hz0 - 0.02f : hz1 + 0.02f, d = end ? -1.0f : 1.0f;
        mesh_tri_out(m, v3(xm - half + 0.05f, eave, z), v3(xm + half - 0.05f, eave, z), v3(xm, eave + rise - 0.02f, z), v3(xm, eave, 1), white);
        decor_board(m, v3(xm - half, eave + 0.025f, z + d * 0.05f), v3(xm, eave + rise - 0.008f, z + d * 0.05f), 0.05f, 0.045f, ROCKY(0xf8f4e8));
        decor_board(m, v3(xm + half, eave + 0.025f, z + d * 0.05f), v3(xm, eave + rise - 0.008f, z + d * 0.05f), 0.05f, 0.045f, ROCKY(0xf8f4e8));
        old = mesh_set_detail(m, 1);
        for (int k = -3; k <= 3; k++) {
            // acanthus scrolls, higher towards the middle
            float x = xm + 0.2f * k, top = (rise - 0.1f) * (1 - fabsf(k * 0.2f) / half), g = 0.05f + 0.35f * top;
            const color_t gold = color_vary(0xd89a28, seed + (unsigned int) (k + 3), 0.06f);
            for (int s = -1; s <= 1; s += 2) {
                const vec3 leaf[4] = { v3(x, eave + 0.02f, z + d * 0.012f), v3(x + s * 0.045f, eave + 0.02f + g * 0.45f, z + d * 0.02f), v3(x + s * 0.075f, eave + 0.02f + g * 0.75f, z + d * 0.018f), v3(x + s * 0.045f, eave + 0.02f + g * 0.62f, z + d * 0.014f) };
                const float w[4] = { 0.01f, 0.018f, 0.014f, 0.008f };
                person_tube(m, leaf, w, 4, 5, gold);
            }
            mesh_blob(m, x, eave + 0.02f + g * 0.8f, z + d * 0.014f, 0.016f, 0.03f, 0.012f, gold);
        }
        mesh_set_detail(m, old);
    }
    models_tiles(m, v3(xm + half, eave + 0.03f, rz1), v3(xm + half, eave + 0.03f, rz0), v3(xm, eave + rise + 0.03f, rz0), v3(xm, eave + rise + 0.03f, rz1), tile);
    models_tiles(m, v3(xm - half, eave + 0.03f, rz0), v3(xm - half, eave + 0.03f, rz1), v3(xm, eave + rise + 0.03f, rz1), v3(xm, eave + rise + 0.03f, rz0), tile);
    decor_beam(m, v3(xm, eave + rise + 0.04f, rz0), v3(xm, eave + rise + 0.04f, rz1), 0.026f, color_scale(tile, 0.85f));
    // blue windows high on both sides, the great column at the back corner
    for (int i = 0; i < 6; i++) {
        float z = 0.62f + 0.27f * i;
        for (int s = 0; s < 2; s++) {
            blue_window(m, s ? hx1 + 0.012f : hx0, z, s ? EAST : -EAST, 1.03f, 0.05f, 0.18f, 0);
        }
    }
    for (int i = 0; i < 5; i++) {
        blue_window(m, xm - 0.7f + 0.35f * i, hz0, PI, 0.95f, 0.06f, 0.22f, 1);
        blue_window(m, xm - 0.7f + 0.35f * i, hz0, PI, 0.3f, 0.07f, 0.34f, 0);
    }
    box(m, hx1, 0, 0.16f, hx1 + 0.12f, 0.12f, 0.46f, ROCKY(0xe4dfd0));
    box(m, hx1, 0.12f, 0.18f, hx1 + 0.08f, eave - 0.05f, 0.3f, grey);
    column(m, hx1 + 0.065f, 0.4f, 0.12f, eave - 0.05f, 0.055f, COL_CORINTHIAN, 0xf8f6ee);
    // the two-storeyed front: an arcade below, windows under a wavy red band above
    const float fx0 = 0.6f, fx1 = 2.42f, fz1 = 2.68f, fh = 1.0f, bay = (fx1 - fx0) / 6;
    box(m, fx0, 0.52f, hz1, fx1, fh, fz1, white);
    box(m, fx0, 0, hz1, fx1, 0.05f, fz1, ROCKY(0xb8b2a2));
    box(m, fx0, 0, hz1, fx0 + 0.04f, 0.53f, fz1, white);
    box(m, fx1 - 0.05f, 0, hz1, fx1, 0.53f, fz1, white);
    box(m, fx1 - 0.02f, 0, hz1, fx1 + 0.012f, fh - 0.01f, fz1 + 0.004f, grey);
    mesh_quad_out(m, v3(fx0, 0.05f, hz1 + 0.05f), v3(fx1, 0.05f, hz1 + 0.05f), v3(fx1, 0.53f, hz1 + 0.05f), v3(fx0, 0.53f, hz1 + 0.05f), v3(1.5f, 0.3f, 0), PLASTERED(0x8c8474));
    for (int i = 0; i < 6; i++) {
        float x = fx0 + bay * (i + 0.5f);
        // the opening: white piers left and right of it, its arch cut from the wall
        int n = 8;
        const float o = 0.088f, spring = 0.36f;
        for (int k = 0; k < n; k++) {
            float u0 = -1 + 2.0f * k / n, u1 = -1 + 2.0f * (k + 1) / n, y0 = spring + o * sqrtf(1 - u0 * u0), y1 = spring + o * sqrtf(1 - u1 * u1);
            mesh_quad_out(m, v3(x + u0 * o, y0, fz1), v3(x + u1 * o, y1, fz1), v3(x + u1 * o, 0.53f, fz1), v3(x + u0 * o, 0.53f, fz1), v3(x, 0.4f, 0), white);
            mesh_quad_out(m, v3(x + u0 * o, y0, fz1), v3(x + u1 * o, y1, fz1), v3(x + u1 * o, y1, fz1 - 0.08f), v3(x + u0 * o, y0, fz1 - 0.08f), v3(x, 9, fz1), color_scale(white, 0.75f));
        }
        box(m, x + o, 0.05f, fz1 - 0.08f, x + bay - o + 0.001f, 0.53f, fz1 + 0.0005f, white);
        if (!i) {
            box(m, fx0, 0.05f, fz1 - 0.08f, x - o, 0.53f, fz1, white);
        }
        old = mesh_set_detail(m, 1);
        box(m, x - 0.05f, 0.05f, hz1 + 0.05f, x + 0.05f, 0.34f, hz1 + 0.056f, BOARDS(0x5c3a24));
        mesh_set_detail(m, old);
        blue_window(m, x, fz1, 0, 0.7f, 0.068f, 0.2f, 0);
        box(m, x - 0.075f, 0.55f, fz1, x + 0.075f, 0.665f, fz1 + 0.008f, PLASTERED(0xffffff));
        old = mesh_set_detail(m, 1);
        for (int k = 0; k < 6; k++) {
            float a = PI * k / 6, b = PI * (k + 1) / 6, w = bay / 2;
            decor_beam(m, v3(x - w * cosf(a), 0.865f + 0.075f * sinf(a), fz1 + 0.008f), v3(x - w * cosf(b), 0.865f + 0.075f * sinf(b), fz1 + 0.008f), 0.022f, PLASTERED(RED_BAND));
        }
        mesh_set_detail(m, old);
    }
    box(m, fx0 - 0.03f, fh - 0.03f, hz1, fx1 + 0.03f, fh, fz1 + 0.03f, white);
    models_tiles(m, v3(fx0 - 0.07f, fh + 0.02f, fz1 + 0.09f), v3(fx1 + 0.07f, fh + 0.02f, fz1 + 0.09f), v3(fx1 + 0.07f, fh + 0.27f, hz1 + 0.02f), v3(fx0 - 0.07f, fh + 0.27f, hz1 + 0.02f), tile);
    for (int k = 0; k < 2; k++) {
        float x = k ? fx1 : fx0;
        mesh_tri_out(m, v3(x, fh, fz1), v3(x, fh, hz1), v3(x, fh + 0.23f, hz1), v3(1.5f, fh, 2.5f), k ? grey : white);
        blue_window(m, k ? fx1 + 0.012f : fx0, 2.5f, k ? EAST : -EAST, 0.68f, 0.045f, 0.16f, 0);
    }
    // the balcony: a half round on four tall columns over a terrace of coloured stones
    const float cx = hx1, cz = 1.45f, r = 0.6f, deck = 0.95f;
    shape_sector_block(m, cx + 0.12f, cz, 0, r + 0.32f, -1.1f, 1.45f, 0, 0.035f, ROCKY(0xece8dc), ROCKY(0xfcfaf0));
    shape_sector_block(m, cx + 0.06f, cz, 0, r + 0.2f, -PI / 2, PI / 2, 0, 0.065f, ROCKY(0xece8dc), ROCKY(0xfcfaf0));
    static const color_t STONES[7] = { 0xe8b888, 0xf4e8c8, 0xd87848, 0xf0d8a0, 0xc8b878, 0xe8a070, 0xf8f0dc };
    half_mosaic(m, cx + 0.06f, cz, r + 0.13f, -PI / 2, 0.069f, STONES, 7, seed + 11);
    for (int i = 0; i < 4; i++) {
        vec3 p = around(cx, cz, r - 0.06f, -0.93f + 0.62f * i, 0);
        column(m, p.x, p.z, 0.069f, deck, 0.05f, COL_TUSCAN, 0xf0eeea);
    }
    boarded(m, 1, hx1 + 0.018f, 0, cz, 0.065f, 0.11f, 0.44f, 0x5c3a24, ROCKY(0xe8e2d0));
    shape_sector_block(m, cx, cz, 0, r, -PI / 2, PI / 2, deck, deck + 0.05f, ROCKY(0xe8e4d8), ROCKY(0xf4f0e4));
    shape_sector_block(m, cx, cz, r - 0.03f, r + 0.03f, -PI / 2, PI / 2, deck + 0.05f, deck + 0.17f, white, ROCKY(0xffffff));
    shape_sector_block(m, cx, cz, r - 0.13f, r - 0.03f, -PI / 2, PI / 2, deck + 0.05f, deck + 0.09f, white, ROCKY(0xfcfaf0));
    old = mesh_set_detail(m, 1);
    for (int i = 0; i < 6; i++) {
        // red arcs on the parapet
        float a0 = -PI / 2 + PI * i / 6;
        vec3 last = around(cx, cz, r + 0.036f, a0, deck + 0.015f);
        for (int k = 1; k <= 6; k++) {
            vec3 p = around(cx, cz, r + 0.036f, a0 + PI / 6 * k / 6, deck + 0.015f + 0.085f * sinf(PI * k / 6));
            decor_beam(m, last, p, 0.014f, PLASTERED(RED_BAND));
            last = p;
        }
    }
    mesh_cylinder(m, cx + 0.27f, cz, 0.03f, deck + 0.05f, deck + 0.13f, 8, 0x9c5c30, 0);
    mesh_cylinder(m, cx + 0.27f, cz, 0.085f, deck + 0.13f, deck + 0.15f, 12, TIMBER(0xb87040), TIMBER(0xd09058));
    mesh_blob(m, cx + 0.27f, deck + 0.17f, cz, 0.03f, 0.022f, 0.03f, 0xe8a040);
    mesh_set_detail(m, old);
    potted(m, cx + 0.12f, deck + 0.05f, cz - 0.3f, 0.08f, 0xd0683c, seed + 12);
    potted(m, cx + 0.14f, deck + 0.05f, cz + 0.33f, 0.09f, 0xd0683c, seed + 13);
    // fences and the gate
    const color_t rail = 0xfaf6ea;
    fence(m, 3.9f, 1.98f, 3.9f, inner, 0.27f, 3, rail);
    fence(m, 3.9f, 0.1f, 3.9f, 0.92f, 0.27f, 2, rail);
    fence(m, 2.62f, 0.1f, 3.9f, 0.1f, 0.27f, 4, rail);
    gate_pillar(m, 3.89f, 1.93f, 0.36f, seed + 14);
    gate_pillar(m, 3.89f, 0.97f, 0.36f, seed + 15);
    // the garden: three little cypresses before the terrace, a tall one behind it
    garden_cypress(m, 2.86f, 2.56f, 0.012f, 0.52f, seed + 16);
    garden_cypress(m, 3.24f, 2.42f, 0.012f, 0.54f, seed + 17);
    garden_cypress(m, 3.46f, 2.06f, 0.012f, 0.5f, seed + 18);
    garden_cypress(m, 3.36f, 0.62f, 0.012f, 1.04f, seed + 19);
    shrub(m, 3.6f, 0.012f, 0.4f, 0.1f, 0, seed + 20);
    shrub(m, 2.8f, 0.012f, 3.05f, 0.11f, 0, seed + 21);
    shrub(m, 3.3f, 0.012f, 3.0f, 0.09f, 0, seed + 22);
    potted(m, 3.78f, 0.01f, 2.3f, 0.07f, 0xd0683c, seed + 23);
}
