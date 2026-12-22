// Warehouse with its goods, and the reservoir, from the game's pictures

#include "models_yards.h"
#include "models_person.h"
#include "game/resource.h"

#define PI ((float) M_PI)

/** Top of the platforms that the goods lie on */
#define PLATFORM 0.26f

// ---------------------------------------------------------------------------------------------
// Goods. One load fills about 0.42 by 0.42 round (x, z), standing on y.

/** Plump sack lying down, tied nowhere: a pillow with corners, turned by yaw */
static void pillow(mesh *m, float x, float y, float z, float w, float len, float h, float yaw, color_t c)
{
    enum { NX = 8, NZ = 9 };
    int first = m->count;
    vec3 p[NX + 1][NZ + 1];
    for (int i = 0; i <= NX; i++) {
        for (int k = 0; k <= NZ; k++) {
            float u = 2.0f * i / NX - 1, v = 2.0f * k / NZ - 1, swell = powf((1 - u * u) * (1 - v * v), 0.6f);
            float pinch = 1 - 0.16f * (1 - u * u) * v * v, pinch2 = 1 - 0.16f * (1 - v * v) * u * u;
            p[i][k] = v3(u * w / 2 * pinch2, swell, v * len / 2 * pinch);
        }
    }
    for (int i = 0; i < NX; i++) {
        for (int k = 0; k < NZ; k++) {
#define AT(a, b) v3(p[a][b].x, h * (0.35f + 0.65f * p[a][b].y), p[a][b].z)
#define UNDER(a, b) v3(p[a][b].x, h * 0.35f * (1 - p[a][b].y), p[a][b].z)
            color_t k1 = CLOTH(c);
            mesh_quad_out(m, AT(i, k), AT(i + 1, k), AT(i + 1, k + 1), AT(i, k + 1), v3(0, -1, 0), k1);
            mesh_quad_out(m, UNDER(i, k), UNDER(i + 1, k), UNDER(i + 1, k + 1), UNDER(i, k + 1), v3(0, 1, 0), color_scale(k1, 0.75f));
#undef AT
#undef UNDER
        }
    }
    settle(m, first, yaw, x, y, z);
}

/** Woven basket: round, r0 wide at the foot, r1 at the rim, with bands of wicker and an open top filled to its brim */
static void wicker(mesh *m, float x, float y, float z, float r0, float r1, float h, color_t c)
{
    enum { ROWS = 5 };
    float r[2 * ROWS + 3], yy[2 * ROWS + 3];
    for (int i = 0; i < ROWS; i++) {
        float t = i / (float) ROWS;
        r[2 * i] = r0 + (r1 - r0) * t;
        yy[2 * i] = h * t;
        r[2 * i + 1] = r0 + (r1 - r0) * (t + 0.5f / ROWS) + 0.05f * r1;
        yy[2 * i + 1] = h * (t + 0.5f / ROWS);
    }
    r[2 * ROWS] = r1 * 1.07f, yy[2 * ROWS] = h;
    r[2 * ROWS + 1] = r1 * 0.93f, yy[2 * ROWS + 1] = h;
    r[2 * ROWS + 2] = r1 * 0.88f, yy[2 * ROWS + 2] = h * 0.8f;
    shape_lathe(m, x, y, z, r, yy, 2 * ROWS + 3, 13, c, 0);
}

/** Balls heaped in a basket: fruit, olives or grapes, r the radius of the heap and s that of each */
static void balls(mesh *m, float x, float y, float z, float r, float rise, float s, int count, color_t a, color_t b, unsigned int seed)
{
    mesh_blob(m, x, y - 0.3f * rise, z, r, rise * 1.1f, r, color_scale(a, 0.75f));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < count; i++) {
        // spread evenly over the heap like the seeds of a sunflower
        float d = sqrtf((i + 0.5f) / count) * r * 0.95f, t = 2.39996f * i + 0.3f * rnd(seed, i), q = d / r;
        mesh_blob(m, x + cosf(t) * d, y + rise * (0.75f - 0.8f * q * q), z + sinf(t) * d, s, s, s, color_mix(a, b, rnd(seed, i + 40)));
    }
    mesh_set_detail(m, old);
}

/** Low chest of red-brown boards that something stands on */
static void stand(mesh *m, float x, float y, float z, float w, float h, color_t c)
{
    box(m, x - w / 2, y, z - w / 2, x + w / 2, y + h, z + w / 2, BOARDS(c));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 2; i++) {
        float t = h * (0.35f + 0.35f * i);
        box(m, x - w / 2 - 0.004f, y + t, z - w / 2 - 0.004f, x + w / 2 + 0.004f, y + t + 0.008f, z + w / 2 + 0.004f, color_scale(c, 0.55f));
    }
    mesh_set_detail(m, old);
}

/** Barrel lying on its side on a wedge, or standing; hoops of dark iron */
static void keg(mesh *m, float x, float y, float z, float r, float len, int lying, float yaw)
{
    const color_t wood = TIMBER(0xb4662c), iron = 0x3c4450;
    if (!lying) {
        const float rr[] = { 0.84f * r, 0.96f * r, r, 0.96f * r, 0.84f * r, 0.76f * r, 0.76f * r }, hh[] = { 0, 0.2f * len, 0.5f * len, 0.8f * len, len, len, 0.95f * len };
        shape_lathe(m, x, y, z, rr, hh, 7, 13, wood, 0);
        disc(m, x, y + 0.952f * len, z, 0.77f * r, 12, TIMBER(0xc87c3c));
        for (int i = 0; i < 2; i++) {
            const float t = i ? 0.74f : 0.26f, hr[] = { 0.985f * r, r, 0.985f * r }, hy[] = { (t - 0.03f) * len, t * len, (t + 0.03f) * len };
            shape_lathe(m, x, y, z, hr, hy, 3, 13, iron, 0);
        }
        return;
    }
    int first = m->count;
    enum { N = 7 };
    vec3 p[N];
    float w[N];
    static const float R[N] = { 0.05f, 0.84f, 0.96f, 1.0f, 0.96f, 0.84f, 0.05f }, S[N] = { -0.5f, -0.499f, -0.25f, 0, 0.25f, 0.499f, 0.5f };
    for (int i = 0; i < N; i++) {
        p[i] = v3(0, r + 0.03f, S[i] * len);
        w[i] = R[i] * r;
    }
    person_tube(m, p, w, N, 13, wood);
    for (int i = -1; i <= 1; i += 2) {
        vec3 q[2] = { v3(0, r + 0.03f, (0.27f * i - 0.03f) * len), v3(0, r + 0.03f, (0.27f * i + 0.03f) * len) };
        const float hr[2] = { 1.0f * r, 1.0f * r };
        person_tube(m, q, hr, 2, 13, iron);
        box(m, -0.9f * r, 0, 0.3f * i * len - 0.02f, 0.9f * r, 0.05f, 0.3f * i * len + 0.02f, TIMBER(0x8a4a24));
    }
    settle(m, first, yaw, x, y, z);
}

/** Round flask with a thin neck, stoppered */
static void flask(mesh *m, float x, float y, float z, float r, float h, color_t c, color_t neck)
{
    const float rr[] = { 0.45f * r, 0.9f * r, r, 0.72f * r, 0.28f * r, 0.2f * r, 0.36f * r }, hh[] = { 0, 0.16f * h, 0.32f * h, 0.55f * h, 0.72f * h, 0.86f * h, h };
    shape_lathe(m, x, y, z, rr, hh, 7, 10, c, 2);
    int old = mesh_set_detail(m, 1);
    if (neck) {
        const float nr[] = { 0.3f * r, 0.34f * r, 0.3f * r }, nh[] = { 0.7f * h, 0.74f * h, 0.78f * h };
        shape_lathe(m, x, y, z, nr, nh, 3, 8, neck, 0);
        for (int k = -1; k <= 1; k += 2) {
            const vec3 ear[4] = { v3(x + 0.26f * r * k, y + 0.84f * h, z), v3(x + 0.6f * r * k, y + 0.84f * h, z), v3(x + 0.7f * r * k, y + 0.7f * h, z), v3(x + 0.62f * r * k, y + 0.55f * h, z) };
            const float w[4] = { 0.05f * r, 0.06f * r, 0.06f * r, 0.05f * r };
            person_tube(m, ear, w, 4, 4, neck);
        }
    }
    mesh_set_detail(m, old);
}

/** Cylinder of clay lying (yaw) or standing */
static void roll(mesh *m, float x, float y, float z, float r, float len, int standing, float yaw, color_t c)
{
    int first = m->count;
    vec3 p[4];
    const float w[4] = { 0.01f * r, r, r, 0.01f * r };
    for (int i = 0; i < 4; i++) {
        float s = i < 2 ? 0 : len;
        p[i] = standing ? v3(0, s + 0.0004f * i, 0) : v3(0, r, s - len / 2 + 0.0004f * i);
    }
    person_tube(m, p, w, 4, 9, c);
    settle(m, first, yaw, x, y, z);
}

