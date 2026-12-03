#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "neuro_vox.h"

#ifndef SHADER_DIR
#define SHADER_DIR "build"
#endif

#define VK_CHECK(x) do { VkResult r = (x); if (r != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at line %d\n", r, __LINE__); exit(1); } } while (0)

typedef struct {
    int    correct;
    double mae;
} EvalResult;

typedef struct {
    int      first_4of4_step;
    double   first_4of4_ms;
    double   total_gpu_ms;
    uint32_t end_step;
} StageReport;

typedef struct {
    uint32_t idx;
    float    score;
} LesionCand;

typedef struct {
    VkDevice        dev;
    VkQueue         queue;
    VkCommandBuffer cmd;
    VkQueryPool     qpool;
    VkPipeline      pipes[2];
    VkPipelineLayout pl;
    VkDescriptorSet dsets[2];
    VkBuffer        bufA, bufB, bufBackup, bufStats, bufStage;
    NeuroStats     *st;
    void           *pStage;
    VkDeviceSize    poolSz;
    double          tsPeriodNs;
    uint32_t        max_clusters;
} VkCtx;

static uint32_t flat_idx(uint32_t x, uint32_t y, uint32_t z) { return x + (y << 4u) + (z << 8u); }

static uint32_t hash32_u(uint32_t x) {
    x ^= x >> 16u; x *= 0x7feb352du;
    x ^= x >> 15u; x *= 0x846ca68bu;
    return x ^ (x >> 16u);
}

static int cmp_cand(const void *a, const void *b) {
    const LesionCand *ca = (const LesionCand *)a;
    const LesionCand *cb = (const LesionCand *)b;
    if (ca->score < cb->score) return -1;
    if (ca->score > cb->score) return  1;
    return (ca->idx < cb->idx) ? -1 : (ca->idx > cb->idx);
}

static uint32_t find_mem(VkPhysicalDevice pd, uint32_t bits, VkMemoryPropertyFlags req) {
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & req) == req) return i;
    fprintf(stderr, "[FATAL] No matching Vulkan memory type!\n");
    exit(1);
}

static void create_buf(VkDevice dev, VkPhysicalDevice pd, VkDeviceSize sz,
                       VkBufferUsageFlags usage, VkMemoryPropertyFlags props,
                       VkBuffer *buf, VkDeviceMemory *mem) {
    VkBufferCreateInfo bi = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = sz, .usage = usage };
    VK_CHECK(vkCreateBuffer(dev, &bi, NULL, buf));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(dev, *buf, &mr);
    VkMemoryAllocateInfo ai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = mr.size,
        .memoryTypeIndex = find_mem(pd, mr.memoryTypeBits, props)
    };
    VK_CHECK(vkAllocateMemory(dev, &ai, NULL, mem));
    VK_CHECK(vkBindBufferMemory(dev, *buf, *mem, 0));
}

static VkShaderModule load_spv(VkDevice dev, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "[FATAL] Cannot open %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END); long len = ftell(f); rewind(f);
    uint32_t *code = (uint32_t *)malloc((size_t)len);
    if (fread(code, 1, (size_t)len, f) != (size_t)len) { fprintf(stderr, "[FATAL] Read %s\n", path); exit(1); }
    fclose(f);
    VkShaderModuleCreateInfo ci = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = (size_t)len, .pCode = code };
    VkShaderModule mod;
    VK_CHECK(vkCreateShaderModule(dev, &ci, NULL, &mod));
    free(code);
    return mod;
}

