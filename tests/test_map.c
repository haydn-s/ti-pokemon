/* Host tests for map parsing, collision and overworld movement.
 *
 * These modules carry no CE dependency precisely so they can be tested here:
 * movement and collision bugs are tedious to chase in an emulator and trivial
 * to pin down with assertions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "map.h"
#include "overworld.h"

static int g_fail = 0, g_pass = 0;

#define CHECK_EQ(actual, expect, what)                                        \
    do {                                                                      \
        long long a_ = (long long)(actual), e_ = (long long)(expect);          \
        if (a_ != e_) {                                                       \
            printf("  FAIL %-46s got %lld, want %lld\n", (what), a_, e_);      \
            ++g_fail;                                                         \
        } else ++g_pass;                                                      \
    } while (0)

#define CHECK_TRUE(cond, what)                                                \
    do {                                                                      \
        if (!(cond)) { printf("  FAIL %-46s (false)\n", (what)); ++g_fail; }    \
        else ++g_pass;                                                        \
    } while (0)

static void section(const char *name) { printf("\n%s\n", name); }

/* A 5x5 walled room with tall grass at (2,2) and a door at (2,3):
 *     # # # # #
 *     # . . . #
 *     # . , . #
 *     # . D . #
 *     # # # # #
 * One warp sits on the door. */
#define ROOM_W 5
#define ROOM_H 5
static uint8_t g_room[MAP_HEADER_SIZE + ROOM_W * ROOM_H + WARP_STRIDE];

static void build_room(void) {
    memset(g_room, 0, sizeof g_room);
    g_room[0] = ROOM_W;
    g_room[1] = ROOM_H;
    g_room[2] = 0;
    g_room[3] = 1;      /* one warp */

    uint8_t *t = g_room + MAP_HEADER_SIZE;
    for (int y = 0; y < ROOM_H; ++y)
        for (int x = 0; x < ROOM_W; ++x) {
            bool edge = (x == 0 || y == 0 || x == ROOM_W - 1 || y == ROOM_H - 1);
            t[y * ROOM_W + x] = edge ? TILE_TREE : TILE_GRASS;
        }
    t[2 * ROOM_W + 2] = TILE_TALL_GRASS;
    t[3 * ROOM_W + 2] = TILE_DOOR;

    uint8_t *w = g_room + MAP_HEADER_SIZE + ROOM_W * ROOM_H;
    w[0] = 2; w[1] = 3; w[2] = 7; w[3] = 4; w[4] = 9;   /* -> map 7 at (4,9) */
}

/* ------------------------------------------------------------ parsing ---- */
static void test_map_open(void) {
    section("Map parsing");

    MapView m;
    build_room();

    CHECK_TRUE(map_open(&m, g_room, sizeof g_room), "valid blob opens");
    CHECK_EQ(m.width,  ROOM_W, "width parsed");
    CHECK_EQ(m.height, ROOM_H, "height parsed");
    CHECK_EQ(m.warp_count, 1,  "warp count parsed");

    /* Rejections. A truncated appvar must fail loudly rather than read past
     * the end of the blob. */
    CHECK_TRUE(!map_open(&m, NULL, 100),          "NULL blob rejected");
    CHECK_TRUE(!map_open(&m, g_room, 0),          "zero size rejected");
    CHECK_TRUE(!map_open(&m, g_room, MAP_HEADER_SIZE - 1),
                                                  "short header rejected");
    CHECK_TRUE(!map_open(&m, g_room, sizeof g_room - 1),
                                                  "truncated blob rejected");

    uint8_t bad[MAP_HEADER_SIZE + 4];
    memset(bad, 0, sizeof bad);
    CHECK_TRUE(!map_open(&m, bad, sizeof bad), "zero dimensions rejected");

    /* The real generated map should load and match the .map file. */
    FILE *fh = fopen("build/data/map_twinleaf.bin", "rb");
    if (!fh) {
        printf("  FAIL cannot open build/data/map_twinleaf.bin\n");
        ++g_fail;
    } else {
        fseek(fh, 0, SEEK_END);
        long n = ftell(fh);
        fseek(fh, 0, SEEK_SET);
        uint8_t *buf = malloc((size_t)n);
        if (buf && fread(buf, 1, (size_t)n, fh) == (size_t)n) {
            MapView tw;
            CHECK_TRUE(map_open(&tw, buf, (uint32_t)n), "twinleaf.bin opens");
            CHECK_EQ(tw.width,  32, "twinleaf is 32 wide");
            CHECK_EQ(tw.height, 16, "twinleaf is 16 tall");
            CHECK_EQ(tw.warp_count, 2, "twinleaf has 2 warps");
            /* The border is drawn as trees in the .map file. */
            CHECK_EQ(map_tile(&tw, 0, 0), TILE_TREE, "twinleaf corner is tree");
            CHECK_TRUE(map_is_solid(&tw, 0, 0), "twinleaf border is solid");

            Warp w;
            CHECK_TRUE(map_warp_at(&tw, 5, 3, &w), "twinleaf warp at (5,3)");
            CHECK_EQ(w.dest_map, 1, "warp destination map");
            CHECK_EQ(w.dest_x, 10,  "warp destination x");
        }
        free(buf);
        fclose(fh);
    }
}

