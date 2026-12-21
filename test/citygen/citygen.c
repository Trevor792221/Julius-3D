// citygen: builds the "one of everything" showcase city headlessly and saves it.
//
// It designs a 100x100 map with the scenario editor code (sea, river, rocks, forest,
// meadow, natives, entry/exit and river points), starts it as a custom scenario, then
// lays out a city with the game's own construction code: at least one of every building
// the player can build. It runs the real simulation until people have moved in and the
// city works, then writes a normal saved game.
//
// Everything is placed on day one, far ahead of the workforce, so while people move in
// the trainer's no-fire/collapse toggle is on and small festivals keep the gods calm.
// The last year runs with no help at all, and the save is written after it.
//
// Usage: citygen <output.sav> [years_to_simulate]   (default 6)
//        citygen --check <saved.sav> [months]        load a save and let it run on its own
// Set CITYGEN_DEBUG=1 for monthly diagnostics, CITYGEN_MAP=1 for an ASCII map at the end.
// Needs c32.emp in the working directory (copied there by CMake).

#include "building/building.h"
#include "building/construction.h"
#include "building/count.h"
#include "building/house_evolution.h"
#include "building/menu.h"
#include "building/model.h"
#include "building/properties.h"
#include "building/storage.h"
#include "building/warehouse.h"
#include "city/buildings.h"
#include "city/data_private.h"
#include "city/festival.h"
#include "city/finance.h"
#include "city/constants.h"
#include "city/labor.h"
#include "city/population.h"
#include "city/ratings.h"
#include "city/resource.h"
#include "core/string.h"
#include "core/time.h"
#include "editor/tool.h"
#include "empire/city.h"
#include "empire/empire.h"
#include "empire/object.h"
#include "empire/trade_route.h"
#include "empire/type.h"
#include "figure/figure.h"
#include "figure/formation.h"
#include "figure/type.h"
#include "game/file.h"
#include "game/file_editor.h"
#include "game/game.h"
#include "game/settings.h"
#include "game/state.h"
#include "game/trainer.h"
#include "game/time.h"
#include "map/bridge.h"
#include "map/building.h"
#include "map/grid.h"
#include "map/property.h"
#include "map/road_access.h"
#include "map/road_network.h"
#include "map/routing_terrain.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "scenario/data.h"
#include "scenario/editor.h"
#include "scenario/editor_map.h"
#include "scenario/property.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAP_SIZE_INDEX 3 // 100 x 100
#define SCENARIO_FILE "Everything.map"
#define EMPIRE_ID 6

// labor categories (city/labor.c)
#define LABOR_FOOD 1
#define LABOR_ENGINEERING 2
#define LABOR_WATER 3
#define LABOR_PREFECTURES 4
#define LABOR_HEALTH 7
#define LABOR_RELIGION 8

static int failures;
static unsigned int millis;

// ---------------------------------------------------------------------------
// helpers

static const char *type_name(building_type t)
{
    static char buf[16];
    snprintf(buf, sizeof(buf), "type %d", (int) t);
    return buf;
}

static void fail(const char *what, building_type type, int x, int y)
{
    printf("  FAILED %s %s at %d,%d\n", what, type_name(type), x, y);
    failures++;
}

static void run_ticks(int ticks)
{
    setting_reset_speeds(500, setting_scroll_speed());
    for (int i = 0; i < ticks; i++) {
        millis += 2;
        time_set_millis(millis);
        game_run();
    }
}

// Runs the same start/update/place sequence a player's click (or drag) goes through.
static int construct(building_type type, int x1, int y1, int x2, int y2)
{
    int before_money = city_finance_treasury();
    int before_building = map_building_at(map_grid_offset(x2, y2));
    building_construction_set_type(type);
    building_construction_start(x1, y1, map_grid_offset(x1, y1));
    if (!building_construction_in_progress()) {
        building_construction_clear_type();
        return 0;
    }
    if (type == BUILDING_LOW_BRIDGE || type == BUILDING_SHIP_BRIDGE) {
        int length, direction;
        map_bridge_calculate_length_direction(x2, y2, &length, &direction);
    }
    building_construction_update(x2, y2, map_grid_offset(x2, y2));
    building_construction_place();
    building_construction_clear_type();
    int after_building = map_building_at(map_grid_offset(x2, y2));
    return city_finance_treasury() < before_money || (after_building && after_building != before_building);
}

static int build_at(building_type type, int x, int y)
{
    return construct(type, x, y, x, y);
}

static void must_build(building_type type, int x, int y)
{
    if (!build_at(type, x, y)) {
        fail("place", type, x, y);
    }
}

static int is_clear(int x, int y, int w, int h)
{
    for (int dy = 0; dy < h; dy++) {
        for (int dx = 0; dx < w; dx++) {
            if (!map_grid_is_inside(x + dx, y + dy, 1)) {
                return 0;
            }
            if (map_terrain_is(map_grid_offset(x + dx, y + dy), TERRAIN_NOT_CLEAR)) {
                return 0;
            }
        }
    }
    return 1;
}

static int building_size(building_type type)
{
    if (type == BUILDING_WAREHOUSE) {
        return 3;
    }
    return building_properties_for_type(type)->size;
}

// Finds the first spot in the region (scanning rows) where the building fits and touches a road.
static int place_in(building_type type, int x1, int y1, int x2, int y2)
{
    int size = building_size(type);
    for (int y = y1; y + size - 1 <= y2; y++) {
        for (int x = x1; x + size - 1 <= x2; x++) {
            if (!is_clear(x, y, size, size)) {
                continue;
            }
            if (!map_has_road_access(x, y, size, 0)) {
                continue;
            }
            if (build_at(type, x, y)) {
                return 1;
            }
        }
    }
    fail("find spot for", type, x1, y1);
    return 0;
}

static void road(int x1, int y1, int x2, int y2)
{
    // straight lines only, tile by tile so the route is exactly what we ask for
    int dx = (x2 > x1) - (x2 < x1);
    int dy = (y2 > y1) - (y2 < y1);
    int x = x1, y = y1;
    while (1) {
        int offset = map_grid_offset(x, y);
        if (!map_terrain_is(offset, TERRAIN_ROAD)) {
            if (!build_at(BUILDING_ROAD, x, y)) {
                fail("road", BUILDING_ROAD, x, y);
            }
        }
        if (x == x2 && y == y2) {
            break;
        }
        x += dx;
        y += dy;
    }
}

static void line_of(building_type type, int x1, int y1, int x2, int y2)
{
    int dx = (x2 > x1) - (x2 < x1);
    int dy = (y2 > y1) - (y2 < y1);
    int x = x1, y = y1;
    while (1) {
        if (!build_at(type, x, y)) {
            fail("line", type, x, y);
        }
        if (x == x2 && y == y2) {
            break;
        }
        x += dx;
        y += dy;
    }
}

static void houses(int x1, int y1, int x2, int y2)
{
    construct(BUILDING_HOUSE_VACANT_LOT, x1, y1, x2, y2);
}

// ---------------------------------------------------------------------------
// map design (editor)

static void paint(int x1, int y1, int x2, int y2, int terrain)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            map_terrain_set(map_grid_offset(x, y), terrain);
        }
    }
}

static void editor_place(tool_type tool, int x, int y)
{
    map_tile tile;
    tile.x = x;
    tile.y = y;
    tile.grid_offset = map_grid_offset(x, y);
    editor_tool_set_type(tool);
    editor_tool_start_use(&tile);
    editor_tool_end_use(&tile);
}

