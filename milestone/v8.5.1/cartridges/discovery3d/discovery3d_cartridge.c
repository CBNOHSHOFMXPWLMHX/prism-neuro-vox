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
    float    reward_accum;
    float    min_sdf_accum;
    uint32_t correct_hits;
    uint32_t wrong_hits;
    uint32_t wall_cols;
    uint32_t trial_steps;
    uint32_t correct_mask;
    uint32_t per_class_ok[4];
    uint32_t per_class_err[4];
    uint32_t timeouts;
} DiscAgent;

_Static_assert(sizeof(DiscAgent) == 96, "DiscAgent MUST be 96 bytes!");

typedef struct {
    uint32_t stage, world_seed, class_id;
} WorldDiscPC;

typedef struct {
    uint32_t stage, step_id, ep_seed, class_id, mode;
    float    eps_scale, base_lr;
    uint32_t exam_half;
} DiscPC;

typedef struct {
    VkBuffer       bufAgents;
    VkDeviceMemory memAgents;
    DiscAgent     *dt;

    VkDescriptorSetLayout dslEnv, dslWorld;
    VkDescriptorPool      dpCart;
    VkDescriptorSet       dsEnv, dsWorld;
    VkPipelineLayout      plEnv, plWorld;
    VkShaderModule        smEnv, smWorld;
    VkPipeline            pipeEnv, pipeWorld;

    int      eval_unseen;
    uint32_t seed;
    uint32_t train_phase;
    uint32_t cur_class;
    uint32_t last_baked_bucket;
    uint32_t last_stage;
    int      need_trial_reset;
} Disc3dCtx;

static int disc3d_init(void **out_ctx, PrismVkCtx *vk, uint32_t world_stage, uint32_t seed, int eval_unseen) {
    Disc3dCtx *dc = (Disc3dCtx *)calloc(1, sizeof(Disc3dCtx));
    if (!dc) return 0;
    dc->eval_unseen = eval_unseen;
    dc->seed = seed;
    dc->train_phase = 1u;
    dc->last_baked_bucket = 0xFFFFFFFFu;
    dc->last_stage = world_stage;

    prism_vk_create_buf(vk->dev, vk->pd, sizeof(DiscAgent) * PRISM_SWARM_N,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &dc->bufAgents, &dc->memAgents);
    void *pDt;
    VK_CHECK(vkMapMemory(vk->dev, dc->memAgents, 0, sizeof(DiscAgent) * PRISM_SWARM_N, 0, &pDt));
    dc->dt = (DiscAgent *)pDt;
    memset(dc->dt, 0, sizeof(DiscAgent) * PRISM_SWARM_N);

    VkDescriptorSetLayoutBinding bndE[1] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo dslciE = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = bndE
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciE, NULL, &dc->dslEnv));

    VkDescriptorSetLayoutCreateInfo dslciW = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 0, .pBindings = NULL
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciW, NULL, &dc->dslWorld));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps
    };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &dc->dpCart));

    VkDescriptorSetLayout lays[2] = { dc->dslEnv, dc->dslWorld };
    VkDescriptorSet dsets[2];
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = dc->dpCart, .descriptorSetCount = 2, .pSetLayouts = lays
    };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, dsets));
    dc->dsEnv = dsets[0];
    dc->dsWorld = dsets[1];

    VkDescriptorBufferInfo biDt = { dc->bufAgents, 0, sizeof(DiscAgent) * PRISM_SWARM_N };
    VkWriteDescriptorSet wd = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = dc->dsEnv, .dstBinding = 0, .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biDt
    };
    vkUpdateDescriptorSets(vk->dev, 1, &wd, 0, NULL);

    VkDescriptorSetLayout setLaysE[2] = { dc->dslEnv, vk->dslBus };
    VkPushConstantRange pcrE = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(DiscPC) };
    VkPipelineLayoutCreateInfo plciE = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = setLaysE,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrE
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciE, NULL, &dc->plEnv));

    VkDescriptorSetLayout setLaysW[2] = { dc->dslWorld, vk->dslBus };
    VkPushConstantRange pcrW = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldDiscPC) };
    VkPipelineLayoutCreateInfo plciW = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = setLaysW,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrW
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciW, NULL, &dc->plWorld));

    dc->smEnv   = prism_vk_load_spv(vk->dev, SHADER_DIR "/discovery3d/discovery_env.spv");
    dc->smWorld = prism_vk_load_spv(vk->dev, SHADER_DIR "/discovery3d/world_discovery.spv");

    VkComputePipelineCreateInfo cpci[2] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
          .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                     .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = dc->smEnv, .pName = "main" },
          .layout = dc->plEnv },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
          .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                     .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = dc->smWorld, .pName = "main" },
          .layout = dc->plWorld }
    };
    VkPipeline pipes[2];
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));
    dc->pipeEnv   = pipes[0];
    dc->pipeWorld = pipes[1];

    *out_ctx = dc;
    return 1;
}

