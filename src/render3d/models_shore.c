// The banks of rivers and of the sea. The game draws them inside the tiles of water next to land: here they are made
// from the distance to the land, which goes on evenly from tile to tile, so the waterline is one long curve.

#include "models_plants.h"

#include "models_dwellings.h"
#include "models_internal.h"

#include <string.h>

#define CELLS 5

#define GRASSY 0.34f // where the bank begins, as a part of the way to the waterline
#define STRAND 0.76f // where its sand begins
#define FOAM 1.13f

// the plants of the pictures of shores, from the eighth: a tree, a bush, reeds, an agave, or 2 trees
#define FIRST_PLANTED 8
static const char PLANTED[3][73] = {
    // 8       16      24      32      40      48      56      64      72
    ".r..t.bt" ".bb.rtrt" "b.2..tt." ".tt..b22" "b.bbb.b." "..bb..bb" "bbbbbb.b" "r.tb..bb" ".bb...bb",
    "r.btt.bt" ".tt.btbt" "b.2..tb." "bb..bbb2" "b.bbb.b." "..bb..bb" "bbbbbb.b" "bbtb..bb" ".bb.b.bb",
    "r...brbt" ".rb.abb." "brb.rr.." ".rb....b" "r.rr..r." "..rb..rb" "rrbrrb.r" "..tb..rb" ".rr...r."
};

typedef struct {
    color_t earth, rock, strand, shallow, deep, stone[3];
    float stones; // for a tile
} shore_colors;

static const shore_colors COLORS[3] = {
    { 0x8a7650, 0x9c8c6e, 0xa8977a, 0x6a6c84, 0x394384, { 0xb8ac94, 0x8e7a5e, 0xe0d6c0 }, 17 },
    { 0x5e5e3c, 0x84847a, 0x98948a, 0x66748e, 0x3a5082, { 0xa4a498, 0x76766c, 0xd8d6cc }, 22 },
    { 0xada288, 0xb4a98e, 0xbcb298, 0x86a6d2, 0x2274c8, { 0xb8ae98, 0x8c7c62, 0xd8d0c0 }, 4 }
};

static float gap_between(float v, int side)
{
    return side < 0 ? v : (side > 0 ? 1 - v : 0);
}

