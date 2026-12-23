#include "overworld.h"

void ow_init(Overworld *ow, int16_t tx, int16_t ty) {
    ow->tx = tx; ow->ty = ty;
    ow->dir = DIR_DOWN;
    ow->moving = false;
    ow->progress = 0;
    ow->dx = ow->dy = 0;
    ow->stepped_on_grass = false;
    ow->cam_x = ow->cam_y = 0;
}

int16_t ow_player_px(const Overworld *ow) {
    int16_t base = (int16_t)(ow->tx * TILE_SIZE);
    if (ow->moving) base = (int16_t)(base + ow->dx * (int16_t)ow->progress);
    return base;
}

int16_t ow_player_py(const Overworld *ow) {
    int16_t base = (int16_t)(ow->ty * TILE_SIZE);
    if (ow->moving) base = (int16_t)(base + ow->dy * (int16_t)ow->progress);
    return base;
}

/* The camera centres on the player, then clamps so the view never runs off
 * the map. Clamping matters for more than looks: gfx_Tilemap reads from the
 * offset we hand it, so an unclamped camera would read past the tile array. */
static void camera_follow(Overworld *ow) {
    int32_t map_w = (int32_t)ow->map.width  * TILE_SIZE;
    int32_t map_h = (int32_t)ow->map.height * TILE_SIZE;

    int32_t cx = (int32_t)ow_player_px(ow) + TILE_SIZE / 2 - SCREEN_W / 2;
    int32_t cy = (int32_t)ow_player_py(ow) + TILE_SIZE / 2 - SCREEN_H / 2;

    /* A map smaller than the screen pins to 0 rather than going negative. */
    int32_t max_x = map_w > SCREEN_W ? map_w - SCREEN_W : 0;
    int32_t max_y = map_h > SCREEN_H ? map_h - SCREEN_H : 0;

    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx > max_x) cx = max_x;
    if (cy > max_y) cy = max_y;

    ow->cam_x = (int16_t)cx;
    ow->cam_y = (int16_t)cy;
}

static void begin_step(Overworld *ow, int8_t dx, int8_t dy, int8_t dir) {
    ow->dir = dir;

    /* Turning in place is free and does not advance a step, which is what
     * makes the games feel responsive when you tap a direction. */
    if (map_is_solid(&ow->map, ow->tx + dx, ow->ty + dy)) return;

    ow->dx = dx; ow->dy = dy;
    ow->moving = true;
    ow->progress = 0;
}

static void advance_step(Overworld *ow) {
    ow->progress = (uint8_t)(ow->progress + STEP_PIXELS);
    if (ow->progress < TILE_SIZE) return;

    /* Commit the step onto the new tile. */
    ow->tx = (int16_t)(ow->tx + ow->dx);
    ow->ty = (int16_t)(ow->ty + ow->dy);
    ow->moving = false;
    ow->progress = 0;
    ow->dx = ow->dy = 0;

    if (map_has_encounter(&ow->map, ow->tx, ow->ty))
        ow->stepped_on_grass = true;
}

void ow_update(Overworld *ow, uint8_t held) {
    ow->stepped_on_grass = false;

    if (ow->moving) advance_step(ow);

    /* Input is only sampled between steps, so movement stays grid-aligned.
     * Directions are checked in a fixed order so that holding two at once is
     * deterministic rather than frame-dependent.
     *
     * This runs *after* the advance above, and the new step is advanced in the
     * same frame. Both matter: without it there is a dead frame before the
     * sprite starts moving, and another every time one step ends and the next
     * begins, which reads as a stutter while walking. */
    if (!ow->moving) {
        if      (held & OW_IN_UP)    begin_step(ow,  0, -1, DIR_UP);
        else if (held & OW_IN_DOWN)  begin_step(ow,  0,  1, DIR_DOWN);
        else if (held & OW_IN_LEFT)  begin_step(ow, -1,  0, DIR_LEFT);
        else if (held & OW_IN_RIGHT) begin_step(ow,  1,  0, DIR_RIGHT);

        if (ow->moving) advance_step(ow);
    }

    camera_follow(ow);
}

void ow_view_tiles(const Overworld *ow, uint8_t *draw_w, uint8_t *draw_h) {
    uint8_t tile_x = (uint8_t)(ow->cam_x / TILE_SIZE);
    uint8_t tile_y = (uint8_t)(ow->cam_y / TILE_SIZE);

    /* One extra row and column so a partially scrolled edge is still covered,
     * but never more than the map has left from here. */
    uint8_t avail_w = (uint8_t)(ow->map.width  - tile_x);
    uint8_t avail_h = (uint8_t)(ow->map.height - tile_y);

    uint8_t want_w = VIEW_TILES_W + 1;
    uint8_t want_h = VIEW_TILES_H + 1;

    *draw_w = want_w < avail_w ? want_w : avail_w;
    *draw_h = want_h < avail_h ? want_h : avail_h;
}

bool ow_facing_warp(const Overworld *ow, Warp *out) {
    int dx = 0, dy = 0;
    switch (ow->dir) {
    case DIR_UP:    dy = -1; break;
    case DIR_DOWN:  dy =  1; break;
    case DIR_LEFT:  dx = -1; break;
    case DIR_RIGHT: dx =  1; break;
    default: break;
    }
    return map_warp_at(&ow->map, ow->tx + dx, ow->ty + dy, out);
}
