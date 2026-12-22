// Which buildings have moving parts, and when they move: the game's rules for its animations

#include "models_internal.h"
#include "models_person.h"

#include "building/dock.h"
#include "city/buildings.h"
#include "city/entertainment.h"
#include "city/labor.h"
#include "city/population.h"
#include "city/ratings.h"
#include "core/image.h"
#include "map/image.h"

float models_swing(float t)
{
    return 0.5f - 0.5f * cosf(2 * (float) M_PI * t);
}

float models_ease(float t, float a, float b)
{
    float f = (t - a) / (b - a);
    f = f < 0 ? 0 : (f > 1 ? 1 : f);
    return f * f * (3 - 2 * f);
}

void models_cloth(mesh *m, vec3 a, vec3 b, vec3 along, vec3 out, float amp, float t, color_t color, color_t hem)
{
    enum { COLUMNS = 2, ROWS = 10 };
    vec3 p[ROWS + 1][COLUMNS + 1];
    for (int k = 0; k <= ROWS; k++) {
        float v = k / (float) ROWS;
        for (int i = 0; i <= COLUMNS; i++) {
            float u = i / (float) COLUMNS;
            float w = amp * sqrtf(v) * sinf(2 * (float) M_PI * (v * 1.25f - t + 0.12f * u));
            vec3 edge = v3_add(a, v3_scale(v3_sub(b, a), u));
            p[k][i] = v3_add(v3_add(edge, v3_scale(along, v)), v3_scale(out, w));
        }
    }
    for (int k = 0; k < ROWS; k++) {
        color_t c = k == ROWS - 1 ? hem : color;
        for (int i = 0; i < COLUMNS; i++) {
            vec3 mid = v3_scale(v3_add(p[k][i], p[k + 1][i + 1]), 0.5f);
            mesh_quad_out(m, p[k][i], p[k][i + 1], p[k + 1][i + 1], p[k + 1][i], v3_sub(mid, out), c);
            mesh_quad_out(m, p[k][i], p[k][i + 1], p[k + 1][i + 1], p[k + 1][i], v3_add(mid, out), color_scale(c, 0.85f));
        }
    }
}

void models_pool(mesh *m, float cx, float y, float cz, float r, int rings, int segments, float t, color_t deep, color_t light)
{
    const color_t shades[3] = { deep, color_scale(deep, 1.14f), light };
    for (int k = 0; k < rings; k++) {
        float r0 = r * k / rings, r1 = r * (k + 1) / rings;
        for (int i = 0; i < segments; i++) {
            float a0 = 2 * (float) M_PI * i / segments, a1 = 2 * (float) M_PI * (i + 1) / segments, a = (a0 + a1) / 2;
            float wave = sinf(2 * (float) M_PI * (k * 0.37f - t) + 2 * sinf(3 * a)) + 0.8f * sinf(2 * (float) M_PI * t + 5 * a + k * 1.7f);
            vec3 p[4] = { v3(cx + r0 * cosf(a0), y, cz + r0 * sinf(a0)), v3(cx + r1 * cosf(a0), y, cz + r1 * sinf(a0)),
                v3(cx + r1 * cosf(a1), y, cz + r1 * sinf(a1)), v3(cx + r0 * cosf(a1), y, cz + r0 * sinf(a1)) };
            mesh_quad_out(m, p[0], p[1], p[2], p[3], v3(cx, y - 1, cz), shades[wave > 1.15f ? 2 : (wave > 0 ? 1 : 0)]);
        }
    }
}

void models_flames(mesh *m, float x, float y, float z, float r, float h, float t)
{
    // colours the scene knows as fire
    static const color_t FIRE[3] = { 0xe0782a, 0xf2b443, 0xf2c04a };
    for (int i = 0; i < 9; i++) {
        int core = i >= 6; // brighter and shorter in the middle
        float a = 2 * (float) M_PI * (i * 0.381966f), d = core ? r * 0.3f : r * (0.35f + 0.4f * (i & 1));
        float phase = 2 * (float) M_PI * (t * (1 + i % 3) + i * 0.29f);
        float tall = h * (core ? 0.6f : (d < r * 0.5f ? 0.95f : 0.62f)) * (0.82f + 0.24f * sinf(phase));
        float bx = x + d * cosf(a), bz = z + d * sinf(a), sway = r * 0.3f * sinf(phase * 1.0f + i);
        const vec3 tongue[4] = { v3(bx, y, bz), v3(bx + sway * 0.2f, y + tall * 0.3f, bz), v3(bx * 0.6f + x * 0.4f - sway * 0.6f, y + tall * 0.66f, bz * 0.6f + z * 0.4f + sway * 0.4f),
            v3(x * 0.6f + bx * 0.4f + sway, y + tall, z * 0.6f + bz * 0.4f) };
        const float w = r * (core ? 0.34f : 0.42f), tr[4] = { w * 0.7f, w, w * 0.55f, w * 0.05f };
        person_tube(m, tongue, tr, 4, 6, FIRE[core ? 2 : i & 1]);
    }
}

