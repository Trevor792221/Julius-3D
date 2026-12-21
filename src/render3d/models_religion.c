// Temples, oracle, statues, triumphal arch, forum, senate and governor's houses

#include "models_internal.h"

static void temple(mesh *m, int size, color_t accent, int large)
{
    float x0 = INSET + 0.05f, z0 = INSET + 0.05f, x1 = size - INSET - 0.05f, z1 = size - INSET - 0.05f;
    float podium = large ? 0.18f : 0.12f;
    mesh_steps(m, x0, z0, x1, z1, 0, 3, podium / 3, 0.04f, MARBLE_SHADE);
    float px0 = x0 + 0.12f, pz0 = z0 + 0.12f, px1 = x1 - 0.12f, pz1 = z1 - 0.12f;
    float col_h = large ? 0.75f : 0.55f;
    // cella at the back, portico of columns at the front (+z)
    float front = pz0 + (pz1 - pz0) * (large ? 0.3f : 0.45f);
    mesh_box(m, px0 + 0.1f, podium, pz0 + 0.05f, px1 - 0.1f, podium + col_h, front, MARBLE, MARBLE);
    int columns = large ? 6 : 4;
    mesh_columns(m, px0 + 0.03f, pz1 - 0.03f, px1 - 0.03f, pz1 - 0.03f, columns, 0.035f, podium, podium + col_h, MARBLE);
    mesh_columns(m, px0 + 0.03f, (front + pz1) / 2, px1 - 0.03f, (front + pz1) / 2, columns, 0.035f,
        podium, podium + col_h, MARBLE);
    if (large) {
        int side = 5;
        mesh_columns(m, px0 + 0.03f, pz0 + 0.03f, px0 + 0.03f, pz1 - 0.03f, side, 0.035f, podium, podium + col_h, MARBLE);
        mesh_columns(m, px1 - 0.03f, pz0 + 0.03f, px1 - 0.03f, pz1 - 0.03f, side, 0.035f, podium, podium + col_h, MARBLE);
    }
    // entablature and roof
    float top = podium + col_h;
    mesh_box(m, px0 - 0.02f, top, pz0 - 0.02f, px1 + 0.02f, top + 0.07f, pz1 + 0.02f, MARBLE_SHADE, MARBLE);
    mesh_box(m, px0 - 0.02f, top + 0.05f, pz1 - 0.01f, px1 + 0.02f, top + 0.07f, pz1 + 0.03f, accent, accent);
    mesh_gable_roof(m, px0 - 0.04f, pz0 - 0.04f, px1 + 0.04f, pz1 + 0.04f, top + 0.07f, large ? 0.28f : 0.2f, 1,
        color_mix(TERRACOTTA, accent, 0.35f), MARBLE);
    // altar in front
    mesh_box_c(m, size / 2.0f, z1 - 0.02f, 0.06f, 0.04f, 0, 0.08f, MARBLE_SHADE, accent);
    (void) x0;
}

static void oracle(mesh *m)
{
    float c = 1.0f;
    mesh_cylinder(m, c, c, 0.75f, 0, 0.08f, 12, MARBLE_SHADE, MARBLE_SHADE);
    mesh_cylinder(m, c, c, 0.65f, 0.08f, 0.14f, 12, MARBLE_SHADE, MARBLE);
    for (int i = 0; i < 10; i++) {
        float a = (float) (2 * M_PI * i / 10);
        mesh_box_c(m, c + 0.55f * cosf(a), c + 0.55f * sinf(a), 0.03f, 0.03f, 0.14f, 0.7f, MARBLE, MARBLE);
    }
    mesh_cylinder(m, c, c, 0.3f, 0.14f, 0.7f, 8, MARBLE, MARBLE);
    mesh_cylinder(m, c, c, 0.62f, 0.7f, 0.78f, 12, MARBLE_SHADE, MARBLE_SHADE);
    mesh_dome(m, c, c, 0.6f, 0.78f, 0.35f, 12, 0x9a8a6a);
    mesh_cone(m, c, c, 0.05f, 1.12f, 1.25f, 6, GOLD);
}

