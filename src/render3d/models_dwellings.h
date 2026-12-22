#ifndef RENDER3D_MODELS_DWELLINGS_H
#define RENDER3D_MODELS_DWELLINGS_H

/**
 * @file
 * Shared by the models of the houses (models_huts.c, models_insulae.c, models_villas.c).
 *
 * Parts are built round the origin with their front towards +z, then turned and moved into place with settle().
 */

#include "models_internal.h"

#define DARK 0x1c1510
#define TURF 0x6b8230

#define THATCHED(c) PATTERN_COLOR(PATTERN_THATCH, c)
#define ROCKY(c) PATTERN_COLOR(PATTERN_ROCK, c)
#define PLASTERED(c) PATTERN_COLOR(PATTERN_PLASTER, c)
#define TILED(c) PATTERN_COLOR(PATTERN_ROOF_TILES, c)
#define SANDY(c) PATTERN_COLOR(PATTERN_SAND, c)
#define CLOTH(c) PATTERN_COLOR(PATTERN_CLOTH, c)

#define EAST ((float) M_PI / 2)
#define DIAGONAL ((float) M_PI / 4)

#define settle models_settle
#define patch models_patch
#define rock models_rock
#define boulders models_boulders
#define jars models_jars
#define knoll models_knoll
#define worn models_worn
#define washing models_washing
#define on_wall models_on_wall
#define kerb models_kerb

/** Turns what was added since `first` so that its front (+z) looks along (sin yaw, cos yaw), and moves it to (x, y, z) */
void settle(mesh *m, int first, float yaw, float x, float y, float z);
/** Flat patch of ground with an uneven edge of n corners */
void patch(mesh *m, float x, float y, float z, float rx, float rz, int n, color_t c, unsigned int seed);
/** Rough stone with a flat foot */
void rock(mesh *m, float x, float y, float z, float r, float h, color_t c, unsigned int seed);
/** Pale boulders at the (x, z) pairs */
void boulders(mesh *m, const float *xz, int count, float y, unsigned int seed);
/** Red clay jars at the (x, z) pairs */
void jars(mesh *m, const float *xz, int count, float y, unsigned int seed);
/** Hill with a flat top, `top` times as wide as its foot, in `steps` courses of stone (stepped) or slopes of earth */
void knoll(mesh *m, float cx, float cz, float rx, float rz, float h, float top, int steps, int stepped, color_t stone,
    color_t cap, unsigned int seed);
/** Worn ground in two tones */
void worn(mesh *m, float x, float z, float rx, float rz, color_t c, unsigned int seed);
/** A line with washing between two posts */
void washing(mesh *m, float x0, float z0, float x1, float z1, float h, unsigned int seed);
/**
 * Flat piece on a wall of the box from (-hw, -hl) to (hw, hl), d out of it: face 0 = front (+z), 1 = right (+x), 2 = back,
 * 3 = left; s its middle along x or z, `half` half its width
 */
void on_wall(mesh *m, int face, float hw, float hl, float s, float half, float y0, float y1, float d, color_t c);
/** Low kerb of dressed stone along the points (x, z) */
void kerb(mesh *m, const float (*pt)[2], int count, float width, float h, color_t c, unsigned int seed);

#endif // RENDER3D_MODELS_DWELLINGS_H
