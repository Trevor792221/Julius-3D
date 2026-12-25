#include "scene.h"

#include "building/building.h"
#include "city/view.h"
#include "core/image.h"
#include "core/image_group.h"
#include "core/time.h"
#include "figure/action.h"
#include "figure/figure.h"
#include "game/system.h"
#include "map/bridge.h"
#include "map/building.h"
#include "map/elevation.h"
#include "map/figure.h"
#include "map/grid.h"
#include "map/image.h"
#include "map/random.h"
#include "map/property.h"
#include "map/sprite.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "render3d/artmap.h"
#include "render3d/mesh.h"
#include "render3d/models.h"
#include "render3d/models_creatures.h"
#include "render3d/models_ruins.h"
#include "render3d/raster.h"
#include "render3d/texture.h"
#include "scenario/property.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHUNK_SIZE 16
#define MAX_CHUNKS_PER_SIDE ((GRID_SIZE + CHUNK_SIZE - 1) / CHUNK_SIZE)
#define WATER_DEPTH 0.12f
#define PIXELS_TO_WORLD (1.0f / 60.0f)
#define BRIDGE_PIXEL (1.0f / 36.74f) // the decks of bridges stand as high as in the game's pictures
#define CHECK_INTERVAL_MILLIS 200
// after making a chunk that could wait, this many times as long goes by before the next one
#define REST_FACTOR 3
#define MOST_REST_MILLIS 1000
#define MAX_BUILDING_TILES 5
#define DETAIL_DISTANCE 28.0f

static int photo; // SCENE3D_PHOTO_* flags
static int solo_building; // only this building is shown, with nothing round it (comparing it with its picture)
#define SHADOW_PIXEL_DISTANCE 24.0f

// triangles of a chunk that share a texture
typedef struct {
    int key;          // texture key (texture.h)
    int double_sided;
    int detail;       // BATCH_DETAIL: small detail, left out far away; BATCH_WINDOW, BATCH_FLAME: lit at night
    r3d_tvertex *v;
    int count;
    int capacity;
    unsigned char *baked; // shadows looked up for each vertex, for far away
    int baked_capacity;
    vec3 *bounds;         // lowest and highest corner of each run of BLOCK vertices, to skip what is out of sight
    int bounded;          // vertices the bounds were made for
    int bounds_capacity;
} batch;

#define BLOCK (3 * 96)

typedef struct chunk {
    mesh geometry;    // plain coloured triangles
    batch *batches;   // textured triangles
    int batch_count;
    int batch_capacity;
    int last_batch;   // that something was added to
    vec3 box_min;
    vec3 box_max;
    unsigned int layout; // what stands where, see check_chunks()
    unsigned int look;   // how it looks
    int valid;        // the triangles may be drawn
    int changed;      // but the city looks different by now: CHANGED_LOOK or CHANGED_LAYOUT
    int building;     // is being made anew right now
    vec3 old_min, old_max; // its box before: those shadows go
    int baked;        // shadows of the vertices are up to date
    struct chunk *lod[2]; // simpler copies for far away, made when needed
    int lod_valid[2];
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
    int check_now;    // something was built: do not wait for the next check
    int overlay_type; // that the last check was made with
    int gradual;      // see scene3d_set_gradual()
    time_millis rest_until; // no work on what can wait before this time
    mesh scratch;
    mesh model;
    int use_art;      // the player's choice: game art or plain models
    int art;          // game art is used now
    int orientation;  // 2D map orientation the art was drawn for
    int palette;      // model colours are matched to the game's pictures
} scene = { .use_art = 0 }; // the generated textures look right from every side: the default

// for scene3d_draw_mesh
static chunk preview_chunk;

#define BATCH_DETAIL 1
#define BATCH_WINDOW 2 // windows and doorways: lit from inside at night
#define BATCH_FLAME 4  // flames and embers: give their own light

// the frame is drawn for night (1, or 2 for a festival): lit windows and flames are marked in the picture
// and the lanterns and braziers are drawn
static int night_marks;

void scene3d_set_night(int night)
{
    night_marks = night;
}

// lanterns and braziers stand in the city while the day and night cycle is on
static int lamp_posts;
static int festive_lamps;

void scene3d_set_lamp_posts(int show, int festive)
{
    lamp_posts = show;
    festive_lamps = festive;
}

/** Whether a model colour is a window or doorway (BATCH_WINDOW), a flame (BATCH_FLAME) or neither */
static int emissive_class(color_t material)
{
    switch (material & 0xffffff) {
        case 0x231c16: // OPENING in the house models
        case 0x221c17: // OPENING_COLOR in the other models
        case 0x3a3028: // WINDOW: temples, workshops, theatres and the rest
        case 0x4a7488: // WINDOW_GLASS
            return BATCH_WINDOW;
        case 0xf2b443: // flames
        case 0xf2c04a:
        case 0xe0782a:
            return BATCH_FLAME;
        default:
            return 0;
    }
}

// the overlay shown now, or 0
static const scene3d_overlay *overlay;

void scene3d_set_overlay(const scene3d_overlay *o)
{
    overlay = o;
}

static color_t overlay_tile_color(int grid_offset)
{
    return overlay && overlay->tile_color ? overlay->tile_color(grid_offset) : 0;
}

#define FIT_CACHE_SIZE 2048

static struct {
    unsigned int key[FIT_CACHE_SIZE];
    signed char turns[FIT_CACHE_SIZE];
    float scale[FIT_CACHE_SIZE];
    int count;
} fit_cache;

// colours matched to the game's pictures, by picture and model
#define PALETTE_CACHE_SIZE 4096

static struct {
    unsigned int key[PALETTE_CACHE_SIZE];
    artmap_palette *palette[PALETTE_CACHE_SIZE];
    int count;
} palette_cache;

#define MAX_CACHED_FIGURES 1024
#define FIGURE_DETAIL_DISTANCE 9.0f // walkers nearer than this get their detailed models

#define FIGURE_SHADOW_POINTS 14
#define FIGURE_SHADOW_DISTANCE 66.0f
#define FIGURE_SHADOW_OPACITY 118
#define MAX_FIGURE_SHADOWS 900
#define MAX_FIGURE_VERTICES 1200000 // kept in all; those in use may be more
#define FIGURE_SLOTS 4096

// Walkers, animals and boats in a pose and a direction, lit for that direction
static struct {
    unsigned int key[MAX_CACHED_FIGURES];
    unsigned int used[MAX_CACHED_FIGURES];
    chunk parts[MAX_CACHED_FIGURES];    // plain triangles in the geometry, those with a pattern in batches
    int vertices[MAX_CACHED_FIGURES];
    float reach[MAX_CACHED_FIGURES];    // how far it goes from its origin
    vec3 shadow[MAX_CACHED_FIGURES][FIGURE_SHADOW_POINTS];  // outline of its shadow on flat ground
    int shadow_points[MAX_CACHED_FIGURES];
    short slot[FIGURE_SLOTS];           // where a key was last found
    int total;
    unsigned int frame;
} figure_cache;

// shadows on the ground are drawn after everything else
static struct {
    int figure[MAX_FIGURE_SHADOWS];
    unsigned int key[MAX_FIGURE_SHADOWS];
    float x[MAX_FIGURE_SHADOWS], y[MAX_FIGURE_SHADOWS], z[MAX_FIGURE_SHADOWS], scale[MAX_FIGURE_SHADOWS];
    int count;
} figure_shadows;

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

/** Whether a tile rises from one level to the next as a cliff */
static int is_cliff(int x, int y)
{
    int grid_offset = offset_of(x, y);
    const float *h = tile_at(x, y)->corner;
    return map_terrain_is(grid_offset, TERRAIN_ELEVATION) &&
        !map_terrain_is(grid_offset, TERRAIN_ACCESS_RAMP | TERRAIN_WATER | TERRAIN_BUILDING) &&
        (h[0] != h[1] || h[1] != h[2] || h[2] != h[3]);
}

/** Where a ramp of 2x2 tiles rises to: south, west, north or east (0-3); (x, y) becomes its first tile. -1 if it is none */
static int ramp_direction(int *x, int *y)
{
    int grid_offset = offset_of(*x, *y);
    if (!map_terrain_is(grid_offset, TERRAIN_ACCESS_RAMP) || map_property_multi_tile_size(grid_offset) != 2) {
        return -1;
    }
    *x -= map_property_multi_tile_x(grid_offset) != 0;
    *y -= map_property_multi_tile_y(grid_offset) != 0;
    if (!inside(*x, *y) || !inside(*x + 1, *y + 1)) {
        return -1;
    }
    int a = map_elevation_at(offset_of(*x, *y)), b = map_elevation_at(offset_of(*x + 1, *y));
    int c = map_elevation_at(offset_of(*x + 1, *y + 1)), d = map_elevation_at(offset_of(*x, *y + 1));
    int east = b + c - a - d, south = c + d - a - b;
    return east || south ? (abs(south) >= abs(east) ? (south > 0 ? 0 : 2) : (east > 0 ? 3 : 1)) : -1;
}

