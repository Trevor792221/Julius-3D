// Farms, raw materials, workshops, market, granary, warehouse, docks and shipyards

#include "models_internal.h"

static void farm(mesh *m, const building *b)
{
    float growth = b->data.industry.progress / 200.0f;
    if (growth > 1) {
        growth = 1;
    }
    if (growth < 0) {
        growth = 0;
    }
    unsigned int seed = (unsigned int) b->id;
    // the farmstead fills the 2x2 corner, as in the game: house, barn, yard and fence
    mesh_flat(m, 0.06f, 0.06f, 1.94f, 1.94f, 0.01f, DIRT);
    house_block(m, 0.15f, 0.15f, 1.25f, 0.95f, 0, 0.36f, MUDBRICK, THATCH, ROOF_GABLE_X, 0.26f);
    add_windows(m, 0.15f, 0.15f, 1.25f, 0.95f, 0, 1, 0.36f, 0.35f);
    house_block(m, 1.3f, 0.2f, 1.85f, 1.15f, 0, 0.3f, WOOD, THATCH, ROOF_GABLE_Z, 0.2f);
    mesh_box(m, 0.1f, 0, 1.88f, 1.9f, 0.12f, 1.92f, WOOD, WOOD);
    mesh_box(m, 1.88f, 0, 1.25f, 1.92f, 0.12f, 1.9f, WOOD, WOOD);
    mesh_cylinder(m, 0.45f, 1.45f, 0.14f, 0, 0.12f, 8, 0x9a948a, 0x3f6f9a);  // well
    mesh_box_c(m, 1.2f, 1.5f, 0.12f, 0.08f, 0, 0.1f, WOOD_DARK, THATCH); // hay
    // fields on the other five tiles
    for (int ty = 0; ty < 3; ty++) {
        for (int tx = 0; tx < 3; tx++) {
            if (tx < 2 && ty < 2) {
                continue;
            }
            float x0 = tx + 0.04f, z0 = ty + 0.04f, x1 = tx + 0.96f, z1 = ty + 0.96f;
            mesh_flat(m, x0, z0, x1, z1, 0.012f, SOIL);
            switch (b->type) {
                case BUILDING_WHEAT_FARM:
                    mesh_box(m, x0 + 0.04f, 0, z0 + 0.04f, x1 - 0.04f, 0.02f + 0.18f * growth, z1 - 0.04f,
                        color_mix(0x7ea04a, 0xd9b84a, growth), color_mix(0x8bb050, 0xe6c75a, growth));
                    break;
                case BUILDING_VEGETABLE_FARM:
                    for (int r = 0; r < 4; r++) {
                        float z = z0 + (z1 - z0) * (r + 0.5f) / 4;
                        mesh_box(m, x0 + 0.05f, 0, z - 0.05f, x1 - 0.05f, 0.02f + 0.1f * growth, z + 0.05f,
                            0x4f8a32, color_mix(0x5f9a3a, 0x8cbc4a, growth));
                    }
                    break;
                case BUILDING_FRUIT_FARM:
                case BUILDING_OLIVE_FARM:
                    for (int i = 0; i < 4; i++) {
                        float x = x0 + (x1 - x0) * (0.25f + 0.5f * (i & 1));
                        float z = z0 + (z1 - z0) * (0.25f + 0.5f * (i >> 1));
                        color_t leaf = b->type == BUILDING_OLIVE_FARM ? 0x7a8a5a : 0x4f8a36;
                        small_tree(m, x, z, 0, 0.8f + 0.5f * growth, leaf);
                        if (growth > 0.6f && b->type == BUILDING_FRUIT_FARM) {
                            mesh_blob(m, x + 0.05f, 0.18f, z + 0.05f, 0.03f, 0.03f, 0.03f, 0xd0702e);
                        }
                    }
                    break;
                case BUILDING_VINES_FARM:
                    for (int r = 0; r < 3; r++) {
                        float z = z0 + (z1 - z0) * (r + 0.5f) / 3;
                        mesh_box(m, x0 + 0.05f, 0, z - 0.02f, x1 - 0.05f, 0.22f, z + 0.02f, WOOD, WOOD);
                        mesh_box(m, x0 + 0.05f, 0.08f, z - 0.06f, x1 - 0.05f, 0.08f + 0.14f * growth, z + 0.06f,
                            0x4f7a32, color_mix(0x5a8a3a, 0x6e3a6e, growth));
                    }
                    break;
                case BUILDING_PIG_FARM:
                default:
                    mesh_flat(m, x0, z0, x1, z1, 0.014f, 0x7a5a3a);
                    mesh_box(m, x0, 0, z0, x1, 0.1f, z0 + 0.02f, WOOD, WOOD);
                    if ((hash(seed + tx * 3 + ty) & 3) != 0 && growth > 0.2f) {
                        mesh_blob(m, (x0 + x1) / 2, 0.07f, (z0 + z1) / 2, 0.1f, 0.06f, 0.06f, 0xe0a0a0);
                    }
                    break;
            }
        }
    }
}

