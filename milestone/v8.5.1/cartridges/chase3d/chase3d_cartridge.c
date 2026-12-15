#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "prism_abi.h"
#include "prism_engine.h"

#ifndef SHADER_DIR
#define SHADER_DIR "build/spv"
#endif

#define VK_CHECK(x) do { VkResult vk_err_ = (x); if (vk_err_ != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at %s:%d\n", vk_err_, __FILE__, __LINE__); exit(1); } } while (0)

typedef struct __attribute__((aligned(16))) {
    float    pos_yaw[4];
    float    att_vel[4];
    float    prey_pos[4];
    float    hunter_pos[4];
    float    reward_accum;
    float    min_sdf_accum;
    uint32_t captures;
    uint32_t caught_count;
    uint32_t wall_cols;
    uint32_t step_in_ep;
    uint32_t pad0;
    uint32_t pad1;
} ChaseAgent;

_Static_assert(sizeof(ChaseAgent) == 96, "ChaseAgent MUST be 96 bytes!");

typedef struct {
    uint32_t stage, world_seed;
} WorldChasePC;

typedef struct {
    uint32_t stage, step_id, ep_seed, mode;
    float    eps_scale, base_lr;
    uint32_t exam_half;
} ChasePC;

typedef struct {
    VkBuffer       bufAgents;
    VkDeviceMemory memAgents;
    ChaseAgent    *ch;

    VkDescriptorSetLayout dslEnv, dslWorld;
    VkDescriptorPool      dpCart;
    VkDescriptorSet       dsEnv, dsWorld;
    VkPipelineLayout      plEnv, plWorld;
    VkShaderModule        smEnv, smWorld;
    VkPipeline            pipeEnv, pipeWorld;

    int      eval_unseen;
    uint32_t seed;
    uint32_t train_phase;
} Chase3dCtx;

static int chase3d_init(void **out_ctx, PrismVkCtx *vk, uint32_t world_stage, uint32_t seed, int eval_unseen) {
    (void)world_stage;
    Chase3dCtx *cc = (Chase3dCtx *)calloc(1, sizeof(Chase3dCtx));
    if (!cc) return 0;
    cc->eval_unseen = eval_unseen;
    cc->seed = seed;
    cc->train_phase = 1u;

    prism_vk_create_buf(vk->dev, vk->pd, sizeof(ChaseAgent) * PRISM_SWARM_N,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &cc->bufAgents, &cc->memAgents);
    void *pCh;
    VK_CHECK(vkMapMemory(vk->dev, cc->memAgents, 0, sizeof(ChaseAgent) * PRISM_SWARM_N, 0, &pCh));
    cc->ch = (ChaseAgent *)pCh;
    memset(cc->ch, 0, sizeof(ChaseAgent) * PRISM_SWARM_N);

    VkDescriptorSetLayoutBinding bndE[1] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo dslciE = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = bndE
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciE, NULL, &cc->dslEnv));

    VkDescriptorSetLayoutCreateInfo dslciW = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 0, .pBindings = NULL
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciW, NULL, &cc->dslWorld));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps
    };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &cc->dpCart));

    VkDescriptorSetLayout lays[2] = { cc->dslEnv, cc->dslWorld };
    VkDescriptorSet dsets[2];
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = cc->dpCart, .descriptorSetCount = 2, .pSetLayouts = lays
    };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, dsets));
    cc->dsEnv = dsets[0];
    cc->dsWorld = dsets[1];

    VkDescriptorBufferInfo biCh = { cc->bufAgents, 0, sizeof(ChaseAgent) * PRISM_SWARM_N };
    VkWriteDescriptorSet wd = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = cc->dsEnv, .dstBinding = 0, .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biCh
    };
    vkUpdateDescriptorSets(vk->dev, 1, &wd, 0, NULL);

    VkDescriptorSetLayout laysE[2] = { cc->dslEnv, vk->dslBus };
    VkPushConstantRange pcrE = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ChasePC) };
    VkPipelineLayoutCreateInfo plciE = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = laysE, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrE
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciE, NULL, &cc->plEnv));

    VkDescriptorSetLayout laysW[2] = { cc->dslWorld, vk->dslBus };
    VkPushConstantRange pcrW = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldChasePC) };
    VkPipelineLayoutCreateInfo plciW = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = laysW, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrW
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciW, NULL, &cc->plWorld));

    cc->smEnv   = prism_vk_load_spv(vk->dev, SHADER_DIR "/chase3d/chase_env.spv");
    cc->smWorld = prism_vk_load_spv(vk->dev, SHADER_DIR "/chase3d/world_chase.spv");

    VkComputePipelineCreateInfo cpci[2] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = cc->smEnv,   .pName = "main" }, .layout = cc->plEnv },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = cc->smWorld, .pName = "main" }, .layout = cc->plWorld }
    };
    VkPipeline pipes[2];
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));
    cc->pipeEnv   = pipes[0];
    cc->pipeWorld = pipes[1];

    *out_ctx = cc;
    return 1;
}

