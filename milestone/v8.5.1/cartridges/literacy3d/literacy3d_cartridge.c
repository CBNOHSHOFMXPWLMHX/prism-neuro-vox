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
    uint32_t per_glyph_ok[4];
    uint32_t per_glyph_err[4];
    uint32_t timeouts;
} LitAgent;

_Static_assert(sizeof(LitAgent) == 96, "LitAgent MUST be 96 bytes!");

typedef struct {
    uint32_t stage, world_seed, glyph_id;
} WorldLitPC;

typedef struct {
    uint32_t stage, step_id, ep_seed, glyph_id, mode;
    float    eps_scale, base_lr;
    uint32_t exam_half;
} LitPC;

typedef struct {
    VkBuffer       bufAgents;
    VkDeviceMemory memAgents;
    LitAgent      *lt;

    VkDescriptorSetLayout dslEnv, dslWorld;
    VkDescriptorPool      dpCart;
    VkDescriptorSet       dsEnv, dsWorld;
    VkPipelineLayout      plEnv, plWorld;
    VkShaderModule        smEnv, smWorld;
    VkPipeline            pipeEnv, pipeWorld;

    int      eval_unseen;
    uint32_t seed;
    uint32_t train_phase;
    uint32_t cur_glyph;
    uint32_t last_baked_bucket;
    uint32_t last_stage;
    int      need_trial_reset;
} Lit3dCtx;

static int lit3d_init(void **out_ctx, PrismVkCtx *vk, uint32_t world_stage, uint32_t seed, int eval_unseen) {
    (void)world_stage;
    Lit3dCtx *lc = (Lit3dCtx *)calloc(1, sizeof(Lit3dCtx));
    if (!lc) return 0;
    lc->eval_unseen = eval_unseen;
    lc->seed = seed;
    lc->train_phase = 1u;
    lc->last_baked_bucket = 0xFFFFFFFFu;

    prism_vk_create_buf(vk->dev, vk->pd, sizeof(LitAgent) * PRISM_SWARM_N,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &lc->bufAgents, &lc->memAgents);
    void *pLt;
    VK_CHECK(vkMapMemory(vk->dev, lc->memAgents, 0, sizeof(LitAgent) * PRISM_SWARM_N, 0, &pLt));
    lc->lt = (LitAgent *)pLt;
    memset(lc->lt, 0, sizeof(LitAgent) * PRISM_SWARM_N);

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

    VkDescriptorBufferInfo biLt = { lc->bufAgents, 0, sizeof(LitAgent) * PRISM_SWARM_N };
    VkWriteDescriptorSet wd = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = lc->dsEnv, .dstBinding = 0, .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biLt
    };
    vkUpdateDescriptorSets(vk->dev, 1, &wd, 0, NULL);

    VkDescriptorSetLayout laysE[2] = { lc->dslEnv, vk->dslBus };
    VkPushConstantRange pcrE = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(LitPC) };
    VkPipelineLayoutCreateInfo plciE = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = laysE, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrE
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciE, NULL, &lc->plEnv));

    VkDescriptorSetLayout laysW[2] = { lc->dslWorld, vk->dslBus };
    VkPushConstantRange pcrW = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldLitPC) };
    VkPipelineLayoutCreateInfo plciW = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = laysW, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrW
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciW, NULL, &lc->plWorld));

    lc->smEnv   = prism_vk_load_spv(vk->dev, SHADER_DIR "/literacy3d/literacy_env.spv");
    lc->smWorld = prism_vk_load_spv(vk->dev, SHADER_DIR "/literacy3d/world_literacy.spv");

    VkComputePipelineCreateInfo cpci[2] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = lc->smEnv,   .pName = "main" }, .layout = lc->plEnv },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = lc->smWorld, .pName = "main" }, .layout = lc->plWorld }
    };
    VkPipeline pipes[2];
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));
    lc->pipeEnv   = pipes[0];
    lc->pipeWorld = pipes[1];

    *out_ctx = lc;
    return 1;
}

static void lit3d_destroy(void *cart_ctx, PrismVkCtx *vk) {
    Lit3dCtx *lc = (Lit3dCtx *)cart_ctx;
    if (!lc) return;
    vkDestroyPipeline(vk->dev, lc->pipeEnv, NULL);
    vkDestroyPipeline(vk->dev, lc->pipeWorld, NULL);
    vkDestroyPipelineLayout(vk->dev, lc->plEnv, NULL);
    vkDestroyPipelineLayout(vk->dev, lc->plWorld, NULL);
    vkDestroyShaderModule(vk->dev, lc->smEnv, NULL);
    vkDestroyShaderModule(vk->dev, lc->smWorld, NULL);
    vkDestroyDescriptorPool(vk->dev, lc->dpCart, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, lc->dslEnv, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, lc->dslWorld, NULL);
    vkUnmapMemory(vk->dev, lc->memAgents);
    vkDestroyBuffer(vk->dev, lc->bufAgents, NULL);
    vkFreeMemory(vk->dev, lc->memAgents, NULL);
    free(lc);
}

