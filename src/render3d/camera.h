#ifndef RENDER3D_CAMERA_H
#define RENDER3D_CAMERA_H

/**
 * @file
 * Camera for the 3D view: an orbit camera around a point on the ground (any angle, tilt and
 * distance) and a street-level camera that walks through the city.
 */

#include "render3d/math3d.h"

typedef enum {
    CAMERA3D_ORBIT = 0,
    CAMERA3D_STREET = 1
} camera3d_mode;

typedef struct {
    camera3d_mode mode;
    // orbit
    float target_x;
    float target_z;
    float distance;
    float orbit_pitch;  // radians above the horizon, 0.15 .. 1.5
    // street
    float street_x;
    float street_z;
    float street_pitch; // radians, negative = looking down
    // shared
    float yaw;          // radians: direction the camera looks in, 0 = +x (east), pi/2 = +z (south)
} camera3d;

typedef struct {
    mat4 view;
    mat4 projection;
    vec3 eye;
    vec3 forward;
    vec3 focus;         // what the camera looks at
    float fov_y;        // of the whole picture
    // the part of the whole picture that is drawn: its middle (-1 to 1, y up) and its share of the size
    float part_x, part_y;
    float part_width, part_height;
    float far_distance;
    float fog_start;
} camera3d_frame;

#define CAMERA3D_MIN_DISTANCE 3.0f
#define CAMERA3D_MAX_DISTANCE 160.0f
#define CAMERA3D_MIN_PITCH 0.12f
#define CAMERA3D_MAX_PITCH 1.52f
#define CAMERA3D_EYE_HEIGHT 0.38f

void camera3d_init(camera3d *c, float target_x, float target_z, float yaw);

/** Computes the matrices for a viewport with the given aspect ratio (width / height) */
void camera3d_compute(const camera3d *c, float aspect, camera3d_frame *frame);

/** Keeps the values in range and the target on the map */
void camera3d_clamp(camera3d *c, int map_width, int map_height);

/** Moves the orbit target by a screen-relative amount (right, forward) in tiles */
void camera3d_pan(camera3d *c, float right, float forward);

/**
 * Walks in street view by (right, forward) tiles, sliding along blocked tiles.
 * is_walkable(x, y) tells which tiles can be entered.
 */
void camera3d_walk(camera3d *c, float right, float forward, int (*is_walkable)(int x, int y));

/** Switches between orbit and street view, keeping the same place in the city */
void camera3d_set_mode(camera3d *c, camera3d_mode mode);

/** Vertical field of view of the orbit camera in radians (0 = the normal one), for tests */
void camera3d_set_orbit_fov(float radians);

/**
 * Draws only a part of the picture: from (x, y), of the given size, all as shares of the whole (0 to 1, y
 * down). The parts of a picture fit together without a seam. (0, 0, 1, 1) = the whole picture again.
 */
void camera3d_set_part(float x, float y, float width, float height);

/** Direction of a ray through a screen point (sx, sy in -1..1, y up) */
vec3 camera3d_ray(const camera3d_frame *frame, float aspect, float sx, float sy);

#endif // RENDER3D_CAMERA_H
