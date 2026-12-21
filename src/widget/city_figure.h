#ifndef WIDGET_CITY_FIGURE_H
#define WIDGET_CITY_FIGURE_H

#include "figure/figure.h"
#include "widget/city.h"

void city_draw_figure(const figure *f, int x, int y, int hover);

void city_draw_selected_figure(const figure *f, int x, int y, pixel_coordinate *coord);

/**
 * Follow cam support: remembers where the given figure is drawn on the map
 * (map drawing pixels, at the figure's feet). Pass 0 to stop tracking.
 */
void city_figure_set_tracked(int figure_id);
void city_figure_reset_tracked_drawn(void);
int city_figure_get_tracked_position(int *x, int *y);

#endif // WIDGET_CITY_FIGURE_H
