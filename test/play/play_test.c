// Plays the game without a screen: builds, takes back and demolishes one of everything, seen from all
// four sides of the map, and then runs a city built from scratch.

#include "building/building.h"
#include "building/construction.h"
#include "building/count.h"
#include "building/menu.h"
#include "building/model.h"
#include "building/properties.h"
#include "building/storage.h"
#include "city/buildings.h"
#include "city/constants.h"
#include "city/data_private.h"
#include "city/finance.h"
#include "city/population.h"
#include "city/view.h"
#include "core/direction.h"
#include "core/time.h"
#include "figure/figure.h"
#include "figure/formation.h"
#include "game/file.h"
#include "game/game.h"
#include "game/orientation.h"
#include "game/settings.h"
#include "game/state.h"
#include "game/trainer.h"
#include "game/undo.h"
#include "map/aqueduct.h"
#include "map/bridge.h"
#include "map/building.h"
#include "map/grid.h"
#include "map/property.h"
#include "map/routing_terrain.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "scenario/map.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void stub_answer_dialogs(int answer);

static int failures;
static int checks;

#define CHECK(cond, ...) do { \
    checks++; \
    if (!(cond)) { failures++; printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); } \
    else if (getenv("PLAY_VERBOSE")) { printf("  ok   "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

#define CELLS (GRID_SIZE * GRID_SIZE)
#define RANGES (TERRAIN_RESERVOIR_RANGE | TERRAIN_FOUNTAIN_RANGE)

static const struct {
    building_type type;
    const char *name;
} SINGLE[] = {
    {BUILDING_FOUNTAIN, "fountain"}, {BUILDING_WELL, "well"}, {BUILDING_BARBER, "barber"},
    {BUILDING_BATHHOUSE, "baths"}, {BUILDING_DOCTOR, "doctor"}, {BUILDING_HOSPITAL, "hospital"},
    {BUILDING_SMALL_TEMPLE_CERES, "temple of Ceres"}, {BUILDING_SMALL_TEMPLE_NEPTUNE, "temple of Neptune"},
    {BUILDING_SMALL_TEMPLE_MERCURY, "temple of Mercury"}, {BUILDING_SMALL_TEMPLE_MARS, "temple of Mars"},
    {BUILDING_SMALL_TEMPLE_VENUS, "temple of Venus"}, {BUILDING_LARGE_TEMPLE_CERES, "large temple of Ceres"},
    {BUILDING_LARGE_TEMPLE_NEPTUNE, "large temple of Neptune"},
    {BUILDING_LARGE_TEMPLE_MERCURY, "large temple of Mercury"}, {BUILDING_LARGE_TEMPLE_MARS, "large temple of Mars"},
    {BUILDING_LARGE_TEMPLE_VENUS, "large temple of Venus"}, {BUILDING_ORACLE, "oracle"},
    {BUILDING_SCHOOL, "school"}, {BUILDING_ACADEMY, "academy"}, {BUILDING_LIBRARY, "library"},
    {BUILDING_MISSION_POST, "mission post"}, {BUILDING_THEATER, "theatre"}, {BUILDING_AMPHITHEATER, "amphitheatre"},
    {BUILDING_COLOSSEUM, "colosseum"}, {BUILDING_HIPPODROME, "hippodrome"},
    {BUILDING_GLADIATOR_SCHOOL, "gladiator school"}, {BUILDING_LION_HOUSE, "lion house"},
    {BUILDING_ACTOR_COLONY, "actor colony"}, {BUILDING_CHARIOT_MAKER, "chariot maker"}, {BUILDING_FORUM, "forum"},
    {BUILDING_SENATE, "senate"}, {BUILDING_GOVERNORS_HOUSE, "governor's house"},
    {BUILDING_GOVERNORS_VILLA, "governor's villa"}, {BUILDING_GOVERNORS_PALACE, "governor's palace"},
    {BUILDING_SMALL_STATUE, "small statue"}, {BUILDING_MEDIUM_STATUE, "medium statue"},
    {BUILDING_LARGE_STATUE, "large statue"}, {BUILDING_ENGINEERS_POST, "engineers' post"},
    {BUILDING_LOW_BRIDGE, "low bridge"}, {BUILDING_SHIP_BRIDGE, "ship bridge"}, {BUILDING_SHIPYARD, "shipyard"},
    {BUILDING_DOCK, "dock"}, {BUILDING_WHARF, "wharf"}, {BUILDING_TOWER, "tower"}, {BUILDING_GATEHOUSE, "gatehouse"},
    {BUILDING_PREFECTURE, "prefecture"}, {BUILDING_FORT_LEGIONARIES, "legionaries' fort"},
    {BUILDING_FORT_JAVELIN, "javelin fort"}, {BUILDING_FORT_MOUNTED, "mounted fort"},
    {BUILDING_MILITARY_ACADEMY, "military academy"}, {BUILDING_BARRACKS, "barracks"}, {BUILDING_MARKET, "market"},
    {BUILDING_GRANARY, "granary"}, {BUILDING_WAREHOUSE, "warehouse"}, {BUILDING_WHEAT_FARM, "wheat farm"},
    {BUILDING_VEGETABLE_FARM, "vegetable farm"}, {BUILDING_FRUIT_FARM, "fruit farm"},
    {BUILDING_OLIVE_FARM, "olive farm"}, {BUILDING_VINES_FARM, "vine farm"}, {BUILDING_PIG_FARM, "pig farm"},
    {BUILDING_CLAY_PIT, "clay pit"}, {BUILDING_MARBLE_QUARRY, "marble quarry"}, {BUILDING_IRON_MINE, "iron mine"},
    {BUILDING_TIMBER_YARD, "timber yard"}, {BUILDING_WINE_WORKSHOP, "wine workshop"},
    {BUILDING_OIL_WORKSHOP, "oil workshop"}, {BUILDING_WEAPONS_WORKSHOP, "weapons workshop"},
    {BUILDING_FURNITURE_WORKSHOP, "furniture workshop"}, {BUILDING_POTTERY_WORKSHOP, "pottery workshop"},
    {BUILDING_TRIUMPHAL_ARCH, "triumphal arch"},
};
#define NUM_SINGLE ((int) (sizeof(SINGLE) / sizeof(SINGLE[0])))

static const struct {
    building_type type;
    const char *name;
    int terrain;
} DRAGGED[] = {
    {BUILDING_ROAD, "road", TERRAIN_ROAD}, {BUILDING_WALL, "wall", TERRAIN_WALL},
    {BUILDING_AQUEDUCT, "aqueduct", TERRAIN_AQUEDUCT}, {BUILDING_GARDENS, "gardens", TERRAIN_GARDEN},
    {BUILDING_HOUSE_VACANT_LOT, "housing", TERRAIN_BUILDING}, {BUILDING_PLAZA, "plaza", TERRAIN_ROAD},
};
#define NUM_DRAGGED ((int) (sizeof(DRAGGED) / sizeof(DRAGGED[0])))

static unsigned int millis;
static int natives; // their huts and fields cannot be demolished

static void run_ticks(int ticks)
{
    setting_reset_speeds(500, setting_scroll_speed());
    for (int i = 0; i < ticks; i++) {
        millis += 2;
        time_set_millis(millis);
        game_run();
    }
}

static int load(const char *file)
{
    game_trainer_reset();
    millis = 0;
    time_set_millis(0);
    if (!game_file_load_saved_game(file)) {
        printf("Unable to load %s\n", file);
        failures++;
        return 0;
    }
    if (setting_monthly_autosave()) {
        setting_toggle_monthly_autosave();
    }
    printf("Loaded %s: %d x %d\n", file, map_grid_width(), map_grid_height());
    return 1;
}

/** What the player does: picks something from the menu, presses, drags and lets go. Returns what it cost. */
static int build(building_type type, int x1, int y1, int x2, int y2)
{
    int before = city_finance_treasury();
    building_construction_set_type(type);
    building_construction_start(x1, y1, map_grid_offset(x1, y1));
    building_construction_update(x1, y1, map_grid_offset(x1, y1));
    building_construction_update(x2, y2, map_grid_offset(x2, y2));
    building_construction_place();
    building_construction_clear_type();
    return before - city_finance_treasury();
}

static int count_type(building_type type)
{
    int n = 0;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        n += b->type == type && (b->state == BUILDING_STATE_CREATED || b->state == BUILDING_STATE_IN_USE);
    }
    return n;
}

static int count_buildings(void)
{
    int n = 0;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        n += building_get(i)->state != BUILDING_STATE_UNUSED;
    }
    return n;
}