static void design_map(void)
{
    printf("Designing map\n");
    game_file_editor_create_scenario(MAP_SIZE_INDEX);

    paint(88, 0, 99, 99, TERRAIN_WATER);      // sea along the east edge
    paint(34, 62, 87, 67, TERRAIN_WATER);     // river running into the sea
    paint(1, 1, 6, 9, TERRAIN_ROCK);          // quarry / mine rocks
    paint(1, 11, 6, 19, TERRAIN_TREE);        // forest
    paint(31, 26, 84, 28, TERRAIN_MEADOW);    // farmland strips inside the city
    paint(31, 2, 84, 4, TERRAIN_MEADOW);
    paint(23, 1, 28, 5, TERRAIN_WATER);       // pond for the clay pits
    paint(36, 76, 46, 92, TERRAIN_MEADOW);    // meadow south of the river
    paint(78, 88, 86, 97, TERRAIN_TREE);      // woods near the native village
    paint(34, 94, 40, 98, TERRAIN_ROCK);
    paint(2, 44, 7, 52, TERRAIN_WATER);       // lake for the export district's clay pits
    paint(13, 56, 24, 59, TERRAIN_MEADOW);    // olive groves in the export district

    map_tiles_update_all_water();
    map_tiles_update_all_rocks();
    map_tiles_update_region_trees(0, 0, 99, 99);
    map_tiles_update_all_meadow();
    map_tiles_update_all_empty_land();

    scenario_editor_set_entry_point(0, 30);
    scenario_editor_set_exit_point(0, 28);   // open land beside the main road
    scenario_editor_set_river_entry_point(99, 2);
    scenario_editor_set_river_exit_point(99, 97);
    scenario_editor_set_fishing_point(0, 93, 22);
    scenario_editor_set_fishing_point(1, 94, 50);
    scenario_editor_set_fishing_point(2, 93, 80);
    scenario_editor_set_herd_point(0, 12, 80);
    scenario_editor_set_herd_point(1, 22, 88);

    // native village south of the river
    editor_place(TOOL_NATIVE_CENTER, 68, 82);
    int huts[][2] = {{64, 79}, {66, 79}, {71, 79}, {73, 81}, {64, 85}, {66, 86}, {71, 85}, {73, 86}};
    for (int i = 0; i < 8; i++) {
        editor_place(TOOL_NATIVE_HUT, huts[i][0], huts[i][1]);
    }
    int fields[][2] = {{62, 82}, {62, 83}, {63, 82}, {63, 83}, {75, 82}, {75, 83}, {76, 82}, {76, 83}};
    for (int i = 0; i < 8; i++) {
        editor_place(TOOL_NATIVE_FIELD, fields[i][0], fields[i][1]);
    }

    string_copy(string_from_ascii("A test city with at least one of every building"),
        scenario.brief_description, MAX_BRIEF_DESCRIPTION);
    string_copy(string_from_ascii("A showcase city: every building in the game, all working. "
        "Generated by test/citygen."), scenario.briefing, MAX_BRIEFING);
    scenario.empire.id = EMPIRE_ID;
    scenario.initial_funds = 99999;
    scenario.rescue_loan = 5000;
    scenario.player_rank = 7;
    scenario.start_year = -100;
    scenario.climate = 0;
    scenario.is_open_play = 1;
    scenario.open_play_scenario_id = 12;
    scenario.win_criteria.culture.enabled = 0;
    scenario.win_criteria.prosperity.enabled = 0;
    scenario.win_criteria.peace.enabled = 0;
    scenario.win_criteria.favor.enabled = 0;

    if (!game_file_editor_write_scenario(SCENARIO_FILE)) {
        printf("Unable to write scenario\n");
        exit(1);
    }
}

// ---------------------------------------------------------------------------
// city layout

// Residential grid: east-west roads every 5 tiles, houses two deep on both sides.
static const int res_roads_y[] = {5, 10, 15, 20, 25};
#define RES_X1 30
#define RES_X2 85

static void lay_roads(void)
{
    printf("Laying roads\n");
    road(0, 30, 86, 30);                 // main road from the entry point
    road(30, 2, 30, 61);                 // west avenue
    road(45, 2, 45, 61);
    road(66, 2, 66, 61);
    road(85, 2, 85, 61);                 // coast road
    for (int i = 0; i < 5; i++) {
        road(RES_X1, res_roads_y[i], RES_X2, res_roads_y[i]);
    }
    road(30, 38, 85, 38);                // civic district
    road(30, 46, 85, 46);
    road(30, 54, 85, 54);
    road(30, 61, 33, 61);
    // industry
    road(9, 1, 9, 30);
    road(9, 10, 29, 10);
    road(9, 20, 29, 20);
    road(9, 25, 25, 25);
    // to the bridges and the native village
    road(50, 55, 50, 61);
    road(72, 55, 72, 61);
    road(50, 68, 50, 74);
    road(72, 68, 72, 74);
    road(50, 74, 80, 74);
    road(36, 68, 49, 68);
    road(36, 68, 36, 74);
    map_road_network_update();
}

static void lay_bridges(void)
{
    printf("Building bridges\n");
    // start on the first water tile next to the north shore, end on the last one
    if (!construct(BUILDING_LOW_BRIDGE, 50, 62, 50, 62)) {
        fail("bridge", BUILDING_LOW_BRIDGE, 50, 62);
    }
    if (!construct(BUILDING_SHIP_BRIDGE, 72, 62, 72, 62)) {
        fail("bridge", BUILDING_SHIP_BRIDGE, 72, 62);
    }
    map_road_network_update();
}

static void reservoir(int cx, int cy)
{
    if (!construct(BUILDING_DRAGGABLE_RESERVOIR, cx, cy, cx, cy)) {
        fail("reservoir", BUILDING_RESERVOIR, cx, cy);
    }
}

static void aqueduct(int x1, int y1, int x2, int y2)
{
    line_of(BUILDING_AQUEDUCT, x1, y1, x2, y2);
}

static void lay_water(void)
{
    printf("Building water supply\n");
    reservoir(38, 60);                  // intake on the river bank
    aqueduct(38, 58, 38, 13);           // trunk line north
    // row 1: y 12..14
    aqueduct(39, 13, 39, 13);
    reservoir(41, 13);
    aqueduct(43, 13, 54, 13);
    reservoir(56, 13);
    aqueduct(58, 13, 71, 13);
    reservoir(73, 13);
    // row 2: y 22..24
    aqueduct(39, 23, 39, 23);
    reservoir(41, 23);
    aqueduct(43, 23, 54, 23);
    reservoir(56, 23);
    aqueduct(58, 23, 71, 23);
    reservoir(73, 23);
    // civic district: y 49..51
    aqueduct(39, 50, 39, 50);
    reservoir(41, 50);
    aqueduct(43, 50, 61, 50);
    reservoir(63, 50);
    map_tiles_update_all_aqueducts(0);
}

static void lay_defenses(void)
{
    printf("Building walls, gatehouse, tower and arch\n");
    // two-thick wall across the main road with a gatehouse on the road
    for (int x = 26; x <= 27; x++) {
        line_of(BUILDING_WALL, x, 26, x, 29);
        line_of(BUILDING_WALL, x, 32, x, 37);
    }
    must_build(BUILDING_GATEHOUSE, 26, 30);
    must_build(BUILDING_TOWER, 26, 26);
    must_build(BUILDING_TOWER, 26, 34);

    city_buildings_earn_triumphal_arch();
    must_build(BUILDING_TRIUMPHAL_ARCH, 34, 29);
}

