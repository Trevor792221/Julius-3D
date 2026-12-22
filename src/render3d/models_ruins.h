#ifndef RENDER3D_MODELS_RUINS_H
#define RENDER3D_MODELS_RUINS_H

/**
 * @file
 * What is left of a building that burns, in models_ruins.c.
 */

#include "building/building.h"
#include "render3d/mesh.h"

/** Which of the game's five pictures a burning ruin has: 0 for a tent, 1 to 4 for the others */
int model_ruin_kind(const building *b);
/** Walls, blocks and charred beams on one tile */
void models_burning_ruin(mesh *m, int kind, unsigned int seed);
/** Its flames, unlit; phase moves them; is_far: fewer and plainer ones, for a fire seen from a distance */
void model_ruin_fire(mesh *m, int kind, unsigned int seed, int phase, int is_far);

#endif // RENDER3D_MODELS_RUINS_H
