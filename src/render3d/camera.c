#include "camera.h"

#include "render3d/scene.h"

static float orbit_fov;
static struct {
    float x, y, width, height;
} part = { 0, 0, 1, 1 };

void camera3d_set_orbit_fov(float radians)
{
    orbit_fov = radians;
}

void camera3d_set_part(float x, float y, float width, float height)
{
    part.x = x;
    part.y = y;
    part.width = width;
    part.height = height;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

void camera3d_init(camera3d *c, float target_x, float target_z, float yaw)
{
    c->mode = CAMERA3D_ORBIT;
    c->target_x = target_x;
    c->target_z = target_z;
    c->distance = 22.0f;
    c->orbit_pitch = 0.62f;
    c->street_x = target_x;
    c->street_z = target_z;
    c->street_pitch = -0.08f;
    c->yaw = yaw;
}

static vec3 look_direction(float yaw, float pitch)
{
    return v3(cosf(yaw) * cosf(pitch), sinf(pitch), sinf(yaw) * cosf(pitch));
}

void camera3d_compute(const camera3d *c, float aspect, camera3d_frame *frame)
{
    vec3 eye, target;
    float z_near, z_far;
    if (c->mode == CAMERA3D_STREET) {
        float ground = scene3d_ground_height(c->street_x, c->street_z);
        eye = v3(c->street_x, ground + CAMERA3D_EYE_HEIGHT, c->street_z);
        frame->forward = look_direction(c->yaw, c->street_pitch);
        target = v3_add(eye, frame->forward);
        z_near = 0.03f;
        z_far = 70.0f;
        frame->fov_y = (float) (68.0 * M_PI / 180.0);
        frame->fog_start = 22.0f;
    } else {
        // the whole map is looked at as a plate, whatever stands in its middle
        float ground = scene3d_photo() & SCENE3D_PHOTO_MAP_ONLY ? 0 : scene3d_ground_height(c->target_x, c->target_z);
        target = v3(c->target_x, ground, c->target_z);
        frame->forward = look_direction(c->yaw, -c->orbit_pitch);
        eye = v3_sub(target, v3_scale(frame->forward, c->distance));
        // never below the ground
        float eye_ground = scene3d_ground_height(eye.x, eye.z) + 0.3f;
        if (eye.y < eye_ground) {
            eye.y = eye_ground;
        }
        z_near = clampf(c->distance * 0.03f, 0.05f, 2.0f);
        z_far = c->distance * 3.2f + 50.0f;
        frame->fov_y = orbit_fov > 0 ? orbit_fov : (float) (50.0 * M_PI / 180.0);
        frame->fog_start = c->distance * 1.4f + 15.0f;
        if (orbit_fov > 0) {
            z_near = c->distance * 0.5f; // looked at from far away: all of the depth for what is seen
        }
    }
    frame->eye = eye;
    frame->focus = target;
    frame->far_distance = z_far;
    frame->view = m4_look_at(eye, target, v3(0, 1, 0));
    aspect = aspect > 0.01f ? aspect : 1.0f;
    frame->projection = m4_perspective(frame->fov_y, aspect * part.height / part.width, z_near, z_far);
    // move the middle of the part to the middle of the view, and enlarge it to fill the view
    frame->part_x = 2 * part.x + part.width - 1;
    frame->part_y = 1 - 2 * part.y - part.height;
    frame->part_width = part.width;
    frame->part_height = part.height;
    frame->projection.m[0] /= part.width;
    frame->projection.m[5] /= part.height;
    frame->projection.m[8] = frame->part_x / part.width;
    frame->projection.m[9] = frame->part_y / part.height;
}

void camera3d_clamp(camera3d *c, int map_width, int map_height)
{
    c->distance = clampf(c->distance, CAMERA3D_MIN_DISTANCE, CAMERA3D_MAX_DISTANCE);
    c->orbit_pitch = clampf(c->orbit_pitch, CAMERA3D_MIN_PITCH, CAMERA3D_MAX_PITCH);
    c->street_pitch = clampf(c->street_pitch, -1.3f, 1.2f);
    if (map_width > 0 && map_height > 0) {
        c->target_x = clampf(c->target_x, 0, (float) map_width);
        c->target_z = clampf(c->target_z, 0, (float) map_height);
        c->street_x = clampf(c->street_x, 0.2f, map_width - 0.2f);
        c->street_z = clampf(c->street_z, 0.2f, map_height - 0.2f);
    }
    while (c->yaw > (float) M_PI) {
        c->yaw -= (float) (2 * M_PI);
    }
    while (c->yaw < (float) -M_PI) {
        c->yaw += (float) (2 * M_PI);
    }
}

void camera3d_pan(camera3d *c, float right, float forward)
{
    float fx = cosf(c->yaw), fz = sinf(c->yaw);
    // right of the look direction (y up, x east, z south)
    float rx = -fz, rz = fx;
    c->target_x += rx * right + fx * forward;
    c->target_z += rz * right + fz * forward;
}

static int can_stand(float x, float z, int (*is_walkable)(int x, int y))
{
    const float r = 0.12f;
    for (int i = 0; i < 4; i++) {
        float px = x + ((i & 1) ? r : -r);
        float pz = z + ((i & 2) ? r : -r);
        if (!is_walkable((int) floorf(px), (int) floorf(pz))) {
            return 0;
        }
    }
    return 1;
}

void camera3d_walk(camera3d *c, float right, float forward, int (*is_walkable)(int x, int y))
{
    float fx = cosf(c->yaw), fz = sinf(c->yaw);
    float rx = -fz, rz = fx;
    float dx = rx * right + fx * forward;
    float dz = rz * right + fz * forward;
    if (!is_walkable || !can_stand(c->street_x, c->street_z, is_walkable)) {
        // stuck inside something (e.g. a building was just placed here): walk freely out of it
        c->street_x += dx;
        c->street_z += dz;
        return;
    }
    if (can_stand(c->street_x + dx, c->street_z + dz, is_walkable)) {
        c->street_x += dx;
        c->street_z += dz;
    } else if (can_stand(c->street_x + dx, c->street_z, is_walkable)) {
        c->street_x += dx;
    } else if (can_stand(c->street_x, c->street_z + dz, is_walkable)) {
        c->street_z += dz;
    }
}

void camera3d_set_mode(camera3d *c, camera3d_mode mode)
{
    if (mode == c->mode) {
        return;
    }
    if (mode == CAMERA3D_STREET) {
        c->street_x = c->target_x;
        c->street_z = c->target_z;
        c->street_pitch = -0.08f;
    } else {
        c->target_x = c->street_x;
        c->target_z = c->street_z;
        if (c->distance > 25) {
            c->distance = 14;
        }
    }
    c->mode = mode;
}

vec3 camera3d_ray(const camera3d_frame *frame, float aspect, float sx, float sy)
{
    vec3 f = frame->forward;
    vec3 right = v3_normalize(v3_cross(f, v3(0, 1, 0)));
    vec3 up = v3_cross(right, f);
    float t = tanf(frame->fov_y / 2);
    vec3 d = v3_add(f, v3_add(v3_scale(right, sx * t * aspect), v3_scale(up, sy * t)));
    return v3_normalize(d);
}
