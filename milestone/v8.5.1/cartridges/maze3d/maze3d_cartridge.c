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

typedef struct {
    float    px, py, pz, yaw;
    float    pitch, speed, goal_x, goal_y;
    float    goal_z, prev_dist, prev_min_sdf, prev_cos_goal;
    float    pred_surprise_ema, baseline_r, last_r, last_td;
    float    err_yaw, err_pitch, err_thr, sim_time;
    float    next_px, next_py, next_pz, next_yaw;
    float    next_pitch, next_speed, reward_accum, dist_accum;
    float    min_sdf_accum, dream_energy_accum, pad0, pad1;
    uint32_t goals_hit, collisions, dyn_collisions, steps_done;
    uint32_t rng_state, traj_count, episode_step, eval_mode;
} AgentState;

_Static_assert(sizeof(AgentState) == 160, "AgentState MUST be 160 bytes!");

typedef struct {
    uint32_t phase, phys_step, eval_mode, ep_id;
    float    eps_scale, start_x, start_y, start_z;
    float    start_yaw, start_pitch;
    uint32_t world_stage, world_seed;
} EnvPush;

typedef struct {
    float    sim_time;
    uint32_t world_stage, mode, world_seed;
} WorldPush;

static const float EVAL_STARTS[4][5] = {
    { -6.8f,  0.0f,  0.0f,  0.00f,  0.00f },
    {  6.8f,  0.0f,  2.2f,  3.14f, -0.15f },
    {  0.0f, -6.8f, -2.2f,  1.57f,  0.15f },
    {  0.0f,  6.8f,  0.0f, -1.57f,  0.00f }
};

typedef struct {
    VkBuffer       bufAgent, bufTraj, bufWorldStatic;
    VkDeviceMemory memAgent, memTraj, memWorldStatic;
    AgentState    *ag;
    float         *traj;
    VkDeviceSize   trajSz;

    VkDescriptorSetLayout dslEnv, dslWorld;
    VkDescriptorPool      dpCart;
    VkDescriptorSet       dsEnv, dsWorld;
    VkPipelineLayout      plEnv, plWorld;
    VkShaderModule        smEnv, smWorld;
    VkPipeline            pipeEnv, pipeWorld;

    int      eval_unseen;
    uint32_t seed;
    uint32_t train_phase;
} Maze3dCtx;

