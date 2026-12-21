// Theaters, amphitheaters, colosseum, hippodrome and the schools of performers

#include "models_internal.h"

static void ring_segment(mesh *m, float cx, float cz, float rx_in, float rz_in, float rx_out, float rz_out,
    float a0, float a1, float y_in, float y_out, color_t color)
{
    vec3 p0 = v3(cx + rx_in * cosf(a0), y_in, cz + rz_in * sinf(a0));
    vec3 p1 = v3(cx + rx_in * cosf(a1), y_in, cz + rz_in * sinf(a1));
    vec3 p2 = v3(cx + rx_out * cosf(a1), y_out, cz + rz_out * sinf(a1));
    vec3 p3 = v3(cx + rx_out * cosf(a0), y_out, cz + rz_out * sinf(a0));
    // seating slopes face up and towards the middle
    vec3 n = v3_cross(v3_sub(p1, p0), v3_sub(p2, p0));
    if (n.y < 0) {
        mesh_quad(m, p0, p3, p2, p1, color);
    } else {
        mesh_quad(m, p0, p1, p2, p3, color);
    }
}

static void arena(mesh *m, float cx, float cz, float rx, float rz, float height, float a_start, float a_end,
    int segments, color_t outer, color_t seats, int arches)
{
    float inner_x = rx * 0.55f, inner_z = rz * 0.55f;
    vec3 inside = v3(cx, 0, cz);
    for (int i = 0; i < segments; i++) {
        float a0 = a_start + (a_end - a_start) * i / segments;
        float a1 = a_start + (a_end - a_start) * (i + 1) / segments;
        // seats: three tiers
        for (int t = 0; t < 3; t++) {
            float f0 = t / 3.0f, f1 = (t + 1) / 3.0f;
            ring_segment(m, cx, cz,
                inner_x + (rx - inner_x) * f0, inner_z + (rz - inner_z) * f0,
                inner_x + (rx - inner_x) * f1, inner_z + (rz - inner_z) * f1,
                a0, a1, 0.08f + height * 0.85f * f0, 0.08f + height * 0.85f * f1,
                color_scale(seats, 0.9f + 0.1f * t));
        }
        // outer wall
        vec3 p0 = v3(cx + rx * cosf(a0), 0, cz + rz * sinf(a0));
        vec3 p1 = v3(cx + rx * cosf(a1), 0, cz + rz * sinf(a1));
        vec3 p2 = v3(p1.x, height, p1.z);
        vec3 p3 = v3(p0.x, height, p0.z);
        mesh_quad_out(m, p0, p1, p2, p3, inside, outer);
        if (arches) {
            float am = (a0 + a1) / 2;
            float ax = cx + (rx + 0.005f) * cosf(am), az = cz + (rz + 0.005f) * sinf(am);
            float tx = -sinf(am) * 0.06f, tz = cosf(am) * 0.06f;
            for (int level = 0; level < arches; level++) {
                float y0 = 0.05f + level * height / arches;
                float y1 = y0 + height / arches * 0.6f;
                mesh_quad_out(m, v3(ax - tx, y0, az - tz), v3(ax + tx, y0, az + tz),
                    v3(ax + tx, y1, az + tz), v3(ax - tx, y1, az - tz), inside, WINDOW);
            }
        }
    }
    // inner wall around the arena floor
    for (int i = 0; i < segments; i++) {
        float a0 = a_start + (a_end - a_start) * i / segments;
        float a1 = a_start + (a_end - a_start) * (i + 1) / segments;
        vec3 p0 = v3(cx + inner_x * cosf(a0), 0, cz + inner_z * sinf(a0));
        vec3 p1 = v3(cx + inner_x * cosf(a1), 0, cz + inner_z * sinf(a1));
        vec3 outside = v3(cx + rx * 2 * cosf((a0 + a1) / 2), 0.04f, cz + rz * 2 * sinf((a0 + a1) / 2));
        mesh_quad_out(m, p0, p1, v3(p1.x, 0.08f, p1.z), v3(p0.x, 0.08f, p0.z), outside, outer);
    }
}