/** Legionary's shield, curved, red with yellow rays and a blue boss: standing on its foot, or lying face up */
static void scutum(mesh *m, float x, float y, float z, float w, float h, float yaw, int lying)
{
    enum { N = 6 };
    int first = m->count;
    const float bow = 0.3f * w;
    vec3 a[N + 1];
    for (int i = 0; i <= N; i++) {
        float u = 2.0f * i / N - 1;
        a[i] = v3(u * w / 2, 0, bow * (1 - u * u) - bow * 0.5f);
    }
    for (int i = 0; i < N; i++) {
        vec3 p = a[i], q = a[i + 1], pt = v3(p.x, h, p.z), qt = v3(q.x, h, q.z);
        mesh_quad_out(m, p, q, qt, pt, v3(0, h / 2, -9), 0xd01c10);
        mesh_quad_out(m, v3(p.x, 0, p.z - 0.012f), v3(q.x, 0, q.z - 0.012f), v3(q.x, h, q.z - 0.012f), v3(p.x, h, p.z - 0.012f), v3(0, h / 2, 9), 0x7a1810);
        for (int k = 0; k < 2; k++) {
            // the rim
            float y0 = k ? h : 0;
            decor_beam(m, v3(p.x, y0, p.z), v3(q.x, y0, q.z), 0.009f, 0x8c1408);
        }
    }
    decor_beam(m, a[0], v3(a[0].x, h, a[0].z), 0.009f, 0x8c1408);
    decor_beam(m, a[N], v3(a[N].x, h, a[N].z), 0.009f, 0x8c1408);
    int old = mesh_set_detail(m, 1);
#define ON(u, v) v3((u) * w / 2, h / 2 + (v) * h / 2, bow * (1 - (u) * (u)) - bow * 0.5f + 0.006f)
    static const float RAY[8][4] = { { 0.2f, 0.15f, 0.8f, 0.78f }, { -0.2f, 0.15f, -0.8f, 0.78f }, { 0.2f, -0.15f, 0.8f, -0.78f }, { -0.2f, -0.15f, -0.8f, -0.78f },
        { 0, 0.25f, 0, 0.6f }, { 0, -0.25f, 0, -0.6f }, { 0.28f, 0, 0.6f, 0 }, { -0.28f, 0, -0.6f, 0 } };
    for (int i = 0; i < 8; i++) {
        vec3 last = ON(RAY[i][0], RAY[i][1]);
        for (int k = 1; k <= 3; k++) {
            float t = k / 3.0f, u = RAY[i][0] + (RAY[i][2] - RAY[i][0]) * t, v = RAY[i][1] + (RAY[i][3] - RAY[i][1]) * t;
            vec3 at = ON(u, v);
            decor_beam(m, last, at, i < 4 ? 0.0095f : 0.007f, i < 4 ? 0xd8d020 : 0xe8b81c);
            last = at;
        }
    }
    vec3 mid = ON(0, 0);
    box(m, -0.17f * w, h * 0.42f, mid.z - 0.02f, 0.17f * w, h * 0.58f, mid.z + 0.004f, 0x24406c);
    mesh_blob(m, 0, h / 2, mid.z + 0.006f, 0.07f * w, 0.07f * w, 0.07f * w, 0xdce4ec);
#undef ON
    mesh_set_detail(m, old);
    if (lying) {
        // onto its back: its face up
        for (int i = first; i < m->count; i++) {
            r3d_vertex *v = &m->v[i];
            float vy = v->y;
            v->y = v->z + bow * 0.5f + 0.02f;
            v->z = h / 2 - vy;
            vec3 *n = &m->vertex_normals[i];
            float ny = n->y;
            n->y = n->z;
            n->z = -ny;
            if (i % 3 == 0) {
                vec3 *f = &m->normals[i / 3];
                float fy = f->y;
                f->y = f->z;
                f->z = -fy;
            }
        }
    }
    settle(m, first, yaw, x, y, z);
}

/** Slabs of marble in a stack with dark gaps: w by d round (x, z) */
static void slabs(mesh *m, float x, float y, float z, float w, float d, int count, int warm, unsigned int seed)
{
    float at = y;
    for (int i = 0; i < count; i++) {
        unsigned int own = seed + (unsigned int) i;
        float h = 0.07f + 0.02f * rnd(own, 1), dx = 0.02f * (rnd(own, 2) - 0.5f), dz = 0.02f * (rnd(own, 3) - 0.5f);
        color_t c = PATTERN_COLOR(PATTERN_MARBLE, color_vary((i + warm) & 1 ? 0xf4e4b8 : 0xd0c8d4, own, 0.03f));
        if (i == count - 1) {
            c = PATTERN_COLOR(PATTERN_MARBLE, warm ? 0xf8e4b4 : 0xdcd4dc);
        }
        box(m, x - w / 2 + dx, at, z - d / 2 + dz, x + w / 2 + dx, at + h, z + d / 2 + dz, c);
        if (i < count - 1) {
            box(m, x - w / 2 + 0.02f, at + h, z - d / 2 + 0.02f, x + w / 2 - 0.02f, at + h + 0.012f, z + d / 2 - 0.02f, 0x3c3440);
        }
        at += h + (i == count - 1 ? 0 : 0.012f);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        // rose veins on the uppermost slab
        float px = x + (w - 0.12f) * (rnd(seed, i + 20) - 0.5f), pz = z + (d - 0.1f) * (rnd(seed, i + 30) - 0.5f);
        patch(m, px, at + 0.002f + 0.0004f * i, pz, 0.05f, 0.025f, 6, PATTERN_COLOR(PATTERN_MARBLE, warm ? 0xf0c890 : 0xe0b8bc), seed + (unsigned int) i);
    }
    mesh_set_detail(m, old);
}

/** Squared beams in layers, all running along z (yaw 0) */
static void beams(mesh *m, float x, float y, float z, float w, float len, int across, int layers, float yaw, color_t c, unsigned int seed)
{
    int first = m->count;
    const float s = w / across, h = 0.068f;
    for (int k = 0; k < layers; k++) {
        int n = across - (k == layers - 1 ? 1 : 0);
        for (int i = 0; i < n; i++) {
            unsigned int own = seed + (unsigned int) (k * 9 + i);
            float a = -w / 2 + s * i + (across - n) * s / 2, slip = 0.04f * (rnd(own, 1) - 0.5f);
            color_t side = TIMBER(color_vary(c, own, 0.08f));
            mesh_box(m, a + 0.003f, h * k, -len / 2 + slip, a + s - 0.003f, h * (k + 1) - 0.003f, len / 2 + slip, side, TIMBER(color_vary(color_mix(c, 0xffe8a8, 0.45f), own, 0.06f)));
            int old = mesh_set_detail(m, 1);
            for (int e = -1; e <= 1; e += 2) {
                // the sawn end with its heart
                float ez = e * (len / 2 + e * slip + 0.0015f);
                mesh_quad_out(m, v3(a + 0.006f, h * k + 0.005f, ez), v3(a + s - 0.006f, h * k + 0.005f, ez), v3(a + s - 0.006f, h * (k + 1) - 0.008f, ez), v3(a + 0.006f, h * (k + 1) - 0.008f, ez),
                    v3(0, h * k, 0), color_vary(0xf4cc80, own, 0.05f));
                mesh_quad_out(m, v3(a + s * 0.38f, h * (k + 0.38f), ez + 0.001f * e), v3(a + s * 0.62f, h * (k + 0.38f), ez + 0.001f * e), v3(a + s * 0.62f, h * (k + 0.62f), ez + 0.001f * e),
                    v3(a + s * 0.38f, h * (k + 0.62f), ez + 0.001f * e), v3(0, h * k, 0), 0xb87838);
            }
            mesh_set_detail(m, old);
        }
    }
    settle(m, first, yaw, x, y, z);
}

/** Bars of black iron in crossed layers */
static void ingots(mesh *m, float x, float y, float z, int layers, unsigned int seed)
{
    const float s = 0.42f, h = 0.05f;
    for (int k = 0; k < layers; k++) {
        const int n = k == layers - 1 && layers > 1 ? 3 : 4, turned = k & 1;
        for (int i = 0; i < n; i++) {
            float a = -s / 2 + s * (i + (4 - n) / 2.0f + 0.5f) / 4, w = s / 8 - 0.006f, l = s / 2 - 0.01f - 0.02f * rnd(seed, k * 7 + i);
            unsigned int own = seed + (unsigned int) (k * 7 + i);
            color_t side = ROCKY(color_vary(0x34343c, own, 0.12f)), top = ROCKY(color_vary(0x565660, own, 0.12f));
            // sides that lean in, so that light catches the edges
            float hx = turned ? l : w, hz = turned ? w : l, cx = x + (turned ? 0 : a), cz = z + (turned ? a : 0), y0 = y + h * k, y1 = y0 + h - 0.004f, in = 0.012f;
            vec3 b[4] = { v3(cx - hx, y0, cz - hz), v3(cx + hx, y0, cz - hz), v3(cx + hx, y0, cz + hz), v3(cx - hx, y0, cz + hz) };
            vec3 t[4] = { v3(cx - hx + in, y1, cz - hz + in), v3(cx + hx - in, y1, cz - hz + in), v3(cx + hx - in, y1, cz + hz - in), v3(cx - hx + in, y1, cz + hz - in) };
            for (int q = 0; q < 4; q++) {
                mesh_quad_out(m, b[q], b[(q + 1) & 3], t[(q + 1) & 3], t[q], v3(cx, y0, cz), side);
            }
            mesh_quad_out(m, t[0], t[1], t[2], t[3], v3(cx, y0 - 1, cz), top);
        }
    }
}

