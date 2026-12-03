#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "neuro-vox.h"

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
    VkDevice         dev;
    VkQueue          queue;
    VkCommandBuffer  cmd;
    VkQueryPool      qpool;
    VkPipeline       pipes[2];
    VkPipelineLayout pl;
    VkDescriptorSet  dsets[2];
    VkBuffer         bufA, bufB, bufBackup, bufStats, bufStage;
    NeuroStats      *st;
    void            *pStage;
    VkDeviceSize     poolSz;
    double           tsPeriodNs;
    uint32_t         max_clusters;
} VkCtx;

static uint32_t flat_idx(uint32_t x, uint32_t y, uint32_t z) { return x + (y << 4u) + (z << 8u); }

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

// 100% Blind-Seed: 6 inputs (2x3 staggered on X=4) + 4 outputs (2x2 on X=9), 0 relays, 0 axons!
static uint32_t seed_blind_parity3(NeuroMetaCluster *pool, uint32_t seed) {
    memset(pool, 0, sizeof(NeuroMetaCluster) * GRID_N);
    for (uint32_t i = 0; i < GRID_N; ++i) {
        pool[i].axon_dst0 = 0xFFFFFFFFu;
        pool[i].axon_dst1 = 0xFFFFFFFFu;
        pool[i].seed_hash = (i + 1u) * 2654435761u ^ (seed * 0x9E3779B9u);
    }
    uint32_t active = 0;
    for (uint32_t z = 7; z <= 8; ++z) {
        for (uint32_t y = 6; y <= 8; ++y) {
            uint32_t id = flat_idx(4, y, z);
            pool[id].flags_role = ROLE_INPUT;
            pool[id].energy = 1.0f;
            pool[id].morph_y = 0.80f;
            active++;
        }
    }
    for (uint32_t z = 7; z <= 8; ++z) {
        for (uint32_t y = 7; y <= 8; ++y) {
            uint32_t id = flat_idx(9, y, z);
            pool[id].flags_role = ROLE_OUTPUT;
            pool[id].energy = 1.0f;
            pool[id].w_lat_lo = ((y + z) & 1u) ? 0x16EA16EAu : 0xEA16EA16u;
            pool[id].w_lat_hi = ((y + z) & 1u) ? 0xEA1616EAu : 0x16EAEA16u;
            pool[id].w_local_packed = ((y + z) & 1u) ? 0x00006969u : 0x00009696u;
            pool[id].active_mask = 0xFFu;
            pool[id].axon_dst0 = 0xFFFFFFFFu;
            pool[id].axon_dst1 = 0xFFFFFFFFu;
            active++;
        }
    }
    // 10 / 4096 active (99.76% empty Centroid O(0) void at step 0!)
    return active;
}

