// Handcarts with their goods, the carts of migrants and natives, and the chariots, after the game's own pictures

#include "models_creatures.h"

#include "game/resource.h"
#include "models_person.h"
#include "models_yards.h"

#define PI_F 3.14159265f

#define PAINTED 0xf4f0e6    // the white carts of the city
#define GILDED 0xe0a030
#define LIGHT_WOOD 0xd89a40

static vec3 rim_point(vec3 c, float r, float a, float z)
{
    return v3(c.x + r * cosf(a), c.y + r * sinf(a), c.z + z);
}

void cart_wheel(mesh *m, vec3 c, float r, int spokes, color_t rim, color_t inside, int fine)
{
    const int n = fine ? 18 : 9;
    const float half = r * 0.10f, hole = spokes ? r * 0.80f : 0;
    for (int i = 0; i < n; i++) {
        const float a = 2 * PI_F * i / n, b = 2 * PI_F * (i + 1) / n;
        vec3 na = v3(cosf(a), sinf(a), 0), nb = v3(cosf(b), sinf(b), 0);
        mesh_quad_smooth(m, rim_point(c, r, a, half), rim_point(c, r, a, -half), rim_point(c, r, b, -half), rim_point(c, r, b, half), na, na, nb, nb,
            color_scale(rim, 0.8f));
        for (int s = -1; s <= 1; s += 2) {
            const float z = s * half;
            if (spokes) {
                mesh_quad_out(m, rim_point(c, r, a, z), rim_point(c, r, b, z), rim_point(c, hole, b, z), rim_point(c, hole, a, z), v3(c.x, c.y, c.z - s), rim);
            } else {
                // solid boards, side by side
                const float mid = (sinf(a) + sinf(b)) / 2;
                color_t board = mid > 0.4f || mid < -0.4f ? color_scale(inside, 0.86f) : inside;
                mesh_tri_out(m, rim_point(c, r * 0.9f, a, z * 0.8f), rim_point(c, r * 0.9f, b, z * 0.8f), v3(c.x, c.y, c.z + z * 0.8f), v3(c.x, c.y, c.z - s), board);
                mesh_quad_out(m, rim_point(c, r, a, z), rim_point(c, r, b, z), rim_point(c, r * 0.88f, b, z), rim_point(c, r * 0.88f, a, z), v3(c.x, c.y, c.z - s), rim);
            }
        }
        if (spokes) {
            mesh_quad_smooth(m, rim_point(c, hole, b, half), rim_point(c, hole, b, -half), rim_point(c, hole, a, -half), rim_point(c, hole, a, half),
                v3_scale(nb, -1), v3_scale(nb, -1), v3_scale(na, -1), v3_scale(na, -1), color_scale(rim, 0.7f));
        }
    }
    for (int i = 0; i < spokes; i++) {
        const float a = 2 * PI_F * i / spokes + 0.2f;
        const vec3 p[2] = { rim_point(c, r * 0.1f, a, 0), rim_point(c, r * 0.84f, a, 0) };
        const float w[2] = { r * 0.055f, r * 0.045f };
        person_tube(m, p, w, 2, fine ? 5 : 3, inside);
    }
    const vec3 hub[2] = { v3(c.x, c.y, c.z - r * 0.2f), v3(c.x, c.y, c.z + r * 0.2f) };
    const float hr[2] = { r * 0.17f, r * 0.17f };
    person_tube(m, hub, hr, 2, fine ? 9 : 5, rim);
}

static void bar(mesh *m, vec3 a, vec3 b, float r, color_t c, int fine)
{
    const vec3 p[2] = { a, b };
    const float w[2] = { r, r };
    person_tube(m, p, w, 2, fine ? 7 : 4, c);
}

// paint covers the grain of the wood
#define BED(k) (c == PAINTED ? (k) : TIMBER(k))

