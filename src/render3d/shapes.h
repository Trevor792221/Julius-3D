#ifndef RENDER3D_SHAPES_H
#define RENDER3D_SHAPES_H

/**
 * @file
 * Architectural and natural shapes to build detailed models from: turned shapes, classical
 * columns, arcades, roofs with eaves, windows and doors with frames, stairs, awnings, props and
 * plants.
 *
 * Units: 1 = one map tile. A storey is about 0.3 high, a door about 0.17, a person about 0.2.
 * y is up. Faces are wound and shaded correctly by the helpers; curved shapes are smooth shaded.
 * Small parts (frames, sills, ornaments) are added as detail (mesh_set_detail), which is left out
 * far from the camera.
 */

#include "render3d/mesh.h"

/** The way a wall faces (its outward normal) */
typedef enum {
    FACE_NORTH = 0, // towards -z
    FACE_EAST = 1,  // towards +x
    FACE_SOUTH = 2, // towards +z
    FACE_WEST = 3   // towards -x
} shape_face;

/** Bits for the faces of a box */
enum {
    FACES_NORTH = 1,
    FACES_EAST = 2,
    FACES_SOUTH = 4,
    FACES_WEST = 8,
    FACES_ALL = 15
};

/**
 * Surface of revolution around the vertical axis through (cx, cz): `points` profile points
 * (radius[i], y0 + height[i]) from the bottom up, turned with `segments` sides, smooth shaded
 * (sharp where the profile turns by more than about 45 degrees). caps: 1 = close the bottom,
 * 2 = close the top, 3 = both.
 */
void shape_lathe(mesh *m, float cx, float y0, float cz, const float *radius, const float *height, int points,
    int segments, color_t color, int caps);

typedef enum {
    COLUMN_PLAIN,
    COLUMN_DORIC,
    COLUMN_IONIC,
    COLUMN_CORINTHIAN
} column_style;

/** Classical column with base, tapering shaft and capital, from y0 to y1 */
void shape_column(mesh *m, float x, float z, float y0, float y1, float radius, column_style style, color_t color);

/** `count` columns evenly spaced from (x0, z0) to (x1, z1), both ends included */
void shape_colonnade(mesh *m, float x0, float z0, float x1, float z1, int count, float y0, float y1, float radius,
    column_style style, color_t color);

typedef enum {
    SHAPE_ROOF_GABLE_X,   // ridge along x
    SHAPE_ROOF_GABLE_Z,   // ridge along z
    SHAPE_ROOF_HIP,       // slopes on all four sides
    SHAPE_ROOF_FLAT       // flat roof with a low parapet
} shape_roof_type;

/**
 * Roof over the walls x0..x1, z0..z1 whose tops are at y: slopes with thickness, eaves that
 * overhang the walls by `overhang`, fascia boards, a ridge cap and (for gables) the gable walls
 * in `gable` colour. `height` is the rise from the wall top to the ridge. Returns the top.
 */
float shape_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float height, shape_roof_type type,
    float overhang, color_t roof, color_t gable);

/**
 * Temple roof: entablature band and a low gable roof whose ends are pediments with raking
 * cornices. axis 0 = ridge along x (pediments face west and east), 1 = along z. Returns the top.
 */
float shape_temple_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float height, int axis,
    color_t roof, color_t stone);

/** Projecting moulding around the box x0..x1, z0..z1 at height y (bottom), `depth` out from the walls */
void shape_cornice(mesh *m, float x0, float z0, float x1, float z1, float y, float height, float depth,
    color_t color);

/**
 * Window on the face of a wall: (x, z) is the centre of the window on the wall surface, y its
 * bottom. Dark opening, frame, sill and lintel; arched top if `arched`; open shutters unless
 * shutters is 0.
 */
void shape_window(mesh *m, float x, float z, float y, float width, float height, shape_face face, int arched,
    color_t frame, color_t shutters);

/**
 * Windows on the walls of the box x0..x1, z0..z1 (faces: FACES_* bits), `floors` storeys of
 * floor_height starting at y0, one window about every `spacing`.
 */
void shape_windows_box(mesh *m, float x0, float z0, float x1, float z1, float y0, int floors, float floor_height,
    float spacing, int faces, color_t frame, color_t shutters);