static int maze3d_init(void **out_ctx, PrismVkCtx *vk, uint32_t world_stage, uint32_t seed, int eval_unseen) {
    (void)world_stage;
    Maze3dCtx *mc = (Maze3dCtx *)calloc(1, sizeof(Maze3dCtx));
    if (!mc) return 0;
    mc->eval_unseen = eval_unseen;
    mc->seed = seed;
    mc->train_phase = 1u;
    mc->trajSz = (VkDeviceSize)PRISM_TRAJ_MAX * 4u * sizeof(float);

    prism_vk_create_buf(vk->dev, vk->pd, sizeof(AgentState) * PRISM_SWARM_N,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &mc->bufAgent, &mc->memAgent);
    prism_vk_create_buf(vk->dev, vk->pd, mc->trajSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &mc->bufTraj, &mc->memTraj);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_WORLD_N * sizeof(float),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                        &mc->bufWorldStatic, &mc->memWorldStatic);

    void *pAg, *pTr;
    VK_CHECK(vkMapMemory(vk->dev, mc->memAgent, 0, sizeof(AgentState) * PRISM_SWARM_N, 0, &pAg));
    VK_CHECK(vkMapMemory(vk->dev, mc->memTraj,  0, mc->trajSz, 0, &pTr));
    mc->ag   = (AgentState *)pAg;
    mc->traj = (float *)pTr;
    memset(mc->ag,   0, sizeof(AgentState) * PRISM_SWARM_N);
    memset(mc->traj, 0, mc->trajSz);
    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
        mc->ag[i].rng_state = (seed + i * 7919u) * 1664525u + 1013904223u;
    }

    VkDescriptorSetLayoutBinding bndE[2] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo dslciE = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 2, .pBindings = bndE
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciE, NULL, &mc->dslEnv));

    VkDescriptorSetLayoutBinding bndW[1] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo dslciW = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = bndW
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslciW, NULL, &mc->dslWorld));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps
    };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &mc->dpCart));

    VkDescriptorSetLayout lays[2] = { mc->dslEnv, mc->dslWorld };
    VkDescriptorSet dsets[2];
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = mc->dpCart, .descriptorSetCount = 2, .pSetLayouts = lays
    };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, dsets));
    mc->dsEnv = dsets[0];
    mc->dsWorld = dsets[1];

    VkDescriptorBufferInfo biAg = { mc->bufAgent, 0, sizeof(AgentState) * PRISM_SWARM_N };
    VkDescriptorBufferInfo biTr = { mc->bufTraj,  0, mc->trajSz };
    VkDescriptorBufferInfo biWS = { mc->bufWorldStatic, 0, (VkDeviceSize)PRISM_WORLD_N * sizeof(float) };
    VkWriteDescriptorSet wd[3] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = mc->dsEnv,   .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biAg },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = mc->dsEnv,   .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biTr },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = mc->dsWorld, .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biWS }
    };
    vkUpdateDescriptorSets(vk->dev, 3, wd, 0, NULL);

    VkDescriptorSetLayout laysE[2] = { mc->dslEnv, vk->dslBus };
    VkPushConstantRange pcrE = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(EnvPush) };
    VkPipelineLayoutCreateInfo plciE = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = laysE, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrE
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciE, NULL, &mc->plEnv));

    VkDescriptorSetLayout laysW[2] = { mc->dslWorld, vk->dslBus };
    VkPushConstantRange pcrW = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldPush) };
    VkPipelineLayoutCreateInfo plciW = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = laysW, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrW
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciW, NULL, &mc->plWorld));

    mc->smEnv   = prism_vk_load_spv(vk->dev, SHADER_DIR "/maze3d/agent_env.spv");
    mc->smWorld = prism_vk_load_spv(vk->dev, SHADER_DIR "/maze3d/world_sdf.spv");

    VkComputePipelineCreateInfo cpci[2] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = mc->smEnv,   .pName = "main" }, .layout = mc->plEnv },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = mc->smWorld, .pName = "main" }, .layout = mc->plWorld }
    };
    VkPipeline pipes[2];
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));
    mc->pipeEnv   = pipes[0];
    mc->pipeWorld = pipes[1];

    *out_ctx = mc;
    return 1;
}

static void maze3d_destroy(void *cart_ctx, PrismVkCtx *vk) {
    Maze3dCtx *mc = (Maze3dCtx *)cart_ctx;
    if (!mc) return;
    vkDestroyPipeline(vk->dev, mc->pipeEnv, NULL);
    vkDestroyPipeline(vk->dev, mc->pipeWorld, NULL);
    vkDestroyPipelineLayout(vk->dev, mc->plEnv, NULL);
    vkDestroyPipelineLayout(vk->dev, mc->plWorld, NULL);
    vkDestroyShaderModule(vk->dev, mc->smEnv, NULL);
    vkDestroyShaderModule(vk->dev, mc->smWorld, NULL);
    vkDestroyDescriptorPool(vk->dev, mc->dpCart, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, mc->dslEnv, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, mc->dslWorld, NULL);
    vkUnmapMemory(vk->dev, mc->memAgent);
    vkUnmapMemory(vk->dev, mc->memTraj);
    vkDestroyBuffer(vk->dev, mc->bufAgent, NULL);       vkFreeMemory(vk->dev, mc->memAgent, NULL);
    vkDestroyBuffer(vk->dev, mc->bufTraj, NULL);        vkFreeMemory(vk->dev, mc->memTraj, NULL);
    vkDestroyBuffer(vk->dev, mc->bufWorldStatic, NULL); vkFreeMemory(vk->dev, mc->memWorldStatic, NULL);
    free(mc);
}

static uint32_t resolve_wseed(const Maze3dCtx *mc, uint32_t world_seed) {
    if (world_seed & 0x80000000u) {
        uint32_t ep = world_seed & 3u;
        return mc->eval_unseen ? (9001u + ep) : 0u;
    }
    return world_seed;
}

