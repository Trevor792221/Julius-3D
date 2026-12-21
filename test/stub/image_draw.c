// Stand-ins for the game's image drawing, for tests that run without the Caesar III images.
#include "core/image.h"
#include "graphics/graphics.h"
#include "graphics/image.h"

const image *image_get_enemy(int id)
{
    return 0;
}

const color_t *image_data(int id)
{
    return 0;
}

const color_t *image_data_enemy(int id)
{
    return 0;
}

void image_draw(int image_id, int x, int y)
{
}

void image_draw_enemy(int image_id, int x, int y)
{
}

void image_draw_isometric_footprint(int image_id, int x, int y, color_t color_mask)
{
}

void image_draw_isometric_top(int image_id, int x, int y, color_t color_mask)
{
}

void graphics_push_canvas(color_t *pixels, int width, int height)
{
}

void graphics_pop_canvas(void)
{
}