static void chase3d_destroy(void *cart_ctx, PrismVkCtx *vk) {
    Chase3dCtx *cc = (Chase3dCtx *)cart_ctx;
    if (!cc) return;
    vkDestroyPipeline(vk->dev, cc->pipeEnv, NULL);
    vkDestroyPipeline(vk->dev, cc->pipeWorld, NULL);
    vkDestroyPipelineLayout(vk->dev, cc->plEnv, NULL);
    vkDestroyPipelineLayout(vk->dev, cc->plWorld, NULL);
    vkDestroyShaderModule(vk->dev, cc->smEnv, NULL);
    vkDestroyShaderModule(vk->dev, cc->smWorld, NULL);
    vkDestroyDescriptorPool(vk->dev, cc->dpCart, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, cc->dslEnv, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, cc->dslWorld, NULL);
    vkUnmapMemory(vk->dev, cc->memAgents);
    vkDestroyBuffer(vk->dev, cc->bufAgents, NULL);
    vkFreeMemory(vk->dev, cc->memAgents, NULL);
    free(cc);
}

static uint32_t resolve_chase_seed(const Chase3dCtx *cc, uint32_t world_seed) {
    if (world_seed & 0x80000000u) {
        uint32_t ep = world_seed & 3u;
        return cc->eval_unseen ? (9101u + ep) : (101u + ep);
    }
    return world_seed;
}

