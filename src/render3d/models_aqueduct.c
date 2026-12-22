// Aqueducts after the game's pictures: a channel on slim pillars with a foot and a capital, and a row of brackets
// that hang from the channel, two for each pillar. Where a road passes, the pillar in the middle is left out.

#include "models_internal.h"

#include "models_dwellings.h"

#define HALF 0.125f      // half the width of the channel with its walls
#define CHANNEL 0.075f   // half the width of the water
#define PILLAR 0.075f    // half the width of a pillar
#define CAPITAL 0.6f     // where the pillars end
#define CORE 0.8f        // where the walls of the channel begin

#define LIT PATTERN_COLOR(PATTERN_STONE, 0xb0aa80)
#define SIDE MASONRY(0x9c966e)
#define SHADE PATTERN_COLOR(PATTERN_STONE, 0x3c3a2a)
#define RIM PATTERN_COLOR(PATTERN_STONE, 0xd8d2a2)
#define FLOW PATTERN_COLOR(PATTERN_WATER, 0x4a68b8)

static const int DX[4] = { 0, 1, 0, -1 }, DZ[4] = { -1, 0, 1, 0 };

/** The point `u` from the middle of the tile towards side d, `w` to the side */
static vec3 at(int d, float u, float y, float w)
{
    return v3(0.5f + DX[d] * u - DZ[d] * w, y, 0.5f + DZ[d] * u + DX[d] * w);
}

/** A block round (u, w) whose top may have another size and place than its foot */
static void block(mesh *m, int d, float u0, float w0, float hu0, float hw0, float y0, float u1, float w1, float hu1,
    float hw1, float y1, color_t c, color_t top)
{
    static const int SU[5] = { -1, 1, 1, -1, -1 }, SW[5] = { -1, -1, 1, 1, -1 };
    vec3 in = at(d, (u0 + u1) / 2, (y0 + y1) / 2, (w0 + w1) / 2);
    for (int i = 0; i < 4; i++) {
        mesh_quad_out(m, at(d, u0 + SU[i] * hu0, y0, w0 + SW[i] * hw0), at(d, u0 + SU[i + 1] * hu0, y0, w0 + SW[i + 1] * hw0),
            at(d, u1 + SU[i + 1] * hu1, y1, w1 + SW[i + 1] * hw1), at(d, u1 + SU[i] * hu1, y1, w1 + SW[i] * hw1), in, c);
    }
    if (top) {
        mesh_quad_out(m, at(d, u1 - hu1, y1, w1 - hw1), at(d, u1 + hu1, y1, w1 - hw1), at(d, u1 + hu1, y1, w1 + hw1),
            at(d, u1 - hu1, y1, w1 + hw1), in, top);
    }
}

/** `along`: half its width along the channel */
static void pillar(mesh *m, int d, float u, float along)
{
    const float foot = along * 1.35f, wide = PILLAR + 0.005f;
    block(m, d, u, 0, foot, wide + 0.035f, 0, u, 0, foot - 0.004f, wide + 0.029f, 0.11f, SIDE, 0);
    block(m, d, u, 0, foot - 0.004f, wide + 0.029f, 0.11f, u, 0, along, wide, 0.15f, LIT, 0);
    block(m, d, u, 0, along, wide, 0.15f, u, 0, along * 0.92f, PILLAR, 0.5f, SIDE, 0);
    block(m, d, u, 0, along * 1.15f, PILLAR + 0.014f, 0.5f, u, 0, along * 1.15f, PILLAR + 0.014f, 0.525f, LIT, LIT);
    block(m, d, u, 0, along * 0.95f, PILLAR, 0.525f, u, 0, foot, PILLAR + 0.045f, CAPITAL, LIT, LIT);
}

/** The bracket on each face at u, leaning towards the capital of the pillar at `to` */
static void brackets(mesh *m, int d, float u, float to)
{
    const float lean = u < to ? 0.022f : -0.022f, foot = CAPITAL + 0.035f;
    int old = mesh_set_detail(m, 1);
    for (int side = -1; side <= 1; side += 2) {
        block(m, d, u + lean, side * 0.105f, 0.02f, 0.016f, foot - 0.03f, u + lean, side * 0.105f, 0.034f, 0.026f, foot + 0.02f, LIT, 0);
        block(m, d, u + lean, side * 0.105f, 0.034f, 0.026f, foot + 0.02f, u, side * 0.108f, 0.022f, 0.024f, CORE, LIT, 0);
    }
    mesh_set_detail(m, old);
}