/** Bed of a cart: four sides of boards with posts at the corners, a floor inside */
static void bed(mesh *m, float x0, float x1, float hw, float y0, float floor_y, float y1, color_t c, int fine)
{
    const float t = 0.006f;
    const int boards = fine ? 3 : 1;
    for (int i = 0; i < boards; i++) {
        const float a = y0 + (y1 - y0) * i / boards, b = y0 + (y1 - y0) * (i + 1) / boards - (fine ? 0.003f : 0);
        const color_t tone = color_scale(c, i & 1 ? 0.92f : 1), edge = i + 1 < boards ? color_scale(c, 0.35f) : color_scale(tone, 1.05f);
        for (int s = -1; s <= 1; s += 2) {
            mesh_box(m, x0, a, s * hw - t / 2, x1, b, s * hw + t / 2, BED(tone), BED(edge));
        }
        mesh_box(m, x0 - t / 2, a, -hw, x0 + t / 2, b, hw, BED(tone), BED(edge));
        mesh_box(m, x1 - t / 2, a, -hw, x1 + t / 2, b, hw, BED(tone), BED(edge));
    }
    if (fine) {
        // dark between the boards
        mesh_box(m, x0 + 0.001f, y0, -hw + 0.001f, x1 - 0.001f, floor_y, hw - 0.001f, color_scale(c, 0.35f), TIMBER(color_scale(c, 0.62f)));
        for (int k = 0; k < 4; k++) {
            const float x = k & 1 ? x1 : x0, z = k & 2 ? hw : -hw;
            mesh_box(m, x - 0.007f, y0 - 0.006f, z - 0.007f, x + 0.007f, y1 + 0.012f, z + 0.007f, BED(c), BED(color_scale(c, 1.05f)));
        }
    } else {
        mesh_flat(m, x0, -hw, x1, hw, floor_y, color_scale(c, 0.62f));
    }
    // from below
    mesh_quad_out(m, v3(x0, y0, -hw), v3(x1, y0, -hw), v3(x1, y0, hw), v3(x0, y0, hw), v3(0, y0 + 1, 0), color_scale(c, 0.5f));
}

static void lump(mesh *m, float x, float y, float z, float rx, float ry, float rz, color_t c, int fine)
{
    person_ball(m, v3(x, y, z), rx, ry, rz, fine ? 11 : 6, fine ? 7 : 4, c, color_scale(c, 0.66f));
}

/** Full sack lying on its side, its neck tied up at one end */
static void full_sack(mesh *m, float x, float y, float z, float half, float r, float turn, color_t c, int fine)
{
    const int first = m->count;
    const color_t low = color_scale(c, 0.68f);
    const body_ring rings[8] = { { -half, r * 0.72f, r * 0.42f, r * 0.62f, c, low }, { -half * 0.90f, r * 0.80f, r * 0.72f, r * 0.94f, c, low }, { -half * 0.4f, r * 0.86f, r * 0.88f, r * 1.04f, c, low },
        { half * 0.2f, r * 0.84f, r * 0.86f, r * 1.02f, c, low }, { half * 0.72f, r * 0.80f, r * 0.62f, r * 0.76f, c, low }, { half * 0.90f, r * 0.80f, r * 0.24f, r * 0.26f, c, 0x6a4a28 },
        { half, r * 0.82f, r * 0.30f, r * 0.34f, c, c }, { half * 1.12f, r * 0.86f, r * 0.42f, r * 0.46f, c, low } };
    creature_body(m, rings, 8, 0, fine ? 2 : 1, fine ? 11 : 6);
    mesh_rotate(m, first, turn, 0, 0);
    for (int i = first; i < m->count; i++) {
        m->v[i].x += x;
        m->v[i].y += y;
        m->v[i].z += z;
    }
}

/** Basket of wicker, heaped with fruit of one kind; pointed ones have ears at front and back */
static void basket(mesh *m, float x, float y, float r, float h, color_t c, color_t fruit, color_t shine, unsigned int seed, int fine)
{
    const int n = fine ? 14 : 8;
    const float foot = r * 0.62f;
    for (int row = 0; row < (fine ? 3 : 1); row++) {
        const int rows = fine ? 3 : 1;
        const float t0 = (float) row / rows, t1 = (row + 1.0f) / rows;
        for (int i = 0; i < n; i++) {
            const float a = 2 * PI_F * i / n, b = 2 * PI_F * (i + 1) / n;
            const float r0 = foot + (r - foot) * sqrtf(t0), r1 = foot + (r - foot) * sqrtf(t1);
            mesh_quad_out(m, v3(x + r0 * cosf(a), y + h * t0, r0 * sinf(a)), v3(x + r0 * cosf(b), y + h * t0, r0 * sinf(b)), v3(x + r1 * cosf(b), y + h * t1, r1 * sinf(b)),
                v3(x + r1 * cosf(a), y + h * t1, r1 * sinf(a)), v3(x, y + h, 0), color_scale(c, (i + row) & 1 ? 0.84f : 1.04f));
        }
    }
    for (int i = 0; i < n; i++) {
        // a thick rim
        const float a = 2 * PI_F * i / n, b = 2 * PI_F * (i + 1) / n;
        mesh_quad_out(m, v3(x + r * cosf(a), y + h, r * sinf(a)), v3(x + r * cosf(b), y + h, r * sinf(b)), v3(x + r * 0.88f * cosf(b), y + h + 0.004f, r * 0.88f * sinf(b)),
            v3(x + r * 0.88f * cosf(a), y + h + 0.004f, r * 0.88f * sinf(a)), v3(x, y, 0), color_scale(c, 1.2f));
    }
    lump(m, x, y + h * 0.86f, 0, r * 0.88f, h * 0.55f, r * 0.88f, fruit, fine);
    for (int i = 0; i < (fine ? 34 : 7); i++) {
        const float a = i * 2.4f, d = r * 0.80f * sqrtf((i + 0.5f) / (fine ? 34 : 7)), up = h * 0.86f + h * 0.55f * sqrtf(fmaxf(0, 1 - (d * d) / (r * r * 0.78f)));
        const float s = r * (fine ? 0.13f : 0.24f);
        const color_t k = rnd(seed, i) > 0.72f ? shine : color_vary(fruit, seed + i, 0.24f);
        person_ball(m, v3(x + d * cosf(a), y + up, d * sinf(a)), s, s, s, fine ? 6 : 4, fine ? 4 : 2, k, color_scale(k, 0.6f));
    }
}

