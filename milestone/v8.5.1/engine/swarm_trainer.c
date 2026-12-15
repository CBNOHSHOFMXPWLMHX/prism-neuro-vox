#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "prism_engine.h"
#include "prism_subcortex.h"

#define VK_CHECK(x) do { VkResult vk_err_ = (x); if (vk_err_ != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at %s:%d\n", vk_err_, __FILE__, __LINE__); exit(1); } } while (0)

static inline float swarm_fp16_to_f32(uint16_t h) {
    uint32_t s = (uint32_t)(h >> 15u) << 31u;
    uint32_t e = (h >> 10u) & 0x1Fu;
    uint32_t m = h & 0x3FFu;
    if (e == 0u) {
        if (m == 0u) { float z = 0.0f; return s ? -z : z; }
        float v = ldexpf((float)m, -24);
        return s ? -v : v;
    }
    if (e == 31u) return m ? NAN : (s ? -INFINITY : INFINITY);
    uint32_t f = s | ((e + 112u) << 23u) | (m << 13u);
    float out;
    memcpy(&out, &f, 4);
    return out;
}

typedef struct {
    uint32_t goals, cols, dyn_cols;
    double   avg_reward, avg_clr;
} EvalSummary;

static EvalSummary eval_frozen_arena(PrismVkCtx *vk, PrismNeuroCore *nc,
                                     const PrismCartridge *cart, void *cart_ctx,
                                     const char *label, const char *audit_tag,
                                     uint32_t eval_seed, uint32_t world_stage,
                                     const char *render_prefix) {
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    VkMemoryBarrier compBar = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
    };
    VkMemoryBarrier fillBar = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
    };

    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) nc->st[i].ballot_skipped = 0u;
    nc->eval_single_agent = 1;
    prism_sys2_reset_eval_state(nc);
    prism_exec_reset_slot0(nc);
    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
    vkCmdFillBuffer(vk->cmd, nc->bufHotA, 0, nc->hotSz, 0);
    vkCmdFillBuffer(vk->cmd, nc->bufHotB, 0, nc->hotSz, 0);
    vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, &fillBar, 0, NULL, 0, NULL);
    prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, 0u, 3, &fillBar);
    prism_neuro_reset_subcortex_state(nc, vk->cmd, 1, &fillBar);
    VK_CHECK(vkEndCommandBuffer(vk->cmd));
    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(vk->queue));
    if (nc->st[0].ballot_skipped > 0u) {
        nc->st[0].active_count = nc->st[0].ballot_skipped;
        nc->st[0].ballot_skipped = 0u;
    }

    uint32_t ep_rng[4] = {0};
    cart->reset_exam_metrics(cart_ctx, 1, eval_seed, ep_rng);
    nc->st->surprise_accum_q16 = 0u;
    nc->st->surprise_samples   = 0u;

    /* Note: ep_rng[0] is captured before ep 0, ep_rng[1..3] are updated inside eval or before each ep */
    double sub_gpu_ms = 0.0;
    const int trace_m = (getenv("PRISM_TRACE_M") != NULL);
    for (uint32_t ep = 0u; ep < 4u; ++ep) {
        uint32_t wseed = 0u; /* cartridge handles eval_unseen internally when world_seed == 0xFFFFFFFFu */
        (void)wseed;
        for (uint32_t chunk = 0u; chunk < 16u; ++chunk) {
            if (trace_m && ep == 0u && chunk == 0u) {
                for (uint32_t k = 0u; k < 16u; ++k) {
                    uint32_t pstep = k;
                    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
                    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
                    if (k == 0u) {
                        cart->bake_world(cart_ctx, vk, vk->cmd, 0.0f, world_stage, 0u, ep | 0x80000000u, &compBar);
                        cart->reset_episode(cart_ctx, vk, vk->cmd, 0u, 1u, ep, world_stage, ep | 0x80000000u, &compBar);
                        prism_neuro_reset_subcortex_state(nc, vk->cmd, 0, &fillBar);
                    }
                    cart->bake_world(cart_ctx, vk, vk->cmd, (float)k * 0.08f, world_stage, 1u, ep | 0x80000000u, &compBar);
                    prism_neuro_record_step(nc, vk->cmd, vk->dsBus, 0.0f, 2.5f, 0.0f, pstep, 0u, &compBar);
                    cart->step_physics(cart_ctx, vk, vk->cmd, pstep, 1u, ep, 0.0f, world_stage, ep | 0x80000000u, &compBar);
                    prism_neuro_record_copy_hot(nc, vk->cmd);
                    VK_CHECK(vkEndCommandBuffer(vk->cmd));
                    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
                    VK_CHECK(vkQueueWaitIdle(vk->queue));
                    if (k < 6u) {
                        const float *m = vk->motor[0].axis;
                        printf("[TRACE pstep=%u] m=[%+.6f,%+.6f,%+.6f,%+.6f,%+.6f,%+.6f]\n",
                               pstep, m[0], m[1], m[2], m[3], m[4], m[5]);
                    }
                }
                continue;
            }
            VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
            VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
            if (chunk == 0u) {
                cart->bake_world(cart_ctx, vk, vk->cmd, 0.0f, world_stage, 0u, ep | 0x80000000u, &compBar);
                cart->reset_episode(cart_ctx, vk, vk->cmd, 0u, 1u, ep, world_stage, ep | 0x80000000u, &compBar);
                prism_neuro_reset_subcortex_state(nc, vk->cmd, 0, &fillBar);
            }
            vkCmdResetQueryPool(vk->cmd, vk->qpool, 0, 2);
            vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, vk->qpool, 0);
            for (uint32_t k = 0u; k < 16u; ++k) {
                uint32_t step_in_ep = chunk * 16u + k;
                uint32_t pstep = ep * 256u + step_in_ep;
                cart->bake_world(cart_ctx, vk, vk->cmd, (float)ep * 1.57f + (float)step_in_ep * 0.08f,
                                 world_stage, 1u, ep | 0x80000000u, &compBar);
                prism_neuro_record_step(nc, vk->cmd, vk->dsBus, 0.0f, 2.5f, 0.0f, pstep, 0u, &compBar);
                cart->step_physics(cart_ctx, vk, vk->cmd, pstep, 1u, ep, 0.0f, world_stage, ep | 0x80000000u, &compBar);
                prism_neuro_record_copy_hot(nc, vk->cmd);
            }
            vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 1);
            VK_CHECK(vkEndCommandBuffer(vk->cmd));
            VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
            VK_CHECK(vkQueueWaitIdle(vk->queue));
            uint64_t ts[2] = {0, 0};
            if (vkGetQueryPoolResults(vk->dev, vk->qpool, 0, 2, sizeof(ts), ts, sizeof(uint64_t),
                                      VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS) {
                sub_gpu_ms += (double)(ts[1] - ts[0]) * vk->tsPeriodNs * 1e-6;
            }
        }
    }

    if (nc->sub_enabled && nc->pSubCtrl) {
        const PrismCtrlIndirect *sc = (const PrismCtrlIndirect *)nc->pSubCtrl;
        printf("[SUBCORTEX EVAL] GPU=%.2f ms (%.4f ms/pstep) | ThalamusW=[%.2f,%.2f] (Lock=%u) | Bricks=%u\n",
               sub_gpu_ms, sub_gpu_ms / 1024.0, sc->thalamus_w[0], sc->thalamus_w[1],
               (sc->feature_flags >> 31u) & 1u, nc->ind->x);
    }

    EvalSummary es = {0};
    cart->print_eval_audit(cart_ctx, vk, label, 1024u, ep_rng,
                           &es.goals, &es.cols, &es.dyn_cols, &es.avg_reward, &es.avg_clr,
                           render_prefix);
    (void)audit_tag;
    nc->eval_single_agent = 0;
    if (nc->ind->x > 0u) {
        VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
        prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, 0u, 1, &fillBar);
        VK_CHECK(vkEndCommandBuffer(vk->cmd));
        VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(vk->queue));
    }
    return es;
}

