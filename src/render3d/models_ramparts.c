// City walls, towers and gatehouses of rough squared stone, from the game's pictures

#include "models_yards.h"

#define PI ((float) M_PI)
#define ASHLAR(c) PATTERN_COLOR(PATTERN_ROCK, c)
#define CAP PATTERN_COLOR(PATTERN_STONE, 0xf4ead0)
#define WALK_COLOR PATTERN_COLOR(PATTERN_PAVING, 0xf0dcb0)
#define YELLOW 0xd8bc6c
#define JOINT ASHLAR(0x786c54)

/** Opening in a wall face that its blocks keep clear of: hw to both sides of s, from y0, with a round top from `spring` on */
typedef struct {
    float s, hw, y0, spring;
} gap;

/** Colour of one squared stone: cream, grey, ochre and a few white ones, as the pictures mix them */
static color_t stone_color(unsigned int own)
{
    static const color_t MIX[10] = { 0xd4c8a8, 0xbcb298, 0xccb488, 0xdcd2b8, 0xb4a888, 0xccc0a0, 0xc0ac84, 0xe4dcc4, 0xaca490, 0xd4c094 };
    return ASHLAR(color_vary(MIX[(int) (rnd(own, 5) * 9.99f)], own, 0.05f));
}

static int in_gap(const gap *g, float a, float b, float ya, float yb)
{
    float d = fmaxf(a, fminf(b, g->s)) - g->s;
    return fabsf(d) < g->hw && yb > g->y0 && (ya < g->spring || hypotf(d, ya - g->spring) < g->hw);
}

/**
 * Face of rough squared stones from (x0, z0) to (x1, z1), looking along `out`. From afar it is one surface
 * with a pattern of stones; near by every stone stands out a little by itself.
 */
static void ashlar(mesh *m, float x0, float z0, float x1, float z1, vec3 out, float y0, float y1, const gap *gaps, int count, unsigned int seed)
{
    const float dx0 = x1 - x0, dz0 = z1 - z0, len = sqrtf(dx0 * dx0 + dz0 * dz0), dx = dx0 / len, dz = dz0 / len;
    const int rows = (int) ((y1 - y0) / 0.115f + 0.5f) > 0 ? (int) ((y1 - y0) / 0.115f + 0.5f) : 1;
    const float h = (y1 - y0) / rows;
    const vec3 in = v3((x0 + x1) / 2 - out.x, (y0 + y1) / 2, (z0 + z1) / 2 - out.z);
    int old = mesh_set_detail(m, 1);
    // the joints: dark behind the stones, but not where an opening is
    if (!count) {
        const float j = 0.0015f;
        mesh_quad_out(m, v3(x0 + out.x * j, y0, z0 + out.z * j), v3(x1 + out.x * j, y0, z1 + out.z * j), v3(x1 + out.x * j, y1, z1 + out.z * j), v3(x0 + out.x * j, y1, z0 + out.z * j), in, JOINT);
    }
    for (int row = 0; row < rows; row++) {
        float s = 0;
        for (int i = 0; s < len - 0.01f; i++) {
            unsigned int own = seed + (unsigned int) (row * 61 + i);
            float w = 0.09f + 0.075f * rnd(own, 1), d = 0.004f + 0.01f * rnd(own, 2);
            w = i == 0 && (row & 1) ? w * 0.6f : w;
            w = s + w > len - 0.06f ? len - s : w;
            const float e = 0.005f, a = s + e, b = s + w - e, ya = y0 + h * row + e, yb = y0 + h * (row + 1) - e - 0.006f * rnd(own, 3);
            s += w;
            int hidden = 0;
            for (int k = 0; k < count; k++) {
                hidden |= in_gap(&gaps[k], a, b, ya, yb);
            }
            if (hidden) {
                continue;
            }
            if (count) {
                // walls with openings have their joints stone by stone
                const float j = 0.0015f;
                mesh_quad_out(m, v3(x0 + dx * (a - e) + out.x * j, y0 + h * row, z0 + dz * (a - e) + out.z * j), v3(x0 + dx * (b + e) + out.x * j, y0 + h * row, z0 + dz * (b + e) + out.z * j), v3(x0 + dx * (b + e) + out.x * j, y0 + h * (row + 1), z0 + dz * (b + e) + out.z * j), v3(x0 + dx * (a - e) + out.x * j, y0 + h * (row + 1), z0 + dz * (a - e) + out.z * j), in, JOINT);
            }
#define AT(q, y, k) v3(x0 + dx * (q) + out.x * (k), (y), z0 + dz * (q) + out.z * (k))
            color_t c = stone_color(own);
            mesh_quad_out(m, AT(a, ya, d), AT(b, ya, d), AT(b, yb, d), AT(a, yb, d), in, c);
            mesh_quad_out(m, AT(a, yb, d), AT(b, yb, d), AT(b, yb, 0), AT(a, yb, 0), AT(a, ya, 0), color_scale(c, 0.98f));
#undef AT
        }
    }
    mesh_set_detail(m, old);
}

