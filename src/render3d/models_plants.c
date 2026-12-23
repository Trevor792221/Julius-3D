// Trees and scrub, after the pictures of the game: each picture has its own plants in their own places

#include "models_plants.h"

#include "models_dwellings.h"
#include "models_internal.h"

#define PI_F 3.14159265f

#define LEAVES(c) PATTERN_COLOR(PATTERN_LEAVES, c)
#define INNER(c) PATTERN_COLOR(PATTERN_BUSH, c)
#define BARK(c) PATTERN_COLOR(PATTERN_WOOD, c)

#define PICTURES 40 // 32 of trees, then 8 of scrub
#define PLANTS 6    // at most in a picture

typedef enum {
    NO_PLANT = 0,
    BUSH,
    ROUND,      // a ball of leaves on a few stems
    UMBRELLA,   // flat layers of leaves on a brown trunk
    LAYERED,    // the same, with branches hanging lower on one side
    WILLOW,     // light leaves on thin stems that lean apart
    PINE,       // tufts of needles on a pale forked trunk
    CONE,
    COLUMN,
    CYPRESS,
    THICKET,    // bushes grown together, as wide as the tile
    REEDS,
    STALKS,     // a few high stems with buds
    DRY_TUFT,
    AGAVE,
    PALM,
    SPREADING,  // low and wide
    LUMPS,      // a cushion of round lumps
    LOOSE_STONE
} plant_kind;

typedef struct {
    unsigned char kind;
    // as measured on the picture, in its pixels: from its middle, and up from its lowest corner
    float x, foot, top, half;
    float extra; // where the crown begins (trees with a trunk), or the middle of the crown of a palm
    color_t leaf;
} plant;

static const plant CENTRAL[PICTURES][PLANTS] = {
    { { BUSH, 0, 6, 26, 10, 0, 0x617c19 } },
    { { BUSH, -9, 10, 31, 11, 0, 0x54650f }, { BUSH, 5, 7, 21, 9, 0, 0x4e640b } },
    { { COLUMN, -1, 20, 41, 10, 0, 0x4e670c }, { BUSH, 6, 6, 20, 6, 0, 0x4e5b0c } },
    { { UMBRELLA, -5, 14, 42, 17, 22, 0x2e4e2b }, { BUSH, 12, 20, 36, 6, 0, 0x485919 }, { BUSH, 9, 10, 22, 7, 0, 0x394b31 } },
    { { WILLOW, -4, 8, 37, 12, 20, 0x699137 }, { BUSH, 8, 13, 25, 6, 0, 0x5f781c } },
    { { ROUND, -4, 11, 41, 14, 20, 0x456b35 } },
    { { WILLOW, -2, 8, 41, 12, 22, 0x668d35 } },
    { { BUSH, -1, 11, 27, 9, 0, 0x516d0c } },
    { { CONE, 1, 20, 45, 9, 0, 0x556710 }, { BUSH, -7, 8, 26, 11, 0, 0x49650a }, { BUSH, 14, 10, 31, 8, 0, 0x4b6309 }, { BUSH, 6, 8, 24, 8, 0, 0x54670f } },
    { { UMBRELLA, -6, 15, 37, 16, 20, 0x4c610d }, { BUSH, 12, 12, 24, 5, 0, 0x526212 }, { BUSH, 0, 6, 21, 9, 0, 0x45680a } },
    { { THICKET, 0, 12, 30, 16, 0, 0x4b6513 }, { BUSH, 0, 6, 20, 10, 0, 0x426607 } },
    { { LAYERED, 2, 12, 39, 16, 19, 0x416217 }, { BUSH, -7, 10, 24, 7, 0, 0x506b18 } },
    { { LAYERED, -6, 17, 43, 16, 22, 0x3c631a }, { BUSH, 12, 12, 26, 5, 0, 0x546922 }, { BUSH, 0, 7, 20, 10, 0, 0x416508 } },
    { { THICKET, 0, 8, 44, 27, 0, 0x4f531c } },
    { { PINE, 0, 13, 46, 17, 23, 0x3f533a } },
    { { COLUMN, -14, 14, 47, 10, 0, 0x2e4b32 }, { COLUMN, -1, 16, 38, 9, 0, 0x2e4d33 }, { COLUMN, 10, 12, 49, 11, 0, 0x2d4931 }, { COLUMN, 17, 16, 30, 6, 0, 0x273d2c } },
    { { CONE, 0, 9, 41, 12, 0, 0x516610 }, { LAYERED, -14, 12, 30, 8, 17, 0x4b681d } },
    { { UMBRELLA, -8, 20, 42, 17, 24, 0x485f0d }, { BUSH, 15, 9, 18, 5, 0, 0x4f5e27 }, { ROUND, 8, 9, 27, 9, 14, 0x395818 } },
    { { CONE, 0, 9, 44, 19, 0, 0x1c480d } },
    { { LAYERED, 2, 12, 40, 16, 19, 0x335c1b }, { BUSH, -6, 10, 22, 7, 0, 0x4b6720 } },
    { { THICKET, 0, 8, 41, 27, 0, 0x305c19 } },
    { { PINE, 2, 8, 40, 18, 14, 0x3a5545 } },
    { { PINE, -4, 15, 42, 17, 22, 0x375d33 } },
    { { BUSH, -8, 13, 35, 10, 0, 0x436009 }, { BUSH, 6, 8, 27, 10, 0, 0x486109 } },
    { { CONE, 0, 10, 51, 19, 0, 0x3b530f } },
    { { THICKET, 0, 10, 40, 20, 0, 0x374e11 } },
    { { THICKET, 0, 5, 52, 27, 0, 0x484a35 } },
    { { THICKET, 0, 5, 42, 27, 0, 0x443e33 } },
    { { THICKET, 0, 8, 43, 27, 0, 0x3a6444 } },
    { { COLUMN, -11, 20, 67, 16, 0, 0x344236 }, { ROUND, 9, 14, 43, 9, 18, 0x3e572f } },
    { { COLUMN, -11, 14, 53, 16, 0, 0x325336 }, { COLUMN, 12, 14, 49, 15, 0, 0x2b462f } },
    { { COLUMN, 4, 17, 57, 15, 0, 0x2d3634 }, { COLUMN, -8, 15, 42, 11, 0, 0x3c3833 } },
    { { CYPRESS, -7, 10, 58, 4.5, 0, 0x1c4419 } },
    { { CYPRESS, -9, 16, 64, 5, 0, 0x1d441a }, { CYPRESS, 0, 6, 39, 2.7, 0, 0x154013 } },
    { { CYPRESS, -19, 12, 44, 3, 0, 0x164015 }, { CYPRESS, -7, 18, 51, 2.7, 0, 0x153f17 }, { CYPRESS, 0, 8, 56, 4.5, 0, 0x1b4319 } },
    { { CYPRESS, -11, 12, 47, 3.2, 0, 0x1d431b }, { CYPRESS, -5, 5, 28, 2, 0, 0x35561d }, { CYPRESS, 4, 12, 60, 4.5, 0, 0x1b431a } },
    { { CYPRESS, -6, 7, 65, 4.5, 0, 0x1e451a }, { CYPRESS, 0, 19, 41, 2, 0, 0x23431b }, { CYPRESS, 4, 13, 30, 1.8, 0, 0x46611e }, { CYPRESS, 10, 18, 51, 3.4, 0, 0x1d4418 } },
    { { CYPRESS, -14, 17, 39, 3, 0, 0x193e1a }, { CYPRESS, -7, 6, 39, 3, 0, 0x1d4418 }, { CYPRESS, -3, 20, 43, 2.5, 0, 0x144014 }, { CYPRESS, 4, 14, 47, 4, 0, 0x174117 } },
    { { CYPRESS, -9, 15, 44, 5, 0, 0x1d4519 }, { CYPRESS, -1, 9, 31, 3, 0, 0x42621c } },
    { { CYPRESS, -12, 15, 38, 3, 0, 0x1a4015 }, { CYPRESS, 0, 21, 43, 3, 0, 0x1b4217 }, { CYPRESS, 7, 13, 35, 3, 0, 0x244c19 } },
};

