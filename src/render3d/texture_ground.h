#ifndef RENDER3D_TEXTURE_GROUND_H
#define RENDER3D_TEXTURE_GROUND_H

#include "graphics/color.h"

/**
 * The large patterns of the ground and of the water. They repeat, and hold what the colour of a surface is
 * multiplied by in each channel (128 = unchanged); on average they leave it as it is.
 */

typedef enum {
    GROUND_MEADOW, // wild grass: tufts, straw, worn spots with earth and pebbles
    GROUND_LAWN,   // short even grass
    GROUND_DESERT  // sand and dust with pebbles, cracks and dry twigs
} ground_kind;

/** Paints a square of size x size pixels (a power of two), with 256 pixels to a tile */
void ground_paint(color_t *pixels, int size, ground_kind kind);

#define WAVES_SIZE 512

/** Paints the water, WAVES_SIZE pixels square, at a moment of its cycle (0 to 1) */
void ground_paint_waves(color_t *pixels, float moment);

/** Pixels of the smaller versions of a square texture that follow it in memory, each half as large, down to 8 pixels */
int ground_smaller_pixels(int size);

/**
 * Makes these smaller versions; pixels has room for size * size + ground_smaller_pixels(size).
 * With `even` the smallest of them lose their contrast, so the repeats do not show on wide land
 */
void ground_make_smaller(color_t *pixels, int size, int even);

#endif // RENDER3D_TEXTURE_GROUND_H
