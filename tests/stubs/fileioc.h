/* Minimal fileioc stub for the host syntax check. */
#ifndef STUB_FILEIOC_H
#define STUB_FILEIOC_H

#include <stdint.h>

#define OS_TYPE_APPVAR 21

uint8_t  ti_OpenVar(const char *name, const char *mode, uint8_t type);
uint16_t ti_GetSize(uint8_t handle);
void    *ti_GetDataPtr(uint8_t handle);
int      ti_Close(uint8_t handle);

#endif
