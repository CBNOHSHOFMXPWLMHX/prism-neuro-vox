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

#define RENDER_W 1920u
#define RENDER_H 1080u

#define VK_CHECK(x) do { VkResult r = (x); if (r != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at line %d\n", r, __LINE__); exit(1); } } while (0)

typedef struct {
    int    correct;
    double mae;
} EvalResult;

typedef struct {
    int      first_8of8_step;
    double   first_8of8_ms;
    int      best_acc;
    double   best_mae;
    double   total_gpu_ms;
    uint32_t end_step;
    uint32_t brake_hits;
} StageReport;

typedef struct {
    uint32_t idx;
    float    score;
} LesionCand;

typedef struct {
    float    camPos[4];
    float    camRight[4]; // w = tan(fovY * 0.5)
    float    camUp[4];    // w = aspect (W/H)
    float    camFwd[4];
    uint32_t width;
    uint32_t height;
    uint32_t show_grid;
    uint32_t pad0;
} RenderPush;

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

typedef struct {
    int                   ready;
    VkDeviceSize          fbSz;
    VkBuffer              bufFb, bufFbStage;
    VkDeviceMemory        memFb, memFbStage;
    void                 *pFb;
    VkDescriptorSetLayout rdsl;
    VkPipelineLayout      rpl;
    VkShaderModule        smRend;
    VkPipeline            pipeRend;
    VkDescriptorPool      rdp;
    VkDescriptorSet       rdset;
} RenderCtx;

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

// --- Zero-Dep C11 RGB24 PNG Writer ---
static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >>  8); p[3] = (uint8_t)(v);
}

static uint32_t png_crc32_chunk(const char type[4], const uint8_t *data, size_t len) {
    static uint32_t tbl[256];
    static int init = 0;
    if (!init) {
        for (uint32_t i = 0; i < 256u; ++i) {
            uint32_t c = i;
            for (int b = 0; b < 8; ++b) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            tbl[i] = c;
        }
        init = 1;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (int i = 0; i < 4; ++i) c = tbl[(c ^ (uint8_t)type[i]) & 0xFFu] ^ (c >> 8);
    for (size_t i = 0; i < len; ++i) c = tbl[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static uint32_t adler32_raw(const uint8_t *data, size_t len) {
    uint32_t s1 = 1u, s2 = 0u;
    for (size_t i = 0; i < len; ++i) {
        s1 += data[i]; if (s1 >= 65521u) s1 -= 65521u;
        s2 += s1;      if (s2 >= 65521u) s2 -= 65521u;
    }
    return (s2 << 16) | s1;
}

static void write_png_chunk(FILE *f, const char type[4], const uint8_t *data, uint32_t len) {
    uint8_t hdr[8], crcb[4];
    put_be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    fwrite(hdr, 1, 8, f);
    if (len > 0u) fwrite(data, 1, len, f);
    put_be32(crcb, png_crc32_chunk(type, data, len));
    fwrite(crcb, 1, 4, f);
}

static int write_png_rgb24(const char *path, const uint32_t *rgba, uint32_t w, uint32_t h) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "[ERR] Cannot open %s for PNG write\n", path); return 0; }

    size_t row_bytes = 1u + (size_t)w * 3u;
    size_t raw_len   = (size_t)h * row_bytes;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw) { fclose(f); return 0; }

    for (uint32_t y = 0; y < h; ++y) {
        uint8_t *row = raw + (size_t)y * row_bytes;
        row[0] = 0u;
        const uint32_t *src = rgba + (size_t)y * w;
        for (uint32_t x = 0; x < w; ++x) {
            uint32_t p = src[x];
            row[1u + x * 3u + 0u] = (uint8_t)(p & 0xFFu);
            row[1u + x * 3u + 1u] = (uint8_t)((p >> 8) & 0xFFu);
            row[1u + x * 3u + 2u] = (uint8_t)((p >> 16) & 0xFFu);
        }
    }

    size_t nblocks  = (raw_len + 65534u) / 65535u;
    size_t idat_len = 2u + raw_len + nblocks * 5u + 4u;
    uint8_t *idat = (uint8_t *)malloc(idat_len);
    if (!idat) { free(raw); fclose(f); return 0; }

    size_t p = 0u, off = 0u;
    idat[p++] = 0x78u;
    idat[p++] = 0x01u;
    while (off < raw_len) {
        size_t blk = raw_len - off;
        if (blk > 65535u) blk = 65535u;
        uint16_t blen = (uint16_t)blk;
        uint16_t nlen = (uint16_t)(~blen);
        idat[p++] = (off + blk == raw_len) ? 1u : 0u;
        idat[p++] = (uint8_t)(blen & 0xFFu); idat[p++] = (uint8_t)(blen >> 8);
        idat[p++] = (uint8_t)(nlen & 0xFFu); idat[p++] = (uint8_t)(nlen >> 8);
        memcpy(idat + p, raw + off, blk);
        p += blk; off += blk;
    }
    put_be32(idat + p, adler32_raw(raw, raw_len));
    p += 4u;

    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);

    uint8_t ihdr[13] = {0};
    put_be32(ihdr + 0, w);
    put_be32(ihdr + 4, h);
    ihdr[8] = 8u;
    ihdr[9] = 2u;
    write_png_chunk(f, "IHDR", ihdr, 13u);
    write_png_chunk(f, "IDAT", idat, (uint32_t)p);
    write_png_chunk(f, "IEND", NULL, 0u);

    free(idat);
    free(raw);
    fclose(f);
    return 1;
}

