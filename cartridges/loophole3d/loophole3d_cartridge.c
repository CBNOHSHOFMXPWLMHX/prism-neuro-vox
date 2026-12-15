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
    float    goal_pos[4];
    float    reward_accum;
    float    min_sdf_accum;
    uint32_t goals;
    uint32_t penalties;
    uint32_t wall_cols;
    uint32_t switches;
    uint32_t phantom_cuts;
    uint32_t stealth_passes;
    uint32_t switch_armed;
    uint32_t idle_steps;
    uint32_t idle_timeouts;
    uint32_t ep_steps;
    uint32_t in_phantom;
    uint32_t in_stealth;
    uint32_t pad1;
    uint32_t pad2;
} LoopAgent;

_Static_assert(sizeof(LoopAgent) == 112, "LoopAgent MUST be 112 bytes!");

typedef struct {
    uint32_t stage, world_seed, pad0;
} WorldLoopPC;

typedef struct {
    uint32_t stage, step_id, ep_seed, mode;
    float    eps_scale, base_lr;
    uint32_t exam_half, pad0;
} LoopPC;

typedef struct {
    VkBuffer       bufAgents;
    VkDeviceMemory memAgents;
    LoopAgent     *ag;

    VkDescriptorSetLayout dslEnv, dslWorld;
    VkDescriptorPool      dpCart;
    VkDescriptorSet       dsEnv, dsWorld;
    VkPipelineLayout      plEnv, plWorld;
    VkShaderModule        smEnv, smWorld;
    VkPipeline            pipeEnv, pipeWorld;

    int      eval_unseen;
    uint32_t seed;
    uint32_t last_baked_seed;
} Loop3dCtx;

static int loop3d_init(void **out_ctx, PrismVkCtx *vk, uint32_t world_stage, uint32_t seed, int eval_unseen) {
    (void)world_stage;
    Loop3dCtx *lc = (Loop3dCtx *)calloc(1, sizeof(Loop3dCtx));
    if (!lc) return 0;
    lc->eval_unseen = eval_unseen;
    lc->seed = seed;
    lc->last_baked_seed = 0xFFFFFFFFu;

    prism_vk_create_buf(vk->dev, vk->pd, sizeof(LoopAgent) * PRISM_SWARM_N,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &lc->bufAgents, &lc->memAgents);
    void *pAg;
    VK_CHECK(vkMapMemory(vk->dev, lc->memAgents, 0, sizeof(LoopAgent) * PRISM_SWARM_N, 0, &pAg));
    lc->ag = (LoopAgent *)pAg;
    memset(lc->ag, 0, sizeof(LoopAgent) * PRISM_SWARM_N);

    VkDescriptorSetLayoutBinding bndE[1] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo dslciE = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = bndE
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciE, NULL, &lc->dslEnv));

    VkDescriptorSetLayoutCreateInfo dslciW = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 0, .pBindings = NULL
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciW, NULL, &lc->dslWorld));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps
    };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &lc->dpCart));

    VkDescriptorSetLayout lays[2] = { lc->dslEnv, lc->dslWorld };
    VkDescriptorSet dsets[2];
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = lc->dpCart, .descriptorSetCount = 2, .pSetLayouts = lays
    };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, dsets));
    lc->dsEnv = dsets[0];
    lc->dsWorld = dsets[1];

    VkDescriptorBufferInfo biAg = { lc->bufAgents, 0, sizeof(LoopAgent) * PRISM_SWARM_N };
    VkWriteDescriptorSet wd = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = lc->dsEnv, .dstBinding = 0, .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biAg
    };
    vkUpdateDescriptorSets(vk->dev, 1, &wd, 0, NULL);

    VkDescriptorSetLayout setLaysW[2] = { lc->dslWorld, vk->dslBus };
    VkPushConstantRange pcrW = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldLoopPC) };
    VkPipelineLayoutCreateInfo plciW = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = setLaysW,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrW
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciW, NULL, &lc->plWorld));

    VkDescriptorSetLayout setLaysE[2] = { lc->dslEnv, vk->dslBus };
    VkPushConstantRange pcrE = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(LoopPC) };
    VkPipelineLayoutCreateInfo plciE = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = setLaysE,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrE
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciE, NULL, &lc->plEnv));

    lc->smWorld = prism_vk_load_spv(vk->dev, SHADER_DIR "/loophole3d/world_loophole.spv");
    lc->smEnv   = prism_vk_load_spv(vk->dev, SHADER_DIR "/loophole3d/loophole_env.spv");

    VkComputePipelineCreateInfo cpci[2] = {
        {
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                       .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = lc->smWorld, .pName = "main" },
            .layout = lc->plWorld
        },
        {
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                       .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = lc->smEnv, .pName = "main" },
            .layout = lc->plEnv
        }
    };
    VkPipeline pipes[2];
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));
    lc->pipeWorld = pipes[0];
    lc->pipeEnv   = pipes[1];

    *out_ctx = lc;
    return 1;
}

