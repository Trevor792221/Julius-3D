#include "artmap.h"

#include <stdlib.h>
#include <string.h>

// How one tile step along map x and map y (world z) moves on the 2D screen, per orientation,
// in units of half a tile: x in kx pixels (about 30), y in 15 pixels. Taken from the game's
// own view lookup (city/view.c calculate_lookup).
static const int AXIS_X[4][2] = { { 1, 1 }, { 1, -1 }, { -1, -1 }, { -1, 1 } };
static const int AXIS_Z[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };

static const float COS_TURN[4] = { 1, 0, -1, 0 };
static const float SIN_TURN[4] = { 0, 1, 0, -1 };

static struct {
    int index;   // orientation / 2
    vec3 view;   // direction from the scene towards the art's camera
} state = { 0, { 0.6124f, 0.5f, 0.6124f } };

void artmap_set_orientation(int orientation)
{
    int index = (orientation / 2) & 3;
    state.index = index;
    // things lower on the screen are nearer: the camera is towards increasing screen y
    float cx = (float) AXIS_X[index][1], cz = (float) AXIS_Z[index][1];
    float len = sqrtf(cx * cx + cz * cz);
    // the art's camera looks down 30 degrees
    state.view = v3(cx / len * 0.866f, 0.5f, cz / len * 0.866f);
}

int artmap_faces_camera(vec3 normal)
{
    return v3_dot(normal, state.view) > 0.03f;
}

float artmap_visibility(vec3 normal)
{
    // the mirrored front turns every side towards the camera
    return fabsf(normal.x * state.view.x) + fabsf(normal.z * state.view.z) + normal.y * state.view.y;
}

void artmap_draw_tile(int x, int y, int footprint_size, int *draw_x, int *draw_y)
{
    *draw_x = AXIS_X[state.index][0] > 0 ? x : x + footprint_size - 1;
    *draw_y = AXIS_Z[state.index][0] > 0 ? y : y + footprint_size - 1;
}

int artmap_setup(art_projection *p, int key, int x, int y, int footprint_size, float base)
{
    texture3d_info info;
    if (!texture3d_info_get(key, &info) || !info.is_isometric || info.footprint_size <= 0) {
        return 0;
    }
    int n = info.footprint_size;
    int i = state.index;
    // the left-most tile on screen of the footprint at (x, y)
    int lx = AXIS_X[i][0] > 0 ? x : x + footprint_size - 1;
    int lz = AXIS_Z[i][0] > 0 ? y : y + footprint_size - 1;
    // the image footprint has the same left-most tile
    p->origin_x = (float) (AXIS_X[i][0] > 0 ? lx : lx - n + 1);
    p->origin_z = (float) (AXIS_Z[i][0] > 0 ? lz : lz - n + 1);
    p->key = key;
    p->width = info.width;
    p->height = info.height;
    p->size = n;
    p->base = base;
    p->vertical = ARTMAP_PIXELS_PER_UNIT;
    return 1;
}

static void project_point(const art_projection *p, float x, float y, float z, float *u, float *v)
{
    int i = state.index;
    int n = p->size;
    float lx = x - p->origin_x, lz = z - p->origin_z;
    // the corner of the footprint at the top of the image
    float top_x = AXIS_X[i][1] > 0 ? 0.0f : (float) n;
    float top_z = AXIS_Z[i][1] > 0 ? 0.0f : (float) n;
    float sx = AXIS_X[i][0] * (lx - top_x) + AXIS_Z[i][0] * (lz - top_z);
    float sy = AXIS_X[i][1] * (lx - top_x) + AXIS_Z[i][1] * (lz - top_z);
    float kx = (float) p->width / (2.0f * n);
    *u = p->width * 0.5f + sx * kx;
    *v = (float) (p->height - 30 * n) + sy * 15.0f - (y - p->base) * p->vertical;
}

void artmap_project(const art_projection *p, vec3 point, vec3 normal, int mirror, float *u, float *v)
{
    float x = point.x, z = point.z;
    if (mirror) {
        float cx = p->origin_x + p->size * 0.5f;
        float cz = p->origin_z + p->size * 0.5f;
        if (normal.x * state.view.x < -0.01f) {
            x = 2 * cx - x;
        }
        if (normal.z * state.view.z < -0.01f) {
            z = 2 * cz - z;
        }
    }
    project_point(p, x, point.y, z, u, v);
}

// ---------------------------------------------------------------------------------------------
// Fitting a model to the image outline

#define MASK_SCALE 2
#define MIN_SCALE 0.6f
#define MAX_SCALE 2.2f

typedef struct {
    unsigned char *cells;
    int width;
    int height;
} mask;