/** A ramp rises evenly over both of its tiles */
static void set_ramp_heights(int x, int y, float *corner)
{
    int x0 = x, y0 = y, towards = ramp_direction(&x0, &y0);
    if (towards < 0) {
        return;
    }
    int low = map_elevation_at(offset_of(x0, y0));
    for (int i = 1; i < 4; i++) {
        int e = map_elevation_at(offset_of(x0 + (i & 1), y0 + (i >> 1)));
        low = e < low ? e : low;
    }
    for (int i = 0; i < 4; i++) {
        int cx = x - x0 + (i == 1 || i == 2), cy = y - y0 + (i >> 1);
        int up = towards == 0 ? cy : (towards == 1 ? 2 - cx : (towards == 2 ? 2 - cy : cx));
        corner[i] = (low + up * 0.5f) * MODEL_ELEVATION_HEIGHT;
    }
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
                set_ramp_heights(x, y, t->corner);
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
// Textured triangles

static r3d_tvertex *batch_reserve(chunk *c, int key, int double_sided, int detail, int count)
{
    batch *b = 0;
    // mostly the same one as the last time
    if (c->last_batch < c->batch_count && c->batches[c->last_batch].key == key &&
        c->batches[c->last_batch].double_sided == double_sided && c->batches[c->last_batch].detail == detail) {
        b = &c->batches[c->last_batch];
    }
    for (int i = c->batch_count - 1; i >= 0 && !b; i--) {
        if (c->batches[i].key == key && c->batches[i].double_sided == double_sided &&
            c->batches[i].detail == detail) {
            b = &c->batches[i];
            c->last_batch = i;
        }
    }
    if (!b) {
        if (c->batch_count == c->batch_capacity) {
            int capacity = c->batch_capacity ? c->batch_capacity * 2 : 16;
            batch *batches = realloc(c->batches, capacity * sizeof(batch));
            if (!batches) {
                return 0;
            }
            c->batches = batches;
            c->batch_capacity = capacity;
        }
        c->last_batch = c->batch_count;
        b = &c->batches[c->batch_count++];
        memset(b, 0, sizeof(batch));
        b->key = key;
        b->double_sided = double_sided;
        b->detail = detail;
    }
    if (b->count + count > b->capacity) {
        int capacity = b->capacity ? b->capacity * 2 : 96;
        while (capacity < b->count + count) {
            capacity *= 2;
        }
        r3d_tvertex *v = realloc(b->v, capacity * sizeof(r3d_tvertex));
        if (!v) {
            return 0;
        }
        b->v = v;
        b->capacity = capacity;
    }
    r3d_tvertex *out = &b->v[b->count];
    b->count += count;
    return out;
}

static void unbake(chunk *c)
{
    c->baked = 0;
    for (int i = 0; i < 2; i++) {
        if (c->lod[i]) {
            c->lod[i]->baked = 0;
        }
    }
}

static void clear_batches(chunk *c)
{
    unbake(c);
    c->lod_valid[0] = c->lod_valid[1] = 0;
    for (int i = 0; i < c->batch_count; i++) {
        c->batches[i].count = c->batches[i].bounded = 0;
    }
}

static void free_batches(chunk *c)
{
    for (int i = 0; i < c->batch_count; i++) {
        free(c->batches[i].v);
        free(c->batches[i].baked);
        free(c->batches[i].bounds);
    }
    free(c->batches);
    c->batches = 0;
    c->batch_count = 0;
    c->batch_capacity = 0;
}

// texture coordinates for a generated pattern on a surface with this normal
/**
 * Pattern coordinates of a point. Walls count their height from `foot` (the foot of the model),
 * so the bottom of a wall pattern is at the foot of every wall. Roof slopes run their tile
 * courses across the slope, with the lower edge of each course downhill.
 */
static void pattern_uv(vec3 p, vec3 n, float foot, float *u, float *v)
{
    const float s = TEXTURE3D_PATTERN_SCALE;
    float ax = fabsf(n.x), ay = fabsf(n.y), az = fabsf(n.z);
    if (n.y > 0.3f && n.y < 0.95f) {
        if (ax > az) {
            *u = p.z * s;
            *v = (n.x > 0 ? p.x : -p.x) * s;
        } else {
            *u = p.x * s;
            *v = (n.z > 0 ? p.z : -p.z) * s;
        }
    } else if (ay >= ax && ay >= az) {
        *u = p.x * s;
        *v = p.z * s;
    } else if (ax > az) {
        *u = p.z * s;
        *v = -(p.y - foot) * s;
    } else {
        *u = p.x * s;
        *v = -(p.y - foot) * s;
    }
}

/** Moves the pattern coordinates of a triangle by whole repeats, close to 0 (keeps them precise) */
static void wrap_pattern_uv(r3d_tvertex *out)
{
    const float repeat = TEXTURE3D_PATTERN_SCALE * 8;
    float su = floorf(out[0].u / repeat) * repeat;
    float sv = floorf(out[0].v / repeat) * repeat;
    for (int k = 0; k < 3; k++) {
        out[k].u -= su;
        out[k].v -= sv;
    }
}

static int pattern_key(color_t base, vec3 n)
{
    int asked = (int) (base >> 24); // see PATTERN_COLOR
    if (asked > 0 && asked <= PATTERN_COUNT) {
        return TEXTURE3D_PATTERN | (asked - 1);
    }
    int vertical = fabsf(n.y) < 0.5f;
    int roof = n.y > 0.3f && n.y < 0.95f;
    return TEXTURE3D_PATTERN | texture3d_pattern_for(base, vertical, roof);
}

static int texel_opaque(const r3d_texture *t, float u, float v)
{
    int x = (int) u, y = (int) v;
    if (x < 0 || y < 0 || x >= t->width || y >= t->height) {
        return 0;
    }
    return (t->pixels[y * t->width + x] & 0xff000000) != 0;
}

/**
 * Adds a model to a chunk: turned around the pivot by quarter turns, its height scaled, then
 * moved to (dx, dy, dz). `arts` holds the art for each tile of a `tiles` x `tiles` footprint at
 * (dx, dz) (key 0: none), or is null. Surfaces get the game art where it shows them (or its
 * mirrored front for the back), and a generated pattern everywhere else. Returns the top.
 */
static float emit_model(chunk *c, const mesh *src, float dx, float dy, float dz, int turns,
    float pivot_x, float pivot_z, float height_scale, const art_projection *arts, int tiles,
    const artmap_palette *palette)
{
    static const float COS[4] = { 1, 0, -1, 0 };
    static const float SIN[4] = { 0, 1, 0, -1 };
    int q = ((turns % 4) + 4) % 4;
    float ca = COS[q], sa = SIN[q];
    float top = dy;
    int texture_key = 0;
    const r3d_texture *art_texture = 0;
    color_t last_from = 0, last_to = 0;
    if (palette) {
        last_from = src->count ? ~src->v[0].color : 0;
    }
    for (int t = 0; t < src->count / 3; t++) {
        vec3 n = src->normals[t];
        vec3 rn = v3(n.x * ca + n.z * sa, n.y / height_scale, -n.x * sa + n.z * ca);
        rn = v3_normalize(rn);
        vec3 p[3];
        color_t base[3];
        color_t material = src->v[t * 3].color; // the pattern goes by the model's own colour
        float vertex_light[3];
        float vertex_direct[3];
        vec3 vertex_normal[3];
        for (int k = 0; k < 3; k++) {
            const r3d_vertex *s = &src->v[t * 3 + k];
            vec3 sn = src->vertex_normals[t * 3 + k];
            if (k && sn.x == src->vertex_normals[t * 3].x && sn.y == src->vertex_normals[t * 3].y &&
                sn.z == src->vertex_normals[t * 3].z) {
                // most triangles are flat
                vertex_light[k] = vertex_light[0];
                vertex_direct[k] = vertex_direct[0];
                vertex_normal[k] = vertex_normal[0];
            } else {
                vec3 rsn = v3_normalize(v3(sn.x * ca + sn.z * sa, sn.y / height_scale, -sn.x * sa + sn.z * ca));
                vertex_light[k] = mesh_light_factor(rsn);
                vertex_direct[k] = mesh_direct_light(rsn);
                vertex_normal[k] = rsn;
            }
            float x = s->x - pivot_x, z = s->z - pivot_z;
            p[k] = v3(x * ca + z * sa + pivot_x + dx, s->y * height_scale + dy, -x * sa + z * ca + pivot_z + dz);
            if (!palette) {
                base[k] = s->color;
            } else if (s->color == last_from) {
                base[k] = last_to;
            } else {
                last_from = s->color;
                last_to = base[k] = artmap_palette_apply(palette, s->color);
            }
            if (p[k].y > top) {
                top = p[k].y;
            }
        }
        const art_projection *art = 0;
        if (arts && rn.y > -0.3f) {
            int tx = (int) floorf((p[0].x + p[1].x + p[2].x) / 3 - dx);
            int tz = (int) floorf((p[0].z + p[1].z + p[2].z) / 3 - dz);
            tx = tx < 0 ? 0 : (tx >= tiles ? tiles - 1 : tx);
            tz = tz < 0 ? 0 : (tz >= tiles ? tiles - 1 : tz);
            art = &arts[tz * tiles + tx];
            if (!art->key) {
                art = 0;
            }
        }
        if (art && art->key != texture_key) {
            texture_key = art->key;
            art_texture = texture3d_get(art->key);
        }
        int use_art = art && art_texture && artmap_visibility(rn) > 0.2f;
        float uv[3][2];
        int front = 0;
        if (use_art) {
            front = artmap_faces_camera(rn);
            for (int k = 0; k < 3; k++) {
                artmap_project(art, p[k], rn, !front, &uv[k][0], &uv[k][1]);
            }
            // nothing of the image there (outside the picture): use a pattern instead
            float cu = (uv[0][0] + uv[1][0] + uv[2][0]) / 3, cv = (uv[0][1] + uv[1][1] + uv[2][1]) / 3;
            if (!texel_opaque(art_texture, cu, cv) && !texel_opaque(art_texture, uv[0][0], uv[0][1]) &&
                !texel_opaque(art_texture, uv[1][0], uv[1][1]) && !texel_opaque(art_texture, uv[2][0], uv[2][1])) {
                use_art = 0;
            }
        }
        int detail = ((src->flags[t] & MESH_DETAIL) ? BATCH_DETAIL : 0) | emissive_class(material);
        r3d_tvertex *out = use_art ? batch_reserve(c, art->key, src->double_sided, detail, 3) :
            batch_reserve(c, pattern_key(material, rn), src->double_sided, detail, 3);
        if (!out) {
            return top;
        }
        for (int k = 0; k < 3; k++) {
            out[k].x = p[k].x;
            out[k].y = p[k].y;
            out[k].z = p[k].z;
            int same = k && base[k] == base[0] && vertex_light[k] == vertex_light[0];
            out[k].color = same ? out[0].color : color_scale(base[k], vertex_light[k]);
            out[k].shade = r3d_shade(vertex_direct[k], vertex_normal[k].x, vertex_normal[k].y, vertex_normal[k].z);
            if (use_art) {
                out[k].u = uv[k][0];
                out[k].v = uv[k][1];
                // the art has its own shading; the mirrored back is a little darker
                out[k].light = front ? 1.0f : 0.84f;
            } else {
                pattern_uv(p[k], rn, dy, &out[k].u, &out[k].v);
                out[k].light = 1;
            }
        }
        if (!use_art) {
            wrap_pattern_uv(out);
        }
    }
    return top;
}

/** Adds one terrain triangle: game art projected straight down (vertical 0), or a pattern */
static void emit_surface(chunk *c, vec3 a, vec3 b, vec3 d, const color_t *colors, const art_projection *art,
    int pattern)
{
    vec3 n = v3_normalize(v3_cross(v3_sub(b, a), v3_sub(d, a)));
    float light = mesh_light_factor(n);
    const r3d_texture *texture = art ? texture3d_get(art->key) : 0;
    int key = texture ? art->key : TEXTURE3D_PATTERN | pattern;
    r3d_tvertex *out = batch_reserve(c, key, 0, 0, 3);
    if (!out) {
        return;
    }
    vec3 p[3] = { a, b, d };
    // the art is shaded for flat ground already: only slopes get extra light or shade
    float art_light = light / mesh_light_factor(v3(0, 1, 0));
    unsigned int shade = r3d_shade(mesh_direct_light(n), n.x * 0.3f, n.y * 0.3f, n.z * 0.3f);
    for (int k = 0; k < 3; k++) {
        out[k].x = p[k].x;
        out[k].y = p[k].y;
        out[k].z = p[k].z;
        out[k].shade = shade;
        out[k].color = color_scale(colors[k], light);
        if (texture) {
            artmap_project(art, p[k], n, 0, &out[k].u, &out[k].v);
            out[k].light = art_light;
        } else {
            pattern_uv(p[k], n, 0, &out[k].u, &out[k].v);
            out[k].light = 1;
        }
    }
    if (!texture) {
        wrap_pattern_uv(out);
    }
}

static unsigned int fit_key(int image_key, unsigned int signature, int vertex_count)
{
    unsigned int h = (unsigned int) image_key * 2654435761u;
    h ^= signature * 40503u + (unsigned int) vertex_count * 97u;
    return h ? h : 1;
}

/** Turn and height scale that make a model match its image, cached */
static void fitted(const art_projection *art, const mesh *model, float dx, float dz, float pivot_x,
    float pivot_z, int allowed_turns, unsigned int signature, int *turns, float *scale)
{
    unsigned int key = fit_key(art->key, signature, model->count);
    unsigned int slot = key % FIT_CACHE_SIZE;
    for (int probe = 0; probe < FIT_CACHE_SIZE; probe++) {
        unsigned int i = (slot + probe) % FIT_CACHE_SIZE;
        if (fit_cache.key[i] == key) {
            *turns = fit_cache.turns[i];
            *scale = fit_cache.scale[i];
            return;
        }
        if (fit_cache.key[i] == 0) {
            if (!artmap_fit(art, model, dx, dz, pivot_x, pivot_z, allowed_turns, turns, scale)) {
                *turns = 0;
                *scale = 1;
            }
            if (fit_cache.count < FIT_CACHE_SIZE * 3 / 4) {
                fit_cache.key[i] = key;
                fit_cache.turns[i] = (signed char) *turns;
                fit_cache.scale[i] = *scale;
                fit_cache.count++;
            }
            return;
        }
    }
    *turns = 0;
    *scale = 1;
}

static void reset_fit_cache(void)
{
    memset(&fit_cache, 0, sizeof(fit_cache));
    for (int i = 0; i < PALETTE_CACHE_SIZE; i++) {
        free(palette_cache.palette[i]);
    }
    memset(&palette_cache, 0, sizeof(palette_cache));
}

/**
 * The model's colours as the picture shows them (see artmap_match_colors), cached by picture and
 * kind of model.
 */
static const artmap_palette *matched_palette(const art_projection *art, const mesh *model, float dx, float dz,
    float pivot, unsigned int signature, float min_match)
{
    static artmap_palette uncached;
    // one palette for each picture and kind of model: models of a kind vary a little, and take
    // the change of their nearest colour
    unsigned int key = fit_key(art->key, signature * 7u + 3u, 0);
    unsigned int slot = key % PALETTE_CACHE_SIZE;
    int free_slot = -1;
    for (int probe = 0; probe < PALETTE_CACHE_SIZE; probe++) {
        unsigned int i = (slot + probe) % PALETTE_CACHE_SIZE;
        if (palette_cache.key[i] == key) {
            return palette_cache.palette[i];
        }
        if (palette_cache.key[i] == 0) {
            free_slot = (int) i;
            break;
        }
    }
    // which way the model is turned hardly matters for its colours: only its height is fitted
    float scale = artmap_fit_height(art, model, dx, dz, pivot, pivot);
    artmap_palette *palette = &uncached;
    if (free_slot >= 0 && palette_cache.count < PALETTE_CACHE_SIZE * 3 / 4) {
        artmap_palette *stored = malloc(sizeof(artmap_palette));
        if (stored) {
            palette = stored;
        }
    }
    if (!artmap_match_colors(art, model, dx, dz, pivot, pivot, 0, scale, min_match, palette)) {
        palette->count = 0;
        palette->changed = 0;
    }
    if (palette != &uncached) {
        palette_cache.key[free_slot] = key;
        palette_cache.palette[free_slot] = palette;
        palette_cache.count++;
    }
    return palette->changed ? palette : 0;
}

static int is_group_origin(int ox, int oy, int size, int image_id)
{
    if (!inside(ox, oy) || !inside(ox + size - 1, oy + size - 1)) {
        return 0;
    }
    // the footprint's draw tile is its left-most tile on screen; it carries the image
    int tx, ty;
    artmap_draw_tile(ox, oy, size, &tx, &ty);
    int g = offset_of(tx, ty);
    return map_property_is_draw_tile(g) && map_image_at(g) == image_id && map_property_multi_tile_size(g) == size;
}

/**
 * Projection for the image on a tile. Buildings and multi-tile terrain images (large rocks,
 * meadows, ramps) share one image over their footprint; a farm's crop tiles have their own.
 */
/**
 * The game's pictures projected onto the 3D models. Off: each picture was drawn from one fixed
 * camera and rarely matches the shape of a detailed model, so from most angles it smeared into
 * a mess. The pictures stay on the flat ground (grass, roads, plazas, water) and on the walkers;
 * the models are painted with the generated textures.
 */
#define ART_ON_MODELS 0

static int tile_art(int x, int y, float base, art_projection *art)
{
    int grid_offset = offset_of(x, y);
    int image_id = map_image_at(grid_offset);
    if (image_id <= 0) {
        return 0;
    }
    int size = map_property_multi_tile_size(grid_offset);
    if (size <= 1) {
        return artmap_setup(art, image_id, x, y, 1, base);
    }
    // the tile knows where it is in its group
    int ox = x - map_property_multi_tile_x(grid_offset);
    int oy = y - map_property_multi_tile_y(grid_offset);
    if (is_group_origin(ox, oy, size, image_id)) {
        return artmap_setup(art, image_id, ox, oy, size, base);
    }
    for (int dy = 0; dy < size; dy++) {
        for (int dx = 0; dx < size; dx++) {
            if (is_group_origin(x - dx, y - dy, size, image_id)) {
                return artmap_setup(art, image_id, x - dx, y - dy, size, base);
            }
        }
    }
    return artmap_setup(art, image_id, x, y, 1, base);
}

// ---------------------------------------------------------------------------------------------
// Terrain colours

static color_t grass_color(void)
{
    switch (scene.climate) {
        case CLIMATE_NORTHERN: return 0x5f8440;
        case CLIMATE_DESERT: return 0xc4b48a;
        default: return 0x779040;
    }
}

/** What the open land is covered with */
static int ground_pattern(void)
{
    return scene.climate == CLIMATE_DESERT ? PATTERN_DESERT : PATTERN_MEADOW;
}

static int is_house_tile(int grid_offset)
{
    int building_id = map_building_at(grid_offset);
    return building_id && building_get(building_id)->house_size > 0;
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

/** Whether a tile of water has a bank: next to land, without a building of the harbour on it */
static int is_shore(int x, int y)
{
    int grid_offset = offset_of(x, y);
    return map_terrain_is(grid_offset, TERRAIN_WATER) && !map_terrain_is(grid_offset, TERRAIN_BUILDING) &&
        water_has_land_near(x, y);
}

static color_t terrain_color(int x, int y, int grid_offset)
{
    int terrain = map_terrain_get(grid_offset);
    unsigned int seed = tile_hash(x, y);
    color_t c;
    if (terrain & TERRAIN_WATER) {
        return model_water_color(scene.climate);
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
        if (is_house_tile(grid_offset)) {
            // grass worn by the people living there
            return color_vary(color_mix(grass_color(), 0x9c8a68, 0.3f), seed, 0.04f);
        }
        return color_vary(0x9c9078, seed, 0.03f);
    }
    if (terrain & (TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP)) {
        c = terrain & TERRAIN_ACCESS_RAMP ? 0xa89a7c : 0x8f8466;
        return color_vary(c, seed, 0.05f);
    }
    if (terrain & TERRAIN_ROCK) {
        return color_vary(grass_color(), seed, 0.05f); // they stand on the grass
    }
    if (terrain & TERRAIN_RUBBLE) {
        return color_vary(0x8d7c56, seed, 0.05f);
    }
    if (terrain & TERRAIN_TREE) {
        return color_vary(color_scale(grass_color(), 0.93f), seed, 0.05f);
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
        return color_scale(model_water_color(scene.climate), 0.8f);
    }
    (void) x;
    (void) y;
    return scene.climate == CLIMATE_DESERT ? 0xb09a6a : 0x8f7f5f;
}

// ---------------------------------------------------------------------------------------------
// Building the chunks

/** Rubble that stands as a 3D model: not under water, on a road or on other features */
static int is_rubble(int grid_offset)
{
    return map_terrain_is(grid_offset, TERRAIN_RUBBLE) && !map_terrain_is(grid_offset, TERRAIN_WATER | TERRAIN_BUILDING |
        TERRAIN_ROAD | TERRAIN_WALL | TERRAIN_AQUEDUCT | TERRAIN_TREE | TERRAIN_ROCK | TERRAIN_SHRUB | TERRAIN_GARDEN);
}

static int terrain_pattern(int grid_offset)
{
    int terrain = map_terrain_get(grid_offset);
    if (terrain & TERRAIN_WATER) {
        return PATTERN_SEA;
    }
    if (terrain & TERRAIN_ROAD) {
        return map_property_is_plaza_or_earthquake(grid_offset) ? PATTERN_PAVING :
            (scene.climate == CLIMATE_DESERT ? PATTERN_SAND : PATTERN_PAVING);
    }
    if (terrain & TERRAIN_BUILDING) {
        // houses stand in their own yards on the grass; other buildings on paving
        return is_house_tile(grid_offset) ? ground_pattern() :
            PATTERN_PAVING;
    }
    if (terrain & TERRAIN_ELEVATION) {
        return PATTERN_ROCK;
    }
    if (terrain & (TERRAIN_ACCESS_RAMP | TERRAIN_RUBBLE)) {
        return PATTERN_SAND;
    }
    return ground_pattern();
}

/** Colour at a tile corner: blended with the tiles around it that look alike, for smooth ground */
static color_t corner_color(int cx, int cy, int pattern, color_t own)
{
    int r = 0, g = 0, b = 0, count = 0;
    for (int dy = -1; dy <= 0; dy++) {
        for (int dx = -1; dx <= 0; dx++) {
            int x = cx + dx, y = cy + dy;
            if (!inside(x, y)) {
                continue;
            }
            int grid_offset = offset_of(x, y);
            if (terrain_pattern(grid_offset) != pattern) {
                continue;
            }
            color_t c = terrain_color(x, y, grid_offset);
            r += (c >> 16) & 0xff;
            g += (c >> 8) & 0xff;
            b += c & 0xff;
            count++;
        }
    }
    if (!count) {
        return own;
    }
    return ((color_t) (r / count) << 16) | ((color_t) (g / count) << 8) | (color_t) (b / count);
}

/** Whether a building stands: not one that is demolished but still on the map until the game goes on */
static int is_standing(const building *b)
{
    return b->state == BUILDING_STATE_IN_USE || b->state == BUILDING_STATE_CREATED;
}

/** Whether a tile's ground is drawn by the building on it (a quarry's pit goes below the ground) */
static int ground_in_model(int grid_offset)
{
    if (!map_terrain_is(grid_offset, TERRAIN_BUILDING)) {
        return 0;
    }
    building *b = building_main(building_get(map_building_at(grid_offset)));
    if (!b->id || !is_standing(b) || !model_has_own_ground(b->type)) {
        return 0;
    }
    if ((overlay && !overlay->show_building(b)) || (solo_building && b->id != solo_building)) {
        return 0;
    }
    return 1;
}

static shore_tile shore_at(int x, int y)
{
    static const int DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, DY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
    shore_tile s;
    memset(&s, 0, sizeof(s));
    for (int i = 0; i < 8; i++) {
        int nx = x + DX[i], ny = y + DY[i];
        if (inside(nx, ny)) {
            if (!map_terrain_is(offset_of(nx, ny), TERRAIN_WATER)) {
                s.land |= 1 << i;
            } else if (!(i & 1) && map_terrain_is(offset_of(nx, ny), TERRAIN_BUILDING)) {
                s.ends |= 1 << (i / 2);
            }
        } else if (!(i & 1)) {
            s.ends |= 1 << (i / 2);
        }
    }
    int image = map_image_at(offset_of(x, y));
    int walled = image - image_group(GROUP_TERRAIN_WATER_SHORE);
    s.picture = walled >= 8 && walled < 20 ? MODEL_QUAY + walled : image - image_group(GROUP_TERRAIN_WATER);
    s.climate = scene.climate;
    s.x = (float) x;
    s.z = (float) y;
    s.depth = WATER_DEPTH;
    s.ground_pattern = ground_pattern();
    s.ground = grass_color();
    return s;
}

static int is_crack(int x, int y)
{
    // rock with the mark of a plaza
    int grid_offset = offset_of(x, y);
    return map_terrain_is(grid_offset, TERRAIN_ROCK) && !map_terrain_is(grid_offset, TERRAIN_ROAD) &&
        map_property_is_plaza_or_earthquake(grid_offset);
}

static shore_tile crack_at(int x, int y)
{
    shore_tile s = shore_at(x, y);
    s.land = s.ends = s.picture = 0;
    for (int i = 0; i < 8; i++) {
        static const int DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, DY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
        if (!inside(x + DX[i], y + DY[i]) || !is_crack(x + DX[i], y + DY[i])) {
            s.land |= 1 << i;
        }
    }
    s.depth = 0.42f;
    s.is_crack = 1;
    return s;
}

static float lowest_corner(const tile_info *t)
{
    return fminf(fminf(t->corner[0], t->corner[1]), fminf(t->corner[2], t->corner[3]));
}

static cliff_tile cliff_at(int x, int y)
{
    static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
    const tile_info *t = tile_at(x, y);
    cliff_tile c;
    memset(&c, 0, sizeof(c));
    for (int i = 0; i < 4; i++) {
        c.corner[i] = t->corner[i] - lowest_corner(t);
        int differs = t->corner[i] != t->corner[(i + 1) & 3], nx = x + DX[i], ny = y + DY[i];
        if (differs && (!inside(nx, ny) || !is_cliff(nx, ny))) {
            c.ends |= 1 << i;
        }
    }
    c.climate = scene.climate;
    c.x = (float) x;
    c.z = (float) y;
    c.ground_pattern = ground_pattern();
    c.ground = grass_color();
    return c;
}

/** What lies on a tile with a road */
typedef enum { NO_ROAD, ROAD_PAVED, ROAD_TRODDEN, ROAD_PLAZA } road_kind;

static road_kind road_at(int x, int y)
{
    if (!inside(x, y)) {
        return NO_ROAD;
    }
    int grid_offset = offset_of(x, y);
    if (!map_terrain_is(grid_offset, TERRAIN_ROAD) || map_terrain_is(grid_offset, TERRAIN_BUILDING | TERRAIN_WATER | TERRAIN_ACCESS_RAMP) ||
        is_slope(grid_offset)) {
        return NO_ROAD;
    }
    if (map_property_is_plaza_or_earthquake(grid_offset)) {
        return ROAD_PLAZA;
    }
    int image_id = map_image_at(grid_offset);
    if (map_terrain_is(grid_offset, TERRAIN_AQUEDUCT)) {
        return (image_id - image_group(GROUP_BUILDING_AQUEDUCT)) % 15 < 2 ? ROAD_PAVED : ROAD_TRODDEN;
    }
    int picture = image_id - image_group(GROUP_TERRAIN_ROAD);
    return picture >= 49 && picture < 67 ? ROAD_TRODDEN : ROAD_PAVED;
}

static path_tile path_of(int x, int y)
{
    static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
    path_tile p = { x, y, 0, scene.climate, ground_pattern(), grass_color() };
    for (int i = 0; i < 4; i++) {
        if (inside(x + DX[i], y + DY[i]) && map_terrain_is(offset_of(x + DX[i], y + DY[i]), TERRAIN_ROAD | TERRAIN_ACCESS_RAMP)) {
            p.towards |= 1 << i;
        }
    }
    return p;
}

/** Shaped land, with grass from the game's own pictures where it has the colour of the ground */
static void add_land(chunk *c, int x, int y)
{
    mesh *m = &scene.scratch;
    mesh_clear(m);
    if (is_cliff(x, y)) {
        cliff_tile cliff = cliff_at(x, y);
        model_cliff(m, &cliff);
    } else if (road_at(x, y) == ROAD_TRODDEN) {
        path_tile path = path_of(x, y);
        model_path(m, &path);
    } else {
        shore_tile s = is_crack(x, y) ? crack_at(x, y) : shore_at(x, y);
        model_shore(m, &s);
    }
    art_projection art;
    int grass = image_group(GROUP_TERRAIN_GRASS_1) + (map_random_get(offset_of(x, y)) & 7);
    int has_art = scene.art && artmap_setup(&art, grass, x, y, 1, 0);
    art.vertical = 0;
    const int own_pattern = ground_pattern();
    const color_t ground = grass_color();
    float base = lowest_corner(tile_at(x, y));
    for (int i = 0; i + 2 < m->count; i += 3) {
        vec3 p[3];
        color_t colors[3];
        for (int k = 0; k < 3; k++) {
            p[k] = v3(x + m->v[i + k].x, base + m->v[i + k].y, y + m->v[i + k].z);
            colors[k] = m->v[i + k].color & 0xffffff;
        }
        int pattern = (int) (m->v[i].color >> 24) - 1;
        int is_ground = pattern == own_pattern && colors[0] == ground;
        emit_surface(c, p[0], p[1], p[2], colors, is_ground && has_art ? &art : 0, pattern);
    }
}

static void add_terrain_tile(chunk *c, int x, int y)
{
    int grid_offset = offset_of(x, y);
    int own_ground = ground_in_model(grid_offset); // only the skirts: the building draws the top
    tile_info *t = tile_at(x, y);
    color_t color = terrain_color(x, y, grid_offset);
    int pattern = terrain_pattern(grid_offset);
    color_t corner[4] = {
        corner_color(x, y, pattern, color), corner_color(x + 1, y, pattern, color),
        corner_color(x + 1, y + 1, pattern, color), corner_color(x, y + 1, pattern, color)
    };
    art_projection art;
    // the ground under a building is hidden by its model: a pattern is enough there
    int has_art = 0;
    int house = map_terrain_is(grid_offset, TERRAIN_BUILDING) && is_house_tile(grid_offset);
    color_t tint = overlay_tile_color(grid_offset);
    int shaped = !tint && (is_shore(x, y) || is_cliff(x, y) || is_crack(x, y) || road_at(x, y) == ROAD_TRODDEN);
    if (tint) {
        // overlay colours (water coverage, desirability...): plain and even, like the 2D tiles
        color = tint;
        for (int i = 0; i < 4; i++) {
            corner[i] = tint;
        }
        pattern = PATTERN_SAND;
    } else if (road_at(x, y) == ROAD_PAVED || road_at(x, y) == ROAD_PLAZA) {
        // stones of its own, sharp from nearby too
        color = color_vary(0xdcd2be, tile_hash(x, y), 0.03f);
        for (int i = 0; i < 4; i++) {
            corner[i] = color;
        }
        pattern = PATTERN_COBBLES;
    } else if (scene.art && !map_terrain_is(grid_offset, TERRAIN_WATER) && (house || !map_terrain_is(grid_offset, TERRAIN_BUILDING))) {
        int wild = map_image_at(grid_offset) - image_group(GROUP_TERRAIN_GRASS_2);
        if (!ART_ON_MODELS && (house || map_terrain_is(grid_offset, TERRAIN_TREE | TERRAIN_ROCK |
            TERRAIN_SHRUB | TERRAIN_GARDEN) || (scene.climate == CLIMATE_CENTRAL && wild >= 0 && wild < 8))) {
            // the picture of a tree or a rock laid flat would smudge the ground under its 3D
            // model: plain grass from the game's own grass pictures instead
            int grass = image_group(GROUP_TERRAIN_GRASS_1) + (map_random_get(grid_offset) & 7);
            has_art = artmap_setup(&art, grass, x, y, 1, 0);
        } else if (!ART_ON_MODELS && map_terrain_is(grid_offset, TERRAIN_AQUEDUCT | TERRAIN_WALL)) {
            // the same for walls and aqueducts
            int ground = image_group(GROUP_TERRAIN_GRASS_1) + (map_random_get(grid_offset) & 7);
            has_art = artmap_setup(&art, ground, x, y, 1, 0);
        } else if (!ART_ON_MODELS && is_rubble(grid_offset)) {
            has_art = 0; // bare earth under the ruined walls, which the picture shows lying flat
        } else {
            has_art = tile_art(x, y, 0, &art);
        }
    }
    if (has_art) {
        art.vertical = 0; // terrain art is drawn flat, whatever the height
    }
    const art_projection *top_art = has_art ? &art : 0;
    vec3 p0 = v3((float) x, t->corner[0], (float) y);
    vec3 p1 = v3((float) x + 1, t->corner[1], (float) y);
    vec3 p2 = v3((float) x + 1, t->corner[2], (float) y + 1);
    vec3 p3 = v3((float) x, t->corner[3], (float) y + 1);
    // counter-clockwise seen from above: p0, p3, p2, p1
    int rx = x, ry = y;
    if (own_ground || (!tint && ramp_direction(&rx, &ry) >= 0)) {
        // nothing: the building's model has the ground with its pit, and a ramp has its stairs
    } else if (shaped) {
        add_land(c, x, y);
    } else if (t->corner[0] == t->corner[2]) {
        const color_t first[3] = { corner[0], corner[3], corner[2] }, second[3] = { corner[0], corner[2], corner[1] };
        emit_surface(c, p0, p3, p2, first, top_art, pattern);
        emit_surface(c, p0, p2, p1, second, top_art, pattern);
    } else {
        const color_t first[3] = { corner[0], corner[3], corner[1] }, second[3] = { corner[1], corner[3], corner[2] };
        emit_surface(c, p0, p3, p1, first, top_art, pattern);
        emit_surface(c, p1, p3, p2, second, top_art, pattern);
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
    mesh *m = &scene.scratch;
    mesh_clear(m);
    for (int side = 0; side < 4; side++) {
        int nx = x + DX[side], ny = y + DY[side];
        float ha = t->corner[EDGE_A[side]];
        float hb = t->corner[EDGE_B[side]];
        float la, lb;
        if (inside(nx, ny)) {
            tile_info *n = tile_at(nx, ny);
            la = n->corner[NEIGHBOUR_A[side]];
            lb = n->corner[NEIGHBOUR_B[side]];
            if (!tint && !map_terrain_is(grid_offset, TERRAIN_WATER) && is_shore(nx, ny)) {
                // the bank begins at the height of the land
                la += WATER_DEPTH;
                lb += WATER_DEPTH;
            } else if (is_cliff(nx, ny) && !is_cliff(x, y)) {
                // cliffs are hollow at their foot
                la = lb = fminf(la, lb);
            }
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
    int skirt_pattern = map_terrain_is(grid_offset, TERRAIN_WATER) ? PATTERN_SEA : PATTERN_ROCK;
    for (int i = 0; i + 2 < m->count; i += 3) {
        const color_t colors[3] = { m->v[i].color, m->v[i].color, m->v[i].color };
        emit_surface(c, v3(m->v[i].x, m->v[i].y, m->v[i].z), v3(m->v[i + 1].x, m->v[i + 1].y, m->v[i + 1].z),
            v3(m->v[i + 2].x, m->v[i + 2].y, m->v[i + 2].z), colors, 0, skirt_pattern);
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

/** What the aqueduct on a tile joins, by the rules of the game: a reservoir only in the middle of its side */
static int aqueduct_connections(int x, int y)
{
    static const int DX[4] = { 0, 1, 0, -1 };
    static const int DY[4] = { -1, 0, 1, 0 };
    int over_road = map_terrain_is(offset_of(x, y), TERRAIN_ROAD);
    int found = 0, road = 0;
    for (int d = 0; d < 4; d++) {
        int nx = x + DX[d], ny = y + DY[d];
        if (!inside(nx, ny)) {
            continue;
        }
        int grid_offset = offset_of(nx, ny);
        if (map_terrain_is(grid_offset, TERRAIN_AQUEDUCT)) {
            // two that both cross a road run side by side
            if (!over_road || !map_terrain_is(grid_offset, TERRAIN_ROAD)) {
                found |= 1 << d;
            }
        } else if (map_terrain_is(grid_offset, TERRAIN_BUILDING)) {
            building *b = building_get(map_building_at(grid_offset));
            if (b->type == BUILDING_RESERVOIR && (d & 1 ? ny - b->y == 1 : nx - b->x == 1)) {
                found |= (1 << d) | (1 << (d + MODEL_RESERVOIR_SHIFT));
            }
        }
        if (map_terrain_is(grid_offset, TERRAIN_ROAD)) {
            road |= 1 << d;
        }
    }
    if (over_road) {
        const int NS = MODEL_CONNECT_NORTH | MODEL_CONNECT_SOUTH, EW = MODEL_CONNECT_EAST | MODEL_CONNECT_WEST;
        found |= MODEL_OVER_ROAD;
        if (!(found & 15)) {
            // on its own: across the road
            found |= road & EW && !(road & NS) ? NS : EW;
        }
    }
    return found;
}

static void raise_top(int x, int y, float top)
{
    if (inside(x, y) && tile_at(x, y)->top < top) {
        tile_at(x, y)->top = top;
    }
}

/** Kerb stones along the sides of a paved road or a plaza where no road goes on */
static void add_kerbs(mesh *m, int x, int y)
{
    static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
    unsigned int seed = tile_hash(x, y);
    for (int side = 0; side < 4; side++) {
        int nx = x + DX[side], ny = y + DY[side];
        if (!inside(nx, ny)) {
            continue;
        }
        int g = offset_of(nx, ny);
        if (road_at(nx, ny) == ROAD_TRODDEN) {
            // the path begins between them
            model_kerb(m, side, 0, 0.3f, 0, scene.climate, seed);
            model_kerb(m, side, 0.7f, 1, 0, scene.climate, seed + 7);
            continue;
        }
        if (map_terrain_is(g, TERRAIN_ROAD | TERRAIN_WATER | TERRAIN_ACCESS_RAMP) || is_slope(g)) {
            continue;
        }
        if (map_terrain_is(g, TERRAIN_BUILDING) && tile_at(nx, ny)->walkable) {
            continue; // gatehouses and the like carry the road on
        }
        int is_wild = !map_terrain_is(g, TERRAIN_BUILDING | TERRAIN_GARDEN | TERRAIN_WALL);
        model_kerb(m, side, 0, 1, is_wild, scene.climate, seed);
    }
}

/** Whether the bridge at this tile runs along x */
static int bridge_along_x(int x, int y)
{
    return map_is_bridge(offset_of(x - 1, y)) || map_is_bridge(offset_of(x + 1, y)) ||
        (inside(x - 1, y) && map_terrain_is(offset_of(x - 1, y), TERRAIN_ROAD) &&
            !map_terrain_is(offset_of(x - 1, y), TERRAIN_WATER));
}

/** Deck height where two tiles of a bridge meet, or where a tile meets the shore */
static float bridge_edge_height(int grid_offset, int neighbour)
{
    if (!map_is_bridge(neighbour)) {
        return 0;
    }
    int a = map_sprite_bridge_at(grid_offset), b = map_sprite_bridge_at(neighbour);
    if (a <= 6) {
        return 20 * BRIDGE_PIXEL;
    }
    // the ramp of the high bridge goes on, less steep, over its second tile
    int ramp = (a >= 7 && a <= 10) || (b >= 7 && b <= 10);
    return (ramp ? 26 : 36) * BRIDGE_PIXEL;
}

static bridge_shape bridge_shape_at(int x, int y)
{
    int grid_offset = offset_of(x, y);
    int sprite = map_sprite_bridge_at(grid_offset);
    int along_x = bridge_along_x(x, y);
    int before = along_x ? offset_of(x - 1, y) : offset_of(x, y - 1);
    int after = along_x ? offset_of(x + 1, y) : offset_of(x, y + 1);
    bridge_shape shape = {
        along_x, sprite > 6, sprite >= 13, !map_is_bridge(before), !map_is_bridge(after),
        bridge_edge_height(grid_offset, before), bridge_edge_height(grid_offset, after)
    };
    return shape;
}

static void add_tile_features(chunk *c, int x, int y)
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
    if (solo_building && (terrain & (TERRAIN_WALL | TERRAIN_AQUEDUCT | TERRAIN_TREE | TERRAIN_ROCK | TERRAIN_SHRUB |
        TERRAIN_RUBBLE))) {
        return; // nothing in the way of the building on its own
    }
    // how the art may be fitted: 0 = do not use the art, else the allowed turns
    int fit = 0x1;
    if (is_shore(x, y) && !overlay_tile_color(grid_offset)) {
        shore_tile s = shore_at(x, y);
        model_shore_growth(m, &s, seed);
        fit = 0;
    }
    if (is_cliff(x, y)) {
        if (!overlay_tile_color(grid_offset)) {
            cliff_tile cliff = cliff_at(x, y);
            model_cliff_growth(m, &cliff, seed);
        }
        base = lowest_corner(t);
        fit = 0;
    } else if (is_crack(x, y)) {
        return;
    } else if (terrain & TERRAIN_ACCESS_RAMP) {
        int x0 = x, y0 = y, towards = ramp_direction(&x0, &y0);
        if (towards < 0 || x0 != x || y0 != y) {
            return;
        }
        model_ramp(m, towards, scene.climate, seed);
        base = fminf(lowest_corner(t), lowest_corner(tile_at(x + 1, y + 1)));
        fit = 0;
    } else if (map_is_bridge(grid_offset)) {
        bridge_shape shape = bridge_shape_at(x, y);
        model_bridge(m, &shape);
        feature_top = fmaxf(shape.y0, shape.y1);
        fit = 0;
    } else if ((terrain & (TERRAIN_WALL | TERRAIN_AQUEDUCT)) && overlay &&
        !((terrain & TERRAIN_AQUEDUCT) && overlay->show_aqueducts)) {
        return; // overlays show the ground where walls and aqueducts stand, like the 2D city
    } else if (terrain & TERRAIN_WALL) {
        static const int DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, DY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
        int joined = 0, towers = 0;
        for (int i = 0; i < 8; i++) {
            if (connects_wall(x + DX[i], y + DY[i])) {
                joined |= 1 << i;
                towers |= map_terrain_is(offset_of(x + DX[i], y + DY[i]), TERRAIN_BUILDING) ? 1 << i : 0;
            }
        }
        model_wall(m, joined, towers, seed);
        feature_top = 1.05f;
        fit = 0;
    } else if (terrain & TERRAIN_AQUEDUCT) {
        // its picture tells: what map_aqueduct_at() gives is its shape until the water is next worked out
        int has_water = map_image_at(grid_offset) < image_group(GROUP_BUILDING_AQUEDUCT_NO_WATER);
        model_aqueduct(m, aqueduct_connections(x, y), has_water, 1.0f);
        feature_top = 1.0f;
        fit = 0;
    } else if (terrain & TERRAIN_TREE) {
        int kind = map_image_at(grid_offset) - image_group(GROUP_TERRAIN_TREE);
        model_tree(m, scene.climate, kind < 0 || kind > 31 ? (int) (seed & 31) : kind, seed);
        feature_top = 0.6f;
        fit = 0;
    } else if (terrain & TERRAIN_ROCK && map_image_at(grid_offset) >= image_group(GROUP_TERRAIN_ENTRY_EXIT_FLAGS) &&
        map_image_at(grid_offset) < image_group(GROUP_TERRAIN_ENTRY_EXIT_FLAGS) + 8) {
        // where people come into the province and leave it: both signs point out over the edge, as the game's pictures do
        int kind = map_image_at(grid_offset) - image_group(GROUP_TERRAIN_ENTRY_EXIT_FLAGS);
        model_signpost(m, kind >= 4);
        mesh_rotate(m, 0, (float) ((kind + 5 - city_view_orientation() / 2) & 3) * (float) (M_PI / 2), 0, 0);
        for (int i = 0; i < m->count; i++) {
            m->v[i].x += 0.5f;
            m->v[i].z += 0.5f;
        }
        feature_top = 0.8f;
        fit = 0;
    } else if (terrain & TERRAIN_ROCK) {
        // the large ones stand on the first of their tiles
        int kind = map_image_at(grid_offset) - image_group(GROUP_TERRAIN_ELEVATION_ROCK);
        int on_hill = kind >= 0 && kind < 14;
        kind = on_hill ? kind : map_image_at(grid_offset) - image_group(GROUP_TERRAIN_ROCK);
        kind = kind < 0 || kind > 13 ? (int) (seed & 7) : kind;
        if (kind < 8 || !map_property_multi_tile_xy(grid_offset)) {
            model_rock(m, scene.climate, on_hill, kind, seed);
        }
        feature_top = 0.3f;
        fit = 0;
    } else if (terrain & TERRAIN_SHRUB) {
        int kind = map_image_at(grid_offset) - image_group(GROUP_TERRAIN_SHRUB);
        model_shrub(m, scene.climate, kind < 0 || kind > 7 ? (int) (seed & 7) : kind, seed);
        feature_top = 0.15f;
        fit = 0;
    } else if (terrain & TERRAIN_GARDEN) {
        // the models follow the seven garden pictures; the big ones stand on the first of their tiles
        int kind = map_image_at(grid_offset) - image_group(GROUP_TERRAIN_GARDEN);
        kind = kind < 0 || kind > 6 ? (int) (seed & 3) : kind;
        if (kind < 4 || !map_property_multi_tile_xy(grid_offset)) {
            model_garden(m, kind, seed);
        }
        feature_top = 0.1f;
        fit = 0;
    } else if (terrain & TERRAIN_ROAD) {
        road_kind road = road_at(x, y);
        if (road == ROAD_PLAZA) {
            int kind = map_image_at(grid_offset) - image_group(GROUP_TERRAIN_PLAZA);
            kind = kind < 0 || kind > 7 ? 0 : (kind >= 6 ? 3 : kind % 3);
            if (kind < 3 || !map_property_multi_tile_xy(grid_offset)) {
                model_plaza(m, kind, seed);
            }
        } else if (road == ROAD_TRODDEN) {
            path_tile path = path_of(x, y);
            model_path_side(m, &path, seed);
        }
        if (road == ROAD_PAVED || road == ROAD_PLAZA) {
            add_kerbs(m, x, y);
        }
        fit = 0;
    } else if (terrain & TERRAIN_RUBBLE) {
        int kind = map_image_at(grid_offset) - image_group(GROUP_TERRAIN_RUBBLE);
        model_rubble(m, kind < 0 || kind > 7 ? (int) (seed & 7) : kind, seed);
        feature_top = 0.5f;
        fit = 0;
    } else if (!(terrain & (TERRAIN_WATER | TERRAIN_ELEVATION)) && !overlay_tile_color(grid_offset)) {
        int image = map_image_at(grid_offset);
        int tall = image - image_group(GROUP_TERRAIN_MEADOW), wild = image - image_group(GROUP_TERRAIN_GRASS_2);
        if (terrain & TERRAIN_MEADOW && tall >= 0 && tall < 12) {
            model_meadow(m, scene.climate, tall, seed);
        } else {
            model_grass(m, scene.climate, wild >= 0 && wild < 8 ? wild : -1, seed);
        }
        fit = 0;
    }
    if (!m->count) {
        return;
    }
    if (is_slope(grid_offset) && !is_cliff(x, y) && !(terrain & TERRAIN_ACCESS_RAMP)) {
        base = (t->corner[0] + t->corner[1] + t->corner[2] + t->corner[3]) / 4;
    }
    art_projection art;
    int found_art = fit && (scene.palette || (ART_ON_MODELS && scene.art)) && tile_art(x, y, base, &art) &&
        art.size == 1;
    int has_art = ART_ON_MODELS && scene.art && found_art;
    const artmap_palette *palette = 0;
    if (scene.palette && found_art) {
        // a picture of plants or rocks often shows a few where the model has one: the colours of
        // leaves, bark and stone still come out right
        palette = matched_palette(&art, m, (float) x, (float) y, 0.5f, (unsigned int) (terrain & 0xffff), 0.08f);
    }
    int turns = 0;
    float scale = 1;
    if (has_art && fit > 0) {
        fitted(&art, m, (float) x, (float) y, 0.5f, 0.5f, fit, (unsigned int) (terrain & 0xffff), &turns, &scale);
    }
    float top = emit_model(c, m, (float) x, base, (float) y, turns, 0.5f, 0.5f, scale, has_art ? &art : 0, 1,
        palette);
    raise_top(x, y, has_art ? top : base + feature_top);
}

static int chunk_of(int x, int y)
{
    return (y / CHUNK_SIZE) * scene.chunks_x + x / CHUNK_SIZE;
}

/** Highest ground corner under a building's tiles */
static float building_base(const building *b, int size)
{
    float base = -1e9f;
    for (int dy = 0; dy < size; dy++) {
        for (int dx = 0; dx < size; dx++) {
            if (inside(b->x + dx, b->y + dy)) {
                float h = tile_at(b->x + dx, b->y + dy)->corner[0];
                if (h > base) {
                    base = h;
                }
            }
        }
    }
    return base < -1e8f ? 0 : base;
}

#define FLAT_HEIGHT 0.05f

/** A building the overlay is not about: a low slab on its footprint, like the flat 2D tiles */
static void add_flat_building(chunk *c, const building *b)
{
    int size = b->size > 0 ? b->size : 1;
    float base = building_base(b, size);
    mesh *m = &scene.model;
    mesh_clear(m);
    color_t own = b->house_size ? 0xd8c8a4 : 0xa8a49c;
    for (int dy = 0; dy < size; dy++) {
        for (int dx = 0; dx < size; dx++) {
            if (!inside(b->x + dx, b->y + dy)) {
                continue;
            }
            color_t tint = overlay_tile_color(offset_of(b->x + dx, b->y + dy));
            color_t color = tint ? tint : own;
            // a small gap at the building's edges keeps neighbours apart
            float x0 = dx + (dx == 0 ? 0.04f : 0), x1 = dx + 1 - (dx == size - 1 ? 0.04f : 0);
            float z0 = dy + (dy == 0 ? 0.04f : 0), z1 = dy + 1 - (dy == size - 1 ? 0.04f : 0);
            mesh_box(m, x0, 0, z0, x1, FLAT_HEIGHT, z1, color_scale(color, 0.78f), color);
            raise_top(b->x + dx, b->y + dy, base + FLAT_HEIGHT);
        }
    }
    emit_model(c, m, (float) b->x, base, (float) b->y, 0, size / 2.0f, size / 2.0f, 1, 0, size, 0);
}

void scene3d_set_photo(int flags)
{
    photo = flags;
}

int scene3d_photo(void)
{
    return photo;
}

void scene3d_set_solo_building(int building_id)
{
    solo_building = building_id;
}

// where the models of the buildings stand, for their moving parts
static struct {
    float base;     // height of the ground the model stands on
    short turns;    // quarter turns of the model; -1 = none is drawn
} placed[MAX_BUILDINGS];

static void add_buildings(void)
{
    // all of them: the game updates its highest id once a day, too late for a building that was just placed
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (!is_standing(b)) {
            continue;
        }
        if (!inside(b->x, b->y)) {
            continue;
        }
        if (solo_building && b->id != solo_building && building_main(b)->id != solo_building) {
            continue;
        }
        chunk *c = &scene.chunks[chunk_of(b->x, b->y)];
        if (!c->building) {
            continue; // chunk is up to date
        }
        mesh *m = &scene.model;
        mesh_clear(m);
        if (overlay && !overlay->show_building(b)) {
            add_flat_building(c, b);
            continue;
        }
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
        int allowed = 0x1;
        if (result == MODEL_ROTATABLE) {
            turns = (int) ((unsigned int) b->id * 2654435761u >> 28) & 3;
            allowed = 0xf;
        } else if (result >= MODEL_FIXED_TURNS) {
            turns = result - MODEL_FIXED_TURNS;
            allowed = 1 << (turns & 3);
        }
        float scale = 1;
        static art_projection arts[MAX_BUILDING_TILES * MAX_BUILDING_TILES];
        int has_art = 0;
        int one_image = 1;
        if ((scene.palette || (ART_ON_MODELS && scene.art)) && size <= MAX_BUILDING_TILES) {
            for (int dy = 0; dy < size; dy++) {
                for (int dx = 0; dx < size; dx++) {
                    art_projection *a = &arts[dy * size + dx];
                    if (!tile_art(b->x + dx, b->y + dy, base, a)) {
                        a->key = 0;
                    } else {
                        has_art = 1;
                    }
                    if (a->key != arts[0].key || a->size != size) {
                        one_image = 0;
                    }
                }
            }
        }
        const artmap_palette *palette = 0;
        if (scene.palette && has_art && one_image && !model_has_picture_colors(b->type)) {
            unsigned int signature = (unsigned int) b->type * 131u + (unsigned int) b->subtype.house_level;
            palette = matched_palette(&arts[0], m, (float) b->x, (float) b->y, size / 2.0f, signature, 0.45f);
        }
        if (ART_ON_MODELS && scene.art && has_art && one_image) {
            // turn and stretch the model to match its picture
            unsigned int signature = (unsigned int) b->type * 131u + (unsigned int) b->subtype.house_level;
            int fit_turns = turns;
            fitted(&arts[0], m, (float) b->x, (float) b->y, size / 2.0f, size / 2.0f, allowed, signature,
                &fit_turns, &scale);
            turns = fit_turns;
            if (scale > 1) {
                // stretched to its picture, but never into the tiles next to it: neighbouring
                // houses would run together
                float reach = 0;
                for (int k = 0; k < m->count; k++) {
                    reach = fmaxf(reach, fmaxf(fabsf(m->v[k].x - size / 2.0f), fabsf(m->v[k].z - size / 2.0f)));
                }
                float limit = reach > 0 ? (size / 2.0f - 0.03f) / reach : scale;
                if (scale > limit) {
                    scale = limit > 1 ? limit : 1;
                }
            }
        }
        placed[b->id].base = base;
        placed[b->id].turns = (short) (scale == 1 ? turns & 3 : -1);
        float top = emit_model(c, m, (float) b->x, base, (float) b->y, turns, size / 2.0f, size / 2.0f, scale,
            ART_ON_MODELS && scene.art && has_art ? arts : 0, size, palette);
        if (top < base + 0.1f) {
            top = base + model_building_height(b);
        }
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
    clear_batches(c);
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
            add_terrain_tile(c, x, y);
        }
    }
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            add_tile_features(c, x, y);
        }
    }
}

/** Finds the lowest and highest corner of each block of a batch */
static int make_bounds(batch *tb)
{
    int blocks = (tb->count + BLOCK - 1) / BLOCK;
    if (tb->bounds_capacity < blocks) {
        vec3 *bounds = realloc(tb->bounds, (size_t) blocks * 2 * sizeof(vec3));
        if (!bounds) {
            return 0;
        }
        tb->bounds = bounds;
        tb->bounds_capacity = blocks;
    }
    for (int i = 0; i < blocks; i++) {
        const r3d_tvertex *v = &tb->v[i * BLOCK];
        const int count = i == blocks - 1 ? tb->count - i * BLOCK : BLOCK;
        vec3 lo = v3(v->x, v->y, v->z), hi = lo;
        for (int k = 1; k < count; k++) {
            lo = v3(fminf(lo.x, v[k].x), fminf(lo.y, v[k].y), fminf(lo.z, v[k].z));
            hi = v3(fmaxf(hi.x, v[k].x), fmaxf(hi.y, v[k].y), fmaxf(hi.z, v[k].z));
        }
        tb->bounds[2 * i] = lo;
        tb->bounds[2 * i + 1] = hi;
    }
    tb->bounded = tb->count;
    return 1;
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
    for (int b = 0; b < c->batch_count; b++) {
        const batch *tb = &c->batches[b];
        if (!make_bounds(&c->batches[b])) {
            continue;
        }
        for (int i = 0; i * BLOCK < tb->count; i++) {
            const vec3 *v = &tb->bounds[2 * i];
            lo = v3(fminf(lo.x, v[0].x), fminf(lo.y, v[0].y), fminf(lo.z, v[0].z));
            hi = v3(fmaxf(hi.x, v[1].x), fmaxf(hi.y, v[1].y), fmaxf(hi.z, v[1].z));
        }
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

// ---------------------------------------------------------------------------------------------
// Shadows. A height map of everything, SHADOW_CELLS cells per tile, is rasterized from the
// chunks' triangles. From it comes the shadow map the rasterizer uses: for each cell the height
// below which the sun is hidden, and the average height around it (for ambient occlusion).

#define SHADOW_CELLS 8
#define SHADOW_REACH 6   // tiles the triangles of a chunk may stick out of it, on every side
#define AO_RADIUS 3      // cells
#define SHADOW_FLOOR (-0.5f)
#define SHADOW_FALL 5    // tiles from what casts a shadow to where it is below SHADOW_LOWEST
#define SHADOW_LOWEST (-3.0f) // no shadow at all: a limit, so that the map does not depend on what lies far away

static struct {
    float *height;
    float *map;   // 2 floats a cell: sun height, surroundings
    float *temp;
    float *tile_max; // 2 floats a tile: highest of both values over the tile and around it
    int width;    // cells
    int depth;    // cells
    int valid;
} shadows;

typedef struct {
    int x0, z0, x1, z1; // tiles [x0, x1) x [z0, z1)
} shadow_area;

static int shadow_alloc(void)
{
    int width = scene.width * SHADOW_CELLS, depth = scene.height * SHADOW_CELLS;
    if (width != shadows.width || depth != shadows.depth || !shadows.height) {
        free(shadows.height);
        free(shadows.map);
        free(shadows.temp);
        free(shadows.tile_max);
        size_t cells = (size_t) width * depth;
        shadows.height = malloc(cells * sizeof(float));
        shadows.map = malloc(cells * 2 * sizeof(float));
        shadows.temp = malloc(cells * sizeof(float));
        shadows.tile_max = malloc((size_t) scene.width * scene.height * 2 * sizeof(float));
        shadows.width = width;
        shadows.depth = depth;
        shadows.valid = 0;
        if (!shadows.height || !shadows.map || !shadows.temp || !shadows.tile_max) {
            free(shadows.height);
            free(shadows.map);
            free(shadows.temp);
            free(shadows.tile_max);
            shadows.height = shadows.map = shadows.temp = shadows.tile_max = 0;
            shadows.width = shadows.depth = 0;
            return 0;
        }
    }
    return 1;
}

static int area_size(const shadow_area *a)
{
    return (a->x1 - a->x0) * (a->z1 - a->z0);
}

/** Adds an area to a list, or widens one that is so near that both take no longer than each for itself */
static int add_shadow_area(shadow_area *areas, int count, shadow_area area)
{
    for (int i = 0; i < count; i++) {
        shadow_area both = areas[i];
        both.x0 = area.x0 < both.x0 ? area.x0 : both.x0;
        both.z0 = area.z0 < both.z0 ? area.z0 : both.z0;
        both.x1 = area.x1 > both.x1 ? area.x1 : both.x1;
        both.z1 = area.z1 > both.z1 ? area.z1 : both.z1;
        if (area_size(&both) <= area_size(&areas[i]) + area_size(&area)) {
            // the wider one may now reach others
            areas[i] = areas[count - 1];
            return add_shadow_area(areas, count - 1, both);
        }
    }
    areas[count] = area;
    return count + 1;
}

/** Rasterizes the triangles of a chunk into the height map, inside cells [x0, x1) x [z0, z1) */
static void shadow_raster_chunk(const chunk *c, int x0, int z0, int x1, int z1)
{
    const float cells = (float) SHADOW_CELLS;
    float rx0 = (float) x0 / cells, rz0 = (float) z0 / cells, rx1 = (float) x1 / cells, rz1 = (float) z1 / cells;
    if (c->box_max.x < rx0 || c->box_min.x > rx1 || c->box_max.z < rz0 || c->box_min.z > rz1) {
        return;
    }
    for (int b = 0; b < c->batch_count; b++) {
        const batch *tb = &c->batches[b];
        for (int t = 0; t + 2 < tb->count; t += 3) {
            if (t % BLOCK == 0 && tb->bounded == tb->count) {
                const vec3 *lo = &tb->bounds[2 * (t / BLOCK)], *hi = lo + 1;
                if (hi->x < rx0 || lo->x > rx1 || hi->z < rz0 || lo->z > rz1) {
                    t += BLOCK - 3;
                    continue;
                }
            }
            const r3d_tvertex *a = &tb->v[t], *bv = &tb->v[t + 1], *cv = &tb->v[t + 2];
            float min_x = fminf(a->x, fminf(bv->x, cv->x)), max_x = fmaxf(a->x, fmaxf(bv->x, cv->x));
            float min_z = fminf(a->z, fminf(bv->z, cv->z)), max_z = fmaxf(a->z, fmaxf(bv->z, cv->z));
            if (max_x < rx0 || min_x > rx1 || max_z < rz0 || min_z > rz1) {
                continue;
            }
            float area = (bv->x - a->x) * (cv->z - a->z) - (cv->x - a->x) * (bv->z - a->z);
            int i0 = (int) ceilf(min_x * cells - 0.5f), i1 = (int) floorf(max_x * cells - 0.5f);
            int j0 = (int) ceilf(min_z * cells - 0.5f), j1 = (int) floorf(max_z * cells - 0.5f);
            if (area > -1e-7f && area < 1e-7f) {
                continue; // standing straight up: the tops cover it
            }
            if (i0 > i1 || j0 > j1) {
                // smaller than a cell: posts, heads, small things still cast a little shadow
                int i = (int) ((a->x + bv->x + cv->x) * (cells / 3)), j = (int) ((a->z + bv->z + cv->z) * (cells / 3));
                if (i >= x0 && i < x1 && j >= z0 && j < z1) {
                    float top = fmaxf(a->y, fmaxf(bv->y, cv->y));
                    float *h = &shadows.height[j * shadows.width + i];
                    if (*h < top) {
                        *h = top;
                    }
                }
                continue;
            }
            i0 = i0 < x0 ? x0 : i0;
            j0 = j0 < z0 ? z0 : j0;
            i1 = i1 >= x1 ? x1 - 1 : i1;
            j1 = j1 >= z1 ? z1 - 1 : j1;
            float inv_area = 1.0f / area;
            for (int j = j0; j <= j1; j++) {
                float pz = (j + 0.5f) / cells;
                float *row = &shadows.height[j * shadows.width];
                for (int i = i0; i <= i1; i++) {
                    float px = (i + 0.5f) / cells;
                    // barycentric weights of b and c
                    float wb = ((px - a->x) * (cv->z - a->z) - (cv->x - a->x) * (pz - a->z)) * inv_area;
                    float wc = ((bv->x - a->x) * (pz - a->z) - (px - a->x) * (bv->z - a->z)) * inv_area;
                    if (wb < -0.001f || wc < -0.001f || wb + wc > 1.001f) {
                        continue;
                    }
                    float y = a->y + (bv->y - a->y) * wb + (cv->y - a->y) * wc;
                    if (row[i] < y) {
                        row[i] = y;
                    }
                }
            }
        }
    }
}

#define SHADOW_BAND 8 // tiles

/** Remakes a band of the height map from all chunks that may reach there */
static void shadow_raster_band(void *data, int index, int thread)
{
    (void) thread;
    const shadow_area *a = data;
    int z0 = a->z0 + index * SHADOW_BAND, z1 = z0 + SHADOW_BAND > a->z1 ? a->z1 : z0 + SHADOW_BAND;
    int i0 = a->x0 * SHADOW_CELLS, j0 = z0 * SHADOW_CELLS, i1 = a->x1 * SHADOW_CELLS, j1 = z1 * SHADOW_CELLS;
    for (int j = j0; j < j1; j++) {
        for (int i = i0; i < i1; i++) {
            shadows.height[j * shadows.width + i] = SHADOW_FLOOR;
        }
    }
    int cx0 = (a->x0 - SHADOW_REACH) / CHUNK_SIZE, cz0 = (z0 - SHADOW_REACH) / CHUNK_SIZE;
    int cx1 = (a->x1 - 1 + SHADOW_REACH) / CHUNK_SIZE, cz1 = (z1 - 1 + SHADOW_REACH) / CHUNK_SIZE;
    cx0 = cx0 < 0 ? 0 : cx0;
    cz0 = cz0 < 0 ? 0 : cz0;
    for (int cz = cz0; cz <= cz1 && cz < scene.chunks_y; cz++) {
        for (int cx = cx0; cx <= cx1 && cx < scene.chunks_x; cx++) {
            const chunk *c = &scene.chunks[cz * scene.chunks_x + cx];
            if (c->valid) {
                shadow_raster_chunk(c, i0, j0, i1, j1);
            }
        }
    }
}

/** Works out the heights below which the sun is hidden in an area of the shadow map */
static void shadow_sun_heights(const shadow_area *a)
{
    int w = shadows.width, d = shadows.depth;
    int i0 = a->x0 * SHADOW_CELLS, j0 = a->z0 * SHADOW_CELLS, i1 = a->x1 * SHADOW_CELLS, j1 = a->z1 * SHADOW_CELLS;
    const float *h = shadows.height;
    float *map = shadows.map;
    // step one cell along x towards the sun, and part of a cell along z
    vec3 sun = mesh_sun_direction();
    int step_i = sun.x < 0 ? -1 : 1;
    float step_j = fabsf(sun.z / sun.x);
    int dj = sun.z < 0 ? -1 : 1;
    float rise = fabsf(sun.y / sun.x) / SHADOW_CELLS;
    if (step_j > 1) {
        step_j = 1;
    }
    // from the side of the sun, so that the cells towards it are done
    for (int m = 0; m < j1 - j0; m++) {
        int j = dj < 0 ? j0 + m : j1 - 1 - m;
        int jn = j + dj;
        jn = jn < 0 ? 0 : (jn >= d ? d - 1 : jn);
        for (int n = 0; n < i1 - i0; n++) {
            int i = step_i < 0 ? i0 + n : i1 - 1 - n;
            int prev = i + step_i;
            float sun_height = SHADOW_LOWEST;
            if (prev >= 0 && prev < w) {
                int at = j * w + prev, bt = jn * w + prev;
                float ha = h[at] > map[at * 2] ? h[at] : map[at * 2];
                float hb = h[bt] > map[bt * 2] ? h[bt] : map[bt * 2];
                sun_height = ha + (hb - ha) * step_j - rise;
                sun_height = sun_height < SHADOW_LOWEST ? SHADOW_LOWEST : sun_height;
            }
            map[(j * w + i) * 2] = sun_height;
        }
    }
}

/** The surroundings of a band: the first half of a box blur of the heights, along x */
static void shadow_blur_band(void *data, int index, int thread)
{
    (void) thread;
    const shadow_area *a = data;
    int w = shadows.width, d = shadows.depth;
    int i0 = a->x0 * SHADOW_CELLS, i1 = a->x1 * SHADOW_CELLS;
    int jb0 = a->z0 * SHADOW_CELLS - AO_RADIUS, jb1 = a->z1 * SHADOW_CELLS + AO_RADIUS;
    jb0 = jb0 < 0 ? 0 : jb0;
    jb1 = jb1 > d ? d : jb1;
    const float inv = 1.0f / (2 * AO_RADIUS + 1);
    int from = jb0 + index * SHADOW_BAND * SHADOW_CELLS, to = from + SHADOW_BAND * SHADOW_CELLS;
    for (int j = from; j < to && j < jb1; j++) {
        const float *row = &shadows.height[j * w];
        for (int i = i0; i < i1; i++) {
            float sum = 0;
            for (int k = -AO_RADIUS; k <= AO_RADIUS; k++) {
                int ii = i + k < 0 ? 0 : (i + k >= w ? w - 1 : i + k);
                sum += row[ii];
            }
            shadows.temp[j * w + i] = sum * inv;
        }
    }
}

/** The second half of the blur of a band, along z, and the highest values of its tiles */
static void shadow_finish_band(void *data, int index, int thread)
{
    (void) thread;
    const shadow_area *a = data;
    int w = shadows.width, d = shadows.depth;
    int i0 = a->x0 * SHADOW_CELLS, i1 = a->x1 * SHADOW_CELLS;
    int z0 = a->z0 + index * SHADOW_BAND, z1 = z0 + SHADOW_BAND > a->z1 ? a->z1 : z0 + SHADOW_BAND;
    int jb0 = a->z0 * SHADOW_CELLS - AO_RADIUS, jb1 = a->z1 * SHADOW_CELLS + AO_RADIUS;
    jb0 = jb0 < 0 ? 0 : jb0;
    jb1 = jb1 > d ? d : jb1;
    const float inv = 1.0f / (2 * AO_RADIUS + 1);
    for (int j = z0 * SHADOW_CELLS; j < z1 * SHADOW_CELLS; j++) {
        const float *rows[2 * AO_RADIUS + 1];
        for (int k = -AO_RADIUS; k <= AO_RADIUS; k++) {
            int jj = j + k < jb0 ? jb0 : (j + k >= jb1 ? jb1 - 1 : j + k);
            rows[k + AO_RADIUS] = &shadows.temp[jj * w];
        }
        for (int i = i0; i < i1; i++) {
            float sum = 0;
            for (int k = 0; k <= 2 * AO_RADIUS; k++) {
                sum += rows[k][i];
            }
            shadows.map[(j * w + i) * 2 + 1] = sum * inv;
        }
    }
}

/** The highest values of each tile, with a cell around it for bilinear lookups */
static void shadow_tiles(const shadow_area *a)
{
    int w = shadows.width, d = shadows.depth;
    for (int tz = a->z0; tz < a->z1; tz++) {
        for (int tx = a->x0; tx < a->x1; tx++) {
            float max_sun = -1e9f, max_around = -1e9f;
            int ci0 = tx * SHADOW_CELLS - 1, cj0 = tz * SHADOW_CELLS - 1;
            for (int j = cj0; j <= cj0 + SHADOW_CELLS + 1; j++) {
                int jj = j < 0 ? 0 : (j >= d ? d - 1 : j);
                for (int i = ci0; i <= ci0 + SHADOW_CELLS + 1; i++) {
                    int ii = i < 0 ? 0 : (i >= w ? w - 1 : i);
                    const float *cell = &shadows.map[(jj * w + ii) * 2];
                    max_sun = cell[0] > max_sun ? cell[0] : max_sun;
                    max_around = cell[1] > max_around ? cell[1] : max_around;
                }
            }
            shadows.tile_max[(tz * scene.width + tx) * 2] = max_sun;
            shadows.tile_max[(tz * scene.width + tx) * 2 + 1] = max_around;
        }
    }
}

static int shadow_bands(int from, int to)
{
    return (to - from + SHADOW_BAND - 1) / SHADOW_BAND;
}

static shadow_area widened(const shadow_area *a, int by)
{
    shadow_area wide = { a->x0 - by, a->z0 - by, a->x1 + by, a->z1 + by };
    wide.x0 = wide.x0 < 0 ? 0 : wide.x0;
    wide.z0 = wide.z0 < 0 ? 0 : wide.z0;
    wide.x1 = wide.x1 > scene.width ? scene.width : wide.x1;
    wide.z1 = wide.z1 > scene.height ? scene.height : wide.z1;
    return wide;
}

/** Remakes the shadows after the chunks marked `building` were made anew */
static void shadow_update(void)
{
    if (!shadow_alloc()) {
        return;
    }
    static shadow_area areas[MAX_CHUNKS_PER_SIDE * MAX_CHUNKS_PER_SIDE + 1];
    int count = 0;
    if (!shadows.valid) {
        // nothing casts a shadow yet where the chunks are not made
        for (int i = 0; i < shadows.width * shadows.depth; i++) {
            shadows.height[i] = SHADOW_FLOOR;
            shadows.map[i * 2] = SHADOW_LOWEST;
            shadows.map[i * 2 + 1] = SHADOW_FLOOR;
        }
        for (int i = 0; i < scene.width * scene.height; i++) {
            shadows.tile_max[i * 2] = SHADOW_LOWEST;
            shadows.tile_max[i * 2 + 1] = SHADOW_FLOOR;
        }
        shadows.valid = 1;
    }
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            const chunk *c = &scene.chunks[cy * scene.chunks_x + cx];
            if (c->building) {
                shadow_area a = { (int) floorf(fminf(c->box_min.x, c->old_min.x)), (int) floorf(fminf(c->box_min.z, c->old_min.z)),
                    (int) fmaxf(c->box_max.x, c->old_max.x) + 1, (int) fmaxf(c->box_max.z, c->old_max.z) + 1 };
                count = add_shadow_area(areas, count, widened(&a, 0));
            }
        }
    }
    for (int i = 0; i < count; i++) {
        system_parallel(shadow_bands(areas[i].z0, areas[i].z1), shadow_raster_band, &areas[i]);
    }
    for (int i = 0; i < count; i++) {
        // shadows fall a few tiles away from what casts them
        shadow_area a = widened(&areas[i], SHADOW_FALL);
        shadow_sun_heights(&a);
        // a tile more, for the rows around the area that the blur needs
        system_parallel(shadow_bands(a.z0, a.z1 + 1), shadow_blur_band, &a);
        system_parallel(shadow_bands(a.z0, a.z1), shadow_finish_band, &a);
        // the tiles around look a cell into the area
        shadow_area tiles = widened(&a, 1);
        shadow_tiles(&tiles);
        // triangles may stick out of their own chunks
        shadow_area reached = widened(&a, SHADOW_REACH);
        for (int cz = reached.z0 / CHUNK_SIZE; cz <= (reached.z1 - 1) / CHUNK_SIZE && cz < scene.chunks_y; cz++) {
            for (int cx = reached.x0 / CHUNK_SIZE; cx <= (reached.x1 - 1) / CHUNK_SIZE && cx < scene.chunks_x; cx++) {
                unbake(&scene.chunks[cz * scene.chunks_x + cx]);
            }
        }
    }
}

#define CHANGED_LOOK 1   // a crop grew, a house was improved: soon enough
#define CHANGED_LAYOUT 2 // something was built or demolished: to be seen at once
#define SEEN_AROUND 2    // tiles around a chunk that its triangles depend on: shores, connections

/** What stands on a tile, and how it looks */
static void hash_tile(int x, int y, unsigned int *layout, unsigned int *look)
{
    int grid_offset = offset_of(x, y);
    unsigned int h = 0x12345u, l = 0x54321u;
    // how far the water reaches does not show
    h = hash_combine(h, (unsigned int) map_terrain_get(grid_offset) & ~(unsigned int) (TERRAIN_RESERVOIR_RANGE | TERRAIN_FOUNTAIN_RANGE));
    h = hash_combine(h, (unsigned int) map_elevation_at(grid_offset));
    h = hash_combine(h, (unsigned int) map_property_is_plaza_or_earthquake(grid_offset));
    l = hash_combine(l, (unsigned int) map_image_at(grid_offset));
    if (overlay) {
        l = hash_combine(l, overlay_tile_color(grid_offset));
    }
    int building_id = map_building_at(grid_offset);
    if (building_id) {
        building *b = building_get(building_id);
        if (building_is_house(b->type)) {
            // houses improve, merge and split all the time: only what the player does is urgent
            h = hash_combine(h, b->state == BUILDING_STATE_DELETED_BY_PLAYER ? 2 : 1);
            l = hash_combine(l, (unsigned int) (b->type * 65536 + building_id));
            l = hash_combine(l, (unsigned int) b->state);
        } else {
            h = hash_combine(h, (unsigned int) (b->type * 65536 + building_id));
            h = hash_combine(h, (unsigned int) b->state);
        }
        if (b->x == x && b->y == y) {
            l = hash_combine(l, (unsigned int) b->size);
            if (overlay) {
                l = hash_combine(l, (unsigned int) overlay->show_building(b));
            }
            l = hash_combine(l, (unsigned int) b->subtype.house_level);
            l = hash_combine(l, (unsigned int) (b->house_population > 0));
            // only what the models show: a change remakes the whole chunk. The fields of the
            // other buildings share their place with stocks that change all the time
            if (b->type == BUILDING_WAREHOUSE_SPACE) {
                l = hash_combine(l, (unsigned int) b->loads_stored);
            } else if (b->type >= BUILDING_WHEAT_FARM && b->type <= BUILDING_PIG_FARM) {
                // a farm's crop pictures change every 10 points of growth
                l = hash_combine(l, (unsigned int) (b->data.industry.progress / 10));
            }
        }
    }
    *layout = h;
    *look = l;
}

/** Marks the chunks that no longer look like the city. Returns if there are any */
static int check_chunks(void)
{
    static unsigned int layouts[GRID_SIZE * GRID_SIZE], looks[GRID_SIZE * GRID_SIZE];
    for (int y = 0; y < scene.height; y++) {
        for (int x = 0; x < scene.width; x++) {
            hash_tile(x, y, &layouts[y * scene.width + x], &looks[y * scene.width + x]);
        }
    }
    const unsigned int all = hash_combine((unsigned int) scene.climate,
        (unsigned int) (scene.palette * 32 + scene.art * 16 + scene.orientation));
    int any = 0;
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            chunk *c = &scene.chunks[cy * scene.chunks_x + cx];
            unsigned int layout = hash_combine(all, overlay ? (unsigned int) overlay->type + 1 : 0), look = 1;
            int x0 = cx * CHUNK_SIZE, y0 = cy * CHUNK_SIZE;
            for (int y = y0 - SEEN_AROUND; y < y0 + CHUNK_SIZE + SEEN_AROUND; y++) {
                for (int x = x0 - SEEN_AROUND; x < x0 + CHUNK_SIZE + SEEN_AROUND; x++) {
                    if (!inside(x, y)) {
                        continue;
                    }
                    layout = hash_combine(layout, layouts[y * scene.width + x]);
                    if (x >= x0 && y >= y0 && x < x0 + CHUNK_SIZE && y < y0 + CHUNK_SIZE) {
                        look = hash_combine(look, looks[y * scene.width + x]);
                    }
                }
            }
            if (layout != c->layout || !c->valid) {
                c->changed = CHANGED_LAYOUT;
            } else if (look != c->look && !c->changed) {
                c->changed = CHANGED_LOOK;
            }
            c->layout = layout;
            c->look = look;
            any |= c->changed;
        }
    }
    return any;
}