static void lay_industry(void)
{
    printf("Building industry\n");
    must_build(BUILDING_MARBLE_QUARRY, 7, 2);
    must_build(BUILDING_MARBLE_QUARRY, 7, 5);
    must_build(BUILDING_IRON_MINE, 7, 8);
    place_in(BUILDING_TIMBER_YARD, 7, 11, 8, 19);
    place_in(BUILDING_TIMBER_YARD, 7, 11, 8, 19);
    place_in(BUILDING_TIMBER_YARD, 7, 11, 8, 19);

    // clay pits by the pond
    for (int i = 0; i < 4; i++) {
        place_in(BUILDING_CLAY_PIT, 18, 6, 29, 9);
    }
    place_in(BUILDING_WAREHOUSE, 11, 11, 29, 19);
    place_in(BUILDING_WAREHOUSE, 11, 11, 29, 19);
    place_in(BUILDING_POTTERY_WORKSHOP, 11, 11, 29, 19);
    place_in(BUILDING_FURNITURE_WORKSHOP, 11, 11, 29, 19);
    place_in(BUILDING_WEAPONS_WORKSHOP, 11, 1, 29, 9);
    place_in(BUILDING_WINE_WORKSHOP, 11, 11, 29, 19);
    place_in(BUILDING_OIL_WORKSHOP, 11, 11, 29, 19);
    place_in(BUILDING_FURNITURE_WORKSHOP, 11, 11, 29, 19);
    place_in(BUILDING_POTTERY_WORKSHOP, 11, 11, 29, 19);
    place_in(BUILDING_FURNITURE_WORKSHOP, 11, 21, 25, 27);
    place_in(BUILDING_POTTERY_WORKSHOP, 11, 21, 25, 27);
    place_in(BUILDING_OIL_WORKSHOP, 11, 21, 25, 27);
    place_in(BUILDING_WINE_WORKSHOP, 11, 21, 25, 27);
    place_in(BUILDING_WAREHOUSE, 11, 21, 25, 27);
    place_in(BUILDING_TIMBER_YARD, 7, 11, 8, 19);
    place_in(BUILDING_WAREHOUSE, 11, 1, 29, 9);
    place_in(BUILDING_PREFECTURE, 11, 1, 29, 9);
    place_in(BUILDING_ENGINEERS_POST, 11, 1, 29, 9);
    place_in(BUILDING_PREFECTURE, 11, 11, 29, 19);
    place_in(BUILDING_ENGINEERS_POST, 11, 11, 29, 19);


    // Farms on the meadow strip between the housing blocks and the main road:
    // their workers live right next door and the granaries are a short walk away.
    building_type farms[] = {
        BUILDING_WHEAT_FARM, BUILDING_VEGETABLE_FARM, BUILDING_FRUIT_FARM, BUILDING_OLIVE_FARM,
        BUILDING_VINES_FARM, BUILDING_PIG_FARM, BUILDING_WHEAT_FARM, BUILDING_VEGETABLE_FARM,
        BUILDING_FRUIT_FARM, BUILDING_WHEAT_FARM, BUILDING_PIG_FARM, BUILDING_OLIVE_FARM,
        BUILDING_VINES_FARM, BUILDING_WHEAT_FARM, BUILDING_VEGETABLE_FARM, BUILDING_FRUIT_FARM
    };
    for (unsigned int i = 0; i < sizeof(farms) / sizeof(farms[0]); i++) {
        place_in(farms[i], 31, 26, 84, 28);
    }
    building_type north_farms[] = {
        BUILDING_WHEAT_FARM, BUILDING_VEGETABLE_FARM, BUILDING_FRUIT_FARM, BUILDING_PIG_FARM,
        BUILDING_WHEAT_FARM, BUILDING_VEGETABLE_FARM, BUILDING_FRUIT_FARM, BUILDING_PIG_FARM,
        BUILDING_WHEAT_FARM, BUILDING_VEGETABLE_FARM, BUILDING_FRUIT_FARM, BUILDING_PIG_FARM,
        BUILDING_WHEAT_FARM, BUILDING_VEGETABLE_FARM, BUILDING_FRUIT_FARM, BUILDING_WHEAT_FARM
    };
    for (unsigned int i = 0; i < sizeof(north_farms) / sizeof(north_farms[0]); i++) {
        place_in(north_farms[i], 31, 2, 84, 4);
    }
}

static void lay_waterfront(void)
{
    printf("Building waterfront\n");
    // short road spurs to the shore so the 2x2 water buildings touch a road
    int placed_dock = 0;
    for (int y = 32; y <= 58 && !placed_dock; y++) {
        if (is_clear(86, y, 2, 3) && build_at(BUILDING_DOCK, 86, y)) {
            placed_dock = 1;
        }
    }
    if (!placed_dock) {
        fail("dock", BUILDING_DOCK, 86, 32);
    }
    int placed_wharf = 0, placed_wharf2 = 0, placed_shipyard = 0;
    for (int y = 32; y <= 59; y++) {
        if (!is_clear(86, y, 2, 2)) {
            continue;
        }
        building_type t = !placed_shipyard ? BUILDING_SHIPYARD : BUILDING_WHARF;
        if (placed_wharf2) {
            break;
        }
        road(86, y, 86, y);
        if (build_at(t, 87, y)) {
            if (t == BUILDING_SHIPYARD) placed_shipyard = 1;
            else if (!placed_wharf) placed_wharf = 1;
            else placed_wharf2 = 1;
            y += 2;
        }
    }
    if (!placed_shipyard) fail("shipyard", BUILDING_SHIPYARD, 87, 32);
    if (!placed_wharf) fail("wharf", BUILDING_WHARF, 87, 32);
    map_road_network_update();
}

static void lay_civic(void)
{
    printf("Building civic district\n");
    // block rows: 31..37, 39..45, 47..53, 55..61 ; columns 31..44, 46..65, 67..84
    place_in(BUILDING_SENATE, 46, 31, 65, 37);
    place_in(BUILDING_FORUM, 46, 31, 65, 37);
    place_in(BUILDING_GOVERNORS_PALACE, 67, 31, 84, 37);
    place_in(BUILDING_GOVERNORS_VILLA, 67, 31, 84, 37);
    place_in(BUILDING_GOVERNORS_HOUSE, 67, 31, 84, 37);
    place_in(BUILDING_HIPPODROME, 46, 39, 65, 45);
    place_in(BUILDING_CHARIOT_MAKER, 67, 39, 84, 45);
    place_in(BUILDING_COLOSSEUM, 67, 39, 84, 45);
    place_in(BUILDING_LION_HOUSE, 67, 39, 84, 45);
    place_in(BUILDING_GLADIATOR_SCHOOL, 31, 39, 44, 45);
    place_in(BUILDING_ACTOR_COLONY, 31, 39, 44, 45);
    place_in(BUILDING_GRANARY, 31, 31, 44, 37);
    place_in(BUILDING_MARKET, 31, 31, 44, 37);
    place_in(BUILDING_WAREHOUSE, 46, 47, 65, 53);
    place_in(BUILDING_GRANARY, 46, 47, 65, 53);
    place_in(BUILDING_BARRACKS, 67, 47, 84, 53);
    place_in(BUILDING_MILITARY_ACADEMY, 67, 47, 84, 53);
    place_in(BUILDING_FORT_LEGIONARIES, 51, 55, 65, 61);
    place_in(BUILDING_FORT_JAVELIN, 73, 55, 84, 61);
    place_in(BUILDING_FORT_MOUNTED, 31, 47, 44, 53);
    place_in(BUILDING_PREFECTURE, 31, 47, 44, 53);
    place_in(BUILDING_ENGINEERS_POST, 46, 31, 65, 37);
    place_in(BUILDING_PREFECTURE, 67, 47, 84, 53);
    place_in(BUILDING_ENGINEERS_POST, 67, 47, 84, 53);
    place_in(BUILDING_PREFECTURE, 46, 55, 65, 61);
    place_in(BUILDING_HOSPITAL, 31, 39, 44, 45);
}

