/* A host implementation of the graphx calls src/plat/render.c uses.
 *
 * The point is to see a real frame. It verifies our tile generation, palette,
 * tilemap field setup, camera arithmetic and sprite placement -- everything
 * that is *our* logic. It does NOT verify graphx itself: these functions
 * follow the documented semantics, and if the real library differs, only
 * running on-device will show it.
 *
 * gfx_Tilemap is the one worth reading carefully, since it is reimplemented
 * here from the documented contract: draw_width x draw_height tiles starting
 * at (x_offset, y_offset) pixels into the map, placed at (x_loc, y_loc). */
#include <graphx.h>
#include "gfx_host.h"

#include <stdio.h>
#include <string.h>

uint8_t  host_fb[HOST_W * HOST_H];
uint16_t host_pal[256];

static uint8_t s_color       = 0;
static uint8_t s_transparent = 0;
static uint8_t s_text_fg     = 0;

static void put(int x, int y, uint8_t c) {
    if (x < 0 || y < 0 || x >= HOST_W || y >= HOST_H) return;
    host_fb[y * HOST_W + x] = c;
}

void gfx_Begin(void) { memset(host_fb, 0, sizeof host_fb); }
void gfx_End(void)   { }

void gfx_SetPalette(const void *palette, uint24_t size, uint8_t offset) {
    const uint16_t *p = (const uint16_t *)palette;
    uint24_t n = size / 2;
    for (uint24_t i = 0; i < n && (offset + i) < 256; ++i)
        host_pal[offset + i] = p[i];
}

void gfx_SetTransparentColor(uint8_t index)     { s_transparent = index; }
void gfx_SetTextTransparentColor(uint8_t index) { (void)index; }
void gfx_SetTextBGColor(uint8_t index)          { (void)index; }
void gfx_SetTextFGColor(uint8_t index)          { s_text_fg = index; }
void gfx_SetColor(uint8_t index)                { s_color = index; }
void gfx_SetDrawBuffer(void)                    { }
void gfx_SwapDraw(void)                         { }
void gfx_SetTextScale(uint8_t w, uint8_t h)     { (void)w; (void)h; }

void gfx_FillScreen(uint8_t index) {
    memset(host_fb, index, sizeof host_fb);
}

void gfx_FillRectangle(int x, int y, int width, int height) {
    for (int j = 0; j < height; ++j)
        for (int i = 0; i < width; ++i) put(x + i, y + j, s_color);
}

/* Text is drawn as a solid bar per character: we are checking layout and
 * extents here, not glyph rendering. */
void gfx_PrintStringXY(const char *string, int x, int y) {
    int cx = x;
    for (const char *p = string; *p; ++p, cx += 8) {
        if (*p == ' ') continue;
        for (int j = 0; j < 7; ++j)
            for (int i = 0; i < 6; ++i) put(cx + i, y + j, s_text_fg);
    }
}

void gfx_TransparentSprite(const gfx_sprite_t *sprite, int x, int y) {
    for (int j = 0; j < sprite->height; ++j)
        for (int i = 0; i < sprite->width; ++i) {
            uint8_t c = sprite->data[j * sprite->width + i];
            if (c != s_transparent) put(x + i, y + j, c);
        }
}

void gfx_Tilemap(const gfx_tilemap_t *t, uint24_t x_offset, uint24_t y_offset) {
    const int tw = t->tile_width, th = t->tile_height;

    /* Which tile the offset lands in, and how far into it. */
    const int first_tx = (int)(x_offset / (uint24_t)tw);
    const int first_ty = (int)(y_offset / (uint24_t)th);
    const int skew_x   = (int)(x_offset % (uint24_t)tw);
    const int skew_y   = (int)(y_offset % (uint24_t)th);

    for (int row = 0; row < t->draw_height; ++row) {
        for (int col = 0; col < t->draw_width; ++col) {
            int map_x = first_tx + col;
            int map_y = first_ty + row;

            /* The real library does no bounds check here -- that is exactly
             * the overrun ow_view_tiles() exists to prevent. We assert
             * instead of reading past the array, so a regression is loud. */
            if (map_x < 0 || map_y < 0 || map_x >= t->width || map_y >= t->height) {
                fprintf(stderr,
                        "gfx_Tilemap: OUT OF BOUNDS tile (%d,%d) on a %dx%d map "
                        "-- draw window overruns\n",
                        map_x, map_y, t->width, t->height);
                continue;
            }

            uint8_t idx = t->map[map_y * t->width + map_x];
            const gfx_sprite_t *spr = t->tiles[idx];

            int sx = (int)t->x_loc + col * tw - skew_x;
            int sy = (int)t->y_loc + row * th - skew_y;

            for (int j = 0; j < th; ++j)
                for (int i = 0; i < tw; ++i)
                    put(sx + i, sy + j, spr->data[j * spr->width + i]);
        }
    }
}

/* ---- Export ----------------------------------------------------------- */

int host_write_ppm(const char *path) {
    FILE *fh = fopen(path, "wb");
    if (!fh) return -1;
    fprintf(fh, "P6\n%d %d\n255\n", HOST_W, HOST_H);
    for (int i = 0; i < HOST_W * HOST_H; ++i) {
        uint16_t c = host_pal[host_fb[i]];
        /* RGB1555 as graphx packs it: 5 bits each, red in the high bits. */
        uint8_t r = (uint8_t)(((c >> 10) & 0x1F) << 3);
        uint8_t g = (uint8_t)(((c >> 5)  & 0x1F) << 3);
        uint8_t b = (uint8_t)(( c        & 0x1F) << 3);
        fputc(r, fh); fputc(g, fh); fputc(b, fh);
    }
    fclose(fh);
    return 0;
}
