/* Host-compiled unit tests for src/core.
 *
 * These pin the Gen IV formulas to values that are independently known (real
 * in-game stat spreads, published EXP curve totals) or hand-computed step by
 * step in the comments. If a refactor changes the truncation order, these
 * fail -- which is the whole point. */
#include <stdio.h>
#include <string.h>

#include "types.h"
#include "rng.h"
#include "typechart.h"
#include "pokemon.h"
#include "battle.h"

static int g_fail = 0, g_pass = 0;

#define CHECK_EQ(actual, expect, what)                                        \
    do {                                                                      \
        long long a_ = (long long)(actual), e_ = (long long)(expect);          \
        if (a_ != e_) {                                                       \
            printf("  FAIL %-46s got %lld, want %lld\n", (what), a_, e_);      \
            ++g_fail;                                                         \
        } else ++g_pass;                                                      \
    } while (0)

#define CHECK_TRUE(cond, what)                                                \
    do {                                                                      \
        if (!(cond)) { printf("  FAIL %-46s (false)\n", (what)); ++g_fail; }    \
        else ++g_pass;                                                        \
    } while (0)

static void section(const char *name) { printf("\n%s\n", name); }

/* ---------------------------------------------------------------- EXP ---- */
static void test_exp_curves(void) {
    section("EXP growth curves");

    /* Published level-100 totals for each curve. */
    CHECK_EQ(exp_for_level(GROWTH_MEDIUM_FAST, 100), 1000000, "medium fast @100");
    CHECK_EQ(exp_for_level(GROWTH_FAST, 100),         800000, "fast @100");
    CHECK_EQ(exp_for_level(GROWTH_SLOW, 100),        1250000, "slow @100");
    CHECK_EQ(exp_for_level(GROWTH_MEDIUM_SLOW, 100), 1059860, "medium slow @100");
    CHECK_EQ(exp_for_level(GROWTH_ERRATIC, 100),      600000, "erratic @100");
    CHECK_EQ(exp_for_level(GROWTH_FLUCTUATING, 100), 1640000, "fluctuating @100");

    /* Every curve starts at 0. */
    for (int c = 0; c < GROWTH_COUNT; ++c)
        CHECK_EQ(exp_for_level((GrowthCurve)c, 1), 0, "curve starts at 0");

    /* Medium Slow's polynomial is negative below level 2; it must clamp, and
     * level 2 is a known 9. */
    CHECK_EQ(exp_for_level(GROWTH_MEDIUM_SLOW, 2), 9, "medium slow @2");

    /* Curves must be monotonically non-decreasing, or level_for_exp breaks. */
    for (int c = 0; c < GROWTH_COUNT; ++c) {
        int ok = 1;
        for (int l = 2; l <= 100; ++l)
            if (exp_for_level((GrowthCurve)c, (uint8_t)l) <
                exp_for_level((GrowthCurve)c, (uint8_t)(l - 1))) ok = 0;
        CHECK_TRUE(ok, "curve is monotonic");
    }

    /* Round trip: the exact threshold for a level must map back to it. */
    CHECK_EQ(level_for_exp(GROWTH_MEDIUM_FAST, 1000000), 100, "roundtrip @100");
    CHECK_EQ(level_for_exp(GROWTH_MEDIUM_FAST, 999999),   99, "one short of 100");
    CHECK_EQ(level_for_exp(GROWTH_MEDIUM_FAST, 8),         2, "exp 8 -> level 2");
    CHECK_EQ(level_for_exp(GROWTH_MEDIUM_FAST, 7),         1, "exp 7 -> level 1");
    CHECK_EQ(level_for_exp(GROWTH_MEDIUM_FAST, 5000000), 100, "overflow clamps");
}

