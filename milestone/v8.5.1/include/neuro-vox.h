#ifndef NEURO_VOX_H
#define NEURO_VOX_H

#include <stdint.h>

#define GRID_X 32u
#define GRID_Y 32u
#define GRID_Z 32u
#define GRID_N (GRID_X * GRID_Y * GRID_Z) // 32,768 slots = 2 MB per brain

#define BRICKS_PER_BRAIN 512u             // 8 x 8 x 8 bricks of 4x4x4
#define SWARM_N          16u
#define SWARM_GRID_N     (GRID_N * SWARM_N) // 524,288 slots = 32 MB VRAM
#define SWARM_MAX_BRICKS (BRICKS_PER_BRAIN * SWARM_N) // 8,192 bricks = 32 KB

#define STEP_TICKS       5u     // Нечётное (5 или 7): HotA -> ... -> HotB без гонок!
#define GROWTH_INTERVAL  32u    // Рост/прунинг + пересборка ActiveBricks раз в 32 шага
#define CMD_BATCH_STEPS  16u    // 16 физ-шага в одном VkCommandBuffer (без риска TDR!)

// 16-байтный StepCache (uvec4): читается в neuro_step_hot, пишется ТОЛЬКО в neuro_learn/growth
typedef struct __attribute__((aligned(16))) {
    uint32_t w_local_packed; // [0..3]
    uint32_t flags_role;     // [4..7]
    uint32_t axons_packed;   // [8..11] [15:0]=axon_dst0 (0xFFFF=none), [31:16]=axon_dst1
    uint32_t seed_hash;      // [12..15]
} StepCacheNode;

_Static_assert(sizeof(StepCacheNode) == 16, "StepCacheNode MUST be 16 bytes!");

// Стандартная VkDispatchIndirectCommand (16 байт, binding = 5)
typedef struct {
    uint32_t x; // Кол-во живых кирпичей (атомарно набивается в neuro_morpho.comp!)
    uint32_t y; // Всегда 1
    uint32_t z; // Всегда 1
    uint32_t pad;
} IndirectDispatchBuf;

typedef struct {
    uint32_t src_idx[16];  // Из какого чемпиона клонировать слот i (если == i -> элита, не трогаем!)
    uint32_t mut_seed;     // Рандом-сид мутации для этого поколения
    uint32_t gen_id;
    uint32_t pad0, pad1;
} MitosisPush;

#define ROLE_AIR    0u
#define ROLE_RELAY  1u
#define ROLE_INPUT  2u
#define ROLE_OUTPUT 3u

#define TRAJ_MAX    1024u

// Exact 64-byte cache-line aligned cluster (0 padding in C and GLSL std430)
// For ROLE_INPUT (Living Eye):
//   act            = live stimulus (Rod: [-1..0], Cone: [0..+1])
//   trace          = local 1-step-ahead prediction pred_next
//   pred_err       = local Surprise (real_stim - prev_pred)
//   w_local_packed = [7:0]=int8 az_q, [15:8]=int8 el_q, [23:16]=eye_flags (b0:mode, b1:anchor), [31:24]=int8 prev_act_q
//   w_lat_lo       = 4x int8 local predictor weights (w_self, w_dact, w_yaw, w_pitch)
//   w_lat_hi       = [7:0]=int8 w_thr, [15:8]=int8 w_bias
typedef struct __attribute__((aligned(64))) {
    float    act;            // [0..3]
    float    trace;          // [4..7]
    float    pred_err;       // [8..11]
    float    energy;         // [12..15]
    uint32_t w_local_packed; // [16..19]
    uint32_t w_lat_lo;       // [20..23]
    uint32_t w_lat_hi;       // [24..27]
    uint32_t axon_dst0;      // [28..31]
    uint32_t axon_dst1;      // [32..35]
    float    morph_x;        // [36..39] EMA mean(act)
    float    morph_y;        // [40..43] EMA |act - mean| (info / variance)
    float    morph_z;        // [44..47] EMA |pred_err| (persistent Surprise / error)
    uint32_t flags_role;     // [48..51] [1:0]=role, [3:2]=biasTag, [15:8]=biasSh, [31:16]=age
    uint32_t active_mask;    // [52..55]
    uint32_t seed_hash;      // [56..59]
    uint32_t crc32c;         // [60..63]
} NeuroMetaCluster;