static uint32_t seed_initial_brain(NeuroMetaCluster *pool, uint32_t seed) {
    memset(pool, 0, sizeof(NeuroMetaCluster) * GRID_N);
    for (uint32_t i = 0; i < GRID_N; ++i) {
        pool[i].axon_dst0 = 0xFFFFFFFFu;
        pool[i].axon_dst1 = 0xFFFFFFFFu;
        pool[i].seed_hash = (i + 1u) * 2654435761u ^ (seed * 0x9E3779B9u);
    }
    uint32_t active = 0;
    for (uint32_t y = 6; y <= 9; ++y) {
        uint32_t id = flat_idx(4, y, 8);
        pool[id].flags_role = ROLE_INPUT;
        pool[id].energy = 1.0f;
        active++;
    }
    for (uint32_t y = 7; y <= 8; ++y) {
        uint32_t id = flat_idx(9, y, 8);
        pool[id].flags_role = ROLE_OUTPUT;
        pool[id].energy = 1.0f;
        pool[id].w_lat_lo = 0x16EA16EAu;
        pool[id].w_lat_hi = 0xEA1616EAu;
        pool[id].w_local_packed = 0x00006969u;
        pool[id].active_mask = 0xFFu;
        pool[id].axon_dst0 = 0xFFFFFFFFu;
        pool[id].axon_dst1 = 0xFFFFFFFFu;
        active++;
    }
    return active;
}

// 100% неразрушающий Frozen Eval (бэкапит PoolA в GDDR3 bufBackup и восстанавливает обратно!)
static EvalResult eval_frozen(VkCtx *ctx, int invert_task, int verbose, const char *label) {
    const float inputs[4][2] = { {-1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f} };
    const float sign = invert_task ? -1.0f : 1.0f;
    const float targets[4] = { -0.8f * sign, 0.8f * sign, 0.8f * sign, -0.8f * sign };

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkBufferCopy reg = { 0, 0, ctx->poolSz };

    // 1. Сохраняем точную копию PoolA в bufBackup (0 side-effects на обучении)
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufA, ctx->bufBackup, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    int correct = 0;
    double mae = 0.0;
    if (verbose) {
        printf("[%s] Task=%s | Weights & topology 100%% locked (Pass 1 only, 16 ticks/pattern):\n",
               label, invert_task ? "XNOR" : "XOR");
    }

    for (int p = 0; p < 4; ++p) {
        NeuroPush fpc = {
            .in0 = inputs[p][0], .in1 = inputs[p][1], .target_out = targets[p],
            .lr = 0.0f, .growth_thresh = 2.0f, .prune_thresh = 0.0f,
            .step_idx = 0u, .max_clusters = ctx->max_clusters
        };
        VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
        for (int pair = 0; pair < 8; ++pair) {
            vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipes[0]);
            vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pl, 0, 1, &ctx->dsets[0], 0, NULL);
            vkCmdPushConstants(ctx->cmd, ctx->pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &fpc);
            vkCmdDispatch(ctx->cmd, 4, 4, 4);
            vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);

            vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pl, 0, 1, &ctx->dsets[1], 0, NULL);
            vkCmdPushConstants(ctx->cmd, ctx->pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &fpc);
            vkCmdDispatch(ctx->cmd, 4, 4, 4);
            vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);
        }
        vkCmdCopyBuffer(ctx->cmd, ctx->bufA, ctx->bufStage, 1, &reg);
        VK_CHECK(vkEndCommandBuffer(ctx->cmd));
        VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(ctx->queue));

        NeuroMetaCluster *snap = (NeuroMetaCluster *)ctx->pStage;
        float y0 = snap[flat_idx(9, 7, 8)].act;
        float y1 = snap[flat_idx(9, 8, 8)].act;
        float y  = 0.5f * (y0 + y1);
        int ok = (fabsf(y) > 0.05f) && ((y > 0.0f) == (targets[p] > 0.0f));
        if (ok) correct++;
        mae += fabs((double)targets[p] - (double)y);
        if (verbose) {
            printf("  pat(%+.0f,%+.0f) -> out=%+.4f (y0=%+.4f, y1=%+.4f) | tgt=%+.1f | %s\n",
                   inputs[p][0], inputs[p][1], y, y0, y1, targets[p], ok ? "OK" : "MISS");
        }
    }

    // 2. Восстанавливаем исходный PoolA из bufBackup
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufBackup, ctx->bufA, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    EvalResult res = { correct, mae * 0.25 };
    if (verbose) {
        printf("[%s SUMMARY] Accuracy=%d/4 | Frozen_MAE=%.4f\n", label, res.correct, res.mae);
    }
    return res;
}