static color_t wall_color(unsigned int seed)
{
    return MASONRY(color_vary(0xb8ac90, seed, 0.02f));
}

/** A face with its surface and its stones */
static void face_wall(mesh *m, float x0, float z0, float x1, float z1, vec3 out, float y0, float y1, const gap *gaps, int count, unsigned int seed)
{
    mesh_quad_out(m, v3(x0, y0, z0), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z0), v3((x0 + x1) / 2 - out.x, (y0 + y1) / 2, (z0 + z1) / 2 - out.z), wall_color(seed));
    ashlar(m, x0, z0, x1, z1, out, y0, y1, gaps, count, seed);
}

/** Merlon of a few stones with a pale cap, its edges worn off */
static void merlon(mesh *m, float x, float z, float hx, float hz, float y0, float y1, unsigned int seed)
{
    const float y = y1 - 0.045f, e = 0.01f, b = 0.022f, yb = y1 - 0.016f;
    const color_t cap = color_vary(CAP, seed + 1, 0.05f);
    mesh_box_c(m, x, z, hx, hz, y0, y, wall_color(seed), CAP);
    mesh_box_c(m, x, z, hx + e, hz + e, y, yb, color_scale(cap, 0.94f), cap);
    mesh_flat(m, x - hx - e + b, z - hz - e + b, x + hx + e - b, z + hz + e - b, y1, cap);
    for (int i = 0; i < 4; i++) {
        // the bevel
        const float sx = i == 1 ? 1.0f : (i == 3 ? -1.0f : 0), sz = i == 0 ? 1.0f : (i == 2 ? -1.0f : 0), ox = hx + e, oz = hz + e;
        const vec3 p = v3(x + (sx ? sx * ox : -ox), yb, z + (sz ? sz * oz : -oz)), q = v3(x + (sx ? sx * ox : ox), yb, z + (sz ? sz * oz : oz));
        const vec3 r = v3(x + (sx ? sx * (ox - b) : ox - b), y1, z + (sz ? sz * (oz - b) : oz - b)), t = v3(x + (sx ? sx * (ox - b) : -ox + b), y1, z + (sz ? sz * (oz - b) : -oz + b));
        mesh_quad_out(m, p, q, r, t, v3(x, y0, z), color_scale(cap, 0.97f));
    }
    ashlar(m, x - hx, z + hz, x + hx, z + hz, v3(0, 0, 1), y0, y, 0, 0, seed + 3);
    ashlar(m, x - hx, z - hz, x + hx, z - hz, v3(0, 0, -1), y0, y, 0, 0, seed + 5);
    ashlar(m, x + hx, z - hz, x + hx, z + hz, v3(1, 0, 0), y0, y, 0, 0, seed + 7);
    ashlar(m, x - hx, z - hz, x - hx, z + hz, v3(-1, 0, 0), y0, y, 0, 0, seed + 9);
}

// ---------------------------------------------------------------------------------------------
// Walls: solid between the middles of the tiles, 2t thick where they are one tile wide

#define T 0.125f
#define COPING 1.06f // top of a wall without merlons
#define SILL 0.87f   // between the merlons
#define WALK MODEL_WALL_WALK

enum { HOLE, NARROW, WALKWAY, EDGE, CRENEL };

static float top_of(int cell)
{
    return cell == HOLE ? 0 : (cell == WALKWAY ? WALK : (cell == CRENEL ? SILL : COPING));
}

