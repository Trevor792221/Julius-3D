#ifndef RENDER3D_MODELS_ARCADES_H
#define RENDER3D_MODELS_ARCADES_H

/**
 * @file
 * Walls with real arches along a curve, and bands of seats: shared by theatre, amphitheatre, colosseum and hippodrome.
 * In models_arcades.c.
 */

#include "models_person.h"
#include "models_yards.h"

/** The line of a wall on the ground: the point at s along it, d in front of it (at height 0) */
typedef vec3 (*arcade_line)(const void *line, float s, float d);

/** Circle or oval round (cx, cz); s is the angle in radians, 0 = +x and going to +z */
typedef struct {
    float cx, cz, rx, rz;
} arcade_oval;
vec3 arcade_oval_line(const void *oval, float s, float d);

/** Straight wall from (x0, z0) to (x1, z1); its front is to the right when one walks along it seen from above with +z down; s from 0 to its length */
typedef struct {
    float x0, z0, x1, z1;
} arcade_straight;
vec3 arcade_straight_line(const void *straight, float s, float d);

/** Half circle open towards -z with straight sides from z0 on; s from 0 (west end) by length to the east end */
typedef struct {
    float cx, cz, r, z0;
} arcade_horseshoe;
vec3 arcade_horseshoe_line(const void *shoe, float s, float d);
float arcade_horseshoe_length(const arcade_horseshoe *shoe);

/** An arch in a wall: half its half width, spring where the curve starts, depth of the passage; trim = 0: no stones round it */
typedef struct {
    float half, spring, depth, trim_width;
    color_t wall, trim, back;
} arcade_arch;

/** Piece of wall from s0 to s1 (y0 to y1) with an arch in its middle that stands on y0 */
void arcade_bay(mesh *m, arcade_line at, const void *line, float s0, float s1, float y0, float y1, const arcade_arch *arch, int steps);
/** Plain piece of wall in n parts */
void arcade_wall(mesh *m, arcade_line at, const void *line, float s0, float s1, float y0, float y1, float d, int n, color_t c);
/** Bar along the wall from d0 (behind) to d1 (in front) of it, closed at its ends if caps */
void arcade_bar(mesh *m, arcade_line at, const void *line, float s0, float s1, float y0, float y1, float d0, float d1, int n, color_t side, color_t top, int caps);
/** Rows of seats climbing from d0 at y0 to d1 at y1 */
void arcade_seats(mesh *m, arcade_line at, const void *line, float s0, float s1, float d0, float y0, float d1, float y1, int rows, int n, color_t riser, color_t tread, unsigned int seed);
/** Flight of narrow stairs through the seats at s */
void arcade_stairs(mesh *m, arcade_line at, const void *line, float s, float half, float d0, float y0, float d1, float y1, int count, color_t c);
/** People on such seats, facing down; share of the places taken, gap between places; some cheer with t */
void arcade_crowd(mesh *m, arcade_line at, const void *line, float s0, float s1, float unit, float d0, float y0, float d1, float y1, int rows, float gap,
    float h, float share, float t, unsigned int seed);

/** Theatre (2x2) and amphitheatre (3x3), in models_theatres.c */
void models_theater(mesh *m, unsigned int seed);
void models_theater_moving(mesh *m, float t);
void models_amphitheater(mesh *m, unsigned int seed);
void models_amphitheater_moving(mesh *m, float t);
/** Colosseum (5x5), in models_colosseum.c */
void models_colosseum(mesh *m, unsigned int seed);
void models_colosseum_moving(mesh *m, float t);
/** One of the three parts of the hippodrome (5x5 each), in models_hippodrome.c: 0 with the gates, 1 the middle, 2 the curve */
void models_hippodrome(mesh *m, int part, unsigned int seed);
void models_hippodrome_moving(mesh *m, int part, float t);

#endif // RENDER3D_MODELS_ARCADES_H