static int newest(building_type type)
{
    int id = 0, seq = -1;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (b->state && b->type == type && (int) b->created_sequence > seq) {
            seq = b->created_sequence;
            id = i;
        }
    }
    return id;
}

static void keep_terrain(int *terrain)
{
    for (int i = 0; i < CELLS; i++) {
        terrain[i] = map_terrain_get(i) & ~RANGES;
    }
}

/** Tiles that differ from what was kept */
static int changed_tiles(const int *terrain)
{
    int n = 0;
    for (int i = 0; i < CELLS; i++) {
        n += terrain[i] != (map_terrain_get(i) & ~RANGES);
    }
    return n;
}

/** Every tile with a building belongs to a building that exists and covers it, and the other way around */
static int check_tiles(void)
{
    int bad = 0;
    for (int y = 0; y < map_grid_height(); y++) {
        for (int x = 0; x < map_grid_width(); x++) {
            int offset = map_grid_offset(x, y);
            int id = map_building_at(offset);
            if (id) {
                building *b = building_get(id);
                int size = b->house_size > b->size ? b->house_size : b->size;
                bad += !b->state || x < b->x || y < b->y || x >= b->x + size || y >= b->y + size ||
                    !map_terrain_is(offset, TERRAIN_BUILDING);
            } else {
                bad += map_terrain_is(offset, TERRAIN_BUILDING) != 0;
            }
        }
    }
    return bad;
}

static int trees[CELLS];

static void plant_trees(void)
{
    // the timber yards need some, and digging everywhere takes them all
    for (int i = 0; i < CELLS; i++) {
        if (trees[i] && !map_terrain_is(i, TERRAIN_NOT_CLEAR)) {
            map_terrain_add(i, TERRAIN_TREE);
        }
    }
    map_routing_update_land();
}

static void dig_everything(void)
{
    int w = map_grid_width(), h = map_grid_height();
    // some are in the way of others (people on a bridge): as a player would, again until it is clean
    for (int i = 0; i < 4; i++) {
        building_construction_set_type(BUILDING_CLEAR_LAND);
        stub_answer_dialogs(1);
        build(BUILDING_CLEAR_LAND, 0, 0, w - 1, h - 1);
        run_ticks(60);
    }
}