/* ------------------------------------------------------------ natures ---- */
static void test_natures(void) {
    section("Natures");

    /* The ordering is Atk, Def, Spe, SpA, SpD -- Speed third. Jolly is the
     * canary: it must raise Speed, not a special stat. */
    CHECK_EQ(nature_raised(NAT_JOLLY),   STAT_SPE, "Jolly raises Spe");
    CHECK_EQ(nature_lowered(NAT_JOLLY),  STAT_SPA, "Jolly lowers SpA");
    CHECK_EQ(nature_raised(NAT_BRAVE),   STAT_ATK, "Brave raises Atk");
    CHECK_EQ(nature_lowered(NAT_BRAVE),  STAT_SPE, "Brave lowers Spe");
    CHECK_EQ(nature_raised(NAT_ADAMANT), STAT_ATK, "Adamant raises Atk");
    CHECK_EQ(nature_lowered(NAT_ADAMANT),STAT_SPA, "Adamant lowers SpA");
    CHECK_EQ(nature_raised(NAT_MODEST),  STAT_SPA, "Modest raises SpA");
    CHECK_EQ(nature_lowered(NAT_MODEST), STAT_ATK, "Modest lowers Atk");
    CHECK_EQ(nature_raised(NAT_TIMID),   STAT_SPE, "Timid raises Spe");
    CHECK_EQ(nature_lowered(NAT_TIMID),  STAT_ATK, "Timid lowers Atk");
    CHECK_EQ(nature_raised(NAT_SASSY),   STAT_SPD, "Sassy raises SpD");
    CHECK_EQ(nature_lowered(NAT_SASSY),  STAT_SPE, "Sassy lowers Spe");
    CHECK_EQ(nature_raised(NAT_RELAXED), STAT_DEF, "Relaxed raises Def");
    CHECK_EQ(nature_lowered(NAT_RELAXED),STAT_SPE, "Relaxed lowers Spe");

    /* The five neutral natures. */
    const Nature neutral[5] = { NAT_HARDY, NAT_DOCILE, NAT_SERIOUS,
                                NAT_BASHFUL, NAT_QUIRKY };
    for (int i = 0; i < 5; ++i) {
        CHECK_EQ(nature_raised(neutral[i]),  STAT_COUNT, "neutral raises nothing");
        CHECK_EQ(nature_lowered(neutral[i]), STAT_COUNT, "neutral lowers nothing");
    }

    /* Exactly 5 of the 25 natures are neutral, and no nature may raise and
     * lower the same stat. */
    int neutral_count = 0;
    for (int n = 0; n < NAT_COUNT; ++n) {
        StatId up = nature_raised((Nature)n), dn = nature_lowered((Nature)n);
        if (up == STAT_COUNT) { ++neutral_count; CHECK_EQ(dn, STAT_COUNT, "both neutral"); }
        else CHECK_TRUE(up != dn, "raise != lower");
    }
    CHECK_EQ(neutral_count, 5, "exactly 5 neutral natures");
}

