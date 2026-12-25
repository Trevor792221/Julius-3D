// Automated checks for the built-in trainer (game/trainer.c).
// Loads real saved games, runs every trainer action/toggle and verifies the effect.

#include "building/building.h"
#include "building/construction.h"
#include "building/destruction.h"
#include "building/menu.h"
#include "building/model.h"
#include "building/type.h"
#include "city/data_private.h"
#include "city/finance.h"
#include "city/health.h"
#include "city/ratings.h"
#include "city/sentiment.h"
#include "city/victory.h"
#include "core/file.h"
#include "core/time.h"
#include "figure/figure.h"
#include "figure/type.h"
#include "game/file.h"
#include "game/game.h"
#include "game/resource.h"
#include "game/settings.h"
#include "game/tick.h"
#include "game/time.h"
#include "game/trainer.h"
#include "game/tutorial.h"
#include "game/undo.h"
#include "map/building.h"
#include "map/grid.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "scenario/building.h"
#include "scenario/data.h"
#include "scenario/property.h"

#include <stdio.h>
#include <string.h>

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
    CHECK(game_trainer_run_action(TRAINER_ACTION_START_INVASION), "an invasion is announced");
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

static void build_forum(int *x, int *y)
{
    for (*y = 2; *y < map_grid_height() - 4; (*y)++) {
        for (*x = 2; *x < map_grid_width() - 4; (*x)++) {
            if (map_tiles_are_clear(*x, *y, 2, TERRAIN_NOT_CLEAR)) {
                int offset = map_grid_offset(*x, *y);
                building_construction_set_type(BUILDING_FORUM);
                building_construction_start(*x, *y, offset);
                building_construction_update(*x, *y, offset);
                building_construction_place();
                building_construction_clear_type();
                return;
            }
        }
    }
}

static void test_construction(void)
{
    if (!load("brugle-massilia-start.sav")) {
        return;
    }
    int price = model_get_building(BUILDING_FORUM)->cost;
    int x, y;
    // built for free, and the switch turned off before it is taken back: no money out of nothing
    int treasury = city_data.finance.treasury = 1000;
    game_trainer_set_enabled(TRAINER_TOGGLE_FREE_CONSTRUCTION, 1);
    build_forum(&x, &y);
    CHECK(map_building_at(map_grid_offset(x, y)) && city_finance_treasury() == treasury, "a forum for free");
    game_trainer_set_enabled(TRAINER_TOGGLE_FREE_CONSTRUCTION, 0);
    game_undo_perform();
    CHECK(city_finance_treasury() == treasury, "taking back what was free returns nothing (%d -> %d)", treasury,
        city_finance_treasury());
    run_ticks(60);
    // paid for, and taken back with the switch on: the money comes back
    treasury = city_data.finance.treasury = 1000;
    build_forum(&x, &y);
    CHECK(city_finance_treasury() == treasury - price, "a forum for %d", price);
    game_trainer_set_enabled(TRAINER_TOGGLE_FREE_CONSTRUCTION, 1);
    game_undo_perform();
    CHECK(city_finance_treasury() == treasury, "taking back what was paid for returns it");
    run_ticks(60);
    // free however deep the city is in debt
    city_data.finance.treasury = -7000;
    build_forum(&x, &y);
    CHECK(map_building_at(map_grid_offset(x, y)), "free construction also works in debt");
    CHECK(city_finance_treasury() == -7000, "and does not add to it");
    game_undo_perform();
    run_ticks(60);
    game_trainer_reset();
    city_data.finance.treasury = -7000;
    build_forum(&x, &y);
    CHECK(!map_building_at(map_grid_offset(x, y)), "without it, nobody builds in such debt");
    // while the game is paused there is no tick to bring in more
    game_trainer_set_enabled(TRAINER_TOGGLE_INFINITE_MONEY, 1);
    build_forum(&x, &y);
    CHECK(map_building_at(map_grid_offset(x, y)) && city_finance_treasury() == TRAINER_INFINITE_MONEY_AMOUNT,
        "infinite money while paused: %d", city_finance_treasury());
    game_trainer_reset();
}

