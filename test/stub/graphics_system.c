// Stand-ins for platform functions used by the real image and drawing code in tests
#include "game/system.h"
#include "graphics/screen.h"

#include <stdlib.h>

color_t *system_create_framebuffer(int width, int height)
{
    return calloc((size_t) width * height, sizeof(color_t));
}

int screen_width(void)
{
    return 800;
}

int screen_height(void)
{
    return 600;
}

int screen_dialog_offset_x(void)
{
    return 0;
}

int screen_dialog_offset_y(void)
{
    return 0;
}