static void reset_chunks(void)
{
    for (int i = 0; i < MAX_CHUNKS_PER_SIDE * MAX_CHUNKS_PER_SIDE; i++) {
        scene.chunks[i].valid = 0;
        scene.chunks[i].changed = CHANGED_LAYOUT;
    }
}

// the land around the map
static chunk border_chunk;

/** A tile at the edge of the map that is water without a bank to the outside: a side (north, east, south, west) and a place */
static int edge_is_water(int side, int at)
{
    int x = side == 1 ? scene.width - 1 : (side == 3 ? 0 : at), y = side == 2 ? scene.height - 1 : (side == 0 ? 0 : at);
    return map_terrain_is(offset_of(x, y), TERRAIN_WATER) != 0;
}

#define BORDER_FAR 300.0f
#define BORDER_LINES 64
#define BORDER_TUCK 0.05f // it reaches this far under the map, so no gap shows between the two
#define BORDER_SINK 0.003f // and lies this much lower

/**
 * Lines from `from` to `to`, close together near the eye, so the fog and the light change smoothly across the ground.
 * They are on the edges of tiles: the squares next to the map are shaded just like its tiles
 */
static int border_lines(float *lines, float from, float to, float eye)
{
    enum { STEPS = 20 };
    static const float STEP[STEPS] = { 1, 2, 3, 4, 5, 6, 7, 8, 10, 13, 17, 23, 32, 44, 62, 90, 130, 190, 290, 440 };
    const float middle = floorf(eye);
    int count = 0;
    lines[count++] = from;
    for (int i = -STEPS; i <= STEPS; i++) {
        float at = i < 0 ? middle - STEP[-i - 1] : (i > 0 ? middle + STEP[i - 1] : middle);
        if (at > from && at < to) {
            lines[count++] = at;
        }
    }
    lines[count++] = to;
    return count;
}

