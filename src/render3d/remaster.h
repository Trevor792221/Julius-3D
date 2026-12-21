#ifndef RENDER3D_REMASTER_H
#define RENDER3D_REMASTER_H

/**
 * @file
 * HD versions of the game's pictures, made on the player's device from their own game files.
 *
 * The look keeps the original style: the checkerboard dithering of the art is smoothed into the
 * flat colour it stands for, the picture is enlarged with a Lanczos filter and then sharpened in
 * three passes, so edges, outlines and the texture inside surfaces stay crisp. Sharpening may not
 * push a pixel much past the colours around it, so noisy pictures such as grass do not turn into
 * speckles. Transparent parts stay transparent; the outline of a picture is smoothed instead of
 * being enlarged as steps.
 */

#include "graphics/color.h"

/** Largest HD picture made, in pixels; bigger pictures are enlarged less (see remaster_scale) */
#define REMASTER_MAX_PIXELS (2048 * 1024)

/** Works out the filters; call once on the main thread before remaster_picture runs on others */
void remaster_prepare(void);

/** How much a picture of this size is enlarged: 4, 3 or 2, or 0 if it is too big */
int remaster_scale(int width, int height);

/**
 * Makes the HD version of a picture. `source` holds width x height pixels: those with alpha set
 * are opaque, the others transparent. `result` receives (width * scale) x (height * scale) pixels,
 * ALPHA_OPAQUE for opaque ones and 0 for transparent ones.
 * Returns 0 if there was not enough memory (`result` is then unchanged).
 */
int remaster_picture(const color_t *source, int width, int height, int scale, color_t *result);

/** Halves an HD picture, for seeing it from a little further away: `result` is (w/2) x (h/2) */
void remaster_halve(const color_t *source, int width, int height, color_t *result);

#endif // RENDER3D_REMASTER_H
