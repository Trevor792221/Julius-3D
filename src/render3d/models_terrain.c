// The shape of the land. The game draws the banks of rivers and of the sea inside the tiles of water next to land: here
// they are made from the distance to the land, which goes on evenly from tile to tile, so the waterline is one long
// curve. The cracks of earthquakes are made the same way, and cliffs from the heights of the corners of their tiles.

#include "models_plants.h"

#include "models_dwellings.h"
#include "models_internal.h"

#include <string.h>

#define PI_F 3.14159265f

#define CELLS 5
#define CLIFF_CELLS 6
#define MAX_CELLS 6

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
            // a tile at a corner counts for the side it is more on, so that the tiles next to this one agree
            if (DZ[i]) {
                side[DZ[i] + 1] = fminf(side[DZ[i] + 1], d < 1 && d > 0 ? 1 - (1 - d) * b / d : 1);
            }
            if (DX[i]) {
                side[2 - DX[i]] = fminf(side[2 - DX[i]], d < 1 && d > 0 ? 1 - (1 - d) * a / d : 1);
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
    if (s->is_crack) {
        // narrow, with broken edges
        float jagged = rock_noise(wx * 9, wz * 9, 81);
        return d / (0.42f + 0.2f * (jagged - 0.5f) + 0.12f * (rock_noise(wx * 2.6f, wz * 2.6f, 82) - 0.5f));
    }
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

typedef struct {
    int zones;              // zone i lies between levels i and i + 1; the first and the last have no end
    const float *levels;
    float (*height)(const void *land, spot p);
    color_t (*color)(const void *land, int zone, spot p);
    const void *land;
} relief;

static float shore_height(const void *land, spot p)
{
    return bank_height(land, p.t);
}

static float grain_at(const shore_tile *s, spot p)
{
    return 0.86f + 0.28f * rock_noise((p.x + s->x) * 6, (p.z + s->z) * 6, 77);
}

static color_t shore_color(const void *land, int zone, spot p)
{
    const shore_tile *s = land;
    const shore_colors *c = &COLORS[s->climate];
    switch (zone) {
        case 0:
            return PATTERN_COLOR(s->ground_pattern, s->ground);
        case 1:
            return PATTERN_COLOR(PATTERN_ROCK, color_scale(color_mix(c->earth, c->rock, (p.t - GRASSY) / (STRAND - GRASSY)), grain_at(s, p)));
        case 2:
            // wet at the water
            return PATTERN_COLOR(PATTERN_SAND, color_scale(c->strand, grain_at(s, p) * (1.06f - 0.24f * (p.t - STRAND) / (1 - STRAND))));
        case 3:
            return PATTERN_COLOR(PATTERN_SEA, color_mix(color_mix(c->shallow, 0xdce4ea, 0.42f), c->shallow, (p.t - 1) / (FOAM - 1)));
        default:
            return PATTERN_COLOR(PATTERN_SEA, water_color(c, p.t));
    }
}

#define CRACK_RIM 0.62f
#define CRACK_EDGE 0.76f

static float crack_height(const void *land, spot p)
{
    const shore_tile *s = land;
    if (p.t < CRACK_EDGE) {
        return p.t < CRACK_RIM ? 0 : -0.03f * (p.t - CRACK_RIM) / (CRACK_EDGE - CRACK_RIM);
    }
    float f = fminf((p.t - CRACK_EDGE) / (1.1f - CRACK_EDGE), 1);
    return -0.03f - (s->depth - 0.03f) * f + 0.08f * (rock_noise((p.x + s->x) * 5, (p.z + s->z) * 5, 83) - 0.5f) * f;
}

static color_t crack_color(const void *land, int zone, spot p)
{
    static const color_t RIM[3] = { 0x8c7a56, 0x7c7060, 0x9c9474 }, WALL[3] = { 0x5a4028, 0x4c4038, 0x5e4c2c };
    const shore_tile *s = land;
    if (!zone) {
        return PATTERN_COLOR(s->ground_pattern, s->ground);
    }
    if (zone == 1) {
        return PATTERN_COLOR(PATTERN_SAND, color_scale(RIM[s->climate], grain_at(s, p)));
    }
    // darker with the depth
    float f = zone == 2 ? 1 - 0.55f * (p.t - CRACK_EDGE) / (1.1f - CRACK_EDGE) : 0.42f;
    // streaks of roots and earth down the walls
    float streak = 0.7f + 0.7f * rock_noise((p.x + s->x) * 14, (p.z + s->z) * 14, 87);
    return PATTERN_COLOR(PATTERN_ROCK, color_scale(WALL[s->climate], f * streak));
}

/** The part of a polygon on one side of a line of equal value */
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

static void relief_tri(mesh *m, const relief *r, spot p0, spot p1, spot p2)
{
    for (int zone = 0; zone < r->zones; zone++) {
        spot part[8] = { p0, p1, p2 }, rest[8];
        int n = cut(part, 3, zone ? r->levels[zone] : -1000, 1, rest);
        n = cut(rest, n, zone < r->zones - 1 ? r->levels[zone + 1] : 1000, 0, part);
        for (int i = 1; i + 1 < n; i++) {
            const spot *q[3] = { &part[0], &part[i], &part[i + 1] };
            vec3 at[3];
            color_t colors[3];
            for (int k = 0; k < 3; k++) {
                at[k] = v3(q[k]->x, r->height(r->land, *q[k]), q[k]->z);
                colors[k] = r->color(r->land, zone, *q[k]);
            }
            mesh_tri3(m, at[0], at[1], at[2], colors[0], colors[1], colors[2]);
        }
    }
}

/** A tile of land from the values at the points of a grid, cut along the levels where one zone turns into the next */
static void relief_tile(mesh *m, const relief *r, spot (*p)[MAX_CELLS + 1], int cells)
{
    for (int j = 0; j < cells; j++) {
        for (int i = 0; i < cells; i++) {
            // the diagonal that follows the bank
            if (fabsf(p[j][i].t - p[j + 1][i + 1].t) < fabsf(p[j][i + 1].t - p[j + 1][i].t)) {
                relief_tri(m, r, p[j][i], p[j + 1][i], p[j + 1][i + 1]);
                relief_tri(m, r, p[j][i], p[j + 1][i + 1], p[j][i + 1]);
            } else {
                relief_tri(m, r, p[j][i], p[j + 1][i], p[j][i + 1]);
                relief_tri(m, r, p[j][i + 1], p[j + 1][i], p[j + 1][i + 1]);
            }
        }
    }
}

/** Closes the sides (north, east, south, west) where the land next to it does not go on the same way */
static void relief_ends(mesh *m, const relief *r, spot (*p)[MAX_CELLS + 1], int cells, int sides, color_t c)
{
    for (int side = 0; side < 4; side++) {
        for (int i = 0; i < cells && (sides & (1 << side)); i++) {
            spot a = side == 0 ? p[0][i] : (side == 1 ? p[i][cells] : (side == 2 ? p[cells][i] : p[i][0]));
            spot b = side == 0 ? p[0][i + 1] : (side == 1 ? p[i + 1][cells] : (side == 2 ? p[cells][i + 1] : p[i + 1][0]));
            float ha = r->height(r->land, a), hb = r->height(r->land, b);
            if (ha > 0.001f || hb > 0.001f) {
                mesh_quad_out(m, v3(a.x, 0, a.z), v3(b.x, 0, b.z), v3(b.x, hb, b.z), v3(a.x, ha, a.z), v3(0.5f, 0, 0.5f), c);
            }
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
    static const float SHORE_LEVELS[5] = { 0, GRASSY, STRAND, 1, FOAM }, CRACK_LEVELS[4] = { 0, CRACK_RIM, CRACK_EDGE, 1.1f };
    const relief bank = { 5, SHORE_LEVELS, shore_height, shore_color, s }, crack = { 4, CRACK_LEVELS, crack_height, crack_color, s };
    spot p[MAX_CELLS + 1][MAX_CELLS + 1];
    for (int j = 0; j <= CELLS; j++) {
        for (int i = 0; i <= CELLS; i++) {
            float x = (float) i / CELLS, z = (float) j / CELLS;
            spot at = { x, z, bank_at(s, x, z) };
            p[j][i] = at;
        }
    }
    relief_tile(m, s->is_crack ? &crack : &bank, p, CELLS);
    if (!s->is_crack) {
        relief_ends(m, &bank, p, CELLS, s->ends, PATTERN_COLOR(PATTERN_ROCK, c->earth));
    }
}

// ---------------------------------------------------------------------------------------------
// Trodden paths

#define PATH_CELLS 6
#define PATH_EDGE 0.8f

static float smooth_min(float a, float b, float k)
{
    float h = fmaxf(k - fabsf(a - b), 0) / k;
    return fminf(a, b) - h * h * k * 0.25f;
}

/** Where a point lies on a path: 0 in its middle, 1 where the grass begins */
static float path_at(const path_tile *p, float x, float z)
{
    static const float SIDE_X[4] = { 0.5f, 1, 0.5f, 0 }, SIDE_Z[4] = { 0, 0.5f, 1, 0.5f };
    int count = 0, last = 0;
    for (int i = 0; i < 4; i++) {
        if (p->towards & (1 << i)) {
            count++;
            last = i;
        }
    }
    float d = 9, wide = 0.165f;
    if (count == 2 && p->towards != 5 && p->towards != 10) {
        // round the corner between the two sides
        float cx = p->towards & 2 ? 1 : 0, cz = p->towards & 4 ? 1 : 0;
        d = fabsf(sqrtf((x - cx) * (x - cx) + (z - cz) * (z - cz)) - 0.5f);
    } else if (count == 0) {
        d = sqrtf((x - 0.5f) * (x - 0.5f) + (z - 0.5f) * (z - 0.5f) * 3);
    } else {
        for (int i = 0; i < 4; i++) {
            if (p->towards & (1 << i)) {
                // from the middle to the side
                float ax = SIDE_X[i] - 0.5f, az = SIDE_Z[i] - 0.5f, f = ((x - 0.5f) * ax + (z - 0.5f) * az) * 4;
                f = fminf(fmaxf(f, 0), 1);
                float px = x - 0.5f - ax * f, pz = z - 0.5f - az * f, arm = sqrtf(px * px + pz * pz);
                if (count == 1 && i == last) {
                    wide *= 0.45f + 0.55f * fminf(f * 1.6f, 1); // it peters out
                }
                d = d > 8 ? arm : smooth_min(d, arm, 0.3f);
            }
        }
    }
    float wx = x + p->x, wz = z + p->z;
    return d / (wide * (0.8f + 0.4f * rock_noise(wx * 4, wz * 4, 91)) + 0.03f * (rock_noise(wx * 11, wz * 11, 92) - 0.5f));
}

static float path_height(const void *land, spot p)
{
    (void) land;
    return p.t < 1 ? 0.008f * (1 - p.t) : 0; // clear of what lies under it
}

static color_t path_color(const void *land, int zone, spot at)
{
    static const color_t EARTH[3] = { 0x9c8274, 0x8c7c6a, 0xa8927e }, EDGE[3] = { 0xb4a484, 0xa09a84, 0xb8a88c };
    const path_tile *p = land;
    if (zone == 2) {
        return PATTERN_COLOR(p->ground_pattern, p->ground);
    }
    float grain = 0.84f + 0.32f * rock_noise((at.x + p->x) * 7, (at.z + p->z) * 7, 93);
    return zone ? COBBLES(color_scale(EDGE[p->climate], grain * 0.92f)) : PATTERN_COLOR(PATTERN_SAND, color_scale(EARTH[p->climate], grain));
}

void model_path(mesh *m, const path_tile *t)
{
    static const float LEVELS[3] = { 0, PATH_EDGE, 1 };
    const relief path = { 3, LEVELS, path_height, path_color, t };
    spot p[MAX_CELLS + 1][MAX_CELLS + 1];
    for (int j = 0; j <= PATH_CELLS; j++) {
        for (int i = 0; i <= PATH_CELLS; i++) {
            float x = (float) i / PATH_CELLS, z = (float) j / PATH_CELLS;
            spot at = { x, z, path_at(t, x, z) };
            p[j][i] = at;
        }
    }
    relief_tile(m, &path, p, PATH_CELLS);
}

void model_path_side(mesh *m, const path_tile *t, unsigned int seed)
{
    static const color_t STONES[3] = { 0xb8a68a, 0x9c9a8e, 0xc0b092 }, BLADE[3] = { 0x5c8426, 0x3c6e2c, 0x8c8a4c };
    int old = mesh_set_detail(m, 1), stones = 0, tufts = 0;
    for (int i = 0; i < 60 && (stones < 9 || tufts < 2); i++) {
        float x = 0.03f + 0.94f * rnd(seed, 2 * i), z = 0.03f + 0.94f * rnd(seed, 2 * i + 1), d = path_at(t, x, z);
        if (d > 0.78f && d < 1.12f && stones < 9) {
            float r = 0.014f + 0.018f * rnd(seed, i + 200);
            rock(m, x, 0, z, r, r * 0.9f, color_vary(STONES[t->climate], seed + (unsigned int) i, 0.12f), seed + (unsigned int) i);
            stones++;
        } else if (d > 1.2f && d < 1.7f && tufts < 2) {
            plant_reeds(m, x, 0, z, 0.05f, 0.08f, 3, BLADE[t->climate], seed + (unsigned int) i);
            tufts++;
        }
    }
    mesh_set_detail(m, old);
}

// ---------------------------------------------------------------------------------------------
// What grows and lies on the banks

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
    if (has_quay(s->picture) || s->is_crack) {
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

// ---------------------------------------------------------------------------------------------
// Cliffs

// parts of the way up: the meadow at the foot, the rock, and the land above
#define FOOT 0.2f
#define RIM 0.7f

static const color_t CLIFF[3][3] = { // in the light, most of it, and in the cracks
    { 0xc4ac96, 0x8c7c6e, 0x54483e }, { 0xa8aca0, 0x84887c, 0x5c5c54 }, { 0xc49a7c, 0x8e6c58, 0x5c4436 }
};

static float cliff_at(const cliff_tile *c, float x, float z)
{
    float h = ((c->corner[0] * (1 - x) + c->corner[1] * x) * (1 - z) + (c->corner[3] * (1 - x) + c->corner[2] * x) * z) / MODEL_ELEVATION_HEIGHT;
    float level = floorf(h + 0.0005f), f = fmaxf(h - level, 0);
    // the edge of the rock comes forward and goes back
    float wx = x + c->x, wz = z + c->z;
    f += (0.7f * rock_noise(wx * 2.3f, wz * 2.3f, 91) + 0.3f * rock_noise(wx * 6, wz * 6, 93) - 0.5f) * 2.2f * f * (1 - f);
    return level + fmaxf(fminf(f, 0.999f), 0);
}

static float cliff_height(const void *land, spot p)
{
    const cliff_tile *c = land;
    float level = floorf(p.t + 0.0005f), f = fmaxf(p.t - level, 0), up;
    if (f < FOOT) {
        up = 0.1f * f / FOOT;
    } else if (f < RIM) {
        float g = (f - FOOT) / (RIM - FOOT);
        // ledges and hollows
        float rough = rock_noise((p.x + c->x) * 5, (p.z + c->z) * 5, 95) - 0.5f;
        up = 0.1f + 0.86f * g + rough * 0.5f * sinf(g * PI_F);
    } else {
        up = 0.96f + 0.04f * (f - RIM) / (1 - RIM);
    }
    return (level + up) * MODEL_ELEVATION_HEIGHT;
}

static color_t cliff_color(const void *land, int zone, spot p)
{
    const cliff_tile *c = land;
    if (!(zone & 1)) {
        return PATTERN_COLOR(c->ground_pattern, c->ground);
    }
    float wx = (p.x + c->x) * 4.3f, wz = (p.z + c->z) * 4.3f, n = rock_noise(wx, wz, 97);
    const color_t *rock = CLIFF[c->climate];
    color_t own = n > 0.5f ? color_mix(rock[1], rock[0], (n - 0.5f) * 1.8f) : color_mix(rock[1], rock[2], (0.5f - n) * 1.7f);
    return PATTERN_COLOR(PATTERN_CRAG, own);
}

void model_cliff(mesh *m, const cliff_tile *c)
{
    // levels one above the other: a cliff may be two high
    static const float LEVELS[7] = { 0, FOOT, RIM, 1 + FOOT, 1 + RIM, 2 + FOOT, 2 + RIM };
    const relief r = { 7, LEVELS, cliff_height, cliff_color, c };
    spot p[MAX_CELLS + 1][MAX_CELLS + 1];
    for (int j = 0; j <= CLIFF_CELLS; j++) {
        for (int i = 0; i <= CLIFF_CELLS; i++) {
            float x = (float) i / CLIFF_CELLS, z = (float) j / CLIFF_CELLS;
            spot at = { x, z, cliff_at(c, x, z) };
            p[j][i] = at;
        }
    }
    relief_tile(m, &r, p, CLIFF_CELLS);
    relief_ends(m, &r, p, CLIFF_CELLS, c->ends, PATTERN_COLOR(PATTERN_CRAG, CLIFF[c->climate][1]));
}

/** A place on a cliff, on its way from one level to the next */
static int find_ledge(const cliff_tile *c, unsigned int seed, float from, float to, vec3 *place)
{
    for (int i = 0; i < 40; i++) {
        float x = 0.05f + 0.9f * rnd(seed, 2 * i), z = 0.05f + 0.9f * rnd(seed, 2 * i + 1), t = cliff_at(c, x, z), f = t - floorf(t);
        if (f >= from && f < to) {
            spot at = { x, z, t };
            *place = v3(x, cliff_height(c, at), z);
            return 1;
        }
    }
    return 0;
}

void model_cliff_growth(mesh *m, const cliff_tile *c, unsigned int seed)
{
    vec3 at;
    const color_t *rock = CLIFF[c->climate];
    for (int i = 0; i < 12; i++) {
        const unsigned int own = seed + 100u * (unsigned int) i;
        // broken blocks along the rim, on the face and fallen at the foot
        int part = i % 3;
        if (!find_ledge(c, own, part == 0 ? 0.56f : (part == 1 ? 0.3f : 0.1f), part == 0 ? 0.76f : (part == 1 ? 0.55f : 0.28f), &at)) {
            continue;
        }
        float r = (i < 5 ? 0.13f : 0.075f) * (0.75f + 0.6f * rnd(own, 90));
        int old = mesh_set_detail(m, i >= 5);
        rock_crag(m, at.x, at.y - 0.45f * r, at.z, r * 1.15f, r, r * (1.3f + 0.5f * rnd(own, 91)), color_vary(rnd(own, 92) < 0.22f ? rock[2] : color_mix(rock[1], rock[0], 1.35f * rnd(own, 93)), own, 0.1f), own);
        mesh_set_detail(m, old);
    }
    if (c->climate == 2) {
        if (find_ledge(c, seed + 5000u, 0.02f, 0.2f, &at)) {
            plant_reeds(m, at.x, at.y - 0.02f, at.z, 0.09f, 0.16f, 4, 0x6c6e34, seed);
        }
        return;
    }
    for (int i = 0; i < (c->climate ? 4 : 5); i++) {
        const unsigned int own = seed + 5000u + 100u * (unsigned int) i;
        int below = c->climate || i & 1;
        if (find_ledge(c, own, below ? 0.04f : 0.68f, below ? 0.26f : 0.9f, &at)) {
            int old = mesh_set_detail(m, i > 1);
            plant_reeds(m, at.x, at.y - 0.02f, at.z, 0.1f, c->climate ? 0.3f : 0.14f, c->climate ? 6 : 5, c->climate ? 0x6c6c1e : 0x5c7424, own);
            mesh_set_detail(m, old);
        }
    }
}

#define RAMP_FOOT 0.15f
#define RAMP_TOP 1.52f

float model_ramp_height(float along)
{
    float f = (along - RAMP_FOOT) / (RAMP_TOP - RAMP_FOOT);
    return MODEL_ELEVATION_HEIGHT * (f < 0 ? 0 : (f > 1 ? 1 : f));
}

void model_ramp(mesh *m, int towards, int climate, unsigned int seed)
{
    enum { STEPS = 12 };
    static const color_t STAIR[3] = { 0xccc6a8, 0xc4beac, 0xccc4a8 };
    const float H = MODEL_ELEVATION_HEIGHT, run = (RAMP_TOP - RAMP_FOOT) / STEPS;
    const color_t *rock = CLIFF[climate];
    int first = m->count;
    // rising towards +z, turned afterwards
    for (int i = 0; i < STEPS; i++) {
        float z0 = RAMP_FOOT + i * run, z1 = z0 + run, zm = z0 + 0.6f * run, y0 = H * i / STEPS, y1 = H * (i + 1) / STEPS;
        color_t c = color_vary(STAIR[climate], seed + (unsigned int) i, 0.05f);
        // the back of each step lies in the shade of the next
        // and its edge is worn dark, so that the steps show from above as well
        mesh_flat(m, 0, z0, 2, z0 + 0.3f * run, y1, PATTERN_COLOR(PATTERN_STONE, color_scale(c, 0.4f)));
        mesh_flat(m, 0, z0 + 0.3f * run, 2, zm, y1, PATTERN_COLOR(PATTERN_STONE, c));
        mesh_flat(m, 0, zm, 2, z1, y1, PATTERN_COLOR(PATTERN_STONE, i == STEPS - 1 ? c : color_scale(c, 0.42f)));
        mesh_quad_out(m, v3(0, y0, z0), v3(2, y0, z0), v3(2, y1, z0), v3(0, y1, z0), v3(1, y0, 2), PATTERN_COLOR(PATTERN_STONE, color_scale(c, 0.5f)));
        for (int k = 0; k < 2; k++) {
            float x = 2.0f * k;
            mesh_quad_out(m, v3(x, 0, z0), v3(x, 0, z1), v3(x, y1, z1), v3(x, y1, z0), v3(1, 0, 1), PATTERN_COLOR(PATTERN_CRAG, rock[1]));
        }
    }
    // paving before and after the stairs
    mesh_flat(m, 0, 0, 2, RAMP_FOOT, 0, COBBLES(0xb8ac8c));
    mesh_flat(m, 0, RAMP_TOP, 2, 2, H, COBBLES(0xb8ac8c));
    for (int k = 0; k < 2; k++) {
        float x = 2.0f * k;
        mesh_quad_out(m, v3(x, 0, RAMP_TOP), v3(x, 0, 2), v3(x, H, 2), v3(x, H, RAMP_TOP), v3(1, 0, 1), PATTERN_COLOR(PATTERN_CRAG, rock[1]));
    }
    const float side = 0.17f;
    // rocks along both sides, higher where the hill is
    for (int i = 0; i < 18; i++) {
        const unsigned int own = seed + 100u * (unsigned int) i;
        int right = i & 1;
        float z = 0.12f + 1.76f * ((i >> 1) + 0.7f * rnd(own, 1)) / 9, r = 0.1f + 0.05f * rnd(own, 2) + 0.02f * z;
        float x = right ? 2 - side * 0.5f : side * 0.5f;
        rock_crag(m, x, model_ramp_height(z) - 0.05f, z, r, r * 1.2f, r * (1.3f + 0.7f * rnd(own, 3)) + 0.05f, color_vary(color_mix(rock[1], rock[0], rnd(own, 4)), own, 0.1f), own);
    }
    // 0: towards +z, then towards -x, -z and +x, the order of the pictures
    for (int i = first; i < m->count; i++) {
        m->v[i].x -= 1;
        m->v[i].z -= 1;
    }
    settle(m, first, -towards * PI_F / 2, 1, 0, 1);
}

// ---------------------------------------------------------------------------------------------
// Meadows and grass

void model_meadow(mesh *m, int climate, int picture, unsigned int seed)
{
    static const color_t TALL[3] = { 0xc4a24c, 0xb8a24c, 0xb4a648 };
    // tall yellow grass: a few bunches at the edge of a meadow, all over the tile in the middle
    int bunches = picture < 4 ? 4 : (picture < 8 ? 9 : 16);
    for (int i = 0; i < bunches; i++) {
        const unsigned int own = seed + 100u * (unsigned int) i;
        float x, z;
        if (bunches == 16) {
            x = ((i & 3) + 0.2f + 0.6f * rnd(own, 1)) / 4;
            z = ((i >> 2) + 0.2f + 0.6f * rnd(own, 2)) / 4;
        } else {
            x = 0.1f + 0.8f * rnd(own, 1);
            z = 0.1f + 0.8f * rnd(own, 2);
        }
        int old = mesh_set_detail(m, i % 4 != 0);
        plant_reeds(m, x, -0.01f, z, 0.1f, 0.2f + 0.05f * rnd(own, 3), 3, color_vary(TALL[climate], own, 0.09f), own);
        mesh_set_detail(m, old);
    }
}

/** A few stones that lie in the grass */
static void pebbles(mesh *m, int count, float size, color_t c, unsigned int seed)
{
    for (int i = 0; i < count; i++) {
        const unsigned int own = seed + 31u * (unsigned int) i;
        float x = 0.08f + 0.84f * rnd(own, 1), z = 0.08f + 0.84f * rnd(own, 2), r = size * (0.6f + 0.8f * rnd(own, 3)), a = 6.28f * rnd(own, 4);
        vec3 p[4], top = v3(x + 0.2f * r, r * 0.75f, z);
        for (int k = 0; k < 4; k++) {
            p[k] = v3(x + r * 1.2f * cosf(a + k * 1.571f), -0.005f, z + r * sinf(a + k * 1.571f));
        }
        for (int k = 0; k < 4; k++) {
            mesh_tri_out(m, p[k], p[(k + 1) & 3], top, v3(x, 0, z), PATTERN_COLOR(PATTERN_STONE, color_vary(c, own + (unsigned int) k, 0.12f)));
        }
    }
}

void model_grass(mesh *m, int climate, int picture, unsigned int seed)
{
    static const color_t BLADE[3] = { 0x647c26, 0x44702a, 0x86844a };
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < (climate == 2 ? (seed % 5 == 0) : 3); i++) {
        const unsigned int own = seed + 100u * (unsigned int) i;
        plant_reeds(m, 0.08f + 0.84f * rnd(own, 1), -0.01f, 0.08f + 0.84f * rnd(own, 2), 0.06f, 0.08f + 0.06f * rnd(own, 3), 4, color_vary(BLADE[climate], own, 0.12f), own);
    }
    if (climate == 2) {
        pebbles(m, 5, 0.02f, 0xaaa088, seed);
    } else if (climate == 1 && picture >= 0) {
        pebbles(m, picture == 1 || picture == 3 ? 2 : 7, 0.026f, 0xccc8b8, seed);
    } else if (seed % 3 == 0) {
        pebbles(m, 2, 0.02f, 0xb0a890, seed);
    }
    mesh_set_detail(m, old);
    if (climate != 0 || picture < 0) {
        return;
    }
    // low plants of the second kind of grass
    static const signed char PLANTS[8][3][3] = { // x and z in hundredths; 1 sword leaves, 2 ferns, 3 low cushions, 4 bright leaves
        { { 48, 48, 1 } }, { { 38, 42, 2 }, { 66, 46, 1 }, { 60, 66, 4 } }, { { 38, 34, 3 }, { 48, 50, 3 }, { 70, 54, 2 } }, { { 40, 34, 4 }, { 56, 28, 4 } },
        { { 24, 30, 1 }, { 40, 56, 2 }, { 78, 50, 4 } }, { { 50, 48, 3 }, { 62, 38, 2 } }, { { 24, 64, 4 }, { 48, 36, 3 }, { 62, 62, 2 } }, { { 44, 26, 2 }, { 60, 64, 3 }, { 42, 58, 2 } }
    };
    for (int i = 0; i < 3; i++) {
        const signed char *p = PLANTS[picture & 7][i];
        const unsigned int own = seed + 700u + 100u * (unsigned int) i;
        float x = p[0] / 100.0f, z = p[1] / 100.0f;
        old = mesh_set_detail(m, i > 0);
        if (p[2] == 1) {
            plant_rosette(m, x, -0.005f, z, 0.13f, 0.18f, 9, 0.018f, 0x3c7a3c, 0x7aa858, own);
        } else if (p[2] == 2) {
            plant_reeds(m, x, -0.01f, z, 0.1f, 0.13f, 8, 0x3e7a2c, own);
        } else if (p[2] == 3) {
            plant_crown(m, CROWN_DOME, x, -0.02f, z, 0.11f, 0.11f, 0.09f, 0x3c4e1a, own);
        } else if (p[2] == 4) {
            plant_crown(m, CROWN_DOME, x, -0.02f, z, 0.1f, 0.08f, 0.07f, 0x54a424, own);
        }
        mesh_set_detail(m, old);
    }
}
