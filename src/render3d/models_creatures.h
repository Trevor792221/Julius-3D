#ifndef RENDER3D_MODELS_CREATURES_H
#define RENDER3D_MODELS_CREATURES_H

/**
 * @file
 * Animals, carts and boats after the game's own pictures. All of them stand at the origin and face +x.
 * Animals and carts have the size of walkers (a person is 0.32 high); boats are as large as they are on the map.
 */

#include "render3d/mesh.h"

/** One ring of a body: its middle, half its height and width across the way the body goes, and its colours */
typedef struct {
    float x, y;
    float up, wide;
    color_t top, low;
} body_ring;

/** Smooth body through the rings (at most 12), moved to z; `steps` rings between each two, `columns` corners each */
void creature_body(mesh *m, const body_ring *rings, int count, float z, int steps, int columns);

/** Where things go on an animal */
typedef struct {
    vec3 seat;      // on the back, for a rider
    vec3 chest;     // for a harness
    vec3 mouth;
    vec3 neck;      // where the neck starts
    float width;    // half the width of the back
} animal_places;

#define ANIMAL_POSES 12
#define ANIMAL_STANDS -1.0f     // instead of a phase

/** The animals; `phase` 0 to 1 is a full round of steps, or ANIMAL_STANDS; `fine` makes them smoother, for nearby */
void animal_sheep(mesh *m, float phase, int grazing, int lying, int fine);
void animal_wolf(mesh *m, float phase, int fine);
void animal_zebra(mesh *m, float phase, int fine);
void animal_lion(mesh *m, float phase, int fine);
void animal_dog(mesh *m, int fine);
/** `harness`: colour of straps round chest and belly, 0 for none; gallops when `runs` */
animal_places animal_horse(mesh *m, color_t coat, color_t mane, color_t harness, float phase, int runs, int fine);
/** With the packs of a trader */
void animal_pack_donkey(mesh *m, float phase, int leads, int fine);
animal_places animal_camel(mesh *m, float phase, int fine);
/** With its blanket and platform */
animal_places animal_elephant(mesh *m, float phase, int fine);

/** Blanket over a back from x0 to x1, `top` high and hanging down by `drop` at `wide` to both sides, with a hem */
void animal_blanket(mesh *m, float x0, float x1, float top, float wide, float drop, color_t c, color_t hem, int fine);

/** Wheel standing across z at `c`: a rim with spokes and a hub, or of solid boards when spokes is 0 */
void cart_wheel(mesh *m, vec3 c, float r, int spokes, color_t rim, color_t inside, int fine);
/** Handcart in front of who pushes it, from its hands on; `loads` over 1 piles the goods higher */
void cart_pushed(mesh *m, int resource, int loads, vec3 hand_l, vec3 hand_r, int fine);
/** Cart behind who pulls it, with everything a family owns, and its dog */
void cart_of_migrant(mesh *m, vec3 hand_l, vec3 hand_r, int fine);
/** Cart with a canvas hood, in front of who pushes it */
void cart_covered(mesh *m, vec3 hand_l, vec3 hand_r, int fine);
/** Two-wheeled cars for one who stands in them, middle of the axle at x; the pole goes to `yoke` */
typedef enum { CHARIOT_GOLDEN, CHARIOT_RACING, CHARIOT_WAR } chariot_kind;
void cart_chariot(mesh *m, chariot_kind kind, float x, vec3 yoke, int fine);

/** Boats lie in the water at height 0; `phase` 0 to 1 rocks them */
void boat_trader(mesh *m, float phase, int fine);
/** With its sail set, or furled while the net is out */
void boat_fisher(mesh *m, float phase, int fishing, int fine);
/** The wreck under water with its mast sticking out, and fish that go round it */
void boat_wreck(mesh *m, float phase);
/** What drifts down a river: kind 0 a plank (or a sheep on a raft), 1 twigs, 2 driftwood, 3 fish */
void boat_flotsam(mesh *m, int kind, int sheep, float phase, int fine);
void boat_gulls(mesh *m, float phase);

/** Signpost where people enter (red) or leave (blue) the map, pointing along +x */
void model_signpost(mesh *m, int leaves);

#endif // RENDER3D_MODELS_CREATURES_H