static void test_dig_everything(void)
{
    int before = count_buildings();
    dig_everything();
    run_ticks(2500); // what burns, burns out
    dig_everything();
    natives = count_type(BUILDING_NATIVE_HUT) + count_type(BUILDING_NATIVE_MEETING) + count_type(BUILDING_NATIVE_CROPS);
    CHECK(count_buildings() == natives, "a whole city is demolished in one go (%d of %d buildings left)",
        count_buildings(), before);
    int left = 0;
    for (int y = 0; y < map_grid_height(); y++) {
        for (int x = 0; x < map_grid_width(); x++) {
            int offset = map_grid_offset(x, y);
            left += !map_terrain_is(offset, TERRAIN_ROCK | TERRAIN_ELEVATION | TERRAIN_WATER) &&
                !map_building_at(offset) && map_terrain_is(offset, TERRAIN_NOT_CLEAR & ~TERRAIN_ACCESS_RAMP);
        }
    }
    CHECK(left == 0, "everything that can be dug up is gone (%d tiles left)", left);
    CHECK(check_tiles() == 0, "no tile is left of a building that is gone");
    plant_trees();
}

/** Tries it all over the map, as the ghost would show it, until it is built. Returns the cost, or -1 */
static int build_anywhere(building_type type, int *px, int *py)
{
    int w = map_grid_width(), h = map_grid_height();
    for (int i = 0; i < w * h; i++) {
        // from the middle of the map
        int n = (i + (h / 2) * w + w / 3) % (w * h);
        int x = n % w, y = n / w;
        int buildings = count_buildings();
        int money = city_finance_treasury();
        if (type == BUILDING_LOW_BRIDGE || type == BUILDING_SHIP_BRIDGE) {
            if (!map_terrain_is(map_grid_offset(x, y), TERRAIN_WATER)) {
                continue;
            }
        } else if (type == BUILDING_SHIPYARD || type == BUILDING_WHARF || type == BUILDING_DOCK) {
            if (!map_terrain_is(map_grid_offset(x, y), TERRAIN_WATER) &&
                !map_terrain_exists_tile_in_radius_with_type(x, y, 1, 3, TERRAIN_WATER)) {
                continue;
            }
        } else if (map_terrain_is(map_grid_offset(x, y), type == BUILDING_TOWER ? TERRAIN_WATER : TERRAIN_NOT_CLEAR)) {
            continue;
        }
        build(type, x, y, x, y);
        if (count_buildings() != buildings || city_finance_treasury() != money) {
            *px = x;
            *py = y;
            return money - city_finance_treasury();
        }
    }
    return -1;
}

static void prepare_for(building_type type)
{
    if (type == BUILDING_TOWER) {
        // a tower stands on a wall two tiles thick
        int w = map_grid_width(), h = map_grid_height();
        for (int y = h / 2; y < h - 8; y++) {
            for (int x = w / 3; x < w - 8; x++) {
                if (map_tiles_are_clear(x, y, 6, TERRAIN_NOT_CLEAR)) {
                    build(BUILDING_WALL, x, y, x + 5, y);
                    build(BUILDING_WALL, x, y + 1, x + 5, y + 1);
                    return;
                }
            }
        }
    }
}

/** Builds at a place; returns if something was built */
static int built_at(building_type type, int x, int y)
{
    city_data.resource.stored_in_warehouses[RESOURCE_MARBLE] = 8;
    int buildings = count_buildings(), money = city_finance_treasury();
    build(type, x, y, x, y);
    return count_buildings() > buildings || city_finance_treasury() != money;
}

/** Digs a building up, or takes it back, and builds it again in the same moment, without the game going on */
static void test_again_at_once(building_type type, const char *name, int side)
{
    int x = 0, y = 0;
    city_data.resource.stored_in_warehouses[RESOURCE_MARBLE] = 8;
    prepare_for(type);
    if (build_anywhere(type, &x, &y) < 0) {
        CHECK(0, "side %d: %s could not be built to dig it up", side, name);
        return;
    }
    for (int undo = 0; undo < 2; undo++) {
        int free_before = count_buildings();
        if (undo) {
            game_undo_perform();
        } else {
            building *b = building_main(building_get(map_building_at(map_grid_offset(x, y))));
            int dig_x = b->id ? b->x : x, dig_y = b->id ? b->y : y;
            build(BUILDING_CLEAR_LAND, dig_x, dig_y, dig_x, dig_y);
        }
        int is_bridge = type == BUILDING_LOW_BRIDGE || type == BUILDING_SHIP_BRIDGE;
        CHECK(is_bridge || count_buildings() < free_before, "side %d: %s %s: gone at once", side, name, undo ? "taken back" : "dug up");
        CHECK(!check_tiles(), "side %d: %s %s: %d tiles wrong", side, name, undo ? "taken back" : "dug up", check_tiles());
        if (type == BUILDING_TOWER && !undo) {
            break; // its wall is gone too
        }
        if (!built_at(type, x, y)) {
            run_ticks(60);
            // where it cannot stand any more it may be refused, but not only for a while
            CHECK(!built_at(type, x, y), "side %d: %s built again at once after it was %s", side, name,
                undo ? "taken back" : "dug up");
        } else {
            CHECK(1, "side %d: %s built again", side, name);
        }
    }
    dig_everything();
    plant_trees();
}

