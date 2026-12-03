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

// Exact 64-byte cache-line aligned cluster (0 padding in C and GLSL std430)
typedef struct __attribute__((aligned(64))) {
    float    act;            // [0..3]   Activation [-1, 1]
    float    trace;          // [4..7]   Eligibility trace
    float    pred_err;       // [8..11]  Local predictive error
    float    energy;         // [12..15] Metabolic energy [0, 1]
    uint32_t w_local_packed; // [16..19] 8x 2-bit ternary weights {-1,0,+1}: 6 local + 2 axons
    uint32_t w_lat_lo;       // [20..23] 4x int8 shadow weights (-X, +X, -Y, +Y)
    uint32_t w_lat_hi;       // [24..27] 4x int8 shadow weights (-Z, +Z, axon0, axon1)
    uint32_t axon_dst0;      // [28..31] Long-range axon 0 flat index (0xFFFFFFFF = none)
    uint32_t axon_dst1;      // [32..35] Long-range axon 1 flat index (0xFFFFFFFF = none)
    float    morph_x;        // [36..39] Morphogen gradient X
    float    morph_y;        // [40..43] Morphogen gradient Y
    float    morph_z;        // [44..47] Morphogen gradient Z
    uint32_t flags_role;     // [48..51] bits[1:0]=role, bits[31:16]=age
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
    uint32_t err_accum_q16;  // [4] Per-step output |error| sum (Q16.16)
    uint32_t err_samples;    // [5] Per-step output sample count
    uint32_t synapse_count;  // [6] Per-step active non-zero ternary synapses
    uint32_t ballot_skipped; // [7] Per-step Wave64 O(0) skipped bricks
} NeuroStats;

typedef struct {
    float    in0;
    float    in1;
    float    target_out;
    float    lr;
    float    growth_thresh;
    float    prune_thresh;
    uint32_t step_idx;
    uint32_t max_clusters;
} NeuroPush;

#endif