static const plant NORTHERN[PICTURES][PLANTS] = {
    { { THICKET, 0, 14, 30, 24, 0, 0x3b6a14 }, { BUSH, 14, 10, 24, 9, 0, 0x33601c }, { REEDS, -12, 8, 27, 9, 0, 0x5c6c1b } },
    { { BUSH, -5, 18, 40, 15, 0, 0x3d612c }, { BUSH, 0, 6, 21, 8, 0, 0x2f530f }, { REEDS, 12, 8, 23, 11, 0, 0x52681d } },
    { { CONE, -3, 18, 50, 9, 0, 0x353b20 }, { BUSH, -14, 11, 22, 9, 0, 0x254f18 }, { REEDS, 7, 8, 26, 12, 0, 0x5e6e21 } },
    { { BUSH, -16, 8, 26, 9, 0, 0x285c13 }, { BUSH, 22, 12, 22, 6, 0, 0x4e681c }, { STALKS, 20, 18, 34, 3, 0, 0x848337 }, { REEDS, 14, 12, 31, 5, 0, 0x676e25 }, { REEDS, 3, 3, 22, 16, 0, 0x4e6217 } },
    { { THICKET, 0, 14, 37, 22, 0, 0x3e7e16 }, { STALKS, 16, 22, 36, 3, 0, 0x777b35 }, { REEDS, -14, 9, 24, 9, 0, 0x556514 }, { REEDS, 8, 10, 30, 8, 0, 0x516b17 } },
    { { BUSH, -6, 14, 35, 10, 0, 0x345623 }, { STALKS, 18, 12, 33, 3, 0, 0x757730 }, { REEDS, 8, 6, 22, 14, 0, 0x4d6419 } },
    { { BUSH, 0, 20, 41, 11, 0, 0x325417 }, { BUSH, -10, 15, 33, 7, 0, 0x325516 }, { REEDS, 0, 4, 27, 14, 0, 0x58661c } },
    { { BUSH, 20, 11, 22, 6, 0, 0x57711f }, { STALKS, 19, 14, 34, 3, 0, 0x7d8532 }, { REEDS, 12, 8, 30, 8, 0, 0x5a6c1f }, { REEDS, -4, 4, 23, 12, 0, 0x5a6b24 }, { LOOSE_STONE, -18, 9, 16, 4, 0, 0x839353 } },
    { { CONE, 2, 18, 45, 8, 0, 0x325019 }, { BUSH, -10, 10, 26, 11, 0, 0x284c18 }, { BUSH, 17, 10, 28, 6, 0, 0x425a16 }, { STALKS, 14, 20, 36, 3, 0, 0x7e7b35 }, { REEDS, 8, 8, 31, 9, 0, 0x506118 } },
    { { UMBRELLA, -5, 15, 36, 15, 20, 0x2f5422 }, { STALKS, 17, 14, 34, 3, 0, 0x8e873f }, { REEDS, 6, 5, 26, 14, 0, 0x546419 } },
    { { COLUMN, -14, 14, 47, 7, 0, 0x30401f }, { COLUMN, 6, 12, 50, 8, 0, 0x354521 }, { BUSH, -5, 14, 29, 5, 0, 0x3d583a }, { REEDS, -14, 10, 20, 6, 0, 0x5a611f }, { REEDS, 2, 5, 25, 12, 0, 0x445917 } },
    { { BUSH, 5, 20, 38, 5, 0, 0x1d5112 }, { COLUMN, -6, 13, 56, 9, 0, 0x32431f }, { COLUMN, 15, 12, 47, 7, 0, 0x36471f }, { BUSH, -14, 8, 22, 9, 0, 0x395c18 }, { REEDS, 3, 6, 29, 13, 0, 0x505e1a } },
    { { LAYERED, -10, 16, 43, 12, 22, 0x134d0b }, { COLUMN, 5, 8, 48, 8, 0, 0x30411e }, { BUSH, -6, 8, 22, 7, 0, 0x2c5113 } },
    { { THICKET, -8, 16, 44, 17, 0, 0x18470a }, { BUSH, 22, 20, 34, 6, 0, 0x1d450f }, { COLUMN, 12, 14, 52, 8, 0, 0x35491f }, { REEDS, 18, 14, 24, 6, 0, 0x55661a }, { REEDS, 0, 6, 29, 8, 0, 0x536118 } },
    { { BUSH, 3, 12, 46, 5, 0, 0x2d471c }, { COLUMN, -11, 6, 65, 12, 0, 0x33461e }, { COLUMN, 15, 12, 53, 11, 0, 0x30431d } },
    { { COLUMN, -13, 16, 47, 9, 0, 0x184d13 }, { COLUMN, 10, 14, 47, 10, 0, 0x124711 }, { COLUMN, 0, 8, 56, 10, 0, 0x2f411d } },
    { { CONE, 12, 20, 56, 11, 0, 0x353a21 }, { BUSH, -4, 9, 40, 13, 0, 0x32491f } },
    { { UMBRELLA, -8, 20, 42, 17, 24, 0x41581e }, { BUSH, 14, 9, 26, 7, 0, 0x4d6528 }, { REEDS, 3, 9, 32, 12, 0, 0x55651d } },
    { { CONE, 0, 12, 44, 19, 0, 0x2e5c1f } },
    { { CONE, -6, 16, 62, 11, 0, 0x363e22 }, { CONE, 10, 16, 68, 10, 0, 0x384322 }, { BUSH, -18, 9, 24, 8, 0, 0x465d29 }, { BUSH, 4, 9, 22, 12, 0, 0x39492d } },
    { { THICKET, 0, 9, 59, 25, 0, 0x335528 } },
    { { CONE, 3, 6, 52, 10, 0, 0x31431f }, { THICKET, 0, 8, 34, 20, 0, 0x384326 } },
    { { BUSH, 20, 22, 38, 8, 0, 0x3f582e }, { BUSH, -14, 20, 36, 7, 0, 0x476132 }, { COLUMN, -12, 22, 68, 6, 0, 0x55621f }, { CONE, 4, 12, 68, 12, 0, 0x424d16 } },
    { { THICKET, -5, 8, 50, 18, 0, 0x2a4622 } },
    { { CONE, 0, 10, 51, 19, 0, 0x34461b } },
    { { CONE, -3, 12, 70, 11, 0, 0x374523 }, { CONE, 10, 12, 61, 10, 0, 0x374623 }, { BUSH, -14, 12, 45, 8, 0, 0x365026 }, { BUSH, 16, 12, 40, 6, 0, 0x304224 } },
    { { THICKET, 0, 8, 44, 26, 0, 0x404530 }, { CONE, 0, 6, 66, 10, 0, 0x334221 } },
    { { THICKET, 2, 9, 40, 25, 0, 0x3b392b }, { CONE, -3, 8, 54, 10, 0, 0x2f3f1e } },
    { { THICKET, 2, 10, 42, 26, 0, 0x3a5f3f }, { CONE, -3, 10, 61, 9, 0, 0x2f4727 } },
    { { COLUMN, -11, 20, 67, 16, 0, 0x323e33 }, { ROUND, 9, 14, 43, 9, 18, 0x3d542f }, { BUSH, -6, 6, 20, 14, 0, 0x205712 } },
    { { COLUMN, -11, 16, 53, 15, 0, 0x314f32 }, { COLUMN, 16, 14, 45, 10, 0, 0x263b28 }, { COLUMN, 6, 9, 61, 9, 0, 0x30431f } },
    { { CONE, -7, 12, 71, 12, 0, 0x394423 }, { CONE, 9, 11, 68, 12, 0, 0x384322 } },
    { { COLUMN, -11, 16, 53, 15, 0, 0x314f32 }, { COLUMN, 16, 14, 45, 10, 0, 0x273b28 }, { COLUMN, 6, 9, 61, 9, 0, 0x30431f } },
    { { CONE, -7, 12, 71, 12, 0, 0x374222 }, { CONE, 9, 11, 68, 12, 0, 0x384322 } },
    { { REEDS, -16, 12, 35, 7, 0, 0x566012 }, { COLUMN, 0, 6, 50, 7, 0, 0x34461d }, { REEDS, 12, 6, 33, 9, 0, 0x5a6b22 } },
    { { REEDS, 13, 16, 44, 8, 0, 0x3f4714 }, { REEDS, -14, 10, 35, 11, 0, 0x596115 }, { REEDS, 0, 8, 38, 10, 0, 0x616b1e } },
    { { COLUMN, -9, 12, 55, 9, 0, 0x30401e }, { BUSH, 5, 18, 33, 8, 0, 0x3e5b25 }, { STALKS, 19, 16, 34, 3, 0, 0x86883b }, { REEDS, 14, 8, 30, 7, 0, 0x59651d }, { REEDS, -6, 5, 24, 14, 0, 0x53611a } },
    { { COLUMN, 8, 20, 59, 8, 0, 0x30512f }, { COLUMN, -12, 7, 65, 12, 0, 0x35481e }, { COLUMN, 13, 12, 50, 12, 0, 0x31451d } },
    { { COLUMN, -14, 10, 56, 11, 0, 0x26501c }, { COLUMN, 14, 10, 53, 10, 0, 0x264c1f }, { COLUMN, 0, 7, 54, 10, 0, 0x30431e }, { REEDS, 18, 6, 34, 8, 0, 0x51631b }, { REEDS, -23, 10, 28, 4, 0, 0x435912 } },
    { { BUSH, 8, 14, 43, 12, 0, 0x4b632a }, { BUSH, -12, 10, 30, 7, 0, 0x415628 }, { REEDS, 20, 8, 30, 6, 0, 0x536221 }, { REEDS, 4, 7, 37, 13, 0, 0x51631f } },
};

