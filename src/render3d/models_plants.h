#ifndef RENDER3D_MODELS_PLANTS_H
#define RENDER3D_MODELS_PLANTS_H

/**
 * @file
 * Trees and scrub, built plant by plant after the game's own pictures for each climate. Leaves are drawn
 * with a pattern that has gaps, round a darker inside that is all that is kept from far away.
 */

#include "render3d/mesh.h"

/** Shapes of crowns, bushes and hedges for plant_crown */
typedef enum {
    CROWN_ROUND,    // a ball on a trunk
    CROWN_DOME,     // a bush standing on the ground
    CROWN_CONE,     // wide at the foot, pointed at the top
    CROWN_COLUMN,   // tall and full, rounded at the top
    CROWN_SLIM,     // a cypress
    CROWN_PAD       // a flat layer of a pine
} plant_crown_shape;

/**
 * Leaves round (x, z) from y up to y + h, `rx` by `rz` wide. `leaf` is the colour of the leaves in the
 * light; those below and inside are darker.
 */
void plant_crown(mesh *m, plant_crown_shape shape, float x, float y, float z, float rx, float rz, float h,
    color_t leaf, unsigned int seed);

/** Grass or reeds growing in a patch: cards with blades up to h high, `count` of them */
void plant_reeds(mesh *m, float x, float y, float z, float r, float h, int count, color_t color, unsigned int seed);

/** Leaves like swords that grow from one point: an agave, or a dry tuft of grass */
void plant_rosette(mesh *m, float x, float y, float z, float r, float h, int count, float width, color_t leaf,
    color_t tip, unsigned int seed);

/** Broken boulder with a flat foot: faces of different slopes, taller on one side */
void rock_crag(mesh *m, float x, float y, float z, float rx, float rz, float h, color_t color, unsigned int seed);

/** Even noise from 0 to 1 that changes over about one tile */
float rock_noise(float x, float z, unsigned int seed);

#endif // RENDER3D_MODELS_PLANTS_H