/** The walls of the channel, the water and the dark wall behind the brackets, from u0 to u1 */
static void channel(mesh *m, int d, float u0, float u1, float top, float water_y, color_t water)
{
    for (int side = -1; side <= 1; side += 2) {
        float out = side * (HALF + 0.012f), in = side * CHANNEL, core = side * 0.082f;
        vec3 middle = at(d, (u0 + u1) / 2, 0.9f, side * (HALF + CHANNEL) / 2), axis = at(d, (u0 + u1) / 2, 0.7f, 0);
        mesh_quad_out(m, at(d, u0, CORE, out), at(d, u1, CORE, out), at(d, u1, top - 0.03f, out), at(d, u0, top - 0.03f, out), middle, LIT);
        mesh_quad_out(m, at(d, u0, top - 0.03f, out), at(d, u1, top - 0.03f, out), at(d, u1, top, side * HALF), at(d, u0, top, side * HALF), middle, RIM);
        mesh_quad_out(m, at(d, u0, top, side * HALF), at(d, u1, top, side * HALF), at(d, u1, top, in), at(d, u0, top, in), middle, RIM);
        mesh_quad_out(m, at(d, u0, water_y, in), at(d, u1, water_y, in), at(d, u1, top, in), at(d, u0, top, in), middle, SHADE);
        mesh_quad_out(m, at(d, u0, CORE, core), at(d, u1, CORE, core), at(d, u1, CORE, out), at(d, u0, CORE, out), at(d, u0, 1, 0), SHADE);
        mesh_quad_out(m, at(d, u0, CAPITAL, core), at(d, u1, CAPITAL, core), at(d, u1, CORE, core), at(d, u0, CORE, core), axis, SHADE);
    }
    mesh_quad_out(m, at(d, u0, CAPITAL, -0.082f), at(d, u1, CAPITAL, -0.082f), at(d, u1, CAPITAL, 0.082f), at(d, u0, CAPITAL, 0.082f), at(d, u0, 1, 0), SHADE);
    mesh_quad_out(m, at(d, u0, water_y, -CHANNEL), at(d, u1, water_y, -CHANNEL), at(d, u1, water_y, CHANNEL), at(d, u0, water_y, CHANNEL), at(d, u0, 0, 0), water);
}

/** The wall across the channel where it ends at u */
static void end_wall(mesh *m, int d, float u, float top, float water_y)
{
    vec3 in = at(d, u - 0.1f, 0.8f, 0);
    const float w = HALF + 0.012f;
    mesh_quad_out(m, at(d, u, CORE, -w), at(d, u, CORE, w), at(d, u, water_y, w), at(d, u, water_y, -w), in, LIT);
    for (int side = -1; side <= 1; side += 2) {
        mesh_quad_out(m, at(d, u, water_y, side * CHANNEL), at(d, u, water_y, side * w), at(d, u, top - 0.03f, side * w), at(d, u, top, side * CHANNEL), in, LIT);
    }
    mesh_quad_out(m, at(d, u, CAPITAL, -0.082f), at(d, u, CAPITAL, 0.082f), at(d, u, CORE, 0.082f), at(d, u, CORE, -0.082f), in, SHADE);
}

/** The channel goes on through the rim of the reservoir on side d, and the water runs into the pool */
static void inlet(mesh *m, int d, float top, float water_y, int has_water)
{
    const float end = 0.5f + MODEL_RESERVOIR_INLET;
    channel(m, d, 0.5f, end, top, water_y, has_water ? FLOW : SHADE);
    end_wall(m, d, end, top, water_y);
    if (has_water) {
        const float drop = MODEL_RESERVOIR_WATER - 0.01f, lip = end + 0.03f, foot = end + 0.06f;
        const color_t foam = PATTERN_COLOR(PATTERN_WATER, 0x86a4e4);
        mesh_quad_out(m, at(d, end, water_y, -CHANNEL), at(d, end, water_y, CHANNEL), at(d, lip, water_y - 0.015f, CHANNEL),
            at(d, lip, water_y - 0.015f, -CHANNEL), at(d, end, 0, 0), FLOW);
        mesh_quad_out(m, at(d, lip, water_y - 0.015f, -CHANNEL), at(d, lip, water_y - 0.015f, CHANNEL), at(d, foot, drop, CHANNEL),
            at(d, foot, drop, -CHANNEL), at(d, end - 0.2f, 0, 0), foam);
    }
}