static void test_single(int side)
{
    static int before[CELLS], built[CELLS];
    for (int i = 0; i < NUM_SINGLE; i++) {
        building_type type = SINGLE[i].type;
        const char *name = SINGLE[i].name;
        int is_bridge = type == BUILDING_LOW_BRIDGE || type == BUILDING_SHIP_BRIDGE;
        int is_fort = building_is_fort(type);
        int real_type = is_fort ? BUILDING_FORT : type;
        int parts = type == BUILDING_HIPPODROME ? 3 : 1;
        prepare_for(type);
        if (type == BUILDING_ORACLE || (type >= BUILDING_LARGE_TEMPLE_CERES && type <= BUILDING_LARGE_TEMPLE_VENUS)) {
            city_data.resource.stored_in_warehouses[RESOURCE_MARBLE] = 8;
        }
        keep_terrain(before);
        int none = count_buildings();
        int legions = formation_get_num_legions_cached();
        int x, y;
        int cost = build_anywhere(type, &x, &y);
        if (cost < 0) {
            CHECK(0, "side %d: %s could not be built anywhere", side, name);
            continue;
        }
        int model_cost = model_get_building(type)->cost;
        if (is_bridge) {
            CHECK(cost > 0 && cost % model_cost == 0, "side %d: %s costs %d a tile (%d)", side, name, model_cost, cost);
        } else {
            CHECK(cost == model_cost, "side %d: %s costs %d (charged %d)", side, name, model_cost, cost);
            CHECK(count_type(real_type) == parts, "side %d: %s: %d built", side, name, count_type(real_type));
        }
        CHECK(check_tiles() == 0, "side %d: %s covers its own tiles (%d wrong)", side, name, check_tiles());
        // taken back
        int money = city_finance_treasury();
        if (type == BUILDING_TRIUMPHAL_ARCH) {
            CHECK(!game_can_undo(), "side %d: %s cannot be taken back", side, name);
        } else {
            CHECK(game_can_undo(), "side %d: %s can be taken back", side, name);
            game_undo_perform();
            CHECK(city_finance_treasury() == money + cost, "side %d: %s taken back: %d of %d Dn returned", side, name,
                city_finance_treasury() - money, cost);
            run_ticks(60);
            CHECK(count_buildings() == none, "side %d: %s taken back: %d buildings left", side, name,
                count_buildings() - none);
            CHECK(changed_tiles(before) == 0, "side %d: %s taken back: %d tiles not as before", side, name,
                changed_tiles(before));
            CHECK(formation_get_num_legions_cached() == legions, "side %d: %s taken back: legions as before", side, name);
            // and again
            if (type == BUILDING_TOWER) {
                dig_everything();
                plant_trees();
                prepare_for(type);
            }
            city_data.resource.stored_in_warehouses[RESOURCE_MARBLE] = 8;
            cost = build_anywhere(type, &x, &y);
            CHECK(cost > 0 || model_cost == 0, "side %d: %s can be built again", side, name);
        }
        run_ticks(60);
        if (!is_bridge) {
            int id = newest(real_type);
            CHECK(id && (game_state_is_paused() || building_get(id)->state == BUILDING_STATE_IN_USE), "side %d: %s is in use", side, name);
            if (id) {
                building *b = building_main(building_get(id));
                x = b->x;
                y = b->y;
            }
        }
        // demolished, and that taken back
        keep_terrain(built);
        int with = count_buildings();
        stub_answer_dialogs(1);
        building_construction_set_type(BUILDING_CLEAR_LAND);
        int paid = build(BUILDING_CLEAR_LAND, x, y, x, y);
        CHECK(paid >= 0 && paid <= 2 * model_get_building(BUILDING_CLEAR_LAND)->cost,
            "side %d: demolishing the %s costs %d", side, name, paid);
        if (game_can_undo() && !is_fort) {
            game_undo_perform();
            run_ticks(60);
            CHECK(count_buildings() == with, "side %d: %s: demolishing taken back: %d of %d buildings", side, name,
                count_buildings(), with);
            CHECK(changed_tiles(built) == 0, "side %d: %s: demolishing taken back: %d tiles differ", side, name,
                changed_tiles(built));
            CHECK(check_tiles() == 0, "side %d: %s: demolishing taken back: %d tiles wrong", side, name, check_tiles());
            for (int j = 0; is_bridge && j < 100 && map_bridge_count_figures(map_grid_offset(x, y)); j++) {
                run_ticks(10); // not with people on it
            }
            build(BUILDING_CLEAR_LAND, x, y, x, y);
        }
        run_ticks(60);
        CHECK(count_buildings() == none, "side %d: %s demolished: %d buildings left", side, name, count_buildings() - none);
        if (type == BUILDING_TOWER || type == BUILDING_GATEHOUSE || type == BUILDING_TRIUMPHAL_ARCH) {
            dig_everything(); // the walls and roads that go with it
            plant_trees();
        } else {
            int changed = 0;
            for (int j = 0; j < CELLS; j++) {
                // meadow and trees under a building do not come back
                changed += (map_terrain_get(j) & ~RANGES & (TERRAIN_NOT_CLEAR | TERRAIN_WATER)) !=
                    (before[j] & (TERRAIN_NOT_CLEAR | TERRAIN_WATER));
            }
            CHECK(changed == 0, "side %d: %s demolished: %d tiles not free", side, name, changed);
        }
        CHECK(check_tiles() == 0, "side %d: %s demolished: %d tiles wrong", side, name, check_tiles());
        if (type != BUILDING_TRIUMPHAL_ARCH) {
            test_again_at_once(type, name, side);
        }
    }
}

