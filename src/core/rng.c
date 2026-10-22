#include "rng.h"

static uint32_t s_state = 0;

void rng_seed(uint32_t seed) { s_state = seed; }
uint32_t rng_state(void)     { return s_state; }

uint16_t rng_next(void) {
    s_state = s_state * 0x41C64E6Du + 0x6073u;
    return (uint16_t)(s_state >> 16);
}

uint16_t rng_range(uint16_t bound) {
    if (bound == 0) return 0;
    /* Modulo bias is present in the real games too, and at these bounds it is
     * immaterial; matching their behaviour matters more than perfect uniformity. */
    return (uint16_t)(rng_next() % bound);
}