/** Fish lying on its side, heading for yaw */
static void fish(mesh *m, float x, float y, float z, float len, float yaw)
{
    int first = m->count;
    enum { N = 8 };
    static const float S[N] = { -0.5f, -0.44f, -0.3f, -0.1f, 0.1f, 0.28f, 0.38f, 0.42f }, R[N] = { 0.01f, 0.055f, 0.1f, 0.115f, 0.09f, 0.045f, 0.028f, 0.02f };
    vec3 p[N];
    float w[N];
    for (int i = 0; i < N; i++) {
        p[i] = v3(0.03f * len * cosf(4 * S[i]), 0.085f * len, S[i] * len);
        w[i] = R[i] * len;
    }
    person_tube(m, p, w, N, 9, 0x24587c);
    vec3 low[N];
    for (int i = 0; i < N; i++) {
        // the pale belly, along the side that points to the front
        low[i] = v3(p[i].x + 0.3f * w[i], p[i].y - 0.05f * w[i], p[i].z);
        w[i] *= 0.79f;
    }
    person_tube(m, low, w, N, 9, 0xb8d0d8);
    vec3 t = p[N - 1];
    for (int k = -1; k <= 1; k += 2) {
        vec3 tip = v3(t.x + 0.12f * len * k, t.y - 0.01f, t.z + 0.12f * len), in = v3(t.x + 0.01f * k, t.y, t.z + 0.05f * len);
        mesh_tri_out(m, v3(t.x, t.y, t.z - 0.03f * len), tip, in, v3(t.x, t.y - 1, t.z), 0x1a4868);
        mesh_tri_out(m, v3(t.x, t.y, t.z - 0.03f * len), tip, in, v3(t.x, t.y + 1, t.z), 0x1a4868);
    }
    mesh_tri_out(m, v3(-0.08f * len, 0.1f * len, -0.12f * len), v3(-0.07f * len, 0.1f * len, 0.06f * len), v3(-0.19f * len, 0.1f * len, 0.04f * len), v3(0, -1, 0), 0x1c4c70);
    int old = mesh_set_detail(m, 1);
    mesh_blob(m, p[1].x, p[1].y + 0.045f * len, p[1].z + 0.01f, 0.014f * len, 0.012f * len, 0.014f * len, 0xe8e8d8);
    mesh_set_detail(m, old);
    settle(m, first, yaw, x, y, z);
}

/** Cut of raw meat: red with a white rim of fat, three-cornered or long */
static void steak(mesh *m, float x, float y, float z, float s, int slim, float yaw)
{
    enum { N = 10 };
    int first = m->count;
    static const float OUT[2][N] = { { 1.0f, 0.9f, 0.72f, 0.62f, 0.74f, 0.95f, 0.8f, 0.62f, 0.66f, 0.86f }, { 1.05f, 0.75f, 0.5f, 0.5f, 0.78f, 1.05f, 0.7f, 0.34f, 0.32f, 0.62f } };
    vec3 top = v3(0, 0.075f, 0);
    for (int i = 0; i < N; i++) {
        int j = (i + 1) % N;
        float a = 2 * PI * i / N, b = 2 * PI * j / N, ra = s * OUT[slim][i], rb = s * OUT[slim][j];
        vec3 p = v3(cosf(a) * ra, 0.004f, sinf(a) * ra), q = v3(cosf(b) * rb, 0.004f, sinf(b) * rb), pt = v3(p.x * 0.94f, 0.05f, p.z * 0.94f), qt = v3(q.x * 0.94f, 0.05f, q.z * 0.94f);
        int fat = i < 5;
        mesh_quad_out(m, p, q, qt, pt, v3(0, 0.02f, 0), fat ? 0xf4e8d8 : 0xb81820);
        vec3 pi = v3(p.x * 0.8f, 0.062f, p.z * 0.8f), qi = v3(q.x * 0.8f, 0.062f, q.z * 0.8f);
        mesh_quad_out(m, pt, qt, qi, pi, v3(0, -1, 0), fat ? 0xf8f0e4 : 0xc42028);
        mesh_tri_out(m, pi, qi, top, v3(0, -1, 0), i & 1 ? 0xe03038 : 0xd42830);
    }
    settle(m, first, yaw, x, y, z);
}

/** Chair with a straight back of two rails, dark red */
static void side_chair(mesh *m, float x, float y, float z, float yaw)
{
    const color_t c = TIMBER(0x6c1c10);
    int first = m->count;
    for (int i = 0; i < 4; i++) {
        float px = i & 1 ? 0.075f : -0.075f, back = i & 2 ? 0 : 1;
        decor_beam(m, v3(px, 0, back ? -0.075f : 0.075f), v3(px, back ? 0.42f : 0.19f, back ? -0.09f : 0.075f), 0.01f, c);
    }
    box(m, -0.09f, 0.18f, -0.09f, 0.09f, 0.205f, 0.09f, TIMBER(0x8c2814));
    decor_board(m, v3(-0.075f, 0.4f, -0.088f), v3(0.075f, 0.4f, -0.088f), 0.012f, 0.05f, c);
    decor_beam(m, v3(0, 0.2f, -0.082f), v3(0, 0.4f, -0.088f), 0.008f, c);
    for (int k = -1; k <= 1; k += 2) {
        decor_beam(m, v3(0.075f * k, 0.08f, -0.075f), v3(0.075f * k, 0.08f, 0.075f), 0.007f, c);
    }
    settle(m, first, yaw, x, y, z);
}

/** Armchair of light wood */
static void arm_chair(mesh *m, float x, float y, float z, float yaw)
{
    const color_t c = TIMBER(0xe08c20), light = TIMBER(0xf4b048);
    int first = m->count;
    for (int i = 0; i < 4; i++) {
        float px = i & 1 ? 0.1f : -0.1f, front = i & 2;
        decor_beam(m, v3(px, 0, front ? 0.09f : -0.09f), v3(px, front ? 0.3f : 0.44f, front ? 0.09f : -0.12f), 0.012f, c);
        if (front) {
            decor_board(m, v3(px, 0.3f, 0.11f), v3(px, 0.32f, -0.11f), 0.03f, 0.018f, light);
        }
    }
    box(m, -0.11f, 0.17f, -0.1f, 0.11f, 0.2f, 0.11f, light);
    decor_board(m, v3(-0.11f, 0.43f, -0.118f), v3(0.11f, 0.43f, -0.118f), 0.016f, 0.05f, light);
    for (int i = -2; i <= 2; i++) {
        decor_beam(m, v3(0.035f * i, 0.2f, -0.1f), v3(0.035f * i, 0.42f, -0.117f), 0.008f, c);
    }
    decor_beam(m, v3(-0.1f, 0.07f, 0.09f), v3(0.1f, 0.07f, 0.09f), 0.008f, c);
    settle(m, first, yaw, x, y, z);
}

/** Folding chair with crossed curved legs and a leather seat */
static void curule(mesh *m, float x, float y, float z, float yaw)
{
    int first = m->count;
    for (int k = -1; k <= 1; k += 2) {
        for (int s = -1; s <= 1; s += 2) {
            const vec3 leg[5] = { v3(0.11f * s, 0, 0.08f * k), v3(0.08f * s, 0.06f, 0.08f * k), v3(0, 0.1f, 0.08f * k), v3(-0.09f * s, 0.16f, 0.08f * k), v3(-0.12f * s, 0.24f, 0.08f * k) };
            const float r[5] = { 0.012f, 0.012f, 0.012f, 0.012f, 0.014f };
            person_tube(m, leg, r, 5, 5, TIMBER(0x9c4c1c));
        }
    }
    vec3 last[2] = { v3(-0.12f, 0.235f, -0.1f), v3(-0.12f, 0.235f, 0.1f) };
    for (int i = 1; i <= 5; i++) {
        float t = i / 5.0f, px = -0.12f + 0.24f * t, py = 0.235f - 0.07f * sinf(PI * t);
        vec3 a = v3(px, py, -0.1f), b = v3(px, py, 0.1f);
        mesh_quad_out(m, last[0], last[1], b, a, v3(0, -9, 0), 0xe08c34);
        mesh_quad_out(m, last[0], last[1], b, a, v3(0, 9, 0), 0xa05c1c);
        last[0] = a;
        last[1] = b;
    }
    settle(m, first, yaw, x, y, z);
}

