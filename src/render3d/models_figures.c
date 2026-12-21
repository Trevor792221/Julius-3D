// Walkers, animals, carts and boats

#include "models_internal.h"

typedef struct {
    color_t tunic;
    color_t legs;
    color_t head;      // skin
    color_t hat;       // 0 = none
    color_t shield;    // 0 = none
    int weapon;        // 0 none, 1 spear, 2 sword, 3 staff/tool
    float scale;
    int robe;          // long robe instead of legs
    int bundle;        // carries a bundle on the back
} humanoid_look;

static void humanoid(mesh *m, const humanoid_look *look, int pose)
{
    float s = look->scale;
    float step = 0;
    if (pose == 1) {
        step = 0.035f;
    } else if (pose == 3) {
        step = -0.035f;
    }
    float leg_top = 0.15f * s;
    if (look->robe) {
        mesh_box(m, -0.05f * s, 0, -0.05f * s, 0.05f * s, 0.26f * s, 0.05f * s, look->tunic, look->tunic);
    } else {
        // legs, swinging along x (the walking direction)
        mesh_box(m, -0.018f * s + step * s, 0, -0.04f * s, 0.018f * s + step * s, leg_top, -0.006f * s,
            look->legs, look->legs);
        mesh_box(m, -0.018f * s - step * s, 0, 0.006f * s, 0.018f * s - step * s, leg_top, 0.04f * s,
            look->legs, look->legs);
        mesh_box(m, -0.035f * s, leg_top - 0.03f * s, -0.048f * s, 0.035f * s, leg_top + 0.11f * s, 0.048f * s,
            look->tunic, look->tunic);
    }
    float torso_top = 0.28f * s;
    mesh_box(m, -0.032f * s, 0.2f * s, -0.05f * s, 0.032f * s, torso_top, 0.05f * s, look->tunic, look->tunic);
    // arms
    mesh_box(m, -0.015f * s - step * s, 0.15f * s, -0.072f * s, 0.015f * s - step * s, 0.27f * s, -0.05f * s,
        look->head, look->head);
    mesh_box(m, -0.015f * s + step * s, 0.15f * s, 0.05f * s, 0.015f * s + step * s, 0.27f * s, 0.072f * s,
        look->head, look->head);
    // head
    mesh_blob(m, 0, torso_top + 0.04f * s, 0, 0.032f * s, 0.04f * s, 0.032f * s, look->head);
    if (look->hat) {
        mesh_dome(m, 0, 0, 0.036f * s, torso_top + 0.05f * s, 0.035f * s, 6, look->hat);
    }
    if (look->shield) {
        mesh_box(m, -0.03f * s, 0.12f * s, -0.1f * s, 0.03f * s, 0.27f * s, -0.08f * s, look->shield, look->shield);
    }
    if (look->weapon == 1) {
        mesh_box(m, 0.0f, 0.05f * s, 0.075f * s, 0.012f * s, 0.45f * s, 0.087f * s, WOOD, WOOD);
        mesh_pyramid(m, -0.006f * s, 0.075f * s, 0.018f * s, 0.087f * s, 0.45f * s, 0.05f * s, IRON);
    } else if (look->weapon == 2) {
        mesh_box(m, 0.02f * s, 0.15f * s, 0.07f * s, 0.11f * s, 0.165f * s, 0.08f * s, 0xc8c8d0, 0xc8c8d0);
    } else if (look->weapon == 3) {
        mesh_box(m, 0.04f * s, 0, 0.075f * s, 0.052f * s, 0.32f * s, 0.087f * s, WOOD, WOOD);
    }
    if (look->bundle) {
        mesh_box(m, -0.09f * s, 0.18f * s, -0.04f * s, -0.03f * s, 0.3f * s, 0.04f * s, 0x9a7a4a, 0xa8885a);
    }
}

