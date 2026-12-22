#ifndef RENDER3D_VIEW3D_H
#define RENDER3D_VIEW3D_H

/**
 * @file
 * Draws a complete 3D frame of the city (sky, terrain, buildings, walkers) into a pixel buffer.
 */

#include "graphics/color.h"
#include "render3d/camera.h"

/**
 * Renders the city seen by `camera` into pixels[y * stride + x] for the given rectangle.
 * `frame_out` (optional) receives the matrices used, for picking.
 */
void view3d_render(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d *camera, camera3d_frame *frame_out);

/** Looks for the time of day (a prototype of a few looks, for choosing between them) */
typedef enum {
    VIEW3D_TIME_DAY,
    VIEW3D_TIME_GOLDEN,   /**< low warm sun, cool shadows */
    VIEW3D_TIME_DUSK,     /**< blue hour: the lamps come on */
    VIEW3D_TIME_NIGHT,    /**< moonlit night with warm lamps and lit windows */
    VIEW3D_TIME_FESTIVAL, /**< dark night, many coloured lanterns */
    VIEW3D_TIME_COUNT
} view3d_time_style;

/** Fixes the look to one of the styles (for tests and previews); VIEW3D_TIME_DAY for none */
void view3d_set_time(int time);

/**
 * Day and night cycle: `phase` 0..1 is the time of the day (0 dawn, 0.52 sunset, 0.78 midnight),
 * `festive` the night of a festival. A negative phase turns the cycle off (always day).
 */
void view3d_set_cycle(float phase, int festive);
int view3d_time(void);

/**
 * For photos (see photo.h), with scene3d_set_photo(): the colour around the map when it is shown alone, and how
 * many times finer the picture is than the screen, so that the glow of lamps keeps its size.
 */
void view3d_set_photo(color_t background, int finer);

/**
 * For photos of the night made in parts: while `collect` is set, a picture of the whole remembers the lit windows
 * it shows, and the parts drawn after that all use those for the light in the streets.
 */
void view3d_photo_windows(int collect);
/** Back to the screen: forgets the above and frees the memory */
void view3d_photo_end(void);

/** Moves the clock of the flickering flames on (for tests) */
void view3d_add_seconds(float seconds);

#endif // RENDER3D_VIEW3D_H