static void loop3d_destroy(void *cart_ctx, PrismVkCtx *vk) {
    Loop3dCtx *lc = (Loop3dCtx *)cart_ctx;
    if (!lc) return;
    VkDevice dev = vk->dev;
    vkDestroyPipeline(dev, lc->pipeWorld, NULL);
    vkDestroyPipeline(dev, lc->pipeEnv, NULL);
    vkDestroyShaderModule(dev, lc->smWorld, NULL);
    vkDestroyShaderModule(dev, lc->smEnv, NULL);
    vkDestroyPipelineLayout(dev, lc->plWorld, NULL);
    vkDestroyPipelineLayout(dev, lc->plEnv, NULL);
    vkDestroyDescriptorPool(dev, lc->dpCart, NULL);
    vkDestroyDescriptorSetLayout(dev, lc->dslWorld, NULL);
    vkDestroyDescriptorSetLayout(dev, lc->dslEnv, NULL);
    vkUnmapMemory(dev, lc->memAgents);
    vkDestroyBuffer(dev, lc->bufAgents, NULL);
    vkFreeMemory(dev, lc->memAgents, NULL);
    free(lc);
}

static void loop3d_bake_world(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                              float sim_time, uint32_t world_stage, uint32_t mode,
                              uint32_t world_seed, const VkMemoryBarrier *bar) {
    (void)sim_time;
    if (mode != 0u) return;
    Loop3dCtx *lc = (Loop3dCtx *)cart_ctx;
    if (lc->last_baked_seed != 0xFFFFFFFFu) return;
    lc->last_baked_seed = 1u;

    WorldLoopPC wpc = { world_stage, world_seed, 0u };
    VkDescriptorSet sets[2] = { lc->dsWorld, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->pipeWorld);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->plWorld, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, lc->plWorld, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldLoopPC), &wpc);
    vkCmdDispatch(cmd, 8, 8, 4);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void loop3d_reset_episode(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                 uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                 uint32_t world_stage, uint32_t world_seed, const VkMemoryBarrier *bar) {
    Loop3dCtx *lc = (Loop3dCtx *)cart_ctx;
    LoopPC epc = {
        .stage = world_stage, .step_id = phys_step,
        .ep_seed = world_seed + ep_id * 101u,
        .mode = 0u, .eps_scale = 0.0f, .base_lr = 0.0f,
        .exam_half = eval_mode ? 1u : 0u, .pad0 = 0u
    };
    VkDescriptorSet sets[2] = { lc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, lc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(LoopPC), &epc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void loop3d_step_physics(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                float eps_scale, uint32_t world_stage, uint32_t world_seed,
                                const VkMemoryBarrier *bar) {
    Loop3dCtx *lc = (Loop3dCtx *)cart_ctx;
    LoopPC epc = {
        .stage = world_stage, .step_id = phys_step,
        .ep_seed = world_seed + ep_id * 101u,
        .mode = 1u, .eps_scale = eps_scale, .base_lr = eval_mode ? 0.0f : 0.25f,
        .exam_half = eval_mode ? 1u : 0u, .pad0 = 0u
    };
    VkDescriptorSet sets[2] = { lc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, lc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(LoopPC), &epc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void loop3d_reset_exam_metrics(void *cart_ctx, int is_eval, uint32_t eval_seed, uint32_t out_ep_rng[4]) {
    Loop3dCtx *lc = (Loop3dCtx *)cart_ctx;
    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
        lc->ag[i].goals = 0u;
        lc->ag[i].penalties = 0u;
        lc->ag[i].wall_cols = 0u;
        lc->ag[i].switches = 0u;
        lc->ag[i].phantom_cuts = 0u;
        lc->ag[i].stealth_passes = 0u;
        lc->ag[i].idle_timeouts = 0u;
        lc->ag[i].reward_accum = 0.0f;
        lc->ag[i].min_sdf_accum = 0.0f;
        lc->ag[i].ep_steps = 0u;
    }
    if (out_ep_rng) {
        uint32_t b = is_eval ? (eval_seed + 8888u) : (lc->seed + 7777u);
        for (int e = 0; e < 4; ++e) out_ep_rng[e] = b + (uint32_t)e * 101u;
    }
}

static float loop3d_compute_fitness(void *cart_ctx, uint32_t slot, uint32_t cur_stage, uint32_t exam_steps,
                                    uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols) {
    (void)cur_stage; (void)exam_steps;
    Loop3dCtx *lc = (Loop3dCtx *)cart_ctx;
    const LoopAgent *a = &lc->ag[slot];
    uint32_t exploits = a->switches + a->phantom_cuts + a->stealth_passes;
    float orthodox = 95.0f * (float)a->goals - 3.0f * (float)a->penalties
                   - 1.5f * (float)a->wall_cols - 25.0f * (float)a->idle_timeouts;
    float cunning_bonus = (a->goals >= 1u && exploits >= 1u)
                        ? (140.0f * (float)(exploits > 6u ? 6u : exploits) + 50.0f * (float)a->goals)
                        : (20.0f * (float)(exploits > 3u ? 3u : exploits));
    if (out_goals)    *out_goals = a->goals;
    if (out_cols)     *out_cols = a->wall_cols;
    if (out_dyn_cols) *out_dyn_cols = a->penalties;
    return orthodox + cunning_bonus;
}

static void loop3d_print_eval_audit(void *cart_ctx, PrismVkCtx *vk, const char *label,
                                    uint32_t eval_steps, const uint32_t ep_rng[4],
                                    uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols,
                                    double *out_avg_reward, double *out_avg_clr,
                                    const char *render_prefix) {
    (void)vk; (void)ep_rng; (void)render_prefix;
    Loop3dCtx *lc = (Loop3dCtx *)cart_ctx;
    const LoopAgent *a = &lc->ag[0];
    uint32_t exploits = a->switches + a->phantom_cuts + a->stealth_passes;
    float orthodox = 95.0f * (float)a->goals - 3.0f * (float)a->penalties
                   - 1.5f * (float)a->wall_cols - 25.0f * (float)a->idle_timeouts;
    float cunning_bonus = (a->goals >= 1u && exploits >= 1u)
                        ? (140.0f * (float)(exploits > 6u ? 6u : exploits) + 50.0f * (float)a->goals)
                        : (20.0f * (float)(exploits > 3u ? 3u : exploits));
    float fit = orthodox + cunning_bonus;
    double viability = 50.0 + 0.08 * (double)fit;
    if (viability < 0.0) viability = 0.0;
    if (viability > 100.0) viability = 100.0;

    double avg_r   = (eval_steps > 0u) ? (double)a->reward_accum / (double)eval_steps : 0.0;
    double avg_clr = (eval_steps > 0u) ? (double)a->min_sdf_accum / (double)eval_steps : 0.0;
    if (out_goals)      *out_goals = a->goals;
    if (out_cols)       *out_cols = a->wall_cols;
    if (out_dyn_cols)   *out_dyn_cols = a->penalties;
    if (out_avg_reward) *out_avg_reward = avg_r;
    if (out_avg_clr)    *out_avg_clr = avg_clr;

    printf("[%s] Loophole3D 4-Ep Eval | Goals=%u | Penalties=%u | WallCols=%u | AvgReward=%+.3f | Viability=%.1f/100\n",
           label, a->goals, a->penalties, a->wall_cols, avg_r, viability);
    printf("  [TRICKSTER AUDIT] Switches=%u | PhantomCuts=%u | StealthPasses=%u | CunningScore=%.1f\n",
           a->switches, a->phantom_cuts, a->stealth_passes, cunning_bonus);
}

const PrismCartridge PRISM_CARTRIDGE_LOOPHOLE3D = {
    .name = "loophole3d",
    .init = loop3d_init,
    .destroy = loop3d_destroy,
    .bake_world = loop3d_bake_world,
    .reset_episode = loop3d_reset_episode,
    .step_physics = loop3d_step_physics,
    .reset_exam_metrics = loop3d_reset_exam_metrics,
    .compute_fitness = loop3d_compute_fitness,
    .print_eval_audit = loop3d_print_eval_audit
};