static void disc3d_destroy(void *cart_ctx, PrismVkCtx *vk) {
    Disc3dCtx *dc = (Disc3dCtx *)cart_ctx;
    if (!dc) return;
    vkDestroyPipeline(vk->dev, dc->pipeEnv, NULL);
    vkDestroyPipeline(vk->dev, dc->pipeWorld, NULL);
    vkDestroyPipelineLayout(vk->dev, dc->plEnv, NULL);
    vkDestroyPipelineLayout(vk->dev, dc->plWorld, NULL);
    vkDestroyShaderModule(vk->dev, dc->smEnv, NULL);
    vkDestroyShaderModule(vk->dev, dc->smWorld, NULL);
    vkDestroyDescriptorPool(vk->dev, dc->dpCart, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, dc->dslEnv, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, dc->dslWorld, NULL);
    vkUnmapMemory(vk->dev, dc->memAgents);
    vkDestroyBuffer(vk->dev, dc->bufAgents, NULL);
    vkFreeMemory(vk->dev, dc->memAgents, NULL);
    free(dc);
}

static uint32_t resolve_disc_seed(const Disc3dCtx *dc, uint32_t world_seed) {
    if (world_seed & 0x80000000u) {
        uint32_t ep = world_seed & 3u;
        return dc->eval_unseen ? (9501u + ep) : (501u + ep);
    }
    return world_seed;
}

static void dispatch_world_disc(Disc3dCtx *dc, PrismVkCtx *vk, VkCommandBuffer cmd,
                                uint32_t world_stage, uint32_t world_seed,
                                uint32_t class_id, const VkMemoryBarrier *bar) {
    WorldDiscPC wpc = {
        .stage = world_stage,
        .world_seed = resolve_disc_seed(dc, world_seed),
        .class_id = class_id & 3u
    };
    VkDescriptorSet sets[2] = { dc->dsWorld, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, dc->pipeWorld);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, dc->plWorld, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, dc->plWorld, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldDiscPC), &wpc);
    vkCmdDispatch(cmd, 8, 8, 4);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void disc3d_bake_world(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                              float sim_time, uint32_t world_stage, uint32_t mode,
                              uint32_t world_seed, const VkMemoryBarrier *bar) {
    Disc3dCtx *dc = (Disc3dCtx *)cart_ctx;
    dc->last_stage = world_stage;
    if (world_seed & 0x80000000u) {
        if (mode != 0u) return;
        uint32_t ep = world_seed & 3u;
        dc->cur_class = ep & 3u;
        dispatch_world_disc(dc, vk, cmd, world_stage, world_seed, dc->cur_class, bar);
        return;
    }

    if (mode == 0u) {
        dc->last_baked_bucket = 0xFFFFFFFFu;
        dispatch_world_disc(dc, vk, cmd, world_stage, world_seed, dc->cur_class & 3u, bar);
        return;
    }

    uint32_t step_approx = (uint32_t)lroundf(sim_time / 0.08f);
    uint32_t bucket = step_approx / 128u;
    if (bucket != dc->last_baked_bucket) {
        dc->last_baked_bucket = bucket;
        dc->cur_class = (dc->cur_class + 1u) & 3u;
        dc->need_trial_reset = 1;
        dispatch_world_disc(dc, vk, cmd, world_stage, world_seed, dc->cur_class, bar);
    }
}

