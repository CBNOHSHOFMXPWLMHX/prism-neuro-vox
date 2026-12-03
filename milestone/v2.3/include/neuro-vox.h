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

#define ARENA_HALF  10.0f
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

// Exact 176-byte std430 shared state between agent_env.comp and the 3D brain
typedef struct {
    float    px, py, heading, speed;                  // [0..15]
    float    goal_x, goal_y, prev_dist, prev_min_sdf; // [16..31]
    float    prev_cos_goal, baseline_r, last_r, last_td; // [32..47]
    float    eps_steer, eps_thr, err_steer, err_thr;  // [48..63]
    float    cur_sens[6];                             // [64..87]
    float    next_sens[6];                            // [88..111]
    float    next_px, next_py, next_heading, next_speed; // [112..127]
    uint32_t goals_hit, collisions, steps_done, rng_state; // [128..143]
    uint32_t traj_count, episode_step, eval_mode, pad0; // [144..159]
    float    reward_accum, dist_accum, min_sdf_accum, pad1; // [160..175]
} AgentState;

_Static_assert(sizeof(AgentState) == 176, "AgentState MUST be 176 bytes!");

typedef struct {
    float    lr;
    float    growth_thresh;
    float    prune_thresh;
    uint32_t phys_step;
    uint32_t subtick;       // 0..5 = forward settle, 6 = dopamine feedback & plasticity
    uint32_t max_clusters;
    uint32_t pad0;
    uint32_t pad1;
} NeuroPush;

typedef struct {
    uint32_t phase;         // 0 = RESET_EPISODE, 1 = ACT_AND_REWARD, 2 = COMMIT_NEXT
    uint32_t phys_step;
    float    eps_scale;
    uint32_t eval_mode;
    float    start_x;
    float    start_y;
    float    start_h;
    uint32_t ep_id;
} EnvPush;

#endif
