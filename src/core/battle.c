#include "battle.h"
#include "typechart.h"
#include "pokemon.h"
#include "rng.h"

static bool has_stab(const DamageInput *in) {
    return in->move_type == in->atk_type1 ||
           (in->atk_type2 != TYPE_NONE && in->move_type == in->atk_type2);
}

uint32_t battle_damage(const DamageInput *in) {
    if (in->category == DMG_STATUS || in->power == 0) return 0;

    /* Immunity short-circuits before anything else, so that a 0x matchup
     * cannot be rescued by the minimum-1 rule at the end. */
    if (type_eff_combined_x4(in->move_type, in->def_type1, in->def_type2) == 0)
        return 0;

    uint16_t def = in->defense ? in->defense : 1;

    /* Step 1: the level/power/attack term, floored at each division. */
    uint32_t d = (uint32_t)(2u * in->level / 5u + 2u);
    d = d * in->power * in->attack;
    d = d / 50u;
    d = d / def;

    /* Step 2: Mod1 -- burn, screens, weather. Each flooring. */
    if (in->burned && in->category == DMG_PHYSICAL) d = d / 2u;
    if (in->screen && !in->critical)                d = d / 2u;

    if (in->weather == WEATHER_RAIN) {
        if (in->move_type == TYPE_WATER)     d = d * 3u / 2u;
        else if (in->move_type == TYPE_FIRE) d = d / 2u;
    } else if (in->weather == WEATHER_SUN) {
        if (in->move_type == TYPE_FIRE)       d = d * 3u / 2u;
        else if (in->move_type == TYPE_WATER) d = d / 2u;
    }

    /* Step 3: the constant, added before the multiplicative tail. */
    d += 2u;

    /* Step 4: critical hits double in Gen IV (x3 only with Sniper). */
    if (in->critical) d *= 2u;

    /* Step 5: the 85..100 spread. */
    {
        uint8_t r = in->random;
        if (r < 85)  r = 85;
        if (r > 100) r = 100;
        d = d * r / 100u;
    }

    /* Step 6: STAB, then type effectiveness one type at a time. */
    if (has_stab(in)) d = d * 3u / 2u;
    d = type_apply(d, in->move_type, in->def_type1, in->def_type2);

    return d < 1u ? 1u : d;
}

uint8_t battle_roll_random(void) {
    return (uint8_t)(85 + rng_range(16));   /* 85..100 inclusive */
}

bool battle_roll_critical(uint8_t crit_stage) {
    uint16_t denom;
    switch (crit_stage) {
    case 0:  denom = 16; break;
    case 1:  denom = 8;  break;
    case 2:  denom = 4;  break;
    case 3:  denom = 3;  break;
    default: denom = 2;  break;
    }
    return rng_range(denom) == 0;
}

bool battle_roll_hits(uint8_t move_accuracy, int8_t acc_stage, int8_t eva_stage) {
    if (move_accuracy == 0) return true;             /* never-miss moves */

    int8_t combined = acc_stage - eva_stage;
    if (combined > 6)  combined = 6;
    if (combined < -6) combined = -6;

    uint32_t acc = stage_apply_accuracy(move_accuracy, combined);
    if (acc >= 100) return true;
    return rng_range(100) < acc;
}

uint16_t battle_effective_speed(uint16_t speed, int8_t stage, Status status) {
    uint32_t s = stage_apply(speed, stage);
    if (status == STATUS_PARALYSIS) s /= 4u;          /* Gen IV: quartered */
    return (uint16_t)(s > 0xFFFFu ? 0xFFFFu : s);
}

bool battle_moves_first(int8_t prio_a, uint16_t speed_a,
                        int8_t prio_b, uint16_t speed_b) {
    if (prio_a != prio_b) return prio_a > prio_b;
    if (speed_a != speed_b) return speed_a > speed_b;
    return (rng_next() & 1u) == 0u;                   /* speed tie coin flip */
}