/* -------------------------------------------------------------- stats ---- */
static void test_stats(void) {
    section("Stat calculation");

    /* Garchomp: base HP 108, Atk 130, Spe 102. These are real, widely-cited
     * in-game values, which makes them a good external check. */
    const uint8_t hp = 108, atk = 130, spe = 102;

    CHECK_EQ(stat_calc(STAT_HP, hp, 31, 0, 100, NAT_HARDY), 357,
             "L100 Garchomp HP (31 IV, 0 EV)");
    CHECK_EQ(stat_calc(STAT_ATK, atk, 31, 0, 100, NAT_HARDY), 296,
             "L100 Garchomp Atk neutral");
    CHECK_EQ(stat_calc(STAT_ATK, atk, 31, 0, 100, NAT_ADAMANT), 325,
             "L100 Garchomp Atk Adamant");
    CHECK_EQ(stat_calc(STAT_ATK, atk, 31, 252, 100, NAT_ADAMANT), 394,
             "L100 Garchomp Atk Adamant 252 EV");
    CHECK_EQ(stat_calc(STAT_ATK, atk, 31, 252, 50, NAT_ADAMANT), 200,
             "L50 Garchomp Atk Adamant 252 EV");
    CHECK_EQ(stat_calc(STAT_SPE, spe, 31, 0, 100, NAT_JOLLY), 264,
             "L100 Garchomp Spe Jolly");
    CHECK_EQ(stat_calc(STAT_SPE, spe, 31, 0, 100, NAT_ADAMANT), 240,
             "Adamant leaves Spe alone");

    /* EVs only count in blocks of four, so 3 EVs are worth nothing. */
    CHECK_EQ(stat_calc(STAT_ATK, atk, 31, 3, 100, NAT_HARDY),
             stat_calc(STAT_ATK, atk, 31, 0, 100, NAT_HARDY), "EVs floor by 4");

    /* A level 1 Pokemon still has at least some HP. */
    CHECK_TRUE(stat_calc(STAT_HP, 45, 0, 0, 1, NAT_HARDY) > 0, "L1 HP positive");

    /* pokemon_recalc_stats must fill all six from the species table. */
    SpeciesInfo info; memset(&info, 0, sizeof info);
    info.base[STAT_HP] = hp;  info.base[STAT_ATK] = atk; info.base[STAT_DEF] = 95;
    info.base[STAT_SPA] = 80; info.base[STAT_SPD] = 85;  info.base[STAT_SPE] = spe;

    Pokemon p; memset(&p, 0, sizeof p);
    p.level = 100; p.nature = NAT_ADAMANT;
    for (int s = 0; s < STAT_COUNT; ++s) p.iv[s] = 31;
    pokemon_recalc_stats(&p, &info);

    CHECK_EQ(p.stat[STAT_HP],  357, "recalc HP");
    CHECK_EQ(p.stat[STAT_ATK], 325, "recalc Atk (Adamant)");
    CHECK_EQ(p.stat[STAT_SPE], 240, "recalc Spe");
    CHECK_EQ(sizeof(Pokemon), 64, "Pokemon struct is 64 bytes");
    CHECK_EQ(POKEMON_STRIDE, 64, "stride constant matches struct");

    /* These strides are a contract with tools/gen_data.py: on the calculator
     * we cast a flash pointer directly to these types, so a mismatch would
     * silently misread every record. */
    CHECK_EQ(sizeof(SpeciesInfo), SPECIES_STRIDE, "SpeciesInfo matches stride");
    CHECK_EQ(sizeof(MoveInfo),    MOVE_STRIDE,    "MoveInfo matches stride");

    /* Packed 24-bit EXP must round trip across the whole Gen IV range. */
    pokemon_set_exp(&p, 0);
    CHECK_EQ(pokemon_get_exp(&p), 0, "exp 0 round trips");
    pokemon_set_exp(&p, 1640000);
    CHECK_EQ(pokemon_get_exp(&p), 1640000, "max Gen IV exp round trips");
    pokemon_set_exp(&p, 0xFFFFFF);
    CHECK_EQ(pokemon_get_exp(&p), 0xFFFFFF, "24-bit ceiling round trips");
    pokemon_set_exp(&p, 0x1000000);
    CHECK_EQ(pokemon_get_exp(&p), 0xFFFFFF, "overflow clamps, does not wrap");
    pokemon_set_exp(&p, 123456);
    CHECK_EQ(pokemon_get_exp(&p), 123456, "mid-range exp round trips");
}

/* ------------------------------------------------------- stat stages ---- */
static void test_stages(void) {
    section("Stat stages");

    CHECK_EQ(stage_apply(100,  0), 100, "+0 is identity");
    CHECK_EQ(stage_apply(100,  1), 150, "+1 is x1.5");
    CHECK_EQ(stage_apply(100,  2), 200, "+2 is x2");
    CHECK_EQ(stage_apply(100,  6), 400, "+6 is x4");
    CHECK_EQ(stage_apply(100, -1),  66, "-1 is x2/3");
    CHECK_EQ(stage_apply(100, -2),  50, "-2 is x1/2");
    CHECK_EQ(stage_apply(100, -6),  25, "-6 is x1/4");
    CHECK_EQ(stage_apply(100, 99), 400, "stages clamp high");
    CHECK_EQ(stage_apply(100,-99),  25, "stages clamp low");

    /* Accuracy/evasion use thirds, not halves. */
    CHECK_EQ(stage_apply_accuracy(100,  1), 133, "acc +1 is x4/3");
    CHECK_EQ(stage_apply_accuracy(100, -1),  75, "acc -1 is x3/4");
    CHECK_EQ(stage_apply_accuracy(100,  6), 300, "acc +6 is x3");
    CHECK_EQ(stage_apply_accuracy(100, -6),  33, "acc -6 is x1/3");

    /* Paralysis quarters Speed in Gen IV (it halved from Gen VII on). */
    CHECK_EQ(battle_effective_speed(200, 0, STATUS_PARALYSIS), 50, "para quarters");
    CHECK_EQ(battle_effective_speed(200, 0, STATUS_NONE),     200, "no status");
    CHECK_EQ(battle_effective_speed(200, 1, STATUS_NONE),     300, "+1 speed stage");
}

