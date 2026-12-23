/* The Gen III/IV linear congruential PRNG.
 * Authentic: seed = seed * 0x41C64E6D + 0x6073, result is the high 16 bits.
 * Cheap enough for the eZ80 and gives us the same sequence behaviour the
 * real games have. */
#ifndef CORE_RNG_H
#define CORE_RNG_H

#include <stdint.h>

void     rng_seed(uint32_t seed);
uint32_t rng_state(void);
uint16_t rng_next(void);              /* full 16-bit draw */
uint16_t rng_range(uint16_t bound);   /* 0 .. bound-1, bound > 0 */

#endif
