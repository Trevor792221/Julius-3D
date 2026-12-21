// Health, education, prefecture, engineers, water supply, native buildings and ruins

#include "models_internal.h"

static void well(mesh *m)
{
    mesh_cylinder(m, 0.5f, 0.5f, 0.2f, 0, 0.15f, 8, STONE, 0x1e2a3a);
    mesh_box_c(m, 0.33f, 0.5f, 0.02f, 0.02f, 0.15f, 0.4f, WOOD, WOOD);
    mesh_box_c(m, 0.67f, 0.5f, 0.02f, 0.02f, 0.15f, 0.4f, WOOD, WOOD);
    mesh_gable_roof(m, 0.25f, 0.3f, 0.75f, 0.7f, 0.4f, 0.12f, 0, THATCH, WOOD);
}

static void fountain(mesh *m)
{
    mesh_cylinder(m, 0.5f, 0.5f, 0.38f, 0, 0.1f, 10, MARBLE, WATER);
    mesh_cylinder(m, 0.5f, 0.5f, 0.06f, 0.1f, 0.35f, 6, MARBLE, MARBLE);
    mesh_cylinder(m, 0.5f, 0.5f, 0.14f, 0.3f, 0.34f, 8, MARBLE, WATER);
    mesh_blob(m, 0.5f, 0.42f, 0.5f, 0.04f, 0.06f, 0.04f, 0x9ac8e8);
}

static void reservoir(mesh *m)
{
    mesh_box(m, INSET, 0, INSET, 3 - INSET, 0.6f, 3 - INSET, STONE, STONE);
    mesh_flat(m, 0.3f, 0.3f, 2.7f, 2.7f, 0.58f, WATER);
    // water on top must cover the box top: draw slightly above
    mesh_flat(m, 0.3f, 0.3f, 2.7f, 2.7f, 0.605f, WATER);
    crenellations(m, INSET, INSET, 3 - INSET, 3 - INSET, 0.6f, STONE_DARK);
}

static void native_hut(mesh *m, float cx, float cz, float r)
{
    mesh_cylinder(m, cx, cz, r, 0, r * 0.9f, 8, MUDBRICK, 0);
    mesh_cone(m, cx, cz, r * 1.15f, r * 0.9f, r * 2.0f, 8, THATCH);
}

static void bathhouse(mesh *m)
{
    mesh_box(m, INSET, 0, INSET, 2 - INSET, 0.08f, 2 - INSET, MARBLE_SHADE, MARBLE_SHADE);
    house_block(m, 0.1f, 0.1f, 1.9f, 1.0f, 0.08f, 0.5f, PLASTER, TERRACOTTA, ROOF_FLAT, 0);
    mesh_dome(m, 1.0f, 0.55f, 0.4f, 0.58f, 0.3f, 10, 0x9aa8a0);
    add_windows(m, 0.1f, 0.1f, 1.9f, 1.0f, 0.08f, 1, 0.5f, 0.35f);
    mesh_box(m, 0.25f, 0.0f, 1.15f, 1.75f, 0.1f, 1.8f, MARBLE, 0x5aa0c8);
    mesh_columns(m, 0.2f, 1.88f, 1.8f, 1.88f, 5, 0.025f, 0.08f, 0.45f, MARBLE);
}

static void burning_ruin(mesh *m, const building *b)
{
    unsigned int seed = (unsigned int) b->id;
    mesh_flat(m, 0.02f, 0.02f, 0.98f, 0.98f, 0.012f, 0x3a3430);
    for (int i = 0; i < 4; i++) {
        float x = 0.2f + 0.6f * rnd(seed, i), z = 0.2f + 0.6f * rnd(seed, i + 5);
        mesh_box_c(m, x, z, 0.12f, 0.025f, 0, 0.05f + 0.1f * rnd(seed, i + 9), 0x2a2420, 0x2a2420);
    }
}

static void rubble_building(mesh *m, const building *b)
{
    model_rubble(m, 0.5f, 0.5f, (unsigned int) b->id);
}

int models_services(mesh *out, const building *b)
{
    unsigned int seed = (unsigned int) b->id * 747796405u;
    switch (b->type) {
        case BUILDING_DOCTOR: small_service(out, MARBLE, TERRACOTTA, 0x4f8a36, seed); return 2;
        case BUILDING_HOSPITAL:
            colonnade_building(out, 3, 0.55f, MARBLE, TERRACOTTA);
            banner(out, 0.2f, 2.8f, 0, 0.7f, 0x4f8a36);
            return 2;
        case BUILDING_BATHHOUSE: bathhouse(out); return 2;
        case BUILDING_BARBER: small_service(out, PLASTER, TERRACOTTA, 0x3b5ba8, seed); return 2;
        case BUILDING_SCHOOL:
            workshop_building(out, 2, PLASTER, TERRACOTTA, seed);
            mesh_box(out, 1.35f, 0, 0.3f, 1.8f, 0.03f, 1.7f, SAND, SAND);
            return 2;
        case BUILDING_ACADEMY: colonnade_building(out, 3, 0.6f, MARBLE, 0x8e3f2c); return 2;
        case BUILDING_LIBRARY: colonnade_building(out, 2, 0.5f, MARBLE, TERRACOTTA); return 2;
        case BUILDING_PREFECTURE:
            small_service(out, PLASTER, TERRACOTTA, RED_CLOTH, seed);
            banner(out, 0.15f, 0.85f, 0, 0.6f, RED_CLOTH);
            return 2;
        case BUILDING_ENGINEERS_POST:
            small_service(out, PLASTER_WARM, SLATE, 0xd9b23c, seed);
            mesh_box(out, 0.75f, 0, 0.1f, 0.8f, 0.75f, 0.15f, WOOD, WOOD);
            mesh_box(out, 0.45f, 0.7f, 0.1f, 0.8f, 0.75f, 0.15f, WOOD, WOOD);
            return 2;
        case BUILDING_MISSION_POST:
            house_block(out, 0.2f, 0.2f, 1.8f, 1.3f, 0, 0.4f, MUDBRICK, TERRACOTTA, ROOF_GABLE_X, 0.2f);
            banner(out, 1.5f, 1.6f, 0, 0.7f, RED_CLOTH);
            return 2;
        case BUILDING_NATIVE_HUT: native_hut(out, 0.5f, 0.5f, 0.32f); return 2;
        case BUILDING_NATIVE_MEETING:
            native_hut(out, 1.0f, 1.0f, 0.6f);
            mesh_box_c(out, 1.6f, 1.6f, 0.02f, 0.02f, 0, 0.7f, WOOD, 0xb03a2e);
            return 2;
        case BUILDING_NATIVE_CROPS:
            mesh_flat(out, 0.04f, 0.04f, 0.96f, 0.96f, 0.012f, SOIL);
            for (int r = 0; r < 3; r++) {
                mesh_box(out, 0.1f, 0, 0.15f + 0.28f * r, 0.9f, 0.14f, 0.27f + 0.28f * r, 0x7a9a3a, 0xc8b04a);
            }
            return 2;
        case BUILDING_RESERVOIR: reservoir(out); return 2;
        case BUILDING_FOUNTAIN: fountain(out); return 2;
        case BUILDING_WELL: well(out); return 2;
        case BUILDING_BURNING_RUIN: burning_ruin(out, b); return 2;
        default:
            if (b->state == BUILDING_STATE_RUBBLE) {
                rubble_building(out, b);
                return 2;
            }
            return -1;
    }
}
