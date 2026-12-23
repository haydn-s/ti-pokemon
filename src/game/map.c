#include "map.h"

/* Indexed by TileId. Keep in step with the enum. */
static const uint8_t k_tile_attr[TILE_COUNT] = {
    /* GRASS      */ 0,
    /* TALL_GRASS */ TA_ENCOUNTER,
    /* PATH       */ 0,
    /* FLOWERS    */ 0,
    /* TREE       */ TA_SOLID,
    /* WALL       */ TA_SOLID,
    /* DOOR       */ TA_WARP,
    /* WATER      */ TA_SOLID | TA_WATER,   /* until Surf exists */
    /* SIGN       */ TA_SOLID,
    /* LEDGE      */ TA_SOLID,              /* until ledge hopping exists */
};

bool map_open(MapView *m, const uint8_t *blob, uint32_t blob_size) {
    if (!m || !blob || blob_size < MAP_HEADER_SIZE) return false;

    uint8_t w = blob[0], h = blob[1];
    uint8_t warps = blob[3];
    if (w == 0 || h == 0) return false;

    /* The blob must be exactly as large as the header claims. A short read
     * here is the difference between a clean failure and walking off into
     * whatever happens to follow in flash. */
    uint32_t need = (uint32_t)MAP_HEADER_SIZE + (uint32_t)w * h
                  + (uint32_t)warps * WARP_STRIDE;
    if (blob_size < need) return false;

    m->width      = w;
    m->height     = h;
    m->tileset    = blob[2];
    m->warp_count = warps;
    m->tiles      = blob + MAP_HEADER_SIZE;
    m->warps      = m->tiles + (uint32_t)w * h;
    return true;
}

uint8_t tile_attr(uint8_t tile) {
    return tile < TILE_COUNT ? k_tile_attr[tile] : TA_SOLID;
}

uint8_t map_tile(const MapView *m, int x, int y) {
    if (x < 0 || y < 0 || x >= m->width || y >= m->height) return TILE_TREE;
    return m->tiles[(unsigned)y * m->width + (unsigned)x];
}

bool map_is_solid(const MapView *m, int x, int y) {
    return (tile_attr(map_tile(m, x, y)) & TA_SOLID) != 0;
}

bool map_has_encounter(const MapView *m, int x, int y) {
    return (tile_attr(map_tile(m, x, y)) & TA_ENCOUNTER) != 0;
}

bool map_warp_at(const MapView *m, int x, int y, Warp *out) {
    for (uint8_t i = 0; i < m->warp_count; ++i) {
        const uint8_t *w = m->warps + (uint32_t)i * WARP_STRIDE;
        if (w[0] == (uint8_t)x && w[1] == (uint8_t)y) {
            if (out) {
                out->x = w[0]; out->y = w[1];
                out->dest_map = w[2]; out->dest_x = w[3]; out->dest_y = w[4];
            }
            return true;
        }
    }
    return false;
}
