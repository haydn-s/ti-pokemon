#include "render.h"
#include "palette.h"

#include <graphx.h>
#include <string.h>

/* Static backing for the procedural sprites. A gfx_sprite_t is two size bytes
 * followed by the pixel data, so this is laid out to be cast directly. */
#define SPRITE_BYTES (2 + TILE_SIZE * TILE_SIZE)

static uint8_t s_tile_mem[TILE_COUNT][SPRITE_BYTES];
static uint8_t s_player_mem[4][SPRITE_BYTES];
static gfx_sprite_t *s_tiles[TILE_COUNT];
static gfx_sprite_t *s_player[4];
static gfx_tilemap_t s_tilemap;

static gfx_sprite_t *as_sprite(uint8_t *mem) {
    gfx_sprite_t *s = (gfx_sprite_t *)mem;
    s->width  = TILE_SIZE;
    s->height = TILE_SIZE;
    return s;
}

static void px(gfx_sprite_t *s, int x, int y, uint8_t c) {
    if (x < 0 || y < 0 || x >= TILE_SIZE || y >= TILE_SIZE) return;
    s->data[y * TILE_SIZE + x] = c;
}

static void fill(gfx_sprite_t *s, uint8_t c) {
    memset(s->data, c, TILE_SIZE * TILE_SIZE);
}

/* ---- Procedural tiles -------------------------------------------------- *
 * Simple, readable patterns: enough to tell the tiles apart on a 320x240
 * screen and to confirm the tilemap and camera are correct. */

/* Scattered tufts rather than a formula. A linear expression like
 * (x*5 + y*3) & 7 is cheap but every grass tile is identical, so the pattern
 * lines up tile to tile and paints continuous diagonal stripes across the
 * whole screen. Fixed irregular positions break that up. */
static const uint8_t k_grass_tufts[][2] = {
    {2, 3}, {9, 1}, {13, 6}, {5, 8}, {1, 11}, {11, 12}, {7, 14}, {14, 10},
};

static void build_grass(gfx_sprite_t *s) {
    fill(s, PAL_GRASS_LT);
    for (unsigned i = 0; i < sizeof k_grass_tufts / sizeof k_grass_tufts[0]; ++i) {
        int tx = k_grass_tufts[i][0], ty = k_grass_tufts[i][1];
        px(s, tx,     ty,     PAL_GRASS_DK);
        px(s, tx - 1, ty + 1, PAL_GRASS_DK);
        px(s, tx + 1, ty + 1, PAL_GRASS_DK);
    }
}

/* Blades run the full tile height so vertically adjacent tiles join up
 * instead of showing a band across every tile boundary. */
static void build_tall_grass(gfx_sprite_t *s) {
    fill(s, PAL_GRASS_DK);
    static const uint8_t blade_x[] = { 1, 4, 6, 9, 12, 14 };
    for (unsigned i = 0; i < sizeof blade_x / sizeof blade_x[0]; ++i) {
        int bx = blade_x[i];
        int lean = (i & 1) ? 1 : -1;
        for (int y = 0; y < TILE_SIZE; ++y) {
            px(s, bx, y, PAL_GRASS_TALL);
            if ((y & 3) == 0) px(s, bx + lean, y, PAL_GRASS_TALL);
        }
    }
}

static void build_path(gfx_sprite_t *s) {
    fill(s, PAL_PATH_LT);
    for (int y = 0; y < TILE_SIZE; ++y)
        for (int x = 0; x < TILE_SIZE; ++x)
            if (((x * 7 + y * 11) & 15) == 0) px(s, x, y, PAL_PATH_DK);
}

static void build_flowers(gfx_sprite_t *s) {
    build_grass(s);
    px(s,  4,  5, PAL_FLOWER); px(s,  5,  4, PAL_FLOWER);
    px(s,  5,  6, PAL_FLOWER); px(s,  6,  5, PAL_FLOWER);
    px(s, 10, 11, PAL_FLOWER); px(s, 11, 10, PAL_FLOWER);
    px(s, 11, 12, PAL_FLOWER); px(s, 12, 11, PAL_FLOWER);
}

