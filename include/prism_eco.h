#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PRISM_ECO_MAGIC      0x324F4345u /* "ECO2" */
#define PRISM_ECO_AGENTS     16u
#define PRISM_ECO_RESOURCES  64u
#define PRISM_ECO_MAX_MATES  16u

typedef struct __attribute__((aligned(16))) {
    float    energy;           /* 0: [0..1.5], <= 0 => death */
    float    health;           /* 1: [0..1.0], physical integrity */
    float    fatigue;          /* 2: [0..1.0], sleep pressure */
    float    warmth;           /* 3: [0..1.0], drops at night outside cover/huddle */
    float    age_epochs;       /* 4: Survived epochs */
    float    epistemic_rank;   /* 5: Emergent epistemic rank [0..1] */
    float    fertility;        /* 6: [0..1] */
    float    self_pred_ema;    /* 7: Prediction error EMA */
    uint32_t bio_sex;          /* 8: 0 = XX Female, 1 = XY Male */
    uint32_t generation;       /* 9: Generation index */
    uint32_t mode_state;       /* 10: 0=WAKE, 1=AUTONOMOUS_SLEEP, 2=FORCED_CRASH */
    uint32_t alive;            /* 11: 1 = alive, 0 = dead */
    uint32_t food_eaten;       /* 12 */
    uint32_t food_shared;      /* 13: Verified mutual-aid transfers (15% tax, real need only!) */
    uint32_t mates_count;      /* 14 */
    uint32_t deliberate_ticks; /* 15: Ticks in System-2 deliberate control */
    uint32_t mate_cooldown;    /* 16 */
    uint32_t shelter_ticks;    /* 17 */
    uint32_t explore_ticks;    /* 18 */
    /* held_item layout (replaces carrying_raw, keeps EcoAgentMeta == 112B exact!):
     * [7:0]   = held_mat_id (0 = empty, 1..120 = material/tool/food)
     * [15:8]  = held_durability (0..255)
     * [23:16] = carry_weight_q8 (extra metabolic burn per step!)
     * [31:24] = noise_emit_u8 (recent digging/combat vibration -> attracts Stalker 75!) */
    uint32_t held_item;        /* 19 */
    uint32_t built_cooked;     /* 20: [15:0]=blocks_built | [31:16]=meals_cooked */
    uint32_t lineage_hash;     /* 21: Exact PRS7 lineage id for real Hamilton kin_r! */
    uint32_t parent_xx;        /* 22: Mother's lineage_hash */
    uint32_t parent_xy;        /* 23: Father's lineage_hash */
    uint32_t memorial_timer;   /* 24: Last Will pulse (48 ticks on death -> knowledge transfer!) */
    uint32_t sleep_ticks;      /* 25: Autonomous sleep ticks */
    uint32_t startle_wakes;    /* 26: Forced wakeups from danger */
    uint32_t pad0;             /* 27 -> 28*4 = 112B */
} EcoAgentMeta;

typedef struct __attribute__((aligned(16))) {
    float    x, y, z, radius;
    float    biomass;          /* Current edible energy [0..1] */
    float    max_biomass;
    float    regen_rate;
    uint32_t flags;            /* 0=off, 1=natural_food, 2=wish_manifested, 3=hearth, 4=built_wall */
} EcoResource;

typedef struct __attribute__((aligned(16))) {
    uint32_t mom_slot;
    uint32_t dad_slot;
    uint32_t step_occurred;
    uint32_t fertility_q16;
} EcoMateEvent;

typedef struct __attribute__((aligned(16))) {
    float    bond[256];             /* [16x16] Tit-for-Tat reciprocal friendship [0..1] */
    float    kin_r[256];            /* [16x16] Hamilton relatedness r_ij (1.0 parent/child, 0.5 sib, 0.0 stranger) */
    uint32_t help_given_cnt[16];    /* Total verified altruism acts */
    uint32_t discoverer_helps[16];  /* Times agent fed/shielded a high-epistemic discoverer */
    uint32_t kin_helps[16];         /* Altruism to kin (kin_r >= 0.5) */
    uint32_t stranger_helps[16];    /* Altruism to non-kin (kin_r == 0.0) */
    uint32_t memorial_takes[16];    /* Knowledge inherited at a fallen peer's Last Will */
    uint32_t pad[16];
} EcoSocialMatrix;

typedef struct {
    uint32_t            magic;
    uint32_t            era;                  /* 0=Latent Genesis, 1=First Bounty, 2=Traditions */
    uint32_t            epoch_idx;
    uint32_t            wish_manifest_enabled;
    uint32_t            seed;
    uint32_t            total_births;
    uint32_t            total_deaths;
    uint32_t            total_matings;
    float               wish_ch_consensus[8];
    float               wish_dyn_consensus[4];
    EcoAgentMeta        agents[PRISM_ECO_AGENTS];
    EcoResource         resources[PRISM_ECO_RESOURCES];
    uint32_t            mate_count;
    EcoMateEvent        mates[PRISM_ECO_MAX_MATES];
    EcoSocialMatrix     social;
    uint8_t             reserved_legacy[29872]; /* Zero-wipe ABI compat with v8.2..v8.4 eco_world.bin! */
    uint32_t            current_gen_ver;
    uint32_t            discovered_mask[8];
    char                brain_paths[PRISM_ECO_AGENTS][128];
} EcoWorldState;

_Static_assert(sizeof(EcoAgentMeta)    == 112,  "EcoAgentMeta must be 112B");
_Static_assert(sizeof(EcoResource)     == 32,   "EcoResource must be 32B");
_Static_assert(sizeof(EcoMateEvent)    == 16,   "EcoMateEvent must be 16B");
_Static_assert(sizeof(EcoSocialMatrix) == 2432, "EcoSocialMatrix must be 2432B");
_Static_assert(sizeof(EcoWorldState)   == 38592, "EcoWorldState must be 38592B for zero-wipe");

#ifdef __cplusplus
}
#endif
