#include "view3d.h"

#include <math.h>
#include <string.h>

#include "render3d/mesh.h"
#include "render3d/raster.h"
#include "render3d/scene.h"

#define SKY_ZENITH 0x5b8fd0
#define SKY_HORIZON 0xcddbe6

static float hash_noise(int x, int y)
{
    unsigned int h = (unsigned int) x * 374761393u + (unsigned int) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 0xffff) * (1.0f / 65535.0f);
}

/** Smooth value noise, 0..1 */
static float value_noise(float x, float y)
{
    float fx = floorf(x), fy = floorf(y);
    int ix = (int) fx, iy = (int) fy;
    float tx = x - fx, ty = y - fy;
    tx = tx * tx * (3 - 2 * tx);
    ty = ty * ty * (3 - 2 * ty);
    float a = hash_noise(ix, iy), b = hash_noise(ix + 1, iy);
    float c = hash_noise(ix, iy + 1), d = hash_noise(ix + 1, iy + 1);
    return a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty;
}

static color_t mix(color_t a, color_t b, float t)
{
    return color_mix(a, b, t < 0 ? 0 : (t > 1 ? 1 : t));
}

#define SKY_STEP 4

/** Colour of the sky at column `i` of a row looking along `row_dir` */
static color_t sky_color(vec3 f, vec3 right, vec3 up, vec3 sun, vec3 row_dir, float half_width, int i, int width,
    vec3 eye)
{
    (void) f;
    (void) up;
    float sx = (2.0f * (i + 0.5f) / width - 1.0f) * half_width;
    vec3 d = v3_normalize(v3_add(row_dir, v3_scale(right, sx)));
    float elevation = d.y > 0 ? d.y : 0;
    color_t c = mix(SKY_HORIZON, SKY_ZENITH, sqrtf(elevation * 1.15f));
    // the sun's glow
    float s = v3_dot(d, sun);
    if (s > 0.6f) {
        float glow = (s - 0.6f) * 2.5f;
        glow = glow * glow * glow * 0.55f;
        if (s > 0.9985f) {
            glow = 1;
        } else if (s > 0.995f) {
            glow = glow + (s - 0.995f) * (1 / 0.0035f) * (1 - glow);
        }
        c = mix(c, 0xfff6e0, glow);
    }
    // clouds on a plane high above, fading towards the horizon
    if (d.y > 0.02f) {
        const float cloud_height = 60.0f;
        float k = cloud_height / d.y;
        float cx = (eye.x + d.x * k) * 0.012f, cz = (eye.z + d.z * k) * 0.012f;
        float n = value_noise(cx, cz) * 0.55f + value_noise(cx * 2.3f + 5.1f, cz * 2.3f + 1.7f) * 0.3f +
            value_noise(cx * 5.1f + 9.3f, cz * 5.1f + 3.1f) * 0.15f;
        float cover = (n - 0.52f) * 3.2f;
        if (cover > 0) {
            float fade = (d.y - 0.02f) * 6;
            fade = fade > 1 ? 1 : fade;
            // lit tops, a little grey where they are thick
            color_t cloud = mix(0xffffff, 0xd4dae3, (cover - 0.4f) * 0.8f);
            c = mix(c, cloud, (cover > 1 ? 1 : cover) * 0.85f * fade);
        }
    }
    return c;
}

/** Sky: blue gradient, a glow around the sun and soft clouds */
static void draw_sky(color_t *pixels, int stride, int x, int y, int width, int height,
    const camera3d_frame *frame)
{
    float t = tanf(frame->fov_y / 2);
    float aspect = (float) width / height;
    vec3 f = frame->forward;
    vec3 right = v3_normalize(v3_cross(f, v3(0, 1, 0)));
    vec3 up = v3_cross(right, f);
    vec3 sun = mesh_sun_direction();
    int sky_row_done = 0;
    for (int row = 0; row < height; row++) {
        float sy = (1.0f - 2.0f * (row + 0.5f) / height) * t;
        vec3 row_dir = v3_add(f, v3_scale(up, sy));
        color_t *p = &pixels[(y + row) * stride + x];
        // rows that look down everywhere show only the horizon colour
        float max_y = row_dir.y + fabsf(right.y) * t * aspect;
        if (max_y <= 0) {
            color_t c = ALPHA_OPAQUE | SKY_HORIZON;
            for (int i = 0; i < width; i++) {
                p[i] = c;
            }
            sky_row_done = 0;
            continue;
        }
        // soft enough to work out every other row, every 4 pixels, and blend between
        if ((row & 1) && row > 0 && sky_row_done) {
            memcpy(p, p - stride, (size_t) width * sizeof(color_t));
            continue;
        }
        sky_row_done = 1;
        color_t previous = sky_color(f, right, up, sun, row_dir, t * aspect, 0, width, frame->eye);
        for (int i = 0; i < width; i += SKY_STEP) {
            int next_i = i + SKY_STEP < width ? i + SKY_STEP : width;
            color_t next = sky_color(f, right, up, sun, row_dir, t * aspect, next_i, width, frame->eye);
            for (int k = i; k < next_i; k++) {
                p[k] = ALPHA_OPAQUE | color_mix(previous, next, (float) (k - i) / (next_i - i));
            }
            previous = next;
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