/** Open sack with its brim turned down, full of `fruit` */
static void open_sack(mesh *m, float x, float y, float z, float r, float h, color_t c, color_t fruit, unsigned int seed, int fine)
{
    const vec3 p[5] = { v3(x, y, z), v3(x, y + h * 0.25f, z), v3(x, y + h * 0.6f, z), v3(x, y + h * 0.9f, z), v3(x, y + h, z) };
    const float w[5] = { r * 0.86f, r * 1.05f, r, r * 0.92f, r * 1.02f };
    person_tube(m, p, w, 5, fine ? 10 : 6, c);
    for (int i = 0; i < (fine ? 9 : 3); i++) {
        const float a = i * 2.4f, d = i ? r * 0.62f : 0, s = r * (fine ? 0.36f : 0.6f);
        const color_t k = color_vary(fruit, seed + i, 0.25f);
        person_ball(m, v3(x + d * cosf(a), y + h + s * (i ? 0.1f : 0.4f), z + d * sinf(a)), s, s, s, fine ? 7 : 4, fine ? 5 : 3, k, color_scale(k, 0.6f));
    }
}

/** A joint of meat: red with a white edge of fat */
static void joint(mesh *m, float x, float y, float z, float turn, float size, int fine)
{
    const int first = m->count;
    lump(m, 0, 0.020f * size, 0, 0.058f * size, 0.024f * size, 0.034f * size, 0xe03840, fine);
    lump(m, -0.006f * size, 0.011f * size, 0.006f * size, 0.060f * size, 0.018f * size, 0.036f * size, 0xf4dcd0, fine);
    bar(m, v3(0.045f * size, 0.020f * size, 0), v3(0.080f * size, 0.026f * size, 0), 0.007f * size, 0xf4ead8, fine);
    mesh_rotate(m, first, turn, 0, 0);
    for (int i = first; i < m->count; i++) {
        m->v[i].x += x;
        m->v[i].y += y;
        m->v[i].z += z;
    }
}

static void block(mesh *m, float x0, float y0, float z0, float x1, float y1, float z1, color_t c)
{
    mesh_box(m, x0, y0, z0, x1, y1, z1, c, color_scale(c, 1.1f));
}

