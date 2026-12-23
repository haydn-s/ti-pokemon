/* Verifies the generated binary tables are readable by casting a raw buffer
 * straight to the C record structs -- exactly what the calculator does with a
 * pointer into archived flash.
 *
 * This is the test that catches drift between tools/gen_data.py and
 * src/core/types.h, which would otherwise show up on-device as every species
 * having nonsense stats. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "types.h"
#include "pokemon.h"

static int g_fail = 0, g_pass = 0;

#define CHECK_EQ(actual, expect, what)                                        \
    do {                                                                      \
        long long a_ = (long long)(actual), e_ = (long long)(expect);          \
        if (a_ != e_) {                                                       \
            printf("  FAIL %-46s got %lld, want %lld\n", (what), a_, e_);      \
            ++g_fail;                                                         \
        } else ++g_pass;                                                      \
    } while (0)

#define CHECK_STR(actual, expect, what)                                       \
    do {                                                                      \
        if (strcmp((actual), (expect)) != 0) {                                 \
            printf("  FAIL %-46s got \"%s\", want \"%s\"\n",                   \
                   (what), (actual), (expect));                                \
            ++g_fail;                                                         \
        } else ++g_pass;                                                      \
    } while (0)

static void *slurp(const char *path, long *size_out) {
    FILE *fh = fopen(path, "rb");
    if (!fh) {
        printf("  FAIL cannot open %s -- run tools/gen_data.py first\n", path);
        ++g_fail;
        return NULL;
    }
    fseek(fh, 0, SEEK_END);
    long n = ftell(fh);
    fseek(fh, 0, SEEK_SET);
    void *buf = malloc((size_t)n);
    if (buf && fread(buf, 1, (size_t)n, fh) != (size_t)n) { free(buf); buf = NULL; }
    fclose(fh);
    *size_out = n;
    return buf;
}

/* Finds a record by name so the tests do not depend on row order in the CSV. */
static const SpeciesInfo *find_species(const SpeciesInfo *t, int n, const char *name) {
    for (int i = 0; i < n; ++i) if (strcmp(t[i].name, name) == 0) return &t[i];
    return NULL;
}
static const MoveInfo *find_move(const MoveInfo *t, int n, const char *name) {
    for (int i = 0; i < n; ++i) if (strcmp(t[i].name, name) == 0) return &t[i];
    return NULL;
}

