#ifndef RENDER3D_PHOTO_H
#define RENDER3D_PHOTO_H

/**
 * @file
 * Photos of the city as the 2D game looks at it (isometric), in the full detail of the models and the HD art.
 *
 * Such a picture is far bigger than the screen, so it is drawn in parts, a step at a time, and handed over
 * in strips of rows from top to bottom: its size is not limited by the memory of the device.
 */

#include "graphics/color.h"

#include <stdint.h>

typedef struct {
    float x, z;           /**< middle of the picture, on the ground */
    float yaw;            /**< direction to look in; the nearest of the four directions of the 2D game is used */
    float tiles_across;   /**< width of the picture, in tiles from corner to corner */
    float aspect;         /**< width / height */
    int map_only;         /**< the whole map on a plain background instead; the above is not used but for the yaw */
    color_t background;   /**< for the map alone */
    int transparent;      /**< for the map alone: no background at all; the rows have 4 bytes to a pixel, not 3 */
    int night;            /**< by night, else by day */
    int festive;          /**< the night of a festival */
    float scale;          /**< pixels to a tile; 0 = as many as show all the detail there is */
} photo3d_request;

/**
 * Takes the next rows of the picture, `count` of them, 8 bits for red, green, blue (and opacity).
 * Called on another thread, never twice at a time. Returns 0 if they could not be saved.
 */
typedef int (*photo3d_writer)(void *user, const uint8_t *rows, int count);

typedef enum {
    PHOTO3D_IDLE,
    PHOTO3D_RUNNING,
    PHOTO3D_DONE,
    PHOTO3D_FAILED   /**< out of memory, or the rows could not be saved */
} photo3d_state;

/** The size that a photo will have */
void photo3d_size(const photo3d_request *request, int *width, int *height);

/** Starts a photo. The city must be up to date in the scene, and stay as it is until the photo is done */
int photo3d_start(const photo3d_request *request, photo3d_writer writer, void *user);

/** Size of the parts that the next photo is drawn in, 0 = the usual (for tests) */
void photo3d_set_part_size(int width, int height);

/** Draws the next part of the photo */
photo3d_state photo3d_step(void);

/** Percentage of the photo that is done */
int photo3d_progress(void);

/** How far it had got, in percent, also after it failed */
int photo3d_written(void);

/** Ends the photo, finished or not, and frees its memory */
void photo3d_stop(void);

#endif // RENDER3D_PHOTO_H