// Выжигание lesion_pct% активных ROLE_RELAY кластеров обратно в Centroid O(0)
static uint32_t apply_cortical_lesion(VkCtx *ctx, uint32_t lesion_pct, int focal,
                                      uint32_t seed, uint8_t *lesion_mask) {
    memset(lesion_mask, 0, GRID_N);
    if (lesion_pct == 0u) return 0u;

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkBufferCopy reg = { 0, 0, ctx->poolSz };

    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufA, ctx->bufStage, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    NeuroMetaCluster *pool = (NeuroMetaCluster *)ctx->pStage;
    LesionCand cands[GRID_N];
    uint32_t relay_cnt = 0u;

    for (uint32_t i = 0; i < GRID_N; ++i) {
        if ((pool[i].flags_role & 3u) == ROLE_RELAY) {
            uint32_t x = i & 15u, y = (i >> 4u) & 15u, z = (i >> 8u) & 15u;
            float sc;
            if (focal) {
                // Очаговый инсульт: вырезаем 3D-кратер прямо в ядре рабочей коры (7.0, 7.5, 8.0)
                float dx = (float)x - 7.0f, dy = (float)y - 7.5f, dz = (float)z - 8.0f;
                sc = dx * dx + dy * dy + dz * dz;
            } else {
                // Диффузное поражение: равномерно по всей коре
                sc = (float)hash32_u(i ^ (seed * 0x85EBCA6Bu));
            }
            cands[relay_cnt].idx = i;
            cands[relay_cnt].score = sc;
            relay_cnt++;
        }
    }

    qsort(cands, relay_cnt, sizeof(LesionCand), cmp_cand);
    uint32_t to_kill = (relay_cnt * lesion_pct + 50u) / 100u;
    if (to_kill > relay_cnt) to_kill = relay_cnt;

    uint32_t crater_layers[16] = {0};
    for (uint32_t k = 0; k < to_kill; ++k) {
        uint32_t id = cands[k].idx;
        uint32_t saved_seed = pool[id].seed_hash ^ 0xA5A55A5Au;
        memset(&pool[id], 0, sizeof(NeuroMetaCluster));
        pool[id].axon_dst0 = 0xFFFFFFFFu;
        pool[id].axon_dst1 = 0xFFFFFFFFu;
        pool[id].seed_hash = saved_seed;
        lesion_mask[id] = 1u;
        crater_layers[id & 15u]++;
    }

    ctx->st->active_count -= to_kill;
    ctx->st->total_pruned += to_kill;

    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufStage, ctx->bufA, 1, &reg);
    vkCmdFillBuffer(ctx->cmd, ctx->bufB, 0, ctx->poolSz, 0);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    printf("[LESION] Mode=%s | Ablated=%u/%u relays (%.1f%%) -> Centroid O(0) | Crater X5..X8=[%u,%u,%u,%u] | ActiveNow=%u\n",
           focal ? "FOCAL_STROKE" : "DIFFUSE",
           to_kill, relay_cnt, relay_cnt ? (100.0 * to_kill / relay_cnt) : 0.0,
           crater_layers[5], crater_layers[6], crater_layers[7], crater_layers[8],
           ctx->st->active_count);
    return to_kill;
}