// --- Reusable 1080p LDS Render Context (init once -> ~10 ms/frame) ---
static void render_ctx_init(RenderCtx *r, VkCtx *ctx, VkPhysicalDevice pd) {
    memset(r, 0, sizeof(*r));
    r->fbSz = (VkDeviceSize)RENDER_W * (VkDeviceSize)RENDER_H * sizeof(uint32_t);
    create_buf(ctx->dev, pd, r->fbSz,
               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &r->bufFb, &r->memFb);
    create_buf(ctx->dev, pd, r->fbSz,
               VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &r->bufFbStage, &r->memFbStage);
    VK_CHECK(vkMapMemory(ctx->dev, r->memFbStage, 0, r->fbSz, 0, &r->pFb));

    VkDescriptorSetLayoutBinding rbnd[2] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo rdslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 2, .pBindings = rbnd };
    VK_CHECK(vkCreateDescriptorSetLayout(ctx->dev, &rdslci, NULL, &r->rdsl));

    VkPushConstantRange rpcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(RenderPush) };
    VkPipelineLayoutCreateInfo rplci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &r->rdsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &rpcr };
    VK_CHECK(vkCreatePipelineLayout(ctx->dev, &rplci, NULL, &r->rpl));

    r->smRend = load_spv(ctx->dev, SHADER_DIR "/neuro_render_lds.spv");
    VkComputePipelineCreateInfo rcpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = r->smRend, .pName = "main" },
        .layout = r->rpl
    };
    VK_CHECK(vkCreateComputePipelines(ctx->dev, VK_NULL_HANDLE, 1, &rcpci, NULL, &r->pipeRend));

    VkDescriptorPoolSize rdps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2 };
    VkDescriptorPoolCreateInfo rdpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &rdps };
    VK_CHECK(vkCreateDescriptorPool(ctx->dev, &rdpci, NULL, &r->rdp));

    VkDescriptorSetAllocateInfo rdsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = r->rdp, .descriptorSetCount = 1, .pSetLayouts = &r->rdsl };
    VK_CHECK(vkAllocateDescriptorSets(ctx->dev, &rdsai, &r->rdset));

    VkDescriptorBufferInfo rbiPool = { ctx->bufA, 0, ctx->poolSz };
    VkDescriptorBufferInfo rbiFb   = { r->bufFb, 0, r->fbSz };
    VkWriteDescriptorSet rwd[2] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = r->rdset, .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &rbiPool },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = r->rdset, .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &rbiFb }
    };
    vkUpdateDescriptorSets(ctx->dev, 2, rwd, 0, NULL);
    r->ready = 1;
}

static void render_ctx_destroy(RenderCtx *r, VkDevice dev) {
    if (!r->ready) return;
    vkUnmapMemory(dev, r->memFbStage);
    vkDestroyDescriptorPool(dev, r->rdp, NULL);
    vkDestroyPipeline(dev, r->pipeRend, NULL);
    vkDestroyPipelineLayout(dev, r->rpl, NULL);
    vkDestroyDescriptorSetLayout(dev, r->rdsl, NULL);
    vkDestroyShaderModule(dev, r->smRend, NULL);
    vkDestroyBuffer(dev, r->bufFb, NULL);      vkFreeMemory(dev, r->memFb, NULL);
    vkDestroyBuffer(dev, r->bufFbStage, NULL); vkFreeMemory(dev, r->memFbStage, NULL);
    r->ready = 0;
}

