#ifndef RENDER3D_MESH_H
#define RENDER3D_MESH_H

/**
 * @file
 * Triangle meshes and a small library of shapes to build the 3D models from.
 *
 * Model meshes keep the unlit base colour of each vertex and the normal of each triangle, so
 * they can be lit after being turned (mesh_emit). Faces are wound counter-clockwise seen from
 * the outside; the shape helpers take care of that.
 */

#include "graphics/color.h"
#include "render3d/math3d.h"
#include "render3d/raster.h"

/** Triangle flags */
enum {
    MESH_DETAIL = 1  // small detail: left out far from the camera
};

typedef struct {
    r3d_vertex *v;          // 3 per triangle
    vec3 *normals;          // 1 per triangle: the face's normal
    vec3 *vertex_normals;   // 1 per vertex: the normal used for shading (smooth on curved shapes)
    unsigned char *flags;   // 1 per triangle: MESH_* flags
    int count;              // number of vertices
    int capacity;
    int double_sided;
    int detail;             // flags given to new triangles (see mesh_set_detail)
} mesh;

void mesh_init(mesh *m);
void mesh_clear(mesh *m);
void mesh_free(mesh *m);

/**
 * Marks the triangles added from now on as small detail (1) or not (0). Detail is left out far
 * from the camera, so use it for things that are hard to see from afar: window frames, props,
 * ornaments. Returns the previous setting.
 */
int mesh_set_detail(mesh *m, int detail);

/** Triangle in the given (counter-clockwise, outward) order */
void mesh_tri(mesh *m, vec3 a, vec3 b, vec3 c, color_t color);
/** Triangle with a colour per vertex */
void mesh_tri3(mesh *m, vec3 a, vec3 b, vec3 c, color_t ca, color_t cb, color_t cc);
/** Triangle with a shading normal per vertex, for smooth curved surfaces */
void mesh_tri_smooth(mesh *m, vec3 a, vec3 b, vec3 c, vec3 na, vec3 nb, vec3 nc, color_t color);
/** Quad with a shading normal per vertex */
void mesh_quad_smooth(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, vec3 na, vec3 nb, vec3 nc, vec3 nd,
    color_t color);
/** Quad a-b-c-d, counter-clockwise seen from outside */
void mesh_quad(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, color_t color);
/** Quad that is turned to face away from the point `inside` */
void mesh_quad_out(mesh *m, vec3 a, vec3 b, vec3 c, vec3 d, vec3 inside, color_t color);
void mesh_tri_out(mesh *m, vec3 a, vec3 b, vec3 c, vec3 inside, color_t color);
/** Horizontal quad facing up */
void mesh_flat(mesh *m, float x0, float z0, float x1, float z1, float y, color_t color);

/** Box; it has a bottom face only where one can look at it from below, above the ground */
void mesh_box(mesh *m, float x0, float y0, float z0, float x1, float y1, float z1, color_t side, color_t top);
/** Box centered on (cx, cz) */
void mesh_box_c(mesh *m, float cx, float cz, float half_x, float half_z, float y0, float y1,
    color_t side, color_t top);

/**
 * Gable roof over the rectangle, ridge along x (axis 0) or along z (axis 1).
 * Walls of the triangular ends get gable_color.
 */
void mesh_gable_roof(mesh *m, float x0, float z0, float x1, float z1, float y, float height, int axis,
    color_t roof, color_t gable);
/** Pyramid / hip roof over the rectangle */
void mesh_pyramid(mesh *m, float x0, float z0, float x1, float z1, float y, float height, color_t color);
void mesh_cylinder(mesh *m, float cx, float cz, float radius, float y0, float y1, int segments,
    color_t side, color_t top);
void mesh_cone(mesh *m, float cx, float cz, float radius, float y0, float y1, int segments, color_t color);
void mesh_dome(mesh *m, float cx, float cz, float radius, float y, float height, int segments, color_t color);
/** Low-poly ellipsoid, used for tree crowns, bushes, heads and animals */
void mesh_blob(mesh *m, float cx, float cy, float cz, float rx, float ry, float rz, color_t color);
/** Row of columns from (x0, z0) to (x1, z1) */
void mesh_columns(mesh *m, float x0, float z0, float x1, float z1, int count, float radius,
    float y0, float y1, color_t color);
/** Steps: a stack of thin boxes getting smaller towards the top */
void mesh_steps(mesh *m, float x0, float z0, float x1, float z1, float y, int steps, float step_height,
    float inset, color_t color);

/**
 * Appends `src` to `dst`, turned by quarter_turns * 90 degrees around (pivot_x, pivot_z), then
 * moved by (dx, dy, dz). Colours are lit with the sun, so dst gets final colours.
 */
void mesh_emit(mesh *dst, const mesh *src, float dx, float dy, float dz, int quarter_turns,
    float pivot_x, float pivot_z);

/** Turns the triangles from first_vertex on by quarter turns round (pivot_x, pivot_z), as mesh_emit does */
void mesh_turn(mesh *m, int first_vertex, int quarter_turns, float pivot_x, float pivot_z);

/** Turns the triangles from first_vertex on by `angle` radians (+z towards +x) round (px, pz) */
void mesh_rotate(mesh *m, int first_vertex, float angle, float px, float pz);

/** Appends src to dst moved by (dx, dy, dz), without lighting (for combining model parts) */
void mesh_append(mesh *dst, const mesh *src, float dx, float dy, float dz);

/** Same as mesh_emit for an arbitrary turn (radians) around the origin of src */
void mesh_emit_yaw(mesh *dst, const mesh *src, float dx, float dy, float dz, float yaw);

/** Brightness the sun gives a face with the given normal (about 0.5 to 1.1) */
float mesh_light_factor(vec3 normal);

/** The share of mesh_light_factor() that comes straight from the sun (what a shadow takes away) */
float mesh_direct_light(vec3 normal);

/** Direction towards the sun */
vec3 mesh_sun_direction(void);

/** Lit colour of a face with the given normal */
color_t mesh_light(color_t color, vec3 normal);

/** Colour helpers */
color_t color_mix(color_t a, color_t b, float t);
color_t color_scale(color_t c, float f);
/** Small deterministic variation of a colour, by a seed */
color_t color_vary(color_t c, unsigned int seed, float amount);

#endif // RENDER3D_MESH_H
