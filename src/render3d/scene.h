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

/** What a photo changes in the drawing */
enum {
    SCENE3D_PHOTO_DETAIL = 1,  /**< all detail at any distance: for a camera that looks from far away */
    SCENE3D_PHOTO_MAP_ONLY = 2 /**< nothing around the map */
};
void scene3d_set_photo(int flags);
int scene3d_photo(void);

/** Shows only this building and no walkers (0: everything), for comparing a model with its picture */
void scene3d_set_solo_building(int building_id);

/** Makes sure the scene matches the map (cheap when nothing changed). */
void scene3d_update(void);

/** Something was built or demolished: the next scene3d_update() looks for it at once, not in a moment */
void scene3d_city_changed(void);

/**
 * Chooses if scene3d_update() makes everything that changed right away (0, the default) or leaves it to
 * scene3d_build_view(), so that the picture never stands still for long (1).
 */
void scene3d_set_gradual(int gradual);

/**
 * Makes the parts of the city that are missing in the picture, and a little of what else changed.
 * The camera must already be set with r3d_set_camera().
 */
void scene3d_build_view(vec3 eye, float max_distance);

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

/** Kinds of light at night */
typedef enum {
    SCENE3D_LIGHT_LAMP,    /**< lantern on a post in the street */
    SCENE3D_LIGHT_BRAZIER, /**< open fire in a brazier at a grand building */
    SCENE3D_LIGHT_FIRE,    /**< burning ruin */
    SCENE3D_LIGHT_BOWL,    /**< fire in a bowl that belongs to a building's model */
    SCENE3D_LIGHT_COOL,    /**< water catching the light */
    SCENE3D_LIGHT_WINDOW   /**< light from a window, found in the picture (view3d.c) */
} scene3d_light_kind;

typedef struct {
    float x, y, z;   /**< position, world units */
    float radius;    /**< no light beyond this */
    float r, g, b;   /**< colour, 0..1 */
    int kind;        /**< scene3d_light_kind */
} scene3d_light;

/**
 * Lists the lights of the city at night on tiles from (x0, y0) to (x1, y1), at most `max`.
 * `festive`: more lanterns, in a few colours. Returns how many.
 */
int scene3d_lights(scene3d_light *out, int max, int x0, int y0, int x1, int y1, int festive);

/**
 * Whether the frames drawn next are for night: 0 = day, 1 = night, 2 = festival night.
 * At night windows and flames are marked in the picture (raster.h) and lanterns and braziers are drawn.
 */
void scene3d_set_night(int night);

/** Whether lanterns on posts and braziers stand in the city (with the day and night cycle), festive: more */
void scene3d_set_lamp_posts(int show, int festive);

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

/** A number that tells if two scenes have the same triangles, and shadows (for testing) */
unsigned int scene3d_fingerprint(int shadows_too);

/** Number of triangles in the static geometry (for testing) */
int scene3d_static_triangle_count(void);

#endif // RENDER3D_SCENE_H