static void fill_triangle(mask *m, const float *u, const float *v)
{
    float min_u = u[0], max_u = u[0], min_v = v[0], max_v = v[0];
    for (int k = 1; k < 3; k++) {
        if (u[k] < min_u) min_u = u[k];
        if (u[k] > max_u) max_u = u[k];
        if (v[k] < min_v) min_v = v[k];
        if (v[k] > max_v) max_v = v[k];
    }
    int x0 = (int) (min_u / MASK_SCALE), x1 = (int) (max_u / MASK_SCALE) + 1;
    int y0 = (int) (min_v / MASK_SCALE), y1 = (int) (max_v / MASK_SCALE) + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > m->width) x1 = m->width;
    if (y1 > m->height) y1 = m->height;
    float area = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
    if (area > -1e-4f && area < 1e-4f) {
        return;
    }
    for (int y = y0; y < y1; y++) {
        float py = (y + 0.5f) * MASK_SCALE;
        for (int x = x0; x < x1; x++) {
            float px = (x + 0.5f) * MASK_SCALE;
            float w0 = (u[1] - px) * (v[2] - py) - (u[2] - px) * (v[1] - py);
            float w1 = (u[2] - px) * (v[0] - py) - (u[0] - px) * (v[2] - py);
            float w2 = (u[0] - px) * (v[1] - py) - (u[1] - px) * (v[0] - py);
            if ((w0 >= 0 && w1 >= 0 && w2 >= 0) || (w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                m->cells[y * m->width + x] = 1;
            }
        }
    }
}

static float overlap(const mask *model, const mask *art)
{
    int both = 0, either = 0;
    for (int i = 0; i < model->width * model->height; i++) {
        both += model->cells[i] & art->cells[i];
        either += model->cells[i] | art->cells[i];
    }
    return either ? (float) both / either : 0;
}

int artmap_fit(const art_projection *p, const mesh *model, float dx, float dz, float pivot_x, float pivot_z,
    int allowed_turns, int *turns, float *height_scale)
{
    *turns = 0;
    *height_scale = 1;
    if (!model->count) {
        return 0;
    }
    texture3d_info info;
    const r3d_texture *tex = texture3d_get(p->key);
    if (!tex || !texture3d_info_get(p->key, &info)) {
        return 0;
    }
    mask art, shape;
    art.width = shape.width = (tex->width + MASK_SCALE - 1) / MASK_SCALE;
    art.height = shape.height = (tex->height + MASK_SCALE - 1) / MASK_SCALE;
    art.cells = calloc((size_t) art.width * art.height, 1);
    shape.cells = calloc((size_t) art.width * art.height, 1);
    float *a = malloc(sizeof(float) * model->count);
    float *b = malloc(sizeof(float) * model->count);
    float *us = malloc(sizeof(float) * model->count);
    if (!art.cells || !shape.cells || !a || !b || !us) {
        free(art.cells);
        free(shape.cells);
        free(a);
        free(b);
        free(us);
        return 0;
    }
    for (int y = 0; y < tex->height; y++) {
        for (int x = 0; x < tex->width; x++) {
            if (tex->pixels[y * tex->width + x] & 0xff000000) {
                art.cells[(y / MASK_SCALE) * art.width + x / MASK_SCALE] = 1;
            }
        }
    }
    float best_score = -1;
    for (int t = 0; t < 4; t++) {
        if (!(allowed_turns & (1 << t))) {
            continue;
        }
        // image coordinates without the height part (a), and per unit of height (b)
        float top_needed = (float) info.opaque_top;
        for (int i = 0; i < model->count; i++) {
            const r3d_vertex *s = &model->v[i];
            float x = s->x - pivot_x, z = s->z - pivot_z;
            float wx = x * COS_TURN[t] + z * SIN_TURN[t] + pivot_x + dx;
            float wz = -x * SIN_TURN[t] + z * COS_TURN[t] + pivot_z + dz;
            float u, v;
            project_point(p, wx, p->base, wz, &u, &v);
            us[i] = u;
            a[i] = v;
            b[i] = s->y > 0 ? s->y * p->vertical : 0;
        }
        // height scale that puts the model's highest point at the top of the art
        // within limits: some pictures leave out parts drawn separately (the warehouse roof)
        // or show more than the building (stacked goods)
        float lo = MIN_SCALE, hi = MAX_SCALE;
        for (int iter = 0; iter < 24; iter++) {
            float mid = (lo + hi) / 2;
            float top = 1e9f;
            for (int i = 0; i < model->count; i++) {
                float v = a[i] - b[i] * mid;
                if (v < top) {
                    top = v;
                }
            }
            if (top > top_needed) {
                lo = mid; // not tall enough yet
            } else {
                hi = mid;
            }
        }
        float base_scale = (lo + hi) / 2;
        if (info.opaque_top >= info.height - 30 * p->size - 2) {
            base_scale = 1; // a flat picture says nothing about the height
        }
        static const float TRY[3] = { 0.85f, 1.0f, 1.15f };
        for (int k = 0; k < 3; k++) {
            float scale = base_scale * TRY[k];
            if (scale < MIN_SCALE || scale > MAX_SCALE) {
                continue;
            }
            memset(shape.cells, 0, (size_t) shape.width * shape.height);
            for (int i = 0; i + 2 < model->count; i += 3) {
                float tu[3], tv[3];
                for (int c = 0; c < 3; c++) {
                    tu[c] = us[i + c];
                    tv[c] = a[i + c] - b[i + c] * scale;
                }
                fill_triangle(&shape, tu, tv);
            }
            // prefer turning as the game's random variety would not: small bonus for no turn
            float score = overlap(&shape, &art) + (t == 0 ? 0.002f : 0);
            if (score > best_score) {
                best_score = score;
                *turns = t;
                *height_scale = scale;
            }
        }
    }
    free(art.cells);
    free(shape.cells);
    free(a);
    free(b);
    free(us);
    return best_score >= 0;
}