// Services embedded in the housing grid. Bands are the house rows between two roads.
static void lay_residential_services(void)
{
    printf("Building residential services\n");
    // column segments between the north-south roads
    const int ax1 = 31, ax2 = 44, bx1 = 46, bx2 = 65, cx1 = 67, cx2 = 84;

    // upscale block: gardens and statues around the middle segment
    must_build(BUILDING_LARGE_STATUE, 50, 6);
    must_build(BUILDING_MEDIUM_STATUE, 54, 6);
    must_build(BUILDING_SMALL_STATUE, 57, 6);
    must_build(BUILDING_SMALL_STATUE, 57, 9);
    construct(BUILDING_GARDENS, 58, 7, 61, 8);
    construct(BUILDING_GARDENS, 46, 8, 49, 9);
    must_build(BUILDING_MEDIUM_STATUE, 62, 7);
    construct(BUILDING_GARDENS, 50, 21, 53, 21);
    construct(BUILDING_GARDENS, 59, 24, 62, 24);
    must_build(BUILDING_SMALL_STATUE, 64, 24);
    // plaza on the road through the upscale block
    if (!construct(BUILDING_PLAZA, 47, 10, 64, 10)) {
        fail("plaza", BUILDING_PLAZA, 47, 10);
    }

    // tax collectors
    place_in(BUILDING_FORUM, ax1, 16, ax2, 19);
    place_in(BUILDING_FORUM, bx1, 21, bx2, 24);
    place_in(BUILDING_FORUM, cx1, 6, cx2, 9);
    place_in(BUILDING_FORUM, 11, 21, 25, 27);

    // band y 6..9 (the north farm strip lies above it)
    place_in(BUILDING_SCHOOL, ax1, 6, ax2, 9);
    place_in(BUILDING_DOCTOR, ax1, 6, ax2, 9);
    place_in(BUILDING_BARBER, ax1, 6, ax2, 9);
    place_in(BUILDING_MARKET, bx1, 6, bx2, 9);
    place_in(BUILDING_LIBRARY, bx1, 6, bx2, 9);
    place_in(BUILDING_SMALL_TEMPLE_MERCURY, bx1, 6, bx2, 9);
    place_in(BUILDING_SCHOOL, cx1, 6, cx2, 9);
    place_in(BUILDING_SMALL_TEMPLE_MARS, cx1, 6, cx2, 9);
    place_in(BUILDING_BARBER, cx1, 6, cx2, 9);
    // band y 6..9
    place_in(BUILDING_MARKET, ax1, 6, ax2, 9);
    place_in(BUILDING_SMALL_TEMPLE_CERES, ax1, 6, ax2, 9);
    place_in(BUILDING_PREFECTURE, ax1, 6, ax2, 9);
    place_in(BUILDING_MARKET, cx1, 6, cx2, 9);
    place_in(BUILDING_THEATER, cx1, 6, cx2, 9);
    place_in(BUILDING_DOCTOR, cx1, 6, cx2, 9);
    place_in(BUILDING_ENGINEERS_POST, cx1, 6, cx2, 9);

    // band y 11..14 (reservoirs on 12..14)
    place_in(BUILDING_MARKET, ax1, 11, ax2, 14);
    place_in(BUILDING_MARKET, cx1, 11, cx2, 14);
    place_in(BUILDING_LIBRARY, ax1, 11, ax2, 14);
    place_in(BUILDING_ENGINEERS_POST, ax1, 11, ax2, 14);
    place_in(BUILDING_THEATER, bx1, 11, bx2, 14);
    place_in(BUILDING_SMALL_TEMPLE_VENUS, cx1, 11, cx2, 14);
    place_in(BUILDING_BATHHOUSE, cx1, 11, cx2, 14);

    // band y 16..19
    place_in(BUILDING_GRANARY, cx1, 16, cx2, 19);
    place_in(BUILDING_BATHHOUSE, ax1, 16, ax2, 19);
    place_in(BUILDING_SMALL_TEMPLE_NEPTUNE, ax1, 16, ax2, 19);
    place_in(BUILDING_ACADEMY, bx1, 16, bx2, 19);
    place_in(BUILDING_MARKET, bx1, 16, bx2, 19);
    place_in(BUILDING_BATHHOUSE, bx1, 16, bx2, 19);
    place_in(BUILDING_PREFECTURE, bx1, 16, bx2, 19);
    place_in(BUILDING_AMPHITHEATER, cx1, 16, cx2, 19);
    place_in(BUILDING_BARBER, cx1, 16, cx2, 19);

    // band y 21..24 (reservoirs on 22..24)
    place_in(BUILDING_SCHOOL, ax1, 21, ax2, 24);
    place_in(BUILDING_BARBER, ax1, 21, ax2, 24);
    place_in(BUILDING_DOCTOR, bx1, 21, bx2, 24);
    place_in(BUILDING_SMALL_TEMPLE_CERES, bx1, 21, bx2, 24);
    place_in(BUILDING_LIBRARY, cx1, 21, cx2, 24);
    place_in(BUILDING_PREFECTURE, cx1, 21, cx2, 24);

    place_in(BUILDING_BATHHOUSE, ax1, 6, ax2, 9);
    place_in(BUILDING_BATHHOUSE, cx1, 21, cx2, 24);
    place_in(BUILDING_SCHOOL, bx1, 16, bx2, 19);
    place_in(BUILDING_SCHOOL, cx1, 16, cx2, 19);
    place_in(BUILDING_THEATER, ax1, 21, ax2, 24);
    // more of band y 21..24 (the farm strip lies south of it)
    place_in(BUILDING_MARKET, ax1, 21, ax2, 24);
    place_in(BUILDING_SMALL_TEMPLE_MERCURY, bx1, 21, bx2, 24);
    place_in(BUILDING_MARKET, cx1, 21, cx2, 24);
    place_in(BUILDING_DOCTOR, cx1, 21, cx2, 24);
    place_in(BUILDING_SMALL_TEMPLE_VENUS, 67, 39, 84, 45);

    // fountains every 8 tiles just south of each road
    int rows[] = {6, 9, 11, 16, 21, 24, 29};
    for (int r = 0; r < 7; r++) {
        for (int x = 33 + (r % 2) * 4; x <= 84; x += 8) {
            for (int dx = 0; dx < 4; dx++) {
                if (is_clear(x + dx, rows[r], 1, 1) && build_at(BUILDING_FOUNTAIN, x + dx, rows[r])) {
                    break;
                }
            }
        }
    }

}

static void lay_south(void)
{
    printf("Building south of the river\n");
    place_in(BUILDING_MISSION_POST, 51, 69, 60, 73);
    place_in(BUILDING_WELL, 51, 69, 60, 73);
    houses(51, 75, 58, 76);
    houses(37, 69, 48, 70);
    place_in(BUILDING_WELL, 37, 71, 48, 72);
    place_in(BUILDING_WELL, 51, 75, 60, 77);
    place_in(BUILDING_PREFECTURE, 37, 71, 48, 73);
    place_in(BUILDING_ENGINEERS_POST, 37, 71, 48, 73);
}

// Single vacant lots on every clear tile that has a road within two tiles.
static void houses_near_road(int x1, int y1, int x2, int y2, int distance)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (is_clear(x, y, 1, 1) && map_terrain_exists_tile_in_radius_with_type(x, y, 1, distance, TERRAIN_ROAD)) {
                build_at(BUILDING_HOUSE_VACANT_LOT, x, y);
            }
        }
    }
}

// Spots for the buildings that need marble; kept free with gardens until marble arrives.
static struct {
    building_type type;
    int x, y, size;
} reserved[6] = {
    {BUILDING_LARGE_TEMPLE_CERES}, {BUILDING_LARGE_TEMPLE_NEPTUNE}, {BUILDING_LARGE_TEMPLE_MERCURY},
    {BUILDING_LARGE_TEMPLE_MARS}, {BUILDING_LARGE_TEMPLE_VENUS}, {BUILDING_ORACLE}
};

static void reserve_marble_spots(void)
{
    printf("Reserving spots for large temples and the oracle\n");
    int regions[6][4] = {
        {31, 31, 44, 37}, {46, 47, 65, 53}, {67, 55, 84, 61}, {46, 55, 65, 61}, {31, 39, 44, 45}, {67, 39, 84, 45}
    };
    for (int i = 0; i < 6; i++) {
        int size = building_size(reserved[i].type);
        int found = 0;
        for (int pass = 0; pass < 2 && !found; pass++) {
            int x1 = pass ? 31 : regions[i][0], y1 = pass ? 31 : regions[i][1];
            int x2 = pass ? 84 : regions[i][2], y2 = pass ? 61 : regions[i][3];
            for (int y = y1; y + size - 1 <= y2 && !found; y++) {
                for (int x = x1; x + size - 1 <= x2 && !found; x++) {
                    if (is_clear(x, y, size, size) && map_has_road_access(x, y, size, 0)) {
                        construct(BUILDING_GARDENS, x, y, x + size - 1, y + size - 1);
                        reserved[i].x = x;
                        reserved[i].y = y;
                        reserved[i].size = size;
                        found = 1;
                    }
                }
            }
        }
        if (!found) {
            fail("reserve", reserved[i].type, 31, 31);
        }
    }
}

static void lay_civic_services(void)
{
    printf("Building civic services\n");
    place_in(BUILDING_MARKET, 46, 55, 65, 61);
    place_in(BUILDING_MARKET, 67, 31, 84, 37);
    place_in(BUILDING_MARKET, 31, 47, 44, 53);
    place_in(BUILDING_MARKET, 67, 47, 84, 53);
    place_in(BUILDING_WAREHOUSE, 67, 31, 84, 37);
    place_in(BUILDING_WAREHOUSE, 31, 55, 44, 61);
    place_in(BUILDING_FORUM, 31, 39, 44, 45);
    place_in(BUILDING_FORUM, 67, 55, 84, 61);
    place_in(BUILDING_SMALL_TEMPLE_MARS, 67, 47, 84, 53);
    place_in(BUILDING_SMALL_TEMPLE_NEPTUNE, 46, 31, 65, 37);
    place_in(BUILDING_SCHOOL, 31, 31, 44, 37);
    place_in(BUILDING_LIBRARY, 67, 55, 84, 61);
    place_in(BUILDING_BARBER, 46, 47, 65, 53);
    place_in(BUILDING_DOCTOR, 67, 39, 84, 45);
    place_in(BUILDING_BATHHOUSE, 46, 55, 65, 61);
    place_in(BUILDING_THEATER, 31, 47, 44, 53);
    place_in(BUILDING_ENGINEERS_POST, 31, 55, 44, 61);
    int rows[] = {31, 37, 39, 45, 47, 53, 55};
    for (int r = 0; r < 7; r++) {
        for (int x = 33 + (r % 2) * 4; x <= 84; x += 8) {
            for (int dx = 0; dx < 4; dx++) {
                if (is_clear(x + dx, rows[r], 1, 1) &&
                    map_terrain_exists_tile_in_radius_with_type(x + dx, rows[r], 1, 1, TERRAIN_ROAD) &&
                    build_at(BUILDING_FOUNTAIN, x + dx, rows[r])) {
                    break;
                }
            }
        }
    }
}

