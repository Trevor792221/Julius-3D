#ifndef RENDER3D_MATH3D_H
#define RENDER3D_MATH3D_H

/**
 * @file
 * Small vector / matrix helpers for the 3D view.
 *
 * World coordinates: x = map x (east), z = map y (south), y = up. One unit is one tile.
 */

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// The library's versions are calls, for numbers that are not a number. There are none here
static inline float smaller_of(float a, float b)
{
    return a < b ? a : b;
}

static inline float larger_of(float a, float b)
{
    return a > b ? a : b;
}

#undef fminf
#undef fmaxf
#define fminf(a, b) smaller_of(a, b)
#define fmaxf(a, b) larger_of(a, b)

typedef struct {
    float x, y, z;
} vec3;

/** Column-major 4x4 matrix, m[column * 4 + row] */
typedef struct {
    float m[16];
} mat4;

static inline vec3 v3(float x, float y, float z)
{
    vec3 v = {x, y, z};
    return v;
}

static inline vec3 v3_add(vec3 a, vec3 b)
{
    return v3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline vec3 v3_sub(vec3 a, vec3 b)
{
    return v3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline vec3 v3_scale(vec3 a, float s)
{
    return v3(a.x * s, a.y * s, a.z * s);
}

static inline float v3_dot(vec3 a, vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline vec3 v3_cross(vec3 a, vec3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static inline float v3_length(vec3 a)
{
    return sqrtf(v3_dot(a, a));
}

static inline vec3 v3_normalize(vec3 a)
{
    float len = v3_length(a);
    if (len < 1e-9f) {
        return v3(0, 1, 0);
    }
    return v3_scale(a, 1.0f / len);
}

static inline vec3 v3_lerp(vec3 a, vec3 b, float t)
{
    return v3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
}

static inline mat4 m4_identity(void)
{
    mat4 r = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    return r;
}

static inline mat4 m4_mul(const mat4 *a, const mat4 *b)
{
    mat4 r;
    for (int c = 0; c < 4; c++) {
        for (int row = 0; row < 4; row++) {
            r.m[c * 4 + row] =
                a->m[0 * 4 + row] * b->m[c * 4 + 0] +
                a->m[1 * 4 + row] * b->m[c * 4 + 1] +
                a->m[2 * 4 + row] * b->m[c * 4 + 2] +
                a->m[3 * 4 + row] * b->m[c * 4 + 3];
        }
    }
    return r;
}

static inline mat4 m4_perspective(float fov_y_radians, float aspect, float z_near, float z_far)
{
    float f = 1.0f / tanf(fov_y_radians / 2.0f);
    mat4 r = {{0}};
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (z_far + z_near) / (z_near - z_far);
    r.m[11] = -1.0f;
    r.m[14] = 2.0f * z_far * z_near / (z_near - z_far);
    return r;
}

static inline mat4 m4_look_at(vec3 eye, vec3 target, vec3 up)
{
    vec3 f = v3_normalize(v3_sub(target, eye));
    vec3 s = v3_normalize(v3_cross(f, up));
    vec3 u = v3_cross(s, f);
    mat4 r = m4_identity();
    r.m[0] = s.x;
    r.m[4] = s.y;
    r.m[8] = s.z;
    r.m[1] = u.x;
    r.m[5] = u.y;
    r.m[9] = u.z;
    r.m[2] = -f.x;
    r.m[6] = -f.y;
    r.m[10] = -f.z;
    r.m[12] = -v3_dot(s, eye);
    r.m[13] = -v3_dot(u, eye);
    r.m[14] = v3_dot(f, eye);
    return r;
}

#endif // RENDER3D_MATH3D_H
