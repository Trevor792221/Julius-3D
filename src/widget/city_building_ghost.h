#ifndef WIDGET_CITY_BUILDING_GHOST_H
#define WIDGET_CITY_BUILDING_GHOST_H

#include "map/point.h"

int city_building_ghost_mark_deleting(const map_tile *tile);
void city_building_ghost_draw(const map_tile *tile);

/**
 * Checks where the chosen building would stand when placed at the map tile (map_x, map_y), as
 * the 2D ghost shows it. Gives the building's corner and size, and for each of its tiles
 * (blocked_tiles[dy * size + dx], at most 25) whether something is in the way.
 * Returns 1 if the building can be placed there.
 */
int city_building_ghost_check_tiles(int map_x, int map_y, int *base_x, int *base_y, int *size, int *blocked_tiles);

/**
 * Which way the chosen building would face at the map tile: the way of the road through a gatehouse
 * or triumphal arch (it changes from time to time while there is no road), or the side of the water
 */
int city_building_ghost_orientation(int map_x, int map_y);

#endif // WIDGET_CITY_BUILDING_GHOST_H