// Prefects and engineers only cover the roads they walk, so spread them over the whole map.
static void place_near(building_type type, int cx, int cy, int radius)
{
    for (int r = 0; r <= radius; r++) {
        for (int y = cy - r; y <= cy + r; y++) {
            for (int x = cx - r; x <= cx + r; x++) {
                if ((x != cx - r && x != cx + r && y != cy - r && y != cy + r)) {
                    continue;
                }
                if (is_clear(x, y, 1, 1) && map_has_road_access(x, y, 1, 0) && build_at(type, x, y)) {
                    return;
                }
            }
        }
    }
    fail("place near", type, cx, cy);
}

static void lay_safety_grid(void)
{
    printf("Spreading prefectures and engineers\n");
    int points[][2] = {
        // residential
        {38, 7}, {56, 7}, {76, 7}, {33, 12}, {50, 12}, {64, 12}, {80, 12},
        {38, 19}, {56, 19}, {76, 19}, {33, 22}, {50, 22}, {64, 22}, {80, 22},
        // civic
        {38, 33}, {56, 33}, {76, 33}, {38, 44}, {56, 47}, {76, 44}, {38, 56}, {60, 57}, {80, 56}, {47, 59}, {83, 59},
        // industry and farms
        {12, 6}, {20, 15}, {12, 22}, {16, 23}, {22, 23},
        // south of the river
        {45, 70}, {60, 72}
    };
    int n = sizeof(points) / sizeof(points[0]);
    for (int i = 0; i < n; i++) {
        place_near(BUILDING_PREFECTURE, points[i][0], points[i][1], 4);
        place_near(BUILDING_ENGINEERS_POST, points[i][0] + 2, points[i][1], 4);
    }
}

// West of the walls, by the land entry: clay, pottery, oil and weapons for export.
// Trade partners buy up to 120 loads of pottery a year; this pays the city's wages
// and gives work to people who would otherwise be unemployed.
static void lay_export_district(void)
{
    printf("Building the export district\n");
    road(12, 31, 12, 60);
    road(1, 36, 24, 36);
    road(1, 41, 24, 41);
    road(10, 41, 10, 55);
    road(1, 55, 24, 55);
    road(1, 60, 24, 60);
    map_road_network_update();

    // clay pits around the lake
    for (int y = 43; y <= 51; y += 2) {
        build_at(BUILDING_CLAY_PIT, 8, y);
    }
    for (int x = 2; x <= 6; x += 2) {
        build_at(BUILDING_CLAY_PIT, x, 42);
        build_at(BUILDING_CLAY_PIT, x, 53);
    }
    for (int x = 13; x <= 22; x += 3) {
        build_at(BUILDING_OLIVE_FARM, x, 56);
    }
    place_in(BUILDING_WAREHOUSE, 13, 31, 24, 35);
    place_in(BUILDING_WAREHOUSE, 13, 42, 24, 54);
    place_in(BUILDING_WAREHOUSE, 1, 31, 11, 35);
    place_in(BUILDING_WAREHOUSE, 13, 37, 24, 54);
    place_in(BUILDING_WAREHOUSE, 1, 56, 11, 59);
    for (int i = 0; i < 8; i++) {
        place_in(BUILDING_POTTERY_WORKSHOP, 13, 31, 24, 54);
    }
    place_in(BUILDING_OIL_WORKSHOP, 1, 31, 11, 40);
    place_in(BUILDING_OIL_WORKSHOP, 1, 31, 11, 40);
    place_in(BUILDING_WEAPONS_WORKSHOP, 1, 31, 11, 40);
    place_in(BUILDING_WEAPONS_WORKSHOP, 1, 31, 11, 40);
    place_near(BUILDING_PREFECTURE, 12, 38, 6);
    place_near(BUILDING_ENGINEERS_POST, 12, 46, 6);
    place_near(BUILDING_PREFECTURE, 12, 52, 6);
    place_near(BUILDING_ENGINEERS_POST, 6, 38, 6);
    // Temples count for the whole city wherever they stand: with these, every god has
    // enough for full coverage and stays content even without festivals.
    building_type temples[] = {
        BUILDING_SMALL_TEMPLE_CERES, BUILDING_SMALL_TEMPLE_NEPTUNE, BUILDING_SMALL_TEMPLE_MERCURY,
        BUILDING_SMALL_TEMPLE_MARS, BUILDING_SMALL_TEMPLE_VENUS
    };
    for (int round = 0; round < 4; round++) {
        for (int g = 0; g < 5; g++) {
            place_in(temples[g], 1, 37, 24, 59);
        }
    }
    place_near(BUILDING_DOCTOR, 12, 44, 6);
    place_near(BUILDING_DOCTOR, 6, 57, 6);
    place_near(BUILDING_PREFECTURE, 20, 40, 6);
    place_near(BUILDING_PREFECTURE, 6, 58, 6);
    place_near(BUILDING_WELL, 12, 34, 4);
    place_near(BUILDING_WELL, 12, 44, 4);
    place_near(BUILDING_WELL, 12, 50, 4);
    // homes for the workers, so every workshop finds labor
    houses_near_road(1, 31, 24, 60, 1);
}

// Each god wants temples for the whole population, or it gets angry and curses the city.
static void lay_extra_temples(void)
{
    printf("Building extra temples\n");
    building_type temples[] = {
        BUILDING_SMALL_TEMPLE_CERES, BUILDING_SMALL_TEMPLE_NEPTUNE, BUILDING_SMALL_TEMPLE_MERCURY,
        BUILDING_SMALL_TEMPLE_MARS, BUILDING_SMALL_TEMPLE_VENUS
    };
    int regions[][4] = {
        {31, 6, 84, 9}, {31, 11, 84, 14}, {31, 16, 84, 19}, {31, 21, 84, 24}, {31, 31, 84, 61}
    };
    for (int round = 0; round < 3; round++) {
        for (int g = 0; g < 5; g++) {
            int r = (round * 5 + g) % 5;
            place_in(temples[g], regions[r][0], regions[r][1], regions[r][2], regions[r][3]);
        }
    }
}

static void fill_houses(void)
{
    printf("Placing housing\n");
    place_in(BUILDING_WELL, 10, 23, 25, 27);
    place_in(BUILDING_WELL, 10, 23, 25, 27);
    place_in(BUILDING_WELL, 15, 1, 29, 9);
    // Immigrants move into empty lots in the order they were built, so the worker
    // housing next to industry and farms goes first: those jobs need people nearby.
    houses_near_road(10, 1, 29, 9, 1);
    houses_near_road(10, 21, 25, 27, 2);
    houses_near_road(31, 31, 84, 61, 1);
    // Make the housing blocks attractive, or houses never get past the shacks:
    // paved plazas on the residential streets, gardens and statues between the houses.
    for (int i = 0; i < 5; i++) {
        construct(BUILDING_PLAZA, RES_X1 + 1, res_roads_y[i], RES_X2 - 1, res_roads_y[i]);
    }
    construct(BUILDING_PLAZA, 45, 3, 45, 24);
    construct(BUILDING_PLAZA, 66, 3, 66, 24);
    for (int y = 8; y <= 23; y += 5) {
        int n = 0;
        for (int x = 33 + (y % 2) * 3; x <= 82; x += 6) {
            if (n++ % 3 == 1 && is_clear(x, y, 2, 2)) {
                build_at(BUILDING_MEDIUM_STATUE, x, y);
            } else if (is_clear(x, y, 2, 2)) {
                construct(BUILDING_GARDENS, x, y, x + 1, y + 1);
            }
        }
    }
    // wells for the housing outside the fountain network
    int well_areas[][4] = {{10, 1, 29, 9}, {10, 21, 25, 27}, {37, 69, 48, 70}, {51, 75, 58, 76}, {31, 31, 84, 61}};
    for (int a = 0; a < 5; a++) {
        for (int y = well_areas[a][1]; y <= well_areas[a][3]; y += 4) {
            for (int x = well_areas[a][0]; x <= well_areas[a][2]; x += 4) {
                if (is_clear(x, y, 1, 1)) {
                    build_at(BUILDING_WELL, x, y);
                }
            }
        }
    }
    // residential grid
    for (int i = 0; i < 5; i++) {
        int y = res_roads_y[i];
        houses(RES_X1 + 1, y - 2, RES_X2 - 1, y - 1);
        houses(RES_X1 + 1, y + 1, RES_X2 - 1, y + 2);
    }
    houses(RES_X1 + 1, 28, RES_X2 - 1, 29);
    int lots = 0, total = 0;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_UNUSED) {
            total++;
            if (b->house_size) lots++;
        }
    }
    printf("  %d housing lots, %d buildings in total (max %d)\n", lots, total, MAX_BUILDINGS);
}