static void quadruped(mesh *m, color_t body, color_t legs, float length, float height, int pose, int long_neck)
{
    float step = pose == 1 ? 0.02f : (pose == 3 ? -0.02f : 0);
    float l = length, h = height;
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? l * 0.35f : -l * 0.35f;
        float z = (i & 2) ? h * 0.15f : -h * 0.15f;
        float sx = ((i == 0 || i == 3) ? step : -step);
        mesh_box_c(m, x + sx, z, 0.015f + l * 0.03f, 0.015f + l * 0.03f, 0, h * 0.5f, legs, legs);
    }
    mesh_blob(m, 0, h * 0.65f, 0, l * 0.5f, h * 0.25f, h * 0.22f, body);
    float neck_y = long_neck ? h * 1.1f : h * 0.85f;
    mesh_blob(m, l * 0.55f, neck_y, 0, l * 0.16f, h * 0.13f, h * 0.12f, body);
}

static void cart(mesh *m, color_t load, float scale)
{
    float s = scale;
    mesh_box(m, 0.08f * s, 0.07f * s, -0.07f * s, 0.26f * s, 0.15f * s, 0.07f * s, WOOD, WOOD);
    mesh_cylinder(m, 0.17f * s, -0.08f * s, 0.06f * s, 0, 0.01f, 6, WOOD_DARK, 0);
    mesh_box(m, 0.11f * s, 0.01f, -0.085f * s, 0.23f * s, 0.12f * s, -0.075f * s, WOOD_DARK, WOOD_DARK);
    mesh_box(m, 0.11f * s, 0.01f, 0.075f * s, 0.23f * s, 0.12f * s, 0.085f * s, WOOD_DARK, WOOD_DARK);
    if (load) {
        mesh_box(m, 0.1f * s, 0.15f * s, -0.055f * s, 0.24f * s, 0.23f * s, 0.055f * s, color_scale(load, 0.85f), load);
    }
}

static void boat(mesh *m, color_t hull, color_t sail, float length, int has_sail)
{
    float l = length;
    float w = l * 0.28f;
    vec3 inside = v3(0, 0.05f, 0);
    // hull: box with pointed bow
    mesh_box(m, -l * 0.5f, -0.04f, -w, l * 0.3f, 0.1f, w, hull, color_scale(hull, 1.2f));
    mesh_tri_out(m, v3(l * 0.3f, 0.1f, -w), v3(l * 0.3f, 0.1f, w), v3(l * 0.55f, 0.1f, 0), v3(0, -1, 0), color_scale(hull, 1.2f));
    mesh_quad_out(m, v3(l * 0.3f, -0.04f, -w), v3(l * 0.55f, -0.04f, 0), v3(l * 0.55f, 0.1f, 0), v3(l * 0.3f, 0.1f, -w), inside, hull);
    mesh_quad_out(m, v3(l * 0.3f, -0.04f, w), v3(l * 0.55f, -0.04f, 0), v3(l * 0.55f, 0.1f, 0), v3(l * 0.3f, 0.1f, w), inside, hull);
    if (has_sail) {
        mesh_box_c(m, 0, 0, 0.015f, 0.015f, 0.1f, 0.1f + l * 0.9f, WOOD_DARK, WOOD_DARK);
        mesh_box(m, -0.01f, 0.2f + l * 0.1f, -w * 1.3f, 0.01f, 0.1f + l * 0.85f, w * 1.3f, sail, sail);
    }
}

static color_t enemy_tunic(int type)
{
    switch (type) {
        case FIGURE_ENEMY43_SPEAR: return 0x5a6a3a;
        case FIGURE_ENEMY44_SWORD: return 0x3a5a7a;
        case FIGURE_ENEMY45_SWORD: return 0x6a4a2a;
        case FIGURE_ENEMY49_FAST_SWORD: return 0x7a3a5a;
        case FIGURE_ENEMY50_SWORD: return 0x4a6a6a;
        case FIGURE_ENEMY51_SPEAR: return 0x8a7a3a;
        case FIGURE_ENEMY53_AXE: return 0x5a3a2a;
        case FIGURE_ENEMY54_GLADIATOR: return 0x8a5a3a;
        default: return 0x6a5a4a;
    }
}

unsigned int model_figure_key(const figure *f, int pose)
{
    unsigned int key = (unsigned int) f->type;
    key = key * 64 + (unsigned int) (f->resource_id & 31);
    key = key * 4 + (unsigned int) (pose & 3);
    key = key * 4 + (unsigned int) (f->loads_sold_or_carrying ? 1 : 0);
    return key + 1;
}

