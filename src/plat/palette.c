#include "palette.h"
#include <graphx.h>

uint24_t palette_build(uint16_t *out) {
    out[PAL_TRANSPARENT] = gfx_RGBTo1555(255,   0, 255);  /* never drawn */
    out[PAL_BLACK]       = gfx_RGBTo1555(  0,   0,   0);
    out[PAL_WHITE]       = gfx_RGBTo1555(255, 255, 255);

    out[PAL_GRASS_LT]    = gfx_RGBTo1555(120, 200, 112);
    out[PAL_GRASS_DK]    = gfx_RGBTo1555( 88, 168,  88);
    out[PAL_GRASS_TALL]  = gfx_RGBTo1555( 48, 128,  64);

    out[PAL_PATH_LT]     = gfx_RGBTo1555(224, 200, 152);
    out[PAL_PATH_DK]     = gfx_RGBTo1555(192, 160, 112);

    out[PAL_TREE_LT]     = gfx_RGBTo1555( 72, 152,  72);
    out[PAL_TREE_DK]     = gfx_RGBTo1555( 32,  88,  48);
    out[PAL_TRUNK]       = gfx_RGBTo1555(112,  72,  40);

    out[PAL_WALL_LT]     = gfx_RGBTo1555(232, 224, 200);
    out[PAL_WALL_DK]     = gfx_RGBTo1555(176, 168, 152);
    out[PAL_ROOF]        = gfx_RGBTo1555(200,  72,  64);
    out[PAL_DOOR]        = gfx_RGBTo1555(120,  72,  40);

    out[PAL_WATER_LT]    = gfx_RGBTo1555(104, 176, 232);
    out[PAL_WATER_DK]    = gfx_RGBTo1555( 56, 120, 200);

    out[PAL_FLOWER]      = gfx_RGBTo1555(248, 216,  96);
    out[PAL_SIGN]        = gfx_RGBTo1555(160, 112,  56);

    out[PAL_SKIN]        = gfx_RGBTo1555(248, 208, 168);
    out[PAL_SHIRT]       = gfx_RGBTo1555( 56,  96, 200);
    out[PAL_HAIR]        = gfx_RGBTo1555( 64,  48,  40);

    out[PAL_UI_BG]       = gfx_RGBTo1555(248, 248, 248);
    out[PAL_UI_BORDER]   = gfx_RGBTo1555( 64,  64,  80);

    return PAL_COUNT;
}