int main(void) {
    printf("ti-pokemon data pipeline tests\n==============================\n");

    long sp_bytes = 0, mv_bytes = 0;
    const SpeciesInfo *species = slurp("build/data/species.bin", &sp_bytes);
    const MoveInfo    *moves   = slurp("build/data/moves.bin",   &mv_bytes);
    if (!species || !moves) { printf("\n%d passed, %d failed\n", g_pass, g_fail); return 1; }

    /* The blobs must be whole multiples of the stride, or the cast is invalid. */
    CHECK_EQ(sp_bytes % SPECIES_STRIDE, 0, "species.bin is a whole number of records");
    CHECK_EQ(mv_bytes % MOVE_STRIDE,    0, "moves.bin is a whole number of records");

    const int sp_n = (int)(sp_bytes / SPECIES_STRIDE);
    const int mv_n = (int)(mv_bytes / MOVE_STRIDE);
    printf("  %d species, %d moves\n\n", sp_n, mv_n);

    /* ---- Species -------------------------------------------------------- */
    const SpeciesInfo *turtwig = find_species(species, sp_n, "TURTWIG");
    CHECK_EQ(turtwig != NULL, 1, "TURTWIG present");
    if (turtwig) {
        CHECK_EQ(turtwig->dex_id, 387, "Turtwig dex number");
        CHECK_EQ(turtwig->base[STAT_HP],  55, "Turtwig base HP");
        CHECK_EQ(turtwig->base[STAT_ATK], 68, "Turtwig base Atk");
        CHECK_EQ(turtwig->base[STAT_DEF], 64, "Turtwig base Def");
        CHECK_EQ(turtwig->base[STAT_SPA], 45, "Turtwig base SpA");
        CHECK_EQ(turtwig->base[STAT_SPD], 55, "Turtwig base SpD");
        CHECK_EQ(turtwig->base[STAT_SPE], 31, "Turtwig base Spe");
        CHECK_EQ(turtwig->type1, TYPE_GRASS, "Turtwig is Grass");
        CHECK_EQ(turtwig->type2, TYPE_GRASS, "Turtwig mono-type encoding");
        CHECK_EQ(turtwig->growth, GROWTH_MEDIUM_SLOW, "Turtwig growth curve");
        CHECK_EQ(turtwig->catch_rate, 45, "Turtwig catch rate");
        CHECK_STR(turtwig->name, "TURTWIG", "Turtwig name");
    }

    /* Dual types must survive the pack. */
    const SpeciesInfo *torterra = find_species(species, sp_n, "TORTERRA");
    if (torterra) {
        CHECK_EQ(torterra->type1, TYPE_GRASS,  "Torterra type1 Grass");
        CHECK_EQ(torterra->type2, TYPE_GROUND, "Torterra type2 Ground");
    }
    const SpeciesInfo *empoleon = find_species(species, sp_n, "EMPOLEON");
    if (empoleon) {
        CHECK_EQ(empoleon->type1, TYPE_WATER, "Empoleon type1 Water");
        CHECK_EQ(empoleon->type2, TYPE_STEEL, "Empoleon type2 Steel");
    }

    /* A different growth curve, to prove the enum mapping is not all zeros. */
    const SpeciesInfo *bidoof = find_species(species, sp_n, "BIDOOF");
    if (bidoof) {
        CHECK_EQ(bidoof->growth, GROWTH_MEDIUM_FAST, "Bidoof growth curve");
        CHECK_EQ(bidoof->catch_rate, 255, "Bidoof catch rate");
    }

    /* Every record must be plausible: no zero HP, valid types and curves,
     * nul-terminated name. A packing bug tends to show up here first. */
    int bad = 0;
    for (int i = 0; i < sp_n; ++i) {
        const SpeciesInfo *s = &species[i];
        if (s->base[STAT_HP] == 0) ++bad;
        if (s->type1 >= TYPE_COUNT || s->type2 >= TYPE_COUNT) ++bad;
        if (s->growth >= GROWTH_COUNT) ++bad;
        if (s->name[SPECIES_NAME_LEN - 1] != '\0') ++bad;
        if (s->dex_id == 0) ++bad;
    }
    CHECK_EQ(bad, 0, "all species records are well-formed");

    /* ---- Moves ---------------------------------------------------------- */
    /* Gen IV values that differ from later generations are the useful probes:
     * if someone pastes in modern data these are what break. */
    const MoveInfo *tackle = find_move(moves, mv_n, "TACKLE");
    CHECK_EQ(tackle != NULL, 1, "TACKLE present");
    if (tackle) {
        CHECK_EQ(tackle->power,    35, "Tackle is 35 power in Gen IV");
        CHECK_EQ(tackle->accuracy, 95, "Tackle is 95 accuracy in Gen IV");
        CHECK_EQ(tackle->type,     TYPE_NORMAL,  "Tackle is Normal");
        CHECK_EQ(tackle->category, DMG_PHYSICAL, "Tackle is physical");
        CHECK_EQ(tackle->priority,  0, "Tackle has no priority");
    }

    const MoveInfo *flame = find_move(moves, mv_n, "FLAMETHROWER");
    if (flame) {
        CHECK_EQ(flame->power,    95, "Flamethrower is 95 power in Gen IV");
        CHECK_EQ(flame->category, DMG_SPECIAL, "Flamethrower is special");
        CHECK_EQ(flame->type,     TYPE_FIRE,   "Flamethrower is Fire");
    }

    const MoveInfo *vine = find_move(moves, mv_n, "VINEWHIP");
    if (vine) {
        CHECK_EQ(vine->power, 35, "Vine Whip is 35 power in Gen IV");
        CHECK_EQ(vine->pp,    15, "Vine Whip has 15 PP in Gen IV");
    }

    /* Signed priority must round trip, not wrap to 255. */
    const MoveInfo *quick = find_move(moves, mv_n, "QUICKATTACK");
    if (quick) CHECK_EQ(quick->priority, 1, "Quick Attack has +1 priority");

    /* Never-miss encoding. */
    const MoveInfo *ace = find_move(moves, mv_n, "AERIALACE");
    if (ace) CHECK_EQ(ace->accuracy, 0, "Aerial Ace encodes never-miss as 0");

    /* Status moves carry no power. */
    const MoveInfo *growl = find_move(moves, mv_n, "GROWL");
    if (growl) {
        CHECK_EQ(growl->category, DMG_STATUS, "Growl is a status move");
        CHECK_EQ(growl->power,    0,          "Growl has no power");
    }

    int mbad = 0;
    for (int i = 0; i < mv_n; ++i) {
        const MoveInfo *m = &moves[i];
        if (m->type >= TYPE_COUNT)      ++mbad;
        if (m->category > DMG_STATUS)   ++mbad;
        if (m->pp == 0)                 ++mbad;
        if (m->accuracy > 100)          ++mbad;
        if (m->effect_chance > 100)     ++mbad;
        if (m->name[MOVE_NAME_LEN - 1] != '\0') ++mbad;
    }
    CHECK_EQ(mbad, 0, "all move records are well-formed");

    /* ---- The tables must actually drive the engine ---------------------- */
    /* A species record straight from the blob should produce correct stats. */
    if (turtwig) {
        Pokemon p;
        memset(&p, 0, sizeof p);
        p.level = 5; p.nature = NAT_HARDY;
        for (int s = 0; s < STAT_COUNT; ++s) p.iv[s] = 31;
        pokemon_recalc_stats(&p, turtwig);
        /* HP: (2*55 + 31) * 5/100 + 5 + 10 = 7 + 15 = 22 */
        CHECK_EQ(p.stat[STAT_HP], 22, "L5 Turtwig HP from packed record");
        /* Atk: (2*68 + 31) * 5/100 + 5 = 8 + 5 = 13 */
        CHECK_EQ(p.stat[STAT_ATK], 13, "L5 Turtwig Atk from packed record");
    }

    printf("\n==============================\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
