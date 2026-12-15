#ifndef NEURO_VOX_H
#define NEURO_VOX_H

#include <stdint.h>

#define GRID_X 16u
#define GRID_Y 16u
#define GRID_Z 16u
#define GRID_N (GRID_X * GRID_Y * GRID_Z) // 4096 slots = 256 KB

#define ROLE_AIR    0u
#define ROLE_RELAY  1u
#define ROLE_INPUT  2u
#define ROLE_OUTPUT 3u

#define TRAJ_MAX    1024u

// Exact 64-byte cache-line aligned cluster (0 padding in C and GLSL std430)
typedef struct __attribute__((aligned(64))) {
    float    act;            // [0..3]   Activation [-1, 1]
    float    trace;          // [4..7]   Eligibility trace
    float    pred_err;       // [8..11]  Local dopamine-modulated error
    float    energy;         // [12..15] Metabolic energy [0, 1]
    uint32_t w_local_packed; // [16..19] 8x 2-bit ternary weights {-1,0,+1}
    uint32_t w_lat_lo;       // [20..23] 4x int8 shadow weights (slots 0..3)
    uint32_t w_lat_hi;       // [24..27] 4x int8 shadow weights (slots 4..7)
    uint32_t axon_dst0;      // [28..31] Long-range axon 0 flat index (0xFFFFFFFF = none)
    uint32_t axon_dst1;      // [32..35] Long-range axon 1 flat index (0xFFFFFFFF = none)
    float    morph_x;        // [36..39] EMA mean(act)
    float    morph_y;        // [40..43] EMA |act - mean| (info / variance score)
    float    morph_z;        // [44..47] |pred_err|
    uint32_t flags_role;     // [48..51] [1:0]=role, [3:2]=biasTag, [15:8]=biasSh, [31:16]=age
    uint32_t active_mask;    // [52..55] Bitmask of non-zero ternary synapses (bits 0..7)
    uint32_t seed_hash;      // [56..59] Spatial deterministic PRNG state
    uint32_t crc32c;         // [60..63] Integrity word
} NeuroMetaCluster;

_Static_assert(sizeof(NeuroMetaCluster) == 64, "NeuroMetaCluster MUST be 64 bytes!");

typedef struct {
    uint32_t active_count;   // [0] Persistent active clusters
    uint32_t total_born;     // [1] Cumulative neurogenesis
    uint32_t total_pruned;   // [2] Cumulative Centroid O(0) prunes
    uint32_t nan_count;      // [3] Cumulative NaN/Inf guard hits
    uint32_t err_accum_q16;  // [4] Per-window |td| sum (Q16.16)
    uint32_t err_samples;    // [5] Per-window sample count
    uint32_t synapse_count;  // [6] Instantaneous active non-zero ternary synapses
    uint32_t ballot_skipped; // [7] Instantaneous Wave64 O(0) skipped bricks
} NeuroStats;

// Exact 256-byte std430 shared state between 3D dynamic SDF world and the 3D brain
typedef struct {
    float    px, py, pz, yaw;                        // [0..15]
    float    pitch, speed, goal_x, goal_y;           // [16..31]
    float    goal_z, prev_dist, prev_min_sdf, prev_cos_goal; // [32..47]
    float    prev_lC, baseline_r, last_r, last_td;   // [48..63]
    float    err_yaw, err_pitch, err_thr, sim_time;  // [64..79]
    float    cur_sens[12];                           // [80..127]  (9 live 3D sensors + 3 spare)
    float    next_sens[12];                          // [128..175]
    float    next_px, next_py, next_pz, next_yaw;    // [176..191]
    float    next_pitch, next_speed, reward_accum, dist_accum; // [192..207]
    float    min_sdf_accum, z_span_accum, pad0, pad1; // [208..223]
    uint32_t goals_hit, collisions, dyn_collisions, steps_done; // [224..239]
    uint32_t rng_state, traj_count, episode_step, eval_mode;    // [240..255]
} AgentState;

_Static_assert(sizeof(AgentState) == 256, "AgentState MUST be 256 bytes!");

typedef struct {
    float    lr;
    float    growth_thresh;
    float    prune_thresh;
    uint32_t phys_step;
    uint32_t subtick;       // 0..5 = forward settle, 6 = 3-axis dopamine DFA & plasticity
    uint32_t max_clusters;
    uint32_t pad0;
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
    float    pad0;
    float    pad1;
} EnvPush;

#endif