static const plant DESERT[PICTURES][PLANTS] = {
    { { DRY_TUFT, 6, 13, 23, 7, 0, 0x9a8861 }, { DRY_TUFT, -9, 11, 20, 7, 0, 0xb6a884 } },
    { { DRY_TUFT, 18, 13, 23, 6, 0, 0x978971 }, { SPREADING, 0, 8, 23, 11, 0, 0x4d6028 }, { LOOSE_STONE, -14, 16, 21, 5, 0, 0xd6d2b2 } },
    { { BUSH, 1, 27, 33, 3, 0, 0x5a7243 }, { BUSH, 15, 13, 20, 4, 0, 0x79855c }, { BUSH, -25, 14, 20, 3, 0, 0x55693e }, { SPREADING, -7, 10, 23, 10, 0, 0x3e5e29 }, { LOOSE_STONE, 6, 12, 19, 5, 0, 0xb0a897 }, { SPREADING, 0, 2, 11, 6, 0, 0x4c6837 } },
    { { DRY_TUFT, -19, 18, 27, 7, 0, 0xc5b299 }, { BUSH, 1, 22, 29, 5, 0, 0x919f73 }, { LOOSE_STONE, 15, 12, 18, 5, 0, 0xbeb893 }, { DRY_TUFT, 2, 6, 20, 7, 0, 0x79715d } },
    { { AGAVE, 2, 19, 30, 9, 0, 0x4d7740 }, { DRY_TUFT, 8, 9, 19, 9, 0, 0x7e6b4e }, { DRY_TUFT, -14, 8, 17, 7, 0, 0xbba991 } },
    { { BUSH, -14, 13, 20, 5, 0, 0x7e885a }, { BUSH, 1, 3, 11, 6, 0, 0x5e6e40 } },
    { { BUSH, 1, 1, 11, 11, 0, 0x606a3e } },
    { { SPREADING, -6, 10, 26, 9, 0, 0x697642 }, { LOOSE_STONE, 14, 11, 16, 6, 0, 0xa9a884 }, { BUSH, 8, 8, 15, 5, 0, 0x858769 } },
    { { BUSH, -2, 20, 31, 7, 0, 0x567040 }, { SPREADING, 0, 10, 22, 26, 0, 0x627247 }, { DRY_TUFT, 2, 3, 13, 10, 0, 0x84684c } },
    { { BUSH, 3, 22, 34, 7, 0, 0x50672d }, { BUSH, 14, 22, 28, 4, 0, 0x536839 }, { BUSH, 26, 14, 20, 4, 0, 0x909872 }, { SPREADING, -2, 10, 26, 21, 0, 0x607145 }, { BUSH, -8, 4, 10, 5, 0, 0x7a8b5f }, { BUSH, 8, 3, 9, 4, 0, 0x3c5d2a } },
    { { BUSH, 4, 26, 31, 4, 0, 0x848e69 }, { BUSH, -14, 27, 31, 3, 0, 0x6f7752 }, { SPREADING, -3, 11, 25, 22, 0, 0x4c6735 }, { BUSH, -14, 8, 14, 5, 0, 0x607a46 }, { DRY_TUFT, -3, 3, 13, 7, 0, 0xb7a78d } },
    { { BUSH, -5, 28, 36, 2, 0, 0x919e72 }, { BUSH, -18, 20, 33, 7, 0, 0x647c4b }, { BUSH, -24, 13, 19, 5, 0, 0x66764c }, { SPREADING, 13, 10, 24, 7, 0, 0x626340 }, { SPREADING, -3, 6, 30, 16, 0, 0x5b6635 } },
    { { LOOSE_STONE, 0, 22, 28, 5, 0, 0x5a6e3c }, { SPREADING, 3, 11, 29, 23, 0, 0x68724b }, { BUSH, -17, 10, 19, 8, 0, 0x999d78 }, { BUSH, 0, 1, 9, 6, 0, 0x385a26 } },
    { { BUSH, 8, 24, 30, 4, 0, 0x7a835f }, { BUSH, -14, 18, 24, 4, 0, 0xa19a7d }, { SPREADING, 14, 10, 24, 10, 0, 0x40592b }, { AGAVE, -2, 4, 22, 13, 0, 0x3a7931 } },
    { { SPREADING, -2, 12, 29, 19, 0, 0x667c4c }, { BUSH, 20, 12, 18, 5, 0, 0x79865e }, { DRY_TUFT, -9, 9, 20, 10, 0, 0x736243 }, { BUSH, 5, 3, 9, 4, 0, 0x828a66 } },
    { { LOOSE_STONE, 2, 21, 27, 6, 0, 0xbeb89d }, { DRY_TUFT, -12, 17, 28, 6, 0, 0x927c63 }, { SPREADING, -1, 8, 20, 17, 0, 0x496031 }, { BUSH, 6, 3, 11, 5, 0, 0x66764d } },
    { { BUSH, -25, 14, 26, 6, 0, 0x456730 }, { ROUND, -3, 7, 29, 15, 11, 0x5b783f } },
    { { BUSH, -24, 13, 25, 4, 0, 0x294932 }, { BUSH, -3, 14, 32, 8, 0, 0x617948 }, { BUSH, 10, 10, 31, 7, 0, 0x497449 }, { DRY_TUFT, 0, 4, 13, 8, 0, 0xb7a68c } },
    { { UMBRELLA, -11, 13, 37, 17, 20, 0x395d1d }, { SPREADING, 12, 11, 32, 8, 0, 0x5c5130 }, { BUSH, 0, 5, 19, 10, 0, 0x465b23 } },
    { { BUSH, -17, 18, 39, 12, 0, 0x918f40 }, { SPREADING, 5, 12, 20, 9, 0, 0x7b704b }, { BUSH, 17, 10, 23, 6, 0, 0x3b573b }, { BUSH, -3, 3, 16, 6, 0, 0x405e3c } },
    { { SPREADING, -16, 9, 20, 11, 0, 0x727c52 }, { BUSH, 11, 14, 31, 8, 0, 0x796934 }, { BUSH, 0, 9, 28, 9, 0, 0x53682f } },
    { { ROUND, 20, 14, 35, 10, 18, 0x2e4c1d }, { BUSH, 1, 9, 29, 10, 0, 0x7e9049 }, { BUSH, -11, 8, 24, 8, 0, 0x687751 } },
    { { ROUND, 12, 17, 38, 9, 20, 0x84984a }, { ROUND, -17, 12, 33, 10, 19, 0x5b8342 }, { BUSH, 20, 12, 19, 5, 0, 0xa2a17c }, { BUSH, 0, 10, 24, 11, 0, 0x5b5129 } },
    { { BUSH, 4, 18, 35, 12, 0, 0x637019 }, { BUSH, 23, 12, 22, 4, 0, 0x889869 }, { BUSH, -14, 14, 28, 8, 0, 0x566745 }, { BUSH, 4, 9, 25, 13, 0, 0x345821 }, { BUSH, -15, 8, 13, 5, 0, 0x747d2a } },
    { { UMBRELLA, 0, 6, 40, 25, 18, 0x36561b }, { SPREADING, 0, 9, 22, 24, 0, 0x3d4c24 } },
    { { BUSH, -14, 18, 37, 10, 0, 0x819538 }, { BUSH, 2, 18, 35, 14, 0, 0x4d6526 }, { BUSH, 20, 12, 20, 5, 0, 0x7e8961 }, { BUSH, 0, 2, 24, 17, 0, 0x658144 } },
    { { BUSH, -5, 10, 44, 18, 0, 0x405a24 }, { BUSH, 18, 11, 20, 6, 0, 0x575d32 }, { BUSH, 2, 5, 28, 11, 0, 0xb9a83d } },
    { { BUSH, -14, 18, 40, 14, 0, 0x64843c }, { BUSH, 16, 14, 37, 13, 0, 0x3c5b25 }, { BUSH, 0, 3, 28, 20, 0, 0x3f561f } },
    { { BUSH, -10, 12, 33, 13, 0, 0x92a541 }, { BUSH, 8, 14, 34, 10, 0, 0x6b7f38 }, { BUSH, 16, 10, 30, 8, 0, 0x4f5e2a }, { BUSH, 4, 6, 22, 12, 0, 0x5a6c27 } },
    { { LUMPS, -9, 14, 38, 7, 0, 0x5c723b }, { LUMPS, 4, 8, 28, 12, 0, 0x607042 }, { LUMPS, -12, 9, 24, 8, 0, 0x74824e } },
    { { LUMPS, -14, 8, 40, 12, 0, 0x657a49 }, { LUMPS, 8, 6, 32, 12, 0, 0x5f723f }, { LUMPS, -1, 1, 12, 4, 0, 0x456a3a } },
    { { LUMPS, -7, 20, 40, 5, 0, 0x436239 }, { LUMPS, 0, 2, 30, 20, 0, 0x5c7944 } },
    { { DRY_TUFT, 5, 17, 26, 6, 0, 0xad9e7d }, { PALM, 1, 5, 31, 11, 0, 0x587546 }, { DRY_TUFT, -12, 14, 21, 7, 0, 0xafa07d } },
    { { PALM, -6, 9, 36, 10, -5, 0x517227 }, { PALM, -8, 6, 26, 10, -15, 0x77854c }, { AGAVE, 0, 11, 20, 8, 0, 0x5f7c53 } },
    { { PALM, -14, 16, 36, 8, -18, 0x5c742e }, { PALM, 12, 10, 28, 11, 4, 0x849362 }, { AGAVE, -3, 4, 15, 8, 0, 0x899c71 } },
    { { PALM, -1, 6, 26, 12, -10, 0x989a79 } },
    { { AGAVE, -5, 9, 21, 8, 0, 0xa4b584 } },
    { { PALM, 0, 20, 37, 9, 0, 0x69762e }, { PALM, -7, 8, 25, 9, -12, 0x759050 } },
    { { PALM, -2, 19, 34, 10, 0, 0x687734 } },
    { { PALM, -12, 17, 34, 8, -12, 0x385c15 }, { PALM, -14, 14, 37, 9, -20, 0x586d29 }, { PALM, -5, 4, 33, 12, -3, 0x5b6c2f } },
};

