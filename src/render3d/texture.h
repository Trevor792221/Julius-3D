#ifndef RENDER3D_TEXTURE_H
#define RENDER3D_TEXTURE_H

/**
 * @file
 * Textures for the 3D view.
 *
 * Game art: the images of the player's own Caesar III files (loaded by the game as usual) are
 * drawn into off-screen buffers the first time the 3D view needs them. Nothing from the game
 * files is stored anywhere else.
 *
 * Generated textures: repeating detail patterns (plaster, bricks, roof tiles, grass...) made in
 * code, used where the game art has no picture, for example the back of a building.
 */

#include "render3d/raster.h"

/** Whether game images may be used (they are not loaded in some tests) */
void texture3d_set_art_enabled(int enabled);
int texture3d_art_enabled(void);

/** Keys for texture3d_get: a game image id, an enemy image id, or a generated pattern */
#define TEXTURE3D_ENEMY 0x10000000
#define TEXTURE3D_PATTERN 0x20000000

typedef enum {
    PATTERN_PLASTER,
    PATTERN_BRICK,
    PATTERN_STONE,
    PATTERN_ROOF_TILES,
    PATTERN_THATCH,
    PATTERN_WOOD,
    PATTERN_GRASS,
    PATTERN_ROCK,
    PATTERN_WATER,
    PATTERN_SAND,
    PATTERN_MARBLE,
    PATTERN_PAVING,
    PATTERN_FOLIAGE,
    PATTERN_CLOTH,
    PATTERN_WINDOWS,
    PATTERN_MASONRY,    // courses of squared stones of mixed tones (only when a model asks for it)
    PATTERN_COBBLES,    // round stones set in earth (the same)
    PATTERN_BOARDS,     // narrow weathered boards side by side, running along x (the same)
    PATTERN_LEAVES,     // leaves with gaps between them, for the outside of trees and bushes (the same)
    PATTERN_BUSH,       // the same leaves with the dark inside of the bush between them (the same)
    PATTERN_CRAG,       // broken rock: tilted faces, light edges and dark cracks (the same)
    PATTERN_SEA,        // open water, over 4 x 4 tiles
    PATTERN_TESSERAE,   // small square stones of a mosaic (only when a model asks for it)
    PATTERN_MEADOW,     // wild grass of the open land, over 4 x 4 tiles (PATTERN_GRASS is a lawn)
    PATTERN_DESERT,     // the open land of the desert: dust with pebbles, over 2 x 2 tiles
    PATTERN_COUNT
} texture3d_pattern;

/** Texels per world unit (one tile) of the generated patterns */
#define TEXTURE3D_PATTERN_SCALE 128.0f

/** Texture for a key, created when first needed. Returns 0 if there is none. */
const r3d_texture *texture3d_get(int key);

typedef struct {
    int width;
    int height;
    int opaque_top;     // first row with an opaque pixel (height if none)
    color_t average;    // average colour of the opaque pixels
    int is_isometric;
    int footprint_size; // tiles, for isometric images
} texture3d_info;

/** Size and other facts about a game image (key as for texture3d_get). Returns 0 if unavailable. */
int texture3d_info_get(int key, texture3d_info *info);

/**
 * A model colour that asks for a pattern itself instead of having one picked by its colour: the
 * pattern is kept in the top byte, which color_scale and color_vary leave alone.
 */
#define PATTERN_COLOR(pattern, color) (((color_t) ((pattern) + 1) << 24) | ((color) & 0xffffff))

/** Picks a generated pattern that suits a surface of this colour (and slope) */
texture3d_pattern texture3d_pattern_for(color_t color, int is_vertical, int is_roof);

/** Fine grain for pictures seen from very near: 128 x 128 brightness values, 128 = unchanged */
const unsigned char *texture3d_detail_map(void);

/** Makes the pattern of water anew for this moment: its ripples go around every 12 seconds, the sea every 24 */
void texture3d_move_water(unsigned int millis);

/** Drops all game-art textures, e.g. when the climate changes. Generated ones are kept. */
void texture3d_flush(void);

/** Frees everything */
void texture3d_free(void);

/** Memory used by game-art textures, in pixels (for testing) */
int texture3d_pixels_in_use(void);

/**
 * HD art: pictures seen from near get HD versions, made in the background on this device from the
 * player's own game files the first time they are drawn magnified (see render3d/remaster.h).
 */
void texture3d_set_hd_enabled(int enabled);
int texture3d_hd_enabled(void);

/** Once a frame, after drawing: starts HD versions that are wanted and puts finished ones in place */
void texture3d_update_hd(void);

/** Makes every HD version that was wanted now, and waits for them (for photos and testing). Returns how many */
int texture3d_finish_hd(void);

/** Memory used by HD versions, in pixels (for testing) */
int texture3d_hd_pixels_in_use(void);

#endif // RENDER3D_TEXTURE_H
