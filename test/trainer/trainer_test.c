// Automated checks for the built-in trainer (game/trainer.c).
// Loads real saved games, runs every trainer action/toggle and verifies the effect.

#include "building/building.h"
#include "building/type.h"
#include "city/data_private.h"
#include "city/finance.h"
#include "city/health.h"
#include "city/ratings.h"
#include "city/sentiment.h"
#include "city/victory.h"
#include "core/time.h"
#include "figure/figure.h"
#include "figure/type.h"
#include "game/file.h"
#include "game/game.h"
#include "game/resource.h"
#include "game/settings.h"
#include "game/tick.h"
#include "game/trainer.h"
#include "scenario/building.h"

#include <stdio.h>

static int failures;
static int checks;

#define CHECK(cond, ...) do { \
    checks++; \
    if (cond) { printf("  ok   "); } else { printf("  FAIL "); failures++; } \
    printf(__VA_ARGS__); printf("\n"); \
} while (0)

static unsigned int millis;

static void run_ticks(int ticks)
{
    setting_reset_speeds(500, setting_scroll_speed());
    for (int i = 1; i <= ticks; i++) {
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
    printf("Loaded %s\n", file);
    return 1;
}

static int count_alive_enemies(void)
{
    int count = 0;
    for (int i = 1; i < MAX_FIGURES; i++) {
        figure *f = figure_get(i);
        if (f->state == FIGURE_STATE_ALIVE && figure_is_enemy(f) && f->action_state != 149) {
            count++;
        }
    }
    return count;
}

static void count_storage(int *granaries, int *full_granaries, int *spaces, int *full_spaces)
{
    *granaries = *full_granaries = *spaces = *full_spaces = 0;
    for (int i = 1; i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE) {
            continue;
        }
        if (b->type == BUILDING_GRANARY) {
            (*granaries)++;
            if (b->data.granary.resource_stored[RESOURCE_NONE] == 0) {
                (*full_granaries)++;
            }
        } else if (b->type == BUILDING_WAREHOUSE_SPACE) {
            (*spaces)++;
            if (b->loads_stored == 4) {
                (*full_spaces)++;
            }
        }
    }
}

