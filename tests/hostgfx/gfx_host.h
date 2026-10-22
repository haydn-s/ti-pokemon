/* Host-side framebuffer backing the graphx implementation in gfx_host.c. */
#ifndef GFX_HOST_H
#define GFX_HOST_H

#include <stdint.h>

#define HOST_W 320
#define HOST_H 240

extern uint8_t  host_fb[HOST_W * HOST_H];
extern uint16_t host_pal[256];

/* Writes the current framebuffer as a binary PPM, resolving indices through
 * the palette the program installed. */
int host_write_ppm(const char *path);

#endif