// A tile is 60 pixels wide and 30 high in the pictures, seen from the south-east
#define ACROSS (1 / 42.43f)  // width of something seen from the front, in tiles for a pixel
#define UPWARD (1 / 36.74f)  // height

static float srnd(unsigned int seed, int n)
{
    return rnd(seed, n) * 2 - 1;
}

/** Triangle with a normal and a colour for each corner, facing the way of the normals */
static void leaf_tri(mesh *m, vec3 a, vec3 b, vec3 c, vec3 na, vec3 nb, vec3 nc, color_t ca, color_t cb, color_t cc)
{
    vec3 n = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(n, v3_add(v3_add(na, nb), nc)) < 0) {
        vec3 t = b; b = c; c = t;
        t = nb; nb = nc; nc = t;
        color_t k = cb; cb = cc; cc = k;
    }
    int before = m->count;
    mesh_tri_smooth(m, a, b, c, na, nb, nc, ca);
    if (m->count == before + 3) {
        m->v[before + 1].color = cb;
        m->v[before + 2].color = cc;
    }
}

/** The same, seen from both sides */
static void leaf_card(mesh *m, vec3 a, vec3 b, vec3 c, vec3 n, color_t ca, color_t cb, color_t cc)
{
    int before = m->count;
    mesh_tri_smooth(m, a, b, c, n, n, n, ca);
    mesh_tri_smooth(m, a, c, b, n, n, n, ca);
    if (m->count == before + 6) {
        m->v[before + 1].color = m->v[before + 5].color = cb;
        m->v[before + 2].color = m->v[before + 4].color = cc;
    }
}

