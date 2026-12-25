#ifndef GAME_TRAINER_H
#define GAME_TRAINER_H

/**
 * Built-in trainer / mod menu.
 *
 * One-shot actions change the city immediately. Toggles stay active for the
 * rest of the session (they are not stored in save games) and are applied
 * every game tick by game_trainer_on_tick().
 */

typedef enum {
    TRAINER_TOGGLE_INFINITE_MONEY = 0,
    TRAINER_TOGGLE_FREE_CONSTRUCTION,
    TRAINER_TOGGLE_LOCK_RATINGS,
    TRAINER_TOGGLE_HAPPY_CITIZENS,
    TRAINER_TOGGLE_PERFECT_HEALTH,
    TRAINER_TOGGLE_HAPPY_GODS,
    TRAINER_TOGGLE_NO_FIRE_COLLAPSE,
    TRAINER_TOGGLE_NO_INVASIONS,
    TRAINER_TOGGLE_MAX
} trainer_toggle;

typedef enum {
    TRAINER_ACTION_ADD_MONEY_1K = 0,
    TRAINER_ACTION_ADD_MONEY_10K,
    TRAINER_ACTION_ADD_MONEY_100K,
    TRAINER_ACTION_ADD_SAVINGS,
    TRAINER_ACTION_MAX_RATINGS,
    TRAINER_ACTION_PLEASE_GODS,
    TRAINER_ACTION_FILL_GRANARIES,
    TRAINER_ACTION_STOCK_WAREHOUSES,
    TRAINER_ACTION_UNLOCK_BUILDINGS,
    TRAINER_ACTION_KILL_ENEMIES,
    TRAINER_ACTION_START_INVASION,
    TRAINER_ACTION_WIN_MISSION,
    TRAINER_ACTION_MAX
} trainer_action;

/** Amount of money kept in the treasury while "infinite money" is on */
#define TRAINER_INFINITE_MONEY_AMOUNT 50000

int game_trainer_is_enabled(trainer_toggle toggle);
void game_trainer_set_enabled(trainer_toggle toggle, int enabled);
void game_trainer_toggle(trainer_toggle toggle);
void game_trainer_reset(void);

/**
 * Executes a one-shot action.
 * @return Number of things affected (e.g. buildings filled, enemies killed), or 1/0 for success/failure
 */
int game_trainer_run_action(trainer_action action);

/** Called when money was spent on building: "infinite money" also works while the game is paused */
void game_trainer_on_spent(void);

/** Called once per game tick to apply the active toggles */
void game_trainer_on_tick(void);

/** Hotkey support: request the trainer window to open/close from the city view */
void game_trainer_request_window(void);
int game_trainer_consume_window_request(void);

#endif // GAME_TRAINER_H