static StageReport run_stage(VkCtx *ctx, const char *stage_name, uint32_t start_global_step,
                             uint32_t stage_steps, int invert_task,
                             float lr_hi, float lr_mid, float lr_lo, float grow_frac,
                             float g_open, float p_lo, float p_hi,
                             int probe_every, int verbose_csv) {
    StageReport rep = { .first_4of4_step = -1, .first_4of4_ms = -1.0, .total_gpu_ms = 0.0, .end_step = start_global_step };
    if (stage_steps == 0u) return rep;

    const uint32_t BATCH = 64;
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkMemoryBarrier fillBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };

    for (uint32_t local_base = 0; local_base < stage_steps; local_base += BATCH) {
        uint32_t run = (local_base + BATCH <= stage_steps) ? BATCH : (stage_steps - local_base);
        VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
        vkCmdResetQueryPool(ctx->cmd, ctx->qpool, 0, 2);

        vkCmdFillBuffer(ctx->cmd, ctx->bufStats, 16, 16, 0);
        vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
        vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ctx->qpool, 0);

        for (uint32_t k = 0; k < run; ++k) {
            uint32_t local_step = local_base + k;
            uint32_t gstep = start_global_step + local_step;
            uint32_t pat = (gstep / 16u) & 3u;
            float in0 = (pat & 1u) ? 1.0f : -1.0f;
            float in1 = (pat & 2u) ? 1.0f : -1.0f;
            float tgt = ((in0 * in1 > 0.0f) ? -0.8f : 0.8f) * (invert_task ? -1.0f : 1.0f);

            float prog = (float)local_step / (float)(stage_steps > 1u ? stage_steps - 1u : 1u);
            float lr_now = (prog < grow_frac)
                ? (lr_hi - (lr_hi - lr_mid) * (prog / grow_frac))
                : (lr_mid - (lr_mid - lr_lo) * ((prog - grow_frac) / (1.0f - grow_frac)));
            float g_thr = (prog < grow_frac) ? g_open : 1.50f;
            float p_thr = (prog < grow_frac)
                ? p_lo
                : (p_lo + (p_hi - p_lo) * ((prog - grow_frac) / (1.0f - grow_frac)));

            NeuroPush pc = {
                .in0 = in0, .in1 = in1, .target_out = tgt,
                .lr = lr_now, .growth_thresh = g_thr, .prune_thresh = p_thr,
                .step_idx = gstep, .max_clusters = ctx->max_clusters
            };

            if (k == run - 1u) {
                vkCmdFillBuffer(ctx->cmd, ctx->bufStats, 24, 8, 0);
                vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
            }

            vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipes[0]);
            vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pl, 0, 1, &ctx->dsets[0], 0, NULL);
            vkCmdPushConstants(ctx->cmd, ctx->pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &pc);
            vkCmdDispatch(ctx->cmd, 4, 4, 4);
            vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);

            vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipes[1]);
            vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pl, 0, 1, &ctx->dsets[1], 0, NULL);
            vkCmdPushConstants(ctx->cmd, ctx->pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &pc);
            vkCmdDispatch(ctx->cmd, 4, 4, 4);
            vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);
        }

        vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, ctx->qpool, 1);
        VK_CHECK(vkEndCommandBuffer(ctx->cmd));
        VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(ctx->queue));

        uint64_t ts[2] = {0, 0};
        VK_CHECK(vkGetQueryPoolResults(ctx->dev, ctx->qpool, 0, 2, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double batch_ms = (double)(ts[1] - ts[0]) * ctx->tsPeriodNs * 1e-6;
        double ms_step  = batch_ms / (double)run;
        rep.total_gpu_ms += batch_ms;

        double avg_err = ctx->st->err_samples ? ((double)ctx->st->err_accum_q16 / 65536.0 / (double)ctx->st->err_samples) : 0.0;
        double o0_pct  = 100.0 * (1.0 - (double)ctx->st->active_count / (double)GRID_N);
        uint32_t done_local = local_base + run;

        if (verbose_csv) {
            printf("%s,%u,%u,%.2f,%u,%u,%u,%.4f,%u,%.4f,%u\n",
                   stage_name, start_global_step + done_local, ctx->st->active_count, o0_pct,
                   ctx->st->total_born, ctx->st->total_pruned, ctx->st->synapse_count,
                   avg_err, ctx->st->ballot_skipped, ms_step, ctx->st->nan_count);
        }

        // Неразрушающий Frozen-зонд скорости восстановления до 4/4
        if (probe_every > 0 && (done_local % (uint32_t)probe_every == 0u)) {
            EvalResult pr = eval_frozen(ctx, invert_task, 0, stage_name);
            if (pr.correct == 4 && rep.first_4of4_step < 0) {
                rep.first_4of4_step = (int)done_local;
                rep.first_4of4_ms   = rep.total_gpu_ms;
                printf("[PROBE %s] FIRST 4/4 HIT at +%u steps (%.2f GPU ms) | Frozen_MAE=%.4f | Active=%u\n",
                       stage_name, done_local, rep.total_gpu_ms, pr.mae, ctx->st->active_count);
            }
        }
    }

    rep.end_step = start_global_step + stage_steps;
    return rep;
}