static void theater(mesh *m)
{
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.01f, SANDSTONE);
    arena(m, 1.0f, 1.25f, 0.9f, 1.15f, 0.5f, (float) M_PI, (float) (2 * M_PI), 8, SANDSTONE, MARBLE_SHADE, 0);
    // stage building
    mesh_box(m, 0.15f, 0, 1.25f, 1.85f, 0.55f, 1.55f, PLASTER, TERRACOTTA);
    mesh_columns(m, 0.25f, 1.2f, 1.75f, 1.2f, 6, 0.025f, 0, 0.45f, MARBLE);
}

static void amphitheater(mesh *m)
{
    mesh_flat(m, 0.6f, 0.75f, 2.4f, 2.25f, 0.01f, SAND);
    arena(m, 1.5f, 1.5f, 1.42f, 1.42f, 0.6f, 0, (float) (2 * M_PI), 14, SANDSTONE, MARBLE_SHADE, 1);
}

static void colosseum(mesh *m)
{
    mesh_flat(m, 1.2f, 1.6f, 3.8f, 3.4f, 0.01f, SAND);
    arena(m, 2.5f, 2.5f, 2.42f, 2.2f, 1.35f, 0, (float) (2 * M_PI), 20, 0xd6c8a8, MARBLE_SHADE, 3);
    for (int i = 0; i < 4; i++) {
        float a = (float) (M_PI / 4 + M_PI / 2 * i);
        banner(m, 2.5f + 2.3f * cosf(a), 2.5f + 2.1f * sinf(a), 1.35f, 0.3f, RED_CLOTH);
    }
}

static void hippodrome(mesh *m, const building *b)
{
    int first = b->prev_part_building_id == 0;
    int last = b->next_part_building_id == 0;
    // track along x
    mesh_flat(m, 0, 0.9f, 5, 4.1f, 0.01f, SAND);
    // stands on both long sides
    for (int side = 0; side < 2; side++) {
        float z0 = side ? 4.1f : 0.05f;
        float z1 = side ? 4.95f : 0.9f;
        int seats_toward_plus_z = side == 0;
        for (int t = 0; t < 3; t++) {
            float y = 0.1f + 0.15f * t;
            float zi = seats_toward_plus_z ? z1 - 0.28f * t : z0 + 0.28f * t;
            float zo = seats_toward_plus_z ? z0 : z1;
            mesh_box(m, 0, 0, seats_toward_plus_z ? zo : zi, 5, y, seats_toward_plus_z ? zi : zo,
                STONE, color_scale(MARBLE_SHADE, 0.92f + 0.04f * t));
        }
        mesh_box(m, 0, 0, side ? 4.85f : 0.05f, 5, 0.65f, side ? 4.95f : 0.15f, SANDSTONE, SANDSTONE);
    }
    // spina in the middle
    float sx0 = first ? 1.2f : 0, sx1 = last ? 3.8f : 5;
    mesh_box(m, sx0, 0, 2.35f, sx1, 0.12f, 2.65f, MARBLE_SHADE, MARBLE);
    if (!first && !last) {
        // obelisk
        mesh_box_c(m, 2.5f, 2.5f, 0.08f, 0.08f, 0.12f, 1.2f, 0xc8b48a, 0xc8b48a);
        mesh_pyramid(m, 2.42f, 2.42f, 2.58f, 2.58f, 1.2f, 0.12f, GOLD);
    } else {
        // turning posts
        float x = first ? 1.2f : 3.8f;
        mesh_cone(m, x, 2.5f, 0.12f, 0.12f, 0.6f, 6, BRONZE);
        // curved end stands
        float xe0 = first ? 0.05f : 4.6f, xe1 = first ? 0.4f : 4.95f;
        mesh_box(m, xe0, 0, 0.9f, xe1, 0.45f, 4.1f, STONE, MARBLE_SHADE);
    }
}

