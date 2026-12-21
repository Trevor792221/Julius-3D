#ifndef GAME_GAME_H
#define GAME_GAME_H

int game_pre_init(void);

int game_init(void);

int game_init_editor(void);

int game_reload_language(void);

void game_run(void);

void game_draw(void);

void game_exit_editor(void);

void game_exit(void);

/**
 * Saves the city being played to autosave.sav, if autosave is on: for when the app goes to the
 * background, where the system may close it without asking
 */
void game_autosave_on_leave(void);

#endif // GAME_GAME_H
