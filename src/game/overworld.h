/* Overworld movement and camera.
 *
 * Also CE-free, so the movement rules are host-testable. Rendering lives in
 * src/plat/render.c; this module only decides where things are.
 *
 * Movement is grid-locked with pixel interpolation, as in the real games: the
 * player occupies one tile, a step is committed up front, and the sprite then
 * slides over TILE_SIZE/STEP_PIXELS frames. That keeps collision reasoning on
 * whole tiles while still looking smooth. */
#ifndef GAME_OVERWORLD_H
#define GAME_OVERWORLD_H

#include "map.h"

#define STEP_PIXELS   2     /* per frame; 16/2 = 8 frames per tile */
#define SCREEN_W      320
#define SCREEN_H      240
#define VIEW_TILES_W  (SCREEN_W / TILE_SIZE)   /* 20 */
#define VIEW_TILES_H  (SCREEN_H / TILE_SIZE)   /* 15 */

typedef enum { DIR_DOWN = 0, DIR_UP, DIR_LEFT, DIR_RIGHT } Facing;

typedef struct {
    MapView map;
    int16_t tx, ty;         /* tile the player occupies (or is leaving) */
    int8_t  dir;            /* Facing */
    bool    moving;
    uint8_t progress;       /* 0..TILE_SIZE through the current step */
    int8_t  dx, dy;         /* step direction while moving */
    int16_t cam_x, cam_y;   /* top-left of the view, in pixels */
    bool    stepped_on_grass; /* set for one frame when a step completes on
                               * an encounter tile; the caller rolls for it */
} Overworld;

void ow_init(Overworld *ow, int16_t tx, int16_t ty);

/* Pixel position of the player sprite, accounting for a step in progress. */
int16_t ow_player_px(const Overworld *ow);
int16_t ow_player_py(const Overworld *ow);

/* `held` is a bitmask of OW_IN_* for this frame. Advances one frame of
 * movement and recomputes the camera. */
#define OW_IN_UP    0x01
#define OW_IN_DOWN  0x02
#define OW_IN_LEFT  0x04
#define OW_IN_RIGHT 0x08
void ow_update(Overworld *ow, uint8_t held);

/* True when the tile the player faces holds a warp. */
bool ow_facing_warp(const Overworld *ow, Warp *out);

/* How many tile columns/rows the renderer should draw from the current camera.
 *
 * This is not simply "one more than fits on screen". graphx does no bounds
 * checking: it reads draw_width * draw_height entries starting at the camera's
 * tile offset, so asking for a row that the map does not have reads straight
 * past the end of the tile array. The count is therefore clamped to what
 * actually remains from the camera position, while still always covering the
 * screen. Lives here, rather than in the renderer, so it can be tested. */
void ow_view_tiles(const Overworld *ow, uint8_t *draw_w, uint8_t *draw_h);

#endif
