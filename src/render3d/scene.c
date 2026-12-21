#include "scene.h"

#include "building/building.h"
#include "core/time.h"
#include "figure/figure.h"
#include "map/aqueduct.h"
#include "map/bridge.h"
#include "map/building.h"
#include "map/elevation.h"
#include "map/figure.h"
#include "map/grid.h"
#include "map/image.h"
#include "map/property.h"
#include "map/sprite.h"
#include "map/terrain.h"
#include "render3d/mesh.h"
#include "render3d/models.h"
#include "render3d/raster.h"
#include "scenario/property.h"

#include <stdlib.h>
#include <string.h>

#define CHUNK_SIZE 16
#define MAX_CHUNKS_PER_SIDE ((GRID_SIZE + CHUNK_SIZE - 1) / CHUNK_SIZE)
#define WATER_DEPTH 0.12f
#define PIXELS_TO_WORLD (1.0f / 60.0f)
#define CHECK_INTERVAL_MILLIS 200

typedef struct {
    mesh geometry;
    vec3 box_min;
    vec3 box_max;
    unsigned int hash;
    int valid;
} chunk;

typedef struct {
    float corner[4]; // heights at (x,y) (x+1,y) (x+1,y+1) (x,y+1)
    float top;
    unsigned char walkable;
} tile_info;

static struct {
    int width;
    int height;
    int chunks_x;
    int chunks_y;
    chunk chunks[MAX_CHUNKS_PER_SIDE * MAX_CHUNKS_PER_SIDE];
    tile_info tiles[GRID_SIZE * GRID_SIZE];
    int climate;
    time_millis last_check;
    int force_rebuild;
    mesh scratch;
    mesh model;
    mesh border;
    int border_width;
    int border_height;
} scene;

#define MAX_CACHED_FIGURES 512

static struct {
    unsigned int key[MAX_CACHED_FIGURES];
    mesh model[MAX_CACHED_FIGURES];
    int count;
} figure_cache;

static unsigned int hash_combine(unsigned int h, unsigned int value)
{
    h ^= value + 0x9e3779b9u + (h << 6) + (h >> 2);
    return h;
}

static unsigned int tile_hash(int x, int y)
{
    unsigned int h = (unsigned int) (x * 7919 + y * 104729);
    return h * 2654435761u;
}

static tile_info *tile_at(int x, int y)
{
    return &scene.tiles[y * GRID_SIZE + x];
}

static int inside(int x, int y)
{
    return x >= 0 && y >= 0 && x < scene.width && y < scene.height;
}

static int offset_of(int x, int y)
{
    return map_grid_offset(x, y);
}

static int is_slope(int grid_offset)
{
    return map_terrain_is(grid_offset, TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP);
}

static float tile_base_height(int x, int y)
{
    if (!inside(x, y)) {
        return 0;
    }
    int grid_offset = offset_of(x, y);
    float h = map_elevation_at(grid_offset) * MODEL_ELEVATION_HEIGHT;
    if (map_terrain_is(grid_offset, TERRAIN_WATER)) {
        h -= WATER_DEPTH;
    }
    return h;
}

static float corner_min_height(int cx, int cy)
{
    // corner (cx, cy) is shared by tiles (cx-1..cx, cy-1..cy)
    float best = 1e9f;
    for (int dy = -1; dy <= 0; dy++) {
        for (int dx = -1; dx <= 0; dx++) {
            int x = cx + dx, y = cy + dy;
            if (inside(x, y)) {
                float h = map_elevation_at(offset_of(x, y)) * MODEL_ELEVATION_HEIGHT;
                if (h < best) {
                    best = h;
                }
            }
        }
    }
    return best < 1e8f ? best : 0;
}