void model_aqueduct(mesh *m, int connections, int has_water, float top)
{
    const int over_road = connections & MODEL_OVER_ROAD, reservoirs = connections >> MODEL_RESERVOIR_SHIFT & 15;
    const int ew = MODEL_CONNECT_EAST | MODEL_CONNECT_WEST, ns = MODEL_CONNECT_NORTH | MODEL_CONNECT_SOUTH;
    const float water_y = has_water ? top - 0.03f : top - 0.075f;
    const color_t water = has_water ? FLOW : SHADE;
    connections &= 15;
    int arms = connections;
    if (!(connections & ew) || !(connections & ns)) {
        // it always goes on to both sides of its tile
        arms = connections & ns ? ns : ew;
    }
    const int turns = (arms & ew) && (arms & ns);
    for (int d = 0; d < 4; d++) {
        if (reservoirs & (1 << d)) {
            inlet(m, d, top, water_y, has_water);
        }
        if (!(arms & (1 << d))) {
            if (turns) {
                // the closed side of the middle
                channel(m, d, CHANNEL, HALF, top, water_y, RIM);
                mesh_quad_out(m, at(d, CHANNEL, top, -HALF), at(d, HALF, top, -HALF), at(d, HALF, top, HALF), at(d, CHANNEL, top, HALF), v3(0.5f, 0, 0.5f), RIM);
                mesh_quad_out(m, at(d, CHANNEL, water_y, -CHANNEL), at(d, CHANNEL, water_y, CHANNEL), at(d, CHANNEL, top, CHANNEL),
                    at(d, CHANNEL, top, -CHANNEL), at(d, HALF, 0.9f, 0), SHADE);
                mesh_quad_out(m, at(d, HALF + 0.012f, CORE, -HALF - 0.012f), at(d, HALF + 0.012f, CORE, HALF + 0.012f), at(d, HALF + 0.012f, top - 0.03f, HALF + 0.012f),
                    at(d, HALF + 0.012f, top - 0.03f, -HALF - 0.012f), v3(0.5f, 0.9f, 0.5f), LIT);
                mesh_quad_out(m, at(d, HALF + 0.012f, top - 0.03f, -HALF - 0.012f), at(d, HALF + 0.012f, top - 0.03f, HALF + 0.012f), at(d, HALF, top, HALF),
                    at(d, HALF, top, -HALF), v3(0.5f, 0.9f, 0.5f), RIM);
            }
            continue;
        }
        channel(m, d, turns ? CHANNEL : 0, 0.5f, top, water_y, water);
        if (over_road) {
            // slim ones at the sides of the road leave it free
            pillar(m, d, 0.45f, 0.036f);
            for (int i = 0; i < 4; i++) {
                brackets(m, d, (i + 0.5f) / 8, 0.5f);
            }
        } else {
            pillar(m, d, 1 / 3.0f, PILLAR);
            brackets(m, d, 1 / 4.0f, 1 / 3.0f);
            brackets(m, d, 5 / 12.0f, 1 / 3.0f);
            if (!turns) {
                brackets(m, d, 1 / 12.0f, 0);
            }
        }
        if (!(connections & (1 << d))) {
            end_wall(m, d, 0.5f, top, water_y);
        }
    }
    if (turns) {
        mesh_quad_out(m, at(1, -CHANNEL, water_y, -CHANNEL), at(1, CHANNEL, water_y, -CHANNEL), at(1, CHANNEL, water_y, CHANNEL),
            at(1, -CHANNEL, water_y, CHANNEL), v3(0.5f, 0, 0.5f), water);
    }
    if (!over_road) {
        pillar(m, turns || arms & ew ? 1 : 0, 0, PILLAR);
    }
}