static void raw_material(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    switch (b->type) {
        case BUILDING_MARBLE_QUARRY:
            mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.01f, 0xc8c4bc);
            for (int i = 0; i < 6; i++) {
                float x = 0.3f + 1.4f * rnd(seed, i), z = 0.3f + 1.4f * rnd(seed, i + 10);
                mesh_box_c(m, x, z, 0.1f, 0.08f, 0, 0.08f + 0.1f * rnd(seed, i + 20), MARBLE_SHADE, MARBLE);
            }
            mesh_box(m, 1.4f, 0, 0.1f, 1.9f, 0.5f, 0.6f, WOOD, WOOD);
            mesh_box(m, 1.6f, 0.5f, 0.3f, 1.65f, 0.75f, 0.35f, WOOD_DARK, WOOD_DARK);
            break;
        case BUILDING_IRON_MINE:
            mesh_pyramid(m, 0.1f, 0.1f, 1.9f, 1.6f, 0, 0.55f, 0x6a645c);
            mesh_box(m, 0.75f, 0, 1.4f, 1.25f, 0.35f, 1.65f, WOOD_DARK, WOOD_DARK);
            mesh_box(m, 0.85f, 0, 1.64f, 1.15f, 0.26f, 1.66f, 0x1e1a18, 0x1e1a18);
            crates(m, 1.3f, 1.5f, 1.9f, 1.9f, 3, resource_color(RESOURCE_IRON), seed);
            break;
        case BUILDING_TIMBER_YARD:
            house_block(m, INSET, INSET, 0.9f, 0.9f, 0, 0.32f, WOOD, THATCH, ROOF_GABLE_X, 0.18f);
            for (int r = 0; r < 4; r++) {
                for (int i = 0; i < 3 - (r & 1); i++) {
                    float z = 1.05f + 0.1f * i + 0.05f * (r & 1);
                    mesh_box(m, 0.2f, 0.06f * r, z, 1.8f, 0.06f * (r + 1), z + 0.08f, 0x8a6238, 0xb08a58);
                }
            }
            break;
        case BUILDING_CLAY_PIT:
        default:
            mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.01f, 0x9a5a3a);
            mesh_box(m, 0.4f, 0, 0.4f, 1.3f, 0.02f, 1.3f, CLAY, 0x5a7a9a);
            house_block(m, 1.3f, 1.3f, 1.9f, 1.9f, 0, 0.28f, MUDBRICK, THATCH, ROOF_GABLE_Z, 0.15f);
            break;
    }
}