int models_fountain_kind(const building *b)
{
    int image = map_image_at(b->grid_offset);
    static const int GROUPS[4] = { GROUP_BUILDING_FOUNTAIN_1, GROUP_BUILDING_FOUNTAIN_2, GROUP_BUILDING_FOUNTAIN_3,
        GROUP_BUILDING_FOUNTAIN_4 };
    for (int i = 0; i < 4; i++) {
        int first = image_group(GROUPS[i]);
        if (image >= first && image < first + 8) {
            return i;
        }
    }
    return 0;
}

int models_fancy_bathhouse(const building *b)
{
    int image = map_image_at(b->grid_offset);
    return image == image_group(GROUP_BUILDING_BATHHOUSE_FANCY_WATER) ||
        image == image_group(GROUP_BUILDING_BATHHOUSE_FANCY_NO_WATER);
}

int models_fancy_senate(const building *b)
{
    return map_image_at(b->grid_offset) == image_group(GROUP_BUILDING_SENATE_FANCY);
}

int models_wide_native_hut(const building *b)
{
    return map_image_at(b->grid_offset) == image_group(GROUP_BUILDING_NATIVE) + 1;
}

int models_fancy_market(const building *b)
{
    return map_image_at(b->grid_offset) == image_group(GROUP_BUILDING_MARKET_FANCY);
}

/** A round of `frames` pictures of the game, each shown for speed * 20 milliseconds */
static void play(model_motion *o, int frames, int speed)
{
    o->millis = frames * speed * 20;
    // smoother than the pictures: a pose about every 70 milliseconds
    o->frames = o->millis / 70;
    o->frames = o->frames < 8 ? 8 : (o->frames > 40 ? 40 : o->frames);
}

static int workshop_supplies(const building *b)
{
    // raw material lies in the yard
    return b->loads_stored >= 2 || b->data.industry.has_raw_materials ? 2 : 0;
}