// Warehouses keep finished goods, food and imports. Raw clay and timber go straight from
// the pits and yards to the workshops, instead of filling the warehouses so the workshops
// have nowhere to deliver.
static void setup_storage(void)
{
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if ((b->state != BUILDING_STATE_IN_USE && b->state != BUILDING_STATE_CREATED) || b->type != BUILDING_WAREHOUSE) {
            continue;
        }
        resource_type refused[] = {RESOURCE_CLAY, RESOURCE_TIMBER, RESOURCE_OLIVES, RESOURCE_VINES};
        for (int r = 0; r < 4; r++) {
            while (building_storage_get(b->storage_id)->resource_state[refused[r]] != BUILDING_STORAGE_STATE_NOT_ACCEPTING) {
                building_storage_cycle_resource_state(b->storage_id, refused[r]);
            }
        }
        // warehouses inside the city fetch household goods from the outer districts,
        // so every market finds them within its 40-tile reach
        if (b->x >= 30) {
            resource_type fetched[] = {RESOURCE_POTTERY, RESOURCE_FURNITURE, RESOURCE_OIL, RESOURCE_WINE};
            for (int r = 0; r < 4; r++) {
                while (building_storage_get(b->storage_id)->resource_state[fetched[r]] != BUILDING_STORAGE_STATE_GETTING) {
                    building_storage_cycle_resource_state(b->storage_id, fetched[r]);
                }
            }
        }
    }
}

static void setup_trade(void)
{
    printf("Setting up the empire and trade\n");
    for (int i = 0; i < 41; i++) {
        empire_city *c = empire_city_get(i);
        if (!c || !c->in_use) continue;
        if (c->type == EMPIRE_CITY_OURS) {
            // let the city produce every raw material, so every industry is in the build menu
            int raw[] = {RESOURCE_WHEAT, RESOURCE_VEGETABLES, RESOURCE_FRUIT, RESOURCE_OLIVES, RESOURCE_VINES,
                RESOURCE_MEAT, RESOURCE_IRON, RESOURCE_TIMBER, RESOURCE_CLAY, RESOURCE_MARBLE};
            for (int r = 0; r < 10; r++) {
                c->sells_resource[raw[r]] = 1;
            }
        } else if (c->type == EMPIRE_CITY_TRADE && !c->is_open) {
            empire_city_open_trade(i);
            printf("  opened trade with city %d (%s)\n", i, c->is_sea_trade ? "sea" : "land");
            printf("    buys:");
            for (int r = 1; r < RESOURCE_MAX; r++) if (c->buys_resource[r]) printf(" r%d(limit %d)", r, trade_route_limit(c->route_id, r));
            printf("  sells:");
            for (int r = 1; r < RESOURCE_MAX; r++) if (c->sells_resource[r]) printf(" r%d(limit %d)", r, trade_route_limit(c->route_id, r));
            printf("\n");
        }
    }
    city_data.resource.trade_status[RESOURCE_WINE] = TRADE_STATUS_IMPORT;
    city_data.resource.trade_status[RESOURCE_IRON] = TRADE_STATUS_IMPORT;

    // houses come first: only real surplus of finished goods is sold
    city_data.resource.trade_status[RESOURCE_POTTERY] = TRADE_STATUS_EXPORT;
    city_data.resource.export_over[RESOURCE_POTTERY] = 32;
    city_data.resource.trade_status[RESOURCE_WEAPONS] = TRADE_STATUS_EXPORT;
    city_data.resource.export_over[RESOURCE_WEAPONS] = 8;
    city_data.resource.trade_status[RESOURCE_OIL] = TRADE_STATUS_EXPORT;
    city_data.resource.export_over[RESOURCE_OIL] = 24;
    city_data.resource.trade_status[RESOURCE_FURNITURE] = TRADE_STATUS_EXPORT;
    city_data.resource.export_over[RESOURCE_FURNITURE] = 48;
    building_menu_update();
}

static int count_type(building_type type, int *working)
{
    int n = 0;
    *working = 0;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE || b->type != type) {
            continue;
        }
        n++;
        if (b->num_workers > 0 || model_get_building(type)->laborers == 0) {
            (*working)++;
        }
    }
    return n;
}

static void report(void)
{
    int house_levels[20] = {0};
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->house_size) {
            house_levels[b->subtype.house_level]++;
        }
    }
    printf("  %s %d: pop %d, treasury %d, unemployment %d%%, workers %d/%d, culture %d prosperity %d peace %d favor %d\n",
        "year", game_time_year(), city_population(), city_finance_treasury(),
        city_labor_unemployment_percentage(), city_labor_workers_employed(), city_labor_workers_needed(),
        city_rating_culture(), city_rating_prosperity(), city_rating_peace(), city_rating_favor());
    finance_overview *f = &city_data.finance.last_year;
    printf("    last year: taxes %d exports %d | imports %d wages %d construction %d salary %d sundries %d | net %d\n",
        f->income.taxes, f->income.exports, f->expenses.imports, f->expenses.wages, f->expenses.construction,
        f->expenses.salary, f->expenses.sundries, f->net_in_out);
    printf("    gods (happiness/target):");
    for (int g = 0; g < 5; g++) {
        printf(" %d/%d", city_data.religion.gods[g].happiness, city_data.religion.gods[g].target_happiness);
    }
    printf("\n    houses by level:");
    for (int l = 0; l < 20; l++) {
        printf(" %d", house_levels[l]);
    }
    printf("\n");
}

static int debug_months;

static unsigned char last_type[MAX_BUILDINGS];

static void debug_month(void)
{
    if (game_time_month() == 11) {
        printf("    traded this year:");
        for (int i = 0; i < 41; i++) {
            empire_city *c = empire_city_get(i);
            if (!c || !c->in_use || c->type != EMPIRE_CITY_TRADE || !c->is_open) continue;
            printf(" city%d[", i);
            for (int r = 1; r < RESOURCE_MAX; r++) {
                if ((c->buys_resource[r] || c->sells_resource[r]) && trade_route_traded(c->route_id, r)) {
                    printf(" %s%d=%d", c->buys_resource[r] ? "out r" : "in r", r, trade_route_traded(c->route_id, r));
                }
            }
            printf(" ]");
        }
        printf("\n");
    }
    printf("    new ruins:");
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        int t = b->state == BUILDING_STATE_IN_USE ? b->type : 0;
        if (t == BUILDING_BURNING_RUIN && last_type[i] && last_type[i] != BUILDING_BURNING_RUIN) {
            printf(" %d@%d,%d", last_type[i], b->x, b->y);
        }
        last_type[i] = t;
    }
    printf("\n");
    int in_use = 0, ruins = 0, fires = 0, collapsed_dmg = 0, natives = 0, enemies = 0;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE) {
            in_use++;
            if (b->type == BUILDING_BURNING_RUIN) ruins++;
            if (b->fire_risk > 50) fires++;
            if (b->damage_risk > 50) collapsed_dmg++;
        }
    }
    for (int i = 1; i < MAX_FIGURES; i++) {
        figure *f = figure_get(i);
        if (f->state != FIGURE_STATE_ALIVE) continue;
        if (f->type == FIGURE_INDIGENOUS_NATIVE) natives++;
        if (f->type == FIGURE_PROTESTER || f->type == FIGURE_CRIMINAL || f->type == FIGURE_RIOTER) enemies += 1000;
        if (figure_is_enemy(f)) enemies++;
    }
    int by_type[100] = {0}, total = 0;
    for (int i = 1; i < MAX_FIGURES; i++) {
        figure *f = figure_get(i);
        if (f->state) { by_type[f->type]++; total++; }
    }
    printf("    figures %d:", total);
    for (int t = 0; t < 100; t++) if (by_type[t] > 5) printf(" t%d=%d", t, by_type[t]);
    printf("\n");
    int no_access = 0, needs_workers = 0, occupied = 0, vacant = 0;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE) continue;
        if (b->house_size) {
            if (b->house_population) occupied++; else vacant++;
        } else if (model_get_building(b->type)->laborers) {
            needs_workers++;
            if (!b->houses_covered) no_access++;
        }
    }
    printf("    sentiment %d low_mood %d unemp %d wages %d/%d tax %d | migr pct %d no_immig_cause %d immig/batch %d | houses occ %d vacant %d | job bldgs %d no access %d | foodtypes %d\n",
        city_data.sentiment.value, city_data.sentiment.low_mood_cause, city_data.sentiment.unemployment,
        city_data.labor.wages, city_data.labor.wages_rome, city_data.finance.tax_percentage,
        city_data.migration.percentage, city_data.migration.no_immigration_cause,
        city_data.migration.immigration_amount_per_batch, occupied, vacant, needs_workers, no_access,
        city_resource_food_types_available());
    printf("    month %d/%d: buildings %d ruins %d firerisk>50 %d damage>50 %d natives %d enemies %d pop %d food %d\n",
        game_time_month(), game_time_year(), in_use, ruins, fires, collapsed_dmg, natives, enemies,
        city_population(), city_resource_food_stored());
}