/** The goods on a bed from x0 to x1 and `hw` to both sides, from y up; `high` piles them twice as high */
static void goods(mesh *m, int resource, float x0, float x1, float hw, float y, int high, int fine)
{
    const float x = (x0 + x1) / 2, l = (x1 - x0) / 2;
    const int layers = high ? 2 : 1;
    switch (resource) {
        case RESOURCE_WHEAT:
            for (int k = 0; k < layers; k++) {
                const float up = y + k * 0.060f, in = k ? 0.8f : 1;
                full_sack(m, x - l * 0.46f * in, up, -hw * 0.46f * in, 0.062f, 0.046f, 0.15f, 0xfcd890, fine);
                full_sack(m, x + l * 0.48f * in, up, -hw * 0.44f * in, 0.060f, 0.045f, -0.2f, 0xf2c878, fine);
                full_sack(m, x - l * 0.44f * in, up, hw * 0.48f * in, 0.062f, 0.045f, 3.0f, 0xffe0a0, fine);
                full_sack(m, x + l * 0.48f * in, up, hw * 0.46f * in, 0.060f, 0.046f, 0.1f, 0xf8d084, fine);
            }
            full_sack(m, x - 0.018f, y + layers * 0.056f, 0, 0.072f, 0.052f, 0.35f, 0xffe4a4, fine);
            break;
        case RESOURCE_VEGETABLES:
            basket(m, x, y, l * 1.12f, 0.052f, 0xb88450, 0xd0c010, 0xf4ec40, 11, fine);
            if (high) {
                basket(m, x, y + 0.075f, l * 0.92f, 0.048f, 0xc89460, 0xc8b810, 0xf4ec40, 12, fine);
            }
            break;
        case RESOURCE_FRUIT:
            for (int k = 0; k < layers; k++) {
                for (int i = 0; i < 4; i++) {
                    open_sack(m, x + (i & 1 ? 0.5f : -0.5f) * l * (k ? 0.8f : 1), y + k * 0.09f, (i & 2 ? 0.48f : -0.48f) * hw * (k ? 0.8f : 1), 0.046f, 0.078f,
                        i & 1 ? 0x5c4230 : 0x7a5a42, 0xd02018, 20 + i + k * 4, fine);
                }
            }
            break;
        case RESOURCE_OLIVES:
        case RESOURCE_VINES: {
            const int vines = resource == RESOURCE_VINES;
            basket(m, x, y, l * 1.02f, 0.060f, 0xa06830, vines ? 0x4a1c6a : 0x1e5418, vines ? 0xd070e0 : 0x5aa050, 31, fine);
            if (high) {
                basket(m, x, y + 0.085f, l * 0.84f, 0.055f, 0xa06830, vines ? 0x4a1c6a : 0x1e5418, vines ? 0xd070e0 : 0x5aa050, 32, fine);
            }
            break;
        }
        case RESOURCE_MEAT:
            for (int k = 0; k < layers; k++) {
                const float up = y + k * 0.072f;
                joint(m, x - 0.050f, up, -hw * 0.42f, 0.5f, 1.05f, fine);
                joint(m, x + 0.052f, up, -hw * 0.40f, 0.2f, 1, fine);
                joint(m, x - 0.044f, up, hw * 0.46f, -0.3f, 1.05f, fine);
                joint(m, x + 0.050f, up + 0.002f, hw * 0.44f, -0.6f, 1, fine);
                joint(m, x, up + 0.036f, 0, 0.9f, 1.05f, fine);
            }
            break;
        case RESOURCE_WINE: {
            // an orange cask with dark hoops, and purple amphorae behind it
            const float r = hw * 0.80f, cx = x + l - r;
            const vec3 p[5] = { v3(cx, y, 0), v3(cx, y + 0.035f, 0), v3(cx, y + 0.07f, 0), v3(cx, y + 0.105f, 0), v3(cx, y + 0.14f, 0) };
            const float w[5] = { r * 0.86f, r * 0.98f, r, r * 0.98f, r * 0.86f };
            person_tube(m, p, w, 5, fine ? 14 : 8, 0xe07020);
            for (int k = 0; k < 2; k++) {
                const vec3 h[2] = { v3(cx, y + 0.034f + k * 0.066f, 0), v3(cx, y + 0.044f + k * 0.066f, 0) };
                const float hr[2] = { r * 1.03f, r * 1.03f };
                person_tube(m, h, hr, 2, fine ? 14 : 8, 0x2c1c14);
            }
            models_flat_disc(m, cx, y + 0.1405f, 0, r * 0.80f, fine ? 14 : 8, 0xf08c34);
            for (int s = -1; s <= 1; s += 2) {
                pot(m, x - l * 0.62f, y, s * hw * 0.46f, 0.135f, 0.030f, 1, 0x9a48b8, 0);
            }
            break;
        }
        case RESOURCE_OIL:
            for (int i = 0; i < 4; i++) {
                pot(m, x + (i & 1 ? 0.5f : -0.5f) * l, y, (i & 2 ? 0.48f : -0.48f) * hw, 0.105f, 0.050f, 0, i & 1 ? 0xb8a850 : 0xa09440, 0);
            }
            break;
        case RESOURCE_IRON:
            for (int i = 0; i < 7; i++) {
                const float px = x + (i < 6 ? (i % 3 - 1) * l * 0.62f : 0), pz = i < 6 ? (i / 3 ? 0.45f : -0.45f) * hw : 0, up = i < 6 ? y : y + 0.044f;
                rock(m, px, up, pz, 0.044f, 0.050f + 0.012f * rnd(i, 3), i & 1 ? 0x3a3632 : 0x4c4640, 40 + i);
            }
            for (int i = 0; i < 2; i++) {
                rock(m, x + (i ? 0.055f : -0.055f), y + 0.040f, 0.012f, 0.040f, 0.050f, 0x423c38, 50 + i);
            }
            break;
        case RESOURCE_TIMBER:
            for (int i = 0; i < 12; i++) {
                const int row = i / 4;
                const float z = (i % 4 - 1.5f) * hw * 0.50f, off = 0.030f * (rnd(i, 5) - 0.5f), up = y + row * 0.027f;
                const color_t c = color_vary(row == 2 ? 0xe8a860 : (row ? 0xc87838 : 0x9a5424), i, 0.12f);
                mesh_box(m, x0 - 0.045f + off, up, z - hw * 0.23f, x1 + 0.045f + off, up + 0.025f, z + hw * 0.23f, TIMBER(c), TIMBER(color_scale(c, 1.1f)));
            }
            break;
        case RESOURCE_CLAY:
            for (int i = 0; i < 8; i++) {
                const float bx = x0 + 0.010f + (i & 1) * l, bz = -hw * 0.86f + ((i >> 1) & 1) * hw * 0.88f, up = y + (i >> 2) * 0.037f;
                const color_t c = i == 1 || i == 6 || i == 2 ? 0xe07060 : (i & 1 ? 0xa8b098 : 0xb8c0a4);
                block(m, bx, up, bz, bx + l * 0.92f, up + 0.035f, bz + hw * 0.82f, PATTERN_COLOR(PATTERN_ROCK, c));
            }
            break;
        case RESOURCE_MARBLE:
            block(m, x0 - 0.004f, y, -hw * 0.94f, x1 + 0.004f, y + 0.012f, hw * 0.94f, 0xc8bc98);
            block(m, x0, y + 0.012f, -hw * 0.9f, x1, y + 0.100f, hw * 0.9f, PATTERN_COLOR(PATTERN_MARBLE, 0xd4c4cc));
            break;
        case RESOURCE_WEAPONS:
            // red shields in a row, between them the swords
            for (int i = 0; i < 4; i++) {
                const float sx = x0 + 0.030f + i * (l * 2 - 0.06f) / 3;
                person_shield(m, v3(sx, y + 0.064f, 0), v3(1, 0.12f, 0), hw * 0.72f, 0.068f, 1, 0xd81c14, 0xf0b030, 0xf0c850);
                if (i < 3) {
                    person_sword(m, v3(sx + 0.024f, y + 0.020f, hw * 0.4f), v3(0.1f, 1, 0.1f), 0.085f, 0xb0b4b8, 0x8a6030);
                    person_sword(m, v3(sx + 0.024f, y + 0.020f, -hw * 0.4f), v3(0.05f, 1, -0.1f), 0.085f, 0xb0b4b8, 0x8a6030);
                }
            }
            break;
        case RESOURCE_FURNITURE: {
            // a chest, and a chair with a tall back
            const color_t dark = 0x8a4c30, light = 0xa8623c;
            mesh_box(m, x0 + 0.004f, y, -hw * 0.75f, x0 + 0.120f, y + 0.050f, hw * 0.55f, TIMBER(dark), TIMBER(light));
            for (int i = 0; i < (fine ? 6 : 3); i++) {
                const int n = fine ? 6 : 3;
                const float a = PI_F * i / n, b = PI_F * (i + 1) / n, cz = -hw * 0.10f, r = hw * 0.65f;
                mesh_quad_out(m, v3(x0 + 0.004f, y + 0.05f + r * 0.45f * sinf(a), cz - r * cosf(a)), v3(x0 + 0.120f, y + 0.05f + r * 0.45f * sinf(a), cz - r * cosf(a)),
                    v3(x0 + 0.120f, y + 0.05f + r * 0.45f * sinf(b), cz - r * cosf(b)), v3(x0 + 0.004f, y + 0.05f + r * 0.45f * sinf(b), cz - r * cosf(b)), v3(x0 + 0.06f, y, cz),
                    TIMBER(i & 1 ? light : color_scale(light, 1.12f)));
            }
            const float cx0 = x1 - 0.085f, cx1 = x1 - 0.010f, cz = 0.045f;
            for (int k = 0; k < 4; k++) {
                bar(m, v3(k & 1 ? cx1 : cx0, y, k & 2 ? cz : -cz), v3(k & 1 ? cx1 : cx0, y + (k & 1 ? 0.150f : 0.062f), k & 2 ? cz : -cz), 0.005f, 0x6a2c1a, fine);
            }
            mesh_box(m, cx0 - 0.004f, y + 0.058f, -cz - 0.004f, cx1 + 0.004f, y + 0.066f, cz + 0.004f, TIMBER(0x7a3420), TIMBER(0x94482c));
            for (int k = 0; k < 2; k++) {
                mesh_box(m, cx1 - 0.004f, y + 0.095f + k * 0.032f, -cz, cx1 + 0.004f, y + 0.113f + k * 0.032f, cz, TIMBER(0x7a3420), TIMBER(0x94482c));
            }
            break;
        }
        case RESOURCE_POTTERY:
            for (int i = 0; i < 6; i++) {
                pot(m, x + (i % 3 - 1) * l * 0.64f, y, (i / 3 ? 0.48f : -0.48f) * hw, 0.085f, 0.042f, 0, i & 1 ? 0xc06058 : 0xe0988c, 0);
            }
            pot(m, x - 0.004f, y + 0.064f, 0, 0.100f, 0.044f, 0, 0xd88078, 0);
            break;
        default:
            break;
    }
}