// ---------------------------------------------------------------------------------------------
// Leaves

#define RINGS 5
#define MAX_SEGMENTS 9

/** Height and width of the rings of each shape, from the foot up; the first and the last are points or edges */
static const float SHAPES[][RINGS + 1][2] = {
    { { 0, 0 }, { 0.16f, 0.7f }, { 0.44f, 1 }, { 0.72f, 0.86f }, { 0.91f, 0.5f }, { 1, 0 } },          // round
    { { 0, 0.84f }, { 0.22f, 1 }, { 0.5f, 0.92f }, { 0.75f, 0.68f }, { 0.92f, 0.36f }, { 1, 0 } },     // dome
    { { 0, 0.8f }, { 0.12f, 1 }, { 0.36f, 0.82f }, { 0.64f, 0.56f }, { 0.88f, 0.3f }, { 1, 0 } },      // cone
    { { 0, 0.7f }, { 0.2f, 0.98f }, { 0.45f, 0.97f }, { 0.7f, 0.74f }, { 0.9f, 0.38f }, { 1, 0 } },    // column
    { { 0, 0.62f }, { 0.1f, 1 }, { 0.36f, 0.92f }, { 0.64f, 0.66f }, { 0.87f, 0.3f }, { 1, 0 } },      // slim
    { { 0, 0.3f }, { 0.2f, 0.86f }, { 0.48f, 1 }, { 0.74f, 0.8f }, { 0.92f, 0.42f }, { 1, 0 } }        // pad
};

void plant_crown(mesh *m, plant_crown_shape shape, float x, float y, float z, float rx, float rz, float h,
    color_t leaf, unsigned int seed)
{
    const float r = rx > rz ? rx : rz;
    const int segments = r < 0.1f ? 5 : (r < 0.2f ? 6 : (r < 0.3f ? 7 : 9));
    const int fine = shape == CROWN_SLIM; // a cypress is close and even
    const float rough = fine ? 0.05f : 0.16f;
    vec3 out[RINGS + 1][MAX_SEGMENTS], n[RINGS + 1][MAX_SEGMENTS];
    float light[RINGS + 1][MAX_SEGMENTS];
    vec3 middle = v3(x, y, z);
    for (int i = 0; i <= RINGS; i++) {
        const float *s = SHAPES[shape][i];
        // how the side leans, for the light on it
        const float *lo = SHAPES[shape][i ? i - 1 : 0], *hi = SHAPES[shape][i < RINGS ? i + 1 : RINGS];
        float ny = (lo[1] - hi[1]) * r, nr = (hi[0] - lo[0]) * h;
        for (int k = 0; k < segments; k++) {
            int id = i * MAX_SEGMENTS + k;
            float a = 2 * PI_F * (k + 0.5f * (i & 1) + 0.22f * srnd(seed, id)) / segments;
            float f = s[1] * (1 + rough * srnd(seed, id + 60));
            float up = s[0] * h + (i && i < RINGS ? 0.06f * h * srnd(seed, id + 120) * (fine ? 0.3f : 1) : 0);
            out[i][k] = v3(rx * cosf(a) * f, up, rz * sinf(a) * f);
            n[i][k] = v3_normalize(v3(cosf(a) * nr, ny, sinf(a) * nr));
            light[i][k] = (0.66f + 0.44f * s[0]) * (1 + 0.22f * srnd(seed, id + 180));
        }
        if (i == RINGS) {
            float dx = 0.12f * rx * srnd(seed, 240), dz = 0.12f * rz * srnd(seed, 241);
            for (int k = 0; k < segments; k++) {
                out[i][k] = v3(dx, h, dz);
                n[i][k] = v3(0, 1, 0);
            }
        }
    }
    // the inside, then the leaves round it
    for (int layer = 0; layer < 2; layer++) {
        int old = layer ? mesh_set_detail(m, 1) : 0;
        const float size = layer ? 1.05f : (fine ? 0.96f : 0.9f), tall = layer ? 1.02f : 0.95f;
        vec3 p[RINGS + 1][MAX_SEGMENTS];
        color_t c[RINGS + 1][MAX_SEGMENTS];
        for (int i = 0; i <= RINGS; i++) {
            for (int k = 0; k < segments; k++) {
                p[i][k] = v3_add(middle, v3(out[i][k].x * size, out[i][k].y * tall, out[i][k].z * size));
                c[i][k] = layer ? LEAVES(color_scale(leaf, 1.02f * light[i][k])) : INNER(color_scale(leaf, 1.05f * light[i][k]));
            }
        }
        // the inside has fewer rings: it is what a forest far away is made of
        static const int BANDS[2][RINGS + 1] = { { 0, 2, 4, RINGS, 0, 0 }, { 0, 1, 2, 3, 4, RINGS } };
        for (int b = 0; b < (layer ? RINGS : 3); b++) {
            const int i = BANDS[layer][b], up = BANDS[layer][b + 1], turned = (i ^ up) & 1;
            for (int k = 0; k < segments; k++) {
                // rings of odd number are turned half a step: the diagonals follow
                int j = (k + 1) % segments, top = turned && !(i & 1) ? k : j;
                if (up < RINGS) {
                    int low = turned && !(i & 1) ? j : k;
                    leaf_tri(m, p[i][low], p[up][j], p[up][k], n[i][low], n[up][j], n[up][k], c[i][low], c[up][j], c[up][k]);
                }
                if (SHAPES[shape][i][1] > 0) {
                    leaf_tri(m, p[i][k], p[i][j], p[up][top], n[i][k], n[i][j], n[up][top], c[i][k], c[i][j], c[up][top]);
                }
            }
        }
        if (!layer && shape == CROWN_PAD) {
            // closed below: it is seen from the street
            for (int k = 1; k + 1 < segments; k++) {
                vec3 down = v3(0, -1, 0);
                leaf_tri(m, p[0][0], p[0][k], p[0][k + 1], down, down, down, c[0][0], c[0][k], c[0][k + 1]);
            }
        }
        if (layer) {
            // sprays that stick out break up the outline
            const int sprays = fine ? 5 : (r < 0.12f ? 5 : (r < 0.22f ? 9 : 14));
            for (int i = 0; i < sprays; i++) {
                mesh_set_detail(m, i % 4 != 0); // some stay when far away
                float t = shape == CROWN_ROUND || shape == CROWN_PAD ? 0.2f + 0.8f * rnd(seed, 250 + i) : rnd(seed, 250 + i);
                int ring = 0;
                while (ring < RINGS - 1 && SHAPES[shape][ring + 1][0] < t) ring++;
                const float *lo = SHAPES[shape][ring], *hi = SHAPES[shape][ring + 1];
                float f = lo[1] + (hi[1] - lo[1]) * (t - lo[0]) / (hi[0] - lo[0]);
                float a = 2 * PI_F * (i * 0.618f + rnd(seed, 270 + i) * 0.2f);
                float l = fine ? 0.035f : 0.05f + 0.22f * r;
                vec3 base = v3_add(middle, v3(rx * cosf(a) * f * 0.86f, t * h * 0.94f, rz * sinf(a) * f * 0.86f));
                vec3 dir = v3_normalize(v3(cosf(a) * (0.35f + f), fine ? 1.6f : 0.25f + 1.1f * t * t, sinf(a) * (0.35f + f)));
                vec3 side = i & 1 ? v3(-sinf(a), 0, cosf(a)) : v3_normalize(v3(-sinf(a) * 0.3f - cosf(a) * 0.5f, 0.9f, cosf(a) * 0.3f - sinf(a) * 0.5f));
                vec3 tip = v3_add(base, v3_scale(dir, l * 1.5f + 0.14f * r));
                color_t own = color_scale(leaf, 1.08f * (0.68f + 0.42f * t) * (0.9f + 0.25f * rnd(seed, 290 + i)));
                vec3 up = v3_normalize(v3_add(dir, v3(0, 0.6f, 0)));
                leaf_card(m, v3_add(base, v3_scale(side, l)), v3_sub(base, v3_scale(side, l)), tip, up,
                    LEAVES(color_scale(own, 0.85f)), LEAVES(color_scale(own, 0.85f)), LEAVES(own));
            }
            mesh_set_detail(m, old);
        }
    }
}