static void workshop(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    workshop_building(m, 2, PLASTER_WARM, TERRACOTTA, seed);
    switch (b->type) {
        case BUILDING_WINE_WORKSHOP:
            for (int i = 0; i < 3; i++) {
                mesh_cylinder(m, 1.5f, 0.4f + 0.45f * i, 0.13f, 0, 0.28f, 8, resource_color(RESOURCE_WINE), WOOD_DARK);
            }
            break;
        case BUILDING_OIL_WORKSHOP:
            for (int i = 0; i < 4; i++) {
                mesh_cone(m, 1.45f + 0.18f * (i & 1), 0.5f + 0.35f * i, 0.08f, 0.22f, 0, 6, CLAY);
                mesh_cylinder(m, 1.45f + 0.18f * (i & 1), 0.5f + 0.35f * i, 0.08f, 0.22f, 0.32f, 6, CLAY, CLAY);
            }
            break;
        case BUILDING_WEAPONS_WORKSHOP:
            chimney_smoke_stack(m, 0.3f, 0.3f, 0.4f, 0.35f);
            mesh_box_c(m, 1.5f, 1.0f, 0.12f, 0.08f, 0, 0.18f, IRON, IRON);
            crates(m, 1.3f, 1.3f, 1.9f, 1.9f, 3, resource_color(RESOURCE_WEAPONS), seed);
            break;
        case BUILDING_FURNITURE_WORKSHOP:
            for (int r = 0; r < 3; r++) {
                mesh_box(m, 1.3f, 0.04f * r, 0.3f, 1.85f, 0.04f * (r + 1), 1.0f, 0x9a6a3a, 0xb8875a);
            }
            crates(m, 1.3f, 1.2f, 1.9f, 1.9f, 3, resource_color(RESOURCE_FURNITURE), seed);
            break;
        case BUILDING_POTTERY_WORKSHOP:
        default:
            mesh_dome(m, 1.55f, 0.6f, 0.28f, 0, 0.35f, 8, CLAY);
            chimney_smoke_stack(m, 1.55f, 0.6f, 0.3f, 0.15f);
            crates(m, 1.3f, 1.2f, 1.9f, 1.9f, 4, resource_color(RESOURCE_POTTERY), seed);
            break;
    }
}

static void water_building(mesh *m, const building *b)
{
    int size = b->size;
    // modelled with the water on the north side (z = 0); the caller turns it
    float deck = 0.12f;
    mesh_box(m, INSET, -0.25f, INSET, size - INSET, deck, size - INSET, WOOD_DARK, WOOD);
    for (int i = 0; i <= size * 2; i++) {
        float x = INSET + (size - 2 * INSET) * i / (size * 2);
        mesh_box_c(m, x, INSET, 0.03f, 0.03f, -0.3f, deck + 0.05f, WOOD_DARK, WOOD_DARK);
    }
    switch (b->type) {
        case BUILDING_DOCK:
            house_block(m, 0.3f, size - 1.1f, size - 0.3f, size - 0.2f, deck, 0.4f, PLASTER_WARM, TERRACOTTA, ROOF_GABLE_X, 0.22f);
            // crane
            mesh_box_c(m, size / 2.0f, 0.5f, 0.05f, 0.05f, deck, deck + 0.9f, WOOD, WOOD);
            mesh_box(m, size / 2.0f - 0.03f, deck + 0.85f, 0.1f, size / 2.0f + 0.03f, deck + 0.9f, 0.9f, WOOD, WOOD);
            crates(m, 0.3f, 0.9f, 1.2f, 1.6f, 4, resource_color((b->id % 15) + 1), (unsigned int) b->id);
            break;
        case BUILDING_WHARF:
            house_block(m, 0.9f, 1.0f, 1.9f, 1.9f, deck, 0.32f, WOOD, THATCH, ROOF_GABLE_X, 0.18f);
            mesh_box(m, 0.15f, deck, 1.2f, 0.7f, deck + 0.05f, 1.8f, 0x8a8070, 0x8a8070); // nets
            break;
        case BUILDING_SHIPYARD:
        default:
            // hull on the slipway
            mesh_box(m, 0.5f, deck, 0.2f, 1.5f, deck + 0.25f, 1.6f, WOOD, WOOD_DARK);
            for (int i = 0; i < 5; i++) {
                float z = 0.3f + 0.28f * i;
                mesh_box(m, 0.45f, deck, z, 1.55f, deck + 0.4f, z + 0.04f, WOOD_DARK, WOOD_DARK);
            }
            break;
    }
}