/** Door on the face of a wall, (x, z) its centre on the wall surface, y its bottom */
void shape_door(mesh *m, float x, float z, float y, float width, float height, shape_face face, int arched,
    color_t frame, color_t door);

/**
 * Wall with `arches` round-arched openings from (x0, z0) to (x1, z1) (along x or along z),
 * `thickness` thick, from y0 up by `height`. pier is the part of each bay that is solid (0..1).
 */
void shape_arcade(mesh *m, float x0, float z0, float x1, float z1, float y0, float height, float thickness,
    int arches, float pier, color_t color);

/**
 * Flight of stairs filling x0..x1, z0..z1 from y0 up to y1, climbing away from the `front` side
 * (the side where you start).
 */
void shape_stairs(mesh *m, float x0, float z0, float x1, float z1, float y0, float y1, shape_face front, int steps,
    color_t color);

/**
 * Cloth awning on a wall: the wall surface runs from (x0, z0) to (x1, z1), the awning starts at
 * height y and slopes out `depth` and down `drop` towards `face`, striped in two colours.
 */
void shape_awning(mesh *m, float x0, float z0, float x1, float z1, float y, float depth, float drop,
    shape_face face, color_t a, color_t b);

/** Wooden fence with posts and two rails from (x0, z0) to (x1, z1) */
void shape_fence(mesh *m, float x0, float z0, float x1, float z1, float height, color_t color);

/** Low wall around the rectangle, standing at y (for courtyards, pens, gardens, parapets) */
void shape_low_wall(mesh *m, float x0, float z0, float x1, float z1, float y, float height, float thickness,
    color_t color);

/** Pool with a stone rim and water surface */
void shape_pool(mesh *m, float x0, float z0, float x1, float z1, float y, float rim_height, color_t rim,
    color_t water);

/** Props */
void shape_barrel(mesh *m, float x, float z, float y, float radius, float height, color_t color);
void shape_amphora(mesh *m, float x, float z, float y, float height, color_t color);
void shape_crate(mesh *m, float x, float z, float y, float size, color_t color);
void shape_sack(mesh *m, float x, float z, float y, float size, color_t color);

/** Leafy crown made of several overlapping smooth clumps */
void shape_tree_crown(mesh *m, float cx, float cy, float cz, float radius_x, float radius_y, color_t color,
    unsigned int seed);
/** Tapering trunk from y up by height, leaning a little */
void shape_trunk(mesh *m, float x, float z, float y, float height, float radius, color_t color, unsigned int seed);
void shape_cypress(mesh *m, float x, float z, float y, float height, float radius, color_t color);
/** Mediterranean umbrella pine: tall trunk, flat wide crown */
void shape_umbrella_pine(mesh *m, float x, float z, float y, float height, float radius, color_t leaf,
    color_t bark, unsigned int seed);
/** Conifer of stacked cones (northern climate) */
void shape_fir(mesh *m, float x, float z, float y, float height, float radius, color_t leaf, color_t bark);
void shape_palm(mesh *m, float x, float z, float y, float height, color_t leaf, color_t bark, unsigned int seed);
void shape_bush(mesh *m, float x, float z, float y, float radius, color_t color, unsigned int seed);

/** Statue of a robed figure (height includes the head), standing at y */
void shape_statue_figure(mesh *m, float x, float z, float y, float height, color_t color);

/** Flag on a pole: pole from y up by height, cloth towards +x */
void shape_flag(mesh *m, float x, float z, float y, float height, color_t pole, color_t cloth);

/** Block on a circle round (cx, cz): radius r0..r1, angles a0..a1 (radians), heights y0..y1 */
void shape_sector_block(mesh *m, float cx, float cz, float r0, float r1, float a0, float a1, float y0, float y1,
    color_t side, color_t top);

/** Dark arched opening on a round wall of radius r at angle a: w wide, from y0 to the springing y1 */
void shape_drum_arch(mesh *m, float cx, float cz, float r, float a, float w, float y0, float y1, color_t c);

/** Round wall of `bays` piers with recessed panels between them; the first pier stands at angle `phase` */
void shape_bay_drum(mesh *m, float cx, float cz, float r, float y0, float y1, int bays, float phase,
    float pier_width, color_t pier, color_t panel);

#endif // RENDER3D_SHAPES_H
