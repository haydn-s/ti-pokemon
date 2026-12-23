#include "typechart.h"

/* Rows: attacking type. Columns: defending type. Values are multiplier * 2.
 * Gen IV specifics worth noting, as they differ from later generations:
 *   - Steel resists Ghost and Dark (changed in Gen VI).
 *   - There is no Fairy type.                                             */
static const uint8_t k_chart[TYPE_COUNT][TYPE_COUNT] = {
/*            NOR FIG FLY POI GRO ROC BUG GHO STE FIR WAT GRA ELE PSY ICE DRA DAR */
/* NORMAL */ {  2,  2,  2,  2,  2,  1,  2,  0,  1,  2,  2,  2,  2,  2,  2,  2,  2 },
/* FIGHT  */ {  4,  2,  1,  1,  2,  4,  1,  0,  4,  2,  2,  2,  2,  1,  4,  2,  4 },
/* FLYING */ {  2,  4,  2,  2,  2,  1,  4,  2,  1,  2,  2,  4,  1,  2,  2,  2,  2 },
/* POISON */ {  2,  2,  2,  1,  1,  1,  2,  1,  0,  2,  2,  4,  2,  2,  2,  2,  2 },
/* GROUND */ {  2,  2,  0,  4,  2,  4,  1,  2,  4,  4,  2,  1,  4,  2,  2,  2,  2 },
/* ROCK   */ {  2,  1,  4,  2,  1,  2,  4,  2,  1,  4,  2,  2,  2,  2,  4,  2,  2 },
/* BUG    */ {  2,  1,  1,  1,  2,  2,  2,  1,  1,  1,  2,  4,  2,  4,  2,  2,  4 },
/* GHOST  */ {  0,  2,  2,  2,  2,  2,  2,  4,  1,  2,  2,  2,  2,  4,  2,  2,  1 },
/* STEEL  */ {  2,  2,  2,  2,  2,  4,  2,  2,  1,  1,  1,  2,  1,  2,  4,  2,  2 },
/* FIRE   */ {  2,  2,  2,  2,  2,  1,  4,  2,  4,  1,  1,  4,  2,  2,  4,  1,  2 },
/* WATER  */ {  2,  2,  2,  2,  4,  4,  2,  2,  2,  4,  1,  1,  2,  2,  2,  1,  2 },
/* GRASS  */ {  2,  2,  1,  1,  4,  4,  1,  2,  1,  1,  4,  1,  2,  2,  2,  1,  2 },
/* ELECTR */ {  2,  2,  4,  2,  0,  2,  2,  2,  2,  2,  4,  1,  1,  2,  2,  1,  2 },
/* PSYCHI */ {  2,  4,  2,  4,  2,  2,  2,  2,  1,  2,  2,  2,  2,  1,  2,  2,  0 },
/* ICE    */ {  2,  2,  4,  2,  4,  2,  2,  2,  1,  1,  1,  4,  2,  2,  1,  4,  2 },
/* DRAGON */ {  2,  2,  2,  2,  2,  2,  2,  2,  1,  2,  2,  2,  2,  2,  2,  4,  2 },
/* DARK   */ {  2,  1,  2,  2,  2,  2,  2,  4,  1,  2,  2,  2,  2,  4,  2,  2,  1 },
};

uint8_t type_eff_x2(PkType attacking, PkType defending) {
    if (attacking >= TYPE_COUNT || defending >= TYPE_COUNT) return 2;
    return k_chart[attacking][defending];
}

uint32_t type_apply(uint32_t damage, PkType attacking, PkType t1, PkType t2) {
    damage = damage * type_eff_x2(attacking, t1) / 2;
    if (t2 != t1 && t2 != TYPE_NONE)
        damage = damage * type_eff_x2(attacking, t2) / 2;
    return damage;
}

uint8_t type_eff_combined_x4(PkType attacking, PkType t1, PkType t2) {
    /* Work in x4 units from the start (x1 == 4). Scaling up only at the end
     * would truncate the double-resist case: 0.5 * 0.5 in x2 units is
     * 1 * 1 / 2 == 0, which reads as immunity rather than x0.25. */
    uint8_t e = (uint8_t)(type_eff_x2(attacking, t1) * 2);
    if (t2 != t1 && t2 != TYPE_NONE)
        e = (uint8_t)(e * type_eff_x2(attacking, t2) / 2);
    return e;
}