/** A blade of grass: pointed, bent over at its tip, darker at its foot */
static void grass_blade(mesh *m, vec3 foot, float yaw, float wide, float high, float over, color_t low, color_t mid, color_t tip)
{
    vec3 side = v3(cosf(yaw) * wide, 0, sinf(yaw) * wide), out = v3(-sinf(yaw), 0, cosf(yaw));
    vec3 bend = v3_add(v3_add(foot, v3_scale(out, over * 0.28f)), v3(0, high * 0.62f, 0)), end = v3_add(v3_add(foot, v3_scale(out, over)), v3(0, high, 0));
    vec3 a = v3_sub(foot, side), b = v3_add(foot, side), c = v3_add(bend, v3_scale(side, 0.7f)), d = v3_sub(bend, v3_scale(side, 0.7f));
    vec3 n = v3_normalize(v3(out.x * 0.5f, 1, out.z * 0.5f));
    if (high < 0.17f) {
        leaf_card(m, a, b, end, n, low, low, tip); // so small that its bend does not show
        return;
    }
    leaf_card(m, a, b, c, n, low, low, mid);
    leaf_card(m, a, c, d, n, low, mid, mid);
    leaf_card(m, d, c, end, n, mid, mid, tip);
}

void plant_reeds(mesh *m, float x, float y, float z, float r, float h, int count, color_t color, unsigned int seed)
{
    const int blades = count * 2 + (count < 4 ? 1 : 0);
    for (int i = 0; i < blades; i++) {
        float a = 2 * PI_F * (i * 0.618f + 0.1f * rnd(seed, i)), d = r * sqrtf((i + 0.5f) / blades) * 0.86f;
        float high = h * (0.6f + 0.5f * rnd(seed, i + 60)), wide = 0.004f + 0.022f * h * (0.8f + 0.5f * rnd(seed, i + 20));
        // they lean away from the middle of the tuft
        float yaw = a - PI_F / 2 + srnd(seed, i + 40) * 0.8f, over = high * (0.16f + 0.5f * rnd(seed, i + 80));
        float bright = 0.85f + 0.3f * rnd(seed, i + 100);
        color_t own = PATTERN_COLOR(PATTERN_PLASTER, rnd(seed, i + 120) < 0.2f ? color_mix(color, 0xb8a860, 0.45f) : color);
        int old = i * 2 >= blades ? mesh_set_detail(m, 1) : -1; // half of them stay when far away
        grass_blade(m, v3(x + cosf(a) * d, y, z + sinf(a) * d), yaw, wide, high, over, color_scale(own, 0.55f * bright), color_scale(own, bright), color_scale(own, 1.3f * bright));
        if (old >= 0) {
            mesh_set_detail(m, old);
        }
    }
}

