#ifndef RENDER3D_MODELS_INTERNAL_H
#define RENDER3D_MODELS_INTERNAL_H

/**
 * @file
 * Shared by the model files: palette, helpers and the builders of each group of buildings.
 */

#include "models.h"

#include "building/building.h"
#include "figure/formation.h"
#include "game/resource.h"
#include "map/grid.h"
#include "map/terrain.h"
#include "render3d/shapes.h"
#include "render3d/texture.h"
#include "scenario/property.h"

#include <math.h>

// Palette
#define PLASTER 0xe6d9bc
#define PLASTER_WARM 0xdcc59c
#define MARBLE 0xf0ede4
#define MARBLE_SHADE 0xd6d0c2
#define TERRACOTTA 0xb4553a
#define TERRACOTTA_DARK 0x8e3f2c
#define WOOD 0x7a5634
#define WOOD_DARK 0x553a22
#define THATCH 0xbfa064
#define CANVAS 0xd9cca6
#define MUDBRICK 0xb89a70
#define STONE 0xa9a397
#define STONE_DARK 0x7f7a70
#define SANDSTONE 0xcdb487
#define PAVING 0xa39b8b
#define DIRT 0x8f7452
#define SOIL 0x6f5436
#define SAND 0xd8c38e
#define WATER 0x3f78a8
#define GRASS 0x6e9443
#define LEAF 0x4f7a32
#define LEAF_DARK 0x3b5e26
#define GOLD 0xd9b23c
#define BRONZE 0xa97b45
#define RED_CLOTH 0xa83232
#define ROCK 0x8d877c
#define SKIN 0xd7a27a
#define IRON 0x5b5b60
#define CLAY 0xa8573a
#define WINDOW 0x3a3028
#define SLATE 0x6e6a6a
#define FLOWER_RED 0xc8414b
#define FLOWER_YELLOW 0xe3c443

#define INSET 0.06f

/** Colours of surfaces with a pattern of their own */
#define MASONRY(c) PATTERN_COLOR(PATTERN_MASONRY, c)
#define COBBLES(c) PATTERN_COLOR(PATTERN_COBBLES, c)
#define BOARDS(c) PATTERN_COLOR(PATTERN_BOARDS, c)

enum {
    ROOF_FLAT = 0,
    ROOF_GABLE_X = 1,
    ROOF_GABLE_Z = 2,
    ROOF_HIP = 3
};

// helpers (models_common.c), with unique names
#define hash models_hash
#define rnd models_rnd
#define resource_color models_resource_color
#define god_color models_god_color
#define add_windows models_add_windows
#define add_door models_add_door
#define house_block models_house_block
#define crates models_crates
#define banner models_banner
#define chimney_smoke_stack models_chimney_smoke_stack
#define small_tree models_small_tree
#define statue_figure models_statue_figure
#define colonnade_building models_colonnade_building
#define small_service models_small_service
#define workshop_building models_workshop_building
#define crenellations models_crenellations

unsigned int hash(unsigned int x);
float rnd(unsigned int seed, int n);
color_t resource_color(int resource);
color_t god_color(int type);
void add_windows(mesh *m, float x0, float z0, float x1, float z1, float y0, int floors,
    float floor_height, float spacing);
void add_door(mesh *m, float x, float z, float y, int facing_z);
float house_block(mesh *m, float x0, float z0, float x1, float z1, float y, float wall_height,
    color_t wall, color_t roof, int roof_type, float roof_height);
void crates(mesh *m, float x0, float z0, float x1, float z1, int count, color_t color, unsigned int seed);
void banner(mesh *m, float x, float z, float y, float height, color_t color);
void chimney_smoke_stack(mesh *m, float x, float z, float y, float height);
void small_tree(mesh *m, float x, float z, float y, float scale, color_t leaf);
void statue_figure(mesh *m, float x, float z, float y, float scale, color_t color);
void colonnade_building(mesh *m, int size, float height, color_t wall, color_t roof);
void small_service(mesh *m, color_t wall, color_t roof, color_t accent, unsigned int seed);
void workshop_building(mesh *m, int size, color_t wall, color_t roof, unsigned int seed);

