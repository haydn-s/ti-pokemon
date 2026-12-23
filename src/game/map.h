/* Map access.
 *
 * Deliberately free of CE headers: this is pointer arithmetic over a packed
 * blob, so it compiles and tests on the host. On the calculator the blob
 * pointer comes straight from an archived appvar in flash and is never copied
 * into RAM.
 *
 * Blob layout (see tools/gen_data.py, which must agree):
 *   0  uint8  width         in tiles
 *   1  uint8  height        in tiles
 *   2  uint8  tileset
 *   3  uint8  warp_count
 *   4  uint8  reserved[4]
 *   8  uint8  tiles[width * height]      row-major
 *      warps[warp_count]                 5 bytes: x, y, dest_map, dx, dy
 */
#ifndef GAME_MAP_H
#define GAME_MAP_H

#include <stdint.h>
#include <stdbool.h>

#define TILE_SIZE        16
#define MAP_HEADER_SIZE  8
#define WARP_STRIDE      5

/* Must match TILE_CHARS in tools/gen_data.py. */
typedef enum {
    TILE_GRASS = 0, TILE_TALL_GRASS, TILE_PATH,  TILE_FLOWERS,
    TILE_TREE,      TILE_WALL,       TILE_DOOR,  TILE_WATER,
    TILE_SIGN,      TILE_LEDGE,
    TILE_COUNT
} TileId;

/* Tile attribute bits. */
#define TA_SOLID     0x01
#define TA_ENCOUNTER 0x02
#define TA_WARP      0x04
#define TA_WATER     0x08

typedef struct {
    const uint8_t *tiles;
    const uint8_t *warps;
    uint8_t width, height;
    uint8_t tileset;
    uint8_t warp_count;
} MapView;

typedef struct {
    uint8_t x, y;
    uint8_t dest_map, dest_x, dest_y;
} Warp;

/* Points `m` at a packed blob. Returns false on an implausible header, so a
 * missing or truncated appvar fails loudly instead of rendering garbage. */
bool    map_open(MapView *m, const uint8_t *blob, uint32_t blob_size);

uint8_t tile_attr(uint8_t tile);

/* Out-of-bounds reads as TILE_TREE, which keeps the player inside the map
 * without needing a bounds check at every call site. */
uint8_t map_tile(const MapView *m, int x, int y);
bool    map_is_solid(const MapView *m, int x, int y);
bool    map_has_encounter(const MapView *m, int x, int y);

/* Returns true and fills `out` when a warp sits on that tile. */
bool    map_warp_at(const MapView *m, int x, int y, Warp *out);

#endif
