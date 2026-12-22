#ifndef RENDER3D_MODELS_H
#define RENDER3D_MODELS_H

/**
 * @file
 * Procedural 3D models for everything on the city map: buildings, houses, terrain features
 * (trees, rocks, walls, aqueducts, bridges) and walkers, animals and boats.
 *
 * All models are built in local coordinates. Buildings occupy [0, size] x [0, size] on the
 * ground (x, z) with y = 0 at their base. Figures stand at the origin, facing +x.
 */

#include "building/building.h"
#include "figure/figure.h"
#include "render3d/mesh.h"

/** Height of one elevation level of the terrain, in tiles */
#define MODEL_ELEVATION_HEIGHT 0.45f

/** Connection bits for walls and aqueducts */
enum {
    MODEL_CONNECT_NORTH = 1, // y - 1
    MODEL_CONNECT_EAST = 2,  // x + 1
    MODEL_CONNECT_SOUTH = 4, // y + 1
    MODEL_CONNECT_WEST = 8,  // x - 1
    // aqueducts only: which of the connections above lead to a reservoir (the same bits, shifted)
    MODEL_RESERVOIR_SHIFT = 4,
    // aqueducts only: a road passes underneath
    MODEL_OVER_ROAD = 256
};

/** The rim of a reservoir and the water in it, which an aqueduct that arrives there runs through and into */
#define MODEL_RESERVOIR_RIM 1.17f
#define MODEL_RESERVOIR_WATER 0.96f
/** The blocks at the middle of its sides, which carry the aqueduct to the rim */
#define MODEL_RESERVOIR_BLOCK 0.95f
/** How far the rim's inner side is from the edge of the reservoir's land, in the middle of a side */
#define MODEL_RESERVOIR_INLET 0.55f

/** Return values of model_building() */
enum {
    MODEL_NONE = 0,        // no model: drawn with the terrain
    MODEL_FIXED = 1,       // drawn as built
    MODEL_ROTATABLE = 2,   // may be turned by any quarter turn for variety
    MODEL_FIXED_TURNS = 3  // MODEL_FIXED_TURNS + n: must be turned by n quarter turns
};

/** Builds the model of a building, see the MODEL_* return values */
int model_building(mesh *out, const building *b);

/** What moves on a building (awnings, cranes, players, fire, water) and how it looks at the moment */
typedef struct {
    int state;      // MODEL_WORKING and bits of each type's own: what else changes the moving parts
    int frames;     // poses in one round; 1 = it stands still
    int millis;     // length of a round
} model_motion;

#define MODEL_WORKING 1

/** Whether the building has moving parts; fills in their state */
int model_building_motion(const building *b, model_motion *motion);

/** Builds the moving parts at the time t (0 to 1) of a round, to be turned as model_building() says */
void model_building_moving(mesh *out, const building *b, int state, float t);

/** Whether the model of this type of building was coloured from the game's picture by hand */
int model_has_picture_colors(building_type type);

/** Whether the model draws the ground of its tiles itself (a pit dug into it) */
int model_has_own_ground(building_type type);

/** Approximate height of a building's model (for picking and the camera) */
float model_building_height(const building *b);

/** Trees as in the game's picture (0 to 31) for the climate */
void model_tree(mesh *out, int climate, int picture, unsigned int seed);
/** Scrub as in the game's picture (0 to 7): cypresses, reeds or palms */
void model_shrub(mesh *out, int climate, int picture, unsigned int seed);
/** Rocks as in the game's picture: 0 to 7 stand on one tile, 8 to 11 on 2x2 and 12 and 13 on 3x3; on_hill: those of the hills */
void model_rock(mesh *out, int climate, int on_hill, int picture, unsigned int seed);
/** What is left of a building on one tile. kind = which of the game's eight pictures of rubble (0 to 7) */
void model_rubble(mesh *out, int kind, unsigned int seed);
/** Garden as in the game's garden picture `kind`: 0 to 3 fill one tile, 4 to 6 fill 2x2 tiles */
void model_garden(mesh *out, int kind, unsigned int seed);
/** Height of the walk on top of a city wall */
#define MODEL_WALL_WALK 0.76f
/**
 * City wall on one tile. joined: bits for the eight tiles round it, north first and then clockwise, that hold
 * a wall, a tower or a gatehouse; towers: those with a tower or a gatehouse. The wall stands between the
 * middles of the tiles: two tiles wide it is solid, with a walk on top.
 */
void model_wall(mesh *out, int joined, int towers, unsigned int seed);
void model_aqueduct(mesh *out, int connections, int has_water, float height);