/* ---------------------------------------------------------- type chart -- */
static void test_typechart(void) {
    section("Type chart (Gen IV)");

    CHECK_EQ(type_eff_x2(TYPE_WATER, TYPE_FIRE),     4, "Water > Fire");
    CHECK_EQ(type_eff_x2(TYPE_FIRE, TYPE_WATER),     1, "Fire < Water");
    CHECK_EQ(type_eff_x2(TYPE_ELECTRIC, TYPE_GROUND),0, "Ground immune to Electric");
    CHECK_EQ(type_eff_x2(TYPE_NORMAL, TYPE_GHOST),   0, "Ghost immune to Normal");
    CHECK_EQ(type_eff_x2(TYPE_GHOST, TYPE_NORMAL),   0, "Normal immune to Ghost");
    CHECK_EQ(type_eff_x2(TYPE_GROUND, TYPE_FLYING),  0, "Flying immune to Ground");
    CHECK_EQ(type_eff_x2(TYPE_PSYCHIC, TYPE_DARK),   0, "Dark immune to Psychic");
    CHECK_EQ(type_eff_x2(TYPE_POISON, TYPE_STEEL),   0, "Steel immune to Poison");
    CHECK_EQ(type_eff_x2(TYPE_DRAGON, TYPE_DRAGON),  4, "Dragon > Dragon");

    /* Gen IV specifics: Steel resists Ghost and Dark. This changed in Gen VI,
     * so getting it wrong is the easy way to end up with a Gen VI type chart. */
    CHECK_EQ(type_eff_x2(TYPE_GHOST, TYPE_STEEL), 1, "Steel resists Ghost (Gen IV)");
    CHECK_EQ(type_eff_x2(TYPE_DARK,  TYPE_STEEL), 1, "Steel resists Dark (Gen IV)");

    /* There is no Fairy type in Gen IV. */
    CHECK_EQ(TYPE_COUNT, 17, "17 types, no Fairy");

    /* Dual types: x4, x0.25 and immunity-dominates. */
    CHECK_EQ(type_eff_combined_x4(TYPE_ICE, TYPE_DRAGON, TYPE_FLYING), 16,
             "Ice vs Dragon/Flying is x4");
    CHECK_EQ(type_eff_combined_x4(TYPE_FIRE, TYPE_WATER, TYPE_DRAGON), 1,
             "Fire vs Water/Dragon is x0.25");
    CHECK_EQ(type_eff_combined_x4(TYPE_NORMAL, TYPE_NORMAL, TYPE_NONE), 4,
             "neutral mono is x1");
    CHECK_EQ(type_eff_combined_x4(TYPE_GROUND, TYPE_FLYING, TYPE_GROUND), 0,
             "immunity wins over weakness");
    CHECK_EQ(type_eff_combined_x4(TYPE_FIGHTING, TYPE_ROCK, TYPE_ROCK), 8,
             "duplicate type counts once");

    /* The chart must be complete -- no accidental zero rows from a short
     * initialiser, which would silently make a whole type useless. */
    int zero_rows = 0;
    for (int a = 0; a < TYPE_COUNT; ++a) {
        int nonzero = 0;
        for (int d = 0; d < TYPE_COUNT; ++d)
            if (type_eff_x2((PkType)a, (PkType)d) != 0) ++nonzero;
        if (nonzero == 0) ++zero_rows;
    }
    CHECK_EQ(zero_rows, 0, "no empty chart rows");
}