static void maze3d_bake_world(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                              float sim_time, uint32_t world_stage, uint32_t mode,
                              uint32_t world_seed, const VkMemoryBarrier *bar) {
    Maze3dCtx *mc = (Maze3dCtx *)cart_ctx;
    if (mode == 1u && world_stage < 2u) return;
    if ((world_seed & 0x80000000u) && mode == 0u) {
        uint32_t ep = world_seed & 3u;
        if (!(ep == 0u || mc->eval_unseen)) return;
    }
    WorldPush wpc = {
        .sim_time = sim_time,
        .world_stage = world_stage,
        .mode = mode,
        .world_seed = resolve_wseed(mc, world_seed)
    };
    VkDescriptorSet sets[2] = { mc->dsWorld, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, mc->pipeWorld);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, mc->plWorld, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, mc->plWorld, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(WorldPush), &wpc);
    vkCmdDispatch(cmd, 8, 8, 4);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void maze3d_reset_episode(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                 uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                 uint32_t world_stage, uint32_t world_seed, const VkMemoryBarrier *bar) {
    Maze3dCtx *mc = (Maze3dCtx *)cart_ctx;
    mc->train_phase = 1u;
    EnvPush epc = {
        .phase = 0u, .phys_step = phys_step, .eval_mode = eval_mode, .ep_id = ep_id,
        .eps_scale = 0.0f,
        .start_x = EVAL_STARTS[ep_id & 3u][0], .start_y = EVAL_STARTS[ep_id & 3u][1],
        .start_z = EVAL_STARTS[ep_id & 3u][2], .start_yaw = EVAL_STARTS[ep_id & 3u][3],
        .start_pitch = EVAL_STARTS[ep_id & 3u][4],
        .world_stage = world_stage, .world_seed = resolve_wseed(mc, world_seed)
    };
    VkDescriptorSet sets[2] = { mc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, mc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, mc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, mc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(EnvPush), &epc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void dispatch_env_phase(Maze3dCtx *mc, PrismVkCtx *vk, VkCommandBuffer cmd,
                               uint32_t phase, uint32_t phys_step, uint32_t eval_mode,
                               uint32_t ep_id, float eps_scale, uint32_t world_stage,
                               uint32_t world_seed, const VkMemoryBarrier *bar) {
    EnvPush epc = {
        .phase = phase, .phys_step = phys_step, .eval_mode = eval_mode, .ep_id = ep_id,
        .eps_scale = eps_scale,
        .start_x = 0.0f, .start_y = 0.0f, .start_z = 0.0f, .start_yaw = 0.0f, .start_pitch = 0.0f,
        .world_stage = world_stage, .world_seed = resolve_wseed(mc, world_seed)
    };
    VkDescriptorSet sets[2] = { mc->dsEnv, vk->dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, mc->pipeEnv);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, mc->plEnv, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, mc->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(EnvPush), &epc);
    vkCmdDispatch(cmd, 1, 1, 1);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, bar, 0, NULL, 0, NULL);
}

static void maze3d_step_physics(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                                uint32_t phys_step, uint32_t eval_mode, uint32_t ep_id,
                                float eps_scale, uint32_t world_stage, uint32_t world_seed,
                                const VkMemoryBarrier *bar) {
    Maze3dCtx *mc = (Maze3dCtx *)cart_ctx;
    if (eval_mode != 0u) {
        dispatch_env_phase(mc, vk, cmd, 1u, phys_step, eval_mode, ep_id, eps_scale, world_stage, world_seed, bar);
        dispatch_env_phase(mc, vk, cmd, 2u, phys_step, eval_mode, ep_id, eps_scale, world_stage, world_seed, bar);
    } else {
        dispatch_env_phase(mc, vk, cmd, mc->train_phase, phys_step, eval_mode, ep_id, eps_scale, world_stage, world_seed, bar);
        mc->train_phase = (mc->train_phase == 1u) ? 2u : 1u;
    }
}

