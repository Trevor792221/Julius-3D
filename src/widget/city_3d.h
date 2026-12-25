#ifndef WIDGET_CITY_3D_H
#define WIDGET_CITY_3D_H

/**
 * @file
 * 3D view of the city: replaces the isometric map in the city window while active.
 * Orbit the city at any angle, or walk through it in street view.
 */

#include "input/hotkey.h"
#include "input/mouse.h"
#include "render3d/photo.h"

int widget_city_3d_is_active(void);
void widget_city_3d_set_active(int active);
void widget_city_3d_toggle(void);

/** Graphics settings (saved): the look of the ground, 0 = plain, 1 = HD art, 2 = art */
int widget_city_3d_look(void);
void widget_city_3d_set_look(int look);
/** Graphics settings (saved): half resolution */
int widget_city_3d_is_fast(void);
void widget_city_3d_set_fast(int fast);
/** Graphics settings (saved): day and night cycle */
int widget_city_3d_day_night(void);
void widget_city_3d_set_day_night(int on);

/** Draws the 3D view in the city viewport */
void widget_city_3d_draw(void);
/** Draws the 3D view's buttons and labels (on top of everything else in the city window) */
void widget_city_3d_draw_overlay(void);

/** Height in pixels at the bottom of the city view taken by the 3D buttons and help line, or 0 */
int widget_city_3d_bottom_controls_height(void);

/**
 * Ends a construction the 3D view started but can no longer finish, so the sidebar and the top
 * menu take input again
 */
void widget_city_3d_release_stuck_input(const mouse *m);

void widget_city_3d_handle_input(const mouse *m, const hotkeys *h);

/**
 * While capturing, a click/tap on the map is stored instead of opening the info window
 * (used to give orders to legions). widget_city_3d_consume_click() returns it once.
 */
void widget_city_3d_capture_clicks(int capture);
int widget_city_3d_consume_click(int *grid_offset);

/** Where on the screen the player is building right now, for the price; 0 if nowhere */
int widget_city_3d_construction_spot(int *x, int *y);

/** Fills in a photo of the part of the city that is in view, in 3D or on the 2D map */
void widget_city_3d_describe_photo(photo3d_request *request);
/** Gets the 3D city ready for a photo, also when the 2D map is in use */
void widget_city_3d_prepare_photo(void);
/** After a photo */
void widget_city_3d_finish_photo(void);

/** Turns the camera by 45 degrees: direction 1 = clockwise, -1 = counter-clockwise */
void widget_city_3d_rotate(int direction);

/** Request from the keyboard (F10) to toggle the 3D view; handled by the city window */
void widget_city_3d_request_toggle(void);
int widget_city_3d_consume_toggle_request(void);

#endif // WIDGET_CITY_3D_H
