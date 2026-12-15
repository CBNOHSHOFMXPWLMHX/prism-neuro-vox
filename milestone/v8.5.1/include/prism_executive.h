#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// PRISM EXECUTIVE & DEVELOPMENTAL ABI (F1 Gaze | F2 Macro | F3 Dale/Mod | F4 NDP)
// ============================================================================

#define PRISM_FEAT_EXEC_F1F4      (1u << 6)
#define PRISM_NDP_BORN_BIT        (1u << 15) // Stored in NeuroMetaCluster.active_mask[15]

typedef struct __attribute__((aligned(16))) {
    float    gaze_az;          // F1: Active Fovea azimuth offset [-0.65..+0.65] rad
    float    gaze_el;          // F1: Active Fovea elevation offset [-0.38..+0.38] rad
    float    alpha_lock;       // F1: [0..1] fovea stabilization lock
    float    fovea_gain;       // F1: [1.0..1.6] attentional plasticity gain
    float    macro_u[6];       // F2: Active hierarchical Macro-Action motor target
    uint32_t macro_ttl;        // F2: Remaining commitment steps (0..8)
    uint32_t macro_sym;        // F2: Quantized 16-sym Codebook option id
    uint32_t neuromod_s8x4;    // F3: Packed 4x int8 (DA, ACh, NE, 5-HT) in [-127..+127]
    uint32_t macro_commits;    // F2: Cumulative macro-options initiated
    uint32_t macro_aborts;     // F2: Cumulative early aborts on high surprise / neg RPE
    uint32_t ndp_births;       // F4: Cumulative morphogen-guided NDP births (synced at audit)
} PrismExecState;

_Static_assert(sizeof(PrismExecState) == 64, "PrismExecState must be 64B");

struct PrismNeuroCore;
struct PrismVkCtx;

int  prism_exec_init(struct PrismNeuroCore *nc, struct PrismVkCtx *vk, const PrismExecState *init_slot0);
void prism_exec_destroy(struct PrismNeuroCore *nc, void *vk_dev_ptr);
void prism_exec_reset_slot0(struct PrismNeuroCore *nc);
void prism_exec_print_audit(const struct PrismNeuroCore *nc, uint32_t ei_exc, uint32_t ei_inh, uint32_t ndp_cnt);

#ifdef __cplusplus
}
#endif