/* ------------------------------------------------------- tile attrs ----- */
static void test_tiles(void) {
    section("Tile attributes");

    CHECK_EQ(tile_attr(TILE_GRASS),      0,            "grass is plain");
    CHECK_EQ(tile_attr(TILE_PATH),       0,            "path is plain");
    CHECK_EQ(tile_attr(TILE_TREE),       TA_SOLID,     "tree is solid");
    CHECK_EQ(tile_attr(TILE_WALL),       TA_SOLID,     "wall is solid");
    CHECK_EQ(tile_attr(TILE_SIGN),       TA_SOLID,     "sign is solid");
    CHECK_EQ(tile_attr(TILE_TALL_GRASS), TA_ENCOUNTER, "tall grass encounters");
    CHECK_EQ(tile_attr(TILE_DOOR),       TA_WARP,      "door warps");
    CHECK_EQ(tile_attr(TILE_WATER), TA_SOLID | TA_WATER, "water solid for now");

    /* An out-of-range tile id must read as solid, not index past the table. */
    CHECK_EQ(tile_attr(TILE_COUNT),  TA_SOLID, "unknown tile is solid");
    CHECK_EQ(tile_attr(200),         TA_SOLID, "garbage tile is solid");

    MapView m; build_room(); map_open(&m, g_room, sizeof g_room);

    /* Off-map reads are solid, which is what keeps the player inside. */
    CHECK_EQ(map_tile(&m, -1, 2), TILE_TREE, "negative x is tree");
    CHECK_EQ(map_tile(&m, 2, -1), TILE_TREE, "negative y is tree");
    CHECK_EQ(map_tile(&m, 99, 2), TILE_TREE, "x past edge is tree");
    CHECK_TRUE(map_is_solid(&m, -1, -1), "off-map is solid");

    CHECK_TRUE(map_has_encounter(&m, 2, 2),  "tall grass tile encounters");
    CHECK_TRUE(!map_has_encounter(&m, 1, 1), "plain grass does not");

    Warp w;
    CHECK_TRUE(map_warp_at(&m, 2, 3, &w), "warp found on door");
    CHECK_EQ(w.dest_map, 7, "warp dest map");
    CHECK_EQ(w.dest_x, 4,   "warp dest x");
    CHECK_EQ(w.dest_y, 9,   "warp dest y");
    CHECK_TRUE(!map_warp_at(&m, 1, 1, &w), "no warp on plain grass");
}

