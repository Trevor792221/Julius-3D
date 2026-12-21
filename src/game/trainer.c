#include "trainer.h"

#include "building/building.h"
#include "building/granary.h"
#include "building/menu.h"
#include "building/type.h"
#include "building/warehouse.h"
#include "city/data_private.h"
#include "city/victory.h"
#include "figure/action.h"
#include "figure/figure.h"
#include "figure/properties.h"
#include "figure/type.h"
#include "game/resource.h"
#include "graphics/window.h"
#include "scenario/data.h"
#include "scenario/invasion.h"

#define MAX_RATING 100
#define SAVINGS_AMOUNT 5000

static const resource_type FOOD_TYPES[] = {
    RESOURCE_WHEAT, RESOURCE_VEGETABLES, RESOURCE_FRUIT, RESOURCE_MEAT
};
#define NUM_FOOD_TYPES (sizeof(FOOD_TYPES) / sizeof(FOOD_TYPES[0]))

static const resource_type WAREHOUSE_GOODS[] = {
    RESOURCE_POTTERY, RESOURCE_FURNITURE, RESOURCE_OIL, RESOURCE_WINE,
    RESOURCE_MARBLE, RESOURCE_WEAPONS, RESOURCE_TIMBER, RESOURCE_IRON
};
#define NUM_WAREHOUSE_GOODS (sizeof(WAREHOUSE_GOODS) / sizeof(WAREHOUSE_GOODS[0]))

static struct {
    int toggles[TRAINER_TOGGLE_MAX];
    int window_requested;
} data;

int game_trainer_is_enabled(trainer_toggle toggle)
{
    if (toggle < 0 || toggle >= TRAINER_TOGGLE_MAX) {
        return 0;
    }
    return data.toggles[toggle];
}

void game_trainer_set_enabled(trainer_toggle toggle, int enabled)
{
    if (toggle < 0 || toggle >= TRAINER_TOGGLE_MAX) {
        return;
    }
    data.toggles[toggle] = enabled ? 1 : 0;
}

void game_trainer_toggle(trainer_toggle toggle)
{
    game_trainer_set_enabled(toggle, !game_trainer_is_enabled(toggle));
}

void game_trainer_reset(void)
{
    for (int i = 0; i < TRAINER_TOGGLE_MAX; i++) {
        data.toggles[i] = 0;
    }
}

void game_trainer_request_window(void)
{
    // only react in the city view (to open) or in the trainer itself (to close)
    if (window_is(WINDOW_CITY) || window_is(WINDOW_CITY_MILITARY) || window_is(WINDOW_TRAINER)) {
        data.window_requested = 1;
    }
}

int game_trainer_consume_window_request(void)
{
    int requested = data.window_requested;
    data.window_requested = 0;
    return requested;
}

static void add_money(int amount)
{
    city_data.finance.treasury += amount;
    city_data.finance.cheated_money += amount;
}

static void max_ratings(void)
{
    city_data.ratings.culture = MAX_RATING;
    city_data.ratings.prosperity = MAX_RATING;
    city_data.ratings.peace = MAX_RATING;
    city_data.ratings.favor = MAX_RATING;
}

static void please_gods(void)
{
    for (int i = 0; i < 5; i++) {
        god_status *god = &city_data.religion.gods[i];
        god->happiness = MAX_RATING;
        god->target_happiness = MAX_RATING;
        god->wrath_bolts = 0;
    }
    city_data.religion.venus_curse_active = 0;
}

static void make_citizens_happy(void)
{
    city_data.sentiment.value = MAX_RATING;
    int max_id = building_get_highest_id();
    for (int i = 1; i <= max_id; i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->house_size) {
            b->sentiment.house_happiness = MAX_RATING;
        }
    }
}

static void make_city_healthy(void)
{
    city_data.health.value = MAX_RATING;
    city_data.health.target_value = MAX_RATING;
}

static void prevent_fire_and_collapse(void)
{
    int max_id = building_get_highest_id();
    for (int i = 1; i <= max_id; i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE) {
            b->fire_risk = 0;
            b->damage_risk = 0;
        }
    }
}

static int fill_granaries(void)
{
    int filled = 0;
    int max_id = building_get_highest_id();
    for (int i = 1; i <= max_id; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE || b->type != BUILDING_GRANARY) {
            continue;
        }
        unsigned int food = 0;
        int added_any = 0;
        // add one load at a time, cycling through the food types, until the granary is full
        while (b->data.granary.resource_stored[RESOURCE_NONE] > 0) {
            if (!building_granary_add_resource(b, FOOD_TYPES[food], 0)) {
                break;
            }
            added_any = 1;
            food = (food + 1) % NUM_FOOD_TYPES;
        }
        filled += added_any;
    }
    building_granaries_calculate_stocks();
    return filled;
}