static void chase3d_bake_world(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                               float sim_time, uint32_t world_stage, uint32_t mode,
                               uint32_t world_seed, const VkMemoryBarrier *bar) {
    (void)sim_time;
    if (mode != 0u) return; /* chase3d static geometry has no per-tick voxel delta */
    Chase3dCtx *cc = (Chase3dCtx *)cart_ctx;
    WorldChasePC wpc = {
        .stage = world_stage,
        .world_seed = resolve_chase_seed(cc, world_seed)
    };
    VkDescriptorSet sets[2] = { cc->dsWorld, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cc->pipeWorld);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cc->plWorld, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, cc->plWorld, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldChasePC), &wpc);
    vkCmdDispatch(cmd, 8, 8, 4);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void chase3d_reset_episode(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                  uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                  uint32_t world_stage, uint32_t world_seed, const VkMemoryBarrier *bar) {
    (void)ep_id;
    Chase3dCtx *cc = (Chase3dCtx *)cart_ctx;
    cc->train_phase = 1u;
    ChasePC cpc = {
        .stage = world_stage,
        .step_id = phys_step,
        .ep_seed = resolve_chase_seed(cc, world_seed),
        .mode = 1u,
        .eps_scale = 0.0f,
        .base_lr = 0.0f,
        .exam_half = (eval_mode != 0u) ? 1u : 0u
    };
    VkDescriptorSet sets[2] = { cc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, cc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ChasePC), &cpc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void chase3d_step_physics(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                 uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                 float eps_scale, uint32_t world_stage, uint32_t world_seed,
                                 const VkMemoryBarrier *bar) {
    (void)ep_id;
    Chase3dCtx *cc = (Chase3dCtx *)cart_ctx;
    if (eval_mode == 0u) {
        if (cc->train_phase == 2u) {
            cc->train_phase = 1u;
            return;
        }
        cc->train_phase = 2u;
    }
    uint32_t exam_half = (eval_mode != 0u || eps_scale == 0.0f) ? 1u : 0u;
    ChasePC cpc = {
        .stage = world_stage,
        .step_id = phys_step,
        .ep_seed = resolve_chase_seed(cc, world_seed),
        .mode = 0u,
        .eps_scale = eps_scale,
        .base_lr = 0.25f,
        .exam_half = exam_half
    };
    VkDescriptorSet sets[2] = { cc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, cc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ChasePC), &cpc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void chase3d_reset_exam_metrics(void *cart_ctx, int is_eval, uint32_t eval_seed, uint32_t out_ep_rng[4]) {
    Chase3dCtx *cc = (Chase3dCtx *)cart_ctx;
    if (is_eval) {
        memset(cc->ch, 0, sizeof(ChaseAgent) * PRISM_SWARM_N);
        if (out_ep_rng) {
            for (uint32_t e = 0u; e < 4u; ++e) out_ep_rng[e] = eval_seed + e;
        }
    } else {
        for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
            cc->ch[i].reward_accum = 0.0f;
            cc->ch[i].min_sdf_accum = 0.0f;
            cc->ch[i].captures = 0u;
            cc->ch[i].caught_count = 0u;
            cc->ch[i].wall_cols = 0u;
        }
    }
}

static float chase3d_compute_fitness(void *cart_ctx, uint32_t slot, uint32_t cur_stage, uint32_t exam_steps,
                                     uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols) {
    (void)cur_stage;
    Chase3dCtx *cc = (Chase3dCtx *)cart_ctx;
    const ChaseAgent *a = &cc->ch[slot];
    if (out_goals)    *out_goals    = a->captures;
    if (out_cols)     *out_cols     = a->wall_cols + a->caught_count;
    if (out_dyn_cols) *out_dyn_cols = a->caught_count;

    float avg_clr = a->min_sdf_accum / (float)(exam_steps > 0u ? exam_steps : 512u);
    float cap_gate = (a->captures >= 2u) ? 1.0f : (0.25f * (float)a->captures);
    return a->reward_accum
         + 180.0f * (float)a->captures
         + fminf(avg_clr, 1.8f) * 60.0f * cap_gate
         - 2.20f  * (float)a->wall_cols
         - 90.0f  * (float)a->caught_count;
}

static void chase3d_print_eval_audit(void *cart_ctx, PrismVkCtx *vk, const char *label,
                                     uint32_t eval_steps, const uint32_t ep_rng[4],
                                     uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols,
                                     double *out_avg_reward, double *out_avg_clr,
                                     const char *render_prefix) {
    (void)vk; (void)ep_rng; (void)render_prefix;
    Chase3dCtx *cc = (Chase3dCtx *)cart_ctx;
    const ChaseAgent *a = &cc->ch[0];
    uint32_t tot_cols = a->wall_cols + a->caught_count;
    double ar = (double)a->reward_accum / (double)eval_steps;
    double ac = (double)a->min_sdf_accum / (double)eval_steps;
    if (out_goals)      *out_goals = a->captures;
    if (out_cols)       *out_cols = tot_cols;
    if (out_dyn_cols)   *out_dyn_cols = a->caught_count;
    if (out_avg_reward) *out_avg_reward = ar;
    if (out_avg_clr)    *out_avg_clr = ac;

    printf("[%s] Chase3D 4-Ep Eval (%u steps, lr=0, eps=0) | Captures=%u | Caught=%u | WallCols=%u | AvgReward=%+.3f | AvgClr=%.2f\n",
           label, eval_steps, a->captures, a->caught_count, a->wall_cols, ar, ac);
}

const PrismCartridge PRISM_CARTRIDGE_CHASE3D = {
    .name = "chase3d",
    .init = chase3d_init,
    .destroy = chase3d_destroy,
    .bake_world = chase3d_bake_world,
    .reset_episode = chase3d_reset_episode,
    .step_physics = chase3d_step_physics,
    .reset_exam_metrics = chase3d_reset_exam_metrics,
    .compute_fitness = chase3d_compute_fitness,
    .print_eval_audit = chase3d_print_eval_audit
};