static void senate(mesh *m)
{
    mesh_steps(m, INSET, INSET, 5 - INSET, 5 - INSET, 0, 3, 0.06f, 0.08f, MARBLE_SHADE);
    float y = 0.18f;
    // main hall
    mesh_box(m, 0.6f, y, 0.5f, 4.4f, y + 0.9f, 3.6f, MARBLE, MARBLE);
    add_windows(m, 0.6f, 0.5f, 4.4f, 3.6f, y, 2, 0.45f, 0.4f);
    // portico
    mesh_columns(m, 0.7f, 4.4f, 4.3f, 4.4f, 10, 0.05f, y, y + 0.9f, MARBLE);
    mesh_columns(m, 0.7f, 4.0f, 4.3f, 4.0f, 10, 0.05f, y, y + 0.9f, MARBLE);
    mesh_box(m, 0.55f, y + 0.9f, 3.6f, 4.45f, y + 1.0f, 4.55f, MARBLE_SHADE, MARBLE);
    mesh_gable_roof(m, 0.55f, 3.6f, 4.45f, 4.55f, y + 1.0f, 0.4f, 0, TERRACOTTA, MARBLE);
    mesh_box(m, 0.55f, y + 0.9f, 0.45f, 4.45f, y + 1.0f, 3.65f, MARBLE_SHADE, MARBLE);
    // dome
    mesh_cylinder(m, 2.5f, 2.0f, 1.0f, y + 1.0f, y + 1.25f, 14, MARBLE, MARBLE);
    mesh_dome(m, 2.5f, 2.0f, 1.0f, y + 1.25f, 0.8f, 14, 0x9aa8a0);
    mesh_cone(m, 2.5f, 2.0f, 0.08f, y + 2.05f, y + 2.3f, 6, GOLD);
    banner(m, 0.3f, 4.6f, 0, 1.1f, RED_CLOTH);
    banner(m, 4.7f, 4.6f, 0, 1.1f, RED_CLOTH);
}

static void forum(mesh *m)
{
    mesh_flat(m, INSET, INSET, 2 - INSET, 2 - INSET, 0.012f, MARBLE_SHADE);
    mesh_box(m, INSET, 0, INSET, 2 - INSET, 0.5f, 0.55f, PLASTER, PLASTER);
    mesh_gable_roof(m, INSET - 0.03f, INSET - 0.03f, 2 - INSET + 0.03f, 0.58f, 0.5f, 0.2f, 0, TERRACOTTA, PLASTER);
    mesh_columns(m, 0.15f, 1.85f, 1.85f, 1.85f, 6, 0.03f, 0, 0.5f, MARBLE);
    mesh_columns(m, 0.15f, 0.7f, 0.15f, 1.75f, 4, 0.03f, 0, 0.5f, MARBLE);
    mesh_columns(m, 1.85f, 0.7f, 1.85f, 1.75f, 4, 0.03f, 0, 0.5f, MARBLE);
    mesh_box(m, 0.08f, 0.5f, 0.6f, 1.92f, 0.56f, 1.92f, MARBLE_SHADE, MARBLE);
    statue_figure(m, 1.0f, 1.25f, 0.01f, 1.2f, BRONZE);
}

static void governor(mesh *m, int size, int level)
{
    float h = 0.5f + 0.1f * level;
    float x0 = INSET, z0 = INSET, x1 = size - INSET, z1 = size - INSET;
    mesh_flat(m, x0, z0, x1, z1, 0.012f, GRASS);
    float bx1 = x0 + size * 0.7f, bz1 = z0 + size * 0.6f;
    house_block(m, x0 + 0.1f, z0 + 0.1f, bx1, bz1, 0, h, MARBLE, TERRACOTTA, ROOF_HIP, 0.3f);
    add_windows(m, x0 + 0.1f, z0 + 0.1f, bx1, bz1, 0, level + 1, h / (level + 1), 0.3f);
    mesh_columns(m, x0 + 0.15f, bz1 + 0.06f, bx1 - 0.05f, bz1 + 0.06f, size * 2, 0.03f, 0, h, MARBLE);
    mesh_box(m, x0 + 0.08f, h, bz1 - 0.02f, bx1 + 0.02f, h + 0.05f, bz1 + 0.12f, MARBLE_SHADE, GOLD);
    for (int i = 0; i < size; i++) {
        small_tree(m, bx1 + 0.25f, z0 + 0.4f + i * (size - 0.8f) / size, 0, 1.4f, i & 1 ? LEAF : LEAF_DARK);
    }
    mesh_cylinder(m, (x0 + bx1) / 2, (bz1 + z1) / 2 + 0.1f, 0.2f, 0, 0.08f, 8, MARBLE, WATER);
    banner(m, x1 - 0.2f, z1 - 0.2f, 0, 0.8f, 0x6a2a8a);
}