/* ------------------------------------------------------------- damage ---- */

/* Baseline: level 50, 100 power, 100 Atk, 100 Def, max roll.
 *   2*50/5 + 2     = 22
 *   22 * 100 * 100 = 220000
 *   / 50           = 4400
 *   / 100 (Def)    = 44   <- the "raw" figure the modifiers act on
 *   + 2            = 46
 * The attacker is given a type that does not match the move, so STAB is off
 * unless a case turns it on deliberately. Earlier versions of these tests
 * leaked STAB between cases and quietly validated the wrong numbers. */
static void damage_baseline(DamageInput *in) {
    memset(in, 0, sizeof *in);
    in->level = 50; in->power = 100; in->attack = 100; in->defense = 100;
    in->move_type = TYPE_NORMAL; in->category = DMG_PHYSICAL;
    in->atk_type1 = TYPE_WATER;  in->atk_type2 = TYPE_NONE;   /* no STAB */
    in->def_type1 = TYPE_NORMAL; in->def_type2 = TYPE_NONE;   /* neutral */
    in->random = 100; in->weather = WEATHER_NONE;
}

static void test_damage(void) {
    section("Damage formula (Gen IV)");
    DamageInput in;

    damage_baseline(&in);
    CHECK_EQ(battle_damage(&in), 46, "baseline, max roll");

    damage_baseline(&in); in.random = 85;
    CHECK_EQ(battle_damage(&in), 39, "min roll: 46*85/100");

    /* STAB only: floor(46 * 3/2) = 69 */
    damage_baseline(&in); in.atk_type1 = TYPE_NORMAL;
    CHECK_EQ(battle_damage(&in), 69, "STAB alone");

    /* Effectiveness only: 46 * 2 = 92 */
    damage_baseline(&in); in.move_type = TYPE_WATER; in.def_type1 = TYPE_FIRE;
    in.atk_type1 = TYPE_NORMAL;
    CHECK_EQ(battle_damage(&in), 92, "x2 alone");

    /* Both, STAB first then type: 46 -> 69 -> 138 */
    damage_baseline(&in); in.move_type = TYPE_WATER; in.def_type1 = TYPE_FIRE;
    in.atk_type1 = TYPE_WATER;
    CHECK_EQ(battle_damage(&in), 138, "STAB then x2");

    /* Resisted: 46 / 2 = 23 */
    damage_baseline(&in); in.move_type = TYPE_FIRE; in.def_type1 = TYPE_WATER;
    CHECK_EQ(battle_damage(&in), 23, "x0.5");

    /* Double resist floors twice: 46 -> 23 -> 11 */
    damage_baseline(&in); in.move_type = TYPE_FIRE;
    in.def_type1 = TYPE_WATER; in.def_type2 = TYPE_DRAGON;
    CHECK_EQ(battle_damage(&in), 11, "x0.25 floors at each type");

    /* Crit doubles after the +2, not before: (44+2)*2 = 92 */
    damage_baseline(&in); in.critical = true;
    CHECK_EQ(battle_damage(&in), 92, "crit doubles after +2");

    /* Burn halves physical before the +2: 44/2 = 22, +2 = 24 */
    damage_baseline(&in); in.burned = true;
    CHECK_EQ(battle_damage(&in), 24, "burn halves physical");

    damage_baseline(&in); in.burned = true; in.category = DMG_SPECIAL;
    CHECK_EQ(battle_damage(&in), 46, "burn spares special");

    /* Screens halve, but a crit ignores them. */
    damage_baseline(&in); in.screen = true;
    CHECK_EQ(battle_damage(&in), 24, "screen halves");

    damage_baseline(&in); in.screen = true; in.critical = true;
    CHECK_EQ(battle_damage(&in), 92, "crit ignores screen");

    /* Weather, with STAB kept off so the factor is isolated:
     * boost 44*3/2 = 66, +2 = 68;  damp 44/2 = 22, +2 = 24 */
    damage_baseline(&in); in.move_type = TYPE_WATER; in.weather = WEATHER_RAIN;
    in.atk_type1 = TYPE_NORMAL;
    CHECK_EQ(battle_damage(&in), 68, "rain boosts Water");

    damage_baseline(&in); in.move_type = TYPE_FIRE; in.weather = WEATHER_RAIN;
    in.atk_type1 = TYPE_NORMAL;
    CHECK_EQ(battle_damage(&in), 24, "rain damps Fire");

    damage_baseline(&in); in.move_type = TYPE_FIRE; in.weather = WEATHER_SUN;
    in.atk_type1 = TYPE_NORMAL;
    CHECK_EQ(battle_damage(&in), 68, "sun boosts Fire");

    damage_baseline(&in); in.move_type = TYPE_WATER; in.weather = WEATHER_SUN;
    in.atk_type1 = TYPE_NORMAL;
    CHECK_EQ(battle_damage(&in), 24, "sun damps Water");

    /* Sandstorm and hail do not scale damage directly. */
    damage_baseline(&in); in.weather = WEATHER_SANDSTORM;
    CHECK_EQ(battle_damage(&in), 46, "sandstorm does not scale damage");

    /* Immunity is absolute: the minimum-1 rule must not resurrect it. */
    damage_baseline(&in); in.move_type = TYPE_ELECTRIC; in.def_type1 = TYPE_GROUND;
    CHECK_EQ(battle_damage(&in), 0, "immune takes 0");

    /* ...and a resisted hit from a feeble attacker still does 1. */
    damage_baseline(&in);
    in.def_type1 = TYPE_ROCK; in.level = 1; in.power = 10;
    in.attack = 1; in.defense = 999;
    CHECK_EQ(battle_damage(&in), 1, "minimum damage is 1");

    damage_baseline(&in); in.category = DMG_STATUS;
    CHECK_EQ(battle_damage(&in), 0, "status moves deal 0");

    damage_baseline(&in); in.power = 0;
    CHECK_EQ(battle_damage(&in), 0, "zero power deals 0");

    damage_baseline(&in); in.defense = 0;
    CHECK_TRUE(battle_damage(&in) > 0, "defense 0 does not divide by zero");

    /* A high-end hit must not overflow: 42 * 250 * 2856 is ~30M, well inside
     * 32 bits, but worth pinning since the eZ80 path is 24-bit native. */
    damage_baseline(&in);
    in.level = 100; in.power = 250; in.attack = 2856; in.defense = 1;
    in.atk_type1 = TYPE_NORMAL; in.def_type1 = TYPE_NORMAL;
    CHECK_TRUE(battle_damage(&in) > 100000, "large hits do not overflow");

    /* The spread must be monotonic in the roll. */
    damage_baseline(&in);
    uint32_t prev = 0; int monotonic = 1;
    for (int r = 85; r <= 100; ++r) {
        in.random = (uint8_t)r;
        uint32_t d = battle_damage(&in);
        if (d < prev) monotonic = 0;
        prev = d;
    }
    CHECK_TRUE(monotonic, "damage rises with the roll");

    /* Out-of-range rolls clamp instead of wrapping. */
    damage_baseline(&in); in.random = 0;
    CHECK_EQ(battle_damage(&in), 39, "roll below 85 clamps to 85");
    damage_baseline(&in); in.random = 255;
    CHECK_EQ(battle_damage(&in), 46, "roll above 100 clamps to 100");
}

