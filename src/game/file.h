#ifndef GAME_FILE_H
#define GAME_FILE_H

#include <stdint.h>

/** Whether the game files include the missions of the career: not all of them do */
int game_file_has_campaign(void);

/**
 * Start scenario by name
 * @param scenario_name Name of the scenario without extension
 * @return Boolean true on success, false on failure
 */
int game_file_start_scenario_by_name(const uint8_t *scenario_name);

/**
 * Start scenario from filename
 * @param scenario_file File to load
 * @return Boolean true on success, false on failure
 */
int game_file_start_scenario(const char *scenario_file);

/**
 * Load scenario data only, without starting it
 * @param scenario_file File to load
 * @return Boolean true on success, false on failure
 */
int game_file_load_scenario_data(const char *scenario_file);

/**
 * Load saved game
 * @param filename File to load
 * @return Boolean true on success, false on failure
 */
int game_file_load_saved_game(const char *filename);

/**
 * Write saved game to disk
 * @param filename File to save to
 * @return Boolean true on success, false on failure
 */
int game_file_write_saved_game(const char *filename);

/**
 * Delete saved game
 * @param filename File to delete
 * @return Boolean true on success, false on failure
 */
int game_file_delete_saved_game(const char *filename);

/**
 * Write starting save for the current campaign mission
 */
void game_file_write_mission_saved_game(void);

/**
 * Saves the city being played next to its own saved game: one that was loaded from or saved to "Citizen.sav"
 * goes to "Citizen(autosave).sav", a new one is called after its map or its rank in the campaign.
 * @return Boolean true on success, false on failure
 */
int game_file_write_autosave(void);

/** What the name of an autosave ends with, before its extension */
#define GAME_FILE_AUTOSAVE_SUFFIX "(autosave)"

/**
 * Name to suggest for saving the city being played, without extension and never that of an autosave
 * @return The name in UTF-8, or an empty string if it has none yet
 */
const char *game_file_suggested_name(void);

#endif // GAME_FILE_H