static int find_clear(int size, int *px, int *py)
{
    int w = map_grid_width(), h = map_grid_height();
    for (int i = 0; i < w * h; i++) {
        int n = (i + (h / 2) * w + w / 3) % (w * h);
        int x = n % w, y = n / w;
        if (map_grid_is_inside(x, y, size) && map_tiles_are_clear(x, y, size, TERRAIN_NOT_CLEAR)) {
            *px = x;
            *py = y;
            return 1;
        }
    }
    return 0;
}

static void test_dragged(int side)
{
    static int before[CELLS];
    int x, y;
    if (!find_clear(8, &x, &y)) {
        CHECK(0, "side %d: no free place of 8 x 8", side);
        return;
    }
    for (int i = 0; i < NUM_DRAGGED; i++) {
        building_type type = DRAGGED[i].type;
        const char *name = DRAGGED[i].name;
        // both ways, since a player can drag from either end
        for (int back = 0; back < 2; back++) {
            int x1 = back ? x + 6 : x + 1, y1 = back ? y + 4 : y + 2;
            int x2 = back ? x + 1 : x + 6, y2 = back ? y + 2 : y + 4;
            int is_area = type == BUILDING_GARDENS || type == BUILDING_HOUSE_VACANT_LOT || type == BUILDING_PLAZA;
            int tiles = is_area ? 6 * 3 : 8;
            if (type == BUILDING_PLAZA) {
                for (int row = 2; row <= 4; row++) {
                    build(BUILDING_ROAD, x + 1, y + row, x + 6, y + row);
                }
            }
            keep_terrain(before);
            // pressed and dragged, then thought better of
            building_construction_set_type(type);
            building_construction_start(x1, y1, map_grid_offset(x1, y1));
            building_construction_update(x2, y2, map_grid_offset(x2, y2));
            int preview = building_construction_cost();
            building_construction_cancel();
            building_construction_clear_type();
            CHECK(changed_tiles(before) == 0, "side %d: %s cancelled: %d tiles changed", side, name, changed_tiles(before));
            int cost = build(type, x1, y1, x2, y2);
            CHECK(cost == tiles * model_get_building(type)->cost && preview == cost,
                "side %d: %d tiles of %s for %d (shown %d, charged %d)", side, tiles, name,
                tiles * model_get_building(type)->cost, preview, cost);
            int n = 0;
            for (int j = 0; j < CELLS; j++) {
                n += map_terrain_is(j, DRAGGED[i].terrain) &&
                    (type == BUILDING_PLAZA || !(before[j] & DRAGGED[i].terrain));
            }
            CHECK(n == tiles, "side %d: %s: %d of %d tiles built", side, name, n, tiles);
            int money = city_finance_treasury();
            CHECK(game_can_undo(), "side %d: %s can be taken back", side, name);
            game_undo_perform();
            int returned = city_finance_treasury() - money;
            run_ticks(60);
            CHECK(returned == cost && changed_tiles(before) == 0,
                "side %d: %s taken back: %d tiles differ, %d of %d Dn returned", side, name, changed_tiles(before),
                returned, cost);
            build(type, x1, y1, x2, y2);
            int paid = build(BUILDING_CLEAR_LAND, x, y, x + 7, y + 7);
            CHECK(paid == tiles * model_get_building(BUILDING_CLEAR_LAND)->cost,
                "side %d: %s dug up for %d (charged %d)", side, name,
                tiles * model_get_building(BUILDING_CLEAR_LAND)->cost, paid);
            CHECK(map_tiles_are_clear(x, y, 8, TERRAIN_NOT_CLEAR), "side %d: the land is free after the %s", side, name);
            // and again in the same moment, after digging and after taking it back
            for (int again = 0; again < 2 && type != BUILDING_PLAZA; again++) {
                cost = build(type, x1, y1, x2, y2);
                CHECK(cost == tiles * model_get_building(type)->cost, "side %d: %s built again at once after %s (%d Dn)",
                    side, name, again ? "undo" : "digging", cost);
                game_undo_perform();
            }
            run_ticks(60);
            CHECK(changed_tiles(before) == 0 || type == BUILDING_PLAZA, "side %d: %s: all as before (%d)", side, name,
                changed_tiles(before));
        }
    }
    // an aqueduct over a road
    keep_terrain(before);
    build(BUILDING_ROAD, x + 4, y, x + 4, y + 7);
    build(BUILDING_AQUEDUCT, x + 1, y + 3, x + 7, y + 3);
    int offset = map_grid_offset(x + 4, y + 3);
    CHECK(map_terrain_is(offset, TERRAIN_ROAD) && map_terrain_is(offset, TERRAIN_AQUEDUCT), "side %d: aqueduct crosses a road", side);
    build(BUILDING_CLEAR_LAND, x, y, x + 7, y + 7);
    run_ticks(60);
    CHECK(changed_tiles(before) == 0, "side %d: road and aqueduct dug up: %d tiles differ", side, changed_tiles(before));
    // one more than undo can hold
    int gx, gy;
    if (find_clear(9, &gx, &gy)) {
        build(BUILDING_HOUSE_VACANT_LOT, gx, gy, gx + 8, gy + 8);
        CHECK(count_type(BUILDING_HOUSE_VACANT_LOT) == 81, "side %d: 81 lots at once (%d)", side,
            count_type(BUILDING_HOUSE_VACANT_LOT));
        build(BUILDING_CLEAR_LAND, gx, gy, gx + 8, gy + 8);
        run_ticks(60);
        CHECK(count_buildings() == natives && !check_tiles(), "side %d: and gone at once", side);
    }
}