void cart_pushed(mesh *m, int resource, int loads, vec3 hand_l, vec3 hand_r, int fine)
{
    const float x0 = fmaxf(hand_l.x, hand_r.x) + 0.085f, x1 = x0 + 0.245f, hw = 0.092f, top = 0.195f, r = 0.080f, ax = x0 + 0.13f;
    bed(m, x0, x1, hw, 0.075f, 0.178f, top, PAINTED, fine);
    for (int s = -1; s <= 1; s += 2) {
        cart_wheel(m, v3(ax, r, s * (hw + 0.022f)), r, 8, GILDED, 0xb47420, fine);
        // the handles come out of the sides
        const vec3 hand = s < 0 ? hand_l : hand_r;
        bar(m, v3(x0 + 0.04f, 0.150f, s * hw), v3(hand.x + 0.008f, hand.y, hand.z), 0.0085f, PAINTED, fine);
        bar(m, v3(hand.x + 0.012f, hand.y, hand.z), v3(hand.x - 0.028f, hand.y + 0.002f, hand.z), 0.0070f, 0xc8c0b0, fine);
        // a prop to stand on
        bar(m, v3(x0 + 0.012f, 0.085f, s * hw * 0.8f), v3(x0 - 0.004f, 0.012f, s * hw * 0.8f), 0.006f, color_scale(PAINTED, 0.8f), fine);
    }
    bar(m, v3(ax, r, -hw - 0.03f), v3(ax, r, hw + 0.03f), 0.009f, 0x4a4038, fine);
    if (resource) {
        goods(m, resource, x0 + 0.012f, x1 - 0.012f, hw - 0.010f, 0.180f, loads > 1, fine);
    }
}

