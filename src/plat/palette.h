/* The 8bpp palette. Index 0 is reserved as the transparent colour, which is
 * what graphx assumes by default for gfx_TransparentSprite. */
#ifndef PLAT_PALETTE_H
#define PLAT_PALETTE_H

#include <stdint.h>

typedef enum {
    PAL_TRANSPARENT = 0,
    PAL_BLACK,
    PAL_WHITE,
    PAL_GRASS_LT,
    PAL_GRASS_DK,
    PAL_GRASS_TALL,
    PAL_PATH_LT,
    PAL_PATH_DK,
    PAL_TREE_LT,
    PAL_TREE_DK,
    PAL_TRUNK,
    PAL_WALL_LT,
    PAL_WALL_DK,
    PAL_ROOF,
    PAL_DOOR,
    PAL_WATER_LT,
    PAL_WATER_DK,
    PAL_FLOWER,
    PAL_SIGN,
    PAL_SKIN,
    PAL_SHIRT,
    PAL_HAIR,
    PAL_UI_BG,
    PAL_UI_BORDER,
    PAL_COUNT
} PaletteIndex;

/* Fills `out` with PAL_COUNT entries in RGB1555 and returns the count. */
uint24_t palette_build(uint16_t *out);

#endif