static void compute_heights(void)
{
    for (int y = 0; y < scene.height; y++) {
        for (int x = 0; x < scene.width; x++) {
            tile_info *t = tile_at(x, y);
            int grid_offset = offset_of(x, y);
            float base = tile_base_height(x, y);
            if (is_slope(grid_offset) && !map_terrain_is(grid_offset, TERRAIN_WATER)) {
                t->corner[0] = corner_min_height(x, y);
                t->corner[1] = corner_min_height(x + 1, y);
                t->corner[2] = corner_min_height(x + 1, y + 1);
                t->corner[3] = corner_min_height(x, y + 1);
            } else {
                t->corner[0] = t->corner[1] = t->corner[2] = t->corner[3] = base;
            }
            float top = t->corner[0];
            for (int i = 1; i < 4; i++) {
                if (t->corner[i] > top) {
                    top = t->corner[i];
                }
            }
            t->top = top;
            int terrain = map_terrain_get(grid_offset);
            int walkable = 1;
            if ((terrain & TERRAIN_WATER) && !map_is_bridge(grid_offset)) {
                walkable = 0;
            }
            if (terrain & (TERRAIN_WALL | TERRAIN_ROCK)) {
                walkable = 0;
            }
            if (terrain & TERRAIN_BUILDING) {
                int building_id = map_building_at(grid_offset);
                building *b = building_get(building_id);
                walkable = building_id && (b->type == BUILDING_WAREHOUSE_SPACE ||
                    b->type == BUILDING_FORT_GROUND || b->type == BUILDING_TRIUMPHAL_ARCH ||
                    b->type == BUILDING_GATEHOUSE || b->type == BUILDING_HIPPODROME ||
                    b->type == BUILDING_BURNING_RUIN);
            }
            t->walkable = (unsigned char) walkable;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Terrain colours

static color_t grass_color(void)
{
    switch (scene.climate) {
        case CLIMATE_NORTHERN: return 0x648c48;
        case CLIMATE_DESERT: return 0xc8b47c;
        default: return 0x739c46;
    }
}

static int water_has_land_near(int x, int y)
{
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            int nx = x + dx, ny = y + dy;
            if (inside(nx, ny) && !map_terrain_is(offset_of(nx, ny), TERRAIN_WATER)) {
                return 1;
            }
        }
    }
    return 0;
}

static color_t terrain_color(int x, int y, int grid_offset)
{
    int terrain = map_terrain_get(grid_offset);
    unsigned int seed = tile_hash(x, y);
    color_t c;
    if (terrain & TERRAIN_WATER) {
        c = water_has_land_near(x, y) ? 0x4f88b4 : 0x3a6f9e;
        return color_vary(c, seed, 0.03f);
    }
    if (terrain & TERRAIN_ROAD) {
        if (map_property_is_plaza_or_earthquake(grid_offset)) {
            c = 0xb8b0a0;
        } else {
            c = scene.climate == CLIMATE_DESERT ? 0xb8a27a : 0xa8987c;
        }
        return color_vary(c, seed, 0.03f);
    }
    if (terrain & TERRAIN_BUILDING) {
        return color_vary(0x9c9078, seed, 0.03f);
    }
    if (terrain & (TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP)) {
        c = terrain & TERRAIN_ACCESS_RAMP ? 0xa89a7c : 0x8f8466;
        return color_vary(c, seed, 0.05f);
    }
    if (terrain & TERRAIN_ROCK) {
        return color_vary(0x8a8478, seed, 0.05f);
    }
    if (terrain & TERRAIN_RUBBLE) {
        return color_vary(0x8a8070, seed, 0.05f);
    }
    if (terrain & TERRAIN_TREE) {
        return color_vary(color_scale(grass_color(), 0.8f), seed, 0.05f);
    }
    if (terrain & TERRAIN_MEADOW) {
        c = scene.climate == CLIMATE_DESERT ? 0xa8a860 : 0x98aa52;
        return color_vary(c, seed, 0.06f);
    }
    if (terrain & TERRAIN_SHRUB) {
        return color_vary(color_scale(grass_color(), 0.9f), seed, 0.06f);
    }
    return color_vary(grass_color(), seed, 0.05f);
}

static color_t skirt_color(int x, int y, int grid_offset)
{
    if (map_terrain_is(grid_offset, TERRAIN_WATER)) {
        return 0x4f88b4;
    }
    (void) x;
    (void) y;
    return scene.climate == CLIMATE_DESERT ? 0xb09a6a : 0x8f7f5f;
}

// ---------------------------------------------------------------------------------------------
// Building the chunks

static void add_terrain_tile(mesh *m, int x, int y)
{
    int grid_offset = offset_of(x, y);
    tile_info *t = tile_at(x, y);
    color_t c = terrain_color(x, y, grid_offset);
    vec3 p0 = v3((float) x, t->corner[0], (float) y);
    vec3 p1 = v3((float) x + 1, t->corner[1], (float) y);
    vec3 p2 = v3((float) x + 1, t->corner[2], (float) y + 1);
    vec3 p3 = v3((float) x, t->corner[3], (float) y + 1);
    // counter-clockwise seen from above: p0, p3, p2, p1
    if (t->corner[0] == t->corner[2]) {
        mesh_tri(m, p0, p3, p2, c);
        mesh_tri(m, p0, p2, p1, c);
    } else {
        mesh_tri(m, p0, p3, p1, c);
        mesh_tri(m, p1, p3, p2, c);
    }
    // skirts down to lower neighbours
    static const int DX[4] = {0, 1, 0, -1};
    static const int DY[4] = {-1, 0, 1, 0};
    // edge corners for each side: north (0,1), east (1,2), south (2,3), west (3,0)
    static const int EDGE_A[4] = {0, 1, 2, 3};
    static const int EDGE_B[4] = {1, 2, 3, 0};
    // matching corners of the neighbour on that side
    static const int NEIGHBOUR_A[4] = {3, 0, 1, 2};
    static const int NEIGHBOUR_B[4] = {2, 3, 0, 1};
    static const float CORNER_X[4] = {0, 1, 1, 0};
    static const float CORNER_Z[4] = {0, 0, 1, 1};
    for (int side = 0; side < 4; side++) {
        int nx = x + DX[side], ny = y + DY[side];
        float ha = t->corner[EDGE_A[side]];
        float hb = t->corner[EDGE_B[side]];
        float la, lb;
        if (inside(nx, ny)) {
            tile_info *n = tile_at(nx, ny);
            la = n->corner[NEIGHBOUR_A[side]];
            lb = n->corner[NEIGHBOUR_B[side]];
        } else {
            la = lb = -0.3f;
        }
        if (ha <= la + 0.001f && hb <= lb + 0.001f) {
            continue;
        }
        if (la > ha) {
            la = ha;
        }
        if (lb > hb) {
            lb = hb;
        }
        float ax = x + CORNER_X[EDGE_A[side]], az = y + CORNER_Z[EDGE_A[side]];
        float bx = x + CORNER_X[EDGE_B[side]], bz = y + CORNER_Z[EDGE_B[side]];
        vec3 inside_point = v3(x + 0.5f, (ha + la) / 2, y + 0.5f);
        mesh_quad_out(m, v3(ax, la, az), v3(bx, lb, bz), v3(bx, hb, bz), v3(ax, ha, az), inside_point,
            skirt_color(x, y, grid_offset));
    }
}

static int connects_wall(int x, int y)
{
    if (!inside(x, y)) {
        return 0;
    }
    int grid_offset = offset_of(x, y);
    if (map_terrain_is(grid_offset, TERRAIN_WALL_OR_GATEHOUSE)) {
        return 1;
    }
    if (map_terrain_is(grid_offset, TERRAIN_BUILDING)) {
        building *b = building_get(map_building_at(grid_offset));
        return b->type == BUILDING_TOWER;
    }
    return 0;
}

static int connects_aqueduct(int x, int y)
{
    if (!inside(x, y)) {
        return 0;
    }
    int grid_offset = offset_of(x, y);
    if (map_terrain_is(grid_offset, TERRAIN_AQUEDUCT)) {
        return 1;
    }
    if (map_terrain_is(grid_offset, TERRAIN_BUILDING)) {
        building *b = building_get(map_building_at(grid_offset));
        return b->type == BUILDING_RESERVOIR;
    }
    return 0;
}

static int connections(int x, int y, int (*test)(int, int))
{
    int c = 0;
    if (test(x, y - 1)) {
        c |= MODEL_CONNECT_NORTH;
    }
    if (test(x + 1, y)) {
        c |= MODEL_CONNECT_EAST;
    }
    if (test(x, y + 1)) {
        c |= MODEL_CONNECT_SOUTH;
    }
    if (test(x - 1, y)) {
        c |= MODEL_CONNECT_WEST;
    }
    return c;
}

static void raise_top(int x, int y, float top)
{
    if (inside(x, y) && tile_at(x, y)->top < top) {
        tile_at(x, y)->top = top;
    }
}

static void add_tile_features(mesh *dst, int x, int y)
{
    int grid_offset = offset_of(x, y);
    int terrain = map_terrain_get(grid_offset);
    tile_info *t = tile_at(x, y);
    float base = t->corner[0];
    unsigned int seed = tile_hash(x, y);
    mesh *m = &scene.model;
    mesh_clear(m);
    float feature_top = 0;
    if (terrain & TERRAIN_BUILDING) {
        return; // buildings are added separately
    }
    if (map_is_bridge(grid_offset)) {
        int along_x = map_is_bridge(offset_of(x - 1, y)) || map_is_bridge(offset_of(x + 1, y)) ||
            (inside(x - 1, y) && map_terrain_is(offset_of(x - 1, y), TERRAIN_ROAD) &&
                !map_terrain_is(offset_of(x - 1, y), TERRAIN_WATER));
        int sprite = map_sprite_bridge_at(grid_offset);
        float deck = map_bridge_height(grid_offset) * PIXELS_TO_WORLD;
        model_bridge(m, along_x, sprite > 6, deck);
        feature_top = deck;
    } else if (terrain & TERRAIN_WALL) {
        model_wall(m, connections(x, y, connects_wall));
        feature_top = 0.8f;
    } else if (terrain & TERRAIN_AQUEDUCT) {
        int has_water = map_aqueduct_at(grid_offset) > 0;
        model_aqueduct(m, connections(x, y, connects_aqueduct), has_water, 0.7f);
        feature_top = 0.72f;
    } else if (terrain & TERRAIN_TREE) {
        model_tree(m, 0.5f, 0.5f, scene.climate, seed);
        feature_top = 0.6f;
    } else if (terrain & TERRAIN_ROCK) {
        model_rock(m, 0.5f, 0.5f, seed, (seed & 3) == 0);
        feature_top = 0.3f;
    } else if (terrain & TERRAIN_SHRUB) {
        model_shrub(m, 0.5f, 0.5f, seed);
        feature_top = 0.15f;
    } else if (terrain & TERRAIN_GARDEN) {
        model_garden(m, seed);
        feature_top = 0.3f;
    } else if (terrain & TERRAIN_RUBBLE) {
        model_rubble(m, 0.5f, 0.5f, seed);
    } else if ((terrain & TERRAIN_ROAD) && map_property_is_plaza_or_earthquake(grid_offset)) {
        model_plaza(m, seed);
    }
    if (m->count) {
        if (is_slope(grid_offset)) {
            base = (t->corner[0] + t->corner[1] + t->corner[2] + t->corner[3]) / 4;
        }
        mesh_emit(dst, m, (float) x, base, (float) y, 0, 0, 0);
        raise_top(x, y, base + feature_top);
    }
}

static int chunk_of(int x, int y)
{
    return (y / CHUNK_SIZE) * scene.chunks_x + x / CHUNK_SIZE;
}

static void add_buildings(void)
{
    int highest = building_get_highest_id();
    for (int i = 1; i <= highest; i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE && b->state != BUILDING_STATE_CREATED) {
            continue;
        }
        if (!inside(b->x, b->y)) {
            continue;
        }
        chunk *c = &scene.chunks[chunk_of(b->x, b->y)];
        if (c->valid) {
            continue; // chunk is up to date
        }
        mesh *m = &scene.model;
        mesh_clear(m);
        int result = model_building(m, b);
        if (result == MODEL_NONE || !m->count) {
            continue;
        }
        int size = b->size > 0 ? b->size : 1;
        float base = -1e9f;
        for (int dy = 0; dy < size; dy++) {
            for (int dx = 0; dx < size; dx++) {
                if (inside(b->x + dx, b->y + dy)) {
                    tile_info *t = tile_at(b->x + dx, b->y + dy);
                    float h = t->corner[0];
                    if (map_terrain_is(offset_of(b->x + dx, b->y + dy), TERRAIN_WATER)) {
                        h += WATER_DEPTH;
                    }
                    if (h > base) {
                        base = h;
                    }
                }
            }
        }
        if (base < -1e8f) {
            base = 0;
        }
        int turns = 0;
        if (result == MODEL_ROTATABLE) {
            turns = (int) ((unsigned int) b->id * 2654435761u >> 28) & 3;
            // farms and houses with yards look odd when turned on a slope: fine on flat land
        } else if (result >= MODEL_FIXED_TURNS) {
            turns = result - MODEL_FIXED_TURNS;
        }
        mesh_emit(&c->geometry, m, (float) b->x, base, (float) b->y, turns, size / 2.0f, size / 2.0f);
        float top = base + model_building_height(b);
        for (int dy = 0; dy < size; dy++) {
            for (int dx = 0; dx < size; dx++) {
                raise_top(b->x + dx, b->y + dy, top);
            }
        }
    }
}