/* A full-tile canopy, not a lollipop.
 *
 * Drawing a round tree with a trunk leaves grass showing between neighbours,
 * so a solid border of them reads as a row of separate bushes with walkable
 * gaps -- which actively misrepresents the collision, since these tiles are
 * solid. Filling the tile and adding dappled highlights means a run of them
 * merges into one continuous treeline. */
static void build_tree(gfx_sprite_t *s) {
    fill(s, PAL_TREE_DK);
    static const uint8_t clump[][2] = {
        {3, 3}, {11, 4}, {6, 9}, {13, 11}, {1, 12},
    };
    for (unsigned i = 0; i < sizeof clump / sizeof clump[0]; ++i) {
        int cx = clump[i][0], cy = clump[i][1];
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
                if (dx * dx + dy * dy <= 5) px(s, cx + dx, cy + dy, PAL_TREE_LT);
    }
}

static void build_wall(gfx_sprite_t *s) {
    fill(s, PAL_WALL_LT);
    for (int y = 0; y < TILE_SIZE; y += 4)
        for (int x = 0; x < TILE_SIZE; ++x) px(s, x, y, PAL_WALL_DK);
    for (int y = 0; y < TILE_SIZE; ++y) {
        int off = ((y / 4) & 1) ? 0 : 8;
        px(s, off, y, PAL_WALL_DK);
    }
}

static void build_door(gfx_sprite_t *s) {
    fill(s, PAL_WALL_LT);
    for (int y = 2; y < TILE_SIZE; ++y)
        for (int x = 3; x < 13; ++x) px(s, x, y, PAL_DOOR);
    px(s, 11, 9, PAL_WHITE);
    px(s, 11, 8, PAL_WHITE);
}

static void build_water(gfx_sprite_t *s) {
    fill(s, PAL_WATER_DK);
    for (int y = 0; y < TILE_SIZE; ++y)
        if (((y / 2) & 1) == 0)
            for (int x = 0; x < TILE_SIZE; ++x)
                if (((x + y) & 7) < 4) px(s, x, y, PAL_WATER_LT);
}

static void build_sign(gfx_sprite_t *s) {
    fill(s, PAL_GRASS_LT);
    for (int y = 9; y < TILE_SIZE; ++y) { px(s, 7, y, PAL_TRUNK); px(s, 8, y, PAL_TRUNK); }
    for (int y = 3; y < 10; ++y)
        for (int x = 2; x < 14; ++x)
            px(s, x, y, (y == 3 || y == 9 || x == 2 || x == 13) ? PAL_TRUNK : PAL_SIGN);
}

static void build_ledge(gfx_sprite_t *s) {
    build_path(s);
    for (int x = 0; x < TILE_SIZE; ++x) {
        px(s, x, 12, PAL_PATH_DK);
        px(s, x, 13, PAL_TRUNK);
        px(s, x, 14, PAL_TRUNK);
    }
}

/* ---- Procedural player ------------------------------------------------- */

static void build_player(gfx_sprite_t *s, int dir) {
    fill(s, PAL_TRANSPARENT);

    /* Hat and hair. */
    for (int x = 4; x < 12; ++x) { px(s, x, 2, PAL_SHIRT); px(s, x, 3, PAL_SHIRT); }
    for (int x = 3; x < 13; ++x) px(s, x, 4, PAL_SHIRT);

    /* Face. */
    for (int y = 5; y < 9; ++y)
        for (int x = 5; x < 11; ++x) px(s, x, y, PAL_SKIN);

    /* Eyes, placed to read as a facing direction. Facing up shows the back of
     * the head instead. */
    if (dir == DIR_DOWN)       { px(s, 6, 6, PAL_BLACK); px(s, 9, 6, PAL_BLACK); }
    else if (dir == DIR_LEFT)  { px(s, 6, 6, PAL_BLACK); }
    else if (dir == DIR_RIGHT) { px(s, 9, 6, PAL_BLACK); }
    else for (int y = 5; y < 9; ++y)
             for (int x = 5; x < 11; ++x) px(s, x, y, PAL_HAIR);

    /* Body and legs. */
    for (int y = 9; y < 13; ++y)
        for (int x = 4; x < 12; ++x) px(s, x, y, PAL_SHIRT);
    for (int y = 13; y < 16; ++y) {
        for (int x = 5; x < 7; ++x)  px(s, x, y, PAL_HAIR);
        for (int x = 9; x < 11; ++x) px(s, x, y, PAL_HAIR);
    }
}