/* -------------------------------------------------------- movement ------ */
static void test_movement(void) {
    section("Overworld movement");

    Overworld ow;
    build_room();
    ow_init(&ow, 2, 1);
    CHECK_TRUE(map_open(&ow.map, g_room, sizeof g_room), "room map opens");

    CHECK_EQ(ow.tx, 2, "starts at x 2");
    CHECK_EQ(ow.ty, 1, "starts at y 1");
    CHECK_EQ(ow.dir, DIR_DOWN, "starts facing down");
    CHECK_TRUE(!ow.moving, "starts still");

    /* Walking into the wall above turns the player without moving. */
    ow_update(&ow, OW_IN_UP);
    CHECK_EQ(ow.dir, DIR_UP, "turns to face the wall");
    CHECK_EQ(ow.ty, 1,       "does not enter the wall");
    CHECK_TRUE(!ow.moving,   "blocked step does not start");

    /* A step takes TILE_SIZE/STEP_PIXELS frames and only commits at the end. */
    ow_update(&ow, OW_IN_DOWN);
    CHECK_EQ(ow.dir, DIR_DOWN, "faces down");
    CHECK_TRUE(ow.moving,      "step begins");
    CHECK_EQ(ow.ty, 1,         "tile not yet committed");

    int frames = 1;
    while (ow.moving && frames < 100) { ow_update(&ow, 0); ++frames; }
    CHECK_EQ(frames, TILE_SIZE / STEP_PIXELS, "step takes 8 frames");
    CHECK_EQ(ow.ty, 2, "tile committed after the step");

    /* Landing on tall grass raises the flag for exactly one frame. */
    CHECK_TRUE(ow.stepped_on_grass, "grass flag set on arrival");
    ow_update(&ow, 0);
    CHECK_TRUE(!ow.stepped_on_grass, "grass flag clears next frame");

    /* Input is ignored mid-step, so movement stays grid-aligned. */
    ow_update(&ow, OW_IN_LEFT);
    CHECK_TRUE(ow.moving, "left step begins");
    int16_t tx_before = ow.tx;
    ow_update(&ow, OW_IN_RIGHT);          /* should not reverse mid-step */
    CHECK_EQ(ow.dx, -1, "direction locked during a step");
    while (ow.moving) ow_update(&ow, 0);
    CHECK_EQ(ow.tx, tx_before - 1, "left step completes");

    /* Pixel position interpolates between tiles. */
    ow_init(&ow, 2, 1);
    map_open(&ow.map, g_room, sizeof g_room);
    CHECK_EQ(ow_player_px(&ow), 2 * TILE_SIZE, "px at rest");
    CHECK_EQ(ow_player_py(&ow), 1 * TILE_SIZE, "py at rest");
    ow_update(&ow, OW_IN_DOWN);
    CHECK_EQ(ow_player_py(&ow), 1 * TILE_SIZE + STEP_PIXELS, "py interpolates");
    CHECK_EQ(ow_player_px(&ow), 2 * TILE_SIZE, "px unchanged while moving down");

    /* Holding a direction walks continuously: 8 frames per tile with no dead
     * frame between steps. */
    ow_init(&ow, 1, 1);
    map_open(&ow.map, g_room, sizeof g_room);
    for (int f = 0; f < TILE_SIZE / STEP_PIXELS; ++f) ow_update(&ow, OW_IN_DOWN);
    CHECK_EQ(ow.ty, 2, "8 frames of held input walks one tile");
    for (int f = 0; f < TILE_SIZE / STEP_PIXELS; ++f) ow_update(&ow, OW_IN_DOWN);
    CHECK_EQ(ow.ty, 3, "the next tile takes 8 more, with no stall");

    /* Diagonal input resolves to a single axis, deterministically. */
    ow_init(&ow, 2, 2);
    map_open(&ow.map, g_room, sizeof g_room);
    ow_update(&ow, OW_IN_DOWN | OW_IN_LEFT);
    CHECK_TRUE(ow.dx == 0 || ow.dy == 0, "never moves diagonally");

    /* Facing a warp is detected only when actually facing it. */
    ow_init(&ow, 2, 2);
    map_open(&ow.map, g_room, sizeof g_room);
    Warp w;
    ow.dir = DIR_DOWN;
    CHECK_TRUE(ow_facing_warp(&ow, &w), "facing the door finds the warp");
    CHECK_EQ(w.dest_map, 7, "warp read correctly");
    ow.dir = DIR_UP;
    CHECK_TRUE(!ow_facing_warp(&ow, &w), "facing away finds nothing");
}