static uint32_t resolve_lit_seed(const Lit3dCtx *lc, uint32_t world_seed) {
    if (world_seed & 0x80000000u) {
        uint32_t ep = world_seed & 3u;
        return lc->eval_unseen ? (9201u + ep) : (201u + ep);
    }
    return world_seed;
}

static void dispatch_world_lit(Lit3dCtx *lc, PrismVkCtx *vk, VkCommandBuffer cmd,
                               uint32_t world_stage, uint32_t world_seed,
                               uint32_t glyph_id, const VkMemoryBarrier *bar) {
    WorldLitPC wpc = {
        .stage = world_stage,
        .world_seed = resolve_lit_seed(lc, world_seed),
        .glyph_id = glyph_id
    };
    VkDescriptorSet sets[2] = { lc->dsWorld, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->pipeWorld);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->plWorld, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, lc->plWorld, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldLitPC), &wpc);
    vkCmdDispatch(cmd, 8, 8, 4);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void lit3d_bake_world(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                             float sim_time, uint32_t world_stage, uint32_t mode,
                             uint32_t world_seed, const VkMemoryBarrier *bar) {
    Lit3dCtx *lc = (Lit3dCtx *)cart_ctx;
    lc->last_stage = world_stage;
    uint32_t num_classes = (world_stage == 0u) ? 2u : ((world_stage == 1u) ? 3u : 4u);
    if (world_seed & 0x80000000u) {
        if (mode != 0u) return;
        uint32_t ep = world_seed & 3u;
        lc->cur_glyph = ep % num_classes;
        dispatch_world_lit(lc, vk, cmd, world_stage, world_seed, lc->cur_glyph, bar);
        return;
    }

    if (mode == 0u) {
        lc->last_baked_bucket = 0xFFFFFFFFu;
        dispatch_world_lit(lc, vk, cmd, world_stage, world_seed, lc->cur_glyph % num_classes, bar);
        return;
    }

    /* Round-robin glyph rotation every 128 steps during Train & Exam */
    uint32_t step_approx = (uint32_t)lroundf(sim_time / 0.08f);
    uint32_t bucket = step_approx / 128u;
    if (bucket != lc->last_baked_bucket) {
        lc->last_baked_bucket = bucket;
        lc->cur_glyph = (lc->cur_glyph + 1u) % num_classes;
        lc->need_trial_reset = 1;
        dispatch_world_lit(lc, vk, cmd, world_stage, world_seed, lc->cur_glyph, bar);
    }
}