/** Land or water outside the map, in squares */
static void border_ground(float x0, float z0, float x1, float z1, vec3 eye, int water)
{
    float xs[BORDER_LINES], zs[BORDER_LINES];
    const float y = (water ? -WATER_DEPTH : 0) - BORDER_SINK;
    const color_t c = water ? model_water_color(scene.climate) : color_scale(grass_color(), 0.82f), colors[3] = { c, c, c };
    const int pattern = water ? PATTERN_SEA : ground_pattern();
    int nx = border_lines(xs, x0, x1, eye.x), nz = border_lines(zs, z0, z1, eye.z);
    for (int j = 0; j + 1 < nz; j++) {
        for (int i = 0; i + 1 < nx; i++) {
            vec3 a = v3(xs[i], y, zs[j]), b = v3(xs[i + 1], y, zs[j]);
            vec3 d = v3(xs[i + 1], y, zs[j + 1]), e = v3(xs[i], y, zs[j + 1]);
            // counter-clockwise seen from above
            emit_surface(&border_chunk, a, e, d, colors, 0, pattern);
            emit_surface(&border_chunk, a, d, b, colors, 0, pattern);
        }
    }
}

/** The bank between land and water: at `at` along a side, the water after it or before it */
static void border_bank(int side, float at, int water_after, vec3 eye)
{
    float lines[BORDER_LINES];
    const color_t c = color_scale(grass_color(), 0.55f), colors[3] = { c, c, c };
    const float size = side == 1 ? (float) scene.width : (float) scene.height;
    const int across = side & 1; // the outside lies to the east or west, not to the north or south
    int n = side == 0 || side == 3 ? border_lines(lines, -BORDER_FAR, BORDER_TUCK, across ? eye.x : eye.z) :
        border_lines(lines, size - BORDER_TUCK, size + BORDER_FAR, across ? eye.x : eye.z);
    for (int i = 0; i + 1 < n; i++) {
        float p = lines[i], q = lines[i + 1];
        vec3 a = across ? v3(p, -BORDER_SINK, at) : v3(at, -BORDER_SINK, p), b = across ? v3(q, -BORDER_SINK, at) : v3(at, -BORDER_SINK, q);
        vec3 d = b, e = a;
        d.y = e.y = -WATER_DEPTH - BORDER_SINK;
        if (across == water_after) {
            emit_surface(&border_chunk, a, e, d, colors, 0, PATTERN_ROCK);
            emit_surface(&border_chunk, a, d, b, colors, 0, PATTERN_ROCK);
        } else {
            emit_surface(&border_chunk, a, d, e, colors, 0, PATTERN_ROCK);
            emit_surface(&border_chunk, a, b, d, colors, 0, PATTERN_ROCK);
        }
    }
}

