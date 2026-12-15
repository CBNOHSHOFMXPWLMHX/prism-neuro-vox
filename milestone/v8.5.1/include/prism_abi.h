#ifndef PRISM_ABI_H
#define PRISM_ABI_H

#include <stdint.h>
#include <vulkan/vulkan.h>

#define PRISM_SWARM_N          16u
#define PRISM_GRID_X           32u
#define PRISM_GRID_Y           32u
#define PRISM_GRID_Z           32u
#define PRISM_GRID_N           (PRISM_GRID_X * PRISM_GRID_Y * PRISM_GRID_Z)
#define PRISM_BRICKS_PER_BRAIN 512u
#define PRISM_SWARM_GRID_N     (PRISM_GRID_N * PRISM_SWARM_N)
#define PRISM_SWARM_MAX_BRICKS (PRISM_BRICKS_PER_BRAIN * PRISM_SWARM_N)

#define PRISM_WORLD_X          32u
#define PRISM_WORLD_Y          32u
#define PRISM_WORLD_Z          16u
#define PRISM_WORLD_N          (PRISM_WORLD_X * PRISM_WORLD_Y * PRISM_WORLD_Z)

#define PRISM_STEP_TICKS       5u
#define PRISM_GROWTH_INTERVAL  32u
#define PRISM_CMD_BATCH_STEPS  8u
#define PRISM_TRAJ_MAX         1024u

#define PRISM_SLOT_FROZEN      (1u << 0)
#define PRISM_SLOT_DREAM       (1u << 1)
#define PRISM_SLOT_NO_GROWTH   (1u << 2)

/* Set 1, binding 1: 64B aligned std430 body state */
typedef struct __attribute__((aligned(16))) {
    float pos_yaw[4];   /* px, py, pz, yaw */
    float att_meta[4];  /* pitch, speed, body_flags, pad0 */
    float emit0[4];     /* x, y, z, gain (gain == 0 -> disabled) */
    float emit1[4];     /* x, y, z, gain (secondary emitter) */
} PrismBodyState;

_Static_assert(sizeof(PrismBodyState) == 64, "PrismBodyState MUST be 64 bytes!");

/* Set 1, binding 2: 32B aligned std430 motor output */
typedef struct __attribute__((aligned(16))) {
    float axis[6];
    float mean_act;
    float surprise;
} PrismMotorOut;

_Static_assert(sizeof(PrismMotorOut) == 32, "PrismMotorOut MUST be 32 bytes!");

/* Set 1, binding 3: 32B aligned std430 neuro control & feedback */
typedef struct __attribute__((aligned(16))) {
    float    reward;
    float    lr;
    float    eps;
    uint32_t context_phase;
    uint32_t slot_flags;
    uint32_t step_seed;
    uint32_t pad0;
    uint32_t pad1;
} PrismNeuroCtrl;

_Static_assert(sizeof(PrismNeuroCtrl) == 32, "PrismNeuroCtrl MUST be 32 bytes!");

typedef struct PrismVkCtx PrismVkCtx;

typedef struct PrismCartridge {
    const char *name;
    int  (*init)(void **cart_ctx, PrismVkCtx *vk, uint32_t world_stage, uint32_t seed, int eval_unseen);
    void (*destroy)(void *cart_ctx, PrismVkCtx *vk);
    void (*bake_world)(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                       float sim_time, uint32_t world_stage, uint32_t mode,
                       uint32_t world_seed, const VkMemoryBarrier *bar);
    void (*reset_episode)(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                          uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                          uint32_t world_stage, uint32_t world_seed, const VkMemoryBarrier *bar);
    void (*step_physics)(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                         uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                         float eps_scale, uint32_t world_stage, uint32_t world_seed,
                         const VkMemoryBarrier *bar);
    void (*reset_exam_metrics)(void *cart_ctx, int is_eval, uint32_t eval_seed, uint32_t out_ep_rng[4]);
    float (*compute_fitness)(void *cart_ctx, uint32_t slot, uint32_t cur_stage, uint32_t exam_steps,
                             uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols);
    void (*print_eval_audit)(void *cart_ctx, PrismVkCtx *vk, const char *label,
                             uint32_t eval_steps, const uint32_t ep_rng[4],
                             uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols,
                             double *out_avg_reward, double *out_avg_clr,
                             const char *render_prefix);
} PrismCartridge;

#endif