/* ---- Public ----------------------------------------------------------- */

void render_init(void) {
    uint16_t pal[PAL_COUNT];
    uint24_t n = palette_build(pal);

    gfx_Begin();
    gfx_SetPalette(pal, n * 2, 0);
    gfx_SetTransparentColor(PAL_TRANSPARENT);
    gfx_SetTextTransparentColor(PAL_TRANSPARENT);
    gfx_SetTextBGColor(PAL_TRANSPARENT);
    gfx_SetTextFGColor(PAL_BLACK);

    /* Draw into the back buffer; VRAM holds both, so this costs no user RAM. */
    gfx_SetDrawBuffer();

    for (int i = 0; i < TILE_COUNT; ++i) s_tiles[i] = as_sprite(s_tile_mem[i]);
    build_grass(s_tiles[TILE_GRASS]);
    build_tall_grass(s_tiles[TILE_TALL_GRASS]);
    build_path(s_tiles[TILE_PATH]);
    build_flowers(s_tiles[TILE_FLOWERS]);
    build_tree(s_tiles[TILE_TREE]);
    build_wall(s_tiles[TILE_WALL]);
    build_door(s_tiles[TILE_DOOR]);
    build_water(s_tiles[TILE_WATER]);
    build_sign(s_tiles[TILE_SIGN]);
    build_ledge(s_tiles[TILE_LEDGE]);

    for (int d = 0; d < 4; ++d) {
        s_player[d] = as_sprite(s_player_mem[d]);
        build_player(s_player[d], d);
    }
}

void render_end(void) { gfx_End(); }

void render_overworld(const Overworld *ow) {
    s_tilemap.map         = (uint8_t *)ow->map.tiles;
    s_tilemap.tiles       = s_tiles;
    s_tilemap.tile_width  = TILE_SIZE;
    s_tilemap.tile_height = TILE_SIZE;
    /* Clamped to what the map has left from the camera -- graphx reads
     * draw_width * draw_height tiles with no bounds check of its own. */
    uint8_t draw_w, draw_h;
    ow_view_tiles(ow, &draw_w, &draw_h);
    s_tilemap.draw_width  = draw_w;
    s_tilemap.draw_height = draw_h;
    /* Both dimensions are 16, so the documented ambiguity about which of
     * type_width/type_height means which does not bite us here. */
    s_tilemap.type_width  = gfx_tile_16_pixel;
    s_tilemap.type_height = gfx_tile_16_pixel;
    s_tilemap.width       = ow->map.width;
    s_tilemap.height      = ow->map.height;
    s_tilemap.x_loc       = 0;
    s_tilemap.y_loc       = 0;

    /* Both offsets are uint24_t. Casting y to uint8_t here would silently wrap
     * vertical scrolling on any map taller than 256 pixels (16 tiles). */
    gfx_Tilemap(&s_tilemap, (uint24_t)ow->cam_x, (uint24_t)ow->cam_y);

    gfx_TransparentSprite(s_player[ow->dir],
                          ow_player_px(ow) - ow->cam_x,
                          ow_player_py(ow) - ow->cam_y);

    gfx_SwapDraw();
}

void render_message(const char *line1, const char *line2) {
    const int x = 8, y = 240 - 56, w = 320 - 16, h = 48;

    gfx_SetColor(PAL_UI_BORDER);
    gfx_FillRectangle(x, y, w, h);
    gfx_SetColor(PAL_UI_BG);
    gfx_FillRectangle(x + 3, y + 3, w - 6, h - 6);

    gfx_SetTextFGColor(PAL_BLACK);
    if (line1) gfx_PrintStringXY(line1, x + 10, y + 12);
    if (line2) gfx_PrintStringXY(line2, x + 10, y + 28);

    gfx_SwapDraw();
}