static void audit_topology(VkCtx *ctx, const char *tag, const uint8_t *lesion_mask, uint32_t lesion_killed) {
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkBufferCopy reg = { 0, 0, ctx->poolSz };

    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufA, ctx->bufStage, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    NeuroMetaCluster *out = (NeuroMetaCluster *)ctx->pStage;
    uint32_t cnt_act = 0, cnt_axons = 0, cnt_bad = 0;
    uint32_t layer_cnt[16] = {0}, axons_to_in = 0, axons_internal = 0, crater_refilled = 0;

    for (uint32_t i = 0; i < GRID_N; ++i) {
        if (isnan(out[i].act) || isinf(out[i].act) || isnan(out[i].energy)) cnt_bad++;
        if ((out[i].flags_role & 3u) != 0u) {
            cnt_act++;
            layer_cnt[i & 15u]++;
            if (lesion_mask && lesion_mask[i]) crater_refilled++;
            uint32_t dsts[2] = { out[i].axon_dst0, out[i].axon_dst1 };
            for (int d = 0; d < 2; ++d) {
                if (dsts[d] < GRID_N) {
                    cnt_axons++;
                    if ((dsts[d] & 15u) == 4u) axons_to_in++;
                    else axons_internal++;
                }
            }
        }
    }
    printf("[TOPOLOGY %s] Layers X4..X9: [%u | %u, %u, %u, %u | %u] | Axons(to_in=%u, internal=%u)",
           tag, layer_cnt[4], layer_cnt[5], layer_cnt[6], layer_cnt[7], layer_cnt[8], layer_cnt[9],
           axons_to_in, axons_internal);
    if (lesion_mask && lesion_killed > 0u) {
        printf(" | CraterRefilled=%u/%u (%.1f%%)",
               crater_refilled, lesion_killed, 100.0 * crater_refilled / lesion_killed);
    }
    printf("\n[VERIFY %s] Active=%u (stats=%u) | LongAxons=%u | NaN/Inf=%u | %s\n",
           tag, cnt_act, ctx->st->active_count, cnt_axons, cnt_bad,
           (cnt_bad == 0 && cnt_act == ctx->st->active_count) ? "100% PASS" : "MISMATCH");
}