static void test_once(void)
{
    if (!load("brugle-massilia-start.sav")) {
        return;
    }
    int savings = city_data.emperor.personal_savings;
    game_trainer_run_action(TRAINER_ACTION_ADD_SAVINGS);
    CHECK(city_data.emperor.personal_savings == savings + 5000, "+5,000 Dn personal savings");
    game_trainer_run_action(TRAINER_ACTION_MAX_RATINGS);
    CHECK(city_rating_culture() == 100 && city_rating_prosperity() == 100 && city_rating_peace() == 100 &&
        city_rating_favor() == 100, "all ratings at 100");
    for (int i = 0; i < 5; i++) {
        city_data.religion.gods[i].happiness = 0;
        city_data.religion.gods[i].wrath_bolts = 50;
    }
    game_trainer_run_action(TRAINER_ACTION_PLEASE_GODS);
    int pleased = 1;
    for (int i = 0; i < 5; i++) {
        pleased &= city_data.religion.gods[i].happiness == 100 && !city_data.religion.gods[i].wrath_bolts;
    }
    CHECK(pleased, "all gods pleased");
    // a second time there is nothing left to fill
    game_trainer_run_action(TRAINER_ACTION_FILL_GRANARIES);
    game_trainer_run_action(TRAINER_ACTION_STOCK_WAREHOUSES);
    CHECK(!game_trainer_run_action(TRAINER_ACTION_FILL_GRANARIES) && !game_trainer_run_action(TRAINER_ACTION_STOCK_WAREHOUSES),
        "full stores stay as they are");
    CHECK(!game_trainer_run_action(TRAINER_ACTION_KILL_ENEMIES), "no enemies to kill in a peaceful city");
    for (int i = 0; i < TRAINER_TOGGLE_MAX; i++) {
        int before = game_trainer_is_enabled(i);
        game_trainer_toggle(i);
        int on = game_trainer_is_enabled(i);
        game_trainer_toggle(i);
        CHECK(!before && on && !game_trainer_is_enabled(i), "switch %d goes on and off", i);
    }
}

static void test_happy_gods(void)
{
    if (!load("brugle-massilia-start.sav")) {
        return;
    }
    game_trainer_set_enabled(TRAINER_TOGGLE_HAPPY_GODS, 1);
    int lowest = 100;
    for (int i = 0; i < 24; i++) {
        run_ticks(400);
        for (int g = 0; g < 5; g++) {
            if (city_data.religion.gods[g].happiness < lowest) {
                lowest = city_data.religion.gods[g].happiness;
            }
        }
    }
    CHECK(lowest == 100, "happy gods: never below 100 in a year (%d)", lowest);
}

static int count_ruins(void)
{
    int n = 0;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        n += b->state == BUILDING_STATE_IN_USE && b->type == BUILDING_BURNING_RUIN;
    }
    return n;
}

static int houses_left_after_fire(int protected)
{
    if (!load("brugle-massilia-start.sav")) {
        return 0;
    }
    game_trainer_set_enabled(TRAINER_TOGGLE_NO_FIRE_COLLAPSE, protected);
    // every fifth house on fire, and no prefects
    int lit = 0;
    for (int i = 1; i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state == BUILDING_STATE_IN_USE && b->type == BUILDING_PREFECTURE) {
            b->state = BUILDING_STATE_DELETED_BY_PLAYER;
        } else if (b->state == BUILDING_STATE_IN_USE && b->house_size && b->type != BUILDING_BURNING_RUIN && ++lit % 5 == 0) {
            building_destroy_by_fire(b);
        }
    }
    run_ticks(2500);
    CHECK(count_ruins() == 0 || !protected, "the fires burnt out (%d left)", count_ruins());
    int left = 0;
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        left += b->state == BUILDING_STATE_IN_USE && b->house_size;
    }
    return left;
}

static void test_fire(void)
{
    int with = houses_left_after_fire(1), without = houses_left_after_fire(0);
    CHECK(with > without, "a fire does not spread with 'no fires' on: %d houses left, %d without", with, without);
}

static void test_unlock(void)
{
    if (!load("brugle-massilia-start.sav")) {
        return;
    }
    // the first missions keep most of the menu closed, whatever the map allows
    scenario_set_custom(0);
    scenario_set_campaign_rank(0);
    tutorial_init();
    building_menu_update();
    CHECK(!building_menu_is_enabled(BUILDING_FORUM), "no forum at the start of the first mission");
    game_trainer_run_action(TRAINER_ACTION_UNLOCK_BUILDINGS);
    int closed = 0;
    for (int menu = 0; menu < BUILD_MENU_MAX; menu++) {
        for (int i = 0; i < 30 && building_menu_type(menu, i) > 0; i++) {
            building_type type = building_menu_type(menu, i);
            closed += !building_menu_is_enabled(type);
        }
    }
    CHECK(closed == 0, "everything is on the menu then (%d missing)", closed);
    building_menu_update();
    CHECK(building_menu_is_enabled(BUILDING_FORUM), "and stays there when the mission goes on");
    if (game_file_write_saved_game("unlocked.sav") && load("unlocked.sav")) {
        building_menu_update();
        CHECK(building_menu_is_enabled(BUILDING_FORUM) && building_menu_is_enabled(BUILDING_WHEAT_FARM),
            "and after saving and loading");
    }
    file_remove("unlocked.sav");
    if (load("brugle-massilia-start.sav")) {
        CHECK(!scenario_building_is_all_allowed(), "but not in another city");
    }
}

