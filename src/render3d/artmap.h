#ifndef RENDER3D_ARTMAP_H
#define RENDER3D_ARTMAP_H

/**
 * @file
 * Puts the game's isometric art on the 3D models.
 *
 * Every building and terrain image of Caesar III shows its object from one fixed camera (the
 * 2D map's, for the current map orientation). Projecting the image back along that camera
 * paints each model surface with the pixels the original art shows there. Surfaces the art
 * cannot show (the back of a building) are painted with the mirrored front: a new view made
 * from the original pixels.
 */

#include "render3d/math3d.h"
#include "render3d/mesh.h"
#include "render3d/texture.h"

/** Pixels per world unit of height in the original art (true dimetric projection) */
#define ARTMAP_PIXELS_PER_UNIT 36.74f

typedef struct {
    int key;            // texture key of the image
    int width, height;  // image size in pixels
    int size;           // footprint size of the image in tiles
    float origin_x;     // map corner of the image footprint with the smallest x and z
    float origin_z;
    float base;         // ground height under the image
    float vertical;     // pixels per world unit of height for this projection
} art_projection;

/** Uses the camera of a 2D map orientation (0, 2, 4 or 6) for all projections */
void artmap_set_orientation(int orientation);

/**
 * Sets up a projection for an image whose footprint's left-most tile on screen (the game's
 * "draw tile") is the left-most tile of a footprint of `footprint_size` tiles at (x, y).
 * Returns 0 if the image is not available.
 */
int artmap_setup(art_projection *p, int key, int x, int y, int footprint_size, float base);

/** The left-most tile on screen (the game's draw tile) of a footprint at (x, y) */
void artmap_draw_tile(int x, int y, int footprint_size, int *draw_x, int *draw_y);

/** Whether a surface with this normal is seen by the camera the art was drawn from */
int artmap_faces_camera(vec3 normal);

/**
 * How squarely the art shows a surface (or its mirrored front): 1 = facing the art's camera,
 * near 0 = seen edge-on, where the pixels would be stretched into streaks.
 */
float artmap_visibility(vec3 normal);

/** Texel coordinates of a world point. With `mirror` set, uses the mirrored front (see above). */
void artmap_project(const art_projection *p, vec3 point, vec3 normal, int mirror, float *u, float *v);

/**
 * Finds how a model should be turned (quarter turns, out of the allowed ones: bit n = n turns
 * allowed) and how much its height must be scaled so its outline matches the image.
 * The model is placed with mesh_emit's conventions: turned around (pivot_x, pivot_z), then
 * moved by (dx, dz) on the map. Returns 0 if no fit was possible.
 */
int artmap_fit(const art_projection *p, const mesh *model, float dx, float dz, float pivot_x, float pivot_z,
    int allowed_turns, int *turns, float *height_scale);

#endif // RENDER3D_ARTMAP_H