static double run_stage(PrismVkCtx *vk, PrismNeuroCore *nc, const PrismCartridge *cart,
                        void *cart_ctx, const PrismRunCfg *cfg, const char *stage_name,
                        uint32_t start_pstep, float lr_hi, float eps_hi) {
    uint32_t stage_steps = cfg->steps;
    if (stage_steps == 0u) return 0.0;
    const uint32_t BATCH = PRISM_CMD_BATCH_STEPS;

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    VkMemoryBarrier compBar = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
    };
    VkMemoryBarrier fillBar = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
    };

    NeuroMetaCluster *hof_pool = (NeuroMetaCluster *)malloc(sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    uint32_t *hof_dna = (uint32_t *)malloc(sizeof(uint32_t) * 2u * PRISM_GRID_N);
    NeuroStats hof_stats = {0};
    PrismRawStats hof_raw = {0};
    float hof_fit = -1e9f;
    uint32_t hof_gen = 0u;
    int has_hof = 0;

    double stage_gpu_ms = 0.0;
    uint32_t last_best_aid = 0u;
    uint32_t baked_stage = 0xFFFFFFFFu;
    uint32_t cur_wseed = 1001u;

    uint32_t hist_vox_ids[96];
    uint32_t hist_node_cnt = 0u;
    uint32_t snap_cnt      = 0u;
    float   *act_hist      = (float *)calloc(96u * PRISM_SLEEP_SNAP_FRAMES, sizeof(float));
    float   *y_hist        = (float *)calloc(PRISM_SLEEP_SNAP_FRAMES, sizeof(float));

    for (uint32_t local_base = 0u; local_base < stage_steps; local_base += BATCH) {
        uint32_t run = (local_base + BATCH <= stage_steps) ? BATCH : (stage_steps - local_base);
        uint32_t prev_goals = 0u, prev_cols = 0u, prev_dyn = 0u;
        float prev_fit = cart->compute_fitness(cart_ctx, 0u, cfg->world_stage, 512u, &prev_goals, &prev_cols, &prev_dyn);
        (void)prev_fit;

        VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
        vkCmdResetQueryPool(vk->cmd, vk->qpool, 0, 2);
        vkCmdFillBuffer(vk->cmd, nc->bufStats, 16, 16, 0);
        vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             0, 1, &fillBar, 0, NULL, 0, NULL);
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, vk->qpool, 0);

        for (uint32_t k = 0u; k < run; ++k) {
            uint32_t lstep = local_base + k;
            uint32_t pstep = start_pstep + lstep;
            uint32_t ep    = (pstep >> 8u) & 3u;
            float prog     = (float)lstep / (float)(stage_steps > 1u ? stage_steps - 1u : 1u);
            uint32_t wstage = cfg->world_stage;
            if (cfg->curriculum) {
                if (cfg->start_stage == 1u)      wstage = (prog < 0.35f) ? 1u : 2u;
                else if (cfg->start_stage >= 2u) wstage = 2u;
                else                             wstage = (prog < 0.10f) ? 0u : ((prog < 0.55f) ? 1u : 2u);
            }
            float sim_t    = (float)ep * 1.57f + (float)(lstep & 255u) * 0.08f;

            uint32_t gen_step = lstep & 2047u;
            int exam_half = (gen_step >= 1536u) ? 1 : 0;
            if (gen_step == 1536u) {
                cur_wseed = 1000u + (lstep >> 11u) + 1u;
                baked_stage = 0xFFFFFFFFu;
            } else if (gen_step == 1792u) {
                cur_wseed = 7777u;
                baked_stage = 0xFFFFFFFFu;
            }

            if ((lstep & 255u) == 0u) {
                cart->reset_episode(cart_ctx, vk, vk->cmd, pstep, 0u, ep, wstage, cur_wseed, &compBar);
            }

            float lr_mid = lr_hi * 0.57f;
            float lr     = (prog < 0.65f) ? (lr_hi - (lr_hi - lr_mid) * (prog / 0.65f))
                                          : (lr_mid - (lr_mid - 0.06f) * ((prog - 0.65f) / 0.35f));
            float g_thr  = (prog < 0.65f) ? 0.48f : 1.50f;
            float p_thr  = (prog < 0.65f) ? 0.12f : (0.12f + 0.06f * ((prog - 0.65f) / 0.35f));
            float eps_s  = eps_hi * (1.0f - 0.62f * prog);
            if (exam_half) {
                lr = 0.0f;
                eps_s = 0.0f;
            }
            if (cfg->gestate) {
                float t_alpha = (prog < 0.35f) ? 0.0f : ((prog < 0.65f) ? 0.50f : 1.0f);
                float c_alpha = exam_half ? 1.0f : t_alpha;
                nc->gest_alpha_q16 = ((uint32_t)roundf(c_alpha * 65535.0f) & 0xFFFFu) | (1u << 16u);
            } else {
                nc->gest_alpha_q16 = 0u;
            }

            if (k == run - 1u) {
                vkCmdFillBuffer(vk->cmd, nc->bufStats, 24, 8, 0);
                vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                     0, 1, &fillBar, 0, NULL, 0, NULL);
            }

            if (wstage != baked_stage) {
                cart->bake_world(cart_ctx, vk, vk->cmd, sim_t, wstage, 0u, cur_wseed, &compBar);
                baked_stage = wstage;
            }
            cart->bake_world(cart_ctx, vk, vk->cmd, sim_t, wstage, 1u, cur_wseed, &compBar);

            prism_neuro_record_step(nc, vk->cmd, vk->dsBus, lr, g_thr, p_thr, pstep, 0u, &compBar);
            cart->step_physics(cart_ctx, vk, vk->cmd, pstep, 0u, ep, eps_s, wstage, cur_wseed, &compBar);
            if (!exam_half) {
                prism_neuro_record_learn(nc, vk->cmd, vk->dsBus, lr, g_thr, p_thr, pstep, &compBar);
            } else if (((vk->ctrl[0].context_phase & 3u) >= 2u) || cfg->gestate) {
                VkBufferCopy hcp = { 0, 0, nc->swarmHotSz };
                vkCmdCopyBuffer(vk->cmd, nc->bufHotB, nc->bufHotA, 1, &hcp);
                vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                     0, 1, &fillBar, 0, NULL, 0, NULL);
            }

            if (!exam_half && (lstep & (PRISM_GROWTH_INTERVAL - 1u)) == (PRISM_GROWTH_INTERVAL - 1u)) {
                prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, lr, g_thr, p_thr, pstep, 0, &fillBar);
            }

            /* phase 2 commit */
            cart->step_physics(cart_ctx, vk, vk->cmd, pstep, 0u, ep, eps_s, wstage, cur_wseed, &compBar);
        }

        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 1);
        VK_CHECK(vkEndCommandBuffer(vk->cmd));
        VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(vk->queue));

        uint64_t ts[2] = {0, 0};
        VK_CHECK(vkGetQueryPoolResults(vk->dev, vk->qpool, 0, 2, sizeof(ts), ts, sizeof(uint64_t),
                                       VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double batch_ms = (double)(ts[1] - ts[0]) * vk->tsPeriodNs * 1e-6;
        stage_gpu_ms += batch_ms;

        uint32_t done = local_base + run;
        if (nc->homeo_enabled && act_hist && y_hist && ((done & 15u) == 0u) && snap_cnt < PRISM_SLEEP_SNAP_FRAMES) {
            if (hist_node_cnt == 0u) {
                prism_neuro_readback_slice(nc, vk, 0u, hof_pool);
                for (uint32_t v = 0u; v < PRISM_GRID_N && hist_node_cnt < 96u; ++v) {
                    if ((hof_pool[v].flags_role & 3u) == ROLE_RELAY &&
                        ((hof_pool[v].w_local_packed >> 26u) & 3u) == 3u &&
                        (hof_pool[v].flags_role & 128u) == 0u) {
                        hist_vox_ids[hist_node_cnt++] = v;
                    }
                }
            }
            if (hist_node_cnt >= 2u && nc->bufHotB && nc->bufStage) {
                VkBufferCopy hcp = { 0, 0, nc->hotSz };
                VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
                VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
                vkCmdCopyBuffer(vk->cmd, nc->bufHotB, nc->bufStage, 1, &hcp);
                VK_CHECK(vkEndCommandBuffer(vk->cmd));
                VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
                VK_CHECK(vkQueueWaitIdle(vk->queue));
                const uint32_t *hot0 = (const uint32_t *)nc->pStage;
                for (uint32_t a = 0u; a < hist_node_cnt; ++a) {
                    float v = swarm_fp16_to_f32((uint16_t)(hot0[hist_vox_ids[a]] & 0xFFFFu));
                    act_hist[(size_t)a * PRISM_SLEEP_SNAP_FRAMES + snap_cnt] = isfinite(v) ? v : 0.0f;
                }
                y_hist[snap_cnt] = vk->motor ? vk->motor[0].axis[0] : 0.0f;
                snap_cnt++;
            }
        }
        if (!cfg->quiet_csv && ((done & 255u) == 0u || done == stage_steps)) {
            double o0_pct = 100.0 * (1.0 - (double)nc->st->active_count / (double)PRISM_GRID_N);
            uint32_t cur_g = 0u, cur_c = 0u, cur_d = 0u;
            (void)cart->compute_fitness(cart_ctx, 0u, cfg->world_stage, 512u, &cur_g, &cur_c, &cur_d);
            printf("%s,%u,%u,%.2f,%u,%u,%u,%u,%u,%+.3f,%u,%.4f,%u\n",
                   stage_name, start_pstep + done, nc->st->active_count, o0_pct,
                   nc->st->total_born, nc->st->total_pruned, nc->st->synapse_count,
                   cur_g - prev_goals, cur_c - prev_cols, 0.0,
                   nc->st->ballot_skipped, batch_ms / (double)run, nc->st->nan_count);
        }

        if ((done & 2047u) == 1536u) {
            cart->reset_exam_metrics(cart_ctx, 0, 0u, NULL);
        }

        if ((done & 2047u) == 0u) {
            uint32_t gen_id = done >> 11u;
            float gen_prog = (float)(done - 1u) / (float)(stage_steps > 1u ? stage_steps - 1u : 1u);
            uint32_t cur_stage = cfg->world_stage;
            if (cfg->curriculum) {
                if (cfg->start_stage == 1u)      cur_stage = (gen_prog < 0.35f) ? 1u : 2u;
                else if (cfg->start_stage >= 2u) cur_stage = 2u;
                else                             cur_stage = (gen_prog < 0.10f) ? 0u : ((gen_prog < 0.55f) ? 1u : 2u);
            }
            float fitness[PRISM_SWARM_N];
            uint32_t rank[PRISM_SWARM_N];
            uint32_t g_arr[PRISM_SWARM_N], c_arr[PRISM_SWARM_N], d_arr[PRISM_SWARM_N];
            for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
                fitness[i] = cart->compute_fitness(cart_ctx, i, cur_stage, 512u, &g_arr[i], &c_arr[i], &d_arr[i]);
                if (cfg->gestate && nc->st[i].err_samples > 0u) {
                    float pm = (float)nc->st[i].err_accum_q16 / (65536.0f * (float)nc->st[i].err_samples);
                    fitness[i] -= 40.0f * pm;
                }
                rank[i] = i;
            }
            for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
                for (uint32_t j = i + 1u; j < PRISM_SWARM_N; ++j) {
                    if (fitness[rank[j]] > fitness[rank[i]]) {
                        uint32_t tmp = rank[i]; rank[i] = rank[j]; rank[j] = tmp;
                    }
                }
            }
            uint32_t examBest = rank[0];
            last_best_aid = examBest;
            float top4_avg = 0.25f * (fitness[rank[0]] + fitness[rank[1]] + fitness[rank[2]] + fitness[rank[3]]);
            float worst = fitness[rank[PRISM_SWARM_N - 1u]];
            float t_alpha_gen = (gen_prog < 0.35f) ? 0.0f : ((gen_prog < 0.65f) ? 0.50f : 1.0f);
            if (cfg->gestate) {
                float pmse = (nc->st[examBest].err_samples > 0u)
                           ? ((float)nc->st[examBest].err_accum_q16 / (65536.0f * (float)nc->st[examBest].err_samples)) : 0.0f;
                printf("[SWARM GEN %2u | step %5u] ExamBest=#%2u (Fit=%+.1f G=%u C=%u) | Top4Avg=%+.1f | Worst=%+.1f | alpha=%.2f | PlacentaMSE=%.4f\n",
                       gen_id, start_pstep + done, examBest, fitness[examBest], g_arr[examBest], c_arr[examBest],
                       top4_avg, worst, t_alpha_gen, pmse);
            } else {
                printf("[SWARM GEN %2u | step %5u] ExamBest=#%2u (Fit=%+.1f G=%u C=%u) | Top4Avg=%+.1f | Worst=%+.1f\n",
                       gen_id, start_pstep + done, examBest, fitness[examBest], g_arr[examBest], c_arr[examBest],
                       top4_avg, worst);
            }

            int new_hof = 0;
            uint32_t hof_stage = cfg->curriculum ? 2u : cfg->world_stage;
            int hof_alpha_ok = (!cfg->gestate) || (t_alpha_gen >= 0.99f);
            if (cur_stage == hof_stage && hof_alpha_ok && fitness[examBest] > hof_fit) {
                hof_fit = fitness[examBest];
                hof_gen = gen_id;
                hof_stats = nc->st[examBest];
                if (nc->rawSt) hof_raw = *nc->rawSt;
                prism_neuro_readback_slice(nc, vk, examBest, hof_pool);
                if (nc->dna && hof_dna) memcpy(hof_dna, nc->dna + (size_t)examBest * PRISM_GRID_N * 2u, sizeof(uint32_t) * 2u * PRISM_GRID_N);
                has_hof = 1;
                new_hof = 1;
                printf("  >>> [HALL OF FAME] Honest Exam Record! Gen=%u | Slot=#%u | Fit=%+.1f (G=%u C=%u)\n",
                       hof_gen, examBest, hof_fit, g_arr[examBest], c_arr[examBest]);
            }

            MitosisPush mpc = {0};
            mpc.mut_seed = start_pstep + done;
            mpc.gen_id   = gen_id;
            mpc.pad0     = (uint32_t)cfg->gestate;
            NeuroStats tmpStats[PRISM_SWARM_N];
            memcpy(tmpStats, nc->st, sizeof(tmpStats));
            if (has_hof && !new_hof) {
                uint32_t top3[3] = { rank[0], rank[1], rank[2] };
                mpc.src_idx[0] = 0u;
                mpc.src_idx[1] = top3[0];
                mpc.src_idx[2] = top3[1];
                mpc.src_idx[3] = top3[2];
                for (uint32_t dst = 4u; dst < PRISM_SWARM_N; ++dst) {
                    mpc.src_idx[dst] = ((dst & 1u) == 0u) ? 0u : top3[(dst >> 1u) % 3u];
                }
                for (uint32_t dst = 0u; dst < PRISM_SWARM_N; ++dst) {
                    nc->st[dst] = (dst == 0u || (dst >= 4u && (dst & 1u) == 0u)) ? hof_stats : tmpStats[mpc.src_idx[dst]];
                }
            } else {
                for (uint32_t dst = 0u; dst < PRISM_SWARM_N; ++dst) {
                    uint32_t src = rank[dst & 3u];
                    mpc.src_idx[dst] = src;
                    nc->st[dst] = tmpStats[src];
                }
            }
            last_best_aid = 0u;

            VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
            VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
            prism_neuro_record_mitosis(nc, vk->cmd, vk->dsBus, &mpc, &compBar, &fillBar);
            prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, start_pstep + done, 1, &fillBar);
            VK_CHECK(vkEndCommandBuffer(vk->cmd));
            VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
            VK_CHECK(vkQueueWaitIdle(vk->queue));
            for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
                nc->st[i].ballot_skipped = 0u;
                nc->st[i].err_accum_q16  = 0u;
                nc->st[i].err_samples    = 0u;
            }

            cart->reset_exam_metrics(cart_ctx, 0, 0u, NULL);
            cur_wseed = 1000u + gen_id + 1u;
            baked_stage = 0xFFFFFFFFu;

            if (vk->motor) {
                float motor_sig[PRISM_SWARM_N][4];
                for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
                    motor_sig[i][0] = vk->motor[i].axis[0];
                    motor_sig[i][1] = vk->motor[i].axis[1];
                    motor_sig[i][2] = vk->motor[i].axis[2];
                    motor_sig[i][3] = vk->motor[i].axis[3];
                }
                prism_social_step_gen(&nc->social, &nc->homeo, &nc->codebook, fitness, motor_sig, gen_id);
            }

            if (nc->homeo_enabled) {
                float mean_lp = 0.0f, tr_err = 0.0f;
                if (nc->sys2_enabled && nc->pCriticSt) {
                    const PrismCriticState *cs = (const PrismCriticState *)nc->pCriticSt;
                    tr_err  = cs[examBest].traced_err;
                    mean_lp = cs[examBest].regret_ema;
                }
                uint32_t active_neo = nc->st[examBest].active_count;
                uint32_t idle_cells = (active_neo > nc->sub_node_count) ? (active_neo - nc->sub_node_count) / 4u : 0u;
                int want_sleep = prism_homeo_step_gen(&nc->homeo, active_neo, idle_cells,
                                                      mean_lp, tr_err, top4_avg, 3u);
                uint32_t cur_phase = vk->ctrl[0].context_phase & 3u;
                if (want_sleep && (cur_phase >= 2u || cfg->gestate) && snap_cnt >= PRISM_SLEEP_SNAP_FRAMES && nc->sub_enabled && nc->ind->x > 0u) {
                    prism_sleep_consolidate(nc, vk, act_hist, y_hist, snap_cnt, 96u, hist_vox_ids, hist_node_cnt);
                    snap_cnt = 0u;
                    hist_node_cnt = 0u;
                }
            }
        }
    }

    if (has_hof) {
        prism_neuro_upload_slice(nc, vk, 0u, hof_pool);
        if (nc->dna && hof_dna) memcpy(nc->dna, hof_dna, sizeof(uint32_t) * 2u * PRISM_GRID_N);
        nc->st[0] = hof_stats;
        if (nc->rawSt) *nc->rawSt = hof_raw;
        VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
        prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, start_pstep + stage_steps, 1, &fillBar);
        VK_CHECK(vkEndCommandBuffer(vk->cmd));
        VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(vk->queue));
        nc->st[0].ballot_skipped = 0u;
        printf("[HALL OF FAME] Restored Gen %u Champion (Fit=%+.1f) -> Slot #0 for Frozen Eval!\n", hof_gen, hof_fit);
    } else if (last_best_aid != 0u) {
        prism_neuro_readback_slice(nc, vk, last_best_aid, hof_pool);
        prism_neuro_upload_slice(nc, vk, 0u, hof_pool);
        if (nc->dna) memcpy(nc->dna, nc->dna + (size_t)last_best_aid * PRISM_GRID_N * 2u, sizeof(uint32_t) * 2u * PRISM_GRID_N);
        nc->st[0] = nc->st[last_best_aid];
    }

    nc->gest_alpha_q16 = 0u;
    free(act_hist);
    free(y_hist);
    free(hof_pool);
    free(hof_dna);
    return stage_gpu_ms;
}