/** The land around the map as seen from the eye; the sea and the rivers go on where the map ends */
static void build_border(vec3 eye)
{
    clear_batches(&border_chunk);
    const float w = (float) scene.width, h = (float) scene.height, far = BORDER_FAR, tuck = BORDER_TUCK;
    for (int side = 0; side < 4; side++) {
        const int length = side & 1 ? scene.height : scene.width;
        for (int from = 0, to; from < length; from = to) {
            const int water = edge_is_water(side, from);
            for (to = from + 1; to < length && edge_is_water(side, to) == water; to++) {
            }
            const float p = (float) from, q = (float) to;
            if (side == 0) {
                border_ground(p, -far, q, tuck, eye, water);
            } else if (side == 1) {
                border_ground(w - tuck, p, w + far, q, eye, water);
            } else if (side == 2) {
                border_ground(p, h - tuck, q, h + far, eye, water);
            } else {
                border_ground(-far, p, tuck, q, eye, water);
            }
            if (to < length) {
                border_bank(side, q, !water, eye);
            }
        }
    }
    for (int corner = 0; corner < 4; corner++) {
        const int east = corner & 1, south = corner >> 1;
        const float x0 = east ? w - tuck : -far, z0 = south ? h - tuck : -far;
        border_ground(x0, z0, x0 + far + tuck, z0 + far + tuck, eye, edge_is_water(south ? 2 : 0, east ? scene.width - 1 : 0));
    }
}