/** Doorway from the walk of the wall into a tower: grey frame, dark passage, a door that stands open */
static void wall_door(mesh *m, float x, float z, float yaw)
{
    int first = m->count;
    const float hw = 0.085f, h = 0.2f;
    const color_t frame = ROCKY(0x98968a);
    // a shallow portal of stone, which also closes the arrow window behind it
    mesh_box(m, -0.24f, 0, 0.44f, 0.24f, 0.4f, 0.49f, wall_color(3), CAP);
    ashlar(m, -0.24f, 0.49f, 0.24f, 0.49f, v3(0, 0, 1), 0, 0.4f, &(gap) { 0.24f, hw + 0.03f, 0, h }, 1, 77);
    mesh_box(m, -0.26f, 0.4f, 0.44f, 0.26f, 0.435f, 0.51f, color_scale(CAP, 0.94f), CAP);
    arched(m, 0, 0.5f, 0.5f, 0, 0, h, hw + 0.035f, 0.012f, frame);
    arched(m, 0, 0.5f, 0.5f, 0, 0, h, hw, 0.016f, DARK);
    int old = mesh_set_detail(m, 1);
    for (int s = -1; s <= 1; s += 2) {
        mesh_box(m, s > 0 ? hw : -hw - 0.035f, 0, 0.5f, s > 0 ? hw + 0.035f : -hw, h, 0.545f, frame, color_scale(frame, 1.1f));
    }
    for (int i = 0; i < 7; i++) {
        float a = PI * i / 7, b = PI * (i + 1) / 7 - 0.05f, r = hw + 0.018f;
        decor_beam(m, v3(r * cosf(a), h + r * sinf(a), 0.522f), v3(r * cosf(b), h + r * sinf(b), 0.522f), 0.036f, color_vary(frame, (unsigned int) i, 0.06f));
    }
    mesh_box(m, -hw - 0.01f, 0, 0.5f, hw + 0.01f, 0.012f, 0.56f, frame, CAP);
    decor_board(m, v3(-hw + 0.004f, h * 0.6f, 0.52f), v3(-hw - 0.005f, h * 0.6f, 0.52f + 1.6f * hw), 0.012f, h * 1.15f, TIMBER(0x6c3c20));
    mesh_set_detail(m, old);
    settle(m, first, yaw, x - 0.44f * sinf(yaw), WALK, z - 0.44f * cosf(yaw));
}

