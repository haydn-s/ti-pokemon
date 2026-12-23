/* Appvar access.
 *
 * The central memory trick of this project: an archived appvar is mapped into
 * the address space, so ti_GetDataPtr hands back a pointer we can read like a
 * normal array without ever copying it into our 61 KB of bss+heap. Everything
 * bulky -- species tables, maps, sprite packs -- is read in place this way.
 *
 * The returned pointer stays valid as long as nothing moves the variable, so
 * callers must treat it as read-only and must not create or delete variables
 * while holding one. */
#ifndef PLAT_ASSETS_H
#define PLAT_ASSETS_H

#include <stdint.h>

/* Returns a pointer into the appvar's data, or NULL if it is not present.
 * `size_out` receives the data size in bytes when non-NULL. */
const void *asset_open(const char *name, uint24_t *size_out);

#endif
