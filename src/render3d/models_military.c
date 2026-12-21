// Forts, towers, gatehouses, barracks and the military academy

#include "models_internal.h"


static void tower(mesh *m, float x0, float z0, float x1, float z1, float height)
{
    mesh_box(m, x0, 0, z0, x1, height, z1, STONE, STONE_DARK);
    crenellations(m, x0, z0, x1, z1, height, STONE);
    add_windows(m, x0, z0, x1, z1, height * 0.4f, 1, height * 0.4f, 0.5f);
}

static void gatehouse(mesh *m)
{
    // two towers with the passage between them, running along z
    tower(m, 0.05f, 0.05f, 0.65f, 1.95f, 1.15f);
    tower(m, 1.35f, 0.05f, 1.95f, 1.95f, 1.15f);
    mesh_box(m, 0.65f, 0.75f, 0.05f, 1.35f, 1.05f, 1.95f, STONE, STONE_DARK);
    banner(m, 1.0f, 1.0f, 1.05f, 0.4f, RED_CLOTH);
}

/** Quarter turns for a gate or arch so that its passage runs along the road through it */
static int passage_turns(const building *b)
{
    int size = b->size;
    for (int i = 0; i < size; i++) {
        if (map_terrain_is(map_grid_offset(b->x - 1, b->y + i), TERRAIN_ROAD) ||
            map_terrain_is(map_grid_offset(b->x + size, b->y + i), TERRAIN_ROAD)) {
            return 1;
        }
    }
    return 0;
}

static void fort_main(mesh *m)
{
    mesh_flat(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.01f, DIRT);
    // palisade
    mesh_box(m, INSET, 0, INSET, 3 - INSET, 0.35f, 0.15f, WOOD, WOOD_DARK);
    mesh_box(m, INSET, 0, 2.85f, 1.2f, 0.35f, 3 - INSET, WOOD, WOOD_DARK);
    mesh_box(m, 1.8f, 0, 2.85f, 3 - INSET, 0.35f, 3 - INSET, WOOD, WOOD_DARK);
    mesh_box(m, INSET, 0, INSET, 0.15f, 0.35f, 3 - INSET, WOOD, WOOD_DARK);
    mesh_box(m, 2.85f, 0, INSET, 3 - INSET, 0.35f, 3 - INSET, WOOD, WOOD_DARK);
    house_block(m, 0.6f, 0.4f, 2.4f, 1.6f, 0, 0.45f, PLASTER, TERRACOTTA, ROOF_GABLE_X, 0.25f);
    banner(m, 1.5f, 2.1f, 0, 0.9f, RED_CLOTH);
    mesh_box_c(m, 0.4f, 2.6f, 0.15f, 0.15f, 0, 0.5f, WOOD, WOOD);
    mesh_box_c(m, 2.6f, 2.6f, 0.15f, 0.15f, 0, 0.5f, WOOD, WOOD);
}

static void fort_ground(mesh *m, const building *b)
{
    int size = b->size > 0 ? b->size : 4;
    mesh_flat(m, INSET, INSET, size - INSET, size - INSET, 0.012f, 0x9a8460);
    for (int i = 0; i < size; i++) {
        mesh_gable_roof(m, i + 0.15f, 0.1f, i + 0.85f, 0.6f, 0, 0.25f, 1, 0xc8b890, 0xb0a078);
    }
}

int models_military(mesh *out, const building *b)
{
    switch (b->type) {
        case BUILDING_FORT_LEGIONARIES:
        case BUILDING_FORT_JAVELIN:
        case BUILDING_FORT_MOUNTED:
        case BUILDING_FORT:
            fort_main(out); return 1;
        case BUILDING_FORT_GROUND: fort_ground(out, b); return 1;
        case BUILDING_GATEHOUSE: gatehouse(out); return MODEL_FIXED_TURNS + passage_turns(b);
        case BUILDING_TOWER: tower(out, 0.05f, 0.05f, 1.95f, 1.95f, 1.3f); return 1;
        case BUILDING_MILITARY_ACADEMY:
            colonnade_building(out, 3, 0.5f, PLASTER, TERRACOTTA);
            banner(out, 0.2f, 2.8f, 0, 0.8f, RED_CLOTH);
            banner(out, 2.8f, 2.8f, 0, 0.8f, RED_CLOTH);
            return 2;
        case BUILDING_BARRACKS:
            mesh_flat(out, INSET, INSET, 3 - INSET, 3 - INSET, 0.012f, DIRT);
            house_block(out, 0.1f, 0.1f, 2.9f, 1.3f, 0, 0.45f, PLASTER, TERRACOTTA, ROOF_GABLE_X, 0.25f);
            house_block(out, 0.1f, 1.3f, 1.1f, 2.9f, 0, 0.45f, PLASTER, TERRACOTTA, ROOF_GABLE_Z, 0.25f);
            add_windows(out, 0.1f, 0.1f, 2.9f, 1.3f, 0, 1, 0.45f, 0.4f);
            banner(out, 2.6f, 2.6f, 0, 0.8f, RED_CLOTH);
            return 2;
        default:
            return -1;
    }
}

int models_passage_turns(const building *b)
{
    return passage_turns(b);
}
