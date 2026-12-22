#ifndef RENDER3D_MODELS_YARDS_H
#define RENDER3D_MODELS_YARDS_H

/**
 * @file
 * Walls, roofs and the things that stand in a yard, in models_workshops.c; shared by the models of working buildings.
 */

#include "models_dwellings.h"

#define TILE 0xcc6438
#define TIMBER(c) PATTERN_COLOR(PATTERN_WOOD, c)
#define TURFED(c) PATTERN_COLOR(PATTERN_GRASS, c)

#define box models_box
#define disc models_flat_disc
#define roof models_roof
#define pent models_pent
#define tub models_tub
#define cask models_cask
#define pot models_pot
#define stone_wall models_stone_wall
#define yard models_yard_ground
#define rubble models_rubble
#define quoins models_quoins
#define opening models_opening
#define openings models_openings
#define boarded models_boarded
#define planks models_planks
#define bowed_roof models_bowed_roof

/** Box in one tone, its top a little lighter */
void box(mesh *m, float x0, float y0, float z0, float x1, float y1, float z1, color_t c);
void disc(mesh *m, float x, float y, float z, float r, int n, color_t c);
/** Tiled roof over a building w by len round the origin */
void roof(mesh *m, float w, float len, float y, float rise, shape_roof_type type, float over, color_t gable, unsigned int seed);
/** Tiled roof that slopes one way: from (x0, z0)-(x1, z0) at height y0 down to z1 at y1 */
void pent(mesh *m, float x0, float x1, float z0, float z1, float y0, float y1, color_t c);
/** Wooden tub with staves, hoops and an open top */
void tub(mesh *m, float x, float y, float z, float r0, float r1, float h, float bottom, int n, color_t c, unsigned int seed);
/** Closed barrel standing on its end */
void cask(mesh *m, float x, float y, float z, float r, float h, unsigned int seed);
/** Pot or amphora: slim = 0 for a round pot, 1 for a tall jar; a painted band unless paint is 0; two handles */
void pot(mesh *m, float x, float y, float z, float h, float r, int slim, color_t c, color_t paint);
/** Dry stone wall along the points (x, z): a rough core with lighter stones on its faces and its top */
void stone_wall(mesh *m, const float (*pt)[2], int count, float width, float y, float h, color_t c, unsigned int seed);
/** Yard of trodden earth with grass round its edge and pebbles */
void yard(mesh *m, color_t earth, unsigned int seed);
/** Loose rubble stones in a plastered wall, as in the picture's rough masonry */
void rubble(mesh *m, int face, float hw, float hl, float y0, float y1, int count, color_t c, unsigned int seed);
/** Corner stones up an edge of a building w by len: corner 0 = front right, 1 = back right, 2 = back left, 3 = front left */
void quoins(mesh *m, int corner, float hw, float hl, float y0, float y1, color_t c, unsigned int seed);
/** Small dark window with a sill in the given colour */
void opening(mesh *m, int face, float hw, float hl, float s, float y, float half, float h, color_t sill);
/** Small windows on the walls: which face, and where along it */
void openings(mesh *m, float hw, float hl, const float (*at)[2], int count, float y, color_t sill);
/** Door of upright boards with a lintel */
void boarded(mesh *m, int face, float hw, float hl, float s, float y, float half, float h, color_t c, color_t lintel);
/** A few planks side by side from a to b, flat */
void planks(mesh *m, vec3 a, vec3 b, vec3 aside, int n, float w, color_t c, unsigned int seed);
/** Roof that bends down to its eaves, ridge along z, over a building w by len round the origin; ribs: how many run down each side */
void bowed_roof(mesh *m, float w, float len, float y, float rise, float over, color_t cover, color_t gable, int ribs,
    unsigned int seed);

#endif // RENDER3D_MODELS_YARDS_H
