/* The Gen IV battle maths.
 *
 * The damage formula is not a single expression -- it is a *sequence* of
 * multiplications each followed by truncation, and the order is load-bearing.
 * Reordering steps or deferring the floors changes results by a point or two,
 * which is exactly the kind of drift that makes a demake feel wrong. So the
 * implementation follows the documented Gen IV order step by step, and the
 * test suite pins the arithmetic. */
#ifndef CORE_BATTLE_H
#define CORE_BATTLE_H

#include "types.h"

typedef struct {
    uint8_t     level;
    uint16_t    power;
    uint16_t    attack;         /* effective, stat stages already applied */
    uint16_t    defense;        /* effective, stat stages already applied */
    PkType      move_type;
    DamageClass category;
    PkType      atk_type1, atk_type2;   /* attacker's own types, for STAB */
    PkType      def_type1, def_type2;
    bool        critical;
    uint8_t     random;         /* 85..100. Pass 100 for a deterministic max. */
    bool        burned;         /* physical attacker burned, Guts not active */
    bool        screen;         /* Reflect / Light Screen up, and not a crit */
    Weather     weather;
} DamageInput;

/* Returns damage in HP. 0 only when the defender is immune; otherwise at
 * least 1, as the games guarantee. */
uint32_t battle_damage(const DamageInput *in);

/* Convenience: roll the 85..100 spread off the core RNG. */
uint8_t  battle_roll_random(void);

/* Gen IV crit odds: stage 0 = 1/16, 1 = 1/8, 2 = 1/4, 3 = 1/3, 4+ = 1/2. */
bool     battle_roll_critical(uint8_t crit_stage);

/* Accuracy check. move_accuracy of 0 means the move cannot miss. */
bool     battle_roll_hits(uint8_t move_accuracy, int8_t acc_stage, int8_t eva_stage);

/* True when `a` acts before `b`. Ties on priority fall to speed, and ties on
 * speed are broken randomly, matching the real games. */
bool     battle_moves_first(int8_t prio_a, uint16_t speed_a,
                            int8_t prio_b, uint16_t speed_b);

/* Effective speed after paralysis (quartered in Gen IV) and stat stage. */
uint16_t battle_effective_speed(uint16_t speed, int8_t stage, Status status);

#endif