void crenellations(mesh *m, float x0, float z0, float x1, float z1, float y, color_t color);

/**
 * Builders of each group of buildings: build the model of `b` into `out` and return its MODEL_*
 * value, or return -1 if the building is not of their group.
 */
int models_houses(mesh *out, const building *b);
int models_religion(mesh *out, const building *b);
int models_entertainment(mesh *out, const building *b);
int models_industry(mesh *out, const building *b);
int models_military(mesh *out, const building *b);
int models_services(mesh *out, const building *b);

/** Tents, shacks, hovels and casae (models_huts.c): house level 0 to 7, picture 0 to 5 of the game's group for it */
void models_small_house(mesh *m, int level, int picture, unsigned int seed);
/** Insulae (models_insulae.c): house level 8 to 11 */
void models_insula(mesh *m, int level, int picture, unsigned int seed);
/** Villas (models_villas.c): house level 12 to 15 */
void models_villa(mesh *m, int level, int picture, unsigned int seed);
/** Palaces (models_villas.c): house level 16 to 19 */
void models_palace(mesh *m, int level, int picture, unsigned int seed);

// Barracks and schools, in models_schools.c
void models_barracks(mesh *m, unsigned int seed);
void models_gladiator_school(mesh *m, unsigned int seed);
void models_actor_colony(mesh *m, unsigned int seed);
void models_chariot_maker(mesh *m, unsigned int seed);
void models_gladiator_school_moving(mesh *m, float t);
void models_actor_colony_moving(mesh *m, float t);
void models_chariot_maker_moving(mesh *m, float t);

// Senate, forum, library and market, in models_civic.c; the grand ones are those of good neighbourhoods
void models_senate(mesh *m, unsigned int seed);
void models_senate_grand(mesh *m, unsigned int seed);
void models_senate_moving(mesh *m, int state, float t);
void models_forum(mesh *m, unsigned int seed);
void models_library(mesh *m, unsigned int seed);
void models_market(mesh *m, unsigned int seed);
void models_market_grand(mesh *m, unsigned int seed);
void models_market_moving(mesh *m, int state, float t);

// The governor's house and villa, in models_residences.c
void models_governors_house(mesh *m, unsigned int seed);
void models_governors_villa(mesh *m, unsigned int seed);

// The fort, in models_forts.c
void models_fort(mesh *m, unsigned int seed);
void models_fort_ground(mesh *m, int size, unsigned int seed);

/** Wall face of rough blocks in courses from (x0, z0) to (x1, z1), looking along `out`; in models_schools.c */
void models_block_face(mesh *m, float x0, float z0, float x1, float z1, vec3 out, float y0, float y1, int rows, color_t c, unsigned int seed);
/** Roof slope with ribs and a thick lower edge; a-b is the eave, d-c the upper edge; in models_residences.c */
void models_tiles(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, color_t k);

// The mission post and the natives, in models_natives.c
void models_mission_post(mesh *m, unsigned int seed);
void models_native_hut(mesh *m, int wide, unsigned int seed);
void models_native_meeting(mesh *m, unsigned int seed);
/** Whether a native hut is drawn as the wider of the two kinds on the map */
int models_wide_native_hut(const building *b);

// The warehouse with its goods and the reservoir, in models_storage.c
void models_warehouse(mesh *m, unsigned int seed);
/** One of the platforms, with 0 to 4 loads on it */
void models_warehouse_space(mesh *m, int resource, int loads, unsigned int seed);
/** One load of goods round (x, z) */
void models_goods(mesh *m, int resource, float x, float y, float z, unsigned int seed);
void models_reservoir(mesh *m, unsigned int seed);