// 100% неразрушающий 8-паттерновый Frozen Eval на полностью замороженных весах
static EvalResult eval_frozen_parity3(VkCtx *ctx, int verbose, const char *label) {
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkBufferCopy reg = { 0, 0, ctx->poolSz };

    // Backup PoolA -> bufBackup (0 side-effects)
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufA, ctx->bufBackup, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    int correct = 0;
    double mae = 0.0;
    if (verbose) {
        printf("[%s] Task=3-BIT PARITY (8 octants) | Weights & topology 100%% locked (Pass 1 only, 16 ticks/pat):\n", label);
    }

    for (uint32_t p = 0; p < 8u; ++p) {
        float in0 = (p & 1u) ? 1.0f : -1.0f;
        float in1 = (p & 2u) ? 1.0f : -1.0f;
        float in2 = (p & 4u) ? 1.0f : -1.0f;
        float tgt = (in0 * in1 * in2 > 0.0f) ? 0.8f : -0.8f;

        NeuroPush fpc = {
            .in0 = in0, .in1 = in1, .in2 = in2, .target_out = tgt,
            .lr = 0.0f, .growth_thresh = 2.0f, .prune_thresh = 0.0f,
            .step_idx = 0u, .max_clusters = ctx->max_clusters, .pad0 = 0u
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
        float y00 = snap[flat_idx(9, 7, 7)].act;
        float y10 = snap[flat_idx(9, 8, 7)].act;
        float y01 = snap[flat_idx(9, 7, 8)].act;
        float y11 = snap[flat_idx(9, 8, 8)].act;
        float y = 0.25f * (y00 + y10 + y01 + y11);
        int ok = (fabsf(y) > 0.05f) && ((y > 0.0f) == (tgt > 0.0f));
        if (ok) correct++;
        mae += fabs((double)tgt - (double)y);

        if (verbose) {
            printf("  pat(%+.0f,%+.0f,%+.0f) -> out=%+.4f [%+.2f %+.2f %+.2f %+.2f] | tgt=%+.1f | %s\n",
                   in0, in1, in2, y, y00, y10, y01, y11, tgt, ok ? "OK" : "MISS");
        }
    }

    // Restore PoolA <- bufBackup
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufBackup, ctx->bufA, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    EvalResult res = { correct, mae * 0.125 };
    if (verbose) {
        printf("[%s SUMMARY] Accuracy=%d/8 | Frozen_MAE=%.4f\n", label, res.correct, res.mae);
    }
    return res;
}

int main(int argc, char **argv) {
    uint32_t total_steps  = 16384; // 128 полных 8-паттерновых эпох (~1.6 сек на Topaz XT)
    uint32_t max_clusters = 300;
    uint32_t seed         = 1337;
    uint32_t probe_every  = 1024;
    int      verify       = 0;
    int      quiet_csv    = 0;

    for (int i = 1; i < argc; ++i) {
        if      (!strcmp(argv[i], "--steps")       && i + 1 < argc) total_steps  = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--max")         && i + 1 < argc) max_clusters = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seed")        && i + 1 < argc) seed         = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--probe-every") && i + 1 < argc) probe_every  = (uint32_t)atoi(argv[++i]);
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
    printf("[PRISM-NEURO-VOX v0.9 PARITY-3] GPU: %s (type=%d, tsPeriod=%.2f ns) | seed=%u | max=%u\n",
           props.deviceName, props.deviceType, props.limits.timestampPeriod, seed, max_clusters);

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

    uint32_t initActive = seed_blind_parity3((NeuroMetaCluster *)pStage, seed);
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
        printf("step,active,o0_saved_pct,born,pruned,synapses,avg_err,p_thr,wave64_skips,gpu_ms_step,nans\n");
    }

    // Анти-алиасинговый порядок 8 октантов: чётность строго чередуется (-,+,-,+,-,+,-,+)
    const uint32_t PAT_ORDER[8] = { 0u, 7u, 3u, 4u, 5u, 2u, 6u, 1u };
    const uint32_t BATCH = 128; // Ровно 1 полная 8-паттерновая эпоха (8 x 16 тиков)
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkMemoryBarrier fillBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };

    double total_gpu_ms = 0.0;
    double best_p2_err  = 999.0;
    float  cur_p_thr    = 0.16f;
    int    first_8of8_step = -1;
    double first_8of8_ms   = -1.0;
    int    best_probe_acc  = 0;
    double best_probe_mae  = 999.0;
    uint32_t brake_hits    = 0u;
    int      consolidated  = 0;

    for (uint32_t base = 0; base < total_steps; base += BATCH) {
        uint32_t run = (base + BATCH <= total_steps) ? BATCH : (total_steps - base);
        VK_CHECK(vkResetCommandBuffer(cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(cmd, &binfo));
        vkCmdResetQueryPool(cmd, qpool, 0, 2);

        vkCmdFillBuffer(cmd, bufStats, 16, 16, 0);
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, qpool, 0);

        for (uint32_t k = 0; k < run; ++k) {
            uint32_t step = base + k;
            uint32_t pat  = PAT_ORDER[(step / 16u) & 7u];
            float in0 = (pat & 1u) ? 1.0f : -1.0f;
            float in1 = (pat & 2u) ? 1.0f : -1.0f;
            float in2 = (pat & 4u) ? 1.0f : -1.0f;
            float tgt = (in0 * in1 * in2 > 0.0f) ? 0.8f : -0.8f;

            float prog = (float)step / (float)(total_steps > 1u ? total_steps - 1u : 1u);
            float lr_now, g_thr;
            if (consolidated == 2) {
                // Полная миелинизация (8/8 + MAE <= 0.35): абсолютная заморозка
                lr_now = 0.0f;
                g_thr  = 2.50f;
            } else if (consolidated == 1) {
                // 8/8 поймано: топология и релеи заморожены (g_thr=2.5, p_thr=0), мягко полируем только выходы
                lr_now = 0.05f;
                g_thr  = 2.50f;
            } else {
                lr_now = (prog < 0.65f)
                    ? (0.44f - 0.22f * (prog / 0.65f))
                    : (0.22f - 0.17f * ((prog - 0.65f) / 0.35f));
                g_thr = (prog < 0.65f) ? 0.48f : 1.50f;
            }

            NeuroPush pc = {
                .in0 = in0, .in1 = in1, .in2 = in2, .target_out = tgt,
                .lr = lr_now, .growth_thresh = g_thr, .prune_thresh = cur_p_thr,
                .step_idx = step, .max_clusters = max_clusters, .pad0 = 0u
            };

            if (k == run - 1u) {
                vkCmdFillBuffer(cmd, bufStats, 24, 8, 0);
                vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
            }

            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[0]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &dsets[0], 0, NULL);
            vkCmdPushConstants(cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &pc);
            vkCmdDispatch(cmd, 4, 4, 4);
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);

            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[1]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &dsets[1], 0, NULL);
            vkCmdPushConstants(cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &pc);
            vkCmdDispatch(cmd, 4, 4, 4);
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);
        }

        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, qpool, 1);
        VK_CHECK(vkEndCommandBuffer(cmd));
        VK_CHECK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(queue));

        uint64_t ts[2] = {0, 0};
        VK_CHECK(vkGetQueryPoolResults(dev, qpool, 0, 2, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double batch_ms = (double)(ts[1] - ts[0]) * ctx.tsPeriodNs * 1e-6;
        double ms_step  = batch_ms / (double)run;
        total_gpu_ms += batch_ms;

        double avg_err = st->err_samples ? ((double)st->err_accum_q16 / 65536.0 / (double)st->err_samples) : 0.0;
        double o0_pct  = 100.0 * (1.0 - (double)st->active_count / (double)GRID_N);
        uint32_t done  = base + run;

        // Error-Gated Pruning Brake в Фазе 2: не даём прунингу перерезать несущий октант!
        float done_prog = (float)done / (float)total_steps;
        if (!consolidated && done_prog >= 0.65f) {
            if (avg_err < best_p2_err) best_p2_err = avg_err;
            float target_p = 0.16f + 0.12f * ((done_prog - 0.65f) / 0.35f);
            if (avg_err > best_p2_err + 0.07) {
                cur_p_thr = fmaxf(0.14f, cur_p_thr - 0.015f);
                brake_hits++;
            } else if (cur_p_thr < target_p) {
                cur_p_thr = fminf(target_p, cur_p_thr + 0.008f);
            }
        }

        if (!quiet_csv) {
            printf("%u,%u,%.2f,%u,%u,%u,%.4f,%.3f,%u,%.4f,%u\n",
                   done, st->active_count, o0_pct, st->total_born, st->total_pruned,
                   st->synapse_count, avg_err, cur_p_thr, st->ballot_skipped, ms_step, st->nan_count);
        }

        if (probe_every > 0u && (done % probe_every == 0u)) {
            EvalResult pr = eval_frozen_parity3(&ctx, 0, "PROBE");
            if (pr.correct > best_probe_acc || (pr.correct == best_probe_acc && pr.mae < best_probe_mae)) {
                best_probe_acc = pr.correct;
                best_probe_mae = pr.mae;
            }
            if (pr.correct == 8) {
                if (first_8of8_step < 0) {
                    first_8of8_step = (int)done;
                    first_8of8_ms   = total_gpu_ms;
                    printf("[PROBE PARITY3] FIRST 8/8 HIT at step %u (%.2f GPU ms) | Frozen_MAE=%.4f | Active=%u | MYELINATED\n",
                           done, total_gpu_ms, pr.mae, st->active_count);
                }
                cur_p_thr    = 0.0f;
                consolidated = (pr.mae <= 0.35) ? 2 : 1;
            }
        }
    }

    EvalResult fin = eval_frozen_parity3(&ctx, 1, "FINAL_PARITY3");

    if (verify) {
        VK_CHECK(vkResetCommandBuffer(cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(cmd, &binfo));
        vkCmdCopyBuffer(cmd, bufA, bufStage, 1, &reg);
        VK_CHECK(vkEndCommandBuffer(cmd));
        VK_CHECK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(queue));

        NeuroMetaCluster *out = (NeuroMetaCluster *)pStage;
        uint32_t cnt_act = 0, cnt_axons = 0, cnt_bad = 0;
        uint32_t layer_cnt[16] = {0}, axons_to_in = 0, axons_internal = 0;
        uint32_t bias_hist[4] = {0};

        for (uint32_t i = 0; i < GRID_N; ++i) {
            if (isnan(out[i].act) || isinf(out[i].act) || isnan(out[i].energy)) cnt_bad++;
            uint32_t role = out[i].flags_role & 3u;
            if (role != 0u) {
                cnt_act++;
                layer_cnt[i & 15u]++;
                if (role == ROLE_RELAY) bias_hist[(out[i].flags_role >> 2u) & 3u]++;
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
        printf("[TOPOLOGY] Layers X4..X9: [%u | %u, %u, %u, %u | %u] | Axons(to_in=%u, internal=%u) | RelayBias(0:%u, +0.85:%u, -0.85:%u, Octant-1.85:%u)\n",
               layer_cnt[4], layer_cnt[5], layer_cnt[6], layer_cnt[7], layer_cnt[8], layer_cnt[9],
               axons_to_in, axons_internal, bias_hist[0], bias_hist[1], bias_hist[2], bias_hist[3]);
        printf("[VERIFY] Active=%u (stats=%u) | LongAxons=%u | BrakeHits=%u | NaN/Inf=%u | %s\n",
               cnt_act, st->active_count, cnt_axons, brake_hits, cnt_bad,
               (cnt_bad == 0 && cnt_act == st->active_count) ? "100% PASS" : "MISMATCH");
    }

    printf("[V09 SUMMARY] seed=%u | Final=%d/8(MAE=%.4f) | BestProbe=%d/8(%.4f) | First8/8=@%d st(%.1f ms) | Active=%u | GPU=%.1f ms\n",
           seed, fin.correct, fin.mae, best_probe_acc, best_probe_mae,
           first_8of8_step, first_8of8_ms, st->active_count, total_gpu_ms);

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