static double render_frame_1080p(RenderCtx *r, VkCtx *ctx, const char *png_path,
                                 float yaw_deg, float pitch_deg, float cam_dist, int log_line) {
    const float deg2rad = 3.14159265f / 180.0f;
    float yr = yaw_deg * deg2rad, pr = pitch_deg * deg2rad;
    float tgt[3] = { 6.9f, 7.6f, 7.9f };
    float eye[3] = {
        tgt[0] + sinf(yr) * cosf(pr) * cam_dist,
        tgt[1] + sinf(pr) * cam_dist,
        tgt[2] + cosf(yr) * cosf(pr) * cam_dist
    };
    float fwd[3] = { tgt[0] - eye[0], tgt[1] - eye[1], tgt[2] - eye[2] };
    float fl = sqrtf(fwd[0]*fwd[0] + fwd[1]*fwd[1] + fwd[2]*fwd[2]);
    fwd[0] /= fl; fwd[1] /= fl; fwd[2] /= fl;

    float rgt[3] = { -fwd[2], 0.0f, fwd[0] };
    float rl = sqrtf(rgt[0]*rgt[0] + rgt[2]*rgt[2]);
    if (rl < 1e-6f) { rgt[0] = 1.0f; rgt[2] = 0.0f; rl = 1.0f; }
    rgt[0] /= rl; rgt[2] /= rl;

    float up[3] = {
        rgt[1]*fwd[2] - rgt[2]*fwd[1],
        rgt[2]*fwd[0] - rgt[0]*fwd[2],
        rgt[0]*fwd[1] - rgt[1]*fwd[0]
    };

    RenderPush rpc = {
        .camPos    = { eye[0], eye[1], eye[2], 0.0f },
        .camRight  = { rgt[0], rgt[1], rgt[2], tanf(21.0f * deg2rad) },
        .camUp     = { up[0],  up[1],  up[2],  (float)RENDER_W / (float)RENDER_H },
        .camFwd    = { fwd[0], fwd[1], fwd[2], 0.0f },
        .width     = RENDER_W,
        .height    = RENDER_H,
        .show_grid = 1u,
        .pad0      = 0u
    };

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkMemoryBarrier fbBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT };
    VkBufferCopy fbReg = { 0, 0, r->fbSz };

    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdResetQueryPool(ctx->cmd, ctx->qpool, 0, 2);
    vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ctx->qpool, 0);

    vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, r->pipeRend);
    vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, r->rpl, 0, 1, &r->rdset, 0, NULL);
    vkCmdPushConstants(ctx->cmd, r->rpl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(RenderPush), &rpc);
    vkCmdDispatch(ctx->cmd, (RENDER_W + 7u) / 8u, (RENDER_H + 7u) / 8u, 1u);

    vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, ctx->qpool, 1);
    vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &fbBar, 0, NULL, 0, NULL);
    vkCmdCopyBuffer(ctx->cmd, r->bufFb, r->bufFbStage, 1, &fbReg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));

    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    uint64_t ts[2] = {0, 0};
    VK_CHECK(vkGetQueryPoolResults(ctx->dev, ctx->qpool, 0, 2, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
    double gpu_ms = (double)(ts[1] - ts[0]) * ctx->tsPeriodNs * 1e-6;

    int ok = write_png_rgb24(png_path, (const uint32_t *)r->pFb, RENDER_W, RENDER_H);
    if (log_line) {
        printf("[RENDER 1080P] %s -> %s (%ux%u, yaw=%.1f, pitch=%.1f) | GPU=%.2f ms | Active=%u\n",
               ok ? "SAVED" : "FAIL", png_path, RENDER_W, RENDER_H, yaw_deg, pitch_deg, gpu_ms, ctx->st->active_count);
    }
    return gpu_ms;
}

// --- 100% Blind-Seed Parity-3 Init (6 inputs + 4 outputs, 0 relays, 0 axons) ---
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
    return active;
}