static void build_chunk(int cx, int cy)
{
    chunk *c = &scene.chunks[cy * scene.chunks_x + cx];
    mesh_clear(&c->geometry);
    mesh *terrain = &scene.scratch;
    mesh_clear(terrain);
    int x0 = cx * CHUNK_SIZE, y0 = cy * CHUNK_SIZE;
    int x1 = x0 + CHUNK_SIZE, y1 = y0 + CHUNK_SIZE;
    if (x1 > scene.width) {
        x1 = scene.width;
    }
    if (y1 > scene.height) {
        y1 = scene.height;
    }
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            add_terrain_tile(terrain, x, y);
        }
    }
    mesh_emit(&c->geometry, terrain, 0, 0, 0, 0, 0, 0);
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            add_tile_features(&c->geometry, x, y);
        }
    }
}

static void update_chunk_bounds(chunk *c, int cx, int cy)
{
    vec3 lo = v3((float) cx * CHUNK_SIZE, 1e9f, (float) cy * CHUNK_SIZE);
    vec3 hi = v3((float) (cx + 1) * CHUNK_SIZE, -1e9f, (float) (cy + 1) * CHUNK_SIZE);
    for (int i = 0; i < c->geometry.count; i++) {
        const r3d_vertex *v = &c->geometry.v[i];
        if (v->x < lo.x) lo.x = v->x;
        if (v->x > hi.x) hi.x = v->x;
        if (v->y < lo.y) lo.y = v->y;
        if (v->y > hi.y) hi.y = v->y;
        if (v->z < lo.z) lo.z = v->z;
        if (v->z > hi.z) hi.z = v->z;
    }
    if (lo.y > hi.y) {
        lo.y = 0;
        hi.y = 1;
    }
    // walkers can stand on top of things
    hi.y += 0.5f;
    c->box_min = lo;
    c->box_max = hi;
}

