#include "pokemon.h"

/* ---- Natures ---------------------------------------------------------- *
 * The canonical nature ordering encodes its own effect: index/5 selects the
 * raised stat and index%5 the lowered one. When those coincide the nature is
 * neutral.
 *
 * Note the ordering is Atk, Def, Spe, SpA, SpD -- Speed sits third, which is
 * NOT the order of our StatId enum. Hence the explicit table: deriving the
 * stat by arithmetic on StatId silently swaps Speed with the special stats
 * (it would make Jolly raise SpA instead of Spe).                          */

static const StatId k_nature_order[5] = {
    STAT_ATK, STAT_DEF, STAT_SPE, STAT_SPA, STAT_SPD
};

StatId nature_raised(Nature n) {
    if (n >= NAT_COUNT) return STAT_COUNT;
    if ((n / 5) == (n % 5)) return STAT_COUNT;
    return k_nature_order[n / 5];
}

StatId nature_lowered(Nature n) {
    if (n >= NAT_COUNT) return STAT_COUNT;
    if ((n / 5) == (n % 5)) return STAT_COUNT;
    return k_nature_order[n % 5];
}

uint16_t nature_apply(uint16_t value, Nature n, StatId stat) {
    if (nature_raised(n) == stat)  return (uint16_t)((uint32_t)value * 110 / 100);
    if (nature_lowered(n) == stat) return (uint16_t)((uint32_t)value * 90  / 100);
    return value;
}

/* ---- Stats ------------------------------------------------------------ */

uint16_t stat_calc(StatId stat, uint8_t base, uint8_t iv, uint8_t ev,
                   uint8_t level, Nature nature) {
    uint32_t common = (uint32_t)(2u * base + iv + (ev / 4u)) * level / 100u;
    if (stat == STAT_HP)
        return (uint16_t)(common + level + 10u);
    return nature_apply((uint16_t)(common + 5u), nature, stat);
}

void pokemon_recalc_stats(Pokemon *p, const SpeciesInfo *info) {
    for (int s = 0; s < STAT_COUNT; ++s)
        p->stat[s] = stat_calc((StatId)s, info->base[s], p->iv[s], p->ev[s],
                               p->level, (Nature)p->nature);
}

/* ---- Stat stages ------------------------------------------------------ */

uint32_t stage_apply(uint32_t value, int8_t stage) {
    if (stage > 6)  stage = 6;
    if (stage < -6) stage = -6;
    if (stage >= 0) return value * (uint32_t)(2 + stage) / 2u;
    return value * 2u / (uint32_t)(2 - stage);
}

uint32_t stage_apply_accuracy(uint32_t value, int8_t stage) {
    if (stage > 6)  stage = 6;
    if (stage < -6) stage = -6;
    if (stage >= 0) return value * (uint32_t)(3 + stage) / 3u;
    return value * 3u / (uint32_t)(3 - stage);
}

/* ---- EXP -------------------------------------------------------------- */

uint32_t pokemon_get_exp(const Pokemon *p) {
    return (uint32_t)p->exp[0]
         | ((uint32_t)p->exp[1] << 8)
         | ((uint32_t)p->exp[2] << 16);
}

void pokemon_set_exp(Pokemon *p, uint32_t exp) {
    if (exp > 0xFFFFFFu) exp = 0xFFFFFFu;
    p->exp[0] = (uint8_t)(exp & 0xFFu);
    p->exp[1] = (uint8_t)((exp >> 8) & 0xFFu);
    p->exp[2] = (uint8_t)((exp >> 16) & 0xFFu);
}

/* ---- EXP curves ------------------------------------------------------- *
 * Every curve is 0 at level 1. Medium Slow's polynomial is negative for
 * small n, so it is clamped rather than allowed to wrap.                   */

uint32_t exp_for_level(GrowthCurve curve, uint8_t level) {
    if (level <= 1) return 0;
    if (level > MAX_LEVEL) level = MAX_LEVEL;

    const uint32_t n  = level;
    const uint32_t n3 = n * n * n;

    switch (curve) {
    case GROWTH_MEDIUM_FAST:
        return n3;
    case GROWTH_FAST:
        return 4u * n3 / 5u;
    case GROWTH_SLOW:
        return 5u * n3 / 4u;
    case GROWTH_MEDIUM_SLOW: {
        /* (6/5)n^3 - 15n^2 + 100n - 140, signed because it dips below zero. */
        int32_t v = (int32_t)(6u * n3 / 5u) - (int32_t)(15u * n * n)
                  + (int32_t)(100u * n) - 140;
        return v < 0 ? 0u : (uint32_t)v;
    }
    case GROWTH_ERRATIC:
        if (n < 50)  return n3 * (100u - n) / 50u;
        if (n < 68)  return n3 * (150u - n) / 100u;
        if (n < 98)  return n3 * ((1911u - 10u * n) / 3u) / 500u;
        return n3 * (160u - n) / 100u;
    case GROWTH_FLUCTUATING:
        if (n < 15)  return n3 * (((n + 1u) / 3u) + 24u) / 50u;
        if (n < 36)  return n3 * (n + 14u) / 50u;
        return n3 * ((n / 2u) + 32u) / 50u;
    default:
        return n3;
    }
}

uint8_t level_for_exp(GrowthCurve curve, uint32_t exp) {
    /* Linear scan upward. Levels are capped at 100 and this is called only on
     * EXP gain, so a scan is cheaper than the branch cost of a binary search. */
    uint8_t lvl = 1;
    while (lvl < MAX_LEVEL && exp >= exp_for_level(curve, (uint8_t)(lvl + 1)))
        ++lvl;
    return lvl;
}