static void test_reservoirs(int side)
{
    static int before[CELLS];
    int x, y;
    if (!find_clear(12, &x, &y)) {
        CHECK(0, "side %d: no free place of 12 x 12", side);
        return;
    }
    keep_terrain(before);
    int cost = build(BUILDING_DRAGGABLE_RESERVOIR, x + 1, y + 1, x + 10, y + 1);
    int expected = 2 * model_get_building(BUILDING_RESERVOIR)->cost + 6 * model_get_building(BUILDING_AQUEDUCT)->cost;
    CHECK(count_type(BUILDING_RESERVOIR) == 2 && cost == expected,
        "side %d: two reservoirs with the aqueduct between them: %d built for %d (%d expected)", side,
        count_type(BUILDING_RESERVOIR), cost, expected);
    int money = city_finance_treasury();
    game_undo_perform();
    int returned = city_finance_treasury() - money;
    run_ticks(60);
    CHECK(count_buildings() == natives && changed_tiles(before) == 0 && returned == cost,
        "side %d: reservoirs taken back: %d left, %d tiles differ", side, count_buildings(), changed_tiles(before));
    cost = build(BUILDING_DRAGGABLE_RESERVOIR, x + 1, y + 1, x + 1, y + 1);
    CHECK(count_type(BUILDING_RESERVOIR) == 1 && cost == model_get_building(BUILDING_RESERVOIR)->cost,
        "side %d: a single reservoir", side);
    build(BUILDING_CLEAR_LAND, x, y, x + 11, y + 11);
    run_ticks(60);
    CHECK(count_buildings() == natives && changed_tiles(before) == 0, "side %d: reservoir demolished", side);
}

static void test_refusals(void)
{
    static int before[CELLS];
    int x = 0, y = 0;
    find_clear(12, &x, &y);
    // the game is about to take away a plot that is too far from a road
    keep_terrain(before);
    build(BUILDING_HOUSE_VACANT_LOT, x + 1, y + 1, x + 1, y + 1);
    building *plot = building_get(map_building_at(map_grid_offset(x + 1, y + 1)));
    plot->state = BUILDING_STATE_UNDO;
    CHECK(built_at(BUILDING_WELL, x + 5, y + 5), "building goes on while a plot is being removed");
    CHECK(!map_building_at(map_grid_offset(x + 1, y + 1)) && !check_tiles(), "and the plot is gone");
    CHECK(game_can_undo(), "the well can be taken back");
    game_undo_perform();
    CHECK(!changed_tiles(before), "without the plot coming back");
    // an enemy near
    keep_terrain(before);
    int treasury = city_finance_treasury();
    figure *enemy = figure_create(FIGURE_ENEMY43_SPEAR, x + 5, y + 5, DIR_0_TOP);
    for (int i = 0; i < NUM_DRAGGED; i++) {
        build(DRAGGED[i].type, x + 1, y + 2, x + 6, y + 4);
        CHECK(!changed_tiles(before), "%s: %d tiles left of what an enemy prevented", DRAGGED[i].name, changed_tiles(before));
    }
    build(BUILDING_DRAGGABLE_RESERVOIR, x + 1, y + 1, x + 10, y + 1);
    CHECK(!changed_tiles(before), "reservoirs: %d tiles left of what an enemy prevented", changed_tiles(before));
    build(BUILDING_FORUM, x, y, x, y);
    CHECK(count_buildings() == natives && city_finance_treasury() == treasury, "nothing is built, or charged for, with an enemy near");
    figure_delete(enemy);
    // no money
    int money = city_data.finance.treasury;
    city_data.finance.treasury = -5000;
    keep_terrain(before);
    build(BUILDING_FORUM, x, y, x, y);
    build(BUILDING_ROAD, x, y, x + 3, y);
    build(BUILDING_GARDENS, x, y, x + 3, y + 3);
    CHECK(count_buildings() == natives && !changed_tiles(before) && city_finance_treasury() == -5000, "nothing is built without money");
    city_data.finance.treasury = money;
    // on top of something else
    build(BUILDING_FORUM, x, y, x, y);
    int cost = build(BUILDING_MARKET, x + 1, y + 1, x + 1, y + 1);
    CHECK(count_buildings() == natives + 1 && cost == 0, "nothing is built on top of another building, or charged for");
    // only one of these
    dig_everything();
    int bx, by;
    build_anywhere(BUILDING_SENATE, &bx, &by);
    CHECK(count_type(BUILDING_SENATE) == 1, "a senate");
    CHECK(build_anywhere(BUILDING_SENATE, &bx, &by) == -1, "no second senate");
    build_anywhere(BUILDING_HIPPODROME, &bx, &by);
    CHECK(build_anywhere(BUILDING_HIPPODROME, &bx, &by) == -1, "no second hippodrome");
    build_anywhere(BUILDING_BARRACKS, &bx, &by);
    CHECK(build_anywhere(BUILDING_BARRACKS, &bx, &by) == -1, "no second barracks");
    for (int i = 0; i < 6; i++) {
        CHECK(build_anywhere(BUILDING_FORT_JAVELIN, &bx, &by) > 0, "fort %d", i + 1);
        run_ticks(60);
    }
    CHECK(build_anywhere(BUILDING_FORT_JAVELIN, &bx, &by) == -1, "no seventh fort");
    // answering no keeps the fort
    stub_answer_dialogs(0);
    building *fort = building_get(newest(BUILDING_FORT));
    build(BUILDING_CLEAR_LAND, fort->x, fort->y, fort->x, fort->y);
    run_ticks(60);
    CHECK(count_type(BUILDING_FORT) == 6, "a fort stays when the player says no (%d)", count_type(BUILDING_FORT));
    dig_everything();
    CHECK(count_buildings() == natives && formation_get_num_legions_cached() == 0, "all forts demolished");
}