int main(int argc, char **argv) {
    uint32_t total_steps  = 6144;
    uint32_t rec_steps    = 3072;
    uint32_t flip_steps   = 4096;
    uint32_t max_clusters = 224;
    uint32_t seed         = 1337;
    uint32_t lesion_pct   = 35;
    int      lesion_focal = 1;
    int      verify       = 0;
    int      quiet_csv    = 0;

    for (int i = 1; i < argc; ++i) {
        if      (!strcmp(argv[i], "--steps")       && i + 1 < argc) total_steps  = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--rec-steps")   && i + 1 < argc) rec_steps    = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--flip-steps")  && i + 1 < argc) flip_steps   = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--max")         && i + 1 < argc) max_clusters = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seed")        && i + 1 < argc) seed         = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--lesion-pct")  && i + 1 < argc) lesion_pct   = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--lesion-mode") && i + 1 < argc) lesion_focal = strcmp(argv[++i], "diffuse") != 0;
        else if (!strcmp(argv[i], "--verify"))    verify = 1;
        else if (!strcmp(argv[i], "--quiet-csv")) quiet_csv = 1;
    }

    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "prism-neuro-vox", .apiVersion = VK_API_VERSION_1_2 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
    VkInstance inst; VK_CHECK(vkCreateInstance(&ici, NULL, &inst));

    uint32_t devCnt = 0; vkEnumeratePhysicalDevices(inst, &devCnt, NULL);
    VkPhysicalDevice devs[8]; if (devCnt > 8) devCnt = 8;
    vkEnumeratePhysicalDevices(inst, &devCnt, devs);

    VkPhysicalDevice pd = devs[0];
    VkPhysicalDeviceProperties props;
    for (uint32_t i = 0; i < devCnt; ++i) {
        vkGetPhysicalDeviceProperties(devs[i], &props);
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) { pd = devs[i]; break; }
    }
    vkGetPhysicalDeviceProperties(pd, &props);
    printf("[PRISM-NEURO-VOX v0.8] GPU: %s (type=%d, tsPeriod=%.2f ns) | seed=%u | lesion=%u%% (%s)\n",
           props.deviceName, props.deviceType, props.limits.timestampPeriod,
           seed, lesion_pct, lesion_focal ? "focal" : "diffuse");

    uint32_t qfCnt = 0; vkGetPhysicalDeviceQueueFamilyProperties(pd, &qfCnt, NULL);
    VkQueueFamilyProperties qfp[16]; vkGetPhysicalDeviceQueueFamilyProperties(pd, &qfCnt, qfp);
    uint32_t qf = 0;
    for (uint32_t i = 0; i < qfCnt; ++i) if (qfp[i].queueFlags & VK_QUEUE_COMPUTE_BIT) { qf = i; break; }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = qf, .queueCount = 1, .pQueuePriorities = &prio };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci };
    VkDevice dev; VK_CHECK(vkCreateDevice(pd, &dci, NULL, &dev));
    VkQueue queue; vkGetDeviceQueue(dev, qf, 0, &queue);

    VkDeviceSize poolSz = sizeof(NeuroMetaCluster) * GRID_N;
    VkBuffer bufA, bufB, bufBackup, bufStats, bufStage;
    VkDeviceMemory memA, memB, memBackup, memStats, memStage;

    create_buf(dev, pd, poolSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &bufA, &memA);
    create_buf(dev, pd, poolSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &bufB, &memB);
    create_buf(dev, pd, poolSz, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &bufBackup, &memBackup);
    create_buf(dev, pd, sizeof(NeuroStats), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &bufStats, &memStats);
    create_buf(dev, pd, poolSz, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &bufStage, &memStage);

    void *pStage = NULL, *pStats = NULL;
    VK_CHECK(vkMapMemory(dev, memStage, 0, poolSz, 0, &pStage));
    VK_CHECK(vkMapMemory(dev, memStats, 0, sizeof(NeuroStats), 0, &pStats));

    uint32_t initActive = seed_initial_brain((NeuroMetaCluster *)pStage, seed);
    NeuroStats *st = (NeuroStats *)pStats;
    memset(st, 0, sizeof(NeuroStats));
    st->active_count = initActive;

    VkDescriptorSetLayoutBinding bnd[3] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayout dsl;
    VkDescriptorSetLayoutCreateInfo dslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 3, .pBindings = bnd };
    VK_CHECK(vkCreateDescriptorSetLayout(dev, &dslci, NULL, &dsl));

    VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush) };
    VkPipelineLayout pl;
    VkPipelineLayoutCreateInfo plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &dsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
    VK_CHECK(vkCreatePipelineLayout(dev, &plci, NULL, &pl));

    VkShaderModule smStep  = load_spv(dev, SHADER_DIR "/neuro_step_lds.spv");
    VkShaderModule smMorph = load_spv(dev, SHADER_DIR "/neuro_morpho.spv");
    VkComputePipelineCreateInfo cpci[2] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = smStep, .pName = "main" }, .layout = pl },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = smMorph, .pName = "main" }, .layout = pl }
    };
    VkPipeline pipes[2];
    VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 6 };
    VkDescriptorPool dp;
    VkDescriptorPoolCreateInfo dpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps };
    VK_CHECK(vkCreateDescriptorPool(dev, &dpci, NULL, &dp));

    VkDescriptorSetLayout layouts[2] = { dsl, dsl };
    VkDescriptorSet dsets[2];
    VkDescriptorSetAllocateInfo dsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp, .descriptorSetCount = 2, .pSetLayouts = layouts };
    VK_CHECK(vkAllocateDescriptorSets(dev, &dsai, dsets));

    VkDescriptorBufferInfo biA = { bufA, 0, poolSz }, biB = { bufB, 0, poolSz }, biS = { bufStats, 0, sizeof(NeuroStats) };
    VkWriteDescriptorSet wd[6] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[0], .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biA },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[0], .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biB },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[0], .dstBinding = 2, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biS },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[1], .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biB },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[1], .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biA },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[1], .dstBinding = 2, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biS }
    };
    vkUpdateDescriptorSets(dev, 6, wd, 0, NULL);

    VkCommandPool cmdPool;
    VkCommandPoolCreateInfo cpinfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = qf };
    VK_CHECK(vkCreateCommandPool(dev, &cpinfo, NULL, &cmdPool));
    VkCommandBuffer cmd;
    VkCommandBufferAllocateInfo cbai = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cmdPool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
    VK_CHECK(vkAllocateCommandBuffers(dev, &cbai, &cmd));

    VkQueryPool qpool;
    VkQueryPoolCreateInfo qpci = { .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2 };
    VK_CHECK(vkCreateQueryPool(dev, &qpci, NULL, &qpool));

    VkCtx ctx = {
        .dev = dev, .queue = queue, .cmd = cmd, .qpool = qpool,
        .pipes = { pipes[0], pipes[1] }, .pl = pl, .dsets = { dsets[0], dsets[1] },
        .bufA = bufA, .bufB = bufB, .bufBackup = bufBackup, .bufStats = bufStats, .bufStage = bufStage,
        .st = st, .pStage = pStage, .poolSz = poolSz,
        .tsPeriodNs = (double)props.limits.timestampPeriod, .max_clusters = max_clusters
    };

    // Upload initial 6-cluster Blind-Seed brain
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkBufferCopy reg = { 0, 0, poolSz };
    VK_CHECK(vkBeginCommandBuffer(cmd, &binfo));
    vkCmdCopyBuffer(cmd, bufStage, bufA, 1, &reg);
    vkCmdFillBuffer(cmd, bufB, 0, poolSz, 0);
    VK_CHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd };
    VK_CHECK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(queue));

    if (!quiet_csv) {
        printf("stage,step,active,o0_saved_pct,born,pruned,synapses,avg_err,wave64_skips,gpu_ms_step,nans\n");
    }

    // === STAGE 1: BLIND-SEED XOR DEVELOPMENT ===
    StageReport r1 = run_stage(&ctx, "1_XOR", 0u, total_steps, 0,
                               0.42f, 0.20f, 0.05f, 0.60f, 0.50f, 0.18f, 0.34f,
                               0, !quiet_csv);
    EvalResult e1 = eval_frozen(&ctx, 0, 1, "STAGE1_XOR");
    if (verify) audit_topology(&ctx, "STAGE1", NULL, 0u);

    // === CORTICAL LESION (35% ABLATION -> CENTROID O(0)) & STAGE 2 RECOVERY ===
    uint8_t lesion_mask[GRID_N];
    uint32_t killed = 0u;
    EvalResult e_lesion = e1, e2 = e1;
    StageReport r2 = { .first_4of4_step = -1, .first_4of4_ms = -1.0, .total_gpu_ms = 0.0, .end_step = r1.end_step };

    if (lesion_pct > 0u && rec_steps > 0u) {
        killed = apply_cortical_lesion(&ctx, lesion_pct, lesion_focal, seed, lesion_mask);
        e_lesion = eval_frozen(&ctx, 0, 1, "POST_LESION_XOR");

        r2 = run_stage(&ctx, "2_RECOVER", r1.end_step, rec_steps, 0,
                       0.38f, 0.18f, 0.05f, 0.55f, 0.48f, 0.18f, 0.32f,
                       256, !quiet_csv);
        e2 = eval_frozen(&ctx, 0, 1, "STAGE2_RECOVERED_XOR");
        if (verify) audit_topology(&ctx, "STAGE2", lesion_mask, killed);
    }

    // === STAGE 3: TASK INVERSION (XOR -> XNOR ON THE FLY) ===
    EvalResult e_preflip = {0, 0.0}, e3 = {0, 0.0};
    StageReport r3 = { .first_4of4_step = -1, .first_4of4_ms = -1.0, .total_gpu_ms = 0.0, .end_step = r2.end_step };

    if (flip_steps > 0u) {
        e_preflip = eval_frozen(&ctx, 1, 1, "PRE_FLIP_XNOR");
        r3 = run_stage(&ctx, "3_XNOR", r2.end_step, flip_steps, 1,
                       0.48f, 0.22f, 0.05f, 0.55f, 0.50f, 0.18f, 0.34f,
                       256, !quiet_csv);
        e3 = eval_frozen(&ctx, 1, 1, "STAGE3_FLIPPED_XNOR");
        if (verify) audit_topology(&ctx, "STAGE3", NULL, 0u);
    }

    printf("[V08 SUMMARY] seed=%u | S1_XOR=%d/4(%.3f) | PostLesion=%d/4(%.3f, -%u) | S2_Rec=%d/4(%.3f, 4/4@+%d st/%.1f ms) | PreFlip_XNOR=%d/4 | S3_XNOR=%d/4(%.3f, 4/4@+%d st/%.1f ms)\n",
           seed, e1.correct, e1.mae,
           e_lesion.correct, e_lesion.mae, killed,
           e2.correct, e2.mae, r2.first_4of4_step, r2.first_4of4_ms,
           e_preflip.correct,
           e3.correct, e3.mae, r3.first_4of4_step, r3.first_4of4_ms);

    vkDestroyQueryPool(dev, qpool, NULL);
    vkDestroyCommandPool(dev, cmdPool, NULL);
    vkDestroyDescriptorPool(dev, dp, NULL);
    vkDestroyPipeline(dev, pipes[0], NULL);
    vkDestroyPipeline(dev, pipes[1], NULL);
    vkDestroyPipelineLayout(dev, pl, NULL);
    vkDestroyDescriptorSetLayout(dev, dsl, NULL);
    vkDestroyShaderModule(dev, smStep, NULL);
    vkDestroyShaderModule(dev, smMorph, NULL);
    vkUnmapMemory(dev, memStage); vkUnmapMemory(dev, memStats);
    vkDestroyBuffer(dev, bufA, NULL); vkFreeMemory(dev, memA, NULL);
    vkDestroyBuffer(dev, bufB, NULL); vkFreeMemory(dev, memB, NULL);
    vkDestroyBuffer(dev, bufBackup, NULL); vkFreeMemory(dev, memBackup, NULL);
    vkDestroyBuffer(dev, bufStats, NULL); vkFreeMemory(dev, memStats, NULL);
    vkDestroyBuffer(dev, bufStage, NULL); vkFreeMemory(dev, memStage, NULL);
    vkDestroyDevice(dev, NULL);
    vkDestroyInstance(inst, NULL);
    return 0;
}