void cart_of_migrant(mesh *m, vec3 hand_l, vec3 hand_r, int fine)
{
    const float x1 = fminf(hand_l.x, hand_r.x) - 0.075f, x0 = x1 - 0.260f, hw = 0.082f, r = 0.078f, ax = (x0 + x1) / 2 + 0.01f;
    bed(m, x0, x1, hw, 0.085f, 0.110f, 0.150f, LIGHT_WOOD, fine);
    for (int s = -1; s <= 1; s += 2) {
        cart_wheel(m, v3(ax, r, s * (hw + 0.020f)), r, 8, 0xd8a040, 0x7a5426, fine);
        const vec3 hand = s < 0 ? hand_l : hand_r;
        bar(m, v3(x1 - 0.05f, 0.130f, s * hw), hand, 0.0080f, 0xe0a848, fine);
    }
    bar(m, v3(ax, r, -hw - 0.03f), v3(ax, r, hw + 0.03f), 0.008f, 0x4a3420, fine);
    // red bedding rolled up in front, sacks behind it, a crate and pots
    for (int i = 0; i < 2; i++) {
        bar(m, v3(x1 - 0.045f - i * 0.022f, 0.150f + i * 0.055f, -hw * 0.9f), v3(x1 - 0.045f - i * 0.022f, 0.150f + i * 0.055f, hw * 0.9f), 0.036f, i ? 0xe06038 : 0xc84c2c, fine);
    }
    bar(m, v3(x1 - 0.055f, 0.178f, -hw * 0.4f), v3(x1 - 0.055f, 0.178f, -hw * 0.4f + 0.008f), 0.066f, 0x5a3a20, fine);
    lump(m, x1 - 0.125f, 0.150f, -0.032f, 0.045f, 0.052f, 0.042f, 0x9a8262, fine);
    lump(m, x1 - 0.120f, 0.152f, 0.038f, 0.046f, 0.054f, 0.040f, 0xb09470, fine);
    lump(m, x1 - 0.118f, 0.212f, 0.004f, 0.050f, 0.040f, 0.048f, 0xa88e6a, fine);
    mesh_box(m, x0 + 0.060f, 0.110f, 0.006f, x0 + 0.108f, 0.162f, hw - 0.010f, TIMBER(0x7a5434), TIMBER(0x946840));
    pot(m, x0 + 0.086f, 0.110f, -0.040f, 0.080f, 0.026f, 0, 0xb86a40, 0xe8d0a0);
    // the dog stands at the back and looks out to the side
    const int first = m->count;
    animal_dog(m, fine);
    mesh_rotate(m, first, PI_F / 2, 0, 0);
    for (int i = first; i < m->count; i++) {
        m->v[i].x += x0 + 0.032f;
        m->v[i].y += 0.112f;
    }
}