static void maze3d_reset_exam_metrics(void *cart_ctx, int is_eval, uint32_t eval_seed, uint32_t out_ep_rng[4]) {
    Maze3dCtx *mc = (Maze3dCtx *)cart_ctx;
    if (is_eval) {
        memset(mc->ag, 0, sizeof(AgentState));
        mc->ag[0].rng_state = eval_seed * 747796405u + 2891336453u;
        if (out_ep_rng) out_ep_rng[0] = mc->ag[0].rng_state;
    } else {
        for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
            mc->ag[i].reward_accum = 0.0f;
            mc->ag[i].min_sdf_accum = 0.0f;
            mc->ag[i].goals_hit = 0u;
            mc->ag[i].collisions = 0u;
            mc->ag[i].dyn_collisions = 0u;
        }
    }
}

static float maze3d_compute_fitness(void *cart_ctx, uint32_t slot, uint32_t cur_stage, uint32_t exam_steps,
                                    uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols) {
    Maze3dCtx *mc = (Maze3dCtx *)cart_ctx;
    const AgentState *a = &mc->ag[slot];
    if (out_goals)    *out_goals    = a->goals_hit;
    if (out_cols)     *out_cols     = a->collisions;
    if (out_dyn_cols) *out_dyn_cols = a->dyn_collisions;

    float col_w = (cur_stage == 0u) ? 0.70f : 1.60f;
    float dyn_w = (cur_stage == 0u) ? 1.50f : 5.20f;
    float avg_clr = a->min_sdf_accum / (float)(exam_steps > 0u ? exam_steps : 512u);
    float goal_gate = (a->goals_hit >= 1u) ? 1.0f : 0.0f;
    float clr_bonus = fminf(fmaxf(avg_clr, 0.0f), 1.8f) * 60.0f * goal_gate;
    uint32_t stat_cols = (a->collisions >= a->dyn_collisions) ? (a->collisions - a->dyn_collisions) : 0u;
    float fit = a->reward_accum + 85.0f * (float)a->goals_hit + clr_bonus
              - col_w * (float)stat_cols - dyn_w * (float)a->dyn_collisions;
    if (a->goals_hit == 0u) fit = -1250.0f - 2.0f * (float)a->collisions;
    return fit;
}

