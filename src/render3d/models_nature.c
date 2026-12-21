// Terrain features: trees, shrubs, rocks, gardens, plazas, walls, aqueducts, bridges and fire

#include "models_internal.h"

void model_tree(mesh *out, float cx, float cz, int climate, unsigned int seed)
{
    float s = 0.8f + 0.5f * rnd(seed, 1);
    float ox = (rnd(seed, 2) - 0.5f) * 0.3f, oz = (rnd(seed, 3) - 0.5f) * 0.3f;
    cx += ox;
    cz += oz;
    if (climate == CLIMATE_NORTHERN) {
        color_t c = color_vary(0x2f5a32, seed, 0.12f);
        mesh_box_c(out, cx, cz, 0.03f, 0.03f, 0, 0.15f * s, WOOD_DARK, WOOD_DARK);
        mesh_cone(out, cx, cz, 0.26f * s, 0.1f * s, 0.55f * s, 6, c);
        mesh_cone(out, cx, cz, 0.19f * s, 0.38f * s, 0.8f * s, 6, color_scale(c, 1.08f));
    } else if (climate == CLIMATE_DESERT) {
        // palm
        color_t c = color_vary(0x5a8a3a, seed, 0.12f);
        mesh_box_c(out, cx, cz, 0.035f, 0.035f, 0, 0.65f * s, 0x8a7050, 0x8a7050);
        for (int i = 0; i < 5; i++) {
            float a = (float) (2 * M_PI * i / 5) + rnd(seed, 4);
            float tx = cx + 0.28f * s * cosf(a), tz = cz + 0.28f * s * sinf(a);
            vec3 top = v3(cx, 0.68f * s, cz);
            vec3 tip = v3(tx, 0.5f * s, tz);
            vec3 side = v3(-sinf(a) * 0.07f * s, 0, cosf(a) * 0.07f * s);
            mesh_tri(out, top, v3_add(tip, side), v3_sub(tip, side), c);
            mesh_tri(out, top, v3_sub(tip, side), v3_add(tip, side), color_scale(c, 0.8f));
        }
    } else {
        color_t c = color_vary(LEAF, seed, 0.15f);
        mesh_box_c(out, cx, cz, 0.035f, 0.035f, 0, 0.25f * s, WOOD_DARK, WOOD_DARK);
        mesh_blob(out, cx, 0.38f * s, cz, 0.24f * s, 0.2f * s, 0.24f * s, c);
        if (rnd(seed, 5) > 0.5f) {
            mesh_blob(out, cx + 0.12f * s, 0.5f * s, cz - 0.05f * s, 0.14f * s, 0.12f * s, 0.14f * s, color_scale(c, 1.1f));
        }
    }
}

void model_shrub(mesh *out, float cx, float cz, unsigned int seed)
{
    for (int i = 0; i < 3; i++) {
        float x = cx + (rnd(seed, i) - 0.5f) * 0.6f;
        float z = cz + (rnd(seed, i + 3) - 0.5f) * 0.6f;
        float r = 0.08f + 0.06f * rnd(seed, i + 6);
        mesh_blob(out, x, r * 0.6f, z, r, r * 0.8f, r, color_vary(0x5a7a32, seed + i, 0.12f));
    }
}

void model_rock(mesh *out, float cx, float cz, unsigned int seed, int large)
{
    int count = large ? 3 : 2;
    for (int i = 0; i < count; i++) {
        float x = cx + (rnd(seed, i) - 0.5f) * 0.5f;
        float z = cz + (rnd(seed, i + 4) - 0.5f) * 0.5f;
        float w = 0.12f + 0.12f * rnd(seed, i + 8) + (large ? 0.08f : 0);
        float h = 0.1f + 0.25f * rnd(seed, i + 12) + (large ? 0.15f : 0);
        color_t c = color_vary(ROCK, seed + i, 0.1f);
        mesh_pyramid(out, x - w, z - w * 0.8f, x + w, z + w * 0.8f, 0, h, c);
        mesh_box_c(out, x, z, w * 0.9f, w * 0.7f, 0, h * 0.35f, color_scale(c, 0.9f), c);
    }
}

void model_rubble(mesh *out, float cx, float cz, unsigned int seed)
{
    for (int i = 0; i < 5; i++) {
        float x = cx + (rnd(seed, i) - 0.5f) * 0.7f;
        float z = cz + (rnd(seed, i + 5) - 0.5f) * 0.7f;
        float s = 0.04f + 0.05f * rnd(seed, i + 10);
        mesh_box_c(out, x, z, s, s * 0.8f, 0, s, color_vary(0x8a8278, seed + i, 0.1f), color_vary(0x9a9288, seed + i, 0.1f));
    }
}

void model_garden(mesh *out, unsigned int seed)
{
    mesh_flat(out, 0.0f, 0.0f, 1.0f, 1.0f, 0.012f, 0x5f8f3a);
    mesh_box(out, 0.05f, 0, 0.05f, 0.95f, 0.08f, 0.12f, LEAF_DARK, LEAF);
    mesh_box(out, 0.05f, 0, 0.88f, 0.95f, 0.08f, 0.95f, LEAF_DARK, LEAF);
    for (int i = 0; i < 3; i++) {
        float x = 0.2f + 0.6f * rnd(seed, i), z = 0.3f + 0.4f * rnd(seed, i + 3);
        mesh_blob(out, x, 0.04f, z, 0.05f, 0.04f, 0.05f, (hash(seed + i) & 1) ? FLOWER_RED : FLOWER_YELLOW);
    }
    if (rnd(seed, 9) > 0.4f) {
        small_tree(out, 0.5f, 0.5f, 0, 1.4f, LEAF);
    }
}