// Raw materials and the plants of the farms (on the tile that begins at (x0, z0)), in models_land.c
void models_marble_quarry(mesh *m, unsigned int seed);
void models_marble_quarry_moving(mesh *m, float t);
void models_iron_mine(mesh *m, unsigned int seed);
void models_iron_mine_moving(mesh *m, float t);
void models_timber_yard(mesh *m, unsigned int seed);
void models_timber_yard_moving(mesh *m, float t);
void models_vegetables(mesh *m, float x0, float z0, int stage, unsigned int seed);
/** The farms, in models_farms.c: the house on its 2x2 plot, and what grows on the tile that begins at (x0, z0) */
void models_farmhouse(mesh *m, unsigned int seed);
void models_wheat(mesh *m, float x0, float z0, int stage, unsigned int seed);
void models_olive(mesh *m, float x0, float z0, int stage, unsigned int seed);
void models_pigsty(mesh *m, float x0, float z0, int stage, unsigned int seed);
/** Slope of old tiles like models_tiles, with single tiles that are bleached or blackened */
void models_old_tiles(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, color_t k, unsigned int seed);
/** Tapering cypress of many small tufts */
void models_cypress(mesh *m, float x, float z, float h, float r, unsigned int seed);
/** Ploughed field of the natives */
void models_native_field(mesh *m, unsigned int seed);
/** Statues with their squares, well and fountains (kinds 0 to 3), in models_monuments.c */
void models_medium_statue(mesh *m, unsigned int seed);
void models_large_statue(mesh *m, unsigned int seed);
void models_well(mesh *m, unsigned int seed);
void models_fountain(mesh *m, int kind, unsigned int seed);
/** Tower and gatehouse (its passages run along z), in models_ramparts.c with the city walls */
void models_tower(mesh *m, unsigned int seed);
void models_gatehouse(mesh *m, unsigned int seed);
/** Granary with its hoist, in models_granary.c; its state: MODEL_WORKING | bays that are full (0 to 4) << 1 */
void models_granary(mesh *m, unsigned int seed);
void models_granary_moving(mesh *m, int state, float t);
/** How the fountain with the lion (kind 1) stands on its tile; its water moves with it */
#define MODELS_LION_YAW -0.237f
#define MODELS_LION_X 0.47f
#define MODELS_LION_Z 0.47f
void models_vines(mesh *m, float x0, float z0, int stage, unsigned int seed);

// The harbour, in models_harbour.c, with the water on the north side (z = 0)
void models_shipyard(mesh *m, int stem_to_water, unsigned int seed);
void models_wharf(mesh *m, unsigned int seed);
void models_dock(mesh *m, unsigned int seed);
void models_dock_moving(mesh *m, int state, float t);
/** Big wooden wheel men walk in, its axle along x, turned by `turn` radians */
void models_treadwheel(mesh *m, vec3 c, float r, float w, float turn, color_t col);

// The small public buildings, in models_offices.c
void models_doctor(mesh *m, unsigned int seed);
void models_barber(mesh *m, unsigned int seed);
void models_prefecture(mesh *m, unsigned int seed);
void models_engineers_post(mesh *m, unsigned int seed);
void models_prefecture_moving(mesh *m, int state, float t);
void models_engineers_post_moving(mesh *m, int state, float t);

// The workshops, in models_workshops.c
void models_wine_workshop(mesh *m, unsigned int seed);
void models_oil_workshop(mesh *m, unsigned int seed);
void models_weapons_workshop(mesh *m, unsigned int seed);
void models_furniture_workshop(mesh *m, unsigned int seed);
void models_pottery_workshop(mesh *m, unsigned int seed);
void models_wine_workshop_moving(mesh *m, int state, float t);
void models_oil_workshop_moving(mesh *m, int state, float t);
void models_weapons_workshop_moving(mesh *m, int state, float t);
void models_furniture_workshop_moving(mesh *m, int state, float t);
void models_pottery_workshop_moving(mesh *m, int state, float t);
/** The raw material that waits in the yard of a workshop, at its front corner */
void models_raw_material(mesh *m, int resource, unsigned int seed);

/** Builders of the moving parts of each group, see model_building_moving() */
void models_religion_moving(mesh *out, const building *b, int state, float t);
void models_entertainment_moving(mesh *out, const building *b, int state, float t);
void models_industry_moving(mesh *out, const building *b, int state, float t);
void models_military_moving(mesh *out, const building *b, int state, float t);
void models_services_moving(mesh *out, const building *b, int state, float t);