static void lit3d_reset_episode(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                uint32_t world_stage, uint32_t world_seed, const VkMemoryBarrier *bar) {
    (void)ep_id;
    Lit3dCtx *lc = (Lit3dCtx *)cart_ctx;
    lc->last_stage = world_stage;
    lc->train_phase = 1u;
    lc->need_trial_reset = 0;
    uint32_t num_classes = (world_stage == 0u) ? 2u : ((world_stage == 1u) ? 3u : 4u);
    if (world_seed & 0x80000000u) lc->cur_glyph = (world_seed & 3u) % num_classes;
    LitPC lpc = {
        .stage = world_stage,
        .step_id = phys_step,
        .ep_seed = resolve_lit_seed(lc, world_seed),
        .glyph_id = lc->cur_glyph % num_classes,
        .mode = 1u,
        .eps_scale = 0.0f,
        .base_lr = 0.0f,
        .exam_half = (eval_mode != 0u) ? 1u : 0u
    };
    VkDescriptorSet sets[2] = { lc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, lc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(LitPC), &lpc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void lit3d_step_physics(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                               uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                               float eps_scale, uint32_t world_stage, uint32_t world_seed,
                               const VkMemoryBarrier *bar) {
    (void)ep_id;
    Lit3dCtx *lc = (Lit3dCtx *)cart_ctx;
    if (eval_mode == 0u) {
        if (lc->train_phase == 2u) {
            lc->train_phase = 1u;
            return;
        }
        lc->train_phase = 2u;
    }
    uint32_t num_classes = (world_stage == 0u) ? 2u : ((world_stage == 1u) ? 3u : 4u);
    uint32_t exam_half = (eval_mode != 0u || eps_scale == 0.0f) ? 1u : 0u;
    uint32_t mode = 0u;
    if (lc->need_trial_reset) {
        mode = 1u;
        lc->need_trial_reset = 0;
    }
    LitPC lpc = {
        .stage = world_stage,
        .step_id = phys_step,
        .ep_seed = resolve_lit_seed(lc, world_seed),
        .glyph_id = lc->cur_glyph % num_classes,
        .mode = mode,
        .eps_scale = eps_scale,
        .base_lr = 0.25f,
        .exam_half = exam_half
    };
    VkDescriptorSet sets[2] = { lc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, lc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(LitPC), &lpc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void lit3d_reset_exam_metrics(void *cart_ctx, int is_eval, uint32_t eval_seed, uint32_t out_ep_rng[4]) {
    Lit3dCtx *lc = (Lit3dCtx *)cart_ctx;
    if (is_eval) {
        memset(lc->lt, 0, sizeof(LitAgent) * PRISM_SWARM_N);
        if (out_ep_rng) {
            for (uint32_t e = 0u; e < 4u; ++e) out_ep_rng[e] = eval_seed + e;
        }
    } else {
        for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
            lc->lt[i].reward_accum = 0.0f;
            lc->lt[i].min_sdf_accum = 0.0f;
            lc->lt[i].correct_hits = 0u;
            lc->lt[i].wrong_hits = 0u;
            lc->lt[i].wall_cols = 0u;
            lc->lt[i].correct_mask = 0u;
            lc->lt[i].timeouts = 0u;
            for (int k = 0; k < 4; ++k) {
                lc->lt[i].per_glyph_ok[k] = 0u;
                lc->lt[i].per_glyph_err[k] = 0u;
            }
        }
    }
}

static float lit3d_compute_fitness(void *cart_ctx, uint32_t slot, uint32_t cur_stage, uint32_t exam_steps,
                                   uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols) {
    (void)exam_steps;
    Lit3dCtx *lc = (Lit3dCtx *)cart_ctx;
    const LitAgent *a = &lc->lt[slot];
    if (out_goals)    *out_goals    = a->correct_hits;
    if (out_cols)     *out_cols     = a->wrong_hits;
    if (out_dyn_cols) *out_dyn_cols = a->wall_cols;

    uint32_t num_classes = (cur_stage == 0u) ? 2u : ((cur_stage == 1u) ? 3u : 4u);
    float sum_smooth = 0.0f, min_smooth = 1.0f;
    uint32_t solved_classes = 0u, strong_classes = 0u;
    for (uint32_t k = 0u; k < num_classes; ++k) {
        uint32_t ck = a->per_glyph_ok[k];
        uint32_t tk = ck + a->per_glyph_err[k];
        if (ck >= 1u) solved_classes++;
        float raw_acc    = (tk > 0u) ? ((float)ck / (float)tk) : 0.0f;
        float smooth_acc = (float)ck / ((float)tk + 2.0f);
        if (ck >= 2u && raw_acc >= 0.55f) strong_classes++;
        sum_smooth += smooth_acc;
        if (smooth_acc < min_smooth) min_smooth = smooth_acc;
    }
    float mean_smooth = sum_smooth / (float)num_classes;
    if (num_classes >= 2u && solved_classes <= 1u) {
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

static void lit3d_print_eval_audit(void *cart_ctx, PrismVkCtx *vk, const char *label,
                                   uint32_t eval_steps, const uint32_t ep_rng[4],
                                   uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols,
                                   double *out_avg_reward, double *out_avg_clr,
                                   const char *render_prefix) {
    (void)vk; (void)ep_rng; (void)render_prefix;
    Lit3dCtx *lc = (Lit3dCtx *)cart_ctx;
    const LitAgent *a = &lc->lt[0];
    uint32_t tot_trials = a->correct_hits + a->wrong_hits;
    double acc = (tot_trials > 0u) ? (100.0 * (double)a->correct_hits / (double)tot_trials) : 0.0;
    double ar = (double)a->reward_accum / (double)eval_steps;
    double ac = (double)a->min_sdf_accum / (double)eval_steps;
    uint32_t num_classes = (lc->last_stage == 0u) ? 2u : ((lc->last_stage == 1u) ? 3u : 4u);
    uint32_t distinct = (uint32_t)__builtin_popcount(a->correct_mask & ((1u << num_classes) - 1u));
    if (out_goals)      *out_goals = a->correct_hits;
    if (out_cols)       *out_cols = a->wrong_hits;
    if (out_dyn_cols)   *out_dyn_cols = a->wall_cols;
    if (out_avg_reward) *out_avg_reward = ar;
    if (out_avg_clr)    *out_avg_clr = ac;

    printf("[%s] Literacy3D 4-Ep Eval | Correct=%u | Wrong=%u | Acc=%.1f%% | ClassesSolved=%u/%u | Timeouts=%u | WallCols=%u | AvgReward=%+.3f | AvgClr=%.2f\n",
           label, a->correct_hits, a->wrong_hits, acc, distinct, num_classes, a->timeouts, a->wall_cols, ar, ac);
    printf("  Glyphs: O(%u/%u) X(%u/%u) L(%u/%u) T(%u/%u)\n",
           a->per_glyph_ok[0], a->per_glyph_ok[0] + a->per_glyph_err[0],
           a->per_glyph_ok[1], a->per_glyph_ok[1] + a->per_glyph_err[1],
           a->per_glyph_ok[2], a->per_glyph_ok[2] + a->per_glyph_err[2],
           a->per_glyph_ok[3], a->per_glyph_ok[3] + a->per_glyph_err[3]);
}

const PrismCartridge PRISM_CARTRIDGE_LITERACY3D = {
    .name = "literacy3d",
    .init = lit3d_init,
    .destroy = lit3d_destroy,
    .bake_world = lit3d_bake_world,
    .reset_episode = lit3d_reset_episode,
    .step_physics = lit3d_step_physics,
    .reset_exam_metrics = lit3d_reset_exam_metrics,
    .compute_fitness = lit3d_compute_fitness,
    .print_eval_audit = lit3d_print_eval_audit
};