static EvalResult eval_frozen_parity3(VkCtx *ctx, int verbose, const char *label) {
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkBufferCopy reg = { 0, 0, ctx->poolSz };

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
            .lr = 0.0f, .growth_thresh = 2.5f, .prune_thresh = 0.0f,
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
                // Очаговый 3D-кратер прямо сквозь ядро Parity-3 коры (6.5, 7.5, 7.5)
                float dx = (float)x - 6.5f, dy = (float)y - 7.5f, dz = (float)z - 7.5f;
                sc = dx * dx + dy * dy + dz * dz;
            } else {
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

static StageReport run_parity3_stage(VkCtx *ctx, const char *stage_name, uint32_t start_gstep,
                                     uint32_t stage_steps, uint32_t probe_every,
                                     int early_stop_on_8, int verbose_csv) {
    StageReport rep = {
        .first_8of8_step = -1, .first_8of8_ms = -1.0,
        .best_acc = 0, .best_mae = 999.0,
        .total_gpu_ms = 0.0, .end_step = start_gstep, .brake_hits = 0u
    };
    if (stage_steps == 0u) return rep;

    const uint32_t PAT_ORDER[8] = { 0u, 7u, 3u, 4u, 5u, 2u, 6u, 1u };
    const uint32_t BATCH = 128;
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkMemoryBarrier fillBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };

    double best_p2_err = 999.0;
    float  cur_p_thr   = 0.16f;
    int    consolidated = 0;

    for (uint32_t local_base = 0; local_base < stage_steps; local_base += BATCH) {
        uint32_t run = (local_base + BATCH <= stage_steps) ? BATCH : (stage_steps - local_base);
        VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
        vkCmdResetQueryPool(ctx->cmd, ctx->qpool, 0, 2);

        vkCmdFillBuffer(ctx->cmd, ctx->bufStats, 16, 16, 0);
        vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
        vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ctx->qpool, 0);

        for (uint32_t k = 0; k < run; ++k) {
            uint32_t lstep = local_base + k;
            uint32_t gstep = start_gstep + lstep;
            uint32_t pat   = PAT_ORDER[(gstep / 16u) & 7u];
            float in0 = (pat & 1u) ? 1.0f : -1.0f;
            float in1 = (pat & 2u) ? 1.0f : -1.0f;
            float in2 = (pat & 4u) ? 1.0f : -1.0f;
            float tgt = (in0 * in1 * in2 > 0.0f) ? 0.8f : -0.8f;

            float prog = (float)lstep / (float)(stage_steps > 1u ? stage_steps - 1u : 1u);
            float lr_now, g_thr;
            if (consolidated == 2) {
                lr_now = 0.0f;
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
                .step_idx = gstep, .max_clusters = ctx->max_clusters, .pad0 = 0u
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
        rep.end_step = start_gstep + done_local;

        float done_prog = (float)done_local / (float)stage_steps;
        if (!consolidated && done_prog >= 0.65f) {
            if (avg_err < best_p2_err) best_p2_err = avg_err;
            float target_p = 0.16f + 0.12f * ((done_prog - 0.65f) / 0.35f);
            if (avg_err > best_p2_err + 0.07) {
                cur_p_thr = fmaxf(0.14f, cur_p_thr - 0.015f);
                rep.brake_hits++;
            } else if (cur_p_thr < target_p) {
                cur_p_thr = fminf(target_p, cur_p_thr + 0.008f);
            }
        }

        if (verbose_csv) {
            printf("%s,%u,%u,%.2f,%u,%u,%u,%.4f,%.3f,%u,%.4f,%u\n",
                   stage_name, rep.end_step, ctx->st->active_count, o0_pct,
                   ctx->st->total_born, ctx->st->total_pruned, ctx->st->synapse_count,
                   avg_err, cur_p_thr, ctx->st->ballot_skipped, ms_step, ctx->st->nan_count);
        }

        if (probe_every > 0u && (done_local % probe_every == 0u)) {
            EvalResult pr = eval_frozen_parity3(ctx, 0, stage_name);
            if (pr.correct > rep.best_acc || (pr.correct == rep.best_acc && pr.mae < rep.best_mae)) {
                rep.best_acc = pr.correct;
                rep.best_mae = pr.mae;
            }
            if (pr.correct == 8) {
                if (rep.first_8of8_step < 0) {
                    rep.first_8of8_step = (int)done_local;
                    rep.first_8of8_ms   = rep.total_gpu_ms;
                    printf("[PROBE %s] FIRST 8/8 HIT at +%u steps (%.2f GPU ms) | Frozen_MAE=%.4f | Active=%u | MYELINATED\n",
                           stage_name, done_local, rep.total_gpu_ms, pr.mae, ctx->st->active_count);
                }
                cur_p_thr    = 0.0f;
                consolidated = 2;
                if (early_stop_on_8) break;
            }
        }
    }
    return rep;
}

static void audit_topology(VkCtx *ctx, const char *tag, const uint8_t *lesion_mask,
                           uint32_t lesion_killed, uint32_t brake_hits) {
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
    uint32_t layer_cnt[16] = {0}, axons_to_in = 0, axons_internal = 0;
    uint32_t bias_hist[4] = {0}, crater_refilled = 0;

    for (uint32_t i = 0; i < GRID_N; ++i) {
        if (isnan(out[i].act) || isinf(out[i].act) || isnan(out[i].energy)) cnt_bad++;
        uint32_t role = out[i].flags_role & 3u;
        if (role != 0u) {
            cnt_act++;
            layer_cnt[i & 15u]++;
            if (lesion_mask && lesion_mask[i]) crater_refilled++;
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
    printf("[TOPOLOGY %s] Layers X4..X9: [%u | %u, %u, %u, %u | %u] | Axons(to_in=%u, internal=%u) | RelayBias(0:%u, +0.85:%u, -0.85:%u, Octant-1.85:%u)",
           tag, layer_cnt[4], layer_cnt[5], layer_cnt[6], layer_cnt[7], layer_cnt[8], layer_cnt[9],
           axons_to_in, axons_internal, bias_hist[0], bias_hist[1], bias_hist[2], bias_hist[3]);
    if (lesion_mask && lesion_killed > 0u) {
        printf(" | CraterRefilled=%u/%u (%.1f%%)",
               crater_refilled, lesion_killed, 100.0 * crater_refilled / lesion_killed);
    }
    printf("\n[VERIFY %s] Active=%u (stats=%u) | LongAxons=%u | BrakeHits=%u | NaN/Inf=%u | %s\n",
           tag, cnt_act, ctx->st->active_count, cnt_axons, brake_hits, cnt_bad,
           (cnt_bad == 0 && cnt_act == ctx->st->active_count) ? "100% PASS" : "MISMATCH");
}

int main(int argc, char **argv) {
    uint32_t total_steps   = 16384;
    uint32_t rec_steps     = 12288;
    uint32_t max_clusters  = 300;
    uint32_t seed          = 101;
    uint32_t probe_every   = 512;
    uint32_t lesion_pct    = 35;
    int      lesion_focal  = 1;
    uint32_t turntable_n   = 0;
    int      verify        = 0;
    int      quiet_csv     = 0;
    const char *render_prefix = NULL;
    float cam_yaw   = -26.0f;
    float cam_pitch =  22.0f;
    float cam_dist  =  18.5f;

    for (int i = 1; i < argc; ++i) {
        if      (!strcmp(argv[i], "--steps")         && i + 1 < argc) total_steps   = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--rec-steps")     && i + 1 < argc) rec_steps     = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--max")           && i + 1 < argc) max_clusters  = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seed")          && i + 1 < argc) seed          = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--probe-every")   && i + 1 < argc) probe_every   = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--lesion-pct")    && i + 1 < argc) lesion_pct    = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--lesion-mode")   && i + 1 < argc) lesion_focal  = strcmp(argv[++i], "diffuse") != 0;
        else if (!strcmp(argv[i], "--render-prefix") && i + 1 < argc) render_prefix = argv[++i];
        else if (!strcmp(argv[i], "--turntable")     && i + 1 < argc) turntable_n   = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--cam-yaw")       && i + 1 < argc) cam_yaw       = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--cam-pitch")     && i + 1 < argc) cam_pitch     = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--cam-dist")      && i + 1 < argc) cam_dist      = (float)atof(argv[++i]);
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
    printf("[PRISM-NEURO-VOX v1.1 SURGERY] GPU: %s (type=%d, tsPeriod=%.2f ns) | seed=%u | max=%u | lesion=%u%%(%s)\n",
           props.deviceName, props.deviceType, props.limits.timestampPeriod,
           seed, max_clusters, lesion_pct, lesion_focal ? "focal" : "diffuse");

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

    RenderCtx rctx = {0};
    if (render_prefix) render_ctx_init(&rctx, &ctx, pd);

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
        printf("stage,step,active,o0_saved_pct,born,pruned,synapses,avg_err,p_thr,wave64_skips,gpu_ms_step,nans\n");
    }

    char png_path[512];

    // === STAGE 1: BLIND-SEED 3-BIT PARITY DEVELOPMENT ===
    StageReport r1 = run_parity3_stage(&ctx, "1_PARITY3", 0u, total_steps, probe_every, 1, !quiet_csv);
    EvalResult e1 = eval_frozen_parity3(&ctx, 1, "STAGE1_HEALTHY");
    if (verify) audit_topology(&ctx, "STAGE1", NULL, 0u, r1.brake_hits);
    if (rctx.ready) {
        snprintf(png_path, sizeof(png_path), "%s_1_healthy.png", render_prefix);
        render_frame_1080p(&rctx, &ctx, png_path, cam_yaw, cam_pitch, cam_dist, 1);
    }

    // === CORTICAL SURGERY (35% ABLATION -> CENTROID O(0)) & STAGE 2 REGENERATION ===
    uint8_t lesion_mask[GRID_N];
    uint32_t killed = 0u;
    EvalResult e_lesion = e1, e2 = e1;
    StageReport r2 = { .first_8of8_step = -1, .first_8of8_ms = -1.0, .best_acc = 0, .best_mae = 999.0, .total_gpu_ms = 0.0, .end_step = r1.end_step, .brake_hits = 0u };

    if (lesion_pct > 0u && rec_steps > 0u) {
        killed = apply_cortical_lesion(&ctx, lesion_pct, lesion_focal, seed, lesion_mask);
        e_lesion = eval_frozen_parity3(&ctx, 1, "POST_LESION_PARITY3");
        if (rctx.ready) {
            snprintf(png_path, sizeof(png_path), "%s_2_crater.png", render_prefix);
            render_frame_1080p(&rctx, &ctx, png_path, cam_yaw, cam_pitch, cam_dist, 1);
        }

        r2 = run_parity3_stage(&ctx, "2_RECOVER", r1.end_step, rec_steps, probe_every, 1, !quiet_csv);
        e2 = eval_frozen_parity3(&ctx, 1, "STAGE2_HEALED");
        if (verify) audit_topology(&ctx, "STAGE2", lesion_mask, killed, r2.brake_hits);
        if (rctx.ready) {
            snprintf(png_path, sizeof(png_path), "%s_3_healed.png", render_prefix);
            render_frame_1080p(&rctx, &ctx, png_path, cam_yaw, cam_pitch, cam_dist, 1);
        }
    }

    // === OPTIONAL 360-DEGREE 1080P TURNTABLE ORBIT ===
    if (rctx.ready && turntable_n > 0u) {
        double spin_ms = 0.0;
        for (uint32_t f = 0; f < turntable_n; ++f) {
            float yaw = cam_yaw + (360.0f * (float)f) / (float)turntable_n;
            snprintf(png_path, sizeof(png_path), "%s_spin_%03u.png", render_prefix, f);
            spin_ms += render_frame_1080p(&rctx, &ctx, png_path, yaw, cam_pitch, cam_dist, 0);
        }
        printf("[TURNTABLE 1080P] Rendered %u frames (%s_spin_000..%03u.png) | TotalGPU=%.2f ms (%.2f ms/frame, %.1f FPS)\n",
               turntable_n, render_prefix, turntable_n - 1u,
               spin_ms, spin_ms / (double)turntable_n, 1000.0 * (double)turntable_n / spin_ms);
    }

    printf("[V11 SUMMARY] seed=%u | S1=%d/8(%.3f, @%d st/%.1f ms) | PostStroke=%d/8(%.3f, -%u) | S2_Healed=%d/8(%.3f, 8/8@+%d st/%.1f ms) | Active=%u\n",
           seed, e1.correct, e1.mae, r1.first_8of8_step, r1.first_8of8_ms,
           e_lesion.correct, e_lesion.mae, killed,
           e2.correct, e2.mae, r2.first_8of8_step, r2.first_8of8_ms,
           ctx.st->active_count);

    render_ctx_destroy(&rctx, dev);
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