void model_wall(mesh *m, int joined, int towers, unsigned int seed)
{
    // the neighbours, north first and then clockwise: whether a wall or a tower stands there
#define JOINED(k) ((joined >> ((k) & 7)) & 1)
    int cell[3][3] = { { 0 } }; // by x and z: the corners of the tile, the arms to its sides, its middle
    int closed[4] = { 0 };      // the wall ends inside the tile on this side
    static const int CX[8] = { 1, 2, 2, 2, 1, 0, 0, 0 }, CZ[8] = { 0, 0, 1, 2, 2, 2, 1, 0 };
    float X[4] = { 0, 0.5f - T, 0.5f + T, 1 }, Z[4] = { 0, 0.5f - T, 0.5f + T, 1 };
    int arms = 0, corners = 0;
    for (int k = 1; k < 8; k += 2) {
        if (JOINED(k - 1) && JOINED(k) && JOINED(k + 1)) {
            cell[CX[k]][CZ[k]] = WALKWAY;
            corners++;
        }
    }
    for (int k = 0; k < 8; k += 2) {
        if (JOINED(k)) {
            int before = cell[CX[(k + 7) & 7]][CZ[(k + 7) & 7]] != HOLE, after = cell[CX[k + 1]][CZ[k + 1]] != HOLE;
            // outside is north or west of it: merlons
            int open_north_or_west = k == 0 || k == 4 ? (k == 0 ? !before : !after) : (k == 2 ? !before : !after);
            cell[CX[k]][CZ[k]] = before && after ? WALKWAY : (!before && !after ? NARROW : (open_north_or_west ? CRENEL : EDGE));
            arms++;
        }
    }
    if (corners == 4) {
        cell[1][1] = WALKWAY;
    } else if (!corners) {
        cell[1][1] = NARROW;
    } else {
        // the edge that goes on here; the coping wins where both kinds meet
        cell[1][1] = CRENEL;
        for (int k = 0; k < 8; k += 2) {
            if (cell[CX[k]][CZ[k]] == EDGE || cell[CX[k]][CZ[k]] == NARROW) {
                cell[1][1] = EDGE;
            }
        }
    }
    if (!arms) {
        // a wall by itself: a pier in the shape of a cross
        for (int k = 0; k < 8; k += 2) {
            cell[CX[k]][CZ[k]] = NARROW;
            closed[k / 2] = 1;
        }
        X[0] = Z[0] = 0.16f, X[3] = Z[3] = 0.84f;
    } else if (arms == 1) {
        // the end of a wall goes on a little past the middle of its tile
        for (int k = 0; k < 8; k += 2) {
            if (JOINED(k)) {
                int o = (k + 4) & 7;
                cell[CX[o]][CZ[o]] = NARROW;
                closed[o / 2] = 1;
                if (o == 0) Z[0] = 0.5f - T - 0.12f;
                if (o == 2) X[3] = 0.5f + T + 0.12f;
                if (o == 4) Z[3] = 0.5f + T + 0.12f;
                if (o == 6) X[0] = 0.5f - T - 0.12f;
            }
        }
    }
    // tops
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            const int c = cell[i][j];
            if (c != HOLE) {
                mesh_flat(m, X[i], Z[j], X[i + 1], Z[j + 1], top_of(c), c == WALKWAY ? WALK_COLOR : color_scale(CAP, c == CRENEL ? 0.88f : 1.0f));
            }
        }
    }
    // faces: along every line of the grid, joined where they go on
    for (int d = 0; d < 4; d++) {
        const int along_x = !(d & 1), step = d == 1 || d == 2 ? 1 : -1; // north, east, south, west
        const vec3 out = v3(along_x ? 0 : step, 0, along_x ? step : 0);
        for (int line = 0; line < 3; line++) {
            for (int i = 0; i < 3; i++) {
                const int c = along_x ? cell[i][line] : cell[line][i], n = line + step, at_border = n < 0 || n > 2;
                const int next = at_border ? HOLE : (along_x ? cell[i][n] : cell[n][i]);
                const float h0 = top_of(next), h1 = top_of(c);
                if (c == HOLE || h1 <= h0 || (at_border && !closed[d])) {
                    continue;
                }
                int end = i;
                while (end < 2) {
                    const int c2 = along_x ? cell[end + 1][line] : cell[line][end + 1], n2 = at_border ? HOLE : (along_x ? cell[end + 1][n] : cell[n][end + 1]);
                    if (c2 == HOLE || top_of(c2) != h1 || top_of(n2) != h0) {
                        break;
                    }
                    end++;
                }
                const float *A = along_x ? X : Z, *B = along_x ? Z : X, w = B[step > 0 ? line + 1 : line], a = A[i], b = A[end + 1];
                const unsigned int own = seed + 700u * (unsigned int) (d * 3 + line) + 90u * (unsigned int) i;
                if (along_x) face_wall(m, a, w, b, w, out, h0, h1 - (h1 == COPING ? 0.045f : 0), 0, 0, own);
                else face_wall(m, w, a, w, b, out, h0, h1 - (h1 == COPING ? 0.045f : 0), 0, 0, own);
                if (h1 == COPING) {
                    // slabs of the coping stand out over the face
                    const int count = (int) ((b - a) / 0.2f + 0.7f) > 0 ? (int) ((b - a) / 0.2f + 0.7f) : 1;
                    for (int k = 0; k < count; k++) {
                        const float p = a + (b - a) * k / count, q = a + (b - a) * (k + 1) / count - (count > 1 ? 0.004f : 0), wo = w + step * 0.014f, y = h1 - 0.045f, yt = h1 + 0.005f + 0.005f * rnd(own, 20 + k), wi = w - step * 0.12f;
                        const color_t cap = color_vary(CAP, own + (unsigned int) k, 0.06f);
#define P(s, y, w) (along_x ? v3(s, y, w) : v3(w, y, s))
                        const vec3 in = P((p + q) / 2, y - 0.5f, w - step);
                        mesh_quad_out(m, P(p, y, wo), P(q, y, wo), P(q, yt, wo), P(p, yt, wo), in, color_scale(cap, 0.94f));
                        mesh_quad_out(m, P(p, yt, wo), P(q, yt, wo), P(q, yt, wi), P(p, yt, wi), P(p, 0, w), cap);
                        mesh_quad_out(m, P(p, y, w), P(q, y, w), P(q, y, wo), P(p, y, wo), P(p, 2, w), color_scale(cap, 0.6f));
#undef P
                    }
                }
                i = end;
            }
        }
    }
    // merlons
    for (int k = 0; k < 8; k += 2) {
        const int i = CX[k], j = CZ[k];
        if (cell[i][j] == CRENEL) {
            const int along_z = k == 0 || k == 4;
            const float s = k == 2 || k == 4 ? 0.77f : 0.23f;
            merlon(m, along_z ? 0.5f : s, along_z ? s : 0.5f, along_z ? T : 0.085f, along_z ? 0.085f : T, SILL, SILL + 0.16f, seed + 9000 + (unsigned int) k);
        }
    }
    if (cell[1][1] == CRENEL && !(cell[1][0] == CRENEL && cell[1][2] == CRENEL) && !(cell[0][1] == CRENEL && cell[2][1] == CRENEL)) {
        merlon(m, 0.5f, 0.5f, T, T, SILL, SILL + 0.18f, seed + 9020);
    }
    // flagstones of the walk, sand between them
    int old = mesh_set_detail(m, 1);
    for (int k = 1; k < 8; k += 2) {
        if (cell[CX[k]][CZ[k]] == HOLE) {
            continue;
        }
        const float x0 = CX[k] ? 0.5f : 0, z0 = CZ[k] ? 0.5f : 0;
        for (int i = 0; i < 12; i++) {
            const unsigned int own = seed + 9100 + (unsigned int) (k * 16 + i);
            const float w = 0.1f + 0.05f * rnd(own, 1), d = 0.05f + 0.03f * rnd(own, 2), x = x0 + 0.005f + 0.166f * (i % 3) + 0.03f * rnd(own, 3), z = z0 + 0.008f + 0.125f * (i / 3) + 0.03f * rnd(own, 4);
            mesh_flat(m, x, z, fminf(x + w, x0 + 0.5f), fminf(z + d, z0 + 0.5f), WALK + 0.003f, PATTERN_COLOR(PATTERN_STONE, color_vary(rnd(own, 6) < 0.72f ? 0xfcf4d8 : 0xe4c888, own, 0.06f)));
        }
    }
    mesh_set_detail(m, old);
    // doors into the towers, in the middle of the walk that leads up to them
    for (int k = 0; k < 8; k += 2) {
        const int to_south = k == 2 || k == 6; // the walk is this tile and the one south of it, else the one east
        const int side = k == 2 ? 3 : (k == 6 ? 5 : (k == 0 ? 1 : 3));
        if (((towers >> k) & 1) && ((towers >> side) & 1) && cell[CX[side]][CZ[side]] == WALKWAY) {
            const float at = k == 2 || k == 4 ? 1.02f : -0.02f;
            wall_door(m, to_south ? at : 1, to_south ? 1 : at, k == 0 ? 0 : (k == 2 ? -PI / 2 : (k == 4 ? PI : PI / 2)));
        }
    }