/** Chest of drawers with a sloping lid */
static void cabinet(mesh *m, float x, float y, float z, float yaw)
{
    const color_t c = TIMBER(0x9c5024), dark = TIMBER(0x58180c);
    int first = m->count;
    box(m, -0.22f, 0.03f, -0.1f, 0.22f, 0.28f, 0.1f, c);
    for (int i = 0; i < 4; i++) {
        float px = i & 1 ? 0.2f : -0.2f, pz = i & 2 ? 0.08f : -0.08f;
        box(m, px - 0.015f, 0, pz - 0.015f, px + 0.015f, 0.03f, pz + 0.015f, dark);
    }
    box(m, -0.235f, 0.28f, -0.115f, 0.235f, 0.3f, 0.115f, TIMBER(0xb0683c));
    mesh_quad_out(m, v3(-0.235f, 0.3f, 0.115f), v3(0.235f, 0.3f, 0.115f), v3(0.215f, 0.345f, -0.06f), v3(-0.215f, 0.345f, -0.06f), v3(0, 0, 0), TIMBER(0xc07c4c));
    mesh_quad_out(m, v3(-0.235f, 0.3f, -0.115f), v3(0.235f, 0.3f, -0.115f), v3(0.215f, 0.345f, -0.06f), v3(-0.215f, 0.345f, -0.06f), v3(0, 0, 0), TIMBER(0xa46034));
    for (int k = -1; k <= 1; k += 2) {
        mesh_tri_out(m, v3(0.235f * k, 0.3f, 0.115f), v3(0.235f * k, 0.3f, -0.115f), v3(0.215f * k, 0.345f, -0.06f), v3(0, 0.3f, 0), c);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 9; i++) {
        float a = -0.2f + 0.137f * (i % 3), b = 0.05f + 0.074f * (i / 3);
        box(m, a, b, 0.09f, a + 0.125f, b + 0.062f, 0.106f, dark);
        mesh_blob(m, a + 0.0625f, b + 0.031f, 0.11f, 0.01f, 0.01f, 0.008f, 0xd8a040);
    }
    mesh_set_detail(m, old);
    settle(m, first, yaw, x, y, z);
}

/** Pot from the potter: 0 round with a neck, 1 tall, 2 open bowl, 3 slim with a point */
static void ware(mesh *m, float x, float y, float z, float s, int kind, color_t c)
{
    static const float R[4][8] = { { 0.4f, 0.85f, 1.0f, 0.9f, 0.5f, 0.3f, 0.3f, 0.45f }, { 0.4f, 0.6f, 0.8f, 0.86f, 0.7f, 0.36f, 0.32f, 0.45f }, { 0.5f, 0.8f, 1.05f, 1.15f, 1.1f, 1.0f, 0.95f, 0.8f },
        { 0.1f, 0.35f, 0.6f, 0.74f, 0.7f, 0.4f, 0.26f, 0.38f } };
    static const float H[4][8] = { { 0, 0.25f, 0.65f, 1.05f, 1.4f, 1.55f, 1.7f, 1.8f }, { 0, 0.4f, 1.0f, 1.5f, 1.95f, 2.25f, 2.45f, 2.55f }, { 0, 0.15f, 0.45f, 0.75f, 0.95f, 0.97f, 0.9f, 0.5f },
        { 0, 0.5f, 1.1f, 1.8f, 2.3f, 2.7f, 2.95f, 3.1f } };
    float r[8], h[8];
    for (int i = 0; i < 8; i++) {
        r[i] = R[kind][i] * s;
        h[i] = H[kind][i] * s;
    }
    shape_lathe(m, x, y, z, r, h, 8, 11, c, 0);
    disc(m, x, y + (kind == 2 ? 0.52f * s : h[7] - 0.012f), z, kind == 2 ? 0.8f * s : r[7] * 0.9f, 10, kind == 2 ? color_scale(c, 0.6f) : 0x3a2c24);
    if (kind == 1) {
        int old = mesh_set_detail(m, 1);
        for (int k = -1; k <= 1; k += 2) {
            const vec3 ear[4] = { v3(x + 0.34f * s * k, y + 2.35f * s, z), v3(x + 0.75f * s * k, y + 2.3f * s, z), v3(x + 0.85f * s * k, y + 1.95f * s, z), v3(x + 0.7f * s * k, y + 1.75f * s, z) };
            const float w[4] = { 0.07f * s, 0.08f * s, 0.08f * s, 0.07f * s };
            person_tube(m, ear, w, 4, 5, c);
        }
        mesh_set_detail(m, old);
    }
}