extern int prism_eco_run_epoch(PrismVkCtx *vk, PrismNeuroCore *nc, void *cart_ctx, const PrismRunCfg *cfg);

int prism_engine_run(PrismVkCtx *vk, PrismNeuroCore *nc, const PrismCartridge *cart,
                     void *cart_ctx, const PrismRunCfg *cfg, uint32_t lifetime_steps) {
    if (strcmp(cart->name, "eco3d") == 0) {
        return prism_eco_run_epoch(vk, nc, cart_ctx, cfg);
    }
    if (cfg->steps == 0u) {
        EvalSummary ev = eval_frozen_arena(vk, nc, cart, cart_ctx, "ZERO_SHOT", "ZERO_SHOT",
                                           cfg->seed + 999u, cfg->world_stage, cfg->render_prefix);
        if (cfg->verify) prism_neuro_audit_topology(nc, vk, "STAGE1", 1);
        if (cfg->save_brain) prism_pnv_save(cfg->save_brain, nc, vk, lifetime_steps, cfg->seed);
        double surp = (nc->st->surprise_samples > 0u)
            ? ((double)nc->st->surprise_accum_q16 / (65536.0 * (double)nc->st->surprise_samples)) : 0.0;
        printf("[V620 SUMMARY] seed=%u | Age=%u | ZeroShot(G=%u,C=%u,Dyn=%u,R=%+.3f,Clr=%.2f) | Eyes=%u(Born=%u) | Surprise=%.3f | Active=%u | Bricks=%u/%u\n",
               cfg->seed, lifetime_steps, ev.goals, ev.cols, ev.dyn_cols, ev.avg_reward, ev.avg_clr,
               nc->st->eye_count, nc->st->eyes_born, surp, nc->st->active_count,
               nc->ind->x, PRISM_SWARM_MAX_BRICKS);
        return 0;
    }

    EvalSummary ev_base = eval_frozen_arena(vk, nc, cart, cart_ctx, "BASELINE_3D", "BEFORE",
                                            cfg->seed + 999u, cfg->world_stage, NULL);
    if (!cfg->quiet_csv) {
        printf("stage,phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans\n");
    }

    int loaded = (cfg->load_brain != NULL);
    float lr_start  = loaded ? (0.42f * 0.45f) : 0.42f;
    float eps_start = loaded ? (0.45f * 0.55f) : 0.45f;
    double ms_s1 = run_stage(vk, nc, cart, cart_ctx, cfg, "1_FLIGHT3D", 0u, lr_start, eps_start);

    EvalSummary ev_s1 = eval_frozen_arena(vk, nc, cart, cart_ctx, "TRAINED_3D", "AFTER",
                                          cfg->seed + 999u, cfg->world_stage, cfg->render_prefix);
    if (cfg->verify) prism_neuro_audit_topology(nc, vk, "STAGE1", 1);

    uint32_t total_age = lifetime_steps + cfg->steps;
    if (cfg->save_brain) prism_pnv_save(cfg->save_brain, nc, vk, total_age, cfg->seed);
    if ((cfg->drq_archive || cfg->map_elites_path) && cfg->save_brain) {
        NeuroMetaCluster *tmp_p = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
        float dna_c[6] = {0}, hyb_r = 0.0f, t_dep = 0.0f;
        if (tmp_p) {
            prism_neuro_readback_slice(nc, vk, 0u, tmp_p);
            prism_neuro_compute_dna_centroid(nc, tmp_p, dna_c, &hyb_r, &t_dep);
            free(tmp_p);
        }
        float base_fit  = (float)(ev_base.goals * 240.0 + ev_base.avg_reward * 100.0 - ev_base.cols * 1.2);
        float end_fit   = (float)(ev_s1.goals   * 240.0 + ev_s1.avg_reward   * 100.0 - ev_s1.cols   * 1.2);
        float b_delta   = end_fit - base_fit;
        float b_vel     = b_delta / fmaxf((float)cfg->steps / 1024.0f, 1.0f);
        PrismBaldwinReport br = {
            .baseline_fit   = base_fit,
            .trained_fit    = end_fit,
            .baldwin_delta  = b_delta,
            .learn_velocity = b_vel,
            .baldwin_score  = end_fit + 0.35f * fmaxf(0.0f, b_delta),
            .hybrid_ratio   = hyb_r,
            .temporal_depth = t_dep,
            .niche_x        = (uint32_t)fminf(3.0f, floorf(hyb_r * 4.0f)),
            .niche_y        = (uint32_t)fminf(3.0f, floorf(t_dep * 4.0f))
        };
        if (cfg->drq_archive && nc->sys2_enabled && nc->pCriticSt) {
            const PrismCriticState *cs = (const PrismCriticState *)nc->pCriticSt;
            prism_drq_spar_and_update(cfg->drq_archive, cfg->save_brain,
                                      end_fit, cs[2].regret_ema, cs[2].traced_err, dna_c, nc->generation);
        }
        if (cfg->map_elites_path) {
            prism_map_elites_update(cfg->map_elites_path, cfg->save_brain,
                                    &br, dna_c, nc->bio_sex, nc->generation);
        }
    }
    if (cfg->dream_steps > 0u) prism_neuro_run_dream(nc, vk, vk->dsBus, cfg->dream_steps);

    if (getenv("PRISM_PROFILE") != NULL) {
        VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
        VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
        VkMemoryBarrier fillBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
        nc->eval_single_agent = 0;
        VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
        vkCmdResetQueryPool(vk->cmd, vk->qpool, 2, 10);
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, vk->qpool, 2);
        cart->bake_world(cart_ctx, vk, vk->cmd, 0.08f, cfg->world_stage, 1u, 1001u, &compBar);
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 3);
        if (nc->sub_enabled) {
            int saved_sys2 = nc->sys2_enabled;
            uint32_t saved_ind = nc->ind->x;
            nc->ind->x = 0u; nc->sys2_enabled = 0;
            prism_neuro_record_step(nc, vk->cmd, vk->dsBus, 0.0f, 0.48f, 0.12f, 1u, 0u, &compBar);
            nc->ind->x = saved_ind; nc->sys2_enabled = saved_sys2;
        }
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 4);
        if (nc->use_dense_neo) {
            NeuroPush npc = {
                .lr = 0.0f, .growth_thresh = 0.48f, .prune_thresh = 0.12f,
                .phys_step = 1u, .subtick = 0u, .max_clusters = nc->max_clusters,
                .dream_mode = 0u, .pad1 = nc->gest_alpha_q16 | (nc->sub_enabled ? (1u << 17u) : 0u)
            };
            VkDescriptorSet esets[2] = { nc->dsDenseEyes, vk->dsBus };
            vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeEyesDense);
            vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plEyesDense, 0, 2, esets, 0, NULL);
            vkCmdPushConstants(vk->cmd, nc->plEyesDense, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &npc);
            vkCmdDispatch(vk->cmd, PRISM_SWARM_N, 1u, 1u);
            vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                 0, 1, &compBar, 0, NULL, 0, NULL);
            vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 5);

            VkDescriptorSet hsets[2] = { nc->dsDenseStep, vk->dsBus };
            vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeHotDense);
            vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plHotDense, 0, 2, hsets, 0, NULL);
            vkCmdPushConstants(vk->cmd, nc->plHotDense, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &npc);
            vkCmdDispatch(vk->cmd, PRISM_SWARM_N, 1u, 1u);
            vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                 0, 1, &compBar, 0, NULL, 0, NULL);
        } else {
            vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 5);
            int saved_sub = nc->sub_enabled, saved_sys2 = nc->sys2_enabled;
            nc->sub_enabled = 0; nc->sys2_enabled = 0;
            prism_neuro_record_step(nc, vk->cmd, vk->dsBus, 0.0f, 0.48f, 0.12f, 1u, 0u, &compBar);
            nc->sub_enabled = saved_sub; nc->sys2_enabled = saved_sys2;
        }
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 6);
        prism_sys2_record(nc, vk->cmd, vk->dsBus, 1u, 0u, 0u, 0.0f, &compBar);
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 7);
        cart->step_physics(cart_ctx, vk, vk->cmd, 1u, 0u, 0u, 0.0f, cfg->world_stage, 1001u, &compBar);
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 8);
        prism_neuro_record_learn(nc, vk->cmd, vk->dsBus, 0.0f, 0.48f, 0.12f, 1u, &compBar);
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 9);
        prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, 1u, 1, &fillBar);
        vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 10);
        VK_CHECK(vkEndCommandBuffer(vk->cmd));
        VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(vk->queue));
        uint64_t pt[9] = {0};
        VK_CHECK(vkGetQueryPoolResults(vk->dev, vk->qpool, 2, 9, sizeof(pt), pt, sizeof(uint64_t),
                                       VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double k_ms = vk->tsPeriodNs * 1e-6;
        printf("[GPU PROFILE 16-AG] World=%.3f ms | Subcortex=%.3f ms | NeoEyes=%.3f ms | NeoHot=%.3f ms | Sys2Plan=%.3f ms | Phys=%.3f ms | NeoLearn+Sys2=%.3f ms | Growth(1/32)=%.3f ms | Total=%.3f ms | dense=%d nAct=%u\n",
               (double)(pt[1]-pt[0])*k_ms, (double)(pt[2]-pt[1])*k_ms, (double)(pt[3]-pt[2])*k_ms,
               (double)(pt[4]-pt[3])*k_ms, (double)(pt[5]-pt[4])*k_ms, (double)(pt[6]-pt[5])*k_ms,
               (double)(pt[7]-pt[6])*k_ms, (double)(pt[8]-pt[7])*k_ms,
               (double)(pt[7]-pt[0])*k_ms + (double)(pt[8]-pt[7])*k_ms / 32.0,
               nc->use_dense_neo, nc->activeCounts ? nc->activeCounts[0] : 0u);
    }

    double eval_surp = (nc->st->surprise_samples > 0u)
        ? ((double)nc->st->surprise_accum_q16 / (65536.0 * (double)nc->st->surprise_samples)) : 0.0;
    printf("[V620 SUMMARY] seed=%u | Age=%u | Base(G=%u,C=%u,Dyn=%u) -> Trained3D(G=%u,C=%u,Dyn=%u,R=%+.3f,Clr=%.2f) | Eyes=%u(Born=%u) | Surprise=%.3f | Active=%u | Bricks=%u/%u | GPU=%.1f ms (%.3f ms/pstep)\n",
           cfg->seed, total_age, ev_base.goals, ev_base.cols, ev_base.dyn_cols,
           ev_s1.goals, ev_s1.cols, ev_s1.dyn_cols, ev_s1.avg_reward, ev_s1.avg_clr,
           nc->st->eye_count, nc->st->eyes_born, eval_surp, nc->st->active_count,
           nc->ind->x, PRISM_SWARM_MAX_BRICKS, ms_s1, ms_s1 / (double)cfg->steps);
    return 0;
}