#undef JOINED
}

// ---------------------------------------------------------------------------------------------
// Tower and gatehouse

/** Arrow window: a pale stone frame with a round top round a dark opening, on a face of the block hx by hz round the origin */
static void slit(mesh *m, int face, float hx, float hz, float s, float y)
{
    const float hw = 0.055f, h = 0.19f;
    const color_t frame = ROCKY(0xe0e4d4);
    arched(m, face, hx, hz, s, y - 0.012f, y + h, hw + 0.026f, 0.016f, frame);
    arched(m, face, hx, hz, s, y, y + h, hw, 0.024f, DARK);
    int old = mesh_set_detail(m, 1);
    on_wall(m, face, hx, hz, s, hw + 0.04f, y - 0.035f, y - 0.008f, 0.03f, frame);
    on_wall(m, face, hx, hz, s, 0.006f, y, y + h + 0.045f, 0.028f, 0x3c3428);
    on_wall(m, face, hx, hz, s, hw, y + 0.1f, y + 0.112f, 0.028f, 0x3c3428);
    mesh_set_detail(m, old);
}

#define SLIT_GAP(s, y) { s, 0.081f, (y) - 0.03f, (y) + 0.19f }

/** The four faces of a block round the origin, each with room for an arrow window `at` beside its middle and y high */
static void block_faces(mesh *m, float hx, float hz, float y0, float y1, const float *at, float y, unsigned int seed)
{
    const gap g[4] = { SLIT_GAP(hx + at[0], y), SLIT_GAP(hz + at[1], y), SLIT_GAP(hx + at[2], y), SLIT_GAP(hz + at[3], y) };
    face_wall(m, -hx, hz, hx, hz, v3(0, 0, 1), y0, y1, &g[0], 1, seed + 1000);
    face_wall(m, hx, -hz, hx, hz, v3(1, 0, 0), y0, y1, &g[1], 1, seed + 3000);
    face_wall(m, -hx, -hz, hx, -hz, v3(0, 0, -1), y0, y1, &g[2], 1, seed + 5000);
    face_wall(m, -hx, -hz, -hx, hz, v3(-1, 0, 0), y0, y1, &g[3], 1, seed + 7000);
}

/**
 * Parapet and deck on a block round the origin: sill at y, a deck of planks 0.24 below it, merlons at the
 * corners with nx (along x) and nz (along z) between them; planks along x or along z
 */