static void test_open_play(void)
{
    if (!load("brugle-massilia-start.sav")) {
        return;
    }
    scenario.is_open_play = 1;
    run_ticks(200);
    CHECK(!city_data.mission.has_won, "a map without goals is not won by itself");
    game_trainer_run_action(TRAINER_ACTION_WIN_MISSION);
    game_tick_run();
    CHECK(city_data.mission.has_won, "but it is with 'win mission now'");
    run_ticks(200);
    CHECK(city_victory_state() == VICTORY_STATE_NONE, "and the city goes on after that");
}

/** A number that changes with the contents of a file; 0 if there is none */
static unsigned int contents_of(const char *filename)
{
    FILE *fp = file_exists(filename, NOT_LOCALIZED) ? file_open(filename, "rb") : 0;
    if (!fp) {
        return 0;
    }
    unsigned int h = 2166136261u;
    for (int c = fgetc(fp); c != EOF; c = fgetc(fp)) {
        h = (h ^ (unsigned int) c) * 16777619u;
    }
    file_close(fp);
    return h ? h : 1;
}

static void run_a_month(void)
{
    int month = game_time_month();
    for (int i = 0; i < 200 && game_time_month() == month; i++) {
        run_ticks(50);
    }
}

static void test_autosave(void)
{
    static const char *files[] = { "First city.sav", "First city(autosave).sav", "Second city.sav", "Second city(autosave).sav",
        "autosave.sav", "a_b(autosave).sav" };
    for (int i = 0; i < 6; i++) {
        file_remove(files[i]);
    }
    if (!setting_monthly_autosave()) {
        setting_toggle_monthly_autosave();
    }
    // two cities, each saved by hand
    if (!load("brugle-massilia-start.sav") || !game_file_write_saved_game(files[0]) ||
        !load("inv0.sav") || !game_file_write_saved_game(files[2])) {
        return;
    }
    unsigned int first = contents_of(files[0]), second = contents_of(files[2]);
    load(files[0]);
    run_a_month();
    unsigned int first_auto = contents_of(files[1]);
    CHECK(first_auto && first_auto != first, "the first city is autosaved under its own name");
    load(files[2]);
    run_a_month();
    CHECK(contents_of(files[3]) != 0, "so is the second");
    CHECK(contents_of(files[1]) == first_auto, "the autosave of the first city is still there");
    CHECK(contents_of(files[0]) == first && contents_of(files[2]) == second, "what was saved by hand is as it was");
    CHECK(!contents_of(files[4]), "there is no shared autosave");
    // on from an autosave
    load(files[1]);
    CHECK(!strcmp(game_file_suggested_name(), "First city"), "after loading an autosave, the city's own name is suggested (%s)",
        game_file_suggested_name());
    run_a_month();
    CHECK(contents_of(files[1]) != first_auto, "a loaded autosave goes on in the same file");
    CHECK(contents_of(files[0]) == first, "and leaves the one saved by hand alone");
    load(files[0]);
    // saved under another name: goes on under that one
    game_file_write_saved_game(files[2]);
    CHECK(!strcmp(game_file_suggested_name(), "Second city"), "a city saved under a new name goes by that");
    // the shared autosave of older versions
    load("brugle-massilia-start.sav");
    rename(files[2], files[4]);
    load(files[4]);
    unsigned int shared = contents_of(files[4]);
    run_a_month();
    CHECK(contents_of(files[4]) != shared && !*game_file_suggested_name(), "an old autosave goes on as it was");
    // names that need care
    load(files[0]);
    game_file_write_saved_game("a.b.sav");
    CHECK(game_file_write_autosave() && contents_of(files[5]), "a name with a dot in it");
    file_remove("a.b.sav");
    static char name[FILE_NAME_MAX];
    for (int i = 0; i < 120; i++) {
        memcpy(&name[i * 2], "\xc3\xa9", 3);
    }
    game_file_write_saved_game(strcat(name, ".sav"));
    name[199 / 2 * 2] = 0;
    CHECK(!strcmp(game_file_suggested_name(), name), "a very long name is cut between two characters (%d bytes)",
        (int) strlen(game_file_suggested_name()));
    game_file_write_autosave();
    file_remove(strcat(name, "(autosave).sav"));
    for (int i = 0; i < 120; i++) {
        memcpy(&name[i * 2], "\xc3\xa9", 3);
    }
    file_remove(strcat(name, ".sav"));
    for (int i = 0; i < 6; i++) {
        file_remove(files[i]);
    }
}

int main(void)
{
    if (!game_pre_init() || !game_init()) {
        printf("Unable to initialize game\n");
        return 1;
    }
    test_money_and_city();
    test_construction();
    test_once();
    test_happy_gods();
    test_fire();
    test_unlock();
    test_enemies();
    test_victory();
    test_open_play();
    test_autosave();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