static void test_water(void)
{
    // a reservoir at the water, one fed from it through an aqueduct, and a fountain at each
    dig_everything();
    int w = map_grid_width(), h = map_grid_height();
    for (int y = 2; y < h - 3; y++) {
        for (int x = 2; x < w - 14; x++) {
            if (!map_tiles_are_clear(x, y, 3, TERRAIN_NOT_CLEAR) || !map_terrain_is_adjacent_to_water(x, y, 3) ||
                !map_tiles_are_clear(x + 3, y - 1, 5, TERRAIN_NOT_CLEAR) ||
                !map_tiles_are_clear(x + 8, y - 1, 6, TERRAIN_NOT_CLEAR)) {
                continue;
            }
            build(BUILDING_DRAGGABLE_RESERVOIR, x + 1, y + 1, x + 11, y + 1);
            CHECK(count_type(BUILDING_RESERVOIR) == 2, "two reservoirs near the water");
            build(BUILDING_FOUNTAIN, x + 4, y + 3, x + 4, y + 3);
            build(BUILDING_FOUNTAIN, x + 13, y + 3, x + 13, y + 3);
            run_ticks(150);
            building *a = building_get(map_building_at(map_grid_offset(x, y)));
            building *b = building_get(map_building_at(map_grid_offset(x + 11, y + 1)));
            CHECK(a->has_water_access && b->has_water_access, "both have water (%d, %d)", a->has_water_access, b->has_water_access);
            CHECK(map_terrain_is(map_grid_offset(x + 4, y + 3), TERRAIN_RESERVOIR_RANGE) &&
                map_terrain_is(map_grid_offset(x + 13, y + 3), TERRAIN_RESERVOIR_RANGE), "and bring it to the fountains");
            // cut in the middle
            build(BUILDING_CLEAR_LAND, x + 6, y - 1, x + 6, y + 2);
            run_ticks(150);
            CHECK(a->has_water_access && !b->has_water_access, "the far one runs dry when the aqueduct is cut (%d, %d)",
                a->has_water_access, b->has_water_access);
            CHECK(!map_terrain_is(map_grid_offset(x + 13, y + 3), TERRAIN_RESERVOIR_RANGE), "so does its fountain");
            build(BUILDING_AQUEDUCT, x + 6, y + 1, x + 6, y + 1);
            run_ticks(150);
            CHECK(b->has_water_access, "and is back when it is mended");
            dig_everything();
            return;
        }
    }
    CHECK(0, "no place for a reservoir at the water");
}

/** One building at the road that runs along y, on the first free place. Returns the building */
static building *along_road(building_type type, int x0, int x1, int y)
{
    int size = type == BUILDING_WAREHOUSE ? 3 : building_properties_for_type(type)->size;
    for (int x = x0; x + size <= x1; x++) {
        for (int below = 0; below < 2; below++) {
            int top = below ? y + 1 : y - size;
            if (!map_tiles_are_clear(x, top, size, TERRAIN_NOT_CLEAR)) {
                continue;
            }
            int n = count_buildings();
            build(type, x, top, x, top);
            if (count_buildings() > n) {
                return building_main(building_get(map_building_at(map_grid_offset(x, top))));
            }
        }
    }
    CHECK(0, "no room for building %d at the road", (int) type);
    return building_get(0);
}

/** The longest free strip across the map with room on both sides of a road */
static int find_strip(int *best_x, int *best_y)
{
    int best = 0;
    for (int y = 6; y < map_grid_height() - 6; y++) {
        int run = 0;
        for (int x = 1; x < map_grid_width() - 1; x++) {
            int clear = 1;
            for (int dy = -5; dy <= 5 && clear; dy++) {
                clear = !map_terrain_is(map_grid_offset(x, y + dy), TERRAIN_NOT_CLEAR);
            }
            run = clear ? run + 1 : 0;
            if (run > best) {
                best = run;
                *best_x = x - run + 1;
                *best_y = y;
            }
        }
    }
    return best;
}

static int walkers_seen[256];