_Static_assert(sizeof(NeuroMetaCluster) == 64, "NeuroMetaCluster MUST be 64 bytes!");

typedef struct {
    uint32_t active_count;       // [0] Total active clusters
    uint32_t total_born;         // [1] Cumulative neurogenesis (relays + eyes)
    uint32_t total_pruned;       // [2] Cumulative Centroid O(0) prunes
    uint32_t nan_count;          // [3] Cumulative NaN/Inf guard hits
    uint32_t err_accum_q16;      // [4] Per-window |td| sum (Q16.16)
    uint32_t err_samples;        // [5] Per-window sample count
    uint32_t synapse_count;      // [6] Instantaneous active non-zero ternary synapses
    uint32_t ballot_skipped;     // [7] Instantaneous Wave64 O(0) skipped bricks
    uint32_t eye_count;          // [8] Live organic sensory receptors (ROLE_INPUT)
    uint32_t surprise_accum_q16; // [9] Per-window local eye Surprise sum (Q16.16)
    uint32_t surprise_samples;   // [10] Per-window eye Surprise sample count
    uint32_t eyes_born;          // [11] Cumulative sensory mitosis events
} NeuroStats;

_Static_assert(sizeof(NeuroStats) == 48, "NeuroStats MUST be 48 bytes!");

// Compact 160-byte std430 shared state (0 sensor arrays! All vision lives inside Pool!)
typedef struct {
    float    px, py, pz, yaw;                                  // [0..15]
    float    pitch, speed, goal_x, goal_y;                     // [16..31]
    float    goal_z, prev_dist, prev_min_sdf, prev_cos_goal;   // [32..47]
    float    pred_surprise_ema, baseline_r, last_r, last_td;   // [48..63]
    float    err_yaw, err_pitch, err_thr, sim_time;            // [64..79]
    float    next_px, next_py, next_pz, next_yaw;              // [80..95]
    float    next_pitch, next_speed, reward_accum, dist_accum; // [96..111]
    float    min_sdf_accum, dream_energy_accum, pad0, pad1;    // [112..127]
    uint32_t goals_hit, collisions, dyn_collisions, steps_done;// [128..143]
    uint32_t rng_state, traj_count, episode_step, eval_mode;   // [144..159]
} AgentState;

_Static_assert(sizeof(AgentState) == 160, "AgentState MUST be 160 bytes!");

typedef struct {
    float    lr;
    float    growth_thresh;
    float    prune_thresh;
    uint32_t phys_step;
    uint32_t subtick;       // 0 = parallel eye raymarch + 0-lag pred learn, 1..4 = DAG, 5 = pred_next, 6 = DFA
    uint32_t max_clusters;
    uint32_t dream_mode;    // 0 = awake, 1 = closed-loop REM dream across sensory veins
    uint32_t pad1;
} NeuroPush;

typedef struct {
    uint32_t phase;         // 0 = RESET_EPISODE, 1 = ACT_AND_REWARD, 2 = COMMIT_NEXT
    uint32_t phys_step;
    uint32_t eval_mode;
    uint32_t ep_id;
    float    eps_scale;
    float    start_x;
    float    start_y;
    float    start_z;
    float    start_yaw;
    float    start_pitch;
    uint32_t world_stage;
    uint32_t world_seed;
} EnvPush;

#define WORLD_X 32u
#define WORLD_Y 32u
#define WORLD_Z 16u
#define WORLD_N (WORLD_X * WORLD_Y * WORLD_Z) // 16384 uints = 64 KB

typedef struct {
    float    sim_time;
    uint32_t world_stage;
    uint32_t mode, world_seed; // mode=0: bake WorldStatic + copy WorldPack; mode=1: Stage 2 delta
} WorldPush;

#define PNV_MAGIC 0x31564E50u // "PNV1"
typedef struct {
    uint32_t magic;
    uint32_t version;        // 550 = v5.5 Leviathan 32^3
    uint32_t grid_x, grid_y, grid_z;
    uint32_t lifetime_steps; // Общий накопленный возраст организма!
    uint32_t seed;
    uint32_t reserved;
} PnvHeader;

#endif