int model_figure(mesh *out, const figure *f, int pose)
{
    humanoid_look look = {0x9a7a5a, SKIN, SKIN, 0, 0, 0, 1.0f, 0, 0};
    switch (f->type) {
        case FIGURE_NONE:
        case FIGURE_MAP_FLAG:
            if (f->type == FIGURE_MAP_FLAG) {
                mesh_box_c(out, 0, 0, 0.012f, 0.012f, 0, 0.6f, WOOD_DARK, WOOD_DARK);
                mesh_box(out, 0.012f, 0.42f, -0.005f, 0.2f, 0.58f, 0.005f, RED_CLOTH, RED_CLOTH);
                out->double_sided = 1;
                return 1;
            }
            return 0;
        case FIGURE_IMMIGRANT:
            look.tunic = 0x8a6a4a;
            look.bundle = 1;
            break;
        case FIGURE_EMIGRANT:
            look.tunic = 0x6a5a4a;
            look.bundle = 1;
            break;
        case FIGURE_HOMELESS:
            look.tunic = 0x6a6a6a;
            look.legs = 0x9a8070;
            break;
        case FIGURE_CART_PUSHER:
        case FIGURE_WAREHOUSEMAN:
        case FIGURE_DOCKER:
        case FIGURE_NATIVE_TRADER:
            look.tunic = 0x9a8a6a;
            humanoid(out, &look, pose);
            cart(out, f->resource_id ? resource_color(f->resource_id) : 0, 1.0f);
            return 1;
        case FIGURE_LABOR_SEEKER: look.tunic = 0x5a8ac8; break;
        case FIGURE_TAX_COLLECTOR: look.tunic = 0x7a4a8a; look.weapon = 3; break;
        case FIGURE_ENGINEER: look.tunic = 0x8a6a3a; look.hat = 0xd9b23c; look.weapon = 3; break;
        case FIGURE_PREFECT: look.tunic = 0xa83232; look.hat = BRONZE; break;
        case FIGURE_FORT_LEGIONARY:
        case FIGURE_TOWER_SENTRY:
            look.tunic = 0xa83232; look.hat = BRONZE; look.shield = 0xb03a2e; look.weapon = 2;
            break;
        case FIGURE_FORT_JAVELIN:
            look.tunic = 0xb05a3a; look.hat = BRONZE; look.weapon = 1;
            break;
        case FIGURE_ENEMY_CAESAR_LEGIONARY:
            look.tunic = 0x8a2a2a; look.hat = 0xc8c8d0; look.shield = 0x3a3a8a; look.weapon = 2;
            break;
        case FIGURE_ENEMY_CAESAR_JAVELIN:
            look.tunic = 0x8a2a2a; look.hat = 0xc8c8d0; look.weapon = 1;
            break;
        case FIGURE_FORT_MOUNTED:
        case FIGURE_ENEMY_CAESAR_MOUNTED:
        case FIGURE_ENEMY52_MOUNTED_ARCHER:
            quadruped(out, 0x7a5030, 0x5a3a20, 0.36f, 0.3f, pose, 1);
            look.tunic = f->type == FIGURE_ENEMY52_MOUNTED_ARCHER ? enemy_tunic(f->type) : 0xa83232;
            look.hat = BRONZE;
            look.scale = 0.8f;
            {
                mesh rider;
                mesh_init(&rider);
                humanoid(&rider, &look, 0);
                mesh_append(out, &rider, 0, 0.2f, 0);
                mesh_free(&rider);
            }
            return 1;
        case FIGURE_FORT_STANDARD:
            mesh_box_c(out, 0, 0, 0.015f, 0.015f, 0, 0.9f, WOOD_DARK, WOOD_DARK);
            mesh_box(out, -0.08f, 0.75f, -0.01f, 0.08f, 0.78f, 0.01f, GOLD, GOLD);
            mesh_blob(out, 0, 0.85f, 0, 0.05f, 0.04f, 0.03f, GOLD);
            mesh_box(out, -0.07f, 0.5f, -0.005f, 0.07f, 0.74f, 0.005f, RED_CLOTH, RED_CLOTH);
            return 1;
        case FIGURE_ACTOR: look.tunic = 0xd9b23c; break;
        case FIGURE_GLADIATOR:
        case FIGURE_ENEMY54_GLADIATOR:
            look.tunic = 0x8a5a3a; look.hat = BRONZE; look.shield = BRONZE; look.weapon = 2;
            break;
        case FIGURE_LION_TAMER:
            humanoid(out, &look, pose);
            {
                mesh lion;
                mesh_init(&lion);
                quadruped(&lion, 0xc89a50, 0xb08a40, 0.32f, 0.22f, pose, 0);
                mesh_append(out, &lion, 0.25f, 0, 0.12f);
                mesh_free(&lion);
            }
            return 1;
        case FIGURE_CHARIOTEER:
        case FIGURE_HIPPODROME_HORSES:
        case FIGURE_ENEMY48_CHARIOT:
            quadruped(out, 0x6a4028, 0x4a2a18, 0.34f, 0.3f, pose, 1);
            mesh_box(out, -0.42f, 0.06f, -0.1f, -0.2f, 0.2f, 0.1f, f->type == FIGURE_ENEMY48_CHARIOT ? 0x5a5a3a : RED_CLOTH, WOOD);
            mesh_cylinder(out, -0.32f, -0.12f, 0.08f, 0, 0.01f, 6, WOOD_DARK, 0);
            return 1;
        case FIGURE_TRADE_CARAVAN:
        case FIGURE_TRADE_CARAVAN_DONKEY:
            quadruped(out, 0x8a7a6a, 0x6a5a4a, 0.3f, 0.25f, pose, 0);
            mesh_box(out, -0.1f, 0.2f, -0.1f, 0.1f, 0.3f, 0.1f, 0xa8885a, 0xb8986a);
            return 1;
        case FIGURE_PROTESTER: look.tunic = 0x7a7a6a; break;
        case FIGURE_CRIMINAL: look.tunic = 0x3a3a3a; look.legs = 0x5a4a3a; break;
        case FIGURE_RIOTER: look.tunic = 0x4a3a3a; look.weapon = 3; break;
        case FIGURE_MARKET_TRADER:
        case FIGURE_MARKET_BUYER:
            look.tunic = 0x4f8a36; look.bundle = f->type == FIGURE_MARKET_BUYER;
            break;
        case FIGURE_PRIEST: look.tunic = 0xeae6dc; look.robe = 1; break;
        case FIGURE_SCHOOL_CHILD: look.tunic = 0xc8b48a; look.scale = 0.7f; break;
        case FIGURE_TEACHER: look.tunic = 0x3b5ba8; look.robe = 1; break;
        case FIGURE_LIBRARIAN: look.tunic = 0x2a3a6a; look.robe = 1; break;
        case FIGURE_BARBER: look.tunic = 0xe0e0e0; break;
        case FIGURE_BATHHOUSE_WORKER: look.tunic = 0x8ac0e0; break;
        case FIGURE_DOCTOR:
        case FIGURE_SURGEON:
            look.tunic = 0xe8e8e0; look.robe = 1;
            break;
        case FIGURE_WORKER: look.tunic = 0x8a7050; look.weapon = 3; break;
        case FIGURE_PATRICIAN: look.tunic = 0xf0ece0; look.robe = 1; look.hat = 0; break;
        case FIGURE_INDIGENOUS_NATIVE: look.tunic = 0xa8804a; look.legs = 0xb07a50; look.head = 0xb07a50; look.weapon = 1; break;
        case FIGURE_MISSIONARY: look.tunic = 0x6a4a2a; look.robe = 1; break;
        case FIGURE_DELIVERY_BOY: look.tunic = 0xa89070; look.scale = 0.75f; look.bundle = 1; break;
        case FIGURE_ENEMY43_SPEAR: case FIGURE_ENEMY51_SPEAR:
            look.tunic = enemy_tunic(f->type); look.weapon = 1; look.shield = 0x8a6a3a;
            break;
        case FIGURE_ENEMY44_SWORD: case FIGURE_ENEMY45_SWORD: case FIGURE_ENEMY49_FAST_SWORD:
        case FIGURE_ENEMY50_SWORD:
            look.tunic = enemy_tunic(f->type); look.weapon = 2; look.shield = 0x6a5a3a; look.hat = 0x7a7a7a;
            break;
        case FIGURE_ENEMY53_AXE:
            look.tunic = enemy_tunic(f->type); look.weapon = 3; look.hat = 0x7a6a5a;
            break;
        case FIGURE_ENEMY46_CAMEL:
            quadruped(out, 0xc8a870, 0xa88850, 0.42f, 0.42f, pose, 1);
            mesh_blob(out, 0, 0.42f * 0.95f, 0, 0.08f, 0.06f, 0.07f, 0xc8a870);
            return 1;
        case FIGURE_ENEMY47_ELEPHANT:
            quadruped(out, 0x8a8a8a, 0x7a7a7a, 0.6f, 0.55f, pose, 0);
            mesh_box(out, 0.38f, 0.1f, -0.03f, 0.44f, 0.4f, 0.03f, 0x8a8a8a, 0x8a8a8a);
            return 1;
        case FIGURE_SHEEP:
            quadruped(out, 0xe8e4d8, 0x5a5048, 0.26f, 0.2f, pose, 0);
            return 1;
        case FIGURE_WOLF:
            quadruped(out, 0x6a6a6a, 0x5a5a5a, 0.3f, 0.2f, pose, 0);
            return 1;
        case FIGURE_ZEBRA:
            quadruped(out, 0xe0e0e0, 0x2a2a2a, 0.34f, 0.28f, pose, 1);
            return 1;
        case FIGURE_TRADE_SHIP:
            boat(out, 0x6a4a2a, 0xe8dcc0, 1.1f, 1);
            return 1;
        case FIGURE_FISHING_BOAT:
            boat(out, 0x7a5a3a, 0xd8ccb0, 0.6f, 1);
            return 1;
        case FIGURE_SHIPWRECK:
            mesh_box(out, -0.3f, -0.05f, -0.1f, 0.2f, 0.06f, 0.1f, 0x4a3a2a, 0x5a4a3a);
            mesh_box(out, -0.05f, 0, -0.01f, -0.02f, 0.35f, 0.01f, WOOD_DARK, WOOD_DARK);
            return 1;
        case FIGURE_FLOTSAM:
            mesh_box(out, -0.08f, -0.02f, -0.05f, 0.08f, 0.03f, 0.05f, WOOD, WOOD);
            return 1;
        case FIGURE_FISH_GULLS:
            for (int i = 0; i < 3; i++) {
                float a = (float) (i * 2.1f + pose);
                mesh_blob(out, 0.15f * cosf(a), 0.4f + 0.05f * i, 0.15f * sinf(a), 0.04f, 0.015f, 0.025f, 0xf0f0f0);
            }
            return 1;
        case FIGURE_CREATURE:
            mesh_blob(out, 0, 0.05f, 0, 0.25f, 0.12f, 0.15f, 0x3a6a5a);
            return 1;
        case FIGURE_EXPLOSION:
            mesh_blob(out, 0, 0.15f, 0, 0.18f, 0.15f, 0.18f, 0xff9a2e);
            return 1;
        case FIGURE_ARROW:
        case FIGURE_JAVELIN:
        case FIGURE_BOLT:
        case FIGURE_SPEAR:
            mesh_box(out, -0.12f, 0.2f, -0.008f, 0.12f, 0.216f, 0.008f, WOOD, WOOD);
            mesh_pyramid(out, 0.12f, -0.012f, 0.14f, 0.012f, 0.2f, 0.016f, IRON);
            return 1;
        case FIGURE_BALLISTA:
            mesh_box(out, -0.15f, 0, -0.12f, 0.15f, 0.12f, 0.12f, WOOD_DARK, WOOD);
            mesh_box(out, -0.05f, 0.12f, -0.2f, 0.05f, 0.18f, 0.2f, WOOD, WOOD);
            return 1;
        default:
            break;
    }
    humanoid(out, &look, pose);
    return 1;
}