// Large temples and the oracle cost 2 marble each from the warehouses: build them as soon as it is there.
static void try_marble_buildings(void)
{
    for (int i = 0; i < 6; i++) {
        if (!reserved[i].size || building_count_total(reserved[i].type) > 0) {
            continue;
        }
        if (city_resource_count(RESOURCE_MARBLE) < 2) {
            return;
        }
        int x = reserved[i].x, y = reserved[i].y, size = reserved[i].size;
        construct(BUILDING_CLEAR_LAND, x, y, x + size - 1, y + size - 1);
        if (build_at(reserved[i].type, x, y)) {
            printf("  built marble building type %d at %d,%d in month %d/%d\n", (int) reserved[i].type, x, y,
                game_time_month(), game_time_year());
        } else {
            construct(BUILDING_GARDENS, x, y, x + size - 1, y + size - 1);
        }
    }
}

static int hold_festivals;

// While the temples are still filling up, keep the gods calm with festivals for whichever god is most upset
static void plan_festival(void)
{
    if (!hold_festivals || city_festival_is_planned()) {
        return;
    }
    int god = 0;
    for (int g = 1; g < 5; g++) {
        if (city_data.religion.gods[g].happiness < city_data.religion.gods[god].happiness) {
            god = g;
        }
    }
    city_festival_calculate_costs();
    city_festival_select_god(god);
    city_festival_select_size(FESTIVAL_SMALL);
    city_festival_schedule();
}

static void simulate_months(int months)
{
    for (int m = 0; m < months; m++) {
        int month = game_time_month();
        while (game_time_month() == month) {
            run_ticks(50);
        }
        try_marble_buildings();
        plan_festival();
        if (debug_months) {
            debug_month();
        }
        if (game_time_month() == 0) {
            report();
        }
    }
}

static void list_no_access(void)
{
    printf("  buildings without labor access:");
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE || b->house_size) continue;
        if (model_get_building(b->type)->laborers && !b->houses_covered) {
            printf(" %d@%d,%d", b->type, b->x, b->y);
        }
    }
    printf("\n  occupied houses:");
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->house_size && b->house_population) {
            printf(" %d,%d", b->x, b->y);
        }
    }
    printf("\n");
}

static void food_report(void)
{
    printf("  farms (type@x,y workers progress):");
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE) continue;
        if (b->type >= BUILDING_WHEAT_FARM && b->type <= BUILDING_PIG_FARM) {
            printf(" %d@%d,%d:%d/%d", b->type, b->x, b->y, b->num_workers, b->data.industry.progress);
        }
    }
    printf("\n  granaries:");
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE || b->type != BUILDING_GRANARY) continue;
        printf(" @%d,%d[w%d:", b->x, b->y, b->num_workers);
        for (int r = 1; r <= 6; r++) printf(" %d", b->data.granary.resource_stored[r]);
        printf("]");
    }
    printf("\n  warehouses resources:");
    for (int r = 1; r < 16; r++) printf(" r%d=%d", r, city_resource_count(r));
    printf("\n");
}

static void evolve_report(void)
{
    int reasons[70] = {0};
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->house_size && b->house_population) {
            building_house_determine_evolve_text(b, 0);
            int r = b->data.house.evolve_text_id;
            if (r >= 0 && r < 70) reasons[r]++;
        }
    }
    printf("  house evolve blockers (text id: houses):");
    for (int r = 0; r < 70; r++) if (reasons[r]) printf(" %d:%d", r, reasons[r]);
    printf("\n");
    for (int l = 0; l < 20; l++) {
        int n = 0, des = 0, by_reason[70] = {0};
        for (int i = 1; i < MAX_BUILDINGS; i++) {
            building *b = building_get(i);
            if (b->state == BUILDING_STATE_IN_USE && b->house_size && b->house_population && b->subtype.house_level == l) {
                n++; des += b->desirability; by_reason[b->data.house.evolve_text_id]++;
            }
        }
        if (!n) continue;
        printf("    level %d: %d houses, avg desirability %d, reasons:", l, n, des / n);
        for (int r = 0; r < 70; r++) if (by_reason[r]) printf(" %d:%d", r, by_reason[r]);
        printf("\n");
    }
    int grid31[10][10] = {{0}}, grid39[10][10] = {{0}};
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->house_size && b->house_population) {
            if (b->data.house.evolve_text_id == 31) grid31[b->y / 10][b->x / 10]++;
            if (b->data.house.evolve_text_id == 39) grid39[b->y / 10][b->x / 10]++;
        }
    }
    printf("    no-water (31) / no-food (39) houses per 10x10 area (rows = y):\n");
    for (int gy = 0; gy < 10; gy++) {
        printf("     ");
        for (int gx = 0; gx < 10; gx++) printf(" %3d/%-3d", grid31[gy][gx], grid39[gy][gx]);
        printf("\n");
    }
    int plaza = 0;
    for (int y = 0; y < 100; y++) for (int x = 0; x < 100; x++) {
        int o = map_grid_offset(x, y);
        if (map_terrain_is(o, TERRAIN_ROAD) && map_property_is_plaza_or_earthquake(o)) plaza++;
    }
    printf("    plaza tiles: %d\n", plaza);
}

static void dump_map(void)
{
    if (!getenv("CITYGEN_MAP")) {
        return;
    }
    for (int y = 0; y < 100; y++) {
        char line[101];
        for (int x = 0; x < 100; x++) {
            int o = map_grid_offset(x, y);
            char c = '.';
            int bid = map_building_at(o);
            if (bid) {
                building *b = building_get(bid);
                c = b->house_size ? 'h' : 'B';
            } else if (map_terrain_is(o, TERRAIN_WATER)) c = '~';
            else if (map_terrain_is(o, TERRAIN_ROAD)) c = '=';
            else if (map_terrain_is(o, TERRAIN_AQUEDUCT)) c = 'a';
            else if (map_terrain_is(o, TERRAIN_WALL)) c = 'W';
            else if (map_terrain_is(o, TERRAIN_GARDEN)) c = 'g';
            else if (map_terrain_is(o, TERRAIN_TREE)) c = 'T';
            else if (map_terrain_is(o, TERRAIN_ROCK)) c = '^';
            else if (map_terrain_is(o, TERRAIN_MEADOW)) c = ',';
            else if (map_terrain_is(o, TERRAIN_RUBBLE)) c = 'r';
            line[x] = c;
        }
        line[100] = 0;
        printf("%2d %s\n", y, line);
    }
}