static void test_city(void)
{
    // everything a city needs along one road
    int x0 = 0, y = 0;
    int length = find_strip(&x0, &y);
    printf("Building a city on a strip %d long at %d,%d\n", length, x0, y);
    if (length < 30) {
        CHECK(0, "no strip for a city");
        return;
    }
    int x1 = x0 + length;
    build(BUILDING_ROAD, x0, y, x1 - 1, y);
    along_road(BUILDING_PREFECTURE, x0, x1, y);
    along_road(BUILDING_ENGINEERS_POST, x0, x1, y);
    building *well = along_road(BUILDING_WELL, x0, x1, y);
    (void) well;
    along_road(BUILDING_DOCTOR, x0, x1, y);
    along_road(BUILDING_SMALL_TEMPLE_CERES, x0, x1, y);
    building *market = along_road(BUILDING_MARKET, x0, x1, y);
    building *granary = along_road(BUILDING_GRANARY, x0, x1, y);
    building *warehouse = along_road(BUILDING_WAREHOUSE, x0, x1, y);
    along_road(BUILDING_SCHOOL, x0, x1, y);
    along_road(BUILDING_THEATER, x0, x1, y);
    along_road(BUILDING_ACTOR_COLONY, x0, x1, y);
    along_road(BUILDING_FORUM, x0, x1, y);
    along_road(BUILDING_BARBER, x0, x1, y);
    int lots = 0;
    for (int x = x0; x < x1; x++) {
        for (int dy = -2; dy <= 2; dy++) {
            if (dy && !map_terrain_is(map_grid_offset(x, y + dy), TERRAIN_NOT_CLEAR)) {
                build(BUILDING_HOUSE_VACANT_LOT, x, y + dy, x, y + dy);
                lots++;
            }
        }
    }
    CHECK(lots > 20, "%d lots along the road", lots);
    city_data.finance.treasury = 20000;
    memset(walkers_seen, 0, sizeof(walkers_seen));
    game_trainer_run_action(TRAINER_ACTION_FILL_GRANARIES);
    for (int month = 0; month < 24; month++) {
        for (int part = 0; part < 16; part++) {
            run_ticks(50);
            for (int i = 1; i < MAX_FIGURES; i++) {
                figure *f = figure_get(i);
                if (f->state == FIGURE_STATE_ALIVE) {
                    walkers_seen[f->type] = 1;
                }
            }
        }
        if (month % 6 == 5) {
            game_trainer_run_action(TRAINER_ACTION_FILL_GRANARIES);
        }
    }
    int best_level = 0, taxed = 0;
    for (int i = 1; i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->house_size) {
            if (b->subtype.house_level > best_level) {
                best_level = b->subtype.house_level;
            }
            taxed += b->house_tax_coverage > 0;
        }
    }
    CHECK(city_population() > 100, "people moved in: %d", city_population());
    CHECK(city_data.labor.workers_employed > 20, "people work: %d", city_data.labor.workers_employed);
    CHECK(best_level >= HOUSE_SMALL_SHACK, "houses grew to level %d", best_level);
    CHECK(taxed > 0, "taxes are collected at %d houses", taxed);
    static const struct { int type; const char *name; } WALKERS[] = {
        {FIGURE_IMMIGRANT, "immigrant"}, {FIGURE_PREFECT, "prefect"}, {FIGURE_ENGINEER, "engineer"},
        {FIGURE_MARKET_TRADER, "market trader"}, {FIGURE_MARKET_BUYER, "market buyer"}, {FIGURE_PRIEST, "priest"},
        {FIGURE_DOCTOR, "doctor"}, {FIGURE_BARBER, "barber"}, {FIGURE_TAX_COLLECTOR, "tax collector"},
        {FIGURE_SCHOOL_CHILD, "school child"}, {FIGURE_ACTOR, "actor"}, {FIGURE_LABOR_SEEKER, "labour seeker"},
    };
    for (int i = 0; i < (int) (sizeof(WALKERS) / sizeof(WALKERS[0])); i++) {
        CHECK(walkers_seen[WALKERS[i].type], "a %s walked the streets", WALKERS[i].name);
    }
    int food = 0;
    for (int i = 0; i < 4; i++) {
        food += market->data.market.inventory[i];
    }
    CHECK(food > 0, "the market has food: %d", food);
    CHECK(granary->state == BUILDING_STATE_IN_USE && warehouse->state == BUILDING_STATE_IN_USE, "the stores still stand");
    CHECK(check_tiles() == 0, "%d tiles wrong after two years", check_tiles());
    dig_everything();
    CHECK(count_buildings() == natives && !check_tiles(), "the city can be demolished with people in it (%d left)", count_buildings());
}

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    if (!game_pre_init() || !game_init()) {
        printf("Unable to initialize game\n");
        return 1;
    }
    const char *file = argc > 1 ? argv[1] : "brugle-massilia-start.sav";
    if (!load(file)) {
        return 1;
    }
    for (int i = 0; i < CELLS; i++) {
        trees[i] = map_terrain_is(i, TERRAIN_TREE);
    }
    city_data.finance.treasury = 1000000;
    game_trainer_set_enabled(TRAINER_TOGGLE_NO_INVASIONS, 1);
    game_trainer_set_enabled(TRAINER_TOGGLE_HAPPY_GODS, 1);
    game_trainer_set_enabled(TRAINER_TOGGLE_NO_FIRE_COLLAPSE, 1);
    test_dig_everything();
    int only = argc > 2 ? atoi(argv[2]) : -1;
    for (int side = 0; side < 4; side++) {
        // each side once with the game running, and one of them also while it is paused
        for (int paused = 0; paused < (side == 1 ? 2 : 1) && (only < 0 || only == side); paused++) {
            city_data.finance.treasury = 1000000;
            game_trainer_run_action(TRAINER_ACTION_KILL_ENEMIES); // nothing is built with enemies near
            run_ticks(150);
            if (paused) {
                printf("The same while paused\n");
                game_state_toggle_paused();
            }
            test_single(side);
            test_dragged(side);
            test_reservoirs(side);
            game_state_unpause();
        }
        game_orientation_rotate_right();
    }
    if (only < 0 || only == 4) {
        game_orientation_rotate_north();
        run_ticks(1);
        test_refusals();
        test_water();
        test_city();
    }
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