static void maze3d_print_eval_audit(void *cart_ctx, PrismVkCtx *vk, const char *label,
                                    uint32_t eval_steps, const uint32_t ep_rng[4],
                                    uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols,
                                    double *out_avg_reward, double *out_avg_clr,
                                    const char *render_prefix) {
    (void)vk; (void)ep_rng;
    Maze3dCtx *mc = (Maze3dCtx *)cart_ctx;
    uint32_t g = mc->ag[0].goals_hit;
    uint32_t c = mc->ag[0].collisions;
    uint32_t dc = mc->ag[0].dyn_collisions;
    double ar = (double)mc->ag[0].reward_accum / (double)eval_steps;
    double ac = (double)mc->ag[0].min_sdf_accum / (double)eval_steps;
    if (out_goals)      *out_goals = g;
    if (out_cols)       *out_cols = c;
    if (out_dyn_cols)   *out_dyn_cols = dc;
    if (out_avg_reward) *out_avg_reward = ar;
    if (out_avg_clr)    *out_avg_clr = ac;

    printf("[%s] Frozen 4-Ep 3D Eval (%u steps, lr=0, eps=0) | Goals=%u | Cols=%u (DynAst=%u) | AvgReward=%+.3f | AvgClr=%.2f\n",
           label, eval_steps, g, c, dc, ar, ac);

    const char *tag = (strcmp(label, "BASELINE_3D") == 0) ? "BEFORE" :
                      ((strcmp(label, "TRAINED_3D") == 0) ? "AFTER" : label);
    printf("[%s 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):\n", tag);
    for (uint32_t ep = 0u; ep < 4u; ++ep) {
        uint32_t pts = 0u, goals = 0u, cols_stat = 0u, cols_dyn = 0u, slalom_pts = 0u;
        float path3d = 0.0f, turn_rad = 0.0f;
        float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f, minz = 1e9f, maxz = -1e9f;
        float px0 = 0.0f, py0 = 0.0f, pz0 = 0.0f, vx0 = 0.0f, vy0 = 0.0f, vz0 = 0.0f;
        int has_prev = 0, has_dir = 0;

        for (uint32_t i = 0u; i < PRISM_TRAJ_MAX; ++i) {
            uint32_t code = (uint32_t)(mc->traj[i * 4u + 3u] + 0.5f);
            if ((code & 3u) != ep) continue;
            uint32_t ev = code & 48u;
            float wx = mc->traj[i * 4u + 0u], wy = mc->traj[i * 4u + 1u], wz = mc->traj[i * 4u + 2u];
            if (wx < minx) minx = wx; if (wx > maxx) maxx = wx;
            if (wy < miny) miny = wy; if (wy > maxy) maxy = wy;
            if (wz < minz) minz = wz; if (wz > maxz) maxz = wz;
            if      (ev == 16u) goals++;
            else if (ev == 32u) cols_stat++;
            else if (ev == 48u) cols_dyn++;

            float rc = sqrtf(wx * wx + wy * wy);
            if (rc >= 1.65f && rc <= 3.30f && ev < 32u) slalom_pts++;

            if (has_prev) {
                float dx = wx - px0, dy = wy - py0, dz = wz - pz0;
                float ds = sqrtf(dx * dx + dy * dy + dz * dz);
                path3d += ds;
                if (ds > 0.02f) {
                    float nx = dx / ds, ny = dy / ds, nz = dz / ds;
                    if (has_dir) {
                        float dot = fmaxf(-1.0f, fminf(1.0f, nx * vx0 + ny * vy0 + nz * vz0));
                        turn_rad += acosf(dot);
                    }
                    vx0 = nx; vy0 = ny; vz0 = nz; has_dir = 1;
                }
            }
            px0 = wx; py0 = wy; pz0 = wz; has_prev = 1;
            pts++;
        }

        uint32_t cols = cols_stat + cols_dyn;
        float z_span = (pts > 0u) ? (maxz - minz) : 0.0f;
        float vol3d  = (pts > 0u) ? ((maxx - minx) * (maxy - miny) * z_span) : 0.0f;
        const char *verdict = "3D_DRIFTER";
        if      (goals >= 3u && cols <= 10u && z_span >= 3.5f) verdict = "3D_ACE_PILOT";
        else if (goals >= 2u && cols <= 14u && z_span >= 2.5f) verdict = "3D_SLALOM";
        else if (goals >= 1u && cols <= 15u)                   verdict = "3D_NAVIGATOR";
        else if (z_span < 1.2f)                                verdict = "2D_FLAT_FLYER";
        else if (vol3d < 120.0f && turn_rad > 14.0f)           verdict = "SPIN_TRAP";
        else if (cols >= 18u)                                  verdict = "WALL_GRINDER";
        else if (vol3d > 600.0f && cols <= 8u)                 verdict = "3D_EXPLORER";

        printf("  ep%u: Goals=%2u | Cols=%2u(S:%2u,D:%2u) | Path3D=%5.1f | ZSpan=%4.1f | Vol3D=%6.0f | Slalom=%2u | -> %s\n",
               ep, goals, cols, cols_stat, cols_dyn, path3d, z_span, vol3d, slalom_pts, verdict);
    }

    if (render_prefix) {
        char path[512];
        snprintf(path, sizeof(path), "%s_flight3d.png", render_prefix);
        prism_render_arena_3d_png(path, mc->traj, PRISM_TRAJ_MAX);
        printf("[RENDER 3D FLIGHT 1080P] SAVED -> %s\n", path);
    }
}

const PrismCartridge PRISM_CARTRIDGE_MAZE3D = {
    .name = "maze3d",
    .init = maze3d_init,
    .destroy = maze3d_destroy,
    .bake_world = maze3d_bake_world,
    .reset_episode = maze3d_reset_episode,
    .step_physics = maze3d_step_physics,
    .reset_exam_metrics = maze3d_reset_exam_metrics,
    .compute_fitness = maze3d_compute_fitness,
    .print_eval_audit = maze3d_print_eval_audit
};
