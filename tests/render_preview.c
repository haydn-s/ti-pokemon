/* Renders real frames through src/plat/render.c against the host graphx
 * implementation, so the overworld can be looked at before any calculator or
 * emulator is involved. Writes one PPM per scenario into build/preview/. */
#include "render.h"
#include "hostgfx/gfx_host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *load(const char *path, long *n) {
    FILE *fh = fopen(path, "rb");
    if (!fh) { fprintf(stderr, "cannot open %s\n", path); return NULL; }
    fseek(fh, 0, SEEK_END); *n = ftell(fh); fseek(fh, 0, SEEK_SET);
    uint8_t *buf = malloc((size_t)*n);
    if (buf && fread(buf, 1, (size_t)*n, fh) != (size_t)*n) { free(buf); buf = NULL; }
    fclose(fh);
    return buf;
}

static void shot(Overworld *ow, const char *name) {
    render_overworld(ow);
    char path[256];
    snprintf(path, sizeof path, "build/preview/%s.ppm", name);
    if (host_write_ppm(path) == 0)
        printf("  %-22s cam=(%3d,%3d) player tile=(%2d,%2d) px=(%3d,%3d)\n",
               name, ow->cam_x, ow->cam_y, ow->tx, ow->ty,
               ow_player_px(ow), ow_player_py(ow));
}

int main(void) {
    long n = 0;
    uint8_t *blob = load("build/data/map_twinleaf.bin", &n);
    if (!blob) return 1;

    render_init();

    Overworld ow;
    printf("render preview (map is %dx%d tiles)\n", 32, 16);

    /* Starting position from main.c. */
    ow_init(&ow, 8, 7);
    if (!map_open(&ow.map, blob, (uint32_t)n)) { fprintf(stderr, "bad map\n"); return 1; }
    ow_update(&ow, 0);
    shot(&ow, "01-start");

    /* Top-left: the camera must pin to (0,0). */
    ow_init(&ow, 1, 1);
    map_open(&ow.map, blob, (uint32_t)n);
    ow_update(&ow, 0);
    shot(&ow, "02-topleft");

    /* Bottom-right: the camera must clamp, and the draw window must not
     * overrun -- gfx_Tilemap complains on stderr if it does. */
    ow_init(&ow, 30, 14);
    map_open(&ow.map, blob, (uint32_t)n);
    ow_update(&ow, 0);
    shot(&ow, "03-bottomright");

    /* Mid-step, to confirm sub-tile scrolling and sprite interpolation. */
    ow_init(&ow, 16, 8);
    map_open(&ow.map, blob, (uint32_t)n);
    for (int i = 0; i < 3; ++i) ow_update(&ow, OW_IN_RIGHT);
    shot(&ow, "04-midstep-right");

    /* In the tall grass on the right-hand side. */
    ow_init(&ow, 28, 8);
    map_open(&ow.map, blob, (uint32_t)n);
    ow_update(&ow, 0);
    shot(&ow, "05-tallgrass");

    /* By the houses and doors at the top. */
    ow_init(&ow, 5, 4);
    map_open(&ow.map, blob, (uint32_t)n);
    ow.dir = DIR_UP;
    ow_update(&ow, 0);
    shot(&ow, "06-doors");

    /* The message box over the overworld. */
    ow_init(&ow, 8, 7);
    map_open(&ow.map, blob, (uint32_t)n);
    ow_update(&ow, 0);
    render_overworld(&ow);
    render_message("A wild POKEMON appeared!", "[2nd] to continue");
    host_write_ppm("build/preview/07-message.ppm");
    printf("  %-22s message box\n", "07-message");

    free(blob);
    return 0;
}
