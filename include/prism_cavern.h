#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PRISM_CAVERN_MAGIC        0x31564143u /* "CAV1" */
#define CAVERN_BRICK_DIM          8u
#define CAVERN_BRICK_VOXELS       512u        /* 8x8x8 */
#define CAVERN_MAX_BRICKS         2048u       /* ~8.1 MB VRAM total! */
#define CAVERN_HASH_CAP           4096u       /* Open-addressing hash table */
#define CAVERN_MAX_ASPECTS        256u        /* Supports Pack 1 (60), Pack 2 (120), ... */
#define CAVERN_MAX_REACTIONS      128u

#define PHYS_SOLID    (1u << 0)
#define PHYS_FLUID    (1u << 1)
#define PHYS_GAS      (1u << 2)
#define PHYS_FUEL     (1u << 3)
#define PHYS_SUPPORT  (1u << 4)
#define PHYS_PIGMENT  (1u << 5)
#define PHYS_ACOUSTIC (1u << 6)
#define PHYS_MAG      (1u << 7)
#define PHYS_HEAT     (1u << 8)
#define PHYS_SPARK    (1u << 9)
#define PHYS_FAUNA    (1u << 10)
#define PHYS_SILK     (1u << 11)
#define PHYS_PRED     (1u << 12)
#define PHYS_ARMOR    (1u << 13)
#define PHYS_ECHO     (1u << 14)
#define PHYS_FLOOD    (1u << 15)
#define PHYS_ACID     (1u << 16)
#define PHYS_TOOL     (1u << 17)
#define PHYS_HEARTH   (1u << 18)
#define PHYS_REPEL    (1u << 19)
#define PHYS_TRAP     (1u << 20)
#define PHYS_GLASS    (1u << 21)
#define PHYS_EDIBLE   (1u << 22)
#define PHYS_PIEZO    (1u << 23)
#define PHYS_DRAFT    (1u << 24)
#define PHYS_QUAKE    (1u << 25)
#define PHYS_WIRE     (1u << 26)
#define PHYS_QUIET    (1u << 27)
#define PHYS_PIGM     PHYS_PIGMENT
#define PHYS_TOMB     (1u << 28)

#define REACT_BLAST_3x3  (1u << 0)
#define REACT_SOFTEN_HP  (1u << 1)
#define REACT_EMIT_FOOD  (1u << 2)
#define REACT_SUFFOCATE  (1u << 3)

#define REACT_COND_HEAT  0xFF01u
#define REACT_COND_COLD  0xFF02u
#define REACT_COND_SPARK 0xFF03u

/* Packed 8-byte voxel (uvec2 in GLSL std430) */
typedef struct {
    uint8_t mat_id;       /* 0 = Air/Tunnel, 1..60 = Pack #1 Aspects, 61..120 = Pack #2... */
    uint8_t hp_u8;        /* Remaining dig integrity (0..255); reaches 0 -> becomes Air! */
    uint8_t temp_u8;      /* Thermal state (128 = neutral, >180 = hot/fire, <70 = frost) */
    uint8_t gas_moist_u8; /* Low 4b = moisture [0..15] | High 4b = gas/smoke density [0..15] */
    uint8_t light_res_u8; /* Low 4b = biolum/fire glow | High 4b = acoustic/sanctuary resonance boost */
    uint8_t stress_u8;    /* Roof structural load (>210 triggers cave-in!) */
    uint8_t mark_u8;      /* Stigmergy pigment / scent trail left by agents */
    uint8_t flags_u8;     /* bit0=SOLID | bit1=EDIBLE | bit2=HEARTH | bit3=FLAMMABLE | bit4=AGENT_BUILT */
} CavernVoxel;            /* = 8 bytes exact */

typedef struct __attribute__((aligned(16))) {
    int32_t     bx, by, bz;        /* Brick coords in infinite cave space */
    uint32_t    gen_version;       /* Immutable version stamp (v1, v2, v3...) -> ZERO WIPE! */
    uint32_t    discovered_epoch;
    uint32_t    flags;             /* bit0 = ALLOCATED | bit1 = DIRTY_UPLOAD */
    uint32_t    pad[2];
    CavernVoxel vox[CAVERN_BRICK_VOXELS]; /* 4096 bytes */
} CavernBrick;                     /* = 4128 bytes */

/* Data-Driven Physical Aspect Table (32B exact — ZERO hardcoded GLSL if-trees!) */
typedef struct __attribute__((aligned(16))) {
    float    hardness;          /* Dig ticks required (1.0 clay .. 12.0 obsidian) */
    float    dig_energy_cost;   /* Energy burned per dig strike (expensive!) */
    float    dig_fatigue_cost;  /* Fatigue added per dig strike */
    float    thermal_emit;      /* Heat (+) or Chill (-) emitted into neighbors */
    float    edible_kcal;       /* Food energy if consumed (>0 = edible) */
    float    toxicity;          /* Health damage / choke rate */
    float    resonance_boost;   /* Boosts acoustic/sanctuary resonance clarity (e.g., Quartz!) */
    uint32_t phys_flags;        /* SOLID | FLUID | GAS | FUEL | SUPPORT | PIGMENT | ACOUSTIC */
} AspectDef;                    /* = 32 bytes exact */

/* Data-Driven Emergent Physics Reaction Rule (16B exact) */
typedef struct __attribute__((aligned(16))) {
    uint16_t mat_a;             /* Trigger voxel material */
    uint16_t mat_b;             /* Neighbor material or condition (0xFF01=HEAT, 0xFF02=COLD, 0xFF03=SPARK) */
    uint16_t result_mat;        /* New material produced (0 = Air / blasted tunnel!) */
    uint16_t flags;             /* bit0=BLAST_3x3 | bit1=SOFTEN_HP | bit2=EMIT_FOOD | bit3=SUFFOCATE */
    float    prob;              /* Reaction rate per physics tick */
    float    energy_delta;      /* Thermal / kinetic impulse */
} ReactionRule;                 /* = 16 bytes exact */

_Static_assert(sizeof(CavernVoxel)  == 8,    "CavernVoxel must be 8B");
_Static_assert(sizeof(CavernBrick)  == 4128, "CavernBrick must be 4128B");
_Static_assert(sizeof(AspectDef)    == 32,   "AspectDef must be 32B");
_Static_assert(sizeof(ReactionRule) == 16,   "ReactionRule must be 16B");

typedef struct {
    uint32_t     magic;
    uint32_t     current_gen_ver;
    uint32_t     brick_count;
    uint32_t     reaction_count;
    AspectDef    aspects[CAVERN_MAX_ASPECTS];
    ReactionRule reactions[CAVERN_MAX_REACTIONS];
    uint32_t     discovered_mask[8];
    int32_t      brick_hash[CAVERN_HASH_CAP]; /* -1 = empty, >=0 = index in bricks[] */
    CavernBrick  bricks[CAVERN_MAX_BRICKS];
} CavernPool;

void        cavern_init_pack1(CavernPool *pool, uint32_t seed);
void        cavern_register_pack2(AspectDef *A, ReactionRule *R, uint32_t *r_cnt);
const char *cavern_aspect_name(uint32_t mat_id);
int32_t     cavern_lookup_brick_cpu(const CavernPool *pool, int32_t bx, int32_t by, int32_t bz);
uint32_t    cavern_ensure_bricks_near_agents(
                CavernPool *pool,
                uint32_t seed,
                uint32_t epoch_idx,
                const float agent_pos[16][3],
                const uint32_t agent_alive[16]);

#ifdef __cplusplus
}
#endif
