/* Minimal keypadc stub for the host syntax check. */
#ifndef STUB_KEYPADC_H
#define STUB_KEYPADC_H

#include <stdint.h>

extern uint16_t kb_Data[8];
void kb_Scan(void);

#define kb_Up     0x08
#define kb_Down   0x01
#define kb_Left   0x02
#define kb_Right  0x04
#define kb_2nd    0x20
#define kb_Mode   0x40
#define kb_Alpha  0x80
#define kb_Clear  0x40

#endif