void cart_covered(mesh *m, vec3 hand_l, vec3 hand_r, int fine)
{
    const float x0 = fmaxf(hand_l.x, hand_r.x) + 0.080f, x1 = x0 + 0.265f, hw = 0.072f, r = 0.072f, ax = x0 + 0.115f;
    bed(m, x0, x1, hw, 0.080f, 0.100f, 0.150f, 0xc88c3c, fine);
    for (int s = -1; s <= 1; s += 2) {
        cart_wheel(m, v3(ax, r, s * (hw + 0.018f)), r, 8, 0xb87c30, 0x6a4420, fine);
        const vec3 hand = s < 0 ? hand_l : hand_r;
        bar(m, v3(x0 + 0.04f, 0.125f, s * hw), hand, 0.0070f, 0xd09440, fine);
    }
    bar(m, v3(ax, r, -hw - 0.028f), v3(ax, r, hw + 0.028f), 0.008f, 0x4a3420, fine);
    // canvas over hoops, sagging between them
    const int n = fine ? 10 : 6, along = fine ? 6 : 3;
    for (int k = 0; k < along; k++) {
        const float t0 = (float) k / along, t1 = (k + 1.0f) / along, xa = x0 - 0.01f + 0.285f * t0, xb = x0 - 0.01f + 0.285f * t1;
        const float sa = 1 - 0.05f * (k % 3 == 1 ? 1 : 0) - (k % 3 == 2 ? 0.05f : 0), sb = 1 - 0.05f * ((k + 1) % 3 ? 1 : 0);
        for (int i = 0; i < n; i++) {
            const float a = PI_F * i / n, b = PI_F * (i + 1) / n;
            #define HOOP(x, s, q) v3(x, 0.145f + 0.128f * (s) * powf(fabsf(sinf(q)), 0.7f), (hw + 0.004f) * (s) * cosf(q))
            vec3 p = HOOP(xa, sa, a), q = HOOP(xa, sa, b), u = HOOP(xb, sb, b), v = HOOP(xb, sb, a);
            #undef HOOP
            mesh_quad_out(m, p, q, u, v, v3((xa + xb) / 2, 0.15f, 0), CLOTH((i + k) & 1 ? 0xece6da : 0xdcd4c4));
            mesh_quad_out(m, v3_add(p, v3(0, -0.003f, 0)), v3_add(q, v3(0, -0.003f, 0)), v3_add(u, v3(0, -0.003f, 0)), v3_add(v, v3(0, -0.003f, 0)),
                v3((xa + xb) / 2, 1.5f, 0), 0x5a5046);
        }
    }
    for (int k = 0; k < 3; k++) {
        // the hoops show as golden bands
        const float x = x0 + 0.002f + k * 0.130f;
        for (int i = 0; i < n; i++) {
            const float a = PI_F * i / n, b = PI_F * (i + 1) / n;
            #define BAND(q) v3(x, 0.145f + 0.132f * powf(fabsf(sinf(q)), 0.7f), (hw + 0.008f) * cosf(q))
            vec3 p = BAND(a), q = BAND(b);
            #undef BAND
            mesh_quad_out(m, v3_add(p, v3(-0.006f, 0, 0)), v3_add(p, v3(0.006f, 0, 0)), v3_add(q, v3(0.006f, 0, 0)), v3_add(q, v3(-0.006f, 0, 0)), v3(x, 0.15f, 0), 0xd8a040);
        }
    }
    // dark inside
    mesh_box(m, x0 + 0.05f, 0.10f, -hw * 0.8f, x1 - 0.05f, 0.21f, hw * 0.8f, 0x241c16, 0x241c16);
}

// ---------------------------------------------------------------------------------------------
// Chariots

/** Shell of a car, open behind: from the angle -open to open round (x, 0), its rim highest in front */
static void shell(mesh *m, float x, float y0, float back, float front, float rx, float rz, float open, color_t c, color_t boss, color_t rim, int fine)
{
    const int n = fine ? 16 : 8, rows = fine ? 5 : 2;
    for (int i = 0; i < n; i++) {
        const float a = open * (-1 + 2.0f * i / n), b = open * (-1 + 2.0f * (i + 1) / n);
        const float ta = y0 + back + (front - back) * powf(fmaxf(0, cosf(a * 0.75f)), 1.5f), tb = y0 + back + (front - back) * powf(fmaxf(0, cosf(b * 0.75f)), 1.5f);
        for (int j = 0; j < rows; j++) {
            const float t0 = (float) j / rows, t1 = (j + 1.0f) / rows, s0 = 0.86f + 0.14f * sinf(PI_F * t0 * 0.8f), s1 = 0.86f + 0.14f * sinf(PI_F * t1 * 0.8f);
            vec3 p = v3(x + rx * s0 * cosf(a), y0 + (ta - y0) * t0, rz * s0 * sinf(a)), q = v3(x + rx * s0 * cosf(b), y0 + (tb - y0) * t0, rz * s0 * sinf(b));
            vec3 u = v3(x + rx * s1 * cosf(b), y0 + (tb - y0) * t1, rz * s1 * sinf(b)), v = v3(x + rx * s1 * cosf(a), y0 + (ta - y0) * t1, rz * s1 * sinf(a));
            vec3 na = v3(cosf(a), 0.1f, sinf(a)), nb = v3(cosf(b), 0.1f, sinf(b));
            const float near = fabsf((a + b) / 2) / 0.7f + fabsf((t0 + t1) / 2 - 0.62f) / 0.4f;
            mesh_quad_smooth(m, p, v, u, q, na, na, nb, nb, near < 0.7f ? boss : color_scale(c, 0.92f + 0.16f * t1));
            mesh_quad_smooth(m, p, q, u, v, v3_scale(na, -1), v3_scale(nb, -1), v3_scale(nb, -1), v3_scale(na, -1), color_scale(c, 0.42f));
        }
        const vec3 edge[2] = { v3(x + rx * 0.945f * cosf(a), ta, rz * 0.945f * sinf(a)), v3(x + rx * 0.945f * cosf(b), tb, rz * 0.945f * sinf(b)) };
        const float er[2] = { 0.006f, 0.006f };
        person_tube(m, edge, er, 2, fine ? 5 : 3, rim);
    }
    // the floor
    for (int i = 0; i < n; i++) {
        const float a = PI_F * 2 * i / n, b = PI_F * 2 * (i + 1) / n;
        vec3 p = v3(x + rx * 0.86f * cosf(a), y0, rz * 0.86f * sinf(a)), q = v3(x + rx * 0.86f * cosf(b), y0, rz * 0.86f * sinf(b));
        mesh_tri_out(m, p, q, v3(x, y0, 0), v3(x, y0 - 1, 0), TIMBER(0x4a3420));
        mesh_tri_out(m, p, q, v3(x, y0 - 0.004f, 0), v3(x, y0 + 1, 0), 0x3a2a1a);
    }
}