void plant_rosette(mesh *m, float x, float y, float z, float r, float h, int count, float width, color_t leaf,
    color_t tip, unsigned int seed)
{
    for (int i = 0; i < count; i++) {
        float a = 2 * PI_F * (i + 0.5f * rnd(seed, i)) / count + (i & 1 ? 0.2f : 0), steep = (float) ((i * 5) % count) / count;
        float out = r * (1 - 0.75f * steep) * (0.85f + 0.3f * rnd(seed, i + 30)), up = h * (0.4f + 0.62f * steep);
        vec3 side = v3(-sinf(a) * width, 0, cosf(a) * width), dir = v3(cosf(a), 0, sinf(a));
        vec3 p0 = v3(x, y, z);
        vec3 p1 = v3_add(p0, v3_add(v3_scale(dir, out * 0.5f), v3(0, up * 0.78f, 0)));
        vec3 p2 = v3_add(p0, v3_add(v3_scale(dir, out), v3(0, up, 0)));
        vec3 n = v3_normalize(v3(-cosf(a) * 0.4f, 1, -sinf(a) * 0.4f));
        color_t c = color_scale(leaf, 0.82f + 0.36f * rnd(seed, i + 60));
        int old = i * 2 >= count ? mesh_set_detail(m, 1) : -1;
        leaf_card(m, v3_sub(p1, side), v3_add(p1, side), p0, n, c, c, color_scale(leaf, 0.4f));
        leaf_card(m, v3_sub(p1, side), v3_add(p1, side), p2, n, c, c, tip);
        if (old >= 0) {
            mesh_set_detail(m, old);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Trunks

static void stem(mesh *m, vec3 a, vec3 b, float ra, float rb, color_t c)
{
    const int sides = ra > 0.018f ? 5 : 3;
    vec3 d = v3_normalize(v3_sub(b, a)), s = v3_normalize(v3_cross(d, fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0))), t = v3_cross(d, s);
    for (int i = 0; i < sides; i++) {
        float u = 2 * PI_F * i / sides, v = 2 * PI_F * (i + 1) / sides;
        vec3 nu = v3_add(v3_scale(s, cosf(u)), v3_scale(t, sinf(u))), nv = v3_add(v3_scale(s, cosf(v)), v3_scale(t, sinf(v)));
        vec3 a0 = v3_add(a, v3_scale(nu, ra)), a1 = v3_add(a, v3_scale(nv, ra)), b0 = v3_add(b, v3_scale(nu, rb)), b1 = v3_add(b, v3_scale(nv, rb));
        color_t low = color_scale(c, 0.8f);
        leaf_tri(m, a0, a1, b1, nu, nv, nv, low, low, c);
        leaf_tri(m, a0, b1, b0, nu, nv, nu, low, c, c);
    }
}

/** Trunk from the ground with roots, bent a little, up to `top`, then branches to the points given */
static void trunk(mesh *m, vec3 foot, vec3 top, float r, color_t c, const vec3 *branch, int branches, unsigned int seed)
{
    vec3 bend = v3_add(v3_scale(v3_add(foot, top), 0.5f), v3(0.03f * srnd(seed, 1), 0, 0.03f * srnd(seed, 2)));
    stem(m, v3_add(foot, v3(0, -0.02f, 0)), bend, r * 1.25f, r * 0.9f, c);
    stem(m, bend, top, r * 0.9f, r * 0.75f, c);
    for (int i = 0; i < branches; i++) {
        int old = mesh_set_detail(m, i > 2);
        stem(m, i & 1 ? bend : top, branch[i], r * 0.55f, r * 0.3f, color_scale(c, 1.05f));
        mesh_set_detail(m, old);
    }
}

// ---------------------------------------------------------------------------------------------
// Whole plants

/** Bushes grown together round (x, z), the highest in the middle at the back */
static void thicket(mesh *m, float x, float z, float r, float h, color_t leaf, unsigned int seed)
{
    static const float AT[5][4] = { // across, towards the viewer, width, height
        { 0.02f, -0.24f, 0.6f, 1 }, { -0.5f, 0.02f, 0.5f, 0.78f }, { 0.5f, -0.02f, 0.5f, 0.8f }, { -0.14f, 0.42f, 0.52f, 0.62f },
        { 0.3f, 0.4f, 0.44f, 0.52f } };
    for (int i = 0; i < 5; i++) {
        float a = AT[i][0] * r, b = AT[i][1] * r, w = r * AT[i][2] * (0.94f + 0.12f * rnd(seed, i));
        plant_crown(m, CROWN_DOME, x + (a + b) * 0.7071f, 0, z + (b - a) * 0.7071f, w, w * 0.96f,
            h * AT[i][3] * (0.94f + 0.12f * rnd(seed, i + 9)), color_vary(leaf, seed + (unsigned int) i, 0.07f), seed * 7 + (unsigned int) i);
    }
}

static void palm(mesh *m, vec3 foot, vec3 top, float r, color_t leaf, unsigned int seed)
{
    // a thick trunk, ringed and leaning, narrower towards the top
    const color_t bark = BARK(color_vary(0x6e5434, seed, 0.08f));
    vec3 last = v3_add(foot, v3(0, -0.02f, 0));
    for (int i = 1; i <= 4; i++) {
        float t = i / 4.0f, s = t * t * 0.45f + t * 0.55f;
        vec3 p = v3(foot.x + (top.x - foot.x) * s, foot.y + (top.y - foot.y) * t, foot.z + (top.z - foot.z) * s);
        stem(m, last, p, 0.046f - 0.007f * i, 0.052f - 0.007f * i, color_scale(bark, i & 1 ? 0.9f : 1.1f));
        last = p;
    }
    const int fronds = 9;
    for (int i = 0; i < fronds; i++) {
        float a = 2 * PI_F * (i + 0.4f * rnd(seed, 20 + i)) / fronds, l = r * (0.85f + 0.3f * rnd(seed, 30 + i));
        float rise = i % 3 == 0 ? 0.42f : (i % 3 == 1 ? 0.2f : 0.04f);
        vec3 dir = v3(cosf(a), 0, sinf(a)), side = v3(-sinf(a), 0, cosf(a));
        vec3 p[4];
        for (int k = 0; k < 4; k++) {
            float t = k / 3.0f;
            p[k] = v3_add(top, v3_add(v3_scale(dir, l * (t - 0.12f * t * t)), v3(0, l * (rise * 2.4f * t - (0.55f + 1.2f * rise) * t * t), 0)));
        }
        static const float WIDE[4] = { 0.018f, 0.062f, 0.056f, 0.004f };
        color_t c = color_vary(i % 3 ? leaf : color_mix(leaf, 0x8a7a30, 0.35f), seed + 40 + (unsigned int) i, 0.12f);
        for (int k = 0; k < 3; k++) {
            // two halves that hang from the rib
            for (int s = -1; s <= 1; s += 2) {
                vec3 e0 = v3_add(p[k], v3_add(v3_scale(side, s * WIDE[k]), v3(0, -WIDE[k] * 0.7f, 0)));
                vec3 e1 = v3_add(p[k + 1], v3_add(v3_scale(side, s * WIDE[k + 1]), v3(0, -WIDE[k + 1] * 0.7f, 0)));
                vec3 n = v3_normalize(v3_add(v3(0, 1, 0), v3_scale(side, s * 0.5f)));
                color_t rib = color_scale(c, 1.2f), edge = color_scale(c, 0.85f);
                leaf_card(m, p[k], e0, e1, n, rib, edge, edge);
                if (k < 2) {
                    leaf_card(m, p[k], e1, p[k + 1], n, rib, edge, rib);
                }
            }
        }
    }
    int old = mesh_set_detail(m, 1);
    for (int i = 0; i < 3; i++) {
        float a = i * 2.1f + rnd(seed, 60);
        mesh_blob(m, top.x + cosf(a) * 0.035f, top.y - 0.045f, top.z + sinf(a) * 0.035f, 0.02f, 0.034f, 0.02f, 0xa8702a);
    }
    mesh_set_detail(m, old);
}

static void grow(mesh *m, const plant *p, unsigned int seed)
{
    static const color_t REDDISH = 0x6e3c22, PALE = 0x9c8a6a, GREY_BARK = 0x4a4638;
    const float r = p->half * ACROSS;
    // plants that stand on the ground are seen down to their front edge: their middle is further back
    const int has_trunk = p->kind == ROUND || p->kind == UMBRELLA || p->kind == LAYERED || p->kind == WILLOW || p->kind == PINE;
    const int thin = p->kind == PALM || p->kind == STALKS || p->kind == AGAVE || p->kind == DRY_TUFT;
    float foot = p->foot + (has_trunk || thin ? 0 : p->half * (p->kind == THICKET || p->kind == SPREADING ? 0.4f : 0.45f));
    float across = p->x / 30, towards = 2 - foot / 15; // x - z and x + z
    float x = (towards + across) / 2, z = (towards - across) / 2;
    x = x < 0.02f ? 0.02f : (x > 0.98f ? 0.98f : x);
    z = z < 0.02f ? 0.02f : (z > 0.98f ? 0.98f : z);
    float h = (p->top - foot) * UPWARD * (0.96f + 0.1f * rnd(seed, 500));
    h = h < 0.05f ? 0.05f : h;
    const color_t leaf = color_vary(p->leaf, seed + 3, 0.06f);
    switch (p->kind) {
        case BUSH:
            plant_crown(m, CROWN_DOME, x, 0, z, r, r, h, leaf, seed);
            break;
        case CONE:
            plant_crown(m, CROWN_CONE, x, 0, z, r, r, h, leaf, seed);
            break;
        case COLUMN:
            plant_crown(m, CROWN_COLUMN, x, 0, z, r, r, h, leaf, seed);
            break;
        case CYPRESS:
            stem(m, v3(x, -0.02f, z), v3(x, 0.06f, z), r * 0.3f, r * 0.3f, BARK(GREY_BARK));
            plant_crown(m, CROWN_SLIM, x, 0.025f, z, r, r, h, leaf, seed);
            break;
        case THICKET:
            thicket(m, x, z, r, h, leaf, seed);
            break;
        case SPREADING:
            for (int i = 0; i < 5; i++) {
                float a = i * 2.4f + rnd(seed, i), d = i ? r * 0.58f : 0, w = r * (i ? 0.42f : 0.55f);
                plant_crown(m, CROWN_DOME, x + cosf(a) * d, 0, z + sinf(a) * d, w, w, h * (i ? 0.62f + 0.3f * rnd(seed, i + 5) : 1),
                    color_vary(leaf, seed + (unsigned int) i, 0.08f), seed * 5 + (unsigned int) i);
            }
            break;
        case LUMPS:
            for (int i = 0; i < 6; i++) {
                float a = i * 2.4f + rnd(seed, i), d = i ? r * 0.6f : 0, w = r * (i ? 0.4f : 0.5f);
                plant_crown(m, CROWN_COLUMN, x + cosf(a) * d, 0, z + sinf(a) * d, w, w, h * (i ? 0.45f + 0.35f * rnd(seed, i + 5) : 1),
                    color_vary(leaf, seed + (unsigned int) i, 0.05f), seed * 5 + (unsigned int) i);
            }
            break;
        case ROUND:
        case WILLOW: {
            float low = (p->extra - p->foot) * UPWARD, tall = sqrtf(fmaxf((p->top - p->extra) * (p->top - p->extra) - p->half * p->half, 0)) * UPWARD;
            tall = fmaxf(tall, r * 0.9f);
            float middle = ((p->top + p->extra) / 2 - p->foot) * UPWARD;
            low = fmaxf(middle - tall / 2, 0.03f);
            const int thin_stems = p->kind == WILLOW;
            for (int i = 0; i < 3; i++) {
                float a = i * 2.1f + rnd(seed, 510), d = r * (thin_stems ? 0.55f : 0.35f);
                stem(m, v3(x + cosf(a) * 0.03f, -0.02f, z + sinf(a) * 0.03f), v3(x + cosf(a) * d, low + tall * 0.35f, z + sinf(a) * d),
                    thin_stems ? 0.019f : 0.026f, 0.012f, BARK(thin_stems ? 0x3e4634 : GREY_BARK));
            }
            if (thin_stems) {
                // lighter tufts of leaves that lean apart
                for (int i = 0; i < 3; i++) {
                    float a = i * 2.1f + rnd(seed, 510), w = r * 0.66f;
                    plant_crown(m, CROWN_ROUND, x + cosf(a) * r * 0.42f, low + tall * (0.1f + 0.1f * i), z + sinf(a) * r * 0.42f, w, w,
                        tall * (0.95f - 0.12f * i), color_vary(leaf, seed + (unsigned int) i, 0.06f), seed * 3 + (unsigned int) i);
                }
            } else {
                plant_crown(m, CROWN_ROUND, x, low, z, r, r, tall, leaf, seed);
            }
            break;
        }
        case UMBRELLA:
        case LAYERED:
        case PINE: {
            // clouds of leaves at the ends of the branches, the highest in the middle
            static const float UMBRELLA_PADS[5][4] = { // across, towards the viewer, height, width
                { 0.04f, 0, 1, 0.66f }, { -0.5f, 0.12f, 0.66f, 0.5f }, { 0.5f, -0.1f, 0.7f, 0.5f }, { 0.12f, 0.5f, 0.6f, 0.46f }, { -0.1f, -0.52f, 0.72f, 0.46f } };
            static const float LAYERED_PADS[5][4] = {
                { 0.05f, 0, 1, 0.6f }, { -0.5f, 0.2f, 0.4f, 0.48f }, { 0.54f, -0.1f, 0.62f, 0.46f }, { 0.2f, 0.46f, 0.55f, 0.44f }, { -0.3f, -0.42f, 0.78f, 0.46f } };
            static const float PINE_PADS[5][4] = {
                { 0, 0, 1, 0.46f }, { -0.6f, 0.1f, 0.5f, 0.42f }, { 0.6f, 0, 0.44f, 0.42f }, { 0.1f, 0.56f, 0.4f, 0.4f }, { -0.1f, -0.5f, 0.66f, 0.42f } };
            const float (*pads)[4] = p->kind == UMBRELLA ? UMBRELLA_PADS : (p->kind == LAYERED ? LAYERED_PADS : PINE_PADS);
            const color_t bark = BARK(color_vary(p->kind == PINE ? PALE : REDDISH, seed + 7, 0.08f));
            const float top = (p->top - p->foot) * UPWARD * (0.97f + 0.06f * rnd(seed, 501)), low = fmaxf((p->extra - p->foot) * UPWARD + r * 0.3f, 0.12f);
            const float thick = p->kind == PINE ? 0.32f : 0.4f;
            vec3 tips[5];
            for (int i = 0; i < 5; i++) {
                float a = pads[i][0] * r, b = pads[i][1] * r, w = r * pads[i][3] * (0.94f + 0.14f * rnd(seed, 520 + i));
                float px = x + (a + b) * 0.7071f, pz = z + (b - a) * 0.7071f;
                float ph = fmaxf((top - low) * thick, w * 0.6f), py = low + (top - low) * pads[i][2] - ph;
                py = fmaxf(py, low * 0.7f);
                plant_crown(m, CROWN_PAD, px, py, pz, w, w * 0.94f, ph, color_vary(leaf, seed + (unsigned int) i, 0.06f), seed * 3 + (unsigned int) i);
                tips[i] = v3(px, py + ph * 0.3f, pz);
            }
            trunk(m, v3(x, 0, z), v3(x + 0.02f * srnd(seed, 530), low + (top - low) * 0.3f, z), p->kind == PINE ? 0.026f : 0.03f, bark, tips, 5, seed);
            break;
        }
        case REEDS:
            plant_reeds(m, x, 0, z, r, fmaxf(h, 0.2f), p->half > 9 ? 12 : 7, leaf, seed);
            break;
        case STALKS: {
            int old = mesh_set_detail(m, 1);
            for (int i = 0; i < 4; i++) {
                vec3 foot_at = v3(x + 0.05f * srnd(seed, i), 0, z + 0.05f * srnd(seed, i + 5));
                vec3 tip = v3_add(foot_at, v3(0.05f * srnd(seed, i + 10), h * (0.75f + 0.3f * rnd(seed, i + 15)), 0.05f * srnd(seed, i + 20)));
                stem(m, foot_at, tip, 0.008f, 0.005f, 0x8a8a34);
                mesh_blob(m, tip.x, tip.y, tip.z, 0.014f, 0.034f, 0.014f, i & 1 ? 0xb87858 : 0xa89a48);
            }
            mesh_set_detail(m, old);
            break;
        }
        case DRY_TUFT:
            plant_rosette(m, x, 0, z, r * 1.15f, fmaxf(h, 0.14f), 14, 0.013f, color_scale(leaf, 0.92f), color_scale(leaf, 1.25f), seed);
            break;
        case AGAVE:
            plant_rosette(m, x, 0, z, r * 1.2f, fmaxf(h, 0.2f), 14, 0.028f, leaf, color_scale(leaf, 1.3f), seed);
            break;
        case PALM: {
            // the crown stands over a point left or right of the foot, at the same depth
            float lean = (p->extra - p->x) * ACROSS * 0.7071f;
            float high = (p->top - 5 - p->foot) * UPWARD;
            palm(m, v3(x, 0, z), v3(x + lean, high, z - lean), r * 1.15f, leaf, seed);
            break;
        }
        case LOOSE_STONE:
            rock(m, x, -0.01f, z, r, fmaxf(h, r * 0.8f), PATTERN_COLOR(PATTERN_CRAG, leaf), seed);
            break;
        default:
            break;
    }
}

static void grow_picture(mesh *m, int climate, int picture, unsigned int seed)
{
    const plant (*plants)[PLANTS] = climate == CLIMATE_DESERT ? DESERT : (climate == CLIMATE_NORTHERN ? NORTHERN : CENTRAL);
    for (int i = 0; i < PLANTS && plants[picture][i].kind; i++) {
        grow(m, &plants[picture][i], hash(seed + (unsigned int) i * 31));
    }
}

void model_tree(mesh *out, int climate, int picture, unsigned int seed)
{
    grow_picture(out, climate, picture & 31, seed);
}

void model_shrub(mesh *out, int climate, int picture, unsigned int seed)
{
    grow_picture(out, climate, 32 + (picture & 7), seed);
}
