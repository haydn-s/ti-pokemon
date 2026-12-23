#include "assets.h"

#include <fileioc.h>
#include <stddef.h>

const void *asset_open(const char *name, uint24_t *size_out) {
    if (size_out) *size_out = 0;

    uint8_t h = ti_OpenVar(name, "r", OS_TYPE_APPVAR);
    if (h == 0) return NULL;

    uint16_t size = ti_GetSize(h);
    void *ptr = ti_GetDataPtr(h);

    /* Closing the handle does not invalidate the pointer: the data stays where
     * it is, and for an archived variable that is flash. */
    ti_Close(h);

    if (!ptr || size == 0) return NULL;
    if (size_out) *size_out = size;
    return ptr;
}
