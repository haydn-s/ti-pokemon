/* Core data types. Portable C99 -- no CE headers, no platform assumptions.
 * Everything in src/core/ compiles for both the eZ80 target and the host
 * test suite, so this header must stay free of toolchain specifics. */
#ifndef CORE_TYPES_H
#define CORE_TYPES_H

#include <stdint.h>
#include <stdbool.h>

/* ---- Types (Gen IV: 17, no Fairy) ------------------------------------- */
typedef enum {
    TYPE_NORMAL = 0, TYPE_FIGHTING, TYPE_FLYING,   TYPE_POISON,
    TYPE_GROUND,     TYPE_ROCK,     TYPE_BUG,      TYPE_GHOST,
    TYPE_STEEL,      TYPE_FIRE,     TYPE_WATER,    TYPE_GRASS,
    TYPE_ELECTRIC,   TYPE_PSYCHIC,  TYPE_ICE,      TYPE_DRAGON,
    TYPE_DARK,
    TYPE_COUNT,
    TYPE_NONE = 0xFF
} PkType;

/* ---- Stats ------------------------------------------------------------ */
typedef enum {
    STAT_HP = 0, STAT_ATK, STAT_DEF, STAT_SPA, STAT_SPD, STAT_SPE,
    STAT_COUNT
} StatId;

/* ---- Damage class. Gen IV split special/physical by move, not type. --- */
typedef enum { DMG_PHYSICAL = 0, DMG_SPECIAL, DMG_STATUS } DamageClass;

/* ---- EXP growth curves ------------------------------------------------ */
typedef enum {
    GROWTH_MEDIUM_FAST = 0, GROWTH_ERRATIC, GROWTH_FLUCTUATING,
    GROWTH_MEDIUM_SLOW,     GROWTH_FAST,    GROWTH_SLOW,
    GROWTH_COUNT
} GrowthCurve;

/* ---- Natures. Order matters: it is the canonical Gen III+ ordering,
 *      and nature id is derived from the personality value. ------------- */
typedef enum {
    NAT_HARDY = 0, NAT_LONELY, NAT_BRAVE,  NAT_ADAMANT, NAT_NAUGHTY,
    NAT_BOLD,      NAT_DOCILE, NAT_RELAXED,NAT_IMPISH,  NAT_LAX,
    NAT_TIMID,     NAT_HASTY,  NAT_SERIOUS,NAT_JOLLY,   NAT_NAIVE,
    NAT_MODEST,    NAT_MILD,   NAT_QUIET,  NAT_BASHFUL, NAT_RASH,
    NAT_CALM,      NAT_GENTLE, NAT_SASSY,  NAT_CAREFUL, NAT_QUIRKY,
    NAT_COUNT
} Nature;

/* ---- Non-volatile status ---------------------------------------------- */
typedef enum {
    STATUS_NONE = 0, STATUS_SLEEP, STATUS_POISON, STATUS_BURN,
    STATUS_FREEZE,   STATUS_PARALYSIS, STATUS_TOXIC
} Status;

/* ---- Weather ---------------------------------------------------------- */
typedef enum {
    WEATHER_NONE = 0, WEATHER_RAIN, WEATHER_SUN,
    WEATHER_SANDSTORM, WEATHER_HAIL
} Weather;

/* ---- Species record, as packed in the archived appvar.
 *      Fixed 32-byte stride so lookup is base + index*32 with no parsing.
 *      The layout must match tools/gen_data.py byte for byte, because on the
 *      calculator we cast a pointer straight into flash to this type rather
 *      than copying and decoding. Offsets are noted for that reason, and the
 *      explicit tail padding keeps sizeof() honest. */
#define SPECIES_STRIDE   32
#define SPECIES_NAME_LEN 11

typedef struct {
    uint8_t  base[STAT_COUNT];      /* 0  hp atk def spa spd spe */
    uint8_t  type1, type2;          /* 6  type2 == type1 for mono-type */
    uint8_t  catch_rate;            /* 8  */
    uint8_t  base_exp;              /* 9  */
    uint8_t  growth;                /* 10 GrowthCurve */
    uint8_t  gender_ratio;          /* 11 chance female /255; 255 genderless */
    uint8_t  egg_groups;            /* 12 two nibbles */
    uint8_t  base_friendship;       /* 13 */
    uint8_t  ability1, ability2;    /* 14 */
    uint16_t dex_id;                /* 16 national dex number */
    char     name[SPECIES_NAME_LEN];/* 18 */
    uint8_t  _pad[3];               /* 29 */
} SpeciesInfo;                      /* 32 */

/* ---- Move record. Same contract: 24-byte stride, matches gen_data.py. -- */
#define MOVE_STRIDE   24
#define MOVE_NAME_LEN 13

typedef struct {
    uint8_t type;                   /* 0  */
    uint8_t category;               /* 1  DamageClass */
    uint8_t power;                  /* 2  0 for status/variable-power moves */
    uint8_t accuracy;               /* 3  0 means cannot miss */
    uint8_t pp;                     /* 4  */
    int8_t  priority;               /* 5  */
    uint8_t effect;                 /* 6  effect script id */
    uint8_t effect_chance;          /* 7  percent; 0 = always/none */
    uint8_t target;                 /* 8  */
    char    name[MOVE_NAME_LEN];    /* 9  */
    uint8_t _pad[2];                /* 22 */
} MoveInfo;                         /* 24 */

/* ---- A live Pokemon --------------------------------------------------- *
 * Exactly 64 bytes, and the field order is deliberate rather than logical:
 * every 2-byte field sits at an even offset so the compiler inserts no
 * padding. A power-of-two stride matters because PC box indexing becomes a
 * shift instead of a multiply, and the save format depends on the stride
 * being stable.
 *
 * EXP is three bytes, as in the real games -- Gen IV caps at 1,640,000 which
 * needs 24 bits, and a uint32_t would force 4-byte struct alignment and push
 * the size to 68. The eZ80 has native 24-bit registers, so this is also the
 * natural width on the target. Use pokemon_get_exp/set_exp.
 *
 * Stats are cached rather than derived on demand: a full stat calc per damage
 * step would be painfully slow on an 8-bit ALU. */
#define NICKNAME_LEN 11

typedef struct {
    uint16_t species;           /* 0  */
    uint16_t held_item;         /* 2  */
    uint16_t cur_hp;            /* 4  */
    uint16_t stat[STAT_COUNT];  /* 6  cached; recalc on level/EV change */
    uint16_t move[4];           /* 18 */
    uint16_t ot_id;             /* 26 */
    uint8_t  exp[3];            /* 28 little-endian 24-bit */
    uint8_t  level;             /* 31 */
    uint8_t  iv[STAT_COUNT];    /* 32 */
    uint8_t  ev[STAT_COUNT];    /* 38 */
    uint8_t  pp[4];             /* 44 */
    uint8_t  nature;            /* 48 */
    uint8_t  status;            /* 49 */
    uint8_t  status_counter;    /* 50 sleep turns / toxic counter */
    uint8_t  friendship;        /* 51 */
    uint8_t  flags;             /* 52 bit0 shiny, bit1 is-egg */
    char     nickname[NICKNAME_LEN]; /* 53 */
} Pokemon;                      /* 64 */

#define POKEMON_STRIDE 64

#endif /* CORE_TYPES_H */
