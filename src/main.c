/* Entry point and top-level state machine.
 *
 * Milestone 1 scope: walk around a map. Encounters and warps are detected and
 * reported but not yet acted on -- the battle engine in src/core is complete
 * and tested, but the battle *screen* is M2. */
#include "plat/render.h"
#include "plat/input.h"
#include "plat/assets.h"
#include "game/overworld.h"
#include "core/rng.h"

#include "gen/map_fallback.h"

#include <graphx.h>
#include <stddef.h>

/* Appvar holding the packed map. Transferred as PKMTWIN.8xv; when it is
 * absent we fall back to the copy embedded in the program. */
#define MAP_APPVAR "PKMTWIN"

typedef enum { ST_TITLE, ST_OVERWORLD, ST_MESSAGE, ST_QUIT } GameState;

static void draw_title(void) {
    gfx_FillScreen(PAL_BLACK);
    gfx_SetTextFGColor(PAL_WHITE);
    gfx_SetTextScale(2, 2);
    gfx_PrintStringXY("POKEMON", 90, 60);
    gfx_PrintStringXY("PLATINUM CE", 60, 90);
    gfx_SetTextScale(1, 1);
    gfx_PrintStringXY("Press [2nd] to start", 85, 150);
    gfx_PrintStringXY("[clear] quits", 110, 170);
    gfx_SwapDraw();
}

/* Worth surfacing: running on the built-in map means the appvar never made it
 * across, which is the most likely reason the world looks wrong later. */
static void draw_source_note(bool from_appvar) {
    gfx_SetTextFGColor(PAL_WHITE);
    gfx_PrintStringXY(from_appvar ? "map: " MAP_APPVAR ".8xv"
                                  : "map: built-in fallback", 8, 222);
}

int main(void) {
    render_init();

    /* ---- Load the map ------------------------------------------------- */
    uint24_t size = 0;
    const uint8_t *blob = asset_open(MAP_APPVAR, &size);
    const bool from_appvar = (blob != NULL);
    if (!from_appvar) {
        blob = k_fallback_map;
        size = FALLBACK_MAP_SIZE;
    }

    Overworld ow;
    ow_init(&ow, 8, 7);
    if (!map_open(&ow.map, blob, size)) {
        /* A malformed blob is worth saying out loud rather than rendering
         * garbage -- it almost always means the appvar is truncated. */
        render_message("Map data is invalid.", "Re-run tools/gen_data.py.");
        while (!input_held_quit()) input_scan();
        render_end();
        return 1;
    }

    /* ---- Title, which also seeds the RNG ------------------------------ *
     * The frame count before the player presses a key is a decent entropy
     * source and avoids depending on the RTC. */
    GameState state = ST_TITLE;
    uint32_t spin = 0;

    draw_title();
    draw_source_note(from_appvar);
    while (state == ST_TITLE) {
        input_scan();
        ++spin;
        if (input_held_quit()) { render_end(); return 0; }
        if (input_tapped_confirm()) {
            rng_seed(spin * 2654435761u + 1u);
            state = ST_OVERWORLD;
        }
    }

    /* ---- Main loop ---------------------------------------------------- */
    const char *msg1 = NULL, *msg2 = NULL;

    while (state != ST_QUIT) {
        input_scan();
        if (input_held_quit()) break;

        switch (state) {
        case ST_OVERWORLD: {
            ow_update(&ow, input_dirs());

            if (ow.stepped_on_grass) {
                /* M2 replaces this with the battle screen. The encounter roll
                 * itself is already real: 1 in 8 per step on grass. */
                if (rng_range(8) == 0) {
                    msg1 = "A wild POKEMON appeared!";
                    msg2 = "[2nd] to continue";
                    state = ST_MESSAGE;
                    break;
                }
            }

            Warp w;
            if (input_tapped_confirm() && ow_facing_warp(&ow, &w)) {
                msg1 = "The door is locked.";
                msg2 = "[2nd] to continue";
                state = ST_MESSAGE;
                break;
            }

            render_overworld(&ow);
            break;
        }

        case ST_MESSAGE:
            render_overworld(&ow);
            render_message(msg1, msg2);
            if (input_tapped_confirm()) state = ST_OVERWORLD;
            break;

        default:
            state = ST_QUIT;
            break;
        }
    }

    render_end();
    return 0;
}