static int stock_warehouses(void)
{
    int filled = 0;
    unsigned int next_good = 0;
    int max_id = building_get_highest_id();
    for (int i = 1; i <= max_id; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE || b->type != BUILDING_WAREHOUSE) {
            continue;
        }
        int added_any = 0;
        building *space = b;
        for (int s = 0; s < 8; s++) {
            space = building_next(space);
            if (!space->id) {
                break;
            }
            int resource = space->subtype.warehouse_resource_id;
            if (!resource || space->loads_stored <= 0) {
                space->subtype.warehouse_resource_id = RESOURCE_NONE;
                resource = WAREHOUSE_GOODS[next_good];
                next_good = (next_good + 1) % NUM_WAREHOUSE_GOODS;
            }
            while (space->loads_stored < 4) {
                if (!building_warehouse_add_resource(space, resource)) {
                    break;
                }
                added_any = 1;
            }
        }
        filled += added_any;
    }
    return filled;
}

static int unlock_all_buildings(void)
{
    for (int i = 0; i < MAX_ALLOWED_BUILDINGS; i++) {
        scenario.allowed_buildings[i] = 1;
    }
    building_menu_update();
    return 1;
}

static int kill_all_enemies(void)
{
    int killed = 0;
    for (int i = 1; i < MAX_FIGURES; i++) {
        figure *f = figure_get(i);
        if (f->state != FIGURE_STATE_ALIVE || !figure_is_enemy(f)) {
            continue;
        }
        if (f->action_state == FIGURE_ACTION_149_CORPSE) {
            continue;
        }
        f->damage = figure_properties_for_type(f->type)->max_damage + 1;
        f->action_state = FIGURE_ACTION_149_CORPSE;
        f->wait_ticks = 0;
        killed++;
    }
    return killed;
}

int game_trainer_run_action(trainer_action action)
{
    switch (action) {
        case TRAINER_ACTION_ADD_MONEY_1K:
            add_money(1000);
            return 1;
        case TRAINER_ACTION_ADD_MONEY_10K:
            add_money(10000);
            return 1;
        case TRAINER_ACTION_ADD_MONEY_100K:
            add_money(100000);
            return 1;
        case TRAINER_ACTION_ADD_SAVINGS:
            city_data.emperor.personal_savings += SAVINGS_AMOUNT;
            return 1;
        case TRAINER_ACTION_MAX_RATINGS:
            max_ratings();
            return 1;
        case TRAINER_ACTION_PLEASE_GODS:
            please_gods();
            return 1;
        case TRAINER_ACTION_FILL_GRANARIES:
            return fill_granaries();
        case TRAINER_ACTION_STOCK_WAREHOUSES:
            return stock_warehouses();
        case TRAINER_ACTION_UNLOCK_BUILDINGS:
            return unlock_all_buildings();
        case TRAINER_ACTION_KILL_ENEMIES:
            return kill_all_enemies();
        case TRAINER_ACTION_START_INVASION:
            scenario_invasion_start_from_cheat();
            return 1;
        case TRAINER_ACTION_WIN_MISSION:
            city_victory_force_win();
            return 1;
        default:
            return 0;
    }
}

void game_trainer_on_tick(void)
{
    if (data.toggles[TRAINER_TOGGLE_INFINITE_MONEY] &&
        city_data.finance.treasury < TRAINER_INFINITE_MONEY_AMOUNT) {
        add_money(TRAINER_INFINITE_MONEY_AMOUNT - city_data.finance.treasury);
    }
    if (data.toggles[TRAINER_TOGGLE_LOCK_RATINGS]) {
        max_ratings();
    }
    if (data.toggles[TRAINER_TOGGLE_HAPPY_CITIZENS]) {
        make_citizens_happy();
    }
    if (data.toggles[TRAINER_TOGGLE_PERFECT_HEALTH]) {
        make_city_healthy();
    }
    if (data.toggles[TRAINER_TOGGLE_HAPPY_GODS]) {
        please_gods();
    }
    if (data.toggles[TRAINER_TOGGLE_NO_FIRE_COLLAPSE]) {
        prevent_fire_and_collapse();
    }
}