static void lion_house(mesh *m)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.012f, SAND);
    house_block(m, 0.1f, 0.1f, 1.4f, 1.4f, 0, 0.4f, SANDSTONE, TERRACOTTA, ROOF_GABLE_X, 0.2f);
    // cages
    for (int c = 0; c < 2; c++) {
        float x0 = 1.6f, z0 = 0.2f + c * 1.3f;
        mesh_box(m, x0, 0, z0, x0 + 1.2f, 0.05f, z0 + 1.1f, STONE, STONE);
        for (int i = 0; i <= 6; i++) {
            float x = x0 + 1.2f * i / 6;
            mesh_box_c(m, x, z0 + 1.1f, 0.015f, 0.015f, 0.05f, 0.45f, IRON, IRON);
        }
        mesh_box(m, x0, 0.45f, z0, x0 + 1.2f, 0.5f, z0 + 1.1f, WOOD, WOOD);
        mesh_blob(m, x0 + 0.6f, 0.15f, z0 + 0.55f, 0.18f, 0.1f, 0.08f, 0xc89a50);
    }
}

static void gladiator_school(mesh *m)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.012f, DIRT);
    house_block(m, 0.1f, 0.1f, 2.9f, 1.0f, 0, 0.45f, SANDSTONE, TERRACOTTA, ROOF_GABLE_X, 0.22f);
    add_windows(m, 0.1f, 0.1f, 2.9f, 1.0f, 0, 1, 0.45f, 0.4f);
    mesh_cylinder(m, 1.5f, 2.0f, 0.75f, 0, 0.1f, 12, WOOD, SAND);
    for (int i = 0; i < 3; i++) {
        mesh_box_c(m, 0.8f + 0.7f * i, 2.0f, 0.03f, 0.03f, 0.1f, 0.35f, WOOD_DARK, WOOD_DARK);
    }
}

static void actor_colony(mesh *m)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.012f, PAVING);
    house_block(m, 0.1f, 0.1f, 1.8f, 2.9f, 0, 0.5f, PLASTER, TERRACOTTA, ROOF_GABLE_Z, 0.25f);
    add_windows(m, 0.1f, 0.1f, 1.8f, 2.9f, 0, 1, 0.5f, 0.4f);
    mesh_box(m, 2.0f, 0, 0.4f, 2.9f, 0.2f, 2.6f, WOOD, WOOD);
    mesh_gable_roof(m, 1.95f, 0.35f, 2.95f, 2.65f, 0.55f, 0.15f, 1, 0xb03a2e, CANVAS);
    mesh_columns(m, 2.0f, 0.4f, 2.0f, 2.6f, 4, 0.02f, 0.2f, 0.55f, WOOD_DARK);
}

static void chariot_maker(mesh *m)
{
    workshop_building(m, 3, PLASTER_WARM, TERRACOTTA, 1);
    // a chariot in the yard
    mesh_box(m, 2.05f, 0.08f, 1.2f, 2.5f, 0.25f, 1.6f, 0xa83232, WOOD);
    mesh_cylinder(m, 2.25f, 1.15f, 0.12f, 0.0f, 0.02f, 8, WOOD_DARK, WOOD_DARK);
    mesh_cylinder(m, 2.25f, 1.65f, 0.12f, 0.0f, 0.02f, 8, WOOD_DARK, WOOD_DARK);
}

int models_entertainment(mesh *out, const building *b)
{
    switch (b->type) {
        case BUILDING_AMPHITHEATER: amphitheater(out); return 2;
        case BUILDING_THEATER: theater(out); return 2;
        case BUILDING_HIPPODROME: hippodrome(out, b); return 1;
        case BUILDING_COLOSSEUM: colosseum(out); return 2;
        case BUILDING_GLADIATOR_SCHOOL: gladiator_school(out); return 2;
        case BUILDING_LION_HOUSE: lion_house(out); return 2;
        case BUILDING_ACTOR_COLONY: actor_colony(out); return 2;
        case BUILDING_CHARIOT_MAKER: chariot_maker(out); return 2;
        default:
            return -1;
    }
}
