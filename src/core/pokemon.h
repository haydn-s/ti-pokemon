/* Stat calculation, nature handling and EXP curves -- the Gen III+ formulas,
 * integer-exact. All of this is hot on the eZ80, which is why computed stats
 * are cached in the Pokemon struct rather than derived on demand. */
#ifndef CORE_POKEMON_H
#define CORE_POKEMON_H

#include "types.h"

/* ---- Natures ---------------------------------------------------------- */
/* Returns the stat a nature raises by 10%, or STAT_COUNT when neutral. */
StatId nature_raised(Nature n);
/* Returns the stat a nature lowers by 10%, or STAT_COUNT when neutral. */
StatId nature_lowered(Nature n);
/* Applies the nature to an already-computed stat value. */
uint16_t nature_apply(uint16_t value, Nature n, StatId stat);

/* ---- Stats ------------------------------------------------------------ */
/* HP:     floor((2*B + I + floor(E/4)) * L / 100) + L + 10
 * others: floor((floor((2*B + I + floor(E/4)) * L / 100) + 5) * nature)   */
uint16_t stat_calc(StatId stat, uint8_t base, uint8_t iv, uint8_t ev,
                   uint8_t level, Nature nature);

/* Recomputes and caches all six stats from the species table values. */
void pokemon_recalc_stats(Pokemon *p, const SpeciesInfo *info);

/* ---- Stat stages (-6 .. +6) ------------------------------------------- */
/* Gen III+ : positive stages are (2+n)/2, negative are 2/(2-n). */
uint32_t stage_apply(uint32_t value, int8_t stage);
/* Accuracy and evasion use a different table from the other stats. */
uint32_t stage_apply_accuracy(uint32_t value, int8_t stage);

/* ---- EXP -------------------------------------------------------------- */
/* EXP is stored packed in three bytes; these are the only sanctioned access. */
uint32_t pokemon_get_exp(const Pokemon *p);
void     pokemon_set_exp(Pokemon *p, uint32_t exp);

/* Total EXP required to *be* at `level` on the given curve. */
uint32_t exp_for_level(GrowthCurve curve, uint8_t level);
/* Highest level whose requirement is met by `exp`. */
uint8_t  level_for_exp(GrowthCurve curve, uint32_t exp);

#define MAX_LEVEL 100

#endif