static void free_moving_parts(void);

void scene3d_invalidate(void)
{
    free_moving_parts();
    scene.force_rebuild = 1;
}

void scene3d_city_changed(void)
{
    scene.check_now = 1;
}

void scene3d_set_gradual(int gradual)
{
    scene.gradual = gradual;
}

/** The heights of what stands on the tiles, from what is known without making the models */
static void compute_tops(void)
{
    for (int i = 1; i < MAX_BUILDINGS; i++) {
        building *b = building_get(i);
        if (!is_standing(b)) {
            continue;
        }
        int size = b->size > 0 ? b->size : 1;
        if (!inside(b->x, b->y) || b->type == BUILDING_ROAD) {
            continue;
        }
        float top = tile_at(b->x, b->y)->corner[0] + model_building_height(b);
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

/** Makes the chunks marked `building`, and their shadows */
static void build_marked_chunks(void)
{
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            chunk *c = &scene.chunks[cy * scene.chunks_x + cx];
            if (c->building) {
                vec3 corner = v3((float) cx * CHUNK_SIZE, 0, (float) cy * CHUNK_SIZE);
                c->old_min = c->valid ? c->box_min : corner;
                c->old_max = c->valid ? c->box_max : corner;
                build_chunk(cx, cy);
            }
        }
    }
    add_buildings();
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            chunk *c = &scene.chunks[cy * scene.chunks_x + cx];
            if (c->building) {
                update_chunk_bounds(c, cx, cy);
                c->valid = 1;
                c->changed = 0;
            }
        }
    }
    shadow_update();
    for (int i = 0; i < scene.chunks_x * scene.chunks_y; i++) {
        scene.chunks[i].building = 0;
    }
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
    int art = scene.use_art && texture3d_art_enabled();
    int palette = texture3d_art_enabled();
    int orientation = city_view_orientation();
    if (art != scene.art || palette != scene.palette || orientation != scene.orientation ||
        climate != scene.climate) {
        // other pictures: the fits and the textures made from them are stale
        scene.art = art;
        scene.palette = palette;
        scene.orientation = orientation;
        artmap_set_orientation(orientation);
        reset_fit_cache();
        scene.force_rebuild = 1;
        if (climate != scene.climate) {
            texture3d_flush();
        }
    }
    int resized = width != scene.width || height != scene.height || climate != scene.climate;
    int any = 0, shown_overlay = overlay ? overlay->type + 1 : 0;
    if (resized || scene.force_rebuild || scene.check_now || shown_overlay != scene.overlay_type || !scene.last_check ||
        now - scene.last_check >= CHECK_INTERVAL_MILLIS || now < scene.last_check) {
        scene.last_check = now ? now : 1;
        scene.check_now = 0;
        scene.overlay_type = shown_overlay;
        if (resized || scene.force_rebuild) {
            scene.width = width;
            scene.height = height;
            scene.climate = climate;
            scene.chunks_x = (width + CHUNK_SIZE - 1) / CHUNK_SIZE;
            scene.chunks_y = (height + CHUNK_SIZE - 1) / CHUNK_SIZE;
            reset_chunks();
            shadows.valid = 0;
            scene.force_rebuild = 0;
            scene.rest_until = 0;
        }
        any = check_chunks();
        if (any) {
            // heights and walkability are cheap: recompute everything
            compute_heights();
            compute_tops();
        }
    }
    if (scene.gradual && !photo) {
        return; // see scene3d_build_view()
    }
    any = 0;
    for (int i = 0; i < scene.chunks_x * scene.chunks_y; i++) {
        any |= scene.chunks[i].building = scene.chunks[i].changed != 0;
    }
    if (any) {
        build_marked_chunks();
    }
}

void scene3d_build_view(vec3 eye, float max_distance)
{
    // what is missing in the picture or was just built there: at once. Something else that changed:
    // one chunk at a time with pauses, what is in the picture first
    int urgent = 0, waiting = -1;
    float waiting_rank = 0;
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            chunk *c = &scene.chunks[cy * scene.chunks_x + cx];
            if (!c->changed) {
                continue;
            }
            vec3 lo = v3((float) cx * CHUNK_SIZE, -1, (float) cy * CHUNK_SIZE);
            vec3 hi = v3(lo.x + CHUNK_SIZE + SHADOW_REACH, 8, lo.z + CHUNK_SIZE + SHADOW_REACH);
            float dx = eye.x < lo.x ? lo.x - eye.x : (eye.x > hi.x ? eye.x - hi.x : 0);
            float dz = eye.z < lo.z ? lo.z - eye.z : (eye.z > hi.z ? eye.z - hi.z : 0);
            float distance = sqrtf(dx * dx + dz * dz);
            int seen = distance <= max_distance && r3d_box_visible(lo, hi);
            if (seen && c->changed == CHANGED_LAYOUT) {
                c->building = 1;
                urgent = 1;
                continue;
            }
            float rank = distance + (seen ? 0 : 1000) + (c->valid ? 500 : 0);
            if (waiting < 0 || rank < waiting_rank) {
                waiting = cy * scene.chunks_x + cx;
                waiting_rank = rank;
            }
        }
    }
    time_millis now = time_get_millis();
    if (urgent) {
        build_marked_chunks();
    } else if (waiting >= 0 && (now >= scene.rest_until || scene.rest_until - now > MOST_REST_MILLIS)) {
        scene.chunks[waiting].building = 1;
        clock_t start = clock();
        build_marked_chunks();
        double took = (double) (clock() - start) * 1000.0 / CLOCKS_PER_SEC;
        took = took * REST_FACTOR > MOST_REST_MILLIS ? MOST_REST_MILLIS : took * REST_FACTOR;
        scene.rest_until = now + (time_millis) took;
    }
}

// ---------------------------------------------------------------------------------------------
// Drawing

static int by_x(const void *a, const void *b)
{
    const vec3 *p = a, *q = b;
    return p->x != q->x ? (p->x < q->x ? -1 : 1) : (p->z < q->z ? -1 : p->z > q->z);
}

static float turn_of(vec3 a, vec3 b, vec3 c)
{
    return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
}

/**
 * The outline of the shadow of a model on flat ground: the hull of its points moved along the light.
 * Of a boat only the hull counts: sails and masts would make a slab of it, foam has no shadow
 */
static int shadow_outline(const mesh *m, int boat, vec3 *out)
{
    static vec3 points[2048], hull[2 * 2048];
    const vec3 sun = mesh_sun_direction();
    const float sx = -sun.x / sun.y, sz = -sun.z / sun.y;
    int step = 1 + m->count / 2048, n = 0;
    for (int i = 0; i < m->count && n < 2048; i += step) {
        const r3d_vertex *v = &m->v[i];
        if (boat && (v->y < 0.035f || v->y > 0.42f)) {
            continue;
        }
        float y = v->y > 0 ? v->y : 0;
        points[n++] = v3(v->x + y * sx, 0, v->z + y * sz);
    }
    if (n < 3) {
        return 0;
    }
    qsort(points, n, sizeof(vec3), by_x);
    int k = 0;
    for (int i = 0; i < n; i++) {
        while (k >= 2 && turn_of(hull[k - 2], hull[k - 1], points[i]) <= 0) {
            k--;
        }
        hull[k++] = points[i];
    }
    for (int i = n - 2, low = k + 1; i >= 0; i--) {
        while (k >= low && turn_of(hull[k - 2], hull[k - 1], points[i]) <= 0) {
            k--;
        }
        hull[k++] = points[i];
    }
    k--;
    // leave out the corners that change it least
    while (k > FIGURE_SHADOW_POINTS) {
        int least = 0;
        float smallest = 1e9f;
        for (int i = 0; i < k; i++) {
            float size = fabsf(turn_of(hull[(i + k - 1) % k], hull[i], hull[(i + 1) % k]));
            if (size < smallest) {
                smallest = size;
                least = i;
            }
        }
        memmove(&hull[least], &hull[least + 1], (k - least - 1) * sizeof(vec3));
        k--;
    }
    memcpy(out, hull, k * sizeof(vec3));
    return k;
}

static void emit_figure(int index, mesh *m, int boat, float yaw)
{
    static mesh patterned;
    chunk *c = &figure_cache.parts[index];
    mesh_rotate(m, 0, yaw, 0, 0);
    mesh_clear(&patterned);
    patterned.double_sided = m->double_sided;
    c->geometry.double_sided = m->double_sided;
    float reach = 0;
    for (int from = 0, to; from < m->count; from = to) {
        // runs of plain triangles, and of those with a pattern or a light of their own
        int with_pattern = m->v[from].color >> 24 || emissive_class(m->v[from].color);
        for (to = from + 3; to < m->count && (m->v[to].color >> 24 || emissive_class(m->v[to].color)) == with_pattern; to += 3) {
        }
        mesh run = *m;
        run.v += from;
        run.normals += from / 3;
        run.vertex_normals += from;
        run.flags += from / 3;
        run.count = to - from;
        if (with_pattern) {
            mesh_append(&patterned, &run, 0, 0, 0);
        } else {
            mesh_emit(&c->geometry, &run, 0, 0, 0, 0, 0, 0);
        }
    }
    for (int i = 0; i < m->count; i++) {
        const r3d_vertex *v = &m->v[i];
        float d = v->x * v->x + v->y * v->y + v->z * v->z;
        reach = d > reach ? d : reach;
    }
    if (patterned.count) {
        emit_model(c, &patterned, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0);
    }
    figure_cache.reach[index] = sqrtf(reach);
    figure_cache.shadow_points[index] = shadow_outline(m, boat, figure_cache.shadow[index]);
}

static void free_figure(int i)
{
    mesh_free(&figure_cache.parts[i].geometry);
    free_batches(&figure_cache.parts[i]);
    figure_cache.total -= figure_cache.vertices[i];
    figure_cache.vertices[i] = 0;
    figure_cache.used[i] = 0;
    figure_cache.key[i] = 0;
}

/** Where the model of a figure in a pose and a direction (0 to 7) is kept */
static int cached_figure(const figure *f, int pose, int dir, int detailed)
{
    unsigned int key = (model_figure_key(f, pose) * 8u + (unsigned int) dir) * 2u + (detailed ? 1u : 0u);
    short *slot = &figure_cache.slot[(key * 2654435761u) >> 20];
    if (figure_cache.used[*slot] && figure_cache.key[*slot] == key) {
        figure_cache.used[*slot] = figure_cache.frame;
        return *slot;
    }
    int oldest = 0;
    for (int i = 0; i < MAX_CACHED_FIGURES; i++) {
        if (figure_cache.used[i] && figure_cache.key[i] == key) {
            figure_cache.used[i] = figure_cache.frame;
            *slot = (short) i;
            return i;
        }
        if (figure_cache.used[i] < figure_cache.used[oldest]) {
            oldest = i;
        }
    }
    mesh *m = &scene.model;
    mesh_clear(m);
    m->double_sided = 0;
    model_figure_set_detail(detailed);
    int made = model_figure(m, f, pose);
    model_figure_set_detail(0);
    if (!made) {
        mesh_clear(m);
    }
    free_figure(oldest);
    while (figure_cache.total + m->count > MAX_FIGURE_VERTICES) {
        // give back the memory of what was not used for longest
        int old = -1;
        for (int i = 0; i < MAX_CACHED_FIGURES; i++) {
            if (figure_cache.vertices[i] && figure_cache.used[i] + 1 < figure_cache.frame &&
                (old < 0 || figure_cache.used[i] < figure_cache.used[old])) {
                old = i;
            }
        }
        if (old < 0) {
            break;
        }
        free_figure(old);
    }
    figure_cache.key[oldest] = key;
    figure_cache.used[oldest] = figure_cache.frame;
    figure_cache.vertices[oldest] = m->count;
    figure_cache.total += m->count;
    emit_figure(oldest, m, model_figure_is_boat(f), (float) ((2 - dir) * M_PI / 4));
    *slot = (short) oldest;
    return oldest;
}

/**
 * How much larger than their models walkers are drawn. Seen from above they have the size of the game's
 * pictures, which is larger than fits the houses: in the streets they are smaller.
 */
static float figure_scale(float eye_height)
{
    float t = (eye_height - 0.7f) / 4.5f;
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return 1.15f + 0.45f * t * t * (3 - 2 * t);
}

static void draw_figure_shadows(void)
{
    r3d_vertex v[3 * FIGURE_SHADOW_POINTS];
    for (int s = 0; s < figure_shadows.count; s++) {
        int i = figure_shadows.figure[s], n = figure_cache.shadow_points[i];
        if (figure_cache.key[i] != figure_shadows.key[s]) {
            continue;
        }
        const vec3 *p = figure_cache.shadow[i];
        int count = 0;
        for (int k = 1; k + 1 < n; k++) {
            const vec3 *corner[3] = { &p[0], &p[k + 1], &p[k] };
            for (int j = 0; j < 3; j++) {
                v[count++] = (r3d_vertex) { corner[j]->x, 0, corner[j]->z, 0x101418 };
            }
        }
        r3d_set_scale(figure_shadows.scale[s]);
        r3d_draw_glass(v, count, figure_shadows.x[s], figure_shadows.y[s] + 0.022f, figure_shadows.z[s], 1, 0xffffff, FIGURE_SHADOW_OPACITY);
    }
    r3d_set_scale(1);
    figure_shadows.count = 0;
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
    float y = scene3d_ground_height(x, z);
    int tx = (int) floorf(x), tz = (int) floorf(z);
    if (f->is_boat) {
        // boats pass under bridges
        y = (inside(tx, tz) ? tile_at(tx, tz)->corner[0] : 0) + 0.02f;
    } else if (f->type == FIGURE_BALLISTA || f->type == FIGURE_TOWER_SENTRY) {
        // on a tower or on the walk of a city wall
        float height = f->current_height * PIXELS_TO_WORLD;
        if (f->type == FIGURE_TOWER_SENTRY && inside(tx, tz) && map_terrain_is(offset_of(tx, tz), TERRAIN_WALL_OR_GATEHOUSE)) {
            // the walk is between the tiles of the wall: that of the sentry and those next to it, by the view of the 2D map
            static const float SIDE_X[4] = { 0.5f, -0.5f, -0.5f, 0.5f }, SIDE_Z[4] = { 0.5f, 0.5f, -0.5f, -0.5f };
            int side = (city_view_orientation() / 2) & 3;
            x += SIDE_X[side];
            z += SIDE_Z[side];
            height = MODEL_WALL_WALK;
        }
        y += height;
    }
    // other walkers only leave the ground on bridges: scene3d_ground_height has their decks
    *out_x = x;
    *out_y = y;
    *out_z = z;
}

// pixels of the game's figure art per world unit: across (60 pixels per tile diagonal) and up
#define SPRITE_PIXELS_ACROSS 42.43f
#define SPRITE_PIXELS_UP 36.74f
#define SPRITE_SCALE 0.8f

/**
 * Draws one of the game's figure pictures standing at a world position, facing the eye. The
 * picture's own anchor (where the game puts the figure's feet) is put on the position.
 */
static int draw_sprite(int key, int is_enemy, vec3 position, vec3 eye)
{
    int texture_key = is_enemy ? (TEXTURE3D_ENEMY | key) : key;
    const r3d_texture *texture = texture3d_get(texture_key);
    const image *img = is_enemy ? image_get_enemy(key) : image_get(key);
    if (!texture || !img) {
        return 0;
    }
    vec3 to_eye = v3_sub(eye, position);
    vec3 flat = v3(to_eye.x, 0, to_eye.z);
    if (v3_dot(flat, flat) < 1e-6f) {
        flat = v3(1, 0, 0);
    }
    vec3 right = v3_normalize(v3_cross(v3(0, 1, 0), flat));
    // stand mostly upright, leaning back a little towards a camera that looks down
    vec3 facing = v3_normalize(to_eye);
    vec3 up = v3_normalize(v3_add(v3(0, 1, 0), v3_cross(facing, right)));
    float sx = SPRITE_SCALE / SPRITE_PIXELS_ACROSS, sy = SPRITE_SCALE / SPRITE_PIXELS_UP;
    float left = -img->sprite_offset_x * sx, right_edge = (texture->width - img->sprite_offset_x) * sx;
    float bottom = (img->sprite_offset_y - texture->height) * sy, top = img->sprite_offset_y * sy;
    vec3 corner[4];
    float cu[4] = { 0, (float) texture->width, (float) texture->width, 0 };
    float cv[4] = { (float) texture->height, (float) texture->height, 0, 0 };
    float ox[4] = { left, right_edge, right_edge, left };
    float oy[4] = { bottom, bottom, top, top };
    for (int k = 0; k < 4; k++) {
        corner[k] = v3_add(position, v3_add(v3_scale(right, ox[k]), v3_scale(up, oy[k])));
    }
    static const int ORDER[6] = { 0, 1, 2, 0, 2, 3 };
    r3d_tvertex v[6];
    for (int i = 0; i < 6; i++) {
        int k = ORDER[i];
        v[i].x = corner[k].x;
        v[i].y = corner[k].y;
        v[i].z = corner[k].z;
        v[i].u = cu[k];
        v[i].v = cv[k];
        v[i].color = 0;
        v[i].light = 1;
        v[i].shade = 0;
    }
    r3d_draw_textured(v, 6, texture, R3D_TEXTURE_ALPHA_TEST, 0, 0, 0, 0, 1);
    return 1;
}

