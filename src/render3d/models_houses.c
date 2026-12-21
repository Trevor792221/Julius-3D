// Houses: tents, shacks, hovels, casas, insulae, villas and palaces

#include "models_internal.h"

static void tent(mesh *m, float x0, float z0, float x1, float z1, unsigned int seed)
{
    color_t c = color_vary(CANVAS, seed, 0.06f);
    int axis = (seed & 1);
    mesh_gable_roof(m, x0, z0, x1, z1, 0, 0.26f, axis, c, color_scale(c, 0.85f));
    mesh_box_c(m, (x0 + x1) / 2, (z0 + z1) / 2, 0.01f, 0.01f, 0.26f, 0.32f, WOOD_DARK, WOOD_DARK);
}

static void small_house(mesh *m, float x0, float z0, float x1, float z1, int level, unsigned int seed)
{
    int axis = (seed & 1) ? ROOF_GABLE_X : ROOF_GABLE_Z;
    if (level <= 1) {
        float d = level ? 0.08f : 0.18f;
        tent(m, x0 + d, z0 + d, x1 - d, z1 - d, seed);
        if (level) {
            mesh_box(m, x0 + 0.05f, 0, z1 - 0.2f, x0 + 0.2f, 0.08f, z1 - 0.05f, WOOD, WOOD);
        }
    } else if (level <= 3) {
        float d = level == 2 ? 0.16f : 0.1f;
        house_block(m, x0 + d, z0 + d, x1 - d, z1 - d, 0, 0.26f, color_vary(WOOD, seed, 0.08f),
            color_vary(THATCH, seed + 1, 0.08f), axis, 0.2f);
        add_door(m, (x0 + x1) / 2, z1 - d + 0.005f, 0, 1);
    } else if (level <= 5) {
        float d = level == 4 ? 0.12f : 0.08f;
        house_block(m, x0 + d, z0 + d, x1 - d, z1 - d, 0, 0.32f, color_vary(MUDBRICK, seed, 0.06f),
            color_vary(THATCH, seed + 1, 0.08f), axis, 0.22f);
        add_door(m, (x0 + x1) / 2, z1 - d + 0.005f, 0, 1);
    } else {
        float d = level == 6 ? 0.1f : 0.07f;
        house_block(m, x0 + d, z0 + d, x1 - d, z1 - d, 0, 0.38f, color_vary(PLASTER, seed, 0.05f),
            color_vary(TERRACOTTA, seed + 1, 0.07f), level == 7 ? ROOF_HIP : axis, 0.2f);
        add_door(m, (x0 + x1) / 2, z1 - d + 0.005f, 0, 1);
        add_windows(m, x0 + d, z0 + d, x1 - d, z1 - d, 0, 1, 0.38f, 0.35f);
        if (level == 7) {
            chimney_smoke_stack(m, x0 + 0.3f, z0 + 0.3f, 0.38f, 0.22f);
        }
    }
}

static void insula(mesh *m, int size, int level, unsigned int seed)
{
    int floors = level == HOUSE_SMALL_INSULA ? 2 : (level == HOUSE_GRAND_INSULA ? 4 : 3);
    float floor_h = 0.3f;
    float x0 = INSET + 0.04f, z0 = INSET + 0.04f, x1 = size - INSET - 0.04f, z1 = size - INSET - 0.04f;
    color_t wall = color_vary(level >= HOUSE_LARGE_INSULA ? PLASTER : PLASTER_WARM, seed, 0.05f);
    float top = house_block(m, x0, z0, x1, z1, 0, floors * floor_h, wall,
        color_vary(TERRACOTTA, seed + 3, 0.06f), ROOF_HIP, 0.15f + 0.05f * size);
    (void) top;
    // floor bands
    for (int f = 1; f < floors; f++) {
        float y = f * floor_h;
        mesh_box(m, x0 - 0.01f, y - 0.015f, z0 - 0.01f, x1 + 0.01f, y + 0.015f, z1 + 0.01f,
            color_scale(wall, 0.8f), color_scale(wall, 0.8f));
    }
    add_windows(m, x0, z0, x1, z1, 0, floors, floor_h, 0.26f);
    // shops on the ground floor
    mesh_box(m, x0 - 0.06f, 0.22f, z1, x1 + 0.0f, 0.25f, z1 + 0.12f, TERRACOTTA_DARK, TERRACOTTA_DARK);
}

static void villa(mesh *m, int size, int level, unsigned int seed)
{
    float x0 = INSET, z0 = INSET, x1 = size - INSET, z1 = size - INSET;
    color_t wall = color_vary(level >= HOUSE_LARGE_VILLA ? MARBLE : PLASTER, seed, 0.03f);
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.05f);
    float wing = size * 0.36f;
    float h = 0.42f + 0.06f * (level - HOUSE_SMALL_VILLA);
    // garden ground
    mesh_flat(m, x0, z0, x1, z1, 0.01f, color_vary(GRASS, seed, 0.05f));
    // U-shaped house around a courtyard
    house_block(m, x0, z0, x1, z0 + wing, 0, h, wall, roof, ROOF_GABLE_X, 0.2f);
    house_block(m, x0, z0 + wing, x0 + wing, z1, 0, h, wall, roof, ROOF_GABLE_Z, 0.2f);
    house_block(m, x1 - wing, z0 + wing, x1, z1, 0, h * 0.85f, wall, roof, ROOF_GABLE_Z, 0.18f);
    add_windows(m, x0, z0, x1, z0 + wing, 0, 1, h, 0.3f);
    // impluvium pool
    float cx = (x0 + x1) / 2, cz = (z0 + wing + z1) / 2;
    mesh_box_c(m, cx, cz, 0.16f, 0.16f, 0, 0.05f, MARBLE, WATER);
    mesh_columns(m, x0 + wing + 0.06f, z0 + wing + 0.05f, x1 - wing - 0.06f, z0 + wing + 0.05f,
        size + 1, 0.025f, 0, h, MARBLE);
    small_tree(m, x0 + wing + 0.15f, z1 - 0.2f, 0, 1.2f, LEAF);
    small_tree(m, x1 - wing - 0.15f, z1 - 0.2f, 0, 1.0f, LEAF_DARK);
}