void cart_chariot(mesh *m, chariot_kind kind, float x, vec3 yoke, int fine)
{
    if (kind == CHARIOT_GOLDEN) {
        const float r = 0.100f, hw = 0.115f;
        shell(m, x - 0.005f, 0.120f, 0.075f, 0.175f, 0.090f, 0.098f, 2.2f, 0xb08a24, 0xb08a24, 0xf0c040, fine);
        person_ball(m, v3(x + 0.078f, 0.212f, 0), 0.016f, 0.038f, 0.042f, fine ? 12 : 6, fine ? 8 : 4, 0xffd848, 0xc89428);
        for (int s = -1; s <= 1; s += 2) {
            cart_wheel(m, v3(x, r, s * hw), r, 12, 0x9098a8, 0xb01818, fine);
        }
        bar(m, v3(x, r, -hw), v3(x, r, hw), 0.009f, 0xa02020, fine);
        bar(m, v3(x + 0.06f, 0.115f, 0), yoke, 0.008f, 0x2a2018, fine);
        return;
    }
    if (kind == CHARIOT_RACING) {
        // a small box of dark boards between two shafts
        const float r = 0.078f, hw = 0.092f;
        shell(m, x, 0.050f, 0.135f, 0.165f, 0.088f, 0.078f, 2.2f, 0x7a4428, 0x7a4428, 0x54301c, fine);
        for (int s = -1; s <= 1; s += 2) {
            cart_wheel(m, v3(x, r, s * hw), r, 6, 0x5a3420, 0x7a4c2c, fine);
            bar(m, v3(x + 0.05f, 0.115f, s * 0.050f), v3(yoke.x, yoke.y, s * 0.056f), 0.0065f, 0x8a5c38, fine);
        }
        bar(m, v3(x, r, -hw), v3(x, r, hw), 0.007f, 0x3a2418, fine);
        return;
    }
    // the war chariot: a deep box of rough boards on solid wheels
    const color_t wood = 0x9a8a64, dark = 0x6e6246;
    const float r = 0.078f, hw = 0.098f, y0 = 0.095f, y1 = 0.215f;
    for (int s = -1; s <= 1; s += 2) {
        const float z = s * 0.080f;
        for (int k = 0; k < 3; k++) {
            // the sides rise to the front
            const float a = y0 + k * 0.040f, b = a + 0.037f, back = x - 0.110f + k * 0.030f;
            mesh_box(m, back, a, z - 0.006f, x + 0.095f, b, z + 0.006f, TIMBER(k & 1 ? dark : wood), TIMBER(wood));
        }
        bar(m, v3(x - 0.110f, y0, z * 1.05f), v3(x + 0.085f, y1 + 0.02f, z * 1.05f), 0.007f, 0xb0a078, fine);
        cart_wheel(m, v3(x - 0.010f, r, s * hw), r, 0, 0x7a6c4c, 0xa8966c, fine);
        bar(m, v3(x + 0.09f, 0.100f, s * 0.050f), v3(yoke.x, yoke.y, s * 0.050f), 0.007f, wood, fine);
    }
    for (int k = 0; k < 3; k++) {
        mesh_box(m, x + 0.088f + k * 0.004f, y0 + k * 0.042f, -0.084f, x + 0.100f + k * 0.004f, y0 + 0.040f + k * 0.042f, 0.084f, TIMBER(k & 1 ? dark : wood), TIMBER(wood));
    }
    mesh_box(m, x - 0.120f, y0 - 0.012f, -0.080f, x + 0.095f, y0, 0.080f, TIMBER(dark), TIMBER(color_scale(wood, 0.8f)));
    bar(m, v3(x - 0.010f, r, -hw), v3(x - 0.010f, r, hw), 0.009f, dark, fine);
}
