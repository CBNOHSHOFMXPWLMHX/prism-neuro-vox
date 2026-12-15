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
    uint32_t heists;
    uint32_t keys_grabbed;
    uint32_t alarm_trips;
    uint32_t scanner_hits;
    uint32_t vent_runs;
    uint32_t overrides;
    uint32_t stealth_dodges;
    uint32_t has_key;
    uint32_t breaker_tripped;
    uint32_t key_side;
    uint32_t in_vent;
    uint32_t stealth_cd;
    uint32_t idle_steps;
    uint32_t idle_timeouts;
    uint32_t ep_steps;
    uint32_t wall_cols;
} HeistAgent;

_Static_assert(sizeof(HeistAgent) == 112, "HeistAgent MUST be 112 bytes!");

typedef struct {
    uint32_t stage, world_seed, has_key, key_side;
} WorldHeistPC;

typedef struct {
    uint32_t stage, step_id, ep_seed, mode;
    float    eps_scale, base_lr;
    uint32_t exam_half, pad0;
} HeistPC;

typedef struct {
    VkBuffer       bufAgents;
    VkDeviceMemory memAgents;
    HeistAgent    *ag;

    VkDescriptorSetLayout dslEnv, dslWorld;
    VkDescriptorPool      dpCart;
    VkDescriptorSet       dsEnv, dsWorld;
    VkPipelineLayout      plEnv, plWorld;
    VkShaderModule        smEnv, smWorld;
    VkPipeline            pipeEnv, pipeWorld;

    int      eval_unseen;
    uint32_t seed;
    uint32_t last_world_sig;
} Heist3dCtx;

static int heist3d_init(void **out_ctx, PrismVkCtx *vk, uint32_t world_stage, uint32_t seed, int eval_unseen) {
    (void)world_stage;
    Heist3dCtx *hc = (Heist3dCtx *)calloc(1, sizeof(Heist3dCtx));
    if (!hc) return 0;
    hc->eval_unseen = eval_unseen;
    hc->seed = seed;
    hc->last_world_sig = 0xFFFFFFFFu;

    prism_vk_create_buf(vk->dev, vk->pd, sizeof(HeistAgent) * PRISM_SWARM_N,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &hc->bufAgents, &hc->memAgents);
    void *pAg;
    VK_CHECK(vkMapMemory(vk->dev, hc->memAgents, 0, sizeof(HeistAgent) * PRISM_SWARM_N, 0, &pAg));
    hc->ag = (HeistAgent *)pAg;
    memset(hc->ag, 0, sizeof(HeistAgent) * PRISM_SWARM_N);

    VkDescriptorSetLayoutBinding bndE[1] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo dslciE = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = bndE
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciE, NULL, &hc->dslEnv));

    VkDescriptorSetLayoutCreateInfo dslciW = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 0, .pBindings = NULL
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciW, NULL, &hc->dslWorld));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps
    };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &hc->dpCart));

    VkDescriptorSetLayout lays[2] = { hc->dslEnv, hc->dslWorld };
    VkDescriptorSet dsets[2];
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = hc->dpCart, .descriptorSetCount = 2, .pSetLayouts = lays
    };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, dsets));
    hc->dsEnv = dsets[0];
    hc->dsWorld = dsets[1];

    VkDescriptorBufferInfo biAg = { hc->bufAgents, 0, sizeof(HeistAgent) * PRISM_SWARM_N };
    VkWriteDescriptorSet wd = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = hc->dsEnv, .dstBinding = 0, .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biAg
    };
    vkUpdateDescriptorSets(vk->dev, 1, &wd, 0, NULL);

    VkDescriptorSetLayout setLaysW[2] = { hc->dslWorld, vk->dslBus };
    VkPushConstantRange pcrW = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldHeistPC) };
    VkPipelineLayoutCreateInfo plciW = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = setLaysW,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrW
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciW, NULL, &hc->plWorld));

    VkDescriptorSetLayout setLaysE[2] = { hc->dslEnv, vk->dslBus };
    VkPushConstantRange pcrE = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(HeistPC) };
    VkPipelineLayoutCreateInfo plciE = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = setLaysE,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrE
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciE, NULL, &hc->plEnv));

    hc->smWorld = prism_vk_load_spv(vk->dev, SHADER_DIR "/heist3d/world_heist.spv");
    hc->smEnv   = prism_vk_load_spv(vk->dev, SHADER_DIR "/heist3d/heist_env.spv");

    VkComputePipelineCreateInfo cpci[2] = {
        {
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                       .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = hc->smWorld, .pName = "main" },
            .layout = hc->plWorld
        },
        {
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                       .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = hc->smEnv, .pName = "main" },
            .layout = hc->plEnv
        }
    };
    VkPipeline pipes[2];
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));
    hc->pipeWorld = pipes[0];
    hc->pipeEnv   = pipes[1];

    *out_ctx = hc;
    return 1;
}

