// Helpers shared by the model files

#include "models_internal.h"

unsigned int hash(unsigned int x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

float rnd(unsigned int seed, int n)
{
    return (hash(seed * 31u + (unsigned int) n * 7919u) & 0xffff) / 65535.0f;
}

color_t resource_color(int resource)
{
    switch (resource) {
        case RESOURCE_WHEAT: return 0xd8b64a;
        case RESOURCE_VEGETABLES: return 0x6fa03c;
        case RESOURCE_FRUIT: return 0xd0702e;
        case RESOURCE_OLIVES: return 0x6b7a3a;
        case RESOURCE_VINES: return 0x6e3a6e;
        case RESOURCE_MEAT: return 0xb0504a;
        case RESOURCE_WINE: return 0x7a2a4a;
        case RESOURCE_OIL: return 0xc8a040;
        case RESOURCE_IRON: return 0x6a6a72;
        case RESOURCE_TIMBER: return 0x8a6238;
        case RESOURCE_CLAY: return 0xb0603e;
        case RESOURCE_MARBLE: return 0xe8e6e0;
        case RESOURCE_WEAPONS: return 0x8a8c94;
        case RESOURCE_FURNITURE: return 0x9a6a3a;
        case RESOURCE_POTTERY: return 0xc0703a;
        default: return WOOD;
    }
}

color_t god_color(int type)
{
    switch (type) {
        case BUILDING_SMALL_TEMPLE_CERES:
        case BUILDING_LARGE_TEMPLE_CERES:
            return GOLD;
        case BUILDING_SMALL_TEMPLE_NEPTUNE:
        case BUILDING_LARGE_TEMPLE_NEPTUNE:
            return 0x3e7fbf;
        case BUILDING_SMALL_TEMPLE_MERCURY:
        case BUILDING_LARGE_TEMPLE_MERCURY:
            return 0x6fa7a0;
        case BUILDING_SMALL_TEMPLE_MARS:
            case BUILDING_LARGE_TEMPLE_MARS:
            return 0xb03a2e;
        case BUILDING_SMALL_TEMPLE_VENUS:
        case BUILDING_LARGE_TEMPLE_VENUS:
            return 0xd98ca8;
        default:
            return TERRACOTTA;
    }
}

void add_windows(mesh *m, float x0, float z0, float x1, float z1, float y0, int floors,
    float floor_height, float spacing)
{
    vec3 inside = v3((x0 + x1) / 2, y0, (z0 + z1) / 2);
    const float w = 0.045f;
    const float h = 0.07f;
    const float e = 0.006f;
    for (int f = 0; f < floors; f++) {
        float yc = y0 + floor_height * (f + 0.55f);
        // along x (north and south walls)
        int count_x = (int) ((x1 - x0) / spacing);
        for (int i = 0; i < count_x; i++) {
            float x = x0 + (x1 - x0) * (i + 0.5f) / count_x;
            for (int side = 0; side < 2; side++) {
                float z = side ? z1 + e : z0 - e;
                mesh_quad_out(m, v3(x - w, yc - h, z), v3(x + w, yc - h, z),
                    v3(x + w, yc + h, z), v3(x - w, yc + h, z), inside, WINDOW);
            }
        }
        int count_z = (int) ((z1 - z0) / spacing);
        for (int i = 0; i < count_z; i++) {
            float z = z0 + (z1 - z0) * (i + 0.5f) / count_z;
            for (int side = 0; side < 2; side++) {
                float x = side ? x1 + e : x0 - e;
                mesh_quad_out(m, v3(x, yc - h, z - w), v3(x, yc - h, z + w),
                    v3(x, yc + h, z + w), v3(x, yc + h, z - w), inside, WINDOW);
            }
        }
    }
}

void add_door(mesh *m, float x, float z, float y, int facing_z)
{
    const float w = 0.06f;
    const float h = 0.16f;
    if (facing_z) {
        mesh_quad(m, v3(x - w, y, z), v3(x + w, y, z), v3(x + w, y + h, z), v3(x - w, y + h, z), WOOD_DARK);
    } else {
        mesh_quad(m, v3(x, y, z + w), v3(x, y, z - w), v3(x, y + h, z - w), v3(x, y + h, z + w), WOOD_DARK);
    }
}

/** Walls plus roof. Returns the height of the top. */
float house_block(mesh *m, float x0, float z0, float x1, float z1, float y, float wall_height,
    color_t wall, color_t roof, int roof_type, float roof_height)
{
    mesh_box(m, x0, y, z0, x1, y + wall_height, z1, wall, roof_type == ROOF_FLAT ? roof : wall);
    float top = y + wall_height;
    const float o = 0.03f; // overhang
    switch (roof_type) {
        case ROOF_GABLE_X:
            mesh_gable_roof(m, x0 - o, z0 - o, x1 + o, z1 + o, top, roof_height, 0, roof, wall);
            return top + roof_height;
        case ROOF_GABLE_Z:
            mesh_gable_roof(m, x0 - o, z0 - o, x1 + o, z1 + o, top, roof_height, 1, roof, wall);
            return top + roof_height;
        case ROOF_HIP:
            mesh_pyramid(m, x0 - o, z0 - o, x1 + o, z1 + o, top, roof_height, roof);
            return top + roof_height;
        default:
            return top;
    }
}

void crates(mesh *m, float x0, float z0, float x1, float z1, int count, color_t color, unsigned int seed)
{
    const float s = 0.11f;
    int per_row = 3;
    for (int i = 0; i < count && i < 9; i++) {
        int row = i / per_row;
        int col = i % per_row;
        float x = x0 + (x1 - x0) * (col + 0.5f) / per_row;
        float z = z0 + (z1 - z0) * (row + 0.5f) / per_row;
        float h = s * (1 + (int) (rnd(seed, i) * 2));
        mesh_box_c(m, x, z, s * 0.9f, s * 0.9f, 0, h, color_scale(color, 0.85f), color);
    }
}

void banner(mesh *m, float x, float z, float y, float height, color_t color)
{
    mesh_box_c(m, x, z, 0.012f, 0.012f, y, y + height, WOOD_DARK, WOOD_DARK);
    mesh_box(m, x + 0.012f, y + height * 0.55f, z - 0.005f, x + 0.13f, y + height * 0.95f, z + 0.005f, color, color);
}

void chimney_smoke_stack(mesh *m, float x, float z, float y, float height)
{
    mesh_box_c(m, x, z, 0.04f, 0.04f, y, y + height, STONE_DARK, 0x3a3a3a);
}

void small_tree(mesh *m, float x, float z, float y, float scale, color_t leaf)
{
    mesh_box_c(m, x, z, 0.02f * scale, 0.02f * scale, y, y + 0.15f * scale, WOOD_DARK, WOOD_DARK);
    mesh_blob(m, x, y + 0.2f * scale, z, 0.1f * scale, 0.09f * scale, 0.1f * scale, leaf);
}

void statue_figure(mesh *m, float x, float z, float y, float scale, color_t color)
{
    mesh_box_c(m, x, z, 0.04f * scale, 0.03f * scale, y, y + 0.14f * scale, color, color);
    mesh_box_c(m, x, z, 0.05f * scale, 0.035f * scale, y + 0.14f * scale, y + 0.27f * scale, color, color);
    mesh_blob(m, x, y + 0.31f * scale, z, 0.035f * scale, 0.04f * scale, 0.035f * scale, color);
    mesh_box(m, x + 0.03f * scale, y + 0.24f * scale, z - 0.012f * scale,
        x + 0.1f * scale, y + 0.27f * scale, z + 0.012f * scale, color, color);
}

void colonnade_building(mesh *m, int size, float height, color_t wall, color_t roof)
{
    float x0 = INSET + 0.1f, z0 = INSET + 0.1f, x1 = size - INSET - 0.1f, z1 = size - INSET - 0.1f;
    mesh_steps(m, INSET, INSET, size - INSET, size - INSET, 0, 2, 0.05f, 0.05f, MARBLE_SHADE);
    float front = z1 - 0.25f;
    mesh_box(m, x0 + 0.05f, 0.1f, z0, x1 - 0.05f, 0.1f + height, front, wall, wall);
    add_windows(m, x0 + 0.05f, z0, x1 - 0.05f, front, 0.1f, 1, height, 0.35f);
    mesh_columns(m, x0, z1 - 0.04f, x1, z1 - 0.04f, size * 2 + 1, 0.03f, 0.1f, 0.1f + height, MARBLE);
    mesh_box(m, x0 - 0.02f, 0.1f + height, z0 - 0.02f, x1 + 0.02f, 0.16f + height, z1 + 0.02f, MARBLE_SHADE, MARBLE);
    mesh_gable_roof(m, x0 - 0.04f, z0 - 0.04f, x1 + 0.04f, z1 + 0.04f, 0.16f + height, 0.22f, 0, roof, MARBLE);
}

void small_service(mesh *m, color_t wall, color_t roof, color_t accent, unsigned int seed)
{
    house_block(m, 0.1f, 0.1f, 0.9f, 0.9f, 0, 0.4f, wall, roof, (seed & 1) ? ROOF_GABLE_X : ROOF_GABLE_Z, 0.2f);
    add_door(m, 0.5f, 0.905f, 0, 1);
    add_windows(m, 0.1f, 0.1f, 0.9f, 0.9f, 0, 1, 0.4f, 0.3f);
    mesh_box(m, 0.25f, 0.28f, 0.9f, 0.75f, 0.31f, 1.0f, accent, accent);
}

void workshop_building(mesh *m, int size, color_t wall, color_t roof, unsigned int seed)
{
    float x1 = size * 0.62f;
    house_block(m, INSET, INSET, x1, size - INSET, 0, 0.4f, wall, roof, (seed & 1) ? ROOF_GABLE_X : ROOF_GABLE_Z, 0.22f);
    add_windows(m, INSET, INSET, x1, size - INSET, 0, 1, 0.4f, 0.4f);
    // yard with a fence
    mesh_flat(m, x1, INSET, size - INSET, size - INSET, 0.01f, DIRT);
    mesh_box(m, size - INSET - 0.03f, 0, INSET, size - INSET, 0.15f, size - INSET, WOOD, WOOD);
}

void crenellations(mesh *m, float x0, float z0, float x1, float z1, float y, color_t color)
{
    const float s = 0.07f;
    int nx = (int) ((x1 - x0) / (s * 2));
    int nz = (int) ((z1 - z0) / (s * 2));
    for (int i = 0; i < nx; i++) {
        float x = x0 + (x1 - x0) * (i + 0.5f) / nx;
        mesh_box_c(m, x, z0 + s / 2, s / 2, s / 2, y, y + s, color, color);
        mesh_box_c(m, x, z1 - s / 2, s / 2, s / 2, y, y + s, color, color);
    }
    for (int i = 1; i < nz - 1; i++) {
        float z = z0 + (z1 - z0) * (i + 0.5f) / nz;
        mesh_box_c(m, x0 + s / 2, z, s / 2, s / 2, y, y + s, color, color);
        mesh_box_c(m, x1 - s / 2, z, s / 2, s / 2, y, y + s, color, color);
    }
}