static void final_inventory(void)
{
    evolve_report();
    food_report();
    list_no_access();
    printf("Inventory of buildings (count / with workers):\n");
    int missing = 0;
    for (int t = 1; t < BUILDING_TYPE_MAX; t++) {
        int working;
        int n = count_type(t, &working);
        if (n) {
            printf("  type %3d: %3d / %3d%s\n", t, n, working, working < n ? "  <-- some idle" : "");
        }
    }
    building_type expected[] = {
        BUILDING_AMPHITHEATER, BUILDING_THEATER, BUILDING_HIPPODROME, BUILDING_COLOSSEUM,
        BUILDING_GLADIATOR_SCHOOL, BUILDING_LION_HOUSE, BUILDING_ACTOR_COLONY, BUILDING_CHARIOT_MAKER,
        BUILDING_SMALL_STATUE, BUILDING_MEDIUM_STATUE, BUILDING_LARGE_STATUE, BUILDING_FORT,
        BUILDING_FORT_GROUND, BUILDING_DOCTOR, BUILDING_HOSPITAL, BUILDING_BATHHOUSE, BUILDING_BARBER,
        BUILDING_SCHOOL, BUILDING_ACADEMY, BUILDING_LIBRARY, BUILDING_PREFECTURE, BUILDING_TRIUMPHAL_ARCH,
        BUILDING_GATEHOUSE, BUILDING_TOWER, BUILDING_SMALL_TEMPLE_CERES, BUILDING_SMALL_TEMPLE_NEPTUNE,
        BUILDING_SMALL_TEMPLE_MERCURY, BUILDING_SMALL_TEMPLE_MARS, BUILDING_SMALL_TEMPLE_VENUS,
        BUILDING_LARGE_TEMPLE_CERES, BUILDING_LARGE_TEMPLE_NEPTUNE, BUILDING_LARGE_TEMPLE_MERCURY,
        BUILDING_LARGE_TEMPLE_MARS, BUILDING_LARGE_TEMPLE_VENUS, BUILDING_MARKET, BUILDING_GRANARY,
        BUILDING_WAREHOUSE, BUILDING_SHIPYARD, BUILDING_DOCK, BUILDING_WHARF, BUILDING_GOVERNORS_HOUSE,
        BUILDING_GOVERNORS_VILLA, BUILDING_GOVERNORS_PALACE, BUILDING_MISSION_POST, BUILDING_ENGINEERS_POST,
        BUILDING_SENATE, BUILDING_FORUM, BUILDING_NATIVE_HUT, BUILDING_NATIVE_MEETING, BUILDING_RESERVOIR,
        BUILDING_FOUNTAIN, BUILDING_WELL, BUILDING_NATIVE_CROPS, BUILDING_MILITARY_ACADEMY, BUILDING_BARRACKS,
        BUILDING_ORACLE, BUILDING_WHEAT_FARM, BUILDING_VEGETABLE_FARM, BUILDING_FRUIT_FARM, BUILDING_OLIVE_FARM,
        BUILDING_VINES_FARM, BUILDING_PIG_FARM, BUILDING_MARBLE_QUARRY, BUILDING_IRON_MINE,
        BUILDING_TIMBER_YARD, BUILDING_CLAY_PIT, BUILDING_WINE_WORKSHOP, BUILDING_OIL_WORKSHOP,
        BUILDING_WEAPONS_WORKSHOP, BUILDING_FURNITURE_WORKSHOP, BUILDING_POTTERY_WORKSHOP
    };
    for (unsigned int i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        int working;
        if (!count_type(expected[i], &working)) {
            printf("  MISSING type %d\n", (int) expected[i]);
            missing++;
        }
    }
    int roads = 0, walls = 0, aqueducts = 0, gardens = 0, plazas = 0, bridges = 0;
    for (int y = 0; y < 100; y++) {
        for (int x = 0; x < 100; x++) {
            int offset = map_grid_offset(x, y);
            if (map_terrain_is(offset, TERRAIN_ROAD)) roads++;
            if (map_terrain_is(offset, TERRAIN_WALL)) walls++;
            if (map_terrain_is(offset, TERRAIN_AQUEDUCT)) aqueducts++;
            if (map_terrain_is(offset, TERRAIN_GARDEN)) gardens++;
            if (map_terrain_is(offset, TERRAIN_ROAD) && map_property_is_plaza_or_earthquake(offset)) plazas++;
            if (map_terrain_is(offset, TERRAIN_ROAD) && map_terrain_is(offset, TERRAIN_WATER)) bridges++;
        }
    }
    printf("  tiles: road %d, wall %d, aqueduct %d, garden %d, plaza %d, bridge %d\n",
        roads, walls, aqueducts, gardens, plazas, bridges);
    printf("  legions: %d\n", formation_get_num_legions_cached());
    printf("  missing types: %d\n", missing);
    if (missing) {
        failures++;
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("Usage: citygen <output.sav> [years]\n       citygen --check <saved.sav> [months]\n");
        return 1;
    }
    if (!game_pre_init() || !game_init()) {
        printf("Unable to initialise the game\n");
        return 1;
    }
    if (strcmp(argv[1], "--check") == 0 && argc > 2) {
        // load a generated save and let it run on its own, as a player would
        if (!game_file_load_saved_game(argv[2])) {
            printf("Unable to load %s\n", argv[2]);
            return 1;
        }
        int months = argc > 3 ? atoi(argv[3]) : 12;
        printf("Loaded %s: pop %d, treasury %d\n", argv[2], city_population(), city_finance_treasury());
        debug_months = getenv("CITYGEN_DEBUG") != 0;
        simulate_months(months);
        report();
        return 0;
    }
    const char *output = argv[1];
    int years = argc > 2 ? atoi(argv[2]) : 6;
    design_map();

    scenario_set_custom(2);
    if (!game_file_start_scenario(SCENARIO_FILE)) {
        printf("Unable to start scenario\n");
        return 1;
    }
    printf("Scenario started, treasury %d\n", city_finance_treasury());

    lay_roads();
    lay_bridges();
    lay_water();
    lay_defenses();
    lay_industry();
    lay_waterfront();
    lay_civic();
    lay_residential_services();
    lay_south();
    reserve_marble_spots();
    lay_civic_services();
    lay_safety_grid();
    lay_extra_temples();
    lay_export_district();
    fill_houses();
    setup_trade();
    setup_storage();
    printf("Treasury after building: %d, failures so far %d\n", city_finance_treasury(), failures);

    debug_months = getenv("CITYGEN_DEBUG") != 0;

    // Like a player would, staff the services that keep the city standing first
    // While the city grows, workers go first to temples (angry gods set fire to storage),
    // water and food. Fire and collapse are held off by the trainer during this phase.
    city_labor_set_priority(LABOR_RELIGION, 1);
    city_labor_set_priority(LABOR_WATER, 2);
    city_labor_set_priority(LABOR_FOOD, 3);
    city_labor_set_priority(LABOR_HEALTH, 4);
    city_labor_set_priority(LABOR_PREFECTURES, 5);
    // pay a bit above Rome's wages while growing: happier citizens, faster immigration
    city_data.labor.wages = city_data.labor.wages_rome + 2;
    city_data.finance.tax_percentage = 8;

    // Everything was placed at once, far ahead of the workforce. While people move in,
    // keep the empty, unstaffed city from burning down (trainer toggle, not saved).
    game_trainer_set_enabled(TRAINER_TOGGLE_NO_FIRE_COLLAPSE, 1);
    hold_festivals = 1;
    simulate_months((years - 1) * 12);
    list_no_access();

    // Final year without any help: the city has to hold up on its own.
    game_trainer_set_enabled(TRAINER_TOGGLE_NO_FIRE_COLLAPSE, 0);
    hold_festivals = 0;
    city_labor_set_priority(LABOR_PREFECTURES, 1);
    city_labor_set_priority(LABOR_ENGINEERING, 2);
    city_labor_set_priority(LABOR_WATER, 3);
    city_labor_set_priority(LABOR_FOOD, 4);
    city_labor_set_priority(LABOR_RELIGION, 5);
    city_labor_set_priority(LABOR_HEALTH, 6);
    printf("Final year without trainer help\n");
    debug_months = 1;
    simulate_months(12);

    final_inventory();
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && (b->type == BUILDING_POTTERY_WORKSHOP || b->type == BUILDING_CLAY_PIT || b->type == BUILDING_OIL_WORKSHOP || b->type == BUILDING_WEAPONS_WORKSHOP)) {
            printf("  ind %d@%d,%d workers %d/%d loads %d progress %d access %d\n", b->type, b->x, b->y, b->num_workers,
                model_get_building(b->type)->laborers, b->loads_stored, b->data.industry.progress, b->houses_covered);
        }
    }
    dump_map();
    report();
    printf("Saving to %s\n", output);
    if (!game_file_write_saved_game(output)) {
        printf("Unable to save\n");
        return 1;
    }
    printf("Done, %d failures\n", failures);
    return failures ? 2 : 0;
}