void model_plaza(mesh *out, unsigned int seed)
{
    color_t a = 0xc8c0b0, b = 0xb0a898;
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) * 0.5f, z = (i >> 1) * 0.5f;
        mesh_flat(out, x + 0.01f, z + 0.01f, x + 0.49f, z + 0.49f, 0.014f, ((i ^ (i >> 1)) & 1) ? a : b);
    }
    (void) seed;
}

void model_wall(mesh *out, int connections)
{
    const float h = 0.75f;
    const float t = 0.28f;
    float c0 = 0.5f - t, c1 = 0.5f + t;
    mesh_box(out, c0, 0, c0, c1, h, c1, STONE, STONE_DARK);
    if (connections & MODEL_CONNECT_NORTH) {
        mesh_box(out, c0, 0, 0, c1, h, c0, STONE, STONE_DARK);
    }
    if (connections & MODEL_CONNECT_SOUTH) {
        mesh_box(out, c0, 0, c1, c1, h, 1, STONE, STONE_DARK);
    }
    if (connections & MODEL_CONNECT_WEST) {
        mesh_box(out, 0, 0, c0, c0, h, c1, STONE, STONE_DARK);
    }
    if (connections & MODEL_CONNECT_EAST) {
        mesh_box(out, c1, 0, c0, 1, h, c1, STONE, STONE_DARK);
    }
    // battlements
    mesh_box_c(out, 0.5f - t + 0.04f, 0.5f - t + 0.04f, 0.04f, 0.04f, h, h + 0.08f, STONE, STONE);
    mesh_box_c(out, 0.5f + t - 0.04f, 0.5f + t - 0.04f, 0.04f, 0.04f, h, h + 0.08f, STONE, STONE);
}

void model_aqueduct(mesh *out, int connections, int has_water, float height)
{
    const float t = 0.16f;
    float c0 = 0.5f - t, c1 = 0.5f + t;
    float top = height;
    color_t water = has_water ? WATER : 0x7a6e5e;
    // central pier
    mesh_box(out, c0 + 0.04f, 0, c0 + 0.04f, c1 - 0.04f, top - 0.1f, c1 - 0.04f, SANDSTONE, SANDSTONE);
    // channel
    int along_x = (connections & (MODEL_CONNECT_EAST | MODEL_CONNECT_WEST)) != 0;
    int along_z = (connections & (MODEL_CONNECT_NORTH | MODEL_CONNECT_SOUTH)) != 0;
    if (!along_x && !along_z) {
        along_x = 1;
    }
    float x0 = (connections & MODEL_CONNECT_WEST) ? 0 : c0;
    float x1 = (connections & MODEL_CONNECT_EAST) ? 1 : c1;
    float z0 = (connections & MODEL_CONNECT_NORTH) ? 0 : c0;
    float z1 = (connections & MODEL_CONNECT_SOUTH) ? 1 : c1;
    if (along_x) {
        mesh_box(out, x0, top - 0.12f, c0, x1, top, c1, SANDSTONE, SANDSTONE);
        mesh_flat(out, x0, c0 + 0.05f, x1, c1 - 0.05f, top + 0.005f, water);
    }
    if (along_z) {
        mesh_box(out, c0, top - 0.12f, z0, c1, top, z1, SANDSTONE, SANDSTONE);
        mesh_flat(out, c0 + 0.05f, z0, c1 - 0.05f, z1, top + 0.006f, water);
    }
}

void model_bridge(mesh *out, int along_x, int high, float deck_height)
{
    float y = deck_height;
    if (along_x) {
        mesh_box(out, 0, y - 0.08f, 0.1f, 1, y, 0.9f, WOOD_DARK, WOOD);
        mesh_box(out, 0, y, 0.1f, 1, y + 0.1f, 0.14f, WOOD_DARK, WOOD_DARK);
        mesh_box(out, 0, y, 0.86f, 1, y + 0.1f, 0.9f, WOOD_DARK, WOOD_DARK);
        if (high) {
            mesh_box_c(out, 0.5f, 0.5f, 0.06f, 0.35f, -0.3f, y - 0.08f, STONE, STONE);
        }
    } else {
        mesh_box(out, 0.1f, y - 0.08f, 0, 0.9f, y, 1, WOOD_DARK, WOOD);
        mesh_box(out, 0.1f, y, 0, 0.14f, y + 0.1f, 1, WOOD_DARK, WOOD_DARK);
        mesh_box(out, 0.86f, y, 0, 0.9f, y + 0.1f, 1, WOOD_DARK, WOOD_DARK);
        if (high) {
            mesh_box_c(out, 0.5f, 0.5f, 0.35f, 0.06f, -0.3f, y - 0.08f, STONE, STONE);
        }
    }
}

void model_fire(mesh *out, float cx, float cz, float size, unsigned int seed, int phase)
{
    for (int i = 0; i < 4; i++) {
        float x = cx + (rnd(seed, i) - 0.5f) * size * 0.6f;
        float z = cz + (rnd(seed, i + 4) - 0.5f) * size * 0.6f;
        float flicker = 0.7f + 0.3f * sinf(phase * 0.7f + i * 1.7f + rnd(seed, i + 8) * 6);
        float h = (0.25f + 0.3f * rnd(seed, i + 12)) * flicker * size;
        float r = 0.08f * size + 0.04f;
        mesh_cone(out, x, z, r, 0.02f, h, 5, i & 1 ? 0xff8a1e : 0xffc83c);
        mesh_cone(out, x, z, r * 0.5f, 0.02f, h * 1.3f, 4, 0xffe68a);
    }
}