/** The frame of a picture with 8 directions as seen from the eye instead of the 2D map */
static int turned_image(int image_id, int direction, vec3 position, vec3 eye)
{
    // the 2D map at orientation o looks along -3pi/4 + o * pi/4 (o in eighths)
    float look = atan2f(position.z - eye.z, position.x - eye.x);
    int eighths = (int) floorf((look + (float) (M_PI * 3 / 4)) / (float) (M_PI / 4) + 0.5f);
    int view = ((eighths % 8) + 8) % 8;
    int old_dir = (direction - city_view_orientation() + 16) & 7;
    int new_dir = (direction - view + 16) & 7;
    return image_id - old_dir + new_dir;
}

static int draw_figure_art(const figure *f, vec3 eye)
{
    if (!f->image_id) {
        return 0;
    }
    float x, y, z;
    figure_world_position(f, &x, &y, &z);
    vec3 position = v3(x, y, z);
    int directional = f->direction < 8 && f->action_state != FIGURE_ACTION_149_CORPSE;
    int image_id = directional ? turned_image(f->image_id, f->direction, position, eye) : f->image_id;
    if (f->cart_image_id && f->cart_image_id != f->image_id && directional) {
        // the cart goes in front of or behind its pusher, along the way it moves
        float yaw = (float) ((f->direction - 2) * M_PI / 4);
        vec3 cart = v3(x + cosf(yaw) * 0.32f, y, z + sinf(yaw) * 0.32f);
        draw_sprite(turned_image(f->cart_image_id, f->direction, position, eye), 0, cart, eye);
    }
    return draw_sprite(image_id, f->is_enemy_image, position, eye);
}