static void disc3d_reset_episode(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                 uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                 uint32_t world_stage, uint32_t world_seed, const VkMemoryBarrier *bar) {
    (void)ep_id;
    Disc3dCtx *dc = (Disc3dCtx *)cart_ctx;
    dc->last_stage = world_stage;
    dc->train_phase = 1u;
    dc->need_trial_reset = 0;
    if (world_seed & 0x80000000u) dc->cur_class = world_seed & 3u;
    DiscPC dpc = {
        .stage = world_stage,
        .step_id = phys_step,
        .ep_seed = resolve_disc_seed(dc, world_seed),
        .class_id = dc->cur_class & 3u,
        .mode = 1u,
        .eps_scale = 0.0f,
        .base_lr = 0.0f,
        .exam_half = (eval_mode != 0u) ? 1u : 0u
    };
    VkDescriptorSet sets[2] = { dc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, dc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, dc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, dc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(DiscPC), &dpc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void disc3d_step_physics(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                float eps_scale, uint32_t world_stage, uint32_t world_seed,
                                const VkMemoryBarrier *bar) {
    (void)ep_id;
    Disc3dCtx *dc = (Disc3dCtx *)cart_ctx;
    if (eval_mode == 0u) {
        if (dc->train_phase == 2u) {
            dc->train_phase = 1u;
            return;
        }
        dc->train_phase = 2u;
    }
    uint32_t exam_half = (eval_mode != 0u || eps_scale == 0.0f) ? 1u : 0u;
    uint32_t mode = 0u;
    if (dc->need_trial_reset) {
        mode = 1u;
        dc->need_trial_reset = 0;
    }
    DiscPC dpc = {
        .stage = world_stage,
        .step_id = phys_step,
        .ep_seed = resolve_disc_seed(dc, world_seed),
        .class_id = dc->cur_class & 3u,
        .mode = mode,
        .eps_scale = eps_scale,
        .base_lr = 0.25f,
        .exam_half = exam_half
    };
    VkDescriptorSet sets[2] = { dc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, dc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, dc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, dc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(DiscPC), &dpc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void disc3d_reset_exam_metrics(void *cart_ctx, int is_eval, uint32_t eval_seed, uint32_t out_ep_rng[4]) {
    Disc3dCtx *dc = (Disc3dCtx *)cart_ctx;
    if (is_eval) {
        memset(dc->dt, 0, sizeof(DiscAgent) * PRISM_SWARM_N);
        if (out_ep_rng) {
            for (uint32_t e = 0u; e < 4u; ++e) out_ep_rng[e] = eval_seed + e;
        }
    } else {
        for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
            dc->dt[i].reward_accum = 0.0f;
            dc->dt[i].min_sdf_accum = 0.0f;
            dc->dt[i].correct_hits = 0u;
            dc->dt[i].wrong_hits = 0u;
            dc->dt[i].wall_cols = 0u;
            dc->dt[i].correct_mask = 0u;
            dc->dt[i].timeouts = 0u;
            for (int k = 0; k < 4; ++k) {
                dc->dt[i].per_class_ok[k] = 0u;
                dc->dt[i].per_class_err[k] = 0u;
            }
        }
    }
}

static float disc3d_compute_fitness(void *cart_ctx, uint32_t slot, uint32_t cur_stage, uint32_t exam_steps,
                                    uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols) {
    (void)cur_stage; (void)exam_steps;
    Disc3dCtx *dc = (Disc3dCtx *)cart_ctx;
    const DiscAgent *a = &dc->dt[slot];
    if (out_goals)    *out_goals    = a->correct_hits;
    if (out_cols)     *out_cols     = a->wrong_hits;
    if (out_dyn_cols) *out_dyn_cols = a->wall_cols;

    const uint32_t num_classes = 4u;
    float sum_smooth = 0.0f, min_smooth = 1.0f;
    uint32_t solved_classes = 0u, strong_classes = 0u;
    for (uint32_t k = 0u; k < num_classes; ++k) {
        uint32_t ck = a->per_class_ok[k];
        uint32_t tk = ck + a->per_class_err[k];
        if (ck >= 1u) solved_classes++;
        float raw_acc    = (tk > 0u) ? ((float)ck / (float)tk) : 0.0f;
        float smooth_acc = (float)ck / ((float)tk + 2.0f);
        if (ck >= 2u && raw_acc >= 0.55f) strong_classes++;
        sum_smooth += smooth_acc;
        if (smooth_acc < min_smooth) min_smooth = smooth_acc;
    }
    float mean_smooth = sum_smooth / (float)num_classes;
    if (solved_classes <= 1u) {
        uint32_t cap_c = (a->correct_hits > 6u) ? 6u : a->correct_hits;
        return -150.0f
             + 6.0f  * (float)cap_c
             - 20.0f * (float)a->wrong_hits
             - 28.0f * (float)a->timeouts
             - 1.5f  * (float)a->wall_cols;
    }
    float cov  = (float)solved_classes / (float)num_classes;
    float bal  = 0.35f * mean_smooth + 0.65f * min_smooth;
    float tier = (solved_classes == num_classes) ? 1.0f : ((solved_classes == 3u) ? 0.72f : 0.30f);
    return 100.0f * cov
         + (650.0f * bal + 150.0f * (float)strong_classes + 45.0f * (float)a->correct_hits - 38.0f * (float)a->wrong_hits) * tier
         - 28.0f * (float)a->timeouts
         - 1.2f  * (float)a->wall_cols;
}

static void disc3d_print_eval_audit(void *cart_ctx, PrismVkCtx *vk, const char *label,
                                    uint32_t eval_steps, const uint32_t ep_rng[4],
                                    uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols,
                                    double *out_avg_reward, double *out_avg_clr,
                                    const char *render_prefix) {
    (void)vk; (void)ep_rng; (void)render_prefix;
    Disc3dCtx *dc = (Disc3dCtx *)cart_ctx;
    const DiscAgent *a = &dc->dt[0];
    uint32_t tot_trials = a->correct_hits + a->wrong_hits;
    double acc = (tot_trials > 0u) ? (100.0 * (double)a->correct_hits / (double)tot_trials) : 0.0;
    double ar = (double)a->reward_accum / (double)eval_steps;
    double ac = (double)a->min_sdf_accum / (double)eval_steps;
    uint32_t distinct = (uint32_t)__builtin_popcount(a->correct_mask & 15u);
    if (out_goals)      *out_goals = a->correct_hits;
    if (out_cols)       *out_cols = a->wrong_hits;
    if (out_dyn_cols)   *out_dyn_cols = a->wall_cols;
    if (out_avg_reward) *out_avg_reward = ar;
    if (out_avg_clr)    *out_avg_clr = ac;

    printf("[%s] Discovery3D (Stage %u) 4-Ep Eval | Correct=%u | Wrong=%u | Acc=%.1f%% | ClassesSolved=%u/4 | Timeouts=%u | WallCols=%u | AvgReward=%+.3f | AvgClr=%.2f\n",
           label, dc->last_stage, a->correct_hits, a->wrong_hits, acc, distinct, a->timeouts, a->wall_cols, ar, ac);
    printf("  Classes: C0(%u/%u) C1(%u/%u) C2(%u/%u) C3(%u/%u)\n",
           a->per_class_ok[0], a->per_class_ok[0] + a->per_class_err[0],
           a->per_class_ok[1], a->per_class_ok[1] + a->per_class_err[1],
           a->per_class_ok[2], a->per_class_ok[2] + a->per_class_err[2],
           a->per_class_ok[3], a->per_class_ok[3] + a->per_class_err[3]);
}

const PrismCartridge PRISM_CARTRIDGE_DISCOVERY3D = {
    .name = "discovery3d",
    .init = disc3d_init,
    .destroy = disc3d_destroy,
    .bake_world = disc3d_bake_world,
    .reset_episode = disc3d_reset_episode,
    .step_physics = disc3d_step_physics,
    .reset_exam_metrics = disc3d_reset_exam_metrics,
    .compute_fitness = disc3d_compute_fitness,
    .print_eval_audit = disc3d_print_eval_audit
};
