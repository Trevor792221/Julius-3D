#ifndef RENDER3D_RASTER_H
#define RENDER3D_RASTER_H

/**
 * @file
 * Software triangle rasterizer with a depth buffer. Draws into any 32-bit pixel buffer,
 * so the 3D view can be drawn straight into the game's own screen canvas.
 */

#include "graphics/color.h"
#include "render3d/math3d.h"

typedef struct {
    float x, y, z;
    color_t color; // already lit
} r3d_vertex;

/**
 * A texture: pixels with ALPHA_OPAQUE set are opaque, pixels with alpha 0 are transparent.
 * Normal textures are sampled with clamping (game images). Tint textures repeat, need power of
 * two sizes and multiply the vertex colour by their brightness (128 = unchanged): they add
 * detail (bricks, roof tiles, grass...) to a surface of any colour.
 */
typedef struct r3d_texture {
    color_t *pixels;
    int width;
    int height;
    int tint;           // 0 = picture, 1 = brightness pattern, 2 = pattern that also shifts the hue
    int gaps;           // a pattern with gaps: not drawn where its alpha is under 128
    float zoom;         // a finer pattern: this many pixels to a texel coordinate (0 = 1)
    int ripples;        // it is water: its small copy seen from near is laid over it, not multiplied with it
    int smaller;        // versions that follow in pixels, each half as large, for surfaces seen from far
    // HD versions of a picture (0 if not made): hd is hd_scale times as big, hd_half twice as big
    const color_t *hd;
    const color_t *hd_half;
    int hd_scale;
    const struct r3d_texture *cover; // for a picture of open land: the pattern whose light and dark it gets seen from near
    int hd_wanted;   // set when the picture was drawn magnified enough for an HD version to show
} r3d_texture;

typedef enum {
    R3D_TEXTURE_FALLBACK = 0,   // transparent texels show the vertex colour
    R3D_TEXTURE_ALPHA_TEST = 1  // transparent texels are not drawn (sprites)
} r3d_texture_mode;

typedef struct {
    float x, y, z;
    float u, v;      // texel coordinates
    color_t color;   // lit colour where the texture is transparent, or the colour to tint
    float light;     // brightness of the texels, 1 = as drawn in the image
    unsigned int shade; // for the shadow map: r3d_shade(), 0 = no shadows
} r3d_tvertex;

/**
 * Packs what the shadow map needs of a vertex: the share of its light that comes straight from
 * the sun (0..1) and how far to move along its normal to look up the map (avoids self shadows).
 */
static inline unsigned int r3d_shade(float direct, float nx, float ny, float nz)
{
    int d = (int) (direct * 255.0f + 0.5f);
    int x = (int) (nx * 127.0f), y = (int) (ny * 127.0f), z = (int) (nz * 127.0f);
    d = d < 1 ? 1 : (d > 255 ? 255 : d);
    return (unsigned int) d | ((unsigned int) (x & 0xff) << 8) | ((unsigned int) (y & 0xff) << 16) |
        ((unsigned int) (z & 0xff) << 24);
}

typedef struct {
    int triangles_submitted;
    int triangles_drawn;
} r3d_stats;

/**
 * Starts a frame. Pixels are written to pixels[y * stride + x] for x in [x, x + width) and
 * y in [y, y + height). The depth buffer is cleared, the colour buffer is not.
 */
void r3d_begin(color_t *pixels, int stride, int x, int y, int width, int height);

/** Sets the camera: view and projection matrices, and the eye position (for fog). */
void r3d_set_camera(const mat4 *view, const mat4 *projection, vec3 eye);

/** Linear fog towards fog_color between start and end distance from the eye. end <= 0 disables fog. */
void r3d_set_fog(color_t fog_color, float start, float end);

/** Whether the next triangles are water, that shows the sky (the colour of the fog) where it is seen from low */
void r3d_set_reflection(int on);

/** The next triangles are drawn `scale` times as large, round their own origin (1 = as they are) */
void r3d_set_scale(float scale);

/**
 * Draws a list of triangles (3 vertices each), offset by (dx, dy, dz) and turned around the
 * vertical axis by yaw radians (applied before the offset).
 * Triangles facing away from the camera are skipped unless double_sided is set.
 */