static void draw_figure(const figure *f, vec3 eye)
{
    if (f->is_ghost && !f->height_adjusted_ticks) {
        return;
    }
    if (overlay && overlay->show_figure && !overlay->show_figure(f)) {
        return;
    }
    // walkers are 3D models in both looks: their flat pictures only match one viewing angle
    if (ART_ON_MODELS && scene.art && draw_figure_art(f, eye)) {
        return;
    }
    int dir = figure_direction(f);
    int moving = f->direction < 8;
    int pose = model_figure_pose(f, moving, (unsigned int) time_get_millis());
    float x, y, z;
    figure_world_position(f, &x, &y, &z);
    float ex = x - eye.x, ey = y - eye.y, ez = z - eye.z;
    float distance2 = ex * ex + ey * ey + ez * ez;
    int boat = model_figure_is_boat(f);
    float scale = boat ? 1 : figure_scale(-ey);
    if (!r3d_box_visible(v3(x - 1.6f, y - 0.2f, z - 1.6f), v3(x + 1.6f, y + 1.6f, z + 1.6f))) {
        return;
    }
    // a walker right at a street-level eye would fill the picture with the back of a head
    if (-ey < 0.6f && ex * ex + ez * ez < 0.35f * 0.35f) {
        return;
    }
    float near = boat ? FIGURE_DETAIL_DISTANCE * 1.6f : FIGURE_DETAIL_DISTANCE;
    int i = cached_figure(f, pose, dir, photo & SCENE3D_PHOTO_DETAIL || distance2 < near * near);
    const chunk *c = &figure_cache.parts[i];
    // in the shade of a building it is darker, and has no shadow of its own
    float light = 1, sunny = 1;
    if (shadows.valid) {
        unsigned int shade = r3d_shade(mesh_direct_light(mesh_sun_direction()), 0, 0, 0);
        const float full = (float) (shade & 0xff) / 255.0f;
        light = r3d_shadow_at(x, y + (boat ? 0.4f : 0.2f), z, shade);
        sunny = full > 0 ? (light - (1 - full)) / full : 1;
        light = light < 0.45f ? 0.45f : light;
    }
    r3d_set_scale(scale);
    if (c->geometry.count) {
        int l = (int) (light * 255 + 0.5f), blue = l + (255 - l) / 8;
        r3d_draw_tinted(c->geometry.v, c->geometry.count, x, y, z, 0, c->geometry.double_sided, (color_t) (l << 16 | l << 8 | blue));
    }
    static unsigned char vertex_light[3 * 4096];
    if (c->batch_count) {
        memset(vertex_light, (int) (light * 255 + 0.5f), sizeof(vertex_light));
    }
    for (int k = 0; k < c->batch_count; k++) {
        const batch *tb = &c->batches[k];
        int glow = night_marks ? ((tb->detail & BATCH_WINDOW) ? 1 : ((tb->detail & BATCH_FLAME) ? 2 : 0)) : 0;
        if (glow) {
            r3d_set_emissive(glow);
        }
        for (int from = 0; from < tb->count; from += (int) sizeof(vertex_light)) {
            int count = tb->count - from < (int) sizeof(vertex_light) ? tb->count - from : (int) sizeof(vertex_light);
            r3d_set_vertex_light(vertex_light);
            r3d_draw_textured(tb->v + from, count, texture3d_get(tb->key), R3D_TEXTURE_FALLBACK, x, y, z, 0, tb->double_sided);
        }
        if (glow) {
            r3d_set_emissive(0);
        }
    }
    r3d_set_scale(1);
    if (!night_marks && !overlay && shadows.valid && sunny > 0.5f && figure_cache.shadow_points[i] > 2 && f->type != FIGURE_FISH_GULLS &&
        f->type != FIGURE_SHIPWRECK && f->type != FIGURE_EXPLOSION && figure_shadows.count < MAX_FIGURE_SHADOWS &&
        distance2 < FIGURE_SHADOW_DISTANCE * FIGURE_SHADOW_DISTANCE) {
        int n = figure_shadows.count++;
        figure_shadows.figure[n] = i;
        figure_shadows.key[n] = figure_cache.key[i];
        figure_shadows.x[n] = x;
        figure_shadows.y[n] = y;
        figure_shadows.z[n] = z;
        figure_shadows.scale[n] = scale;
    }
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

/** The overlay's value for a flat building: a column standing on it, red for risks, blue for coverage */
static void draw_overlay_column(const building *b, int phase)
{
    int height = overlay->column_height(b);
    if (height < 0) {
        return;
    }
    if (height > 10) {
        height = 10;
    }
    int size = b->size > 0 ? b->size : 1;
    float cx = b->x + size / 2.0f, cz = b->y + size / 2.0f;
    float base = building_base(b, size) + FLAT_HEIGHT;
    mesh *m = &scene.model;
    mesh_clear(m);
    model_overlay_column(m, height, overlay->risk_columns);
    r3d_draw(m->v, m->count, cx, base, cz, 0, 0);
    (void) phase;
}

// ---------------------------------------------------------------------------------------------
// Moving parts of buildings: cranes, players, fires, water. Each pose is made once, kept, and drawn
// at every building that shows it.

#define MAX_CACHED_POSES 160
#define MOTION_DISTANCE 48.0f
#define MOTION_FAR_DISTANCE 90.0f
#define MOTION_DETAIL_DISTANCE 22.0f
#define FIRE_DETAIL_DISTANCE 13.0f // whole quarters can burn: only the near fires get all their flames
#define MAX_POSE_VERTICES 700000 // kept in all; those in use may be more

static struct {
    unsigned int key[MAX_CACHED_POSES];
    unsigned int used[MAX_CACHED_POSES];
    chunk parts[MAX_CACHED_POSES];
    int vertices[MAX_CACHED_POSES];
    int total;
    unsigned int frame;
} poses;

static const chunk *moving_parts(const building *b, const model_motion *motion, int pose, int turns)
{
    unsigned int key = hash_combine(hash_combine((unsigned int) b->type * 4096u + (unsigned int) pose * 8u + (unsigned int) turns + 1,
        (unsigned int) motion->state), (unsigned int) motion->frames);
    int oldest = 0;
    for (int i = 0; i < MAX_CACHED_POSES; i++) {
        if (poses.used[i] && poses.key[i] == key) {
            poses.used[i] = poses.frame;
            return &poses.parts[i];
        }
        if (poses.used[i] < poses.used[oldest]) {
            oldest = i;
        }
    }
    chunk *c = &poses.parts[oldest];
    poses.total -= poses.vertices[oldest];
    poses.vertices[oldest] = 0;
    clear_batches(c);
    mesh *m = &scene.model;
    mesh_clear(m);
    model_building_moving(m, b, motion->state, (float) pose / motion->frames);
    while (poses.total + m->count > MAX_POSE_VERTICES) {
        // give back the memory of the pose that was not used for longest
        int old = -1;
        for (int i = 0; i < MAX_CACHED_POSES; i++) {
            if (poses.vertices[i] && poses.used[i] + 1 < poses.frame && (old < 0 || poses.used[i] < poses.used[old])) {
                old = i;
            }
        }
        if (old < 0) {
            break;
        }
        free_batches(&poses.parts[old]);
        poses.total -= poses.vertices[old];
        poses.vertices[old] = 0;
        poses.used[old] = 0;
    }
    poses.vertices[oldest] = m->count;
    poses.total += m->count;
    int size = b->size > 0 ? b->size : 1;
    emit_model(c, m, 0, 0, 0, turns, size / 2.0f, size / 2.0f, 1, 0, size, 0);
    poses.key[oldest] = key;
    poses.used[oldest] = poses.frame;
    return c;
}

static void draw_moving_parts(const building *b, vec3 eye)
{
    model_motion motion;
    if (b->id >= MAX_BUILDINGS) {
        return;
    }
    const float x = (float) b->x, z = (float) b->y, size = (float) (b->size > 0 ? b->size : 1), base = placed[b->id].base;
    if (!r3d_box_visible(v3(x - 0.5f, base - 0.6f, z - 0.5f), v3(x + size + 0.5f, base + 3.2f, z + size + 0.5f))) {
        return;
    }
    // looked at closely from far away when alone
    float distance = solo_building || photo & SCENE3D_PHOTO_DETAIL ? 0 : v3_length(v3_sub(v3(x + size / 2, base, z + size / 2), eye)) - size / 2;
    if (distance > MOTION_FAR_DISTANCE || placed[b->id].turns < 0 ||
        !model_building_motion(b, &motion)) {
        return;
    }
    int pose = 0;
    if (motion.frames > 1 && distance < MOTION_DISTANCE) {
        // buildings of a kind are not in step
        unsigned int now = (unsigned int) time_get_millis() + (unsigned int) b->id * 1973u;
        pose = (int) ((unsigned long long) (now % (unsigned int) motion.millis) * (unsigned int) motion.frames / (unsigned int) motion.millis);
    }
    const chunk *c = moving_parts(b, &motion, pose, placed[b->id].turns & 3);
    for (int i = 0; i < c->batch_count; i++) {
        const batch *tb = &c->batches[i];
        if (!tb->count || ((tb->detail & BATCH_DETAIL) && distance >= MOTION_DETAIL_DISTANCE)) {
            continue;
        }
        int glow = night_marks ? ((tb->detail & BATCH_WINDOW) ? 1 : ((tb->detail & BATCH_FLAME) ? 2 : 0)) : 0;
        if (glow) {
            r3d_set_emissive(glow);
        }
        r3d_draw_textured(tb->v, tb->count, texture3d_get(tb->key), R3D_TEXTURE_FALLBACK, (float) b->x, placed[b->id].base,
            (float) b->y, 0, tb->double_sided);
        if (glow) {
            r3d_set_emissive(0);
        }
    }
}

static void free_moving_parts(void)
{
    for (int i = 0; i < MAX_CACHED_POSES; i++) {
        free_batches(&poses.parts[i]);
        poses.used[i] = 0;
        poses.vertices[i] = 0;
    }
    poses.total = 0;
}

static int tile_lights(int x, int y, int festive, scene3d_light *out, int count, int max);
static void draw_light_fixture(const scene3d_light *l, unsigned int seed);

static void draw_chunk_dynamic(int cx, int cy, int draw_figures, int phase, vec3 eye)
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
                    draw_figure(f, eye);
                    if (figure_id == f->next_figure_id_on_same_tile) {
                        break;
                    }
                    figure_id = f->next_figure_id_on_same_tile;
                }
            }
            if ((lamp_posts || night_marks) && !overlay) {
                scene3d_light lights[8];
                int n = tile_lights(x, y, festive_lamps || night_marks == 2, lights, 0, 8);
                for (int k = 0; k < n; k++) {
                    draw_light_fixture(&lights[k], tile_hash(x, y) + (unsigned int) k * 977u);
                }
            }
            int building_id = map_building_at(grid_offset);
            if (building_id) {
                building *b = building_get(building_id);
                if (overlay && overlay->column_height && b->x == x && b->y == y && !overlay->show_building(b)) {
                    draw_overlay_column(b, phase);
                }
                if (b->x == x && b->y == y && is_standing(b) && (!overlay || overlay->show_building(b)) &&
                    (!solo_building || b->id == solo_building || building_main(b)->id == solo_building)) {
                    draw_moving_parts(b, eye);
                }
                if (b->type == BUILDING_BURNING_RUIN && b->x == x && b->y == y) {
                    mesh *m = &scene.model;
                    mesh_clear(m);
                    float distance = v3_length(v3_sub(v3(x + 0.5f, tile_at(x, y)->corner[0], y + 0.5f), eye));
                    model_ruin_fire(m, model_ruin_kind(b), (unsigned int) building_id, phase,
                        distance > FIRE_DETAIL_DISTANCE && !(photo & SCENE3D_PHOTO_DETAIL));
                    // flames give their own light: drawn with unlit colours
                    r3d_set_emissive(night_marks ? 2 : 0);
                    r3d_draw(m->v, m->count, (float) x, tile_at(x, y)->corner[0], (float) y, 0, 1);
                    r3d_set_emissive(0);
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

#define LOD_NEAR_DISTANCE 34.0f
#define LOD_FAR_DISTANCE 70.0f

static inline float snap(float value, float cells)
{
    return floorf(value * cells + 0.5f) / cells;
}

/**
 * Makes a simpler copy of a chunk for far away: corners are snapped to a grid (`cells` a tile)
 * and the triangles that collapse are left out. Small detail is left out too.
 */
static chunk *chunk_lod(chunk *c, int level)
{
    if (!c->lod[level]) {
        c->lod[level] = calloc(1, sizeof(chunk));
        if (!c->lod[level]) {
            return 0;
        }
    }
    chunk *d = c->lod[level];
    if (c->lod_valid[level]) {
        return d;
    }
    clear_batches(d);
    const float cells = level ? 8.0f : 16.0f;
    for (int b = 0; b < c->batch_count; b++) {
        const batch *tb = &c->batches[b];
        if (tb->detail & BATCH_DETAIL) {
            continue;
        }
        for (int t = 0; t + 2 < tb->count; t += 3) {
            r3d_tvertex v[3];
            for (int k = 0; k < 3; k++) {
                v[k] = tb->v[t + k];
                v[k].x = snap(v[k].x, cells);
                v[k].y = snap(v[k].y, cells);
                v[k].z = snap(v[k].z, cells);
            }
            if ((v[0].x == v[1].x && v[0].y == v[1].y && v[0].z == v[1].z) ||
                (v[0].x == v[2].x && v[0].y == v[2].y && v[0].z == v[2].z) ||
                (v[1].x == v[2].x && v[1].y == v[2].y && v[1].z == v[2].z)) {
                continue;
            }
            r3d_tvertex *out = batch_reserve(d, tb->key, tb->double_sided, tb->detail, 3);
            if (!out) {
                return 0;
            }
            out[0] = v[0];
            out[1] = v[1];
            out[2] = v[2];
        }
    }
    c->lod_valid[level] = 1;
    return d;
}

/** Looks up the shadows of each vertex of a chunk once: cheaper than the shadow map far away */
static void bake_shadows(chunk *c)
{
    for (int b = 0; b < c->batch_count; b++) {
        batch *tb = &c->batches[b];
        if (tb->count > tb->baked_capacity) {
            unsigned char *baked = realloc(tb->baked, (size_t) tb->capacity);
            if (!baked) {
                continue;
            }
            tb->baked = baked;
            tb->baked_capacity = tb->capacity;
        }
        for (int i = 0; i < tb->count; i++) {
            const r3d_tvertex *v = &tb->v[i];
            tb->baked[i] = (unsigned char) (r3d_shadow_at(v->x, v->y, v->z, v->shade) * 255.0f + 0.5f);
        }
    }
    c->baked = 1;
}

static float gap(float at, float lo, float hi)
{
    return at < lo ? lo - at : (at > hi ? at - hi : 0);
}

/** Draws the parts of a batch that are in sight; small detail only up to `reach` from the eye */
static void draw_batch(batch *tb, const unsigned char *baked, vec3 eye, float reach)
{
    const r3d_texture *texture = texture3d_get(tb->key);
    int bounded = tb->bounded == tb->count || make_bounds(tb);
    for (int from = 0, to; from < tb->count; from = to) {
        to = from;
        // as many blocks in a row as can be seen
        while (to < tb->count) {
            if (bounded) {
                vec3 lo = tb->bounds[2 * (to / BLOCK)], hi = tb->bounds[2 * (to / BLOCK) + 1];
                float dx = gap(eye.x, lo.x, hi.x), dy = gap(eye.y, lo.y, hi.y), dz = gap(eye.z, lo.z, hi.z);
                if ((reach > 0 && dx * dx + dy * dy + dz * dz > reach * reach) || !r3d_box_visible(lo, hi)) {
                    break;
                }
            }
            to = to + BLOCK < tb->count ? to + BLOCK : tb->count;
        }
        if (to == from) {
            to = from + BLOCK;
            continue;
        }
        if (baked) {
            r3d_set_vertex_light(baked + from);
        }
        r3d_vertices_stay(1); // chunks only change between frames
        r3d_draw_textured(tb->v + from, to - from, texture, R3D_TEXTURE_FALLBACK, 0, 0, 0, 0, tb->double_sided);
        r3d_vertices_stay(0);
    }
}

void scene3d_draw(vec3 eye, float max_distance, int draw_figures)
{
    if (!scene.width) {
        return;
    }
    static chunk_order order[MAX_CHUNKS_PER_SIDE * MAX_CHUNKS_PER_SIDE];
    figure_cache.frame++;
    figure_shadows.count = 0;
    int count = 0;
    for (int cy = 0; cy < scene.chunks_y; cy++) {
        for (int cx = 0; cx < scene.chunks_x; cx++) {
            int index = cy * scene.chunks_x + cx;
            chunk *c = &scene.chunks[index];
            if (!c->valid || (!c->geometry.count && !c->batch_count)) {
                continue;
            }
            // distance from the eye to the box
            float dx = eye.x < c->box_min.x ? c->box_min.x - eye.x : (eye.x > c->box_max.x ? eye.x - c->box_max.x : 0);
            float dz = eye.z < c->box_min.z ? c->box_min.z - eye.z : (eye.z > c->box_max.z ? eye.z - c->box_max.z : 0);
            float dy = eye.y < c->box_min.y ? c->box_min.y - eye.y : (eye.y > c->box_max.y ? eye.y - c->box_max.y : 0);
            float distance = photo & SCENE3D_PHOTO_DETAIL ? 0 : sqrtf(dx * dx + dy * dy + dz * dz);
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
    texture3d_move_water((unsigned int) time_get_millis());
    poses.frame++;
    r3d_set_shadow_map(shadows.valid ? shadows.map : 0, shadows.width, shadows.depth, (float) SHADOW_CELLS,
        shadows.tile_max);
    r3d_set_detail_map(texture3d_detail_map());
    for (int i = 0; i < count; i++) {
        chunk *c = &scene.chunks[order[i].index];
        if (c->geometry.count) {
            r3d_draw(c->geometry.v, c->geometry.count, 0, 0, 0, 0, 0);
        }
        // shadows: looked up for each pixel nearby, for each vertex far away
        int near = order[i].distance < SHADOW_PIXEL_DISTANCE;
        int baked = !near && shadows.valid;
        chunk *full = c;
        if (!solo_building && order[i].distance >= LOD_NEAR_DISTANCE) {
            chunk *lod = chunk_lod(c, order[i].distance >= LOD_FAR_DISTANCE);
            if (lod) {
                c = lod;
            }
        }
        if (baked && !c->baked) {
            bake_shadows(c);
        }
        r3d_use_shadows(near);
        for (int b = 0; b < c->batch_count; b++) {
            batch *tb = &c->batches[b];
            // small detail is only drawn near the camera
            if (tb->count && (!(tb->detail & BATCH_DETAIL) || solo_building || order[i].distance < DETAIL_DISTANCE)) {
                int glow = night_marks ? ((tb->detail & BATCH_WINDOW) ? 1 : ((tb->detail & BATCH_FLAME) ? 2 : 0)) : 0;
                if (glow) {
                    r3d_set_emissive(glow);
                }
                int is_water = tb->key == (TEXTURE3D_PATTERN | PATTERN_WATER) || tb->key == (TEXTURE3D_PATTERN | PATTERN_SEA);
                if (is_water) {
                    r3d_set_reflection(1);
                }
                draw_batch(tb, baked && tb->baked_capacity >= tb->count ? tb->baked : 0, eye,
                    tb->detail & BATCH_DETAIL && !solo_building && !(photo & SCENE3D_PHOTO_DETAIL) ? DETAIL_DISTANCE : 0);
                if (is_water) {
                    r3d_set_reflection(0);
                }
                if (glow) {
                    r3d_set_emissive(0);
                }
            }
        }
        r3d_use_shadows(0);
        c = full;
        int cx = order[i].index % scene.chunks_x;
        int cy = order[i].index / scene.chunks_x;
        // walkers far away are too small to see
        draw_chunk_dynamic(cx, cy, draw_figures && !solo_building && order[i].distance < 70, phase, eye);
    }
    if (!(photo & SCENE3D_PHOTO_MAP_ONLY)) {
        build_border(eye);
    }
    for (int b = 0; b < border_chunk.batch_count && !(photo & SCENE3D_PHOTO_MAP_ONLY); b++) {
        const batch *tb = &border_chunk.batches[b];
        r3d_set_reflection(tb->key == (TEXTURE3D_PATTERN | PATTERN_SEA));
        r3d_draw_textured(tb->v, tb->count, texture3d_get(tb->key), R3D_TEXTURE_FALLBACK, 0, 0, 0, 0, 0);
        r3d_set_reflection(0);
    }
    draw_figure_shadows();
}

// ---------------------------------------------------------------------------------------------
// Queries

static int add_light(scene3d_light *out, int count, int max, float x, float y, float z, float radius,
    float r, float g, float b, int kind)
{
    if (count >= max) {
        return count;
    }
    scene3d_light *l = &out[count];
    l->x = x;
    l->y = y;
    l->z = z;
    l->radius = radius;
    l->r = r;
    l->g = g;
    l->b = b;
    l->kind = kind;
    return count + 1;
}

static int is_road(int x, int y)
{
    return inside(x, y) && map_terrain_is(offset_of(x, y), TERRAIN_ROAD) &&
        !map_terrain_is(offset_of(x, y), TERRAIN_BUILDING);
}

// lantern light: warm; festive lanterns come in a few colours
static const float LANTERN_COLORS[4][3] = { { 1.0f, 0.6f, 0.24f }, { 1.0f, 0.34f, 0.2f }, { 1.0f, 0.8f, 0.36f },
    { 0.95f, 0.5f, 0.62f } };

#define LAMP_HEIGHT 0.62f
#define BRAZIER_HEIGHT 0.34f

/** Whether a building is grand enough for braziers at its corners */
static int has_braziers(const building *b)
{
    return (b->type >= BUILDING_SMALL_TEMPLE_CERES && b->type <= BUILDING_LARGE_TEMPLE_VENUS) ||
        b->type == BUILDING_ORACLE || b->type == BUILDING_SENATE || b->type == BUILDING_FORUM ||
        b->type == BUILDING_GOVERNORS_HOUSE || b->type == BUILDING_GOVERNORS_VILLA ||
        b->type == BUILDING_GOVERNORS_PALACE || b->type == BUILDING_THEATER ||
        b->type == BUILDING_AMPHITHEATER || b->type == BUILDING_COLOSSEUM ||
        b->type == BUILDING_HIPPODROME || b->type == BUILDING_TRIUMPHAL_ARCH;
}

/**
 * The lights of one tile at night. Each has something to show for it: a lantern on a post,
 * a brazier, a fire or a fountain. (Windows light up by themselves: see view3d.c.)
 */
static int tile_lights(int x, int y, int festive, scene3d_light *out, int count, int max)
{
    static const int DX[4] = { 0, 1, 0, -1 };
    static const int DY[4] = { -1, 0, 1, 0 };
    unsigned int h = tile_hash(x, y);
    float ground = tile_at(x, y)->corner[0];
    if (is_road(x, y)) {
        int roads = 0;
        for (int d = 0; d < 4; d++) {
            roads += is_road(x + DX[d], y + DY[d]);
        }
        // a lantern on a post at crossings and now and then along the street, at the side of the road
        if (roads >= 3 || (roads >= 1 && (h >> 8) % (festive ? 4u : 7u) == 0)) {
            const float *c = festive ? LANTERN_COLORS[(h >> 4) & 3] : LANTERN_COLORS[0];
            float ox = ((h >> 20) & 1) ? 0.38f : -0.38f, oz = ((h >> 21) & 1) ? 0.38f : -0.38f;
            count = add_light(out, count, max, x + 0.5f + ox, ground + LAMP_HEIGHT, y + 0.5f + oz,
                festive ? 2.3f : 2.0f, c[0], c[1], c[2], SCENE3D_LIGHT_LAMP);
        }
        return count;
    }
    int building_id = map_building_at(offset_of(x, y));
    if (!building_id) {
        return count;
    }
    building *b = building_get(building_id);
    if (b->x != x || b->y != y || b->house_size ||
        (b->state != BUILDING_STATE_IN_USE && b->type != BUILDING_BURNING_RUIN)) {
        return count;
    }
    int s = b->size > 0 ? b->size : 1;
    if (b->type == BUILDING_BURNING_RUIN) {
        count = add_light(out, count, max, x + 0.5f, ground + 0.5f, y + 0.5f, 3.5f, 1.0f, 0.45f, 0.12f,
            SCENE3D_LIGHT_FIRE);
    } else if ((b->type == BUILDING_FOUNTAIN || b->type == BUILDING_RESERVOIR) && b->has_water_access) {
        // the glimmer of the water
        count = add_light(out, count, max, x + s * 0.5f, ground + 0.4f, y + s * 0.5f, 1.0f + 0.3f * s,
            0.3f, 0.55f, 0.72f, SCENE3D_LIGHT_COOL);
    } else if (has_braziers(b) && s >= 2) {
        // braziers on the corners of the grand buildings
        float inset = 0.1f;
        float cx[4] = { x + inset, x + s - inset, x + s - inset, x + inset };
        float cz[4] = { y + inset, y + inset, y + s - inset, y + s - inset };
        int large_temple = b->type >= BUILDING_LARGE_TEMPLE_CERES && b->type <= BUILDING_LARGE_TEMPLE_VENUS;
        if (large_temple) {
            // the fires beside its stairs and in its porch, which the model shows
            vec3 lamps[3];
            models_large_temple_lamps(b->type - BUILDING_LARGE_TEMPLE_CERES, lamps);
            for (int k = 0; k < 3; k++) {
                count = add_light(out, count, max, x + lamps[k].x, ground + lamps[k].y, y + lamps[k].z, 1.6f,
                    1.0f, 0.52f, 0.18f, SCENE3D_LIGHT_BOWL);
            }
        }
        for (int k = 0; k < 4; k++) {
            // Mercury's temple has terraces right up to its corners
            float foot = b->type != BUILDING_LARGE_TEMPLE_MERCURY ? 0 : (k < 2 ? 0.44f : 0.28f);
            count = add_light(out, count, max, cx[k], ground + foot + BRAZIER_HEIGHT, cz[k], 1.4f + 0.3f * s,
                1.0f, 0.52f, 0.18f, SCENE3D_LIGHT_BRAZIER);
        }
    } else {
        // the forge and the kiln, while there is work
        vec3 at;
        model_motion motion;
        if (models_workshop_fire(b, &at) && model_building_motion(b, &motion) && (motion.state & MODEL_WORKING)) {
            count = add_light(out, count, max, x + at.x, ground + at.y, y + at.z, 1.7f, 1.0f, 0.5f, 0.16f, SCENE3D_LIGHT_BOWL);
        }
    }
    return count;
}

int scene3d_lights(scene3d_light *out, int max, int x0, int y0, int x1, int y1, int festive)
{
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    x1 = x1 >= scene.width ? scene.width - 1 : x1;
    y1 = y1 >= scene.height ? scene.height - 1 : y1;
    int count = 0;
    for (int y = y0; y <= y1 && count < max; y++) {
        for (int x = x0; x <= x1 && count < max; x++) {
            count = tile_lights(x, y, festive, out, count, max);
        }
    }
    return count;
}

/** Flame height that moves like a real one: a few waves at odd speeds */
static float flame_flicker(unsigned int seed)
{
    float t = (float) (time_get_millis() % 1000000) * 0.001f;
    float p = (float) (seed & 0xffff) * 0.0001f;
    return 0.86f + 0.07f * sinf(t * 9.1f + p) + 0.05f * sinf(t * 15.7f + p * 3) + 0.03f * sinf(t * 27.3f + p * 7);
}

#define BRONZE 0x4a3a2a
#define IRON 0x2e2a26
#define LANTERN_GLASS 0xf2c04a // a flame colour: marked as giving its own light
#define EMBER 0xe0782a

/** Draws what gives the light: a lantern on its post, a brazier on its stand */
static void draw_light_fixture(const scene3d_light *l, unsigned int seed)
{
    static mesh fixture, lit;
    mesh_clear(&fixture);
    mesh_clear(&lit);
    float flick = flame_flicker(seed);
    if (l->kind == SCENE3D_LIGHT_LAMP) {
        float ground = l->y - LAMP_HEIGHT;
        mesh_box_c(&fixture, l->x, l->z, 0.016f, 0.016f, ground, l->y - 0.05f, IRON, IRON);
        mesh_box_c(&fixture, l->x, l->z, 0.035f, 0.035f, ground, ground + 0.03f, IRON, IRON);
        mesh_box_c(&fixture, l->x, l->z, 0.05f, 0.05f, l->y - 0.06f, l->y - 0.045f, BRONZE, BRONZE);
        mesh_pyramid(&fixture, l->x - 0.055f, l->z - 0.055f, l->x + 0.055f, l->z + 0.055f, l->y + 0.045f, 0.05f,
            BRONZE);
    } else if (l->kind == SCENE3D_LIGHT_BRAZIER) {
        float ground = l->y - BRAZIER_HEIGHT;
        mesh_box_c(&fixture, l->x, l->z, 0.02f, 0.02f, ground, l->y - 0.06f, BRONZE, BRONZE);
        mesh_box_c(&fixture, l->x, l->z, 0.06f, 0.06f, ground, ground + 0.03f, BRONZE, BRONZE);
        mesh_cylinder(&fixture, l->x, l->z, 0.075f, l->y - 0.07f, l->y - 0.01f, 8, BRONZE, BRONZE);
    } else {
        return;
    }
    mesh_emit(&lit, &fixture, 0, 0, 0, 0, 0, 0);
    r3d_draw(lit.v, lit.count, 0, 0, 0, 0, 0);
    // the flame: unlit, marked as giving light, moving; by day only the lantern's glass
    mesh_clear(&fixture);
    if (!night_marks) {
        if (l->kind == SCENE3D_LIGHT_LAMP) {
            mesh_box_c(&fixture, l->x, l->z, 0.04f, 0.04f, l->y - 0.045f, l->y + 0.045f, 0x9a8a62, 0x9a8a62);
            mesh_clear(&lit);
            mesh_emit(&lit, &fixture, 0, 0, 0, 0, 0, 0);
            r3d_draw(lit.v, lit.count, 0, 0, 0, 0, 0);
        }
        return;
    }
    if (l->kind == SCENE3D_LIGHT_LAMP) {
        mesh_box_c(&fixture, l->x, l->z, 0.04f, 0.04f, l->y - 0.045f, l->y + 0.045f, LANTERN_GLASS, LANTERN_GLASS);
    } else {
        mesh_cone(&fixture, l->x, l->z, 0.065f, l->y - 0.01f, l->y + 0.11f * flick, 7, EMBER);
        mesh_cone(&fixture, l->x, l->z, 0.038f, l->y - 0.01f, l->y + 0.17f * flick, 6, LANTERN_GLASS);
    }
    r3d_set_emissive(night_marks ? 2 : 0);
    r3d_draw(fixture.v, fixture.count, 0, 0, 0, 0, 1);
    r3d_set_emissive(0);
}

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
        bridge_shape shape = bridge_shape_at(tx, tz);
        return t->corner[0] + shape.y0 + (shape.y1 - shape.y0) * (shape.along_x ? x - tx : z - tz);
    }
    int x0 = tx, z0 = tz, towards = ramp_direction(&x0, &z0);
    if (towards >= 0) {
        float along = towards == 0 ? z - z0 : (towards == 1 ? 2 - x + x0 : (towards == 2 ? 2 - z + z0 : x - x0));
        return fminf(lowest_corner(tile_at(x0, z0)), lowest_corner(tile_at(x0 + 1, z0 + 1))) + model_ramp_height(along);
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

unsigned int scene3d_fingerprint(int shadows_too)
{
    unsigned int h = 1;
    for (int i = 0; i < scene.chunks_x * scene.chunks_y; i++) {
        const chunk *c = &scene.chunks[i];
        for (int b = 0; b < c->batch_count; b++) {
            const batch *tb = &c->batches[b];
            h = hash_combine(h, (unsigned int) tb->key);
            for (int k = 0; k < tb->count; k++) {
                unsigned int parts[sizeof(r3d_tvertex) / sizeof(unsigned int)];
                memcpy(parts, &tb->v[k], sizeof(parts));
                for (unsigned int n = 0; n < sizeof(parts) / sizeof(parts[0]); n++) {
                    h = hash_combine(h, parts[n]);
                }
            }
        }
    }
    for (int i = 0; shadows_too && shadows.map && i < shadows.width * shadows.depth * 2; i++) {
        h = hash_combine(h, (unsigned int) (int) (shadows.map[i] * 4096));
    }
    return h;
}

int scene3d_static_triangle_count(void)
{
    int total = 0;
    for (int i = 0; i < scene.chunks_x * scene.chunks_y; i++) {
        total += scene.chunks[i].geometry.count / 3;
        for (int b = 0; b < scene.chunks[i].batch_count; b++) {
            total += scene.chunks[i].batches[b].count / 3;
        }
    }
    return total;
}

void scene3d_free(void)
{
    for (int i = 0; i < MAX_CHUNKS_PER_SIDE * MAX_CHUNKS_PER_SIDE; i++) {
        mesh_free(&scene.chunks[i].geometry);
        free_batches(&scene.chunks[i]);
        for (int l = 0; l < 2; l++) {
            if (scene.chunks[i].lod[l]) {
                free_batches(scene.chunks[i].lod[l]);
                free(scene.chunks[i].lod[l]);
                scene.chunks[i].lod[l] = 0;
            }
            scene.chunks[i].lod_valid[l] = 0;
        }
        scene.chunks[i].valid = 0;
    }
    mesh_free(&scene.scratch);
    mesh_free(&scene.model);
    free_batches(&border_chunk);
    free_moving_parts();
    for (int i = 0; i < MAX_CACHED_FIGURES; i++) {
        free_figure(i);
    }
    scene.width = scene.height = 0;
    reset_fit_cache();
    free_batches(&preview_chunk);
    free(shadows.height);
    free(shadows.map);
    free(shadows.temp);
    free(shadows.tile_max);
    shadows.height = shadows.map = shadows.temp = shadows.tile_max = 0;
    shadows.width = shadows.depth = 0;
    shadows.valid = 0;
    r3d_set_shadow_map(0, 0, 0, 0, 0);
    texture3d_free();
}

void scene3d_draw_mesh(const mesh *m, float x, float y, float z, int turns, float pivot_x, float pivot_z)
{
    clear_batches(&preview_chunk);
    emit_model(&preview_chunk, m, x, y, z, turns, pivot_x, pivot_z, 1, 0, 1, 0);
    for (int b = 0; b < preview_chunk.batch_count; b++) {
        const batch *tb = &preview_chunk.batches[b];
        if (tb->count) {
            r3d_draw_textured(tb->v, tb->count, texture3d_get(tb->key), R3D_TEXTURE_FALLBACK, 0, 0, 0, 0,
                tb->double_sided);
        }
    }
}

void scene3d_set_use_art(int use_art)
{
    if (scene.use_art != !!use_art) {
        scene.use_art = !!use_art;
        scene.last_check = 0;
    }
}

int scene3d_uses_art(void)
{
    return scene.art;
}
