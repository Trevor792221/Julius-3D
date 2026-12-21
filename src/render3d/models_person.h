#ifndef RENDER3D_MODELS_PERSON_H
#define RENDER3D_MODELS_PERSON_H

/**
 * @file
 * People made for buildings: statues with folded robes and armour, and the actors, gladiators and
 * dockers that move about on them. Hands and feet are given and the arms and legs bend to reach them.
 *
 * Points on a person are v3(forward, up, to its right) in shares of its height.
 */

#include "render3d/mesh.h"

typedef enum {
    PERSON_TOGA,    // long robe with a toga over the left shoulder
    PERSON_ROBE,    // long robe with a belt
    PERSON_TUNIC,   // to the knees, with a belt
    PERSON_ARMOUR,  // cuirass over a kilt of leather straps
    PERSON_LOIN,    // loincloth, bare chest
    PERSON_NYMPH    // cloth wrapped round the hips only
} person_dress;

typedef enum {
    HEAD_CURLS,
    HEAD_BUN,
    HEAD_VEIL,
    HEAD_CREST,     // helmet with a crest from front to back
    HEAD_BRIM,      // gladiator's helmet: a broad brim, a crest and a grille
    HEAD_CAP,
    HEAD_NONE
} person_head;

typedef struct {
    person_dress dress;
    person_head head;
    color_t skin;
    color_t hair;       // or the helmet
    color_t cloth;
    color_t mantle;     // toga, cape or kilt
    color_t trim;       // belt, crest
    int beard;
    int cape;
    int wreath;
    int stone;          // a statue: deeper shades in the folds, no painted eyes
    int coarse;         // fewer triangles, for very small ones
    float bulk;         // broader than usual (1 = not)
    vec3 hand_r, hand_l;
    vec3 foot_r, foot_l;
    float sink;         // the hips are lowered by this
    float bend;         // upper body leaning forward, radians
    float tilt;         // to its right
    float twist;        // turned to its right
    float look;         // head turned to its right
} person;

typedef struct {
    vec3 hand_r, hand_l;    // in the mesh, for things to hold
    vec3 head;
} person_joints;

/** Standing at ease, everything of one stone colour */
person person_statue(person_dress dress, person_head head, color_t stone);

/** Standing at ease, dressed and coloured */
person person_living(person_dress dress, person_head head, color_t cloth);

/** Heading (radians) of something that looks along a shape_face */
float person_heading(int face);

/** Adds a person of height h standing at (x, y, z), looking along heading: 0 = +z, PI / 2 = +x */
person_joints person_build(mesh *m, float x, float y, float z, float h, float heading, const person *p);

/** The point v3(forward, up, right) of a person standing like that */
vec3 person_point(float x, float y, float z, float h, float heading, vec3 local);

/** Blade from a hand along dir, with a crossguard */
void person_sword(mesh *m, vec3 hand, vec3 dir, float length, color_t blade, color_t guard);

/** Domed shield with a rim and a boss, facing along `out`: half its width and height, round or square */
void person_shield(mesh *m, vec3 center, vec3 out, float half_width, float half_height, int square, color_t face,
    color_t rim, color_t boss);

/**
 * Pleated cloth between a top edge a-b and a bottom edge c-d (c under a), seen from both sides.
 * `out` is the depth of the pleats, `wave` moves them along.
 */
void person_drape(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, int pleats, vec3 out, float wave, color_t color, color_t hem);

/** Round tube through `count` points (at most 10) with a radius each */
void person_tube(mesh *m, const vec3 *points, const float *radii, int count, int columns, color_t color);

/** Smooth ellipsoid, darker below the middle if `bottom` is */
void person_ball(mesh *m, vec3 center, float rx, float ry, float rz, int columns, int rows, color_t top, color_t bottom);

/**
 * Where something is at time t (0 to 1) of a movement that repeats, given its places at `count` equal
 * steps: it eases from each to the next.
 */
vec3 person_key(const vec3 *keys, int count, float t);
float person_key1(const float *keys, int count, float t);

/** A person seated among many: a few triangles. `cheer` 0 to 1 raises the arms. */
void person_spectator(mesh *m, float x, float y, float z, float h, float heading, color_t cloth, float cheer);

/** Someone who sits on the ground with the knees drawn up, waiting for work; h: the height when standing */
void person_idler(mesh *m, float x, float y, float z, float h, float heading, color_t cloth);

#endif // RENDER3D_MODELS_PERSON_H
