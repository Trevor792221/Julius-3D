#ifndef WIDGET_CITY_WITH_OVERLAY_H
#define WIDGET_CITY_WITH_OVERLAY_H

#include "graphics/tooltip.h"
#include "map/point.h"
#include "render3d/scene.h"

/**
 * Update the internal state after changing overlay
 */
void city_with_overlay_update(void);

void city_with_overlay_draw(const map_tile *tile);

int city_with_overlay_get_tooltip_text(tooltip_context *c, int grid_offset);

/** The overlay chosen now, as the 3D city shows it, or 0 when there is none */
const scene3d_overlay *city_with_overlay_for_3d(void);

#endif // WIDGET_CITY_WITH_OVERLAY_H