static void battlement(mesh *m, float hx, float hz, float y, int nx, int nz, int planks_along_x, unsigned int seed)
{
    const float t = 0.15f, deck = y - 0.24f, ix = hx - t, iz = hz - t;
    const color_t pale = color_scale(CAP, 0.86f);
    mesh_flat(m, -hx, -hz, hx, -iz, y, pale);
    mesh_flat(m, -hx, iz, hx, hz, y, pale);
    mesh_flat(m, -hx, -iz, -ix, iz, y, pale);
    mesh_flat(m, ix, -iz, hx, iz, y, pale);
    // inner faces of the parapet
    face_wall(m, -ix, -iz, ix, -iz, v3(0, 0, 1), deck, y, 0, 0, seed + 11);
    face_wall(m, -ix, iz, ix, iz, v3(0, 0, -1), deck, y, 0, 0, seed + 311);
    face_wall(m, -ix, -iz, -ix, iz, v3(1, 0, 0), deck, y, 0, 0, seed + 611);
    face_wall(m, ix, -iz, ix, iz, v3(-1, 0, 0), deck, y, 0, 0, seed + 911);
    // the deck: planks with dark joints
    mesh_flat(m, -ix, -iz, ix, iz, deck, BOARDS(0x6c5430));
    const float wide = planks_along_x ? 2 * iz : 2 * ix, len = planks_along_x ? ix : iz;
    const int planks = (int) (wide / 0.095f);
    for (int i = 0; i < planks; i++) {
        const unsigned int own = seed + 1300 + (unsigned int) i;
        const float a = -wide / 2 + wide * i / planks + 0.006f, b = -wide / 2 + wide * (i + 1) / planks - 0.006f, top = deck + 0.02f + 0.008f * rnd(own, 1), cut = -len + 2 * len * (0.3f + 0.4f * rnd(own, 2));
        for (int k = 0; k < 2; k++) {
            const float p = k ? cut + 0.004f : -len, q = k ? len : cut - 0.004f;
            const color_t c = TIMBER(color_vary(0xa8844c, own + 60 * (unsigned int) k, 0.13f));
            if (planks_along_x) mesh_box(m, p, deck, a, q, top, b, color_scale(c, 0.6f), c);
            else mesh_box(m, a, deck, p, b, top, q, color_scale(c, 0.6f), c);
        }
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 16; i++) {
        // stains and nails
        const unsigned int own = seed + 1500 + (unsigned int) i;
        const float x = ix * (1.8f * rnd(own, 1) - 0.9f), z = iz * (1.8f * rnd(own, 2) - 0.9f);
        mesh_flat(m, x, z, x + 0.012f, z + 0.012f, deck + 0.0295f, 0x3c2c1c);
    }
    mesh_set_detail(m, old);
    // merlons: one on each corner, the others between them
    const float mt = 0.075f, ml = 0.105f, rise = 0.19f;
    for (int side = 0; side < 2; side++) {
        const float z = side ? hz - mt : -hz + mt, x = side ? hx - mt : -hx + mt;
        for (int i = 1; i <= nx; i++) {
            merlon(m, -hx + mt + (2 * hx - 2 * mt) * i / (nx + 1), z, nx == 1 ? 1.7f * ml : ml, mt, y, y + rise, seed + 1700 + (unsigned int) (side * 20 + i));
        }
        for (int i = 1; i <= nz; i++) {
            merlon(m, x, -hz + mt + (2 * hz - 2 * mt) * i / (nz + 1), mt, nz == 1 ? 1.7f * ml : ml, y, y + rise, seed + 1800 + (unsigned int) (side * 20 + i));
        }
        for (int k = 0; k < 2; k++) {
            merlon(m, x, k ? hz - mt : -hz + mt, 0.09f, 0.09f, y, y + rise + 0.02f, seed + 1900 + (unsigned int) (side * 2 + k));
        }
    }
}

void models_tower(mesh *m, unsigned int seed)
{
    const float h = 0.99f, sill = 1.46f, y = 0.74f;
    static const float AT[4] = { -0.13f, 0.13f, -0.1f, 0.1f };
    int first = m->count;
    block_faces(m, h, h, 0, sill, AT, y, seed);
    for (int face = 0; face < 4; face++) {
        slit(m, face, h, h, AT[face], y);
    }
    battlement(m, h, h, sill, 3, 3, 0, seed + 20000);
    // a step for the archers along the west side, wooden stairs up to it
    const float ix = h - 0.15f, deck = sill - 0.24f;
    box(m, -ix, deck, -ix, -ix + 0.15f, deck + 0.12f, ix, wall_color(seed + 2));
    ashlar(m, -ix + 0.15f, -ix, -ix + 0.15f, ix, v3(1, 0, 0), deck, deck + 0.12f, 0, 0, seed + 23000);
    mesh_flat(m, -ix, -ix, -ix + 0.15f, ix, deck + 0.121f, color_scale(CAP, 0.9f));
    for (int i = 0; i < 3; i++) {
        const float x = -ix + 0.15f + 0.11f * i;
        const color_t c = TIMBER(color_vary(0xa8844c, seed + 24000 + (unsigned int) i, 0.08f));
        box(m, x, deck + 0.01f, -ix + 0.02f, x + 0.115f, deck + 0.105f - 0.032f * i, -ix + 0.4f, c);
    }
    // a coil of rope, a heap of stones, javelins against the parapet
    for (int i = 0; i < 9; i++) {
        const unsigned int own = seed + 25000 + (unsigned int) i;
        rock(m, 0.66f + 0.09f * (i % 3) - 0.03f * (i / 6), deck + 0.015f + (i > 5 ? 0.055f : 0), -0.7f + 0.09f * (i / 3 % 2) + (i > 5 ? 0.04f : 0), 0.045f, 0.075f, color_vary(0xb0a894, own, 0.08f), own);
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 5; i++) {
        decor_beam(m, v3(0.1f + 0.075f * i, deck + 0.02f, -ix + 0.1f), v3(0.12f + 0.07f * i, deck + 0.44f, -ix + 0.01f), 0.012f, 0xb08c58);
    }
    mesh_set_detail(m, old);
    settle(m, first, 0, 1, 0, 1);
}

