/* Rendering. The only module that talks to graphx.
 *
 * Tiles and the player are generated procedurally at startup rather than
 * loaded from image assets. That keeps the first milestone free of an art
 * dependency while still exercising the real renderer -- convimg-built
 * spritesheets drop in behind this same interface later. */
#ifndef PLAT_RENDER_H
#define PLAT_RENDER_H

#include "../game/overworld.h"
#include "palette.h"

void render_init(void);     /* gfx_Begin, palette, build sprites */
void render_end(void);
void render_overworld(const Overworld *ow);
void render_message(const char *line1, const char *line2);

#endif