/** One load of a resource round (x, z); index: which of the four loads of a platform it is (0 to 3) */
static void load(mesh *m, resource_type resource, int index, float x, float y, float z, unsigned int seed)
{
    static const color_t CLAYS[3] = { 0xd86858, 0xb4c8a8, 0x98a8ac };
    switch (resource) {
        case RESOURCE_WHEAT:
            // sacks across each other
            pillow(m, x - 0.1f, y, z, 0.23f, 0.37f, 0.14f, 0.08f, color_vary(0xdca850, seed, 0.03f));
            pillow(m, x + 0.1f, y, z + 0.01f, 0.23f, 0.37f, 0.14f, -0.06f, color_vary(0xd49c44, seed + 1, 0.03f));
            pillow(m, x + 0.01f, y + 0.1f, z - 0.01f, 0.24f, 0.38f, 0.14f, index & 1 ? EAST + 0.1f : 0.12f, color_vary(0xe4b45c, seed + 2, 0.03f));
            break;
        case RESOURCE_VEGETABLES: {
            // a wide basket of yellow pods
            wicker(m, x, y, z, 0.13f, 0.195f, 0.13f, color_vary(0x8c5828, seed, 0.05f));
            disc(m, x, y + 0.11f, z, 0.175f, 12, 0x8a7008);
            int old = mesh_set_detail(m, 1);
            for (int i = 0; i < 44; i++) {
                float a = 2.39996f * i, d = 0.145f * sqrtf((i + 0.5f) / 44), t = 6.283f * rnd(seed, i + 60), l = 0.05f, h = y + 0.125f + 0.045f * (1 - d / 0.16f) * (0.5f + 0.5f * rnd(seed, i + 90));
                float px = x + cosf(a) * d, pz = z + sinf(a) * d;
                const vec3 pod[3] = { v3(px - cosf(t) * l, h, pz - sinf(t) * l), v3(px, h + 0.018f, pz), v3(px + cosf(t) * l, h + 0.006f, pz + sinf(t) * l) };
                const float w[3] = { 0.006f, 0.014f, 0.005f };
                person_tube(m, pod, w, 3, 5, color_mix(0xe8d010, 0xb89c10, rnd(seed, i + 120)));
            }
            mesh_set_detail(m, old);
            break;
        }
        case RESOURCE_FRUIT:
            if (index == 3) {
                stand(m, x, y, z, 0.32f, 0.12f, 0x8a4c24);
                y += 0.12f;
            }
            wicker(m, x, y, z, 0.105f, 0.15f, 0.22f, color_vary(0x8a5424, seed, 0.05f));
            balls(m, x, y + 0.2f, z, 0.14f, 0.055f, 0.024f, 38, 0xd01c24, 0xf04838, seed);
            break;
        case RESOURCE_OLIVES:
            if (index == 3) {
                stand(m, x, y, z, 0.36f, 0.14f, 0xb4602c);
                y += 0.14f;
            }
            wicker(m, x, y, z, 0.1f, 0.155f, 0.17f, color_vary(0xe09858, seed, 0.03f));
            balls(m, x, y + 0.16f, z, 0.14f, 0.1f, 0.016f, 60, 0x4c5c10, 0x8c9a30, seed);
            break;
        case RESOURCE_VINES: {
            const float back = index == 1, r = back || index == 3 ? 0.14f : 0.185f;
            const color_t grape = index == 0 || index == 2 ? 0x8c68c8 : 0x8c4c94;
            if (back) {
                stand(m, x, y, z, 0.36f, 0.15f, 0xa85c30);
                y += 0.15f;
            }
            wicker(m, x, y, z, r * 0.66f, r, 0.13f, color_vary(0x7c6434, seed, 0.05f));
            balls(m, x, y + 0.12f, z, r * 0.88f, 0.055f, 0.02f, 56, color_scale(grape, 0.65f), color_mix(grape, 0xf0d8ff, 0.3f), seed);
            int old = mesh_set_detail(m, 1);
            for (int i = 0; i < 2 && !back; i++) {
                // a bunch beside it with a leaf
                float a = index * 1.6f + 0.6f + 1.5f * i, px = x + cosf(a) * (r + 0.05f), pz = z + sinf(a) * (r + 0.05f);
                for (int k = 0; k < 9; k++) {
                    mesh_blob(m, px + 0.017f * (k % 3 - 1) + 0.006f * (k / 3), y + 0.014f + 0.012f * (k == 4), pz + 0.017f * (k / 3 - 1), 0.015f, 0.015f, 0.015f, color_vary(0x7048a0, seed + (unsigned int) k, 0.1f));
                }
                leaves(m, px + 0.03f, y + 0.03f, pz - 0.03f, 0.03f, 0.02f, 4, seed + (unsigned int) i);
            }
            mesh_set_detail(m, old);
            break;
        }
        case RESOURCE_MEAT:
            if (resource_image_offset(RESOURCE_MEAT, RESOURCE_IMAGE_STORAGE)) {
                fish(m, x, y, z, 0.6f, DIAGONAL * (index == 2 ? -2.6f : (index == 3 ? -2.2f : -1.0f - 0.25f * index)));
            } else {
                steak(m, x, y, z, 0.17f, index & 1, 0.7f + 1.3f * index);
                steak(m, x + 0.1f, y + (index & 1 ? 0 : 0.05f), z - 0.08f, 0.12f, !(index & 1), 2.4f + index);
            }
            break;
        case RESOURCE_WINE: {
            const color_t violet = 0x8858a8, red = 0x9c3c44, blue = 0x3c9cac;
            static const float FLASKS[4][5][3] = { { { 0.16f, -0.12f, 0 }, { 0.17f, 0.1f, 1 }, { 0.06f, 0.18f, 1 }, { 0, 0, 2 }, { 0, 0, 2 } }, { { 0.17f, 0.02f, 0 }, { 0.12f, 0.17f, 0 }, { -0.03f, 0.18f, 0 }, { 0.2f, 0.18f, 1 }, { 0, 0, 2 } },
                { { 0.15f, -0.08f, 0 }, { 0.17f, 0.08f, 1 }, { 0.1f, 0.18f, 1 }, { 0.05f, -0.18f, 0 }, { 0, 0, 2 } }, { { 0, 0, 0 }, { -0.14f, -0.1f, 0 }, { 0.12f, -0.12f, 1 }, { -0.12f, 0.1f, 1 }, { 0.12f, 0.1f, 1 } } };
            if (index == 0) {
                keg(m, x - 0.06f, y, z - 0.03f, 0.125f, 0.3f, 1, 0.5f);
            } else if (index < 3) {
                keg(m, x - 0.06f, y, z - 0.05f, 0.115f, 0.31f, 0, 0);
            }
            for (int i = 0; i < 5; i++) {
                const float *f = FLASKS[index & 3][i];
                if (f[2] < 1) {
                    flask(m, x + f[0], y, z + f[1], 0.062f, 0.2f, color_vary(violet, seed + (unsigned int) i, 0.06f), 0);
                } else if (f[2] < 2) {
                    flask(m, x + f[0], y, z + f[1], 0.045f, 0.13f, red, blue);
                }
            }
            break;
        }
        case RESOURCE_OIL: {
            // a great round jar
            static const float R[] = { 0.07f, 0.15f, 0.19f, 0.185f, 0.14f, 0.075f, 0.062f, 0.075f, 0.07f, 0.045f }, H[] = { 0, 0.035f, 0.11f, 0.19f, 0.27f, 0.32f, 0.345f, 0.36f, 0.375f, 0.36f };
            shape_lathe(m, x, y, z, R, H, 10, 16, color_vary(0x9c9c64, seed, 0.03f), 0);
            disc(m, x, y + 0.365f, z, 0.055f, 10, 0x2c2c14);
            if (index & 1) {
                flask(m, x + 0.17f, y, z + 0.17f, 0.026f, 0.1f, 0xd0dcdc, 0);
            }
            break;
        }
        case RESOURCE_IRON:
            ingots(m, x, y, z, index == 3 ? 4 : 3, seed);
            break;
        case RESOURCE_TIMBER:
            beams(m, x, y, z, 0.4f, 0.42f, 5, 4, index == 2 ? EAST : 0, 0xdc8c3c, seed);
            break;
        case RESOURCE_CLAY: {
            if (index == 1) {
                // a shelf on two boards, laden above and below
                box(m, x - 0.2f, y, z - 0.18f, x - 0.17f, y + 0.24f, z + 0.18f, TIMBER(0x7a4a24));
                box(m, x + 0.17f, y, z - 0.18f, x + 0.2f, y + 0.24f, z + 0.18f, TIMBER(0x7a4a24));
                box(m, x - 0.23f, y + 0.24f, z - 0.21f, x + 0.23f, y + 0.265f, z + 0.21f, BOARDS(0x787864));
            }
            for (int i = 0; i < 9; i++) {
                float px = x - 0.13f + 0.13f * (i % 3), pz = z - 0.13f + 0.13f * (i / 3);
                int upright = index == 2 ? i % 3 != 2 : (index == 1 ? i < 3 : i == 2);
                color_t c = SANDY(color_vary(CLAYS[(i * 2 + i / 3 + index) % 3], seed + (unsigned int) i, 0.04f));
                roll(m, px, y, pz, 0.045f, 0.115f, upright && index != 1, index & 1 ? 0.15f : EAST - 0.1f, c);
                if (index == 1) {
                    roll(m, px, y + 0.265f, pz, 0.045f, 0.12f, i == 0 || i == 1, 0.3f * (i % 2), SANDY(color_vary(CLAYS[(i + 1) % 3], seed + (unsigned int) i, 0.04f)));
                }
            }
            break;
        }
        case RESOURCE_MARBLE:
            slabs(m, x, y, z, 0.4f, index == 3 ? 0.36f : 0.4f, index == 3 ? 3 : 4, index >= 2, seed);
            break;
        case RESOURCE_WEAPONS:
            if (index < 2) {
                for (int i = 0; i < 3; i++) {
                    float back = 0.1f - 0.07f * i;
                    scutum(m, x + back * 0.7071f, y + 0.012f * i, z + back * 0.7071f, 0.3f, 0.42f, DIAGONAL + (index ? -0.1f : 0.1f), 0);
                }
            } else {
                scutum(m, x, y, z, 0.27f, 0.4f, index == 2 ? 0.25f : EAST + 0.2f, 1);
                scutum(m, x + 0.02f, y + 0.05f, z + 0.03f, 0.27f, 0.4f, index == 2 ? 0.15f : EAST + 0.1f, 1);
            }
            break;
        case RESOURCE_FURNITURE:
            if (index == 0) {
                side_chair(m, x, y, z, 0.5f);
            } else if (index == 1) {
                cabinet(m, x + 0.02f, y, z - 0.02f, 0.12f);
            } else if (index == 2) {
                arm_chair(m, x, y, z, EAST - 0.4f);
            } else {
                curule(m, x - 0.08f, y, z + 0.02f, 0.3f);
                for (int i = 0; i < 4; i++) {
                    // a stool with bowed legs
                    float a = DIAGONAL + EAST * i;
                    const vec3 leg[3] = { v3(x + 0.13f + 0.055f * cosf(a), y, z - 0.12f + 0.055f * sinf(a)), v3(x + 0.13f + 0.065f * cosf(a), y + 0.05f, z - 0.12f + 0.065f * sinf(a)), v3(x + 0.13f + 0.04f * cosf(a), y + 0.1f, z - 0.12f + 0.04f * sinf(a)) };
                    const float w[3] = { 0.009f, 0.011f, 0.011f };
                    person_tube(m, leg, w, 3, 5, TIMBER(0x6c1c10));
                }
                mesh_cylinder(m, x + 0.13f, z - 0.12f, 0.065f, y + 0.095f, y + 0.12f, 10, TIMBER(0x6c1c10), TIMBER(0x8c2c18));
            }
            break;
        case RESOURCE_POTTERY:
        default: {
            static const color_t WARES[4] = { 0xe4cc90, 0xd4d4cc, 0xf0dcb8, 0xd86c64 };
            static const float POTS[4][6][4] = { { { -0.02f, -0.1f, 1, 1 }, { -0.1f, 0.06f, 0, 0 }, { 0.06f, 0.1f, 2, 2 }, { 0.15f, -0.07f, 0, 0 }, { -0.16f, -0.14f, 0, 2 }, { 0.16f, 0.1f, 0, 0 } },
                { { -0.08f, -0.08f, 3, 0 }, { 0.09f, -0.07f, 0, 2 }, { 0.08f, 0.09f, 2, 3 }, { -0.09f, 0.09f, 0, 2 }, { 0, 0, -1, 0 }, { 0, 0, -1, 0 } },
                { { 0.02f, -0.12f, 1, 1 }, { -0.12f, -0.04f, 0, 0 }, { -0.1f, 0.13f, 2, 1 }, { 0.04f, 0.07f, 0, 3 }, { 0.15f, 0.02f, 0, 3 }, { 0.16f, 0.15f, 0, 2 } },
                { { -0.13f, -0.12f, 1, 2 }, { 0.02f, -0.1f, 0, 0 }, { 0.15f, -0.08f, 2, 2 }, { -0.12f, 0.09f, 0, 2 }, { 0.02f, 0.1f, 3, 3 }, { 0.15f, 0.11f, 0, 0 } } };
            if (index == 1) {
                stand(m, x, y, z, 0.38f, 0.16f, 0x84501c);
                y += 0.16f;
            }
            for (int i = 0; i < 6; i++) {
                const float *p = POTS[index & 3][i];
                if (p[2] >= 0) {
                    ware(m, x + p[0], y, z + p[1], p[2] == 1 ? 0.075f : 0.066f, (int) p[2], color_vary(WARES[(int) p[3]], seed + (unsigned int) i, 0.03f));
                }
            }
            break;
        }
    }
}

void models_goods(mesh *m, int resource, float x, float y, float z, unsigned int seed)
{
    load(m, (resource_type) resource, resource == RESOURCE_IRON ? 0 : (int) (seed & 2), x, y, z, seed);
}

