#ifndef RENDER3D_MODELS_STATUES_H
#define RENDER3D_MODELS_STATUES_H

/**
 * @file
 * Figures of marble for the statues of the city. They are modelled as solid forms that flow into each
 * other (a skull, a brow, folds of cloth) from which a smooth skin is taken, once for each figure.
 * All look towards +z, with their right hand towards -x.
 */

#include "render3d/models_person.h"

typedef enum {
    STATUE_BUST,          // a Roman to below the shoulders, 0.6 high; its round foot is not part of it
    STATUE_SEATED,        // a man in a cloak on a block, 0.52 high
    STATUE_CLOAKED_GUARD, // wrapped in a cloak, the right hand out to a spear, 1 high
    STATUE_SHIELD_GUARD,  // in armour, the right arm out to a shield, the left hand on a sword, 1 high
    STATUE_FACE,          // bearded face in relief on the plane z = 0, 1 high from the chin up
    STATUE_COUNT
} statue_kind;

/** Puts a figure with its foot at (x, y, z), `scale` times its size, turned by `yaw` (+z towards +x) */
void statue_build(mesh *m, statue_kind kind, float x, float y, float z, float scale, float yaw, color_t stone);

/** Where the point (px, py, pz) of a figure put there is */
vec3 statue_point(float x, float y, float z, float scale, float yaw, float px, float py, float pz);

/** Where the limbs of a standing figure 1 high are; [0] is left, [1] right. Same axes as the figures above. */
typedef struct {
    vec3 shoulder[2], elbow[2], hand[2];
    vec3 hip[2], knee[2], ankle[2];
    float look;
    int dress, head;
    int beard, cape, wreath;
    int fine;
} statue_pose;

/** Carves a figure in that pose, h high and `bulk` times as broad as usual, and puts it there like statue_build */
void statue_carve(mesh *m, const statue_pose *pose, float x, float y, float z, float h, float bulk, float yaw, color_t stone);

#endif // RENDER3D_MODELS_STATUES_H
