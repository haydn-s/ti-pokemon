/* Keypad polling. Wraps keypadc so the game layer never sees raw key groups. */
#ifndef PLAT_INPUT_H
#define PLAT_INPUT_H

#include <stdint.h>
#include <stdbool.h>

void    input_scan(void);           /* call once per frame, before the queries */
uint8_t input_dirs(void);           /* OW_IN_* bitmask of held directions */
bool    input_held_confirm(void);   /* [2nd]  */
bool    input_held_cancel(void);    /* [alpha] */
bool    input_held_menu(void);      /* [mode] */
bool    input_held_quit(void);      /* [clear] */

/* True only on the frame a key goes down, for menus and dialogue advance. */
bool    input_tapped_confirm(void);
bool    input_tapped_cancel(void);

#endif