/** One tile of a bridge; its deck runs from y0 (at the lower coordinate) up or down to y1 */
typedef struct {
    int along_x;        // the road runs along x, else along z
    int stone;          // the high bridge that ships pass under
    int pier;           // a pier of the stone bridge stands here
    int shore0, shore1; // the bridge ends on land at this side
    float y0, y1;
} bridge_shape;

void model_bridge(mesh *out, const bridge_shape *shape);

/** Plaza as in the game's pictures: kinds 0 to 2 fill one tile, 3 fills 2x2 tiles */
void model_plaza(mesh *out, int kind, unsigned int seed);

/**
 * Kerb stones along part of a side (0 north, 1 east, 2 south, 3 west) of a paved tile, from 0 to 1; `is_wild`:
 * with grass at its foot
 */
void model_kerb(mesh *m, int side, float from, float to, int is_wild, int climate, unsigned int seed);

/** A trodden path over grass to the sides in `towards` (bit 0 north, 1 east, 2 south, 3 west) */
typedef struct {
    int x, z;
    int towards, climate, ground_pattern;
    color_t ground;
} path_tile;
void model_path(mesh *m, const path_tile *p);

/** Stones and grass along the path */
void model_path_side(mesh *m, const path_tile *p, unsigned int seed);

/** The pose (0..127) a figure has now, for model_figure: 0 when it stands still */
int model_figure_pose(const figure *f, int moving, unsigned int millis);

/** Boats and what floats: as large as on the map. All others have the size of walkers (a person is 0.32 high). */
int model_figure_is_boat(const figure *f);

/**
 * Builds the model of a figure in the given animation pose, facing +x.
 * Returns 0 if the figure is not drawn.
 */
int model_figure(mesh *out, const figure *f, int pose);

/**
 * Whether model_figure makes the detailed models, for walkers near the camera (faces, hands,
 * sandals, folds; several times the triangles), or the plain ones for everywhere else.
 */
void model_figure_set_detail(int detailed);

/** A key that is equal for figures that look the same in the given pose (for caching) */
unsigned int model_figure_key(const figure *f, int pose);

#define MODEL_QUAY 1000

/** A tile of water with land around it */
typedef struct {
    int land;               // which of the 8 tiles around it are land, clockwise from the north (z - 1)
    int ends;               // sides (north, east, south, west) where the bank stops at something else in the water
    int climate;
    int picture;            // number of its picture among those of the water, MODEL_QUAY or more for walled shores
    float x, z;             // place on the map: the bank goes on evenly from tile to tile
    float depth;            // of the water under the land
    int is_crack;           // a crack of an earthquake that deep instead, seen the same way, with the land at height 0
    int ground_pattern;     // of the land behind the bank
    color_t ground;
} shore_tile;

/** Bank and water of a tile, from (0, 0) to (1, 1) with the water at height 0 */
void model_shore(mesh *m, const shore_tile *shore);

/** Stones and plants on the bank */
void model_shore_growth(mesh *m, const shore_tile *shore, unsigned int seed);

/** A tile where the land rises to the next level */
typedef struct {
    float corner[4];        // heights above the lowest, at (0, 0), (1, 0), (1, 1) and (0, 1)
    int ends;               // sides (north, east, south, west) where the cliff stops at something else
    int climate;
    float x, z;             // place on the map
    int ground_pattern;
    color_t ground;
} cliff_tile;

void model_cliff(mesh *m, const cliff_tile *cliff);

/** Broken rocks and grass on a cliff */
void model_cliff_growth(mesh *m, const cliff_tile *cliff, unsigned int seed);

/** Stairs up a hill on 2x2 tiles, rising to the south, west, north or east (0-3) */
void model_ramp(mesh *m, int towards, int climate, unsigned int seed);

/** Height of the stairs of a ramp, `along` tiles from their foot (0-2) */
float model_ramp_height(float along);

/** The tall yellow grass of the fertile land, by its picture (0-11) */
void model_meadow(mesh *m, int climate, int picture, unsigned int seed);

/** Tufts and stones on empty land; picture 0-7 of the second kind of grass, or -1 */
void model_grass(mesh *m, int climate, int picture, unsigned int seed);

/** The open water of a climate */
color_t model_water_color(int climate);

/** An overlay column standing at the origin: height 0-10, red for risks or blue for coverage */
void model_overlay_column(mesh *out, int height, int is_risk);

/**
 * Where the three fires of a large temple burn on its plot (a corner at 0, 0); god counts from Ceres in the order of the
 * building types
 */
void models_large_temple_lamps(int god, vec3 lamps[3]);

/** Where the forge or the kiln of a workshop glows on its plot (a corner at 0, 0). Returns 0 if it has none */
int models_workshop_fire(const building *b, vec3 *at);

#endif // RENDER3D_MODELS_H