/* ---------------------------------------------------------- camera ------ */
static void test_camera(void) {
    section("Camera");

    /* A map smaller than the screen must pin the camera at the origin rather
     * than going negative -- gfx_Tilemap would read before the tile array. */
    Overworld ow;
    build_room();
    ow_init(&ow, 2, 2);
    map_open(&ow.map, g_room, sizeof g_room);
    ow_update(&ow, 0);
    CHECK_EQ(ow.cam_x, 0, "small map pins camera x to 0");
    CHECK_EQ(ow.cam_y, 0, "small map pins camera y to 0");

    /* A large map: centred in the middle, clamped at the edges. */
    const int W = 60, H = 40;
    uint8_t *big = calloc(1, MAP_HEADER_SIZE + (size_t)W * H);
    big[0] = W; big[1] = H; big[3] = 0;
    for (int i = 0; i < W * H; ++i) big[MAP_HEADER_SIZE + i] = TILE_GRASS;

    Overworld b;
    ow_init(&b, 30, 20);
    CHECK_TRUE(map_open(&b.map, big, MAP_HEADER_SIZE + (uint32_t)W * H),
               "large map opens");

    ow_update(&b, 0);
    CHECK_EQ(b.cam_x, 30 * TILE_SIZE + TILE_SIZE / 2 - SCREEN_W / 2,
             "camera centres on player x");
    CHECK_EQ(b.cam_y, 20 * TILE_SIZE + TILE_SIZE / 2 - SCREEN_H / 2,
             "camera centres on player y");

    /* Top-left corner clamps to 0. */
    ow_init(&b, 0, 0);
    map_open(&b.map, big, MAP_HEADER_SIZE + (uint32_t)W * H);
    ow_update(&b, 0);
    CHECK_EQ(b.cam_x, 0, "camera clamps at left edge");
    CHECK_EQ(b.cam_y, 0, "camera clamps at top edge");

    /* Bottom-right clamps so the view stays inside the map. */
    ow_init(&b, W - 1, H - 1);
    map_open(&b.map, big, MAP_HEADER_SIZE + (uint32_t)W * H);
    ow_update(&b, 0);
    CHECK_EQ(b.cam_x, W * TILE_SIZE - SCREEN_W, "camera clamps at right edge");
    CHECK_EQ(b.cam_y, H * TILE_SIZE - SCREEN_H, "camera clamps at bottom edge");

    /* The draw window must never reach past the end of the tile array, and
     * must still cover the whole screen. Both halves matter: too large reads
     * out of bounds, too small leaves a strip of stale pixels at the edge. */
    int oob = 0, gap = 0;
    for (int ty = 0; ty < H; ++ty)
        for (int tx = 0; tx < W; ++tx) {
            ow_init(&b, (int16_t)tx, (int16_t)ty);
            map_open(&b.map, big, MAP_HEADER_SIZE + (uint32_t)W * H);
            ow_update(&b, 0);

            uint8_t dw, dh;
            ow_view_tiles(&b, &dw, &dh);
            int off_x = b.cam_x / TILE_SIZE, off_y = b.cam_y / TILE_SIZE;

            if (off_x + dw > W || off_y + dh > H) ++oob;
            /* Pixels covered from the camera's tile origin must reach the far
             * edge of the screen. */
            if (off_x * TILE_SIZE + dw * TILE_SIZE < b.cam_x + SCREEN_W) ++gap;
            if (off_y * TILE_SIZE + dh * TILE_SIZE < b.cam_y + SCREEN_H) ++gap;
        }
    CHECK_EQ(oob, 0, "draw window never reads past the tile array");
    CHECK_EQ(gap, 0, "draw window always covers the screen");

    /* The same, on a map exactly as tall as the screen plus one tile -- the
     * case that first exposed the overrun. */
    {
        const int w2 = 32, h2 = 16;      /* 512x256 px, screen is 320x240 */
        uint8_t *m2 = calloc(1, MAP_HEADER_SIZE + (size_t)w2 * h2);
        m2[0] = w2; m2[1] = h2;
        Overworld c;
        int bad2 = 0;
        for (int ty = 0; ty < h2; ++ty)
            for (int tx = 0; tx < w2; ++tx) {
                ow_init(&c, (int16_t)tx, (int16_t)ty);
                map_open(&c.map, m2, MAP_HEADER_SIZE + (uint32_t)w2 * h2);
                ow_update(&c, 0);
                uint8_t dw, dh;
                ow_view_tiles(&c, &dw, &dh);
                if (c.cam_x / TILE_SIZE + dw > w2) ++bad2;
                if (c.cam_y / TILE_SIZE + dh > h2) ++bad2;
            }
        CHECK_EQ(bad2, 0, "no overrun on a 32x16 map");
        free(m2);
    }

    /* The camera must never let the tilemap read past the tile array. */
    int bad = 0;
    for (int ty = 0; ty < H; ++ty)
        for (int tx = 0; tx < W; ++tx) {
            ow_init(&b, (int16_t)tx, (int16_t)ty);
            map_open(&b.map, big, MAP_HEADER_SIZE + (uint32_t)W * H);
            ow_update(&b, 0);
            if (b.cam_x < 0 || b.cam_y < 0) ++bad;
            if (b.cam_x > W * TILE_SIZE - SCREEN_W) ++bad;
            if (b.cam_y > H * TILE_SIZE - SCREEN_H) ++bad;
        }
    CHECK_EQ(bad, 0, "camera stays in bounds from every tile");

    free(big);
}

int main(void) {
    printf("ti-pokemon map & overworld tests\n================================");
    test_map_open();
    test_tiles();
    test_movement();
    test_camera();
    printf("\n================================\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