static const int DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, DZ[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

/** Where a point lies on the bank: 0 at the land, 1 at the waterline */
static float bank_at(const shore_tile *s, float x, float z)
{
    float across = 1, along = 1, corner = 1, side[4] = { 1, 1, 1, 1 }; // land in the north, east, south, west
    for (int i = 0; i < 8; i++) {
        if (s->land & (1 << i)) {
            float a = gap_between(x, DX[i]), b = gap_between(z, DZ[i]), d = sqrtf(a * a + b * b);
            if (i & 1) {
                corner = fminf(corner, d);
            } else if (DX[i]) {
                across = fminf(across, a);
            } else {
                along = fminf(along, b);
            }
            if (DZ[i]) {
                side[DZ[i] + 1] = fminf(side[DZ[i] + 1], d);
            }
            if (DX[i]) {
                side[2 - DX[i]] = fminf(side[2 - DX[i]], d);
            }
        }
    }
    // rounded where two banks meet
    const float round = 0.36f;
    float d = fminf(across, along), k = fmaxf(round - fabsf(across - along), 0) / round;
    d = fminf(fmaxf(d - k * k * round * 0.25f, 0), corner);
    // narrower where there is land on the other side too: a stream keeps its water
    float down = fminf((side[0] + side[2] - 1) / 0.6f, 1), over = fminf((side[1] + side[3] - 1) / 0.6f, 1);
    float narrow = 1 - 0.22f * (1 - fmaxf(fminf(down, over), 0)) - 0.2f * (1 - fmaxf(fmaxf(down, over), 0));
    float wx = x + s->x, wz = z + s->z;
    float width = 0.3f + 0.14f * rock_noise(wx * 1.7f, wz * 1.7f, 71) + 0.05f * rock_noise(wx * 5.3f, wz * 5.3f, 73);
    return d / (width * narrow);
}

static float bank_height(const shore_tile *s, float t)
{
    if (t >= 1) {
        return 0;
    }
    float fall = t < GRASSY ? 0.12f * t / GRASSY : (t < STRAND ? 0.12f + 0.68f * (t - GRASSY) / (STRAND - GRASSY) : 0.8f + 0.2f * (t - STRAND) / (1 - STRAND));
    return s->depth * (1 - fall);
}

typedef struct {
    float x, z, t;
} spot;

static spot between(spot a, spot b, float t)
{
    float f = (t - a.t) / (b.t - a.t);
    spot s = { a.x + (b.x - a.x) * f, a.z + (b.z - a.z) * f, t };
    return s;
}

static color_t water_color(const shore_colors *c, float t)
{
    float f = t - 1;
    f = f < 0 ? 0 : (f > 1 ? 1 : f);
    return color_mix(c->shallow, c->deep, 1 - (1 - f) * (1 - f));
}

static color_t spot_color(const shore_tile *s, const shore_colors *c, int zone, spot p)
{
    float grain = 0.86f + 0.28f * rock_noise((p.x + s->x) * 6, (p.z + s->z) * 6, 77);
    switch (zone) {
        case 0:
            return PATTERN_COLOR(s->ground_pattern, s->ground);
        case 1:
            return PATTERN_COLOR(PATTERN_ROCK, color_scale(color_mix(c->earth, c->rock, (p.t - GRASSY) / (STRAND - GRASSY)), grain));
        case 2:
            // wet at the water
            return PATTERN_COLOR(PATTERN_SAND, color_scale(c->strand, grain * (1.06f - 0.24f * (p.t - STRAND) / (1 - STRAND))));
        case 3:
            return PATTERN_COLOR(PATTERN_SEA, color_mix(color_mix(c->shallow, 0xdce4ea, 0.42f), c->shallow, (p.t - 1) / (FOAM - 1)));
        default:
            return PATTERN_COLOR(PATTERN_SEA, water_color(c, p.t));
    }
}

/** The part of a polygon on one side of a line of equal distance */
static int cut(const spot *in, int count, float level, int above, spot *out)
{
    int n = 0;
    for (int i = 0; i < count; i++) {
        spot a = in[i], b = in[(i + 1) % count];
        int keep = above ? a.t >= level : a.t <= level, next = above ? b.t >= level : b.t <= level;
        if (keep) {
            out[n++] = a;
        }
        if (keep != next && a.t != level && b.t != level) {
            out[n++] = between(a, b, level);
        }
    }
    return n;
}

static void surface(mesh *m, const shore_tile *s, const shore_colors *c, spot p0, spot p1, spot p2)
{
    static const float LEVELS[6] = { -1, GRASSY, STRAND, 1, FOAM, 1000 };
    for (int zone = 0; zone < 5; zone++) {
        spot part[8] = { p0, p1, p2 }, rest[8];
        int n = cut(part, 3, LEVELS[zone], 1, rest);
        n = cut(rest, n, LEVELS[zone + 1], 0, part);
        for (int i = 1; i + 1 < n; i++) {
            const spot *q[3] = { &part[0], &part[i], &part[i + 1] };
            vec3 at[3];
            color_t colors[3];
            for (int k = 0; k < 3; k++) {
                at[k] = v3(q[k]->x, bank_height(s, q[k]->t), q[k]->z);
                colors[k] = spot_color(s, c, zone, *q[k]);
            }
            mesh_tri3(m, at[0], at[1], at[2], colors[0], colors[1], colors[2]);
        }
    }
}

/** A quay: a low wall of blocks between the land and the water */
static void quay(mesh *m, const shore_tile *s, const shore_colors *c)
{
    static const float AT[5] = { 0, 0.28f, 0.5f, 0.72f, 1 };
    int kind[6][6]; // 0 land, 1 wall, 2 water; the cells around them hide what faces them
    memset(kind, 0, sizeof(kind));
    for (int j = 0; j < 4; j++) {
        for (int i = 0; i < 4; i++) {
            float x = (AT[i] + AT[i + 1]) / 2, z = (AT[j] + AT[j + 1]) / 2, d = 1;
            for (int k = 0; k < 8; k++) {
                if (s->land & (1 << k)) {
                    d = fminf(d, fmaxf(gap_between(x, DX[k]), gap_between(z, DZ[k])));
                }
            }
            kind[j + 1][i + 1] = d < 0.28f ? 0 : (d < 0.5f ? 1 : 2);
        }
    }
    const color_t stone = s->climate == 2 ? 0x9c9672 : (s->climate == 1 ? 0xaeac8c : 0xa4a284);
    const float top = s->depth + 0.2f, course = top * 0.8f;
    for (int j = 0; j < 4; j++) {
        for (int i = 0; i < 4; i++) {
            float x0 = AT[i], x1 = AT[i + 1], z0 = AT[j], z1 = AT[j + 1];
            int own = kind[j + 1][i + 1];
            if (own != 1) {
                mesh_flat(m, x0, z0, x1, z1, own ? 0 : s->depth, own ? PATTERN_COLOR(PATTERN_SEA, c->deep) :
                    PATTERN_COLOR(s->ground_pattern, s->ground));
                continue;
            }
            vec3 inside = v3((x0 + x1) / 2, top / 2, (z0 + z1) / 2);
            mesh_flat(m, x0, z0, x1, z1, top, MASONRY(color_scale(stone, 1.16f)));
            const float X[5] = { x0, x1, x1, x0, x0 }, Z[5] = { z0, z0, z1, z1, z0 };
            static const int SX[4] = { 0, 1, 0, -1 }, SZ[4] = { -1, 0, 1, 0 };
            for (int k = 0; k < 4; k++) {
                int at_edge = i + SX[k] < 0 || i + SX[k] > 3 || j + SZ[k] < 0 || j + SZ[k] > 3;
                if (kind[j + 1 + SZ[k]][i + 1 + SX[k]] == 1 && !at_edge) {
                    continue;
                }
                // the coping stands out a little over the blocks
                float ox = at_edge ? 0 : SX[k] * 0.015f, oz = at_edge ? 0 : SZ[k] * 0.015f;
                vec3 a = v3(X[k], 0, Z[k]), b = v3(X[k + 1], 0, Z[k + 1]);
                mesh_quad_out(m, a, b, v3(b.x, course, b.z), v3(a.x, course, a.z), inside, MASONRY(stone));
                mesh_quad_out(m, v3(a.x + ox, course, a.z + oz), v3(b.x + ox, course, b.z + oz), v3(b.x + ox, top, b.z + oz), v3(a.x + ox, top, a.z + oz), inside,
                    PATTERN_COLOR(PATTERN_STONE, color_scale(stone, 1.12f)));
                if (!at_edge) {
                    mesh_quad_out(m, v3(a.x, top, a.z), v3(b.x, top, b.z), v3(b.x + ox, top, b.z + oz), v3(a.x + ox, top, a.z + oz), inside, PATTERN_COLOR(PATTERN_STONE, color_scale(stone, 1.16f)));
                }
            }
        }
    }
}

static int has_quay(int picture)
{
    return picture >= MODEL_QUAY;
}

color_t model_water_color(int climate)
{
    return COLORS[climate].deep;
}

void model_shore(mesh *m, const shore_tile *s)
{
    const shore_colors *c = &COLORS[s->climate];
    if (has_quay(s->picture)) {
        quay(m, s, c);
        return;
    }
    spot p[CELLS + 1][CELLS + 1];
    for (int j = 0; j <= CELLS; j++) {
        for (int i = 0; i <= CELLS; i++) {
            float x = (float) i / CELLS, z = (float) j / CELLS;
            spot at = { x, z, bank_at(s, x, z) };
            p[j][i] = at;
        }
    }
    for (int j = 0; j < CELLS; j++) {
        for (int i = 0; i < CELLS; i++) {
            // the diagonal that follows the bank
            if (fabsf(p[j][i].t - p[j + 1][i + 1].t) < fabsf(p[j][i + 1].t - p[j + 1][i].t)) {
                surface(m, s, c, p[j][i], p[j + 1][i], p[j + 1][i + 1]);
                surface(m, s, c, p[j][i], p[j + 1][i + 1], p[j][i + 1]);
            } else {
                surface(m, s, c, p[j][i], p[j + 1][i], p[j][i + 1]);
                surface(m, s, c, p[j][i + 1], p[j + 1][i], p[j + 1][i + 1]);
            }
        }
    }
    // closed where the bank ends at a building in the water
    static const float X[5] = { 0, 1, 1, 0, 0 }, Z[5] = { 0, 0, 1, 1, 0 };
    for (int side = 0; side < 4; side++) {
        for (int i = 0; i < CELLS && (s->ends & (1 << side)); i++) {
            float f = (float) i / CELLS, g = (float) (i + 1) / CELLS;
            float ax = X[side] + (X[side + 1] - X[side]) * f, az = Z[side] + (Z[side + 1] - Z[side]) * f;
            float bx = X[side] + (X[side + 1] - X[side]) * g, bz = Z[side] + (Z[side + 1] - Z[side]) * g;
            float ha = bank_height(s, bank_at(s, ax, az)), hb = bank_height(s, bank_at(s, bx, bz));
            if (ha > 0.001f || hb > 0.001f) {
                mesh_quad_out(m, v3(ax, 0, az), v3(bx, 0, bz), v3(bx, hb, bz), v3(ax, ha, az), v3(0.5f, 0, 0.5f), PATTERN_COLOR(PATTERN_ROCK, c->earth));
            }
        }
    }
}

/** A place on the bank, between two parts of the way to the water */
static int find_place(const shore_tile *s, unsigned int seed, float from, float to, float margin, vec3 *place)
{
    for (int i = 0; i < 40; i++) {
        float x = margin + (1 - 2 * margin) * rnd(seed, 2 * i), z = margin + (1 - 2 * margin) * rnd(seed, 2 * i + 1), t = bank_at(s, x, z);
        if (t >= from && t < to) {
            *place = v3(x, bank_height(s, t), z);
            return 1;
        }
    }
    return 0;
}

void model_shore_growth(mesh *m, const shore_tile *s, unsigned int seed)
{
    if (has_quay(s->picture)) {
        return;
    }
    const shore_colors *c = &COLORS[s->climate];
    vec3 at;
    const int stones = (int) (c->stones * (0.6f + 0.8f * rock_noise(s->x * 0.6f, s->z * 0.6f, 79)));
    for (int i = 0; i < stones; i++) {
        const unsigned int own = seed + 100u * (unsigned int) i;
        if (!find_place(s, own, 0.42f, i % 4 ? 0.98f : 1.3f, 0.04f, &at)) {
            continue;
        }
        float r = (i < stones / 4 ? 0.09f : 0.05f) * (0.7f + 0.7f * rnd(own, 90));
        int old = mesh_set_detail(m, i >= stones / 4);
        rock_crag(m, at.x, at.y - 0.3f * r, at.z, r * 1.2f, r, r * (1.1f + 0.5f * rnd(own, 91)), color_vary(c->stone[i % 3], own, 0.1f), own);
        mesh_set_detail(m, old);
    }
    if (s->climate != 2) {
        // grass hangs over the edge
        int old = mesh_set_detail(m, 1);
        for (int i = 0; i < 7; i++) {
            const unsigned int own = seed + 7000u + 100u * (unsigned int) i;
            if (find_place(s, own, 0.2f, 0.5f, 0.02f, &at)) {
                plant_reeds(m, at.x, at.y - 0.01f, at.z, 0.05f, 0.08f + 0.05f * rnd(own, 90), 3, s->climate ? 0x4a6a26 : 0x6e7c2a, own);
            }
        }
        mesh_set_detail(m, old);
    }
    int picture = s->picture - FIRST_PLANTED;
    char kind = picture >= 0 && picture < 72 ? PLANTED[s->climate][picture] : '.';
    static const color_t TREE[3] = { 0x3e6420, 0x3c5c30, 0x42662a }, BUSH[3] = { 0x3a5626, 0x3e5a3c, 0x4e6a34 }, REED[3] = { 0xa09a4c, 0x6e7c38, 0x5c7c3a };
    for (int i = 0; i < (kind == '2' ? 2 : 1) && kind != '.'; i++) {
        const unsigned int own = seed + 9000u + 500u * (unsigned int) i;
        float size = 0.85f + 0.3f * rnd(own, 92);
        if (!find_place(s, own, 0.05f, kind == 'r' ? 0.8f : 0.5f, 0.05f, &at)) {
            continue;
        }
        if (kind == 't' || kind == '2') {
            const float h = 0.42f * size;
            shape_trunk(m, at.x, at.z, at.y - 0.02f, h * 0.6f, 0.018f, 0x6a4c30, own);
            plant_crown(m, CROWN_ROUND, at.x + 0.02f, at.y + h * 0.4f, at.z, 0.17f * size, 0.17f * size, h * 0.62f, color_vary(TREE[s->climate], own, 0.08f), own);
            plant_crown(m, CROWN_ROUND, at.x - 0.07f * size, at.y + h * 0.34f, at.z + 0.05f, 0.1f * size, 0.1f * size, h * 0.36f, color_vary(TREE[s->climate], own + 1, 0.1f), own + 1);
        } else if (kind == 'b') {
            plant_crown(m, CROWN_DOME, at.x, at.y - 0.02f, at.z, 0.15f * size, 0.15f * size, 0.2f * size, color_vary(BUSH[s->climate], own, 0.1f), own);
            plant_crown(m, CROWN_DOME, at.x + 0.1f, at.y - 0.03f, at.z - 0.06f, 0.09f, 0.09f, 0.11f * size, color_vary(BUSH[s->climate], own + 1, 0.12f), own + 1);
        } else if (kind == 'a') {
            plant_rosette(m, at.x, at.y - 0.01f, at.z, 0.14f * size, 0.17f * size, 11, 0.022f, 0x4c7030, 0x9a9a4a, own);
        } else {
            plant_reeds(m, at.x, at.y - 0.02f, at.z, 0.12f, 0.24f * size, 7, REED[s->climate], own);
        }
    }
}