/** Up and down once in a round: 0 at t = 0, 1 halfway */
float models_swing(float t);

/** 0 before t = a, 1 after t = b, eased between them */
float models_ease(float t, float a, float b);
/**
 * Cloth fixed at the edge a-b that reaches to a + along: a flag at its pole or a banner on its bar. It waves
 * towards out by amp at its free end; t: 0 to 1, repeats. The last tenth has the colour of the hem.
 */
void models_cloth(mesh *m, vec3 a, vec3 b, vec3 along, vec3 out, float amp, float t, color_t color, color_t hem);
/** Round pool at height y with rings running outwards and light playing on them */
void models_pool(mesh *m, float cx, float y, float cz, float r, int rings, int segments, float t, color_t deep, color_t light);
/** A fire of height h on a bed of radius r, flickering with t (0 to 1, repeats); gives its own light at night */
void models_flames(mesh *m, float x, float y, float z, float r, float h, float t);

/** Which of the game's four fountains this is (0 to 3) */
int models_fountain_kind(const building *b);
/** Whether a bath house is the grander one that the game puts in good neighbourhoods */
int models_fancy_bathhouse(const building *b);
/** The same for the senate and for markets */
int models_fancy_senate(const building *b);
int models_fancy_market(const building *b);

/** Quarter turns that line up a passage building (gatehouse, arch) with its road */
int models_passage_turns(const building *b);

/** Glass of tall windows: lit at night like the other windows */
#define WINDOW_GLASS 0x4a7488

/**
 * Ornaments (models_decor.c). On walls: (x, z) is a point at the foot of the wall that looks to `face`, s runs along
 * it from there, d is how far they stand out of it.
 */

/** Flat strip through `count` points (s, y), w wide */
void decor_ribbon(mesh *m, float x, float z, int face, const float (*pt)[2], int count, float w, float d, color_t c);
/** One tendril: from (s, y) it curls inwards round a flower, r its radius; turn: 1 or -1, flip: 1 = up, -1 = down */
void decor_tendril(mesh *m, float x, float z, int face, float s, float y, float r, float turn, float flip, float d, color_t c);
/** A band of carved tendrils from s0 to s1 and y0 to y1: a panel of a darker stone, the carving on it */
void decor_carved_band(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, color_t panel,
    color_t relief);
/** Moulding round an arched opening: from y0 up to its springing, round it with radius r and down again; w wide */
void decor_arch_frame(mesh *m, float x, float z, int face, float s, float y0, float spring, float r, float w, float d,
    color_t c);
/** Lines of writing, in words of different lengths */
void decor_writing(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, int rows, float height,
    float d, color_t ink, unsigned int seed);
/** Arched window of blue glass with glazing bars, w wide and h high from y */
void decor_lattice_window(mesh *m, float x, float z, int face, float s, float y, float w, float h, color_t frame);
/**
 * Wall with a row of open arches in it, from s0 to s1 and y0 to y1: hw is half the width of an arch, sill and spring
 * the height where it begins and where its curve starts. Behind it, `depth` further in, a wall in the shade.
 */
void decor_arcade(mesh *m, float x, float z, int face, float s0, float s1, float y0, float y1, int count, float hw,
    float sill, float spring, float depth, color_t wall, color_t inside);
/** A great unrolled scroll that stands on a roof, seen from both sides; (x, y, z) the middle of its lower edge */
void decor_scroll(mesh *m, float x, float y, float z, float w, float h, color_t gold);
/** Dish of a sundial that leans back to the sky, on a marble foot */
void decor_sundial(mesh *m, float x, float z, float y, float r, color_t marble);
/** Clay pot with a spiky green plant, s about the radius of the pot */
void decor_potted_plant(mesh *m, float x, float z, float y, float s, unsigned int seed);
/** Square-section beam from a to b, w half its width */
void decor_beam(mesh *m, vec3 a, vec3 b, float w, color_t c);
/** Board from a to b, w wide and h thick */
void decor_board(mesh *m, vec3 a, vec3 b, float w, float h, color_t c);

#endif // RENDER3D_MODELS_INTERNAL_H