void models_warehouse_space(mesh *m, int resource, int loads, unsigned int seed)
{
    // where the loads stand on the platform, in the order in which the game's pictures add them
    static const float AT[RESOURCE_POTTERY + 1][4][2] = {
        [RESOURCE_WHEAT] = { { 0.3f, 0.28f }, { 0.72f, 0.28f }, { 0.28f, 0.72f }, { 0.71f, 0.71f } },
        [RESOURCE_VEGETABLES] = { { 0.7f, 0.7f }, { 0.28f, 0.7f }, { 0.72f, 0.28f }, { 0.28f, 0.28f } },
        [RESOURCE_FRUIT] = { { 0.7f, 0.7f }, { 0.28f, 0.7f }, { 0.28f, 0.28f }, { 0.72f, 0.28f } },
        [RESOURCE_OLIVES] = { { 0.7f, 0.7f }, { 0.28f, 0.7f }, { 0.72f, 0.28f }, { 0.28f, 0.28f } },
        [RESOURCE_VINES] = { { 0.72f, 0.28f }, { 0.28f, 0.28f }, { 0.28f, 0.7f }, { 0.7f, 0.7f } },
        [RESOURCE_MEAT] = { { 0.66f, 0.7f }, { 0.74f, 0.28f }, { 0.26f, 0.7f }, { 0.28f, 0.27f } },
        [RESOURCE_WINE] = { { 0.72f, 0.28f }, { 0.28f, 0.27f }, { 0.27f, 0.72f }, { 0.71f, 0.71f } },
        [RESOURCE_OIL] = { { 0.7f, 0.7f }, { 0.28f, 0.7f }, { 0.72f, 0.28f }, { 0.28f, 0.28f } },
        [RESOURCE_IRON] = { { 0.72f, 0.72f }, { 0.72f, 0.28f }, { 0.28f, 0.72f }, { 0.28f, 0.28f } },
        [RESOURCE_TIMBER] = { { 0.28f, 0.73f }, { 0.28f, 0.29f }, { 0.73f, 0.28f }, { 0.73f, 0.73f } },
        [RESOURCE_CLAY] = { { 0.72f, 0.28f }, { 0.28f, 0.28f }, { 0.28f, 0.71f }, { 0.71f, 0.71f } },
        [RESOURCE_MARBLE] = { { 0.72f, 0.28f }, { 0.31f, 0.28f }, { 0.28f, 0.72f }, { 0.72f, 0.72f } },
        [RESOURCE_WEAPONS] = { { 0.72f, 0.29f }, { 0.29f, 0.27f }, { 0.26f, 0.72f }, { 0.71f, 0.73f } },
        [RESOURCE_FURNITURE] = { { 0.76f, 0.26f }, { 0.33f, 0.2f }, { 0.26f, 0.7f }, { 0.68f, 0.69f } },
        [RESOURCE_POTTERY] = { { 0.72f, 0.28f }, { 0.28f, 0.28f }, { 0.27f, 0.72f }, { 0.71f, 0.71f } } };
    const float lo = 0.02f, hi = 0.98f, top = PLATFORM;
    const color_t frame = TIMBER(color_vary(0x786454, seed, 0.05f)), pale = TIMBER(0xb4a894);
    // a dark space under boards, open between posts with crossed braces
    box(m, lo + 0.05f, 0, lo + 0.05f, hi - 0.05f, top - 0.03f, hi - 0.05f, 0x1c1814);
    box(m, lo, 0, lo, hi, 0.018f, hi, pale);
    for (int i = 0; i < 14; i++) {
        float x0 = lo + (hi - lo) * i / 14, x1 = lo + (hi - lo) * (i + 1) / 14, up = 0.006f * rnd(seed, i);
        mesh_box(m, lo, top - 0.03f, x0 + 0.004f, hi, top - 0.006f + up, x1 - 0.004f, frame, TIMBER(color_vary(i % 3 ? 0xa89080 : 0xc0a48c, seed + (unsigned int) i, 0.09f)));
    }
    box(m, lo + 0.01f, top - 0.04f, lo + 0.01f, hi - 0.01f, top - 0.015f, hi - 0.01f, 0x3c3028);
    for (int side = 0; side < 4; side++) {
        int first = m->count;
        const float half = (hi - lo) / 2;
        for (int i = 0; i < 5; i++) {
            float s = -half + 0.016f + (2 * half - 0.032f) * i / 4;
            box(m, s - 0.014f, 0, half - 0.03f, s + 0.014f, top - 0.03f, half, frame);
        }
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 4; i++) {
            float a = -half + 0.03f + (2 * half - 0.06f) * i / 4, b = a + (2 * half - 0.06f) / 4;
            decor_beam(m, v3(a, 0.02f, half - 0.012f), v3(b, top - 0.045f, half - 0.012f), 0.009f, TIMBER(0x8c7868));
            decor_beam(m, v3(b, 0.02f, half - 0.02f), v3(a, top - 0.045f, half - 0.02f), 0.009f, TIMBER(0x6c5848));
        }
        mesh_set_detail(m, old);
        settle(m, first, EAST * side, 0.5f, 0, 0.5f);
    }
    if (resource <= 0 || resource > RESOURCE_POTTERY) {
        return;
    }
    for (int i = 0; i < loads && i < 4; i++) {
        load(m, (resource_type) resource, i, AT[resource][i][0], top + 0.002f, AT[resource][i][1], seed * 13u + (unsigned int) (i * 40));
    }
}

