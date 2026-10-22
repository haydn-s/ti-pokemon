/* Gen IV type effectiveness.
 * Multipliers are stored doubled, so the stored value is (multiplier * 2):
 *   0 -> immune, 1 -> x0.5, 2 -> x1, 4 -> x2.
 * Doubling keeps the whole table in integers and makes the per-type
 * application a multiply-then-shift, which is what we want on an 8-bit ALU. */
#ifndef CORE_TYPECHART_H
#define CORE_TYPECHART_H

#include "types.h"

/* Raw doubled multiplier for a single attack/defend pairing. */
uint8_t type_eff_x2(PkType attacking, PkType defending);

/* Apply effectiveness against a (possibly dual-typed) defender, flooring
 * after each type exactly as the games do. type2 may equal type1 or be
 * TYPE_NONE for mono-typed species. */
uint32_t type_apply(uint32_t damage, PkType attacking, PkType t1, PkType t2);

/* Combined multiplier in quarter units: x1 == 4, x2 == 8, x4 == 16,
 * x0.5 == 2, x0.25 == 1, immune == 0.
 * Used for messaging ("It's super effective!") and for AI scoring. */
uint8_t type_eff_combined_x4(PkType attacking, PkType t1, PkType t2);

#endif
