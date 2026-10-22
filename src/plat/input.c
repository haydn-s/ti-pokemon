#include "input.h"
#include "../game/overworld.h"

#include <keypadc.h>

static bool s_confirm_prev, s_cancel_prev;
static bool s_confirm_tap,  s_cancel_tap;

void input_scan(void) {
    kb_Scan();

    /* Edge detection happens here, once, so that calling a tapped_* query
     * twice in a frame cannot swallow the event. */
    bool confirm = (kb_Data[1] & kb_2nd)   != 0;
    bool cancel  = (kb_Data[2] & kb_Alpha) != 0;

    s_confirm_tap = confirm && !s_confirm_prev;
    s_cancel_tap  = cancel  && !s_cancel_prev;
    s_confirm_prev = confirm;
    s_cancel_prev  = cancel;
}

uint8_t input_dirs(void) {
    uint8_t m = 0;
    if (kb_Data[7] & kb_Up)    m |= OW_IN_UP;
    if (kb_Data[7] & kb_Down)  m |= OW_IN_DOWN;
    if (kb_Data[7] & kb_Left)  m |= OW_IN_LEFT;
    if (kb_Data[7] & kb_Right) m |= OW_IN_RIGHT;
    return m;
}

bool input_held_confirm(void) { return (kb_Data[1] & kb_2nd)   != 0; }
bool input_held_cancel(void)  { return (kb_Data[2] & kb_Alpha) != 0; }
bool input_held_menu(void)    { return (kb_Data[1] & kb_Mode)  != 0; }
bool input_held_quit(void)    { return (kb_Data[6] & kb_Clear) != 0; }

bool input_tapped_confirm(void) { return s_confirm_tap; }
bool input_tapped_cancel(void)  { return s_cancel_tap; }