static void statue(mesh *m, int size)
{
    float c = size / 2.0f;
    float pedestal = 0.12f * size;
    mesh_steps(m, c - 0.3f * size, c - 0.3f * size, c + 0.3f * size, c + 0.3f * size, 0, 2, pedestal / 2, 0.05f * size, MARBLE_SHADE);
    statue_figure(m, c, c, pedestal, 0.9f * size + 0.4f, size == 3 ? BRONZE : MARBLE);
    if (size >= 2) {
        for (int i = 0; i < 4; i++) {
            small_tree(m, (i & 1) ? size - 0.25f : 0.25f, (i & 2) ? size - 0.25f : 0.25f, 0, 1.0f, LEAF_DARK);
        }
    }
}

static void triumphal_arch(mesh *m)
{
    mesh_box(m, 0.2f, 0, 0.9f, 0.95f, 1.0f, 2.1f, MARBLE, MARBLE);
    mesh_box(m, 2.05f, 0, 0.9f, 2.8f, 1.0f, 2.1f, MARBLE, MARBLE);
    mesh_box(m, 0.2f, 1.0f, 0.9f, 2.8f, 1.45f, 2.1f, MARBLE_SHADE, MARBLE);
    mesh_box(m, 0.95f, 0.75f, 0.9f, 2.05f, 1.0f, 2.1f, MARBLE, MARBLE);
    mesh_box(m, 0.9f, 1.45f, 1.3f, 2.1f, 1.6f, 1.7f, BRONZE, BRONZE);
    statue_figure(m, 1.5f, 1.5f, 1.6f, 1.6f, BRONZE);
}

int models_religion(mesh *out, const building *b)
{
    int size = b->size > 0 ? b->size : 1;
    switch (b->type) {
        case BUILDING_SMALL_STATUE: statue(out, 1); return 2;
        case BUILDING_MEDIUM_STATUE: statue(out, 2); return 2;
        case BUILDING_LARGE_STATUE: statue(out, 3); return 2;
        case BUILDING_TRIUMPHAL_ARCH: triumphal_arch(out); return MODEL_FIXED_TURNS + models_passage_turns(b);
        case BUILDING_SMALL_TEMPLE_CERES: case BUILDING_SMALL_TEMPLE_NEPTUNE:
        case BUILDING_SMALL_TEMPLE_MERCURY: case BUILDING_SMALL_TEMPLE_MARS:
        case BUILDING_SMALL_TEMPLE_VENUS:
            temple(out, size, god_color(b->type), 0);
            return 2;
        case BUILDING_LARGE_TEMPLE_CERES: case BUILDING_LARGE_TEMPLE_NEPTUNE:
        case BUILDING_LARGE_TEMPLE_MERCURY: case BUILDING_LARGE_TEMPLE_MARS:
        case BUILDING_LARGE_TEMPLE_VENUS:
            temple(out, size, god_color(b->type), 1);
            return 2;
        case BUILDING_ORACLE: oracle(out); return 2;
        case BUILDING_GOVERNORS_HOUSE: governor(out, size, 0); return 2;
        case BUILDING_GOVERNORS_VILLA: governor(out, size, 1); return 2;
        case BUILDING_GOVERNORS_PALACE: governor(out, size, 2); return 2;
        case BUILDING_SENATE_1_UNUSED:
        case BUILDING_SENATE:
            senate(out); return 2;
        case BUILDING_FORUM:
        case BUILDING_FORUM_2_UNUSED:
            forum(out); return 2;
        default:
            return -1;
    }
}