static unsigned int compute_chunk_hash(int cx, int cy)
{
    unsigned int h = 0x12345u + (unsigned int) scene.climate;
    int x0 = cx * CHUNK_SIZE, y0 = cy * CHUNK_SIZE;
    for (int y = y0; y < y0 + CHUNK_SIZE && y < scene.height; y++) {
        for (int x = x0; x < x0 + CHUNK_SIZE && x < scene.width; x++) {
            int grid_offset = offset_of(x, y);
            h = hash_combine(h, (unsigned int) map_terrain_get(grid_offset));
            h = hash_combine(h, (unsigned int) map_image_at(grid_offset));
            h = hash_combine(h, (unsigned int) map_elevation_at(grid_offset));
            int building_id = map_building_at(grid_offset);
            if (building_id) {
                building *b = building_get(building_id);
                h = hash_combine(h, (unsigned int) building_id);
                if (b->x == x && b->y == y) {
                    h = hash_combine(h, (unsigned int) b->type);
                    h = hash_combine(h, (unsigned int) b->state);
                    h = hash_combine(h, (unsigned int) b->subtype.house_level);
                    h = hash_combine(h, (unsigned int) (b->house_population > 0));
                    h = hash_combine(h, (unsigned int) b->loads_stored);
                    h = hash_combine(h, (unsigned int) (b->data.industry.progress / 25));
                }
            }
        }
    }
    // buildings in neighbouring chunks may connect to walls / aqueducts on our edge: their state
    // is part of the image ids above, which is enough for the edge tiles themselves
    return h;
}