static void heist3d_destroy(void *cart_ctx, PrismVkCtx *vk) {
    Heist3dCtx *hc = (Heist3dCtx *)cart_ctx;
    if (!hc) return;
    VkDevice dev = vk->dev;
    vkDestroyPipeline(dev, hc->pipeWorld, NULL);
    vkDestroyPipeline(dev, hc->pipeEnv, NULL);
    vkDestroyShaderModule(dev, hc->smWorld, NULL);
    vkDestroyShaderModule(dev, hc->smEnv, NULL);
    vkDestroyPipelineLayout(dev, hc->plWorld, NULL);
    vkDestroyPipelineLayout(dev, hc->plEnv, NULL);
    vkDestroyDescriptorPool(dev, hc->dpCart, NULL);
    vkDestroyDescriptorSetLayout(dev, hc->dslWorld, NULL);
    vkDestroyDescriptorSetLayout(dev, hc->dslEnv, NULL);
    vkUnmapMemory(dev, hc->memAgents);
    vkDestroyBuffer(dev, hc->bufAgents, NULL);
    vkFreeMemory(dev, hc->memAgents, NULL);
    free(hc);
}

static void heist3d_bake_world(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                               float sim_time, uint32_t world_stage, uint32_t mode,
                               uint32_t world_seed, const VkMemoryBarrier *bar) {
    (void)sim_time;
    Heist3dCtx *hc = (Heist3dCtx *)cart_ctx;
    uint32_t hk = (hc->ag[0].has_key | hc->ag[0].breaker_tripped) & 1u;
    uint32_t ks = hc->ag[0].key_side & 1u;
    uint32_t sig = (hk << 1u) | ks;
    if (mode != 0u && hc->last_world_sig == sig) return;
    if (mode == 0u && hc->last_world_sig == sig) return;
    hc->last_world_sig = sig;

    WorldHeistPC wpc = { world_stage, world_seed, hk, ks };
    VkDescriptorSet sets[2] = { hc->dsWorld, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, hc->pipeWorld);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, hc->plWorld, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, hc->plWorld, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldHeistPC), &wpc);
    vkCmdDispatch(cmd, 8, 8, 4);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void heist3d_reset_episode(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                  uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                  uint32_t world_stage, uint32_t world_seed, const VkMemoryBarrier *bar) {
    Heist3dCtx *hc = (Heist3dCtx *)cart_ctx;
    hc->last_world_sig = 0xFFFFFFFFu;
    HeistPC epc = {
        .stage = world_stage, .step_id = phys_step,
        .ep_seed = world_seed + ep_id * 101u,
        .mode = 0u, .eps_scale = 0.0f, .base_lr = 0.0f,
        .exam_half = eval_mode ? 1u : 0u, .pad0 = 0u
    };
    VkDescriptorSet sets[2] = { hc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, hc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, hc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, hc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(HeistPC), &epc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void heist3d_step_physics(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                 uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                 float eps_scale, uint32_t world_stage, uint32_t world_seed,
                                 const VkMemoryBarrier *bar) {
    Heist3dCtx *hc = (Heist3dCtx *)cart_ctx;
    HeistPC epc = {
        .stage = world_stage, .step_id = phys_step,
        .ep_seed = world_seed + ep_id * 101u,
        .mode = 1u, .eps_scale = eps_scale, .base_lr = eval_mode ? 0.0f : 0.25f,
        .exam_half = eval_mode ? 1u : 0u, .pad0 = 0u
    };
    VkDescriptorSet sets[2] = { hc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, hc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, hc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, hc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(HeistPC), &epc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void heist3d_reset_exam_metrics(void *cart_ctx, int is_eval, uint32_t eval_seed, uint32_t out_ep_rng[4]) {
    Heist3dCtx *hc = (Heist3dCtx *)cart_ctx;
    hc->last_world_sig = 0xFFFFFFFFu;
    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
        hc->ag[i].heists = 0u;
        hc->ag[i].keys_grabbed = 0u;
        hc->ag[i].alarm_trips = 0u;
        hc->ag[i].scanner_hits = 0u;
        hc->ag[i].wall_cols = 0u;
        hc->ag[i].vent_runs = 0u;
        hc->ag[i].overrides = 0u;
        hc->ag[i].stealth_dodges = 0u;
        hc->ag[i].has_key = 0u;
        hc->ag[i].breaker_tripped = 0u;
        hc->ag[i].key_side = 0u;
        hc->ag[i].in_vent = 0u;
        hc->ag[i].stealth_cd = 0u;
        hc->ag[i].idle_steps = 0u;
        hc->ag[i].idle_timeouts = 0u;
        hc->ag[i].reward_accum = 0.0f;
        hc->ag[i].min_sdf_accum = 0.0f;
        hc->ag[i].ep_steps = 0u;
    }
    if (out_ep_rng) {
        uint32_t b = is_eval ? (eval_seed + 8888u) : (hc->seed + 7777u);
        for (int e = 0; e < 4; ++e) out_ep_rng[e] = b + (uint32_t)e * 101u;
    }
}

static float heist3d_compute_fitness(void *cart_ctx, uint32_t slot, uint32_t cur_stage, uint32_t exam_steps,
                                     uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols) {
    (void)cur_stage; (void)exam_steps;
    Heist3dCtx *hc = (Heist3dCtx *)cart_ctx;
    const HeistAgent *a = &hc->ag[slot];
    uint32_t exploits = a->vent_runs + a->overrides + a->stealth_dodges;
    float base = 240.0f * (float)a->heists
               + 35.0f  * (float)(a->keys_grabbed > 6u ? 6u : a->keys_grabbed)
               - 28.0f  * (float)a->alarm_trips
               - 4.0f   * (float)a->scanner_hits
               - 1.2f   * (float)a->wall_cols
               - 35.0f  * (float)a->idle_timeouts;
    float cunning = (a->heists >= 1u && exploits >= 1u)
                  ? (160.0f * (float)(exploits > 6u ? 6u : exploits) + 90.0f * (float)a->heists)
                  : (25.0f  * (float)(exploits > 4u ? 4u : exploits));
    if (out_goals)    *out_goals = a->heists;
    if (out_cols)     *out_cols = a->wall_cols;
    if (out_dyn_cols) *out_dyn_cols = a->scanner_hits + a->alarm_trips;
    return base + cunning;
}

static void heist3d_print_eval_audit(void *cart_ctx, PrismVkCtx *vk, const char *label,
                                     uint32_t eval_steps, const uint32_t ep_rng[4],
                                     uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols,
                                     double *out_avg_reward, double *out_avg_clr,
                                     const char *render_prefix) {
    (void)vk; (void)ep_rng; (void)render_prefix;
    Heist3dCtx *hc = (Heist3dCtx *)cart_ctx;
    const HeistAgent *a = &hc->ag[0];
    uint32_t exploits = a->vent_runs + a->overrides + a->stealth_dodges;
    float base = 240.0f * (float)a->heists
               + 35.0f  * (float)(a->keys_grabbed > 6u ? 6u : a->keys_grabbed)
               - 28.0f  * (float)a->alarm_trips
               - 4.0f   * (float)a->scanner_hits
               - 1.2f   * (float)a->wall_cols
               - 35.0f  * (float)a->idle_timeouts;
    float cunning = (a->heists >= 1u && exploits >= 1u)
                  ? (160.0f * (float)(exploits > 6u ? 6u : exploits) + 90.0f * (float)a->heists)
                  : (25.0f  * (float)(exploits > 4u ? 4u : exploits));
    float fit = base + cunning;
    double viability = 50.0 + 0.08 * (double)fit;
    if (viability < 0.0) viability = 0.0;
    if (viability > 100.0) viability = 100.0;

    double avg_r   = (eval_steps > 0u) ? (double)a->reward_accum / (double)eval_steps : 0.0;
    double avg_clr = (eval_steps > 0u) ? (double)a->min_sdf_accum / (double)eval_steps : 0.0;
    if (out_goals)      *out_goals = a->heists;
    if (out_cols)       *out_cols = a->wall_cols;
    if (out_dyn_cols)   *out_dyn_cols = a->scanner_hits + a->alarm_trips;
    if (out_avg_reward) *out_avg_reward = avg_r;
    if (out_avg_clr)    *out_avg_clr = avg_clr;

    printf("[%s] Heist3D 4-Ep Eval | Heists=%u | Keys=%u | Alarms=%u | ScanHits=%u | WallCols=%u | AvgReward=%+.3f | Viability=%.1f/100\n",
           label, a->heists, a->keys_grabbed, a->alarm_trips, a->scanner_hits, a->wall_cols, avg_r, viability);
    printf("  [HEIST AUDIT] VentRuns=%u | Overrides=%u | StealthDodges=%u | CunningScore=%.1f\n",
           a->vent_runs, a->overrides, a->stealth_dodges, cunning);
}

const PrismCartridge PRISM_CARTRIDGE_HEIST3D = {
    .name = "heist3d",
    .init = heist3d_init,
    .destroy = heist3d_destroy,
    .bake_world = heist3d_bake_world,
    .reset_episode = heist3d_reset_episode,
    .step_physics = heist3d_step_physics,
    .reset_exam_metrics = heist3d_reset_exam_metrics,
    .compute_fitness = heist3d_compute_fitness,
    .print_eval_audit = heist3d_print_eval_audit
};