/* ---------------------------------------------------------- turn order --- */
static void test_turn_order(void) {
    section("Turn order");

    CHECK_TRUE(battle_moves_first(1, 10, 0, 999), "priority beats speed");
    CHECK_TRUE(battle_moves_first(0, 100, 0, 99), "faster goes first");
    CHECK_TRUE(!battle_moves_first(0, 99, 0, 100), "slower goes second");
    CHECK_TRUE(!battle_moves_first(-1, 999, 0, 1), "negative priority last");

    /* A speed tie is a coin flip, so over many trials both sides should win
     * sometimes. */
    rng_seed(12345);
    int a_first = 0;
    for (int i = 0; i < 200; ++i) if (battle_moves_first(0, 100, 0, 100)) ++a_first;
    CHECK_TRUE(a_first > 20 && a_first < 180, "speed ties split both ways");
}

/* ----------------------------------------------------------------- RNG --- */
static void test_rng(void) {
    section("RNG");

    /* Deterministic from a seed: same seed, same sequence. */
    rng_seed(0);
    uint16_t first[4];
    for (int i = 0; i < 4; ++i) first[i] = rng_next();
    rng_seed(0);
    int same = 1;
    for (int i = 0; i < 4; ++i) if (rng_next() != first[i]) same = 0;
    CHECK_TRUE(same, "same seed reproduces sequence");

    /* The Gen III/IV LCG from seed 0: state = 0*A + 0x6073 = 0x6073, so the
     * first draw (high 16 bits) is 0. The second state is
     * 0x6073 * 0x41C64E6D + 0x6073, whose top half is 0xE97E. */
    rng_seed(0);
    CHECK_EQ(rng_next(), 0x0000,    "LCG first draw from seed 0");
    CHECK_EQ(rng_state(), 0x6073,   "LCG state after one advance");
    CHECK_EQ(rng_next(), 0xE97E,    "LCG second draw");
    CHECK_EQ(rng_state(), 0xE97E7B6Au, "LCG state after two advances");

    /* rng_range must stay in bounds, including the degenerate case. */
    rng_seed(99);
    int in_range = 1;
    for (int i = 0; i < 500; ++i) if (rng_range(6) > 5) in_range = 0;
    CHECK_TRUE(in_range, "rng_range(6) stays under 6");
    CHECK_EQ(rng_range(0), 0, "rng_range(0) is 0");

    /* The damage spread must cover exactly 85..100. */
    rng_seed(7);
    int lo = 999, hi = 0;
    for (int i = 0; i < 2000; ++i) {
        uint8_t r = battle_roll_random();
        if (r < lo) lo = r;
        if (r > hi) hi = r;
    }
    CHECK_EQ(lo, 85,  "damage roll min is 85");
    CHECK_EQ(hi, 100, "damage roll max is 100");

    /* Crit rate at stage 0 should land near 1/16 (6.25%). */
    rng_seed(4242);
    int crits = 0;
    for (int i = 0; i < 16000; ++i) if (battle_roll_critical(0)) ++crits;
    CHECK_TRUE(crits > 700 && crits < 1300, "stage 0 crit rate near 1/16");

    /* Stage 4+ should be close to half. */
    rng_seed(4242);
    crits = 0;
    for (int i = 0; i < 10000; ++i) if (battle_roll_critical(4)) ++crits;
    CHECK_TRUE(crits > 4300 && crits < 5700, "stage 4 crit rate near 1/2");

    /* Never-miss moves always hit; a 100% move with no modifiers never misses. */
    CHECK_TRUE(battle_roll_hits(0, 0, 0), "accuracy 0 never misses");
    rng_seed(11);
    int hits = 0;
    for (int i = 0; i < 1000; ++i) if (battle_roll_hits(100, 0, 0)) ++hits;
    CHECK_EQ(hits, 1000, "100% accuracy always hits");

    /* A 50% move should land roughly half the time. */
    rng_seed(11);
    hits = 0;
    for (int i = 0; i < 4000; ++i) if (battle_roll_hits(50, 0, 0)) ++hits;
    CHECK_TRUE(hits > 1700 && hits < 2300, "50% accuracy lands near half");
}

int main(void) {
    printf("ti-pokemon core test suite\n==========================");
    test_exp_curves();
    test_natures();
    test_stats();
    test_stages();
    test_typechart();
    test_damage();
    test_turn_order();
    test_rng();

    printf("\n==========================\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
