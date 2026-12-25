#ifndef SCENARIO_BUILDING_H
#define SCENARIO_BUILDING_H

/** Allows everything from here on, whatever the mission, the tutorial or the resources of the map say. Saved with the game */
void scenario_building_allow_all(void);
int scenario_building_is_all_allowed(void);

int scenario_building_allowed(int building_type);

int scenario_building_image_native_hut(void);

int scenario_building_image_native_meeting(void);

int scenario_building_image_native_crops(void);

#endif // SCENARIO_BUILDING_H
