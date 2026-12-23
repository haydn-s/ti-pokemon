/* Minimal graphx stub for the host syntax check. Signatures follow the
 * published toolchain docs; it draws nothing. */
#ifndef STUB_GRAPHX_H
#define STUB_GRAPHX_H

#include <stdint.h>

typedef struct { uint8_t width, height; uint8_t data[]; } gfx_sprite_t;

typedef enum {
    gfx_tile_no_pow2 = 0, gfx_tile_2_pixel, gfx_tile_4_pixel,
    gfx_tile_8_pixel, gfx_tile_16_pixel, gfx_tile_32_pixel,
    gfx_tile_64_pixel, gfx_tile_128_pixel
} gfx_tilemap_type_t;

typedef struct {
    uint8_t *map;
    gfx_sprite_t **tiles;
    uint8_t tile_height, tile_width;
    uint8_t draw_height, draw_width;
    uint8_t type_width, type_height;
    uint8_t height, width;
    uint8_t y_loc;
    uint24_t x_loc;
} gfx_tilemap_t;

#define gfx_RGBTo1555(r, g, b) \
    ((uint16_t)(((uint16_t)((r) >> 3) << 10) | ((uint16_t)((g) >> 3) << 5) | ((b) >> 3)))

void gfx_Begin(void);
void gfx_End(void);
void gfx_SetPalette(const void *palette, uint24_t size, uint8_t offset);
void gfx_SetTransparentColor(uint8_t index);
void gfx_SetTextTransparentColor(uint8_t index);
void gfx_SetTextBGColor(uint8_t index);
void gfx_SetTextFGColor(uint8_t index);
void gfx_SetColor(uint8_t index);
void gfx_SetDrawBuffer(void);
void gfx_SwapDraw(void);
void gfx_FillScreen(uint8_t index);
void gfx_FillRectangle(int x, int y, int width, int height);
void gfx_SetTextScale(uint8_t width_scale, uint8_t height_scale);
void gfx_PrintStringXY(const char *string, int x, int y);
void gfx_Tilemap(const gfx_tilemap_t *tilemap, uint24_t x_offset, uint24_t y_offset);
void gfx_TransparentSprite(const gfx_sprite_t *sprite, int x, int y);

#endif
