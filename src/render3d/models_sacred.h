#ifndef RENDER3D_MODELS_SACRED_H
#define RENDER3D_MODELS_SACRED_H

/**
 * @file
 * Parts of the religious buildings, shared by models_religion.c and models_temples.c.
 */

#include "models.h"
#include "models_internal.h"

enum { GOD_CERES, GOD_NEPTUNE, GOD_MERCURY, GOD_MARS, GOD_VENUS };
enum { COL_TUSCAN, COL_DORIC, COL_IONIC, COL_CORINTHIAN };
enum { POSE_ORATOR, POSE_SPEAR, POSE_TRIDENT, POSE_CADUCEUS, POSE_TORCH, POSE_VENUS, POSE_VICTORY, POSE_PLAIN,
    POSE_SPEAR_ONLY /**< POSE_SPEAR without the round shield */ };

#define FIRE 0xe0782a

#define column models_column
#define statue_fig models_statue
#define sign_block models_sign_block
#define mars_statue models_mars_statue

/** Classical column, cheaper than shape_column so whole colonnades fit the budget */
void column(mesh *m, float x, float z, float y0, float y1, float r, int style, color_t c);
/** Statue h tall on y, facing one of the four sides */
void statue_fig(mesh *m, float x, float z, float y, float h, color_t c, int pose, int face, color_t accent);
/** Mars facing +z with his spear and his tall shield, h tall on y */
void mars_statue(mesh *m, float x, float z, float y, float h, color_t c);
/**
 * Block with the god's emblem on its front face at (cx, zf), its foot at y: a sprig for Ceres, a ship for Neptune, a
 * coin for Mercury
 */
void sign_block(mesh *m, float cx, float zf, float y, float angle, float w, float d, float h, color_t stone, int god);

/** The small temples (2 by 2 tiles) and the oracle, in models_shrines.c */
void models_small_temple(mesh *m, int god, unsigned int seed);
void models_oracle(mesh *m, unsigned int seed);
/** The large temples (3 by 3 tiles), in models_temples.c */
void models_large_temple(mesh *m, int god, unsigned int seed);

#endif // RENDER3D_MODELS_SACRED_H