static void granary(mesh *m)
{
    mesh_box(m, INSET, 0, INSET, 3 - INSET, 0.15f, 3 - INSET, STONE, PAVING);
    house_block(m, 0.15f, 0.15f, 2.85f, 1.25f, 0.15f, 0.55f, PLASTER_WARM, TERRACOTTA, ROOF_GABLE_X, 0.3f);
    house_block(m, 0.15f, 1.75f, 2.85f, 2.85f, 0.15f, 0.55f, PLASTER_WARM, TERRACOTTA, ROOF_GABLE_X, 0.3f);
    mesh_box(m, 1.2f, 0.15f, 1.25f, 1.8f, 0.6f, 1.75f, PLASTER, TERRACOTTA);
    add_windows(m, 0.15f, 0.15f, 2.85f, 1.25f, 0.15f, 1, 0.55f, 0.45f);
    add_windows(m, 0.15f, 1.75f, 2.85f, 2.85f, 0.15f, 1, 0.55f, 0.45f);
}

static void warehouse_space(mesh *m, const building *b)
{
    mesh_flat(m, 0.02f, 0.02f, 0.98f, 0.98f, 0.012f, PAVING);
    int loads = b->loads_stored;
    if (loads > 0 && b->subtype.warehouse_resource_id > 0) {
        int count = (loads + 3) / 4;
        crates(m, 0.12f, 0.12f, 0.88f, 0.88f, count, resource_color(b->subtype.warehouse_resource_id),
            (unsigned int) b->id);
    }
}

static void warehouse(mesh *m)
{
    house_block(m, 0.05f, 0.05f, 0.95f, 0.95f, 0, 0.55f, PLASTER_WARM, TERRACOTTA, ROOF_HIP, 0.25f);
    add_door(m, 0.5f, 0.955f, 0, 1);
}

static void market(mesh *m, unsigned int seed)
{
    static const color_t awnings[] = {0xb03a2e, 0x3b5ba8, 0xd9b23c, 0x4f8a36, 0xd0702e, 0x8a3a8a};
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.012f, PAVING);
    for (int i = 0; i < 4; i++) {
        float x = 0.15f + (i & 1) * 0.95f;
        float z = 0.15f + (i >> 1) * 0.95f;
        mesh_box(m, x, 0, z, x + 0.7f, 0.12f, z + 0.5f, WOOD, WOOD);
        crates(m, x + 0.05f, z + 0.05f, x + 0.65f, z + 0.45f, 3, resource_color(1 + (hash(seed + i) % 15)), seed + i);
        mesh_columns(m, x + 0.02f, z + 0.02f, x + 0.68f, z + 0.02f, 2, 0.015f, 0, 0.35f, WOOD_DARK);
        mesh_gable_roof(m, x - 0.05f, z - 0.05f, x + 0.75f, z + 0.55f, 0.35f, 0.12f, 0,
            awnings[hash(seed * 3 + i) % 6], CANVAS);
    }
    mesh_cylinder(m, 1.0f, 1.0f, 0.12f, 0, 0.12f, 8, MARBLE, WATER);
}

int models_industry(mesh *out, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 747796405u;
    switch (b->type) {
        case BUILDING_MARKET: market(out, seed); return 2;
        case BUILDING_GRANARY: granary(out); return 2;
        case BUILDING_WAREHOUSE: warehouse(out); return 2;
        case BUILDING_WAREHOUSE_SPACE: warehouse_space(out, b); return 1;
        case BUILDING_SHIPYARD:
        case BUILDING_DOCK:
        case BUILDING_WHARF:
            water_building(out, b);
            {
                int water_side = b->type == BUILDING_DOCK ? b->data.dock.orientation : b->data.industry.orientation;
                return MODEL_FIXED_TURNS + (4 - (water_side & 3)) % 4;
            }
        case BUILDING_WHEAT_FARM: case BUILDING_VEGETABLE_FARM: case BUILDING_FRUIT_FARM:
        case BUILDING_OLIVE_FARM: case BUILDING_VINES_FARM: case BUILDING_PIG_FARM:
            farm(out, b);
            return 1;
        case BUILDING_MARBLE_QUARRY: case BUILDING_IRON_MINE:
        case BUILDING_TIMBER_YARD: case BUILDING_CLAY_PIT:
            raw_material(out, b);
            return 2;
        case BUILDING_WINE_WORKSHOP: case BUILDING_OIL_WORKSHOP: case BUILDING_WEAPONS_WORKSHOP:
        case BUILDING_FURNITURE_WORKSHOP: case BUILDING_POTTERY_WORKSHOP:
            workshop(out, b);
            return 2;
        default:
            return -1;
    }
}