int model_building_motion(const building *b, model_motion *o)
{
    const int staffed = b->num_workers > 0;
    o->state = staffed ? MODEL_WORKING : 0;
    o->frames = 1;
    o->millis = 1000;
    switch (b->type) {
        case BUILDING_MARKET:
            o->state |= models_fancy_market(b) << 1;
            if (staffed) play(o, 10, 6);
            return 1;
        case BUILDING_PREFECTURE:
            if (staffed) play(o, 10, 5);
            return 1;
        case BUILDING_ENGINEERS_POST:
            if (staffed) play(o, 10, 5);
            return 1;
        case BUILDING_MARBLE_QUARRY:
            if (staffed) play(o, 10, 20);
            return 1;
        case BUILDING_IRON_MINE:
            if (staffed) play(o, 6, 16);
            return 1;
        case BUILDING_CLAY_PIT:
            if (staffed) play(o, 10, 14);
            return 1;
        case BUILDING_TIMBER_YARD:
            if (staffed) play(o, 10, 9);
            return 1;
        case BUILDING_WINE_WORKSHOP: {
            int working = staffed && b->loads_stored > 0;
            // the vat fills, bubbles and is drained with the progress of the work
            int stage = b->data.industry.progress * 12 / 400;
            stage = stage < 0 ? 0 : (stage > 11 ? 11 : stage);
            o->state = (working ? MODEL_WORKING : 0) | workshop_supplies(b) | (working ? stage << 2 : 0);
            if (working) {
                o->frames = 8;
                o->millis = 1600;
            }
            return 1;
        }
        case BUILDING_OIL_WORKSHOP:
        case BUILDING_WEAPONS_WORKSHOP:
        case BUILDING_FURNITURE_WORKSHOP:
        case BUILDING_POTTERY_WORKSHOP: {
            int working = staffed && b->loads_stored > 0;
            o->state = (working ? MODEL_WORKING : 0) | workshop_supplies(b);
            if (working) {
                int slow = b->type == BUILDING_OIL_WORKSHOP || b->type == BUILDING_FURNITURE_WORKSHOP;
                play(o, 12, slow ? 14 : 8);
            }
            return 1;
        }
        case BUILDING_GRANARY: {
            // the bays fill as in the picture
            static const int EMPTY[4] = { 2400, 1800, 1200, 600 };
            int full = 0;
            for (int i = 0; i < 4; i++) {
                full += b->data.granary.resource_stored[RESOURCE_NONE] < EMPTY[i];
            }
            int working = city_labor_is_fully_staffed(b);
            o->state = (working ? MODEL_WORKING : 0) | full << 1;
            if (working) play(o, 13, 15);
            return 1;
        }
        case BUILDING_WAREHOUSE: {
            int working = city_labor_is_fully_staffed(b);
            o->state = (working ? MODEL_WORKING : 0) | (b->id == city_buildings_get_trade_center() ? 2 : 0);
            if (o->state) play(o, 32, 5);
            return 1;
        }
        case BUILDING_DOCK: {
            int working = staffed && b->data.dock.num_ships > 0;
            int idle = building_dock_count_idle_dockers(b);
            idle = idle < 0 ? 0 : (idle > 3 ? 3 : idle);
            o->state = (working ? MODEL_WORKING : 0) | idle << 1;
            if (working) play(o, 20, 9);
            return 1;
        }
        case BUILDING_RESERVOIR:
            o->state = b->has_water_access ? MODEL_WORKING : 0;
            if (o->state) play(o, 8, 14);
            return 1;
        case BUILDING_FOUNTAIN:
            o->state = (staffed && b->has_water_access ? MODEL_WORKING : 0) | models_fountain_kind(b) << 1;
            if (o->state & MODEL_WORKING) play(o, 7, 8);
            return 1;
        case BUILDING_BATHHOUSE:
            // like the 2D picture: without bathers' attendants the pool is dry too
            o->state = (staffed && b->has_water_access ? MODEL_WORKING : 0) | models_fancy_bathhouse(b) << 1;
            if (o->state & MODEL_WORKING) play(o, 10, 9);
            return 1;
        case BUILDING_ORACLE:
            play(o, 6, 7);
            return 1;
        case BUILDING_SENATE: {
            // the four flags hang as high as the ratings
            int levels[4] = { city_rating_culture(), city_rating_prosperity(), city_rating_peace(), city_rating_favor() };
            int idle = city_labor_unemployment_percentage_for_senate();
            int people = (idle > 0) + (idle > 5) + (idle > 10) + (idle > 15) + (idle > 20);
            o->state = MODEL_WORKING | people << 1;
            for (int i = 0; i < 4; i++) {
                int level = levels[i] < 0 ? 0 : (levels[i] > 100 ? 100 : levels[i]);
                o->state |= level / 10 << (4 + 4 * i);
            }
            play(o, 10, 8);
            return 1;
        }
        case BUILDING_THEATER:
            if (staffed) play(o, 21, 13);
            return 1;
        case BUILDING_AMPHITHEATER:
            if (staffed) play(o, 10, 7);
            return 1;
        case BUILDING_COLOSSEUM:
            if (staffed) play(o, 13, 11);
            return 1;
        case BUILDING_HIPPODROME: {
            const building *main = building_main((building *) b);
            int part = b->prev_part_building_id == 0 ? 0 : (b->next_part_building_id == 0 ? 2 : 1);
            static const int CROWD[3] = { 2000, 100, 1000 };
            int crowd = main->num_workers > 0 && city_entertainment_hippodrome_has_race() &&
                city_population() > CROWD[part];
            o->state = crowd | part << 1;
            if (crowd) play(o, 10, 8);
            return crowd;
        }
        case BUILDING_GLADIATOR_SCHOOL:
            if (staffed) play(o, 10, 9);
            return 1;
        case BUILDING_LION_HOUSE:
            if (staffed) {
                o->frames = 60;
                o->millis = 9000;
            }
            return 1;
        case BUILDING_ACTOR_COLONY:
            if (staffed) play(o, 9, 14);
            return 1;
        case BUILDING_CHARIOT_MAKER:
            if (staffed) play(o, 10, 12);
            return 1;
        case BUILDING_FORT:
            play(o, 10, 6);
            o->state = MODEL_WORKING | b->subtype.fort_figure_type << 1;
            return 1;
        default:
            return 0;
    }
}

void model_building_moving(mesh *out, const building *b, int state, float t)
{
    switch (b->type) {
        case BUILDING_THEATER:
        case BUILDING_AMPHITHEATER:
        case BUILDING_COLOSSEUM:
        case BUILDING_HIPPODROME:
        case BUILDING_GLADIATOR_SCHOOL:
        case BUILDING_LION_HOUSE:
        case BUILDING_ACTOR_COLONY:
        case BUILDING_CHARIOT_MAKER:
            models_entertainment_moving(out, b, state, t);
            break;
        case BUILDING_PREFECTURE:
        case BUILDING_ENGINEERS_POST:
        case BUILDING_RESERVOIR:
        case BUILDING_FOUNTAIN:
        case BUILDING_BATHHOUSE:
            models_services_moving(out, b, state, t);
            break;
        case BUILDING_ORACLE:
        case BUILDING_SENATE:
            models_religion_moving(out, b, state, t);
            break;
        case BUILDING_FORT:
            models_military_moving(out, b, state, t);
            break;
        default:
            models_industry_moving(out, b, state, t);
            break;
    }
}