static void reset_chunks(void)
{
    for (int i = 0; i < MAX_CHUNKS_PER_SIDE * MAX_CHUNKS_PER_SIDE; i++) {
        scene.chunks[i].valid = 0;
        scene.chunks[i].hash = 0;
    }
}

static void build_border(void)
{
    mesh_clear(&scene.border);
    mesh_clear(&scene.scratch);
    float w = (float) scene.width, h = (float) scene.height;
    const float far = 400;
    const float y = -0.3f;
    color_t c = scene.climate == CLIMATE_DESERT ? 0x9a8a64 : 0x4f6a3a;
    mesh_flat(&scene.scratch, -far, -far, w + far, 0, y, c);
    mesh_flat(&scene.scratch, -far, h, w + far, h + far, y, c);
    mesh_flat(&scene.scratch, -far, 0, 0, h, y, c);
    mesh_flat(&scene.scratch, w, 0, w + far, h, y, c);
    mesh_emit(&scene.border, &scene.scratch, 0, 0, 0, 0, 0, 0);
    scene.border_width = scene.width;
    scene.border_height = scene.height;
}

void scene3d_invalidate(void)
{
    scene.force_rebuild = 1;
}

void scene3d_update(void)
{
    int width, height;
    map_grid_size(&width, &height);
    if (width <= 0 || height <= 0 || width > GRID_SIZE || height > GRID_SIZE) {
        scene.width = scene.height = 0;
        return;
    }
    time_millis now = time_get_millis();
    int climate = scenario_property_climate();
    int resized = width != scene.width || height != scene.height || climate != scene.climate;
    if (!resized && !scene.force_rebuild && scene.last_check && now - scene.last_check < CHECK_INTERVAL_MILLIS &&
        now >= scene.last_check) {
        return;
    }
    scene.last_check = now ? now : 1;
    if (resized || scene.force_rebuild) {
        scene.width = width;
        scene.height = height;
        scene.climate = climate;
        scene.chunks_x = (width + CHUNK_SIZE - 1) / CHUNK_SIZE;
        scene.chunks_y = (height + CHUNK_SIZE - 1) / CHUNK_SIZE;
        reset_chunks();
        scene.force_rebuild = 0;
    }
    if (scene.border_width != scene.width || scene.border_height != scene.height || resized) {
        build_border();
    }
    int any_dirty = 0;
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            chunk *c = &scene.chunks[cy * scene.chunks_x + cx];
            unsigned int h = compute_chunk_hash(cx, cy);
            if (!c->valid || c->hash != h) {
                c->valid = 0;
                c->hash = h;
                any_dirty = 1;
            }
        }
    }
    if (!any_dirty) {
        return;
    }
    // heights and walkability are cheap: recompute everything
    compute_heights();
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            if (!scene.chunks[cy * scene.chunks_x + cx].valid) {
                build_chunk(cx, cy);
            }
        }
    }
    add_buildings();
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            chunk *c = &scene.chunks[cy * scene.chunks_x + cx];
            if (!c->valid) {
                update_chunk_bounds(c, cx, cy);
                c->valid = 1;
            }
        }
    }
    // tile tops of unchanged chunks were reset by compute_heights(): restore them
    for (int i = 1; i <= building_get_highest_id(); i++) {
        building *b = building_get(i);
        if (b->state != BUILDING_STATE_IN_USE && b->state != BUILDING_STATE_CREATED) {
            continue;
        }
        int size = b->size > 0 ? b->size : 1;
        float top = tile_at(b->x, b->y)->corner[0] + model_building_height(b);
        if (!inside(b->x, b->y) || b->type == BUILDING_ROAD) {
            continue;
        }
        for (int dy = 0; dy < size; dy++) {
            for (int dx = 0; dx < size; dx++) {
                raise_top(b->x + dx, b->y + dy, top);
            }
        }
    }
    for (int y = 0; y < scene.height; y++) {
        for (int x = 0; x < scene.width; x++) {
            int terrain = map_terrain_get(offset_of(x, y));
            float base = tile_at(x, y)->corner[0];
            if (terrain & TERRAIN_WALL) {
                raise_top(x, y, base + 0.8f);
            } else if (terrain & TERRAIN_TREE) {
                raise_top(x, y, base + 0.6f);
            } else if (terrain & TERRAIN_AQUEDUCT) {
                raise_top(x, y, base + 0.72f);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Drawing

static const mesh *cached_figure_model(const figure *f, int pose)
{
    unsigned int key = model_figure_key(f, pose);
    unsigned int slot = (key * 2654435761u) % MAX_CACHED_FIGURES;
    for (int probe = 0; probe < MAX_CACHED_FIGURES; probe++) {
        unsigned int i = (slot + probe) % MAX_CACHED_FIGURES;
        if (figure_cache.key[i] == key) {
            return &figure_cache.model[i];
        }
        if (figure_cache.key[i] == 0) {
            if (figure_cache.count >= MAX_CACHED_FIGURES * 3 / 4) {
                break;
            }
            mesh *m = &scene.model;
            mesh_clear(m);
            m->double_sided = 0;
            if (!model_figure(m, f, pose)) {
                mesh_clear(&figure_cache.model[i]);
            } else {
                mesh_clear(&figure_cache.model[i]);
                mesh_emit(&figure_cache.model[i], m, 0, 0, 0, 0, 0, 0);
                figure_cache.model[i].double_sided = m->double_sided;
            }
            figure_cache.key[i] = key;
            figure_cache.count++;
            return &figure_cache.model[i];
        }
    }
    // cache full: start over
    for (int i = 0; i < MAX_CACHED_FIGURES; i++) {
        figure_cache.key[i] = 0;
    }
    figure_cache.count = 0;
    return 0;
}

static int figure_direction(const figure *f)
{
    if (f->direction < 8) {
        return f->direction;
    }
    if (f->previous_tile_direction >= 0 && f->previous_tile_direction < 8) {
        return f->previous_tile_direction;
    }
    return 0;
}

static void figure_world_position(const figure *f, float *out_x, float *out_y, float *out_z)
{
    float x = f->cross_country_x / 15.0f + 0.5f;
    float z = f->cross_country_y / 15.0f + 0.5f;
    // spread out walkers that share a tile
    if (f->figures_on_same_tile_index > 0) {
        int index = f->figures_on_same_tile_index % 4;
        static const float SPREAD_X[4] = {0, 0.18f, -0.18f, 0};
        static const float SPREAD_Z[4] = {0, 0.12f, -0.12f, 0.2f};
        x += SPREAD_X[index];
        z += SPREAD_Z[index];
    }
    float y;
    if (f->is_boat) {
        y = scene3d_ground_height(x, z) + 0.02f;
    } else {
        y = scene3d_ground_height(x, z) + f->current_height * PIXELS_TO_WORLD;
    }
    *out_x = x;
    *out_y = y;
    *out_z = z;
}

static void draw_figure(const figure *f)
{
    if (f->is_ghost && !f->height_adjusted_ticks) {
        return;
    }
    int dir = figure_direction(f);
    int moving = f->direction < 8;
    int pose = moving ? (f->image_offset / 3) & 3 : 0;
    const mesh *model = cached_figure_model(f, pose);
    if (!model || !model->count) {
        return;
    }
    float x, y, z;
    figure_world_position(f, &x, &y, &z);
    float yaw = (float) ((2 - dir) * M_PI / 4);
    r3d_draw(model->v, model->count, x, y, z, yaw, model->double_sided);
}

int scene3d_figure_position(int figure_id, vec3 *position, float *yaw)
{
    if (figure_id <= 0 || figure_id >= MAX_FIGURES) {
        return 0;
    }
    const figure *f = figure_get(figure_id);
    if (f->state != FIGURE_STATE_ALIVE || f->grid_offset <= 0) {
        return 0;
    }
    figure_world_position(f, &position->x, &position->y, &position->z);
    // the same angle convention as the camera: 0 = +x, pi/2 = +z
    int dir = figure_direction(f);
    *yaw = (float) ((dir - 2) * M_PI / 4);
    return 1;
}

static void draw_chunk_dynamic(int cx, int cy, int draw_figures, int phase)
{
    int x0 = cx * CHUNK_SIZE, y0 = cy * CHUNK_SIZE;
    for (int y = y0; y < y0 + CHUNK_SIZE && y < scene.height; y++) {
        for (int x = x0; x < x0 + CHUNK_SIZE && x < scene.width; x++) {
            int grid_offset = offset_of(x, y);
            if (draw_figures) {
                int figure_id = map_figure_at(grid_offset);
                int guard = 0;
                while (figure_id > 0 && guard++ < 100) {
                    figure *f = figure_get(figure_id);
                    draw_figure(f);
                    if (figure_id == f->next_figure_id_on_same_tile) {
                        break;
                    }
                    figure_id = f->next_figure_id_on_same_tile;
                }
            }
            int building_id = map_building_at(grid_offset);
            if (building_id) {
                building *b = building_get(building_id);
                if (b->type == BUILDING_BURNING_RUIN && b->x == x && b->y == y) {
                    mesh *m = &scene.model;
                    mesh_clear(m);
                    model_fire(m, 0.5f, 0.5f, 1.0f, (unsigned int) building_id, phase);
                    // flames give their own light: drawn with unlit colours
                    r3d_draw(m->v, m->count, (float) x, tile_at(x, y)->corner[0], (float) y, 0, 1);
                }
            }
        }
    }
}

typedef struct {
    int index;
    float distance;
} chunk_order;

static int compare_chunk_order(const void *a, const void *b)
{
    float da = ((const chunk_order *) a)->distance;
    float db = ((const chunk_order *) b)->distance;
    return da < db ? -1 : (da > db ? 1 : 0);
}

void scene3d_draw(vec3 eye, float max_distance, int draw_figures)
{
    if (!scene.width) {
        return;
    }
    static chunk_order order[MAX_CHUNKS_PER_SIDE * MAX_CHUNKS_PER_SIDE];
    int count = 0;
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            int index = cy * scene.chunks_x + cx;
            chunk *c = &scene.chunks[index];
            if (!c->valid || !c->geometry.count) {
                continue;
            }
            // distance from the eye to the box
            float dx = eye.x < c->box_min.x ? c->box_min.x - eye.x : (eye.x > c->box_max.x ? eye.x - c->box_max.x : 0);
            float dz = eye.z < c->box_min.z ? c->box_min.z - eye.z : (eye.z > c->box_max.z ? eye.z - c->box_max.z : 0);
            float dy = eye.y < c->box_min.y ? c->box_min.y - eye.y : (eye.y > c->box_max.y ? eye.y - c->box_max.y : 0);
            float distance = sqrtf(dx * dx + dy * dy + dz * dz);
            if (distance > max_distance) {
                continue;
            }
            if (!r3d_box_visible(c->box_min, c->box_max)) {
                continue;
            }
            order[count].index = index;
            order[count].distance = distance;
            count++;
        }
    }
    qsort(order, count, sizeof(chunk_order), compare_chunk_order);
    int phase = (int) (time_get_millis() / 60);
    for (int i = 0; i < count; i++) {
        chunk *c = &scene.chunks[order[i].index];
        r3d_draw(c->geometry.v, c->geometry.count, 0, 0, 0, 0, 0);
        int cx = order[i].index % scene.chunks_x;
        int cy = order[i].index / scene.chunks_x;
        // walkers far away are too small to see
        draw_chunk_dynamic(cx, cy, draw_figures && order[i].distance < 70, phase);
    }
    r3d_draw(scene.border.v, scene.border.count, 0, 0, 0, 0, 0);
}

// ---------------------------------------------------------------------------------------------
// Queries

void scene3d_map_size(int *width, int *height)
{
    *width = scene.width;
    *height = scene.height;
}

float scene3d_ground_height(float x, float z)
{
    int tx = (int) floorf(x), tz = (int) floorf(z);
    if (!inside(tx, tz)) {
        return 0;
    }
    int grid_offset = offset_of(tx, tz);
    tile_info *t = tile_at(tx, tz);
    if (map_is_bridge(grid_offset)) {
        return t->corner[0] + map_bridge_height(grid_offset) * PIXELS_TO_WORLD;
    }
    float fx = x - tx, fz = z - tz;
    float top = t->corner[0] + (t->corner[1] - t->corner[0]) * fx;
    float bottom = t->corner[3] + (t->corner[2] - t->corner[3]) * fx;
    return top + (bottom - top) * fz;
}

float scene3d_tile_top(int x, int y)
{
    if (!inside(x, y)) {
        return 0;
    }
    return tile_at(x, y)->top;
}

int scene3d_is_walkable(int x, int y)
{
    if (!inside(x, y)) {
        return 0;
    }
    return tile_at(x, y)->walkable;
}

int scene3d_raycast(vec3 origin, vec3 direction, float max_distance, int *tile_x, int *tile_y, vec3 *hit)
{
    if (!scene.width) {
        return 0;
    }
    vec3 d = v3_normalize(direction);
    float step = 0.04f;
    float travelled = 0;
    // skip quickly to the map's height range
    if (origin.y > 6 && d.y < 0) {
        float t = (origin.y - 6) / -d.y;
        if (t > 0) {
            travelled = t;
        }
    }
    while (travelled < max_distance) {
        vec3 p = v3_add(origin, v3_scale(d, travelled));
        int tx = (int) floorf(p.x), tz = (int) floorf(p.z);
        if (inside(tx, tz)) {
            float ground = scene3d_ground_height(p.x, p.z);
            float top = tile_at(tx, tz)->top;
            // things standing on the tile are treated as a box that fills most of it
            float fx = p.x - tx, fz = p.z - tz;
            int in_box = fx > 0.08f && fx < 0.92f && fz > 0.08f && fz < 0.92f;
            if (p.y <= ground || (in_box && p.y <= top)) {
                *tile_x = tx;
                *tile_y = tz;
                *hit = p;
                return 1;
            }
        } else if (p.y < -1) {
            return 0;
        }
        travelled += step * (1 + travelled * 0.02f);
    }
    return 0;
}

int scene3d_static_triangle_count(void)
{
    int total = 0;
    for (int i = 0; i < scene.chunks_x * scene.chunks_y; i++) {
        total += scene.chunks[i].geometry.count / 3;
    }
    return total;
}

void scene3d_free(void)
{
    for (int i = 0; i < MAX_CHUNKS_PER_SIDE * MAX_CHUNKS_PER_SIDE; i++) {
        mesh_free(&scene.chunks[i].geometry);
        scene.chunks[i].valid = 0;
    }
    mesh_free(&scene.scratch);
    mesh_free(&scene.model);
    mesh_free(&scene.border);
    for (int i = 0; i < MAX_CACHED_FIGURES; i++) {
        mesh_free(&figure_cache.model[i]);
        figure_cache.key[i] = 0;
    }
    figure_cache.count = 0;
    scene.width = scene.height = 0;
    scene.border_width = scene.border_height = 0;
}