/** Pier of yellow stones, one over another, uneven in width; (x, z) its middle, hx and hz its half sides */
static void yellow_pier(mesh *m, float x, float z, float hx, float hz, float y0, float y1, unsigned int seed)
{
    const int n = (int) ((y1 - y0) / 0.095f + 0.5f);
    mesh_box_c(m, x, z, hx - 0.006f, hz - 0.006f, y0, y1, ASHLAR(color_scale(YELLOW, 0.62f)), YELLOW);
    for (int i = 0; i < n; i++) {
        const unsigned int own = seed + (unsigned int) i;
        const float a = y0 + (y1 - y0) * i / n + 0.005f, b = y0 + (y1 - y0) * (i + 1) / n - 0.005f, e = i & 1 ? 0.012f : 0;
        const color_t c = ASHLAR(color_vary(i % 3 ? YELLOW : 0xe8d490, own, 0.08f));
        mesh_box_c(m, x, z, hx + e, hz + e, a, b, c, color_scale(c, 1.1f));
    }
}

void models_gatehouse(mesh *m, unsigned int seed)
{
    // two passages along z through a block a little shallower than the plot, under one storey with a deck
    const float cx = 1, cz = 1.09f, hx = 0.97f, hz = 0.63f, sill = 1.43f, spring = 0.38f, wy = 0.93f;
    static const float MID[2] = { -0.465f, 0.465f };
    const float r = 0.345f, storey = 0.8f;
    enum { N = 12 };
    mesh_flat(m, 0, 0, 2, 2, 0.004f, COBBLES(color_vary(0xa49c94, seed + 2, 0.03f)));
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 70; i++) {
        const unsigned int own = seed + 100 + (unsigned int) i;
        const float x = 0.06f + 1.88f * rnd(own, 1), z = 0.06f + 1.88f * rnd(own, 2);
        if (fabsf(z - cz) > hz + 0.05f || fabsf(fabsf(x - cx) - 0.465f) < 0.3f) {
            rock(m, x, 0.004f, z, 0.03f + 0.025f * rnd(own, 3), 0.012f + 0.01f * rnd(own, 4), color_vary(i % 3 ? 0xb8b0a8 : 0x88807c, own, 0.08f), own);
        }
    }
    mesh_set_detail(m, old);
    int first = m->count;
    const gap front[4] = { { MID[0], r + 0.07f, 0, spring }, { MID[1], r + 0.07f, 0, spring }, SLIT_GAP(-0.43f, 0.93f), SLIT_GAP(0.43f, 0.93f) };
    for (int side = -1; side <= 1; side += 2) {
        // the fronts: the wall over the arches, a ring of yellow stones round each
        const float yaw = side > 0 ? 0 : PI;
        int part = m->count;
        mesh_quad_out(m, v3(-hx, storey, hz), v3(hx, storey, hz), v3(hx, sill, hz), v3(-hx, sill, hz), v3(0, 1, 0), wall_color(seed));
        for (int i = 0; i < 2; i++) {
            for (int k = 0; k < N; k++) {
                const float a = PI * k / N, b = PI * (k + 1) / N, r1 = r + 0.062f, w = 0.022f;
                const float xa = MID[i] + r * cosf(a), xb = MID[i] + r * cosf(b), ya = spring + r * sinf(a), yb = spring + r * sinf(b);
                mesh_quad_out(m, v3(xa, ya, hz), v3(xb, yb, hz), v3(xb, storey, hz), v3(xa, storey, hz), v3(MID[i], 0.5f, 0), wall_color(seed));
                const color_t c = ASHLAR(color_vary(k & 1 ? YELLOW : 0xc4a454, seed + 300 + (unsigned int) (i * 20 + k), 0.06f));
                const float oa = MID[i] + r1 * cosf(a), ob = MID[i] + r1 * cosf(b), pa = spring + r1 * sinf(a), pb = spring + r1 * sinf(b);
                mesh_quad_out(m, v3(xa, ya, hz + w), v3(xb, yb, hz + w), v3(ob, pb, hz + w), v3(oa, pa, hz + w), v3(MID[i], spring, 0), c);
                mesh_quad_out(m, v3(oa, pa, hz + w), v3(ob, pb, hz + w), v3(ob, pb, hz), v3(oa, pa, hz), v3(MID[i], spring, hz), color_scale(c, 1.1f));
                mesh_quad_out(m, v3(xa, ya, hz + w), v3(xb, yb, hz + w), v3(xb, yb, hz - 0.1f), v3(xa, ya, hz - 0.1f), v3(MID[i] + 2 * r * cosf(a + 0.1f), spring + 2 * r * sinf(a + 0.1f), hz), color_scale(c, 0.6f));
            }
        }
        for (int i = -1; i <= 1; i++) {
            // what stands beside and between the arches
            const float a = i < 0 ? -hx : (i ? MID[1] + r : MID[0] + r), b = i < 0 ? MID[0] - r : (i ? hx : MID[1] - r);
            mesh_quad_out(m, v3(a, 0, hz), v3(b, 0, hz), v3(b, storey, hz), v3(a, storey, hz), v3((a + b) / 2, 0.5f, 0), wall_color(seed));
        }
        ashlar(m, -hx, hz, hx, hz, v3(0, 0, 1), 0, sill, (const gap[]) { { front[0].s + hx, front[0].hw, 0, spring }, { front[1].s + hx, front[1].hw, 0, spring },
            { front[2].s + hx, front[2].hw, front[2].y0, front[2].spring }, { front[3].s + hx, front[3].hw, front[3].y0, front[3].spring } }, 4, seed + 400 + 4000u * (unsigned int) (side > 0));
        slit(m, 0, hx, hz, -0.43f, wy);
        slit(m, 0, hx, hz, 0.43f, wy);
        // small stones that stand out under the sill
        old = mesh_set_detail(m, 1);
        for (int i = 0; i < 9; i++) {
            on_wall(m, 0, hx, hz, -0.8f + 0.2f * i, 0.03f, sill - 0.05f, sill - 0.012f, 0.028f, stone_color(seed + 380 + (unsigned int) i));
        }
        mesh_set_detail(m, old);
        yellow_pier(m, 0, hz + 0.004f, 0.105f, 0.035f, 0, spring + 0.06f, seed + 500);
        settle(m, part, yaw, 0, 0, 0);
    }
    for (int k = 0; k < 4; k++) {
        // pillars of yellow stone up the corners
        const float x = k & 1 ? hx - 0.055f : -hx + 0.055f, z = k & 2 ? hz - 0.02f : -hz + 0.02f;
        yellow_pier(m, x, z, 0.066f, 0.052f, 0, sill + 0.02f, seed + 600 + 40u * (unsigned int) k);
    }
    // the sides without openings
    face_wall(m, hx, hz, hx, -hz, v3(1, 0, 0), 0, sill, 0, 0, seed + 12000);
    face_wall(m, -hx, -hz, -hx, hz, v3(-1, 0, 0), 0, sill, 0, 0, seed + 14000);
    // inside the passages: walls and a vault, dark
    const color_t inner = MASONRY(0x7c7464);
    for (int i = 0; i < 2; i++) {
        for (int s = -1; s <= 1; s += 2) {
            const float x = MID[i] + s * r;
            mesh_quad_out(m, v3(x, 0, -hz), v3(x, 0, hz), v3(x, spring, hz), v3(x, spring, -hz), v3(x + s, 0.2f, 0), inner);
            ashlar(m, x, -hz + 0.05f, x, hz - 0.05f, v3((float) -s, 0, 0), 0, spring, 0, 0, seed + 15000 + 800u * (unsigned int) (i * 2 + (s > 0)));
        }
        for (int k = 0; k < N; k++) {
            const float a = PI * k / N, b = PI * (k + 1) / N;
            mesh_quad_out(m, v3(MID[i] + r * cosf(a), spring + r * sinf(a), -hz), v3(MID[i] + r * cosf(b), spring + r * sinf(b), -hz), v3(MID[i] + r * cosf(b), spring + r * sinf(b), hz), v3(MID[i] + r * cosf(a), spring + r * sinf(a), hz),
                v3(MID[i] + 2 * r * cosf((a + b) / 2), spring + 2 * r * sinf((a + b) / 2), 0), color_vary(color_scale(inner, 0.85f), seed + 700 + (unsigned int) k, 0.05f));
        }
        // the leaves of the gate stand open against the walls
        for (int s = -1; s <= 1; s += 2) {
            const float x = MID[i] + s * (r - 0.03f);
            decor_board(m, v3(x, 0.27f, hz - 0.32f), v3(x, 0.27f, hz - 0.62f), 0.03f, 0.5f, TIMBER(0x70482c));
            old = mesh_set_detail(m, 1);
            for (int k = 0; k < 2; k++) {
                decor_board(m, v3(x - s * 0.018f, 0.12f + 0.28f * k, hz - 0.33f), v3(x - s * 0.018f, 0.12f + 0.28f * k, hz - 0.61f), 0.008f, 0.03f, 0x3c3c40);
            }
            mesh_set_detail(m, old);
        }
    }
    battlement(m, hx, hz, sill, 3, 1, 1, seed + 20000);
    settle(m, first, 0, cx, 0, cz);
}
