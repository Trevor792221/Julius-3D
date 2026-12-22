#include "models_internal.h"

int model_building(mesh *out, const building *b)
{
    switch (b->type) {
        case BUILDING_ROAD:
        case BUILDING_WALL:
        case BUILDING_AQUEDUCT:
        case BUILDING_PLAZA:
        case BUILDING_GARDENS:
        case BUILDING_LOW_BRIDGE:
        case BUILDING_SHIP_BRIDGE:
            return MODEL_NONE; // drawn with the terrain
        default:
            break;
    }
    int (*const groups[])(mesh *, const building *) = {
        models_houses, models_religion, models_entertainment, models_industry, models_military, models_services
    };
    for (unsigned int i = 0; i < sizeof(groups) / sizeof(groups[0]); i++) {
        int result = groups[i](out, b);
        if (result >= 0) {
            return result;
        }
    }
    // unknown: plain building
    int size = b->size > 0 ? b->size : 1;
    house_block(out, INSET, INSET, size - INSET, size - INSET, 0, 0.4f, PLASTER, TERRACOTTA, ROOF_HIP, 0.2f);
    return MODEL_ROTATABLE;
}

int model_has_own_ground(building_type type)
{
    // dug into the ground: the model draws the ground around its pit
    return type == BUILDING_MARBLE_QUARRY || type == BUILDING_CLAY_PIT || type == BUILDING_LION_HOUSE ||
        type == BUILDING_BATHHOUSE || type == BUILDING_GLADIATOR_SCHOOL;
}

int model_has_picture_colors(building_type type)
{
    // models built to match the game's picture, coloured from it by hand: they need no colours
    // matched to the picture
    if (type >= BUILDING_HOUSE_SMALL_TENT && type <= BUILDING_HOUSE_LUXURY_PALACE) {
        return 1;
    }
    switch (type) {
        case BUILDING_NATIVE_HUT:
        case BUILDING_BURNING_RUIN:
        case BUILDING_NATIVE_MEETING:
        case BUILDING_NATIVE_CROPS:
        case BUILDING_GRANARY:
        case BUILDING_MARBLE_QUARRY:
        case BUILDING_IRON_MINE:
        case BUILDING_TIMBER_YARD:
        case BUILDING_CLAY_PIT:
        case BUILDING_WINE_WORKSHOP:
        case BUILDING_OIL_WORKSHOP:
        case BUILDING_WEAPONS_WORKSHOP:
        case BUILDING_FURNITURE_WORKSHOP:
        case BUILDING_POTTERY_WORKSHOP:
        case BUILDING_GOVERNORS_HOUSE:
        case BUILDING_GOVERNORS_VILLA:
        case BUILDING_MISSION_POST:
        case BUILDING_LARGE_TEMPLE_CERES:
        case BUILDING_LARGE_TEMPLE_NEPTUNE:
        case BUILDING_LARGE_TEMPLE_MERCURY:
        case BUILDING_LARGE_TEMPLE_MARS:
        case BUILDING_LARGE_TEMPLE_VENUS:
        case BUILDING_WHEAT_FARM:
        case BUILDING_VEGETABLE_FARM:
        case BUILDING_FRUIT_FARM:
        case BUILDING_OLIVE_FARM:
        case BUILDING_VINES_FARM:
        case BUILDING_PIG_FARM:
        case BUILDING_SHIPYARD:
        case BUILDING_DOCK:
        case BUILDING_WHARF:
        case BUILDING_TRIUMPHAL_ARCH:
        case BUILDING_SMALL_STATUE:
        case BUILDING_MEDIUM_STATUE:
        case BUILDING_LARGE_STATUE:
        case BUILDING_ORACLE:
        case BUILDING_FORUM:
        case BUILDING_SENATE:
        case BUILDING_GOVERNORS_PALACE:
        case BUILDING_WAREHOUSE:
        case BUILDING_WAREHOUSE_SPACE:
        case BUILDING_MARKET:
        case BUILDING_SMALL_TEMPLE_CERES:
        case BUILDING_SMALL_TEMPLE_NEPTUNE:
        case BUILDING_SMALL_TEMPLE_MERCURY:
        case BUILDING_SMALL_TEMPLE_MARS:
        case BUILDING_SMALL_TEMPLE_VENUS:
        case BUILDING_DOCTOR:
        case BUILDING_HOSPITAL:
        case BUILDING_BATHHOUSE:
        case BUILDING_SCHOOL:
        case BUILDING_ACADEMY:
        case BUILDING_LIBRARY:
        case BUILDING_RESERVOIR:
        case BUILDING_FOUNTAIN:
        case BUILDING_WELL:
        case BUILDING_THEATER:
        case BUILDING_GLADIATOR_SCHOOL:
        case BUILDING_ACTOR_COLONY:
        case BUILDING_CHARIOT_MAKER:
        case BUILDING_AMPHITHEATER:
        case BUILDING_LION_HOUSE:
        case BUILDING_COLOSSEUM:
        case BUILDING_HIPPODROME:
        case BUILDING_MILITARY_ACADEMY:
        case BUILDING_BARRACKS:
        case BUILDING_FORT:
        case BUILDING_FORT_LEGIONARIES:
        case BUILDING_FORT_JAVELIN:
        case BUILDING_FORT_MOUNTED:
        case BUILDING_FORT_GROUND:
        case BUILDING_GATEHOUSE:
        case BUILDING_TOWER:
        case BUILDING_BARBER:
        case BUILDING_PREFECTURE:
        case BUILDING_ENGINEERS_POST:
            return 1;
        default:
            return 0;
    }
}

float model_building_height(const building *b)
{
    switch (b->type) {
        case BUILDING_GRANARY: return 2.7f;
        case BUILDING_WAREHOUSE: return 1.36f;
        case BUILDING_SENATE: return 2.6f;
        case BUILDING_COLOSSEUM: return 2.3f;
        case BUILDING_TOWER: case BUILDING_GATEHOUSE: return 1.67f;
        case BUILDING_ORACLE: return 1.5f;
        case BUILDING_TRIUMPHAL_ARCH: return 2.34f;
        case BUILDING_LARGE_TEMPLE_CERES: case BUILDING_LARGE_TEMPLE_NEPTUNE:
        case BUILDING_LARGE_TEMPLE_MERCURY: case BUILDING_LARGE_TEMPLE_MARS:
        case BUILDING_LARGE_TEMPLE_VENUS:
            return 2.4f;
        case BUILDING_WAREHOUSE_SPACE: return 0.3f;
        default:
            if (b->type >= BUILDING_HOUSE_SMALL_INSULA && b->type <= BUILDING_HOUSE_GRAND_INSULA) {
                return 1.4f;
            }
            return 0.8f;
    }
}
