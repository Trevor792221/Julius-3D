#ifndef RENDER3D_SCENE_H
#define RENDER3D_SCENE_H

/**
 * @file
 * The 3D city: terrain, buildings and walkers built from the live game map.
 *
 * Static geometry is kept in chunks of 16 x 16 tiles. Each chunk is rebuilt when anything on
 * its tiles changes; walkers are drawn fresh every frame.
 */

#include "building/building.h"
#include "figure/figure.h"
#include "graphics/color.h"
#include "render3d/math3d.h"
#include "render3d/mesh.h"

/**
 * An overlay (water, fire risk, education...) as the 3D city shows it, like the 2D city does:
 * buildings it is not about lie flat on the ground with a column for their value, the ground can
 * be coloured per tile, and only the walkers it is about are drawn.
 */
typedef struct {
    int type;                                 /**< the game's overlay id, for the chunk cache */
    int show_aqueducts;                       /**< keep aqueducts standing (water overlay) */
    int (*show_building)(const building *b);  /**< 1: the full model, 0: flat on the ground */
    int (*column_height)(const building *b);  /**< 0-10, or -1 for none (flat buildings only) */
    int risk_columns;                         /**< red risk columns, else blue coverage columns */
    int (*show_figure)(const figure *f);
    color_t (*tile_color)(int grid_offset);   /**< 0: the ground as it is */
} scene3d_overlay;

/** Sets the overlay to show, or 0 for none. Call before scene3d_update(). */
void scene3d_set_overlay(const scene3d_overlay *overlay);

/** Makes sure the scene matches the map (cheap when nothing changed). */
void scene3d_update(void);

/** Forces a full rebuild, e.g. after loading a game. */
void scene3d_invalidate(void);

/** Draws the city. The camera must already be set with r3d_set_camera(). */
void scene3d_draw(vec3 eye, float max_distance, int draw_figures);

/** Map size in tiles */
void scene3d_map_size(int *width, int *height);

/** Height of the ground (or water surface, or bridge deck) at a world position */
float scene3d_ground_height(float x, float z);

/** Height of the highest thing on a tile: ground, building, wall, tree */
float scene3d_tile_top(int x, int y);

/** Whether a person can walk on the tile in street view */
int scene3d_is_walkable(int x, int y);

/**
 * Finds the first tile that a ray hits (ground or something standing on it).
 * Returns 1 and the tile and hit point if something was hit within max_distance.
 */
int scene3d_raycast(vec3 origin, vec3 direction, float max_distance, int *tile_x, int *tile_y, vec3 *hit);

/**
 * World position (feet) and facing (yaw, radians) of a walker.
 * Returns 0 if the walker is not on the map.
 */
int scene3d_figure_position(int figure_id, vec3 *position, float *yaw);

/** Frees all memory */
void scene3d_free(void);

/** Whether to paint the models with the game's own pictures (default) or plain colours */
void scene3d_set_use_art(int use_art);

/** Whether the game's pictures are in use now */
int scene3d_uses_art(void);

/**
 * Draws a model on its own, painted with the generated textures (the camera must be set):
 * turned by quarter turns around (pivot_x, pivot_z), then moved to (x, y, z). For previews.
 */
void scene3d_draw_mesh(const mesh *m, float x, float y, float z, int turns, float pivot_x, float pivot_z);

/** Number of triangles in the static geometry (for testing) */
int scene3d_static_triangle_count(void);

#endif // RENDER3D_SCENE_H