static void test_money_and_city(void)
{
    if (!load("brugle-massilia-start.sav")) {
        return;
    }
    int treasury = city_finance_treasury();
    game_trainer_run_action(TRAINER_ACTION_ADD_MONEY_1K);
    CHECK(city_finance_treasury() == treasury + 1000, "+1,000 Dn (%d -> %d)", treasury, city_finance_treasury());
    game_trainer_run_action(TRAINER_ACTION_ADD_MONEY_10K);
    game_trainer_run_action(TRAINER_ACTION_ADD_MONEY_100K);
    CHECK(city_finance_treasury() == treasury + 111000, "+10,000 and +100,000 Dn");

    treasury = city_finance_treasury();
    game_trainer_set_enabled(TRAINER_TOGGLE_FREE_CONSTRUCTION, 1);
    city_finance_process_construction(1234);
    CHECK(city_finance_treasury() == treasury, "free construction: building cost not charged");
    game_trainer_set_enabled(TRAINER_TOGGLE_FREE_CONSTRUCTION, 0);
    city_finance_process_construction(1234);
    CHECK(city_finance_treasury() == treasury - 1234, "construction charged again when toggle is off");

    int g, fg, s, fs;
    count_storage(&g, &fg, &s, &fs);
    int filled = game_trainer_run_action(TRAINER_ACTION_FILL_GRANARIES);
    int g2, fg2, s2, fs2;
    count_storage(&g2, &fg2, &s2, &fs2);
    CHECK(g2 > 0 && fg2 == g2, "fill granaries: %d/%d full (action reported %d filled)", fg2, g2, filled);

    filled = game_trainer_run_action(TRAINER_ACTION_STOCK_WAREHOUSES);
    count_storage(&g2, &fg2, &s2, &fs2);
    CHECK(s2 > 0 && fs2 == s2, "stock warehouses: %d/%d spaces full (action reported %d warehouses)", fs2, s2, filled);

    game_trainer_run_action(TRAINER_ACTION_UNLOCK_BUILDINGS);
    CHECK(scenario_building_allowed(BUILDING_ORACLE) && scenario_building_allowed(BUILDING_COLOSSEUM) &&
        scenario_building_allowed(BUILDING_HIPPODROME) && scenario_building_allowed(BUILDING_SENATE),
        "unlock all buildings");

    game_trainer_set_enabled(TRAINER_TOGGLE_INFINITE_MONEY, 1);
    game_trainer_set_enabled(TRAINER_TOGGLE_LOCK_RATINGS, 1);
    game_trainer_set_enabled(TRAINER_TOGGLE_HAPPY_CITIZENS, 1);
    game_trainer_set_enabled(TRAINER_TOGGLE_PERFECT_HEALTH, 1);
    game_trainer_set_enabled(TRAINER_TOGGLE_HAPPY_GODS, 1);
    game_trainer_set_enabled(TRAINER_TOGGLE_NO_FIRE_COLLAPSE, 1);
    // drain the treasury to check that infinite money refills it
    city_finance_process_sundry(city_finance_treasury() + 10000);
    run_ticks(50 * 16 * 14); // ~14 game months

    CHECK(city_finance_treasury() >= TRAINER_INFINITE_MONEY_AMOUNT,
        "infinite money keeps treasury >= %d (now %d)", TRAINER_INFINITE_MONEY_AMOUNT, city_finance_treasury());
    CHECK(city_rating_culture() == 100 && city_rating_prosperity() == 100 &&
        city_rating_peace() == 100 && city_rating_favor() == 100,
        "ratings locked at 100 after a year (C%d P%d Pe%d F%d)",
        city_rating_culture(), city_rating_prosperity(), city_rating_peace(), city_rating_favor());
    CHECK(city_sentiment() == 100, "happy citizens: sentiment %d", city_sentiment());
    CHECK(city_health() == 100, "perfect health: health %d", city_health());

    int max_risk = 0;
    for (int i = 1; i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE) {
            if (b->fire_risk > max_risk) max_risk = b->fire_risk;
            if (b->damage_risk > max_risk) max_risk = b->damage_risk;
        }
    }
    CHECK(max_risk < 20, "no fires/collapses: highest fire/damage risk is %d", max_risk);
}

static void test_enemies(void)
{
    // inv0.sav: an invasion arrives during the first ~2000 ticks
    if (!load("inv0.sav")) {
        return;
    }
    game_trainer_set_enabled(TRAINER_TOGGLE_NO_INVASIONS, 1);
    run_ticks(3521);
    CHECK(count_alive_enemies() == 0, "no invasions: %d enemies on map", count_alive_enemies());

    if (!load("inv0.sav")) {
        return;
    }
    run_ticks(2200);
    int enemies = count_alive_enemies();
    int killed = game_trainer_run_action(TRAINER_ACTION_KILL_ENEMIES);
    run_ticks(200);
    CHECK(enemies > 0 && killed == enemies && count_alive_enemies() == 0,
        "kill all enemies: %d on map, %d killed, %d left", enemies, killed, count_alive_enemies());

    game_trainer_set_enabled(TRAINER_TOGGLE_NO_INVASIONS, 1);
    game_trainer_run_action(TRAINER_ACTION_START_INVASION);
    run_ticks(50);
    CHECK(count_alive_enemies() > 0, "start invasion works even with 'no invasions' on (%d enemies)",
        count_alive_enemies());
}

static void test_victory(void)
{
    if (!load("brugle-massilia-start.sav")) {
        return;
    }
    CHECK(!city_data.mission.victory_message_shown && !city_data.mission.has_won,
        "mission not won before using the trainer");
    game_trainer_run_action(TRAINER_ACTION_WIN_MISSION);
    game_tick_run();
    // the victory dialog was shown (the test stub then picks "continue governing")
    CHECK(city_data.mission.victory_message_shown && city_data.mission.has_won, "win mission now");
}

int main(void)
{
    if (!game_pre_init() || !game_init()) {
        printf("Unable to initialize game\n");
        return 1;
    }
    test_money_and_city();
    test_enemies();
    test_victory();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