/** Side of the warehouse's tower round the origin, looking to +z: a wall with a great arch between two piers and a gable */
static void tower_side(mesh *m, float hw, float eave, float ridge, float spring, color_t stone)
{
    enum { N = 10 };
    const float in = hw - 0.14f, t = 0.13f, rise = 0.2f;
    const color_t shade = color_scale(stone, 0.72f);
    for (int k = 0; k < 2; k++) {
        float z = k ? hw - t : hw;
        vec3 far = v3(0, 0.6f, k ? 9 : -9);
        for (int i = 0; i < N; i++) {
            float u0 = -1 + 2.0f * i / N, u1 = -1 + 2.0f * (i + 1) / N, y0 = spring + rise * sqrtf(1 - u0 * u0), y1 = spring + rise * sqrtf(1 - u1 * u1);
            float x0 = u0 * in, x1 = u1 * in, r0 = eave + (ridge - eave) * (1 - fabsf(x0) / hw), r1 = eave + (ridge - eave) * (1 - fabsf(x1) / hw);
            mesh_quad_out(m, v3(x0, y0, z), v3(x1, y1, z), v3(x1, r1, z), v3(x0, r0, z), far, k ? shade : stone);
            if (!k) {
                mesh_quad_out(m, v3(x0, y0, z), v3(x1, y1, z), v3(x1, y1, z - t), v3(x0, y0, z - t), v3(0, 9, z), shade);
            }
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        mesh_quad_out(m, v3(s * in, 0.04f, hw), v3(s * hw, 0.04f, hw), v3(s * hw, eave, hw), v3(s * in, eave + (ridge - eave) * (1 - in / hw), hw), v3(0, 0.5f, -9), stone);
    }
    int old = mesh_set_detail(m, 1);
    // the round vent and a lighter moulding along the arch
    enum { M = 10 };
    const float vy = eave + 0.1f;
    for (int i = 0; i < M; i++) {
        float a = 2 * PI * i / M, b = 2 * PI * (i + 1) / M;
        mesh_tri_out(m, v3(0, vy, hw + 0.003f), v3(0.045f * cosf(a), vy + 0.045f * sinf(a), hw + 0.003f), v3(0.045f * cosf(b), vy + 0.045f * sinf(b), hw + 0.003f), v3(0, vy, -9), 0x141210);
        mesh_quad_out(m, v3(0.045f * cosf(a), vy + 0.045f * sinf(a), hw + 0.004f), v3(0.045f * cosf(b), vy + 0.045f * sinf(b), hw + 0.004f), v3(0.065f * cosf(b), vy + 0.065f * sinf(b), hw + 0.004f),
            v3(0.065f * cosf(a), vy + 0.065f * sinf(a), hw + 0.004f), v3(0, vy, -9), color_scale(stone, 1.12f));
    }
    for (int i = 0; i < N; i++) {
        float u0 = -1 + 2.0f * i / N, u1 = -1 + 2.0f * (i + 1) / N;
        decor_beam(m, v3(u0 * in, spring + rise * sqrtf(1 - u0 * u0) + 0.012f, hw), v3(u1 * in, spring + rise * sqrtf(1 - u1 * u1) + 0.012f, hw), 0.012f, color_scale(stone, 1.1f));
    }
    mesh_set_detail(m, old);
}

void models_warehouse(mesh *m, unsigned int seed)
{
    const color_t stone = ROCKY(color_vary(0xb8c0a4, seed, 0.02f)), tiles = TILED(color_vary(0xc85c30, seed + 1, 0.04f));
    const float hw = 0.46f, eave = 1.03f, ridge = 1.36f, spring = 0.78f;
    // a floor of dark slabs
    box(m, 0.01f, 0, 0.01f, 0.99f, 0.03f, 0.99f, 0x34341f);
    for (int i = 0; i < 25; i++) {
        float x = 0.02f + 0.192f * (i % 5), z = 0.02f + 0.192f * (i / 5);
        box(m, x + 0.004f, 0, z + 0.004f, x + 0.188f, 0.036f + 0.006f * rnd(seed, i), z + 0.188f, ROCKY(color_vary(0x5c5c40, seed + (unsigned int) i, 0.14f)));
    }
    for (int side = 0; side < 4; side++) {
        int first = m->count;
        tower_side(m, hw, eave, ridge, spring, stone);
        // the inner sides of the pier at this corner
        for (int k = 0; k < 2; k++) {
            float a = hw - 0.14f, z = hw - 0.13f;
            mesh_quad_out(m, v3(a, 0.04f, z), k ? v3(hw, 0.04f, z) : v3(a, 0.04f, hw), k ? v3(hw, eave, z) : v3(a, spring + 0.02f, hw), k ? v3(a, eave, z) : v3(a, spring + 0.02f, z),
                v3(hw - 0.06f, 0.5f, hw - 0.06f), color_scale(stone, 0.7f));
            mesh_quad_out(m, v3(-a, 0.04f, z), v3(-a, 0.04f, hw), v3(-a, spring + 0.02f, hw), v3(-a, spring + 0.02f, z), v3(-hw, 0.5f, hw), color_scale(stone, 0.7f));
        }
        box(m, hw - 0.155f, 0.03f, hw - 0.155f, hw + 0.012f, 0.1f, hw + 0.012f, stone);
        int plain = mesh_set_detail(m, 1);
        for (int i = 0; i < 44; i++) {
            // the plaster is old: lichen, pale spots and dark holes
            unsigned int own = seed + (unsigned int) (side * 50 + i);
            const color_t spot = i % 3 == 0 ? 0x88926e : (i % 3 == 1 ? 0xc8ccb0 : 0x9ca684);
            const float s = i & 1 ? 1 : -1, y = 0.12f + 0.86f * rnd(own, 1), w = 0.006f + 0.016f * rnd(own, 2), h = 0.005f + 0.012f * rnd(own, 3), x = s * (hw - 0.02f - w - (0.1f - 2 * w > 0 ? 0.1f - 2 * w : 0) * rnd(own, 4)), z = hw + 0.0015f + 0.0002f * i;
            vec3 p[6];
            for (int k = 0; k < 6; k++) {
                float a = 2 * PI * k / 6, r = 0.7f + 0.5f * rnd(own, 5 + k);
                p[k] = v3(x + w * r * cosf(a), y + h * r * sinf(a), z);
            }
            for (int k = 1; k < 5; k++) {
                mesh_tri_out(m, p[0], p[k], p[k + 1], v3(x, y, -9), ROCKY(spot));
            }
        }
        mesh_set_detail(m, plain);
        // the roof over this side: two slopes that meet the next ones in a valley, bent up over a thick edge
        const float o = 0.06f, slope = (ridge - eave) / hw, ey = eave + 0.03f - slope * 0.03f, e = hw + 0.03f, front = hw + o, mid = ridge + 0.03f;
        for (int s = -1; s <= 1; s += 2) {
            vec3 in = v3(0, -9, hw);
            mesh_tri_out(m, v3(0, mid, 0), v3(0, mid, front), v3(s * e, ey, e), in, tiles);
            mesh_tri_out(m, v3(0, mid, front), v3(s * e, ey, e), v3(s * e, ey, front), in, tiles);
            mesh_quad_out(m, v3(0, mid, front), v3(s * e, ey, front), v3(s * e, ey - 0.03f, front), v3(0, mid - 0.03f, front), v3(0, 0.5f, 0), color_scale(tiles, 0.6f));
            mesh_quad_out(m, v3(0, mid - 0.03f, 0.1f), v3(0, mid - 0.03f, front), v3(s * e, ey - 0.03f, front), v3(s * e, ey - 0.03f, 0.1f), v3(0, 9, 0.2f), TIMBER(0x7a4c28));
            int old = mesh_set_detail(m, 1);
            for (int i = 0; i < 8; i++) {
                // ribs of round tiles run down the slopes
                float z = 0.05f + (front - 0.06f) * i / 7, low = z < e ? z : e;
                decor_beam(m, v3(0, mid + 0.004f, z), v3(s * low, mid + 0.004f - (mid - ey) * low / e, z), 0.0085f, color_scale(tiles, i & 1 ? 1.08f : 0.86f));
            }
            mesh_set_detail(m, old);
        }
        decor_beam(m, v3(0, mid + 0.01f, 0), v3(0, mid + 0.01f, front), 0.018f, color_scale(tiles, 0.8f));
        // a tie beam and rafters under the roof
        decor_beam(m, v3(-hw + 0.1f, eave - 0.06f, 0.16f), v3(hw - 0.1f, eave - 0.06f, 0.16f), 0.018f, TIMBER(0x9c6430));
        decor_beam(m, v3(-0.3f, eave - 0.06f, 0.16f), v3(0, ridge - 0.08f, 0.16f), 0.014f, TIMBER(0x8a5628));
        decor_beam(m, v3(0.3f, eave - 0.06f, 0.16f), v3(0, ridge - 0.08f, 0.16f), 0.014f, TIMBER(0x8a5628));
        settle(m, first, EAST * side, 0.5f, 0, 0.5f);
    }
    // tubs of red wood at the two side corners
    tub(m, 0.2f, 0.036f, 0.8f, 0.062f, 0.072f, 0.12f, 0.1f, 10, 0x9c2c10, seed + 3);
    tub(m, 0.2f, 0.16f, 0.8f, 0.055f, 0.064f, 0.09f, 0.07f, 10, 0x7c200c, seed + 4);
    tub(m, 0.8f, 0.036f, 0.2f, 0.062f, 0.07f, 0.11f, 0.09f, 10, 0x9c2c10, seed + 5);
    tub(m, 0.68f, 0.036f, 0.3f, 0.045f, 0.052f, 0.09f, 0.07f, 9, 0x7c200c, seed + 6);
}

// ---------------------------------------------------------------------------------------------
// Reservoir

static vec3 on_ring(float r, float a, float y)
{
    return v3(1.5f + r * cosf(a), y, 1.5f + r * sinf(a));
}

/** Courses of rough stones on a round wall from the angle a0 to a1; inward: seen from the middle */
static void round_courses(mesh *m, float r, float a0, float a1, float y0, float y1, int rows, float stone, int inward, color_t c, float dark, unsigned int seed)
{
    const int back = (int) ((a1 - a0) * 6) + 2;
    vec3 mid = v3(1.5f, (y0 + y1) / 2, 1.5f);
    for (int i = 0; i < back; i++) {
        // mortar behind the stones
        float b0 = a0 + (a1 - a0) * i / back, b1 = a0 + (a1 - a0) * (i + 1) / back;
        vec3 away = inward ? on_ring(9, (b0 + b1) / 2, mid.y) : mid;
        mesh_quad_out(m, on_ring(r, b0, y0), on_ring(r, b1, y0), on_ring(r, b1, y1), on_ring(r, b0, y1), away, ROCKY(color_scale(c, 0.5f * dark)));
    }
    for (int row = 0; row < rows; row++) {
        float a = a0, h = (y1 - y0) / rows, tone = 1 - (1 - dark) * (rows - 1 - row) / rows;
        for (int i = 0; a < a1 - 0.01f; i++) {
            unsigned int own = seed + (unsigned int) (row * 97 + i);
            float w = stone * (0.7f + 0.7f * rnd(own, 1)) / r, d = (0.01f + 0.018f * rnd(own, 2)) * (inward ? -1 : 1), e = 0.007f / r;
            w = a + w > a1 - stone * 0.4f / r ? a1 - a : w;
            float ya = y0 + h * row + 0.004f + 0.01f * rnd(own, 3), yb = y0 + h * (row + 1) - 0.004f - 0.008f * rnd(own, 4);
            color_t k = ROCKY(color_scale(color_vary(c, own, 0.16f), tone));
            vec3 p[4] = { on_ring(r + d, a + e, ya), on_ring(r + d, a + w - e, ya), on_ring(r + d, a + w - e, yb), on_ring(r + d, a + e, yb) };
            vec3 away = inward ? on_ring(9, a + w / 2, mid.y) : mid;
            mesh_quad_out(m, p[0], p[1], p[2], p[3], away, k);
            mesh_quad_out(m, p[3], p[2], on_ring(r, a + w - e, yb), on_ring(r, a + e, yb), v3(1.5f, y0 - 9, 1.5f), color_scale(k, 1.08f));
            a += w;
        }
    }
}

/** Ring of blocks lying side by side: r0 to r1, y0 to y1 */
static void ring_stones(mesh *m, float r0, float r1, float y0, float y1, int count, color_t c, float vary, unsigned int seed)
{
    for (int i = 0; i < count; i++) {
        float a = 2 * PI * i / count, b = 2 * PI * (i + 1) / count, up = 0.008f * rnd(seed, i), out = 0.012f * rnd(seed, i + 100), gap = 0.004f / r1;
        color_t k = ROCKY(color_vary(c, seed + (unsigned int) i, vary));
        vec3 low[2] = { on_ring(r1 + out, a + gap, y0), on_ring(r1 + out, b - gap, y0) }, top[4] = { on_ring(r1 + out, a + gap, y1 + up), on_ring(r1 + out, b - gap, y1 + up), on_ring(r0, b - gap, y1 + up), on_ring(r0, a + gap, y1 + up) };
        vec3 mid = v3(1.5f, y0, 1.5f);
        color_t mortar = ROCKY(color_scale(c, 0.5f));
        mesh_quad_out(m, on_ring(r1 - 0.012f, a, y0), on_ring(r1 - 0.012f, b, y0), on_ring(r1 - 0.012f, b, y1 - 0.008f), on_ring(r1 - 0.012f, a, y1 - 0.008f), mid, mortar);
        mesh_quad_out(m, on_ring(r1 - 0.012f, a, y1 - 0.008f), on_ring(r1 - 0.012f, b, y1 - 0.008f), on_ring(r0 + 0.012f, b, y1 - 0.008f), on_ring(r0 + 0.012f, a, y1 - 0.008f), v3(1.5f, -9, 1.5f), mortar);
        mesh_quad_out(m, on_ring(r0 + 0.012f, a, y0), on_ring(r0 + 0.012f, b, y0), on_ring(r0 + 0.012f, b, y1 - 0.008f), on_ring(r0 + 0.012f, a, y1 - 0.008f), on_ring(9, (a + b) / 2, y0), mortar);
        mesh_quad_out(m, low[0], low[1], top[1], top[0], mid, color_scale(k, 0.9f));
        mesh_quad_out(m, top[0], top[1], top[2], top[3], v3(1.5f, -9, 1.5f), k);
        mesh_quad_out(m, on_ring(r0, a + gap, y0), on_ring(r0, b - gap, y0), top[2], top[3], on_ring(9, (a + b) / 2, y0), color_scale(k, 0.8f));
    }
}

void models_reservoir(mesh *m, unsigned int seed)
{
    const color_t pale = color_vary(0xe4d898, seed, 0.02f), stone = color_vary(0xb0a478, seed + 1, 0.02f), dim = color_scale(stone, 0.72f);
    const float foot = 0.13f, ledge = 0.96f, rim = MODEL_RESERVOIR_RIM, inner = 1.5f - MODEL_RESERVOIR_INLET + 0.03f, wall = 1.18f, face = 1.36f, spring = 0.5f;
    mesh_flat(m, 0.01f, 0.01f, 2.99f, 2.99f, 0.004f, TURFED(color_vary(0x5c7c28, seed + 2, 0.03f)));
    // the foot: two rings of stones, and the floor of the gallery behind the arches
    ring_stones(m, 1.2f, 1.47f, 0, 0.07f, 44, dim, 0.14f, seed + 3);
    ring_stones(m, 1.1f, 1.43f, 0.07f, foot, 38, stone, 0.12f, seed + 4);
    // the well's wall as seen under the arches and above the gallery
    round_courses(m, wall, 0, 2 * PI, foot, rim - 0.1f, 11, 0.16f, 0, stone, 0.75f, seed + 5);
    // three arches in each quarter, stones round their openings, on round piers with square heads
    const float span = 0.43f, half = 0.165f;
    for (int q = 0; q < 4; q++) {
        for (int k = 0; k < 3; k++) {
            enum { N = 8 };
            const float middle = PI / 4 + PI / 2 * q + span * (k - 1), rise = 0.225f;
            for (int i = 0; i < N; i++) {
                float u0 = -1 + 2.0f * i / N, u1 = -1 + 2.0f * (i + 1) / N, y0 = spring + rise * sqrtf(1 - u0 * u0), y1 = spring + rise * sqrtf(1 - u1 * u1), a = middle + u0 * half, b = middle + u1 * half;
                vec3 mid = v3(1.5f, 0.6f, 1.5f);
                color_t c = MASONRY(color_scale(pale, 0.82f));
                mesh_quad_out(m, on_ring(face, a, y0), on_ring(face, b, y1), on_ring(face, b, ledge - 0.08f), on_ring(face, a, ledge - 0.08f), mid, c);
                mesh_quad_out(m, on_ring(face, a, y0), on_ring(face, b, y1), on_ring(wall, b, y1), on_ring(wall, a, y0), v3(1.5f + cosf(middle) * face, 9, 1.5f + sinf(middle) * face), color_scale(dim, 0.7f));
                // the stones of the arch, one by one
                float t0 = 0.05f, d = face + 0.012f + 0.006f * (i & 1);
                float lift0 = t0 * sqrtf(1 - u0 * u0 * 0.8f) + 0.012f, lift1 = t0 * sqrtf(1 - u1 * u1 * 0.8f) + 0.012f, e = 0.006f;
                mesh_quad_out(m, on_ring(d, a + e, y0), on_ring(d, b - e, y1), on_ring(d, b - e + u1 * 0.02f, y1 + lift1), on_ring(d, a + e + u0 * 0.02f, y0 + lift0), mid, ROCKY(color_vary(pale, seed + (unsigned int) (i + k * 8 + q * 24), 0.08f)));
            }
            // solid wall at both sides of the opening
            for (int s = -1; s <= 1; s += 2) {
                float a = middle + s * half, b = middle + s * span / 2;
                mesh_quad_out(m, on_ring(face, a, spring), on_ring(face, b, spring), on_ring(face, b, ledge - 0.08f), on_ring(face, a, ledge - 0.08f), v3(1.5f, 0.6f, 1.5f), MASONRY(color_scale(pale, 0.82f)));
            }
        }
        for (int k = 0; k < 4; k++) {
            const float a = PI / 4 + PI / 2 * q + span * (k - 1.5f), px = 1.5f + cosf(a) * (face - 0.02f), pz = 1.5f + sinf(a) * (face - 0.02f);
            static const float R[] = { 0.12f, 0.12f, 0.095f, 0.095f, 0.088f, 0.088f, 0.095f, 0.095f, 0.088f, 0.088f, 0.095f, 0.095f }, H[] = { 0, 0.05f, 0.055f, 0.14f, 0.145f, 0.155f, 0.16f, 0.24f, 0.245f, 0.255f, 0.26f, 0.33f };
            shape_lathe(m, px, foot, pz, R, H, 12, 12, ROCKY(color_vary(pale, seed + (unsigned int) (q * 4 + k), 0.05f)), 0);
            int first = m->count;
            box(m, -0.12f, foot + 0.32f, -0.13f, 0.12f, spring + 0.01f, 0.12f, ROCKY(pale));
            settle(m, first, PI / 2 - a, px, 0, pz);
        }
    }
    // the gallery's edge of pale blocks, a sunken walk behind it
    ring_stones(m, 1.26f, face + 0.02f, ledge - 0.08f, ledge, 52, pale, 0.07f, seed + 6);
    for (int i = 0; i < 40; i++) {
        float a = 2 * PI * i / 40, b = 2 * PI * (i + 1) / 40;
        mesh_quad_out(m, on_ring(wall, a, ledge - 0.07f), on_ring(wall, b, ledge - 0.07f), on_ring(1.27f, b, ledge - 0.07f), on_ring(1.27f, a, ledge - 0.07f), v3(1.5f, -9, 1.5f), ROCKY(color_scale(dim, 0.8f)));
    }
    // the broad rim
    const color_t worn_stone = color_mix(stone, pale, 0.35f);
    ring_stones(m, 1.075f, wall + 0.03f, rim - 0.11f, rim, 50, worn_stone, 0.16f, seed + 7);
    ring_stones(m, inner, 1.075f, rim - 0.11f, rim - 0.004f, 41, worn_stone, 0.16f, seed + 9);
    // the deep well: courses darker towards the floor, seen when there is no water (which is a moving part)
    const float floor = 0.1f;
    round_courses(m, inner + 0.01f, 0, 2 * PI, floor, rim - 0.06f, 11, 0.15f, 1, stone, 0.35f, seed + 8);
    disc(m, 1.5f, floor, 1.5f, inner + 0.02f, 32, COBBLES(color_scale(stone, 0.34f)));
    // where the aqueducts arrive: a block on each side from the edge of the land to the rim, on a wider foot
    for (int i = 0; i < 4; i++) {
        int first = m->count;
        const color_t rough = MASONRY(color_scale(stone, 1.06f));
        const float w = 0.21f, top = MODEL_RESERVOIR_BLOCK, from = wall - 0.03f, to = 1.495f;
        box(m, -w - 0.05f, 0, from, w + 0.05f, 0.4f, to, rough);
        box(m, -w - 0.06f, 0.4f, from, w + 0.06f, 0.44f, to, ROCKY(pale));
        box(m, -w, 0.44f, from, w, top - 0.05f, to - 0.05f, rough);
        box(m, -w - 0.03f, top - 0.05f, from, w + 0.03f, top, to, ROCKY(color_vary(0xf0e8c0, seed + (unsigned int) i, 0.03f)));
        int old = mesh_set_detail(m, 1);
        for (int k = 0; k < 14; k++) {
            // stones that stand out of the front and the sides
            float y = 0.05f + 0.85f * (k % 7) / 7, s = 2 * rnd(seed + (unsigned int) i, k) - 1, front = y < 0.4f ? to : to - 0.05f, side = y < 0.4f ? w + 0.05f : w;
            color_t c = ROCKY(color_vary(k & 1 ? pale : stone, seed + (unsigned int) (k + i * 14), 0.12f));
            if (y > 0.34f && y < 0.46f) {
                continue;
            }
            if (k < 7) {
                front = front > 1.485f ? 1.485f : front;
                box(m, s * (side - 0.07f) - 0.06f, y, front - 0.02f, s * (side - 0.07f) + 0.06f, y + 0.07f, front + 0.01f, c);
            } else {
                float at = from + 0.1f + (to - from - 0.2f) * fabsf(s), d = s < 0 ? -side : side;
                box(m, d - 0.01f, y, at - 0.05f, d + 0.01f, y + 0.07f, at + 0.05f, c);
            }
        }
        mesh_set_detail(m, old);
        settle(m, first, EAST * i, 1.5f, 0, 1.5f);
    }
    // eight iron bollards round the rim
    for (int i = 0; i < 8; i++) {
        vec3 p = on_ring((inner + wall) / 2 + 0.02f, PI / 4 * i, rim);
        static const float R[] = { 0.048f, 0.044f, 0.052f, 0.05f, 0.01f }, H[] = { 0, 0.05f, 0.07f, 0.1f, 0.112f };
        shape_lathe(m, p.x, p.y, p.z, R, H, 5, 10, 0x54545c, 0);
    }
}
