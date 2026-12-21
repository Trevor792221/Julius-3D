#include "view3d.h"

#include "render3d/mesh.h"
#include "render3d/raster.h"
#include "render3d/scene.h"

#define SKY_ZENITH 0x5b8fd0
#define SKY_HORIZON 0xcddbe6

static void draw_sky(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d_frame *frame)
{
    // elevation angle of the view ray for each row
    float t = tanf(frame->fov_y / 2);
    vec3 f = frame->forward;
    float pitch = asinf(f.y < -1 ? -1 : (f.y > 1 ? 1 : f.y));
    float cos_p = cosf(pitch), sin_p = sinf(pitch);
    for (int row = 0; row < height; row++) {
        float sy = (1.0f - 2.0f * (row + 0.5f) / height) * t;
        // direction (forward + up * sy) elevation
        float dy = sin_p + sy * cos_p;
        float dh = cos_p - sy * sin_p;
        float elevation = atan2f(dy, dh);
        float k = elevation / 1.2f;
        if (k < 0) {
            k = 0;
        }
        if (k > 1) {
            k = 1;
        }
        color_t c = ALPHA_OPAQUE | color_mix(SKY_HORIZON, SKY_ZENITH, sqrtf(k));
        color_t *p = &pixels[(y + row) * stride + x];
        for (int i = 0; i < width; i++) {
            p[i] = c;
        }
    }
}

void view3d_render(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d *camera, camera3d_frame *frame_out)
{
    if (width <= 0 || height <= 0) {
        return;
    }
    scene3d_update();
    camera3d_frame frame;
    camera3d_compute(camera, (float) width / height, &frame);
    draw_sky(pixels, stride, x, y, width, height, &frame);
    r3d_begin(pixels, stride, x, y, width, height);
    r3d_set_camera(&frame.view, &frame.projection, frame.eye);
    r3d_set_fog(SKY_HORIZON, frame.fog_start, frame.far_distance);
    scene3d_draw(frame.eye, frame.far_distance, 1);
    if (frame_out) {
        *frame_out = frame;
    }
}