void r3d_draw(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, float yaw,
    int double_sided);

/**
 * Like r3d_draw, but every vertex colour is multiplied by tint (0xRRGGBB, 0xffffff = unchanged).
 */
void r3d_draw_tinted(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, float yaw,
    int double_sided, color_t tint);

/** Like r3d_draw for textured vertices */
void r3d_draw_textured(const r3d_tvertex *vertices, int vertex_count, const r3d_texture *texture,
    r3d_texture_mode mode, float dx, float dy, float dz, float yaw, int double_sided);

/** Draws a straight line in world space on top of everything already drawn (no depth test). */
void r3d_draw_line(vec3 a, vec3 b, color_t color);

/**
 * Draws see-through triangles of one colour each (times the tint) over what is drawn
 * (opacity 1-255), behind anything nearer, without hiding what comes later or being picked:
 * for highlights on the ground and ghosts of buildings about to be placed
 */
void r3d_draw_glass(const r3d_vertex *vertices, int vertex_count, float dx, float dy, float dz, int double_sided,
    color_t tint, int opacity);

/** Projects a world point to screen. Returns 0 if it is behind the camera. */
int r3d_project(vec3 p, float *screen_x, float *screen_y);

/**
 * Depth of the last drawn frame at a point of the viewport, given as fractions (0..1) of its
 * width and height. Returns 1/w (w = distance along the view direction), or 0 if nothing was
 * drawn there.
 */
float r3d_depth_at(float u, float v);

/**
 * From here on several threads share the drawing: triangles wait until there are enough of them, or until
 * r3d_share_end() (the end of the frame). The picture is the same as without.
 */
void r3d_share_start(void);
void r3d_share_end(void);

/** Draws what is waiting now: before anything it is drawn from or into is changed, freed or read */
void r3d_share_flush(void);

/** Whether the vertices (and their light) given next stay as they are until the end of the frame: they are not copied */
void r3d_vertices_stay(int stay);

/** Returns 1 if the axis-aligned box may be visible (frustum test). */
int r3d_box_visible(vec3 min, vec3 max);

/**
 * Sun shadows and ambient occlusion for textured triangles whose vertices have a shade.
 * `map` holds width x height cells of `cells_per_unit` per world unit, starting at world (0, 0),
 * two floats each: the height below which a point is in the sun's shadow, and the height of
 * the nearby surroundings (for ambient occlusion). Null switches shadows off.
 * `tile_max` holds, for each whole world unit (tile), the highest of both over its cells and
 * their neighbours: what is higher than these needs no lookups.
 */
void r3d_set_shadow_map(const float *map, int width, int height, float cells_per_unit, const float *tile_max);

/** Whether the next textured triangles use the shadow map */
void r3d_use_shadows(int use);

/**
 * Fine grain for pictures seen from very near (128 x 128 brightness values, 128 = unchanged),
 * or null for none. Patterns have their own detail and get none.
 */
void r3d_set_detail_map(const unsigned char *map);

/** Light factor 0..1 the shadow map gives a vertex with this shade (r3d_shade) */
float r3d_shadow_at(float x, float y, float z, unsigned int shade);

/**
 * Light factors (255 = fully lit) for each vertex of the next r3d_draw_textured() call only,
 * e.g. shadows looked up once with r3d_shadow_at(). Cheaper than the shadow map for far things.
 */
void r3d_set_vertex_light(const unsigned char *light);

const r3d_stats *r3d_get_stats(void);

/** Pixel marks for r3d_set_emissive: the top byte of the colour */
#define R3D_ALPHA_WINDOW 0xfe000000
#define R3D_ALPHA_FLAME 0xfd000000

/**
 * Marks the pixels of the triangles drawn next as giving their own light (for night):
 * 0 = not, 1 = a lit window or doorway, 2 = a flame. They keep their colour; only the top byte changes.
 */
void r3d_set_emissive(int kind);

/** The depth buffer of the frame (1 / distance along the view, 0 = nothing drawn), width x height */
const float *r3d_depth_buffer(void);

/** Releases the depth buffer */
void r3d_free(void);

#endif // RENDER3D_RASTER_H