static void palace(mesh *m, int size, int level, unsigned int seed)
{
    float x0 = INSET, z0 = INSET, x1 = size - INSET, z1 = size - INSET;
    color_t roof = color_vary(TERRACOTTA, seed + 1, 0.04f);
    float h = 0.55f + 0.08f * (level - HOUSE_SMALL_PALACE);
    mesh_box(m, x0, 0, z0, x1, 0.08f, z1, MARBLE_SHADE, MARBLE_SHADE);
    float d = size * 0.22f;
    // outer ring of buildings
    house_block(m, x0, z0, x1, z0 + d, 0.08f, h, MARBLE, roof, ROOF_GABLE_X, 0.22f);
    house_block(m, x0, z1 - d, x1, z1, 0.08f, h * 0.9f, MARBLE, roof, ROOF_GABLE_X, 0.2f);
    house_block(m, x0, z0 + d, x0 + d, z1 - d, 0.08f, h * 0.9f, MARBLE, roof, ROOF_GABLE_Z, 0.2f);
    house_block(m, x1 - d, z0 + d, x1, z1 - d, 0.08f, h * 0.9f, MARBLE, roof, ROOF_GABLE_Z, 0.2f);
    add_windows(m, x0, z0, x1, z1, 0.08f, 1, h, 0.3f);
    // peristyle garden with fountain
    mesh_flat(m, x0 + d, z0 + d, x1 - d, z1 - d, 0.09f, color_vary(GRASS, seed, 0.04f));
    float cx = size / 2.0f, cz = size / 2.0f;
    mesh_cylinder(m, cx, cz, 0.18f, 0.08f, 0.14f, 8, MARBLE, WATER);
    mesh_cylinder(m, cx, cz, 0.03f, 0.14f, 0.3f, 6, MARBLE, MARBLE);
    mesh_columns(m, x0 + d + 0.05f, z0 + d + 0.05f, x1 - d - 0.05f, z0 + d + 0.05f, size + 1, 0.025f,
        0.08f, 0.08f + h * 0.8f, MARBLE);
    mesh_columns(m, x0 + d + 0.05f, z1 - d - 0.05f, x1 - d - 0.05f, z1 - d - 0.05f, size + 1, 0.025f,
        0.08f, 0.08f + h * 0.8f, MARBLE);
    small_tree(m, x0 + d + 0.2f, z0 + d + 0.25f, 0.09f, 1.3f, LEAF_DARK);
    small_tree(m, x1 - d - 0.2f, z1 - d - 0.25f, 0.09f, 1.3f, LEAF);
    if (level >= HOUSE_LARGE_PALACE) {
        mesh_dome(m, cx, z0 + d / 2, d * 0.4f, 0.08f + h + 0.05f, d * 0.35f, 8, GOLD);
    }
}

static void house(mesh *m, const building *b)
{
    int size = b->size > 0 ? b->size : 1;
    int level = b->subtype.house_level;
    unsigned int seed = (unsigned int) b->id * 2654435761u;
    if (b->house_population <= 0 && level == 0) {
        // vacant lot: a few stakes and a sign
        for (int i = 0; i < 4; i++) {
            float x = (i & 1) ? size - 0.2f : 0.2f;
            float z = (i & 2) ? size - 0.2f : 0.2f;
            mesh_box_c(m, x, z, 0.015f, 0.015f, 0, 0.12f, WOOD, WOOD);
        }
        mesh_box_c(m, size / 2.0f, size / 2.0f, 0.015f, 0.015f, 0, 0.25f, WOOD_DARK, WOOD_DARK);
        mesh_box(m, size / 2.0f - 0.1f, 0.18f, size / 2.0f - 0.01f, size / 2.0f + 0.1f, 0.28f,
            size / 2.0f + 0.01f, PLASTER, PLASTER);
        return;
    }
    if (level >= HOUSE_SMALL_PALACE) {
        palace(m, size, level, seed);
    } else if (level >= HOUSE_SMALL_VILLA) {
        villa(m, size, level, seed);
    } else if (level >= HOUSE_SMALL_INSULA) {
        insula(m, size, level, seed);
    } else if (size == 1 || level <= HOUSE_LARGE_HOVEL) {
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                small_house(m, x + INSET, y + INSET, x + 1 - INSET, y + 1 - INSET, level,
                    seed + (unsigned int) (y * 4 + x) * 97u);
            }
        }
    } else {
        // big casa
        small_house(m, INSET, INSET, size - INSET, size - INSET, level, seed);
    }
}

int models_houses(mesh *out, const building *b)
{
    if (b->type >= BUILDING_HOUSE_SMALL_TENT && b->type <= BUILDING_HOUSE_LUXURY_PALACE) {
        house(out, b);
        return MODEL_ROTATABLE;
    }
    return -1;
}
