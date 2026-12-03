#define _POSIX_C_SOURCE 200809L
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

#define RENDER_W 1920u
#define RENDER_H 1080u

#define VK_CHECK(x) do { VkResult vk_err_ = (x); if (vk_err_ != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at line %d\n", vk_err_, __LINE__); exit(1); } } while (0)

typedef struct {
    uint32_t goals;
    uint32_t collisions;
    uint32_t dyn_collisions;
    double   avg_reward;
    double   avg_sdf;
    uint32_t ep_rng[4];
} ArenaEval3D;

typedef struct {
    uint32_t idx;
    float    score;
} LesionCand;

typedef struct {
    float    camPos[4];
    float    camRight[4];
    float    camUp[4];
    float    camFwd[4];
    uint32_t width;
    uint32_t height;
    uint32_t show_grid;
    uint32_t render_mode; // 0 = Full 1080p Brain, 1 = Live Split-Screen (Arena | Spike Brain)
} RenderPush;

typedef struct {
    VkDevice         dev;
    VkQueue          queue;
    VkCommandBuffer  cmd;
    VkQueryPool      qpool;
    VkPipeline       pipeStep, pipeMorph, pipeEnv;
    VkPipelineLayout plBrain, plEnv;
    VkDescriptorSet  dsBrain[2], dsEnv;
    VkBuffer         bufA, bufB, bufBackup, bufStats, bufAgent, bufTraj, bufStage;
    NeuroStats      *st;
    AgentState      *ag;
    float           *traj;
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
    if (!f) { fprintf(stderr, "[ERR] Cannot open %s\n", path); return 0; }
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
    idat[p++] = 0x78u; idat[p++] = 0x01u;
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
    put_be32(ihdr + 0, w); put_be32(ihdr + 4, h);
    ihdr[8] = 8u; ihdr[9] = 2u;
    write_png_chunk(f, "IHDR", ihdr, 13u);
    write_png_chunk(f, "IDAT", idat, (uint32_t)p);
    write_png_chunk(f, "IEND", NULL, 0u);

    free(idat); free(raw); fclose(f);
    return 1;
}

// --- Dual-Mode 1080p GPU Render Context (4 SSBOs: PoolA, FB, Agent, Traj) ---
static void render_ctx_init(RenderCtx *r, VkCtx *ctx, VkPhysicalDevice pd, VkDeviceSize trajSz) {
    memset(r, 0, sizeof(*r));
    r->fbSz = (VkDeviceSize)RENDER_W * (VkDeviceSize)RENDER_H * sizeof(uint32_t);
    create_buf(ctx->dev, pd, r->fbSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &r->bufFb, &r->memFb);
    create_buf(ctx->dev, pd, r->fbSz, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &r->bufFbStage, &r->memFbStage);
    VK_CHECK(vkMapMemory(ctx->dev, r->memFbStage, 0, r->fbSz, 0, &r->pFb));

    VkDescriptorSetLayoutBinding rbnd[4] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo rdslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 4, .pBindings = rbnd };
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

    VkDescriptorPoolSize rdps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4 };
    VkDescriptorPoolCreateInfo rdpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &rdps };
    VK_CHECK(vkCreateDescriptorPool(ctx->dev, &rdpci, NULL, &r->rdp));

    VkDescriptorSetAllocateInfo rdsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = r->rdp, .descriptorSetCount = 1, .pSetLayouts = &r->rdsl };
    VK_CHECK(vkAllocateDescriptorSets(ctx->dev, &rdsai, &r->rdset));

    VkDescriptorBufferInfo rbiPool = { ctx->bufA, 0, ctx->poolSz };
    VkDescriptorBufferInfo rbiFb   = { r->bufFb, 0, r->fbSz };
    VkDescriptorBufferInfo rbiAg   = { ctx->bufAgent, 0, sizeof(AgentState) };
    VkDescriptorBufferInfo rbiTr   = { ctx->bufTraj, 0, trajSz };
    VkWriteDescriptorSet rwd[4] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = r->rdset, .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &rbiPool },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = r->rdset, .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &rbiFb },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = r->rdset, .dstBinding = 2, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &rbiAg },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = r->rdset, .dstBinding = 3, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &rbiTr }
    };
    vkUpdateDescriptorSets(ctx->dev, 4, rwd, 0, NULL);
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

static double dispatch_gpu_render(RenderCtx *r, VkCtx *ctx, float yaw_deg, float pitch_deg,
                                  float cam_dist, uint32_t render_mode) {
    const float deg2rad = 3.14159265f / 180.0f;
    float yr = yaw_deg * deg2rad, pr = pitch_deg * deg2rad;
    float tgt[3] = { 6.9f, 7.6f, 7.6f };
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
        .camPos      = { eye[0], eye[1], eye[2], 0.0f },
        .camRight    = { rgt[0], rgt[1], rgt[2], tanf(21.0f * deg2rad) },
        .camUp       = { up[0],  up[1],  up[2],  (float)RENDER_W / (float)RENDER_H },
        .camFwd      = { fwd[0], fwd[1], fwd[2], 0.0f },
        .width       = RENDER_W,
        .height      = RENDER_H,
        .show_grid   = 1u,
        .render_mode = render_mode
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
    return (double)(ts[1] - ts[0]) * ctx->tsPeriodNs * 1e-6;
}

static void render_brain_png(RenderCtx *r, VkCtx *ctx, const char *png_path,
                             float yaw_deg, float pitch_deg, float cam_dist) {
    double gpu_ms = dispatch_gpu_render(r, ctx, yaw_deg, pitch_deg, cam_dist, 0u);
    int ok = write_png_rgb24(png_path, (const uint32_t *)r->pFb, RENDER_W, RENDER_H);
    printf("[RENDER BRAIN 1080P] %s -> %s | GPU=%.2f ms | Active=%u\n", ok ? "SAVED" : "FAIL", png_path, gpu_ms, ctx->st->active_count);
}

// --- 3D Trajectory Forensics + 1920x1080 Triple-Panel Flight Map ---
static void plot_dot_clip(uint32_t *fb, int W, int H, int x0, int y0, int x1, int y1,
                          int cx, int cy, int rad, uint8_t r, uint8_t g, uint8_t b) {
    for (int dy = -rad; dy <= rad; ++dy) {
        int y = cy + dy;
        if (y < y0 || y >= y1 || y < 0 || y >= H) continue;
        for (int dx = -rad; dx <= rad; ++dx) {
            int x = cx + dx;
            if (x < x0 || x >= x1 || x < 0 || x >= W || dx * dx + dy * dy > rad * rad) continue;
            fb[y * W + x] = (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | 0xFF000000u;
        }
    }
}

static void plot_ring_clip(uint32_t *fb, int W, int H, int x0, int y0, int x1, int y1,
                           int cx, int cy, int r_out, int r_in, uint8_t r, uint8_t g, uint8_t b) {
    for (int dy = -r_out; dy <= r_out; ++dy) {
        int y = cy + dy;
        if (y < y0 || y >= y1 || y < 0 || y >= H) continue;
        for (int dx = -r_out; dx <= r_out; ++dx) {
            int x = cx + dx;
            int d2 = dx * dx + dy * dy;
            if (x < x0 || x >= x1 || x < 0 || x >= W || d2 > r_out * r_out || d2 < r_in * r_in) continue;
            fb[y * W + x] = (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | 0xFF000000u;
        }
    }
}

static void plot_line_clip(uint32_t *fb, int W, int H, int x0, int y0, int x1, int y1,
                           int ax, int ay, int bx, int by, int rad, uint8_t r, uint8_t g, uint8_t b) {
    int dx = abs(bx - ax), dy = abs(by - ay);
    int steps = (dx > dy ? dx : dy);
    if (steps < 1) steps = 1;
    if (steps > 400) steps = 400;
    for (int s = 0; s <= steps; ++s) {
        float t = (float)s / (float)steps;
        int lx = (int)(ax + (bx - ax) * t);
        int ly = (int)(ay + (by - ay) * t);
        plot_dot_clip(fb, W, H, x0, y0, x1, y1, lx, ly, rad, r, g, b);
    }
}

static void proj_3d_iso(float x, float y, float z, int *sx, int *sy) {
    const float yaw = 0.62f, pitch = 0.44f;
    float cy = cosf(yaw), sy_a = sinf(yaw);
    float cp = cosf(pitch), sp = sinf(pitch);
    float rx =  x * cy - y * sy_a;
    float ry =  x * sy_a + y * cy;
    float rz =  z;
    float vy =  ry * cp - rz * sp;
    float vz =  ry * sp + rz * cp;
    float dist = 28.0f + vy;
    float scale = 590.0f / (dist > 4.0f ? dist : 4.0f);
    *sx = 1500 + (int)(rx * scale);
    *sy =  315 - (int)(vz * scale);
}

// Returns best episode index (highest goals - collision penalty) for exact Split-Screen video replay!
static uint32_t analyze_trajectories_3d(const char *tag, const float *traj, uint32_t count) {
    printf("[%s 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):\n", tag);
    uint32_t best_ep = 0u;
    int best_score = -999999;

    for (uint32_t ep = 0; ep < 4u; ++ep) {
        uint32_t pts = 0, goals = 0, cols_stat = 0, cols_dyn = 0, slalom_pts = 0;
        float path3d = 0.0f, turn_rad = 0.0f;
        float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f, minz = 1e9f, maxz = -1e9f;
        float px0 = 0.0f, py0 = 0.0f, pz0 = 0.0f, vx0 = 0.0f, vy0 = 0.0f, vz0 = 0.0f;
        int has_prev = 0, has_dir = 0;

        for (uint32_t i = 0; i < count; ++i) {
            uint32_t code = (uint32_t)(traj[i * 4u + 3u] + 0.5f);
            if ((code & 3u) != ep) continue;
            uint32_t ev = code & 48u;
            float wx = traj[i * 4u + 0u], wy = traj[i * 4u + 1u], wz = traj[i * 4u + 2u];
            if (wx < minx) minx = wx;
            if (wx > maxx) maxx = wx;
            if (wy < miny) miny = wy;
            if (wy > maxy) maxy = wy;
            if (wz < minz) minz = wz;
            if (wz > maxz) maxz = wz;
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
        float z_span = (pts > 0) ? (maxz - minz) : 0.0f;
        float vol3d  = (pts > 0) ? ((maxx - minx) * (maxy - miny) * z_span) : 0.0f;
        int score = (int)goals * 60 - (int)cols * 3 + (int)(z_span * 4.0f);
        if (score > best_score) { best_score = score; best_ep = ep; }

        const char *verdict = "3D_DRIFTER";
        if      (goals >= 3 && cols <= 10 && z_span >= 3.5f) verdict = "3D_ACE_PILOT";
        else if (goals >= 2 && cols <= 14 && z_span >= 2.5f) verdict = "3D_SLALOM";
        else if (goals >= 1 && cols <= 15)                   verdict = "3D_NAVIGATOR";
        else if (z_span < 1.2f)                              verdict = "2D_FLAT_FLYER";
        else if (vol3d < 120.0f && turn_rad > 14.0f)         verdict = "SPIN_TRAP";
        else if (cols >= 18)                                 verdict = "WALL_GRINDER";
        else if (vol3d > 600.0f && cols <= 8)                verdict = "3D_EXPLORER";

        printf("  ep%u: Goals=%2u | Cols=%2u(S:%2u,D:%2u) | Path3D=%5.1f | ZSpan=%4.1f | Vol3D=%6.0f | Slalom=%2u | -> %s\n",
               ep, goals, cols, cols_stat, cols_dyn, path3d, z_span, vol3d, slalom_pts, verdict);
    }
    return best_ep;
}

static void render_arena_3d_png(const char *path, const float *traj, uint32_t count) {
    const int W = 1920, H = 1080;
    const float goals3d[10][3] = {
        { 7.2f,  7.2f,  3.5f}, {-7.2f, -7.2f, -3.5f}, {-7.2f,  7.2f, -3.2f}, { 7.2f, -7.2f,  3.2f},
        { 0.0f,  7.4f,  3.6f}, { 0.0f, -7.4f, -3.6f}, { 7.5f,  0.0f, -3.0f}, {-7.5f,  0.0f,  3.0f},
        { 4.0f, -3.8f,  3.8f}, {-4.0f,  3.8f, -3.8f}
    };
    const float vpil[3][3] = { {0.0f, 0.0f, 1.55f}, {-5.0f, -4.4f, 1.40f}, {5.0f, 4.4f, 1.40f} };

    uint32_t *fb = (uint32_t *)malloc((size_t)W * (size_t)H * sizeof(uint32_t));
    if (!fb) return;

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float r = 0.028f, g = 0.042f, b = 0.082f;
            if (x < 1080) {
                float wx = ((float)x / 1079.0f * 2.0f - 1.0f) * 10.8f;
                float wy = ((float)(1079 - y) / 1079.0f * 2.0f - 1.0f) * 10.8f;
                float d = fminf(10.0f - fabsf(wx), 10.0f - fabsf(wy));
                for (int i = 0; i < 3; ++i) {
                    float dx = wx - vpil[i][0], dy = wy - vpil[i][1];
                    d = fminf(d, sqrtf(dx * dx + dy * dy) - vpil[i][2]);
                }
                float b1x = fmaxf(-7.0f, fminf(1.2f, wx));
                float db1 = sqrtf((wx - b1x)*(wx - b1x) + (wy - 4.4f)*(wy - 4.4f)) - 1.25f;
                float b2x = fmaxf(-1.2f, fminf(7.0f, wx));
                float db2 = sqrtf((wx - b2x)*(wx - b2x) + (wy + 4.4f)*(wy + 4.4f)) - 1.25f;
                float db = fminf(db1, db2);

                if (d < 0.0f) {
                    r = 0.16f; g = 0.10f; b = 0.24f;
                    if (d > -0.15f) { r = 0.95f; g = 0.22f; b = 0.48f; }
                } else {
                    if (db < 0.0f) { r += 0.07f; g += 0.04f; b += 0.14f; }
                    if (fabsf(db) < 0.09f) { r = 0.52f; g = 0.35f; b = 0.95f; }
                    float rad0 = sqrtf(wx * wx + wy * wy);
                    if (fabsf(rad0 - 4.4f) < 0.06f || fabsf(rad0 - 6.2f) < 0.06f) { r += 0.14f; g += 0.07f; b += 0.03f; }
                    float gx = fabsf(wx - roundf(wx)), gy = fabsf(wy - roundf(wy));
                    if (gx < 0.03f || gy < 0.03f) { r += 0.018f; g += 0.032f; b += 0.060f; }
                }
            } else if (y >= 600) {
                float wx = ((float)(x - 1080) / 839.0f * 2.0f - 1.0f) * 10.8f;
                float wz = ((float)(1079 - y) / 479.0f * 2.0f - 1.0f) * 6.2f;
                if (fabsf(wx) > 10.0f || fabsf(wz) > 5.5f) {
                    r = 0.12f; g = 0.08f; b = 0.18f;
                    if (fabsf(fabsf(wx) - 10.0f) < 0.14f || fabsf(fabsf(wz) - 5.5f) < 0.14f) { r = 0.90f; g = 0.24f; b = 0.45f; }
                } else {
                    if (fabsf(wz) < 0.06f) { r += 0.06f; g += 0.09f; b += 0.16f; }
                    if (fabsf(wx) < 1.55f) { r += 0.06f; g += 0.02f; b += 0.06f; }
                    if (fabsf(wz) < 1.25f && ((wx > -7.0f && wx < 1.2f) || (wx > -1.2f && wx < 7.0f))) {
                        r += 0.07f; g += 0.04f; b += 0.14f;
                    }
                    float gx = fabsf(wx - roundf(wx)), gz = fabsf(wz - roundf(wz));
                    if (gx < 0.035f || gz < 0.035f) { r += 0.016f; g += 0.028f; b += 0.055f; }
                }
            }
            if (x == 1080 || (x > 1080 && y == 600)) { r = 0.25f; g = 0.42f; b = 0.68f; }
            uint8_t R = (uint8_t)(fminf(r, 1.0f) * 255.0f);
            uint8_t G = (uint8_t)(fminf(g, 1.0f) * 255.0f);
            uint8_t B = (uint8_t)(fminf(b, 1.0f) * 255.0f);
            fb[y * W + x] = (uint32_t)R | ((uint32_t)G << 8) | ((uint32_t)B << 16) | 0xFF000000u;
        }
    }

    const float cx[8] = {-10, 10, 10,-10,-10, 10, 10,-10};
    const float cy[8] = {-10,-10, 10, 10,-10,-10, 10, 10};
    const float cz[8] = {-5.5f,-5.5f,-5.5f,-5.5f, 5.5f, 5.5f, 5.5f, 5.5f};
    const int edges[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
    for (int e = 0; e < 12; ++e) {
        int a = edges[e][0], b = edges[e][1], sx0, sy0, sx1, sy1;
        proj_3d_iso(cx[a], cy[a], cz[a], &sx0, &sy0);
        proj_3d_iso(cx[b], cy[b], cz[b], &sx1, &sy1);
        plot_line_clip(fb, W, H, 1082, 2, 1918, 598, sx0, sy0, sx1, sy1, 1, 65, 95, 145);
    }
    int bx0, by0, bx1, by1;
    proj_3d_iso(0, 0, -5.5f, &bx0, &by0); proj_3d_iso(0, 0, 5.5f, &bx1, &by1);
    plot_line_clip(fb, W, H, 1082, 2, 1918, 598, bx0, by0, bx1, by1, 3, 185, 55, 105);
    proj_3d_iso(-7.0f,  4.4f, 0.0f, &bx0, &by0); proj_3d_iso(1.2f,  4.4f, 0.0f, &bx1, &by1);
    plot_line_clip(fb, W, H, 1082, 2, 1918, 598, bx0, by0, bx1, by1, 3, 120, 85, 220);
    proj_3d_iso(-1.2f, -4.4f, 0.0f, &bx0, &by0); proj_3d_iso(7.0f, -4.4f, 0.0f, &bx1, &by1);
    plot_line_clip(fb, W, H, 1082, 2, 1918, 598, bx0, by0, bx1, by1, 3, 120, 85, 220);

    for (int g = 0; g < 10; ++g) {
        int gx = (int)(((goals3d[g][0] / 10.8f) * 0.5f + 0.5f) * 1079.0f);
        int gy = 1079 - (int)(((goals3d[g][1] / 10.8f) * 0.5f + 0.5f) * 1079.0f);
        plot_ring_clip(fb, W, H, 0, 0, 1079, 1080, gx, gy, 14, 11, 125, 105, 42);
        int ix, iy; proj_3d_iso(goals3d[g][0], goals3d[g][1], goals3d[g][2], &ix, &iy);
        plot_ring_clip(fb, W, H, 1082, 2, 1918, 598, ix, iy, 8, 6, 130, 110, 45);
        int sx = 1080 + (int)(((goals3d[g][0] / 10.8f) * 0.5f + 0.5f) * 839.0f);
        int sz = 1079 - (int)(((goals3d[g][2] /  6.2f) * 0.5f + 0.5f) * 479.0f);
        plot_ring_clip(fb, W, H, 1082, 602, 1918, 1078, sx, sz, 9, 7, 125, 105, 42);
    }

    const uint8_t epCol[4][3] = { {0, 235, 255}, {40, 255, 140}, {255, 185, 40}, {255, 70, 180} };
    uint32_t ep_step[4] = {0, 0, 0, 0};

    for (uint32_t i = 0; i < count; ++i) {
        float wx = traj[i * 4u + 0u], wy = traj[i * 4u + 1u], wz = traj[i * 4u + 2u];
        uint32_t code = (uint32_t)(traj[i * 4u + 3u] + 0.5f);
        uint32_t ep = code & 3u, ev = code & 48u;

        float altFade = 0.55f + 0.45f * ((wz + 5.5f) / 11.0f);
        float fade = (0.40f + 0.60f * ((float)ep_step[ep] / 255.0f)) * altFade;
        uint8_t cr = (uint8_t)fminf(255.0f, epCol[ep][0] * fade);
        uint8_t cg = (uint8_t)fminf(255.0f, epCol[ep][1] * fade);
        uint8_t cb = (uint8_t)fminf(255.0f, epCol[ep][2] * fade);

        int xy_x = (int)(((wx / 10.8f) * 0.5f + 0.5f) * 1079.0f);
        int xy_y = 1079 - (int)(((wy / 10.8f) * 0.5f + 0.5f) * 1079.0f);
        int iso_x, iso_y; proj_3d_iso(wx, wy, wz, &iso_x, &iso_y);
        int xz_x = 1080 + (int)(((wx / 10.8f) * 0.5f + 0.5f) * 839.0f);
        int xz_y = 1079 - (int)(((wz /  6.2f) * 0.5f + 0.5f) * 479.0f);

        if (ep_step[ep] == 0u) {
            plot_ring_clip(fb, W, H, 0, 0, 1079, 1080, xy_x, xy_y, 9, 6, 245, 250, 255);
            plot_ring_clip(fb, W, H, 1082, 2, 1918, 598, iso_x, iso_y, 6, 4, 245, 250, 255);
            plot_ring_clip(fb, W, H, 1082, 602, 1918, 1078, xz_x, xz_y, 6, 4, 245, 250, 255);
        }
        if (i > 0u) {
            uint32_t pcode = (uint32_t)(traj[(i - 1u) * 4u + 3u] + 0.5f);
            if ((pcode & 3u) == ep) {
                float pwx = traj[(i - 1u) * 4u + 0u], pwy = traj[(i - 1u) * 4u + 1u], pwz = traj[(i - 1u) * 4u + 2u];
                int pxy_x = (int)(((pwx / 10.8f) * 0.5f + 0.5f) * 1079.0f);
                int pxy_y = 1079 - (int)(((pwy / 10.8f) * 0.5f + 0.5f) * 1079.0f);
                int piso_x, piso_y; proj_3d_iso(pwx, pwy, pwz, &piso_x, &piso_y);
                int pxz_x = 1080 + (int)(((pwx / 10.8f) * 0.5f + 0.5f) * 839.0f);
                int pxz_y = 1079 - (int)(((pwz /  6.2f) * 0.5f + 0.5f) * 479.0f);

                int radXY = (wz > 1.5f) ? 3 : 2;
                plot_line_clip(fb, W, H, 0, 0, 1079, 1080, pxy_x, pxy_y, xy_x, xy_y, radXY, cr, cg, cb);
                plot_line_clip(fb, W, H, 1082, 2, 1918, 598, piso_x, piso_y, iso_x, iso_y, 1, cr, cg, cb);
                plot_line_clip(fb, W, H, 1082, 602, 1918, 1078, pxz_x, pxz_y, xz_x, xz_y, 2, cr, cg, cb);
            }
        }
        if (ev == 16u) {
            plot_dot_clip(fb, W, H, 0, 0, 1079, 1080, xy_x, xy_y, 8, 255, 235, 60);
            plot_dot_clip(fb, W, H, 1082, 2, 1918, 598, iso_x, iso_y, 5, 255, 235, 60);
            plot_dot_clip(fb, W, H, 1082, 602, 1918, 1078, xz_x, xz_y, 5, 255, 235, 60);
        } else if (ev == 32u || ev == 48u) {
            uint8_t er = 255, eg = (ev == 48u) ? 120 : 35, eb = (ev == 48u) ? 20 : 60;
            plot_dot_clip(fb, W, H, 0, 0, 1079, 1080, xy_x, xy_y, 6, er, eg, eb);
            plot_dot_clip(fb, W, H, 1082, 2, 1918, 598, iso_x, iso_y, 4, er, eg, eb);
            plot_dot_clip(fb, W, H, 1082, 602, 1918, 1078, xz_x, xz_y, 4, er, eg, eb);
        }
        ep_step[ep]++;
    }

    int ok = write_png_rgb24(path, fb, (uint32_t)W, (uint32_t)H);
    printf("[RENDER 3D FLIGHT 1080P] %s -> %s (%ux%u, %u pts)\n", ok ? "SAVED" : "FAIL", path, (uint32_t)W, (uint32_t)H, count);
    free(fb);
}

// 100% Blind-Seed 12-Sensor + 6-Motor Brain (18 / 4096 active = 99.56% empty Centroid O(0)!)
static uint32_t seed_blind_drone3d(NeuroMetaCluster *pool, uint32_t seed) {
    memset(pool, 0, sizeof(NeuroMetaCluster) * GRID_N);
    for (uint32_t i = 0; i < GRID_N; ++i) {
        pool[i].axon_dst0 = 0xFFFFFFFFu;
        pool[i].axon_dst1 = 0xFFFFFFFFu;
        pool[i].seed_hash = (i + 1u) * 2654435761u ^ (seed * 0x9E3779B9u);
    }
    uint32_t active = 0;
    // 12 Sensory inputs on X=4 (4x3: y∈[5..8], z∈[6..8]) -> 5 front/vert + 3 goal + 1 flow + 3 wing-flank!
    for (uint32_t z = 6; z <= 8; ++z) {
        for (uint32_t y = 5; y <= 8; ++y) {
            uint32_t id = flat_idx(4, y, z);
            pool[id].flags_role = ROLE_INPUT;
            pool[id].energy = 1.0f;
            pool[id].morph_y = 0.50f;
            active++;
        }
    }
    // 6 Motor outputs on X=9 (3x2: y=6 Yaw, y=7 Pitch, y=8 Throttle)
    for (uint32_t z = 7; z <= 8; ++z) {
        for (uint32_t y = 6; y <= 8; ++y) {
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

static void record_env_dispatch(VkCtx *ctx, const EnvPush *epc, const VkMemoryBarrier *bar) {
    vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipeEnv);
    vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->plEnv, 0, 1, &ctx->dsEnv, 0, NULL);
    vkCmdPushConstants(ctx->cmd, ctx->plEnv, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(EnvPush), epc);
    vkCmdDispatch(ctx->cmd, 1, 1, 1);
    vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, bar, 0, NULL, 0, NULL);
}

static const float EVAL_STARTS[4][5] = {
    {-7.6f, -7.6f, -3.2f,  0.55f,  0.15f},
    { 7.6f, -7.6f,  3.2f,  2.45f, -0.15f},
    { 7.6f,  7.6f, -2.8f, -2.45f,  0.15f},
    {-7.6f,  7.6f,  2.8f, -0.55f, -0.15f}
};

static ArenaEval3D eval_frozen_arena_3d(VkCtx *ctx, const char *label, uint32_t eval_seed) {
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkBufferCopy reg = { 0, 0, ctx->poolSz };

    AgentState saved_ag = *ctx->ag;
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufA, ctx->bufBackup, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    memset(ctx->ag, 0, sizeof(AgentState));
    ctx->ag->rng_state = eval_seed * 747796405u + 2891336453u;
    ArenaEval3D ev = {0};

    for (uint32_t ep = 0; ep < 4u; ++ep) {
        ev.ep_rng[ep] = ctx->ag->rng_state; // Точный сид начала эпизода для 1-в-1 MP4 реплея!
        for (uint32_t chunk = 0; chunk < 4u; ++chunk) {
            VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
            VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));

            if (chunk == 0u) {
                EnvPush rset = { .phase = 0u, .phys_step = 0u, .eval_mode = 1u, .ep_id = ep, .eps_scale = 0.0f,
                                 .start_x = EVAL_STARTS[ep][0], .start_y = EVAL_STARTS[ep][1], .start_z = EVAL_STARTS[ep][2],
                                 .start_yaw = EVAL_STARTS[ep][3], .start_pitch = EVAL_STARTS[ep][4] };
                record_env_dispatch(ctx, &rset, &compBar);
            }

            for (uint32_t k = 0; k < 64u; ++k) {
                uint32_t pstep = ep * 256u + chunk * 64u + k;
                for (uint32_t sub = 0u; sub < 6u; ++sub) {
                    NeuroPush npc = { .lr = 0.0f, .growth_thresh = 2.5f, .prune_thresh = 0.0f,
                                      .phys_step = pstep, .subtick = sub, .max_clusters = ctx->max_clusters };
                    vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipeStep);
                    vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->plBrain, 0, 1, &ctx->dsBrain[sub & 1u], 0, NULL);
                    vkCmdPushConstants(ctx->cmd, ctx->plBrain, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &npc);
                    vkCmdDispatch(ctx->cmd, 4, 4, 4);
                    vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);
                }
                EnvPush actp = { .phase = 1u, .phys_step = pstep, .eval_mode = 1u, .ep_id = ep, .eps_scale = 0.0f };
                EnvPush cmp  = { .phase = 2u, .phys_step = pstep, .eval_mode = 1u, .ep_id = ep, .eps_scale = 0.0f };
                record_env_dispatch(ctx, &actp, &compBar);
                record_env_dispatch(ctx, &cmp,  &compBar);
            }
            VK_CHECK(vkEndCommandBuffer(ctx->cmd));
            VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
            VK_CHECK(vkQueueWaitIdle(ctx->queue));
        }
    }

    ev.goals          = ctx->ag->goals_hit;
    ev.collisions     = ctx->ag->collisions;
    ev.dyn_collisions = ctx->ag->dyn_collisions;
    ev.avg_reward     = (double)ctx->ag->reward_accum / 1024.0;
    ev.avg_sdf        = (double)ctx->ag->min_sdf_accum / 1024.0;
    printf("[%s] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=%u | Cols=%u (DynAst=%u) | AvgReward=%+.3f | AvgClr=%.2f\n",
           label, ev.goals, ev.collisions, ev.dyn_collisions, ev.avg_reward, ev.avg_sdf);

    *ctx->ag = saved_ag;
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufBackup, ctx->bufA, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));
    return ev;
}

// --- Zero-Disk 1080p Live Split-Screen MP4 Recorder (Left: 3D Arena | Right: Live Spike-Wave Brain) ---
static void record_split_screen_video(RenderCtx *rctx, VkCtx *ctx, uint32_t ep, uint32_t ep_rng,
                                      uint32_t n_frames, const char *mp4_path, const char *key_prefix) {
    if (!rctx->ready || n_frames == 0u) return;

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkBufferCopy reg = { 0, 0, ctx->poolSz };

    AgentState saved_ag = *ctx->ag;
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufA, ctx->bufBackup, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    memset(ctx->ag, 0, sizeof(AgentState));
    ctx->ag->rng_state = ep_rng;

    // Reset episode on GPU
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    EnvPush rset = { .phase = 0u, .phys_step = 0u, .eval_mode = 1u, .ep_id = ep, .eps_scale = 0.0f,
                     .start_x = EVAL_STARTS[ep][0], .start_y = EVAL_STARTS[ep][1], .start_z = EVAL_STARTS[ep][2],
                     .start_yaw = EVAL_STARTS[ep][3], .start_pitch = EVAL_STARTS[ep][4] };
    record_env_dispatch(ctx, &rset, &compBar);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    FILE *ff = NULL;
    if (mp4_path) {
        char fcmd[1024];
        snprintf(fcmd, sizeof(fcmd),
                 "ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgba -s %ux%u -r 30 -i - "
                 "-c:v libx264 -pix_fmt yuv420p -crf 19 \"%s\"",
                 RENDER_W, RENDER_H, mp4_path);
        ff = popen(fcmd, "w");
        if (!ff) fprintf(stderr, "[WARN] Failed to open ffmpeg pipe for %s\n", mp4_path);
    }

    double total_render_ms = 0.0;
    for (uint32_t f = 0; f < n_frames; ++f) {
        // 1. 6 forward brain ticks -> live spike state in PoolA + Env Phase 1 (act + lidar + trail)
        VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
        for (uint32_t sub = 0u; sub < 6u; ++sub) {
            NeuroPush npc = { .lr = 0.0f, .growth_thresh = 2.5f, .prune_thresh = 0.0f,
                              .phys_step = f, .subtick = sub, .max_clusters = ctx->max_clusters };
            vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipeStep);
            vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->plBrain, 0, 1, &ctx->dsBrain[sub & 1u], 0, NULL);
            vkCmdPushConstants(ctx->cmd, ctx->plBrain, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &npc);
            vkCmdDispatch(ctx->cmd, 4, 4, 4);
            vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);
        }
        EnvPush actp = { .phase = 1u, .phys_step = f, .eval_mode = 1u, .ep_id = ep, .eps_scale = 0.0f };
        record_env_dispatch(ctx, &actp, &compBar);
        VK_CHECK(vkEndCommandBuffer(ctx->cmd));
        VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(ctx->queue));

        // 2. 100% GPU Split-Screen 1080p Render (gentle orbit on right-panel brain)
        float brainYaw = -26.0f + 16.0f * sinf((float)f * 0.025f);
        total_render_ms += dispatch_gpu_render(rctx, ctx, brainYaw, 21.0f, 20.8f, 1u);

        if (ff) {
            if (fwrite(rctx->pFb, 1, (size_t)rctx->fbSz, ff) != (size_t)rctx->fbSz) {
                fprintf(stderr, "[WARN] Short write to ffmpeg pipe at frame %u\n", f);
                break;
            }
        }
        if (key_prefix && (f == n_frames / 3u || f == (2u * n_frames) / 3u)) {
            char kpath[512];
            snprintf(kpath, sizeof(kpath), "%s_split_f%03u.png", key_prefix, f);
            int ok = write_png_rgb24(kpath, (const uint32_t *)rctx->pFb, RENDER_W, RENDER_H);
            printf("[KEYFRAME SPLIT 1080P] %s -> %s (ep%u, G=%u, C=%u, Dyn=%u)\n",
                   ok ? "SAVED" : "FAIL", kpath, ep, ctx->ag->goals_hit, ctx->ag->collisions, ctx->ag->dyn_collisions);
        }

        // 3. Env Phase 2: commit S_{t+1} & advance moving asteroids
        VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
        EnvPush cmp = { .phase = 2u, .phys_step = f, .eval_mode = 1u, .ep_id = ep, .eps_scale = 0.0f };
        record_env_dispatch(ctx, &cmp, &compBar);
        VK_CHECK(vkEndCommandBuffer(ctx->cmd));
        VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(ctx->queue));
    }

    int ff_rc = ff ? pclose(ff) : 0;
    printf("[VIDEO SPLIT 1080P] %s -> %s | ep%u (%u frames, G=%u, C=%u, Dyn=%u) | RenderGPU=%.1f ms (%.2f ms/frame, %.1f FPS)\n",
           (ff && ff_rc == 0) ? "SAVED" : "DONE", mp4_path ? mp4_path : "(keyframes-only)",
           ep, n_frames, ctx->ag->goals_hit, ctx->ag->collisions, ctx->ag->dyn_collisions,
           total_render_ms, total_render_ms / (double)n_frames, 1000.0 * (double)n_frames / total_render_ms);

    *ctx->ag = saved_ag;
    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdCopyBuffer(ctx->cmd, ctx->bufBackup, ctx->bufA, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));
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
            float sc = focal
                ? (((float)x - 6.5f)*((float)x - 6.5f) + ((float)y - 7.5f)*((float)y - 7.5f) + ((float)z - 7.5f)*((float)z - 7.5f))
                : (float)hash32_u(i ^ (seed * 0x85EBCA6Bu));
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

static double run_drone3d_stage(VkCtx *ctx, const char *stage_name, uint32_t start_pstep,
                                uint32_t stage_steps, float lr_hi, float eps_hi, int quiet_csv) {
    if (stage_steps == 0u) return 0.0;
    const uint32_t BATCH = 64;
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkMemoryBarrier fillBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };

    double stage_gpu_ms = 0.0;
    for (uint32_t local_base = 0; local_base < stage_steps; local_base += BATCH) {
        uint32_t run = (local_base + BATCH <= stage_steps) ? BATCH : (stage_steps - local_base);
        uint32_t prev_goals = ctx->ag->goals_hit, prev_cols = ctx->ag->collisions;
        float prev_rew = ctx->ag->reward_accum;

        VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
        vkCmdResetQueryPool(ctx->cmd, ctx->qpool, 0, 2);
        vkCmdFillBuffer(ctx->cmd, ctx->bufStats, 16, 16, 0);
        vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
        vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ctx->qpool, 0);

        for (uint32_t k = 0; k < run; ++k) {
            uint32_t lstep = local_base + k;
            uint32_t pstep = start_pstep + lstep;
            if ((lstep & 255u) == 0u) {
                uint32_t ep = (pstep >> 8u) & 3u;
                EnvPush rset = { .phase = 0u, .phys_step = pstep, .eval_mode = 0u, .ep_id = ep, .eps_scale = 0.0f,
                                 .start_x = EVAL_STARTS[ep][0], .start_y = EVAL_STARTS[ep][1], .start_z = EVAL_STARTS[ep][2],
                                 .start_yaw = EVAL_STARTS[ep][3], .start_pitch = EVAL_STARTS[ep][4] };
                record_env_dispatch(ctx, &rset, &compBar);
            }

            float prog   = (float)lstep / (float)(stage_steps > 1u ? stage_steps - 1u : 1u);
            float lr_mid = lr_hi * 0.57f;
            float lr     = (prog < 0.65f) ? (lr_hi - (lr_hi - lr_mid) * (prog / 0.65f))
                                          : (lr_mid - (lr_mid - 0.06f) * ((prog - 0.65f) / 0.35f));
            float g_thr  = (prog < 0.65f) ? 0.48f : 1.50f;
            float p_thr  = (prog < 0.65f) ? 0.12f : (0.12f + 0.06f * ((prog - 0.65f) / 0.35f));
            float eps_s  = eps_hi * (1.0f - 0.62f * prog);

            if (k == run - 1u) {
                vkCmdFillBuffer(ctx->cmd, ctx->bufStats, 24, 8, 0);
                vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
            }

            for (uint32_t sub = 0u; sub < 6u; ++sub) {
                NeuroPush npc = { .lr = lr, .growth_thresh = g_thr, .prune_thresh = p_thr,
                                  .phys_step = pstep, .subtick = sub, .max_clusters = ctx->max_clusters };
                vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipeStep);
                vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->plBrain, 0, 1, &ctx->dsBrain[sub & 1u], 0, NULL);
                vkCmdPushConstants(ctx->cmd, ctx->plBrain, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &npc);
                vkCmdDispatch(ctx->cmd, 4, 4, 4);
                vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);
            }

            EnvPush actp = { .phase = 1u, .phys_step = pstep, .eval_mode = 0u, .eps_scale = eps_s };
            record_env_dispatch(ctx, &actp, &compBar);

            NeuroPush fbpc = { .lr = lr, .growth_thresh = g_thr, .prune_thresh = p_thr,
                               .phys_step = pstep, .subtick = 6u, .max_clusters = ctx->max_clusters };
            vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipeStep);
            vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->plBrain, 0, 1, &ctx->dsBrain[0], 0, NULL);
            vkCmdPushConstants(ctx->cmd, ctx->plBrain, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &fbpc);
            vkCmdDispatch(ctx->cmd, 4, 4, 4);
            vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);

            vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipeMorph);
            vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->plBrain, 0, 1, &ctx->dsBrain[1], 0, NULL);
            vkCmdPushConstants(ctx->cmd, ctx->plBrain, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &fbpc);
            vkCmdDispatch(ctx->cmd, 4, 4, 4);
            vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);

            EnvPush cmp = { .phase = 2u, .phys_step = pstep, .eval_mode = 0u, .eps_scale = eps_s };
            record_env_dispatch(ctx, &cmp, &compBar);
        }

        vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, ctx->qpool, 1);
        VK_CHECK(vkEndCommandBuffer(ctx->cmd));
        VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(ctx->queue));

        uint64_t ts[2] = {0, 0};
        VK_CHECK(vkGetQueryPoolResults(ctx->dev, ctx->qpool, 0, 2, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double batch_ms = (double)(ts[1] - ts[0]) * ctx->tsPeriodNs * 1e-6;
        stage_gpu_ms += batch_ms;

        uint32_t done = local_base + run;
        if (!quiet_csv && ((done & 255u) == 0u || done == stage_steps)) {
            double o0_pct = 100.0 * (1.0 - (double)ctx->st->active_count / (double)GRID_N);
            printf("%s,%u,%u,%.2f,%u,%u,%u,%u,%u,%+.3f,%u,%.4f,%u\n",
                   stage_name, start_pstep + done, ctx->st->active_count, o0_pct,
                   ctx->st->total_born, ctx->st->total_pruned, ctx->st->synapse_count,
                   ctx->ag->goals_hit - prev_goals, ctx->ag->collisions - prev_cols,
                   (double)(ctx->ag->reward_accum - prev_rew) / (double)run,
                   ctx->st->ballot_skipped, batch_ms / (double)run, ctx->st->nan_count);
        }
    }
    return stage_gpu_ms;
}

static uint32_t audit_topology(VkCtx *ctx, const char *tag, const uint8_t *lesion_mask, uint32_t lesion_killed) {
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
    uint32_t layer_cnt[16] = {0}, axons_to_in = 0, axons_internal = 0, bias_hist[4] = {0}, crater_refilled = 0;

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
    printf("[TOPOLOGY %s] Layers X4..X9: [%u | %u, %u, %u, %u | %u] | Axons(to_in=%u, internal=%u) | RelayBias(0:%u, +:%u, mid:%u, deep:%u)",
           tag, layer_cnt[4], layer_cnt[5], layer_cnt[6], layer_cnt[7], layer_cnt[8], layer_cnt[9],
           axons_to_in, axons_internal, bias_hist[0], bias_hist[1], bias_hist[2], bias_hist[3]);
    if (lesion_mask && lesion_killed > 0u) {
        printf(" | CraterRefilled=%u/%u (%.1f%%)",
               crater_refilled, lesion_killed, 100.0 * crater_refilled / lesion_killed);
    }
    printf("\n[VERIFY %s] Active=%u (stats=%u) | LongAxons=%u | NaN/Inf=%u | %s\n",
           tag, cnt_act, ctx->st->active_count, cnt_axons, cnt_bad,
           (cnt_bad == 0 && cnt_act == ctx->st->active_count) ? "100% PASS" : "MISMATCH");
    return crater_refilled;
}

int main(int argc, char **argv) {
    uint32_t phys_steps   = 10240;
    uint32_t rec_steps    = 0;
    uint32_t max_clusters = 320;
    uint32_t seed         = 101;
    uint32_t lesion_pct   = 0;
    uint32_t video_frames = 0;
    int      lesion_focal = 1;
    int      verify       = 0;
    int      quiet_csv    = 0;
    const char *render_prefix = NULL;
    const char *video_mp4     = NULL;

    for (int i = 1; i < argc; ++i) {
        if      (!strcmp(argv[i], "--steps")         && i + 1 < argc) phys_steps    = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--rec-steps")     && i + 1 < argc) rec_steps     = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--max")           && i + 1 < argc) max_clusters  = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seed")          && i + 1 < argc) seed          = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--lesion-pct")    && i + 1 < argc) lesion_pct    = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--lesion-mode")   && i + 1 < argc) lesion_focal  = strcmp(argv[++i], "diffuse") != 0;
        else if (!strcmp(argv[i], "--render-prefix") && i + 1 < argc) render_prefix = argv[++i];
        else if (!strcmp(argv[i], "--video-frames")  && i + 1 < argc) video_frames  = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--video-mp4")     && i + 1 < argc) video_mp4     = argv[++i];
        else if (!strcmp(argv[i], "--verify"))    verify = 1;
        else if (!strcmp(argv[i], "--quiet-csv")) quiet_csv = 1;
    }

    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "prism-neuro-vox-v33", .apiVersion = VK_API_VERSION_1_2 };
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
    printf("[PRISM-NEURO-VOX v3.3 360-RADAR + LIVE SPLIT] GPU: %s (type=%d, tsPeriod=%.2f ns) | seed=%u | steps=%u+%u | max=%u\n",
           props.deviceName, props.deviceType, props.limits.timestampPeriod,
           seed, phys_steps, rec_steps, max_clusters);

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
    VkDeviceSize trajSz = (VkDeviceSize)TRAJ_MAX * 4u * sizeof(float);
    VkBuffer bufA, bufB, bufBackup, bufStats, bufAgent, bufTraj, bufStage;
    VkDeviceMemory memA, memB, memBackup, memStats, memAgent, memTraj, memStage;

    create_buf(dev, pd, poolSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &bufA, &memA);
    create_buf(dev, pd, poolSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &bufB, &memB);
    create_buf(dev, pd, poolSz, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &bufBackup, &memBackup);
    create_buf(dev, pd, sizeof(NeuroStats), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &bufStats, &memStats);
    create_buf(dev, pd, sizeof(AgentState), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &bufAgent, &memAgent);
    create_buf(dev, pd, trajSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &bufTraj, &memTraj);
    create_buf(dev, pd, poolSz, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &bufStage, &memStage);

    void *pStage = NULL, *pStats = NULL, *pAgent = NULL, *pTraj = NULL;
    VK_CHECK(vkMapMemory(dev, memStage, 0, poolSz, 0, &pStage));
    VK_CHECK(vkMapMemory(dev, memStats, 0, sizeof(NeuroStats), 0, &pStats));
    VK_CHECK(vkMapMemory(dev, memAgent, 0, sizeof(AgentState), 0, &pAgent));
    VK_CHECK(vkMapMemory(dev, memTraj,  0, trajSz, 0, &pTraj));

    uint32_t initActive = seed_blind_drone3d((NeuroMetaCluster *)pStage, seed);
    NeuroStats *st = (NeuroStats *)pStats;
    AgentState *ag = (AgentState *)pAgent;
    memset(st, 0, sizeof(NeuroStats));
    memset(ag, 0, sizeof(AgentState));
    st->active_count = initActive;
    ag->rng_state = seed * 1664525u + 1013904223u;

    VkDescriptorSetLayoutBinding bndBrain[4] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayout dslBrain;
    VkDescriptorSetLayoutCreateInfo dslciB = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 4, .pBindings = bndBrain };
    VK_CHECK(vkCreateDescriptorSetLayout(dev, &dslciB, NULL, &dslBrain));

    VkDescriptorSetLayoutBinding bndEnv[3] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayout dslEnv;
    VkDescriptorSetLayoutCreateInfo dslciE = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 3, .pBindings = bndEnv };
    VK_CHECK(vkCreateDescriptorSetLayout(dev, &dslciE, NULL, &dslEnv));

    VkPushConstantRange pcrB = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush) };
    VkPipelineLayout plBrain;
    VkPipelineLayoutCreateInfo plciB = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &dslBrain, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrB };
    VK_CHECK(vkCreatePipelineLayout(dev, &plciB, NULL, &plBrain));

    VkPushConstantRange pcrE = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(EnvPush) };
    VkPipelineLayout plEnv;
    VkPipelineLayoutCreateInfo plciE = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &dslEnv, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrE };
    VK_CHECK(vkCreatePipelineLayout(dev, &plciE, NULL, &plEnv));

    VkShaderModule smStep  = load_spv(dev, SHADER_DIR "/neuro_step_lds.spv");
    VkShaderModule smMorph = load_spv(dev, SHADER_DIR "/neuro_morpho.spv");
    VkShaderModule smEnv   = load_spv(dev, SHADER_DIR "/agent_env.spv");

    VkComputePipelineCreateInfo cpci[3] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = smStep,  .pName = "main" }, .layout = plBrain },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = smMorph, .pName = "main" }, .layout = plBrain },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = smEnv,   .pName = "main" }, .layout = plEnv }
    };
    VkPipeline pipes[3];
    VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 3, cpci, NULL, pipes));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 16 };
    VkDescriptorPool dp;
    VkDescriptorPoolCreateInfo dpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 3, .poolSizeCount = 1, .pPoolSizes = &dps };
    VK_CHECK(vkCreateDescriptorPool(dev, &dpci, NULL, &dp));

    VkDescriptorSetLayout lays[3] = { dslBrain, dslBrain, dslEnv };
    VkDescriptorSet dsets[3];
    VkDescriptorSetAllocateInfo dsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp, .descriptorSetCount = 3, .pSetLayouts = lays };
    VK_CHECK(vkAllocateDescriptorSets(dev, &dsai, dsets));

    VkDescriptorBufferInfo biA = { bufA, 0, poolSz }, biB = { bufB, 0, poolSz }, biS = { bufStats, 0, sizeof(NeuroStats) },
                           biAg = { bufAgent, 0, sizeof(AgentState) }, biTr = { bufTraj, 0, trajSz };
    VkWriteDescriptorSet wd[11] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[0], .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biA },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[0], .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biB },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[0], .dstBinding = 2, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biS },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[0], .dstBinding = 3, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biAg },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[1], .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biB },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[1], .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biA },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[1], .dstBinding = 2, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biS },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[1], .dstBinding = 3, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biAg },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[2], .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biA },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[2], .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biAg },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dsets[2], .dstBinding = 2, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biTr }
    };
    vkUpdateDescriptorSets(dev, 11, wd, 0, NULL);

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
        .pipeStep = pipes[0], .pipeMorph = pipes[1], .pipeEnv = pipes[2],
        .plBrain = plBrain, .plEnv = plEnv, .dsBrain = { dsets[0], dsets[1] }, .dsEnv = dsets[2],
        .bufA = bufA, .bufB = bufB, .bufBackup = bufBackup, .bufStats = bufStats,
        .bufAgent = bufAgent, .bufTraj = bufTraj, .bufStage = bufStage,
        .st = st, .ag = ag, .traj = (float *)pTraj, .pStage = pStage, .poolSz = poolSz,
        .tsPeriodNs = (double)props.limits.timestampPeriod, .max_clusters = max_clusters
    };

    RenderCtx rctx = {0};
    if (render_prefix || video_frames > 0u) render_ctx_init(&rctx, &ctx, pd, trajSz);

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkBufferCopy reg = { 0, 0, poolSz };
    VK_CHECK(vkBeginCommandBuffer(cmd, &binfo));
    vkCmdCopyBuffer(cmd, bufStage, bufA, 1, &reg);
    vkCmdFillBuffer(cmd, bufB, 0, poolSz, 0);
    VK_CHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd };
    VK_CHECK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(queue));

    char path[512];

    // === 0. HONEST UNTRAINED 3D BASELINE (18 clusters, 0 relays, 0 axons) ===
    ArenaEval3D ev_base = eval_frozen_arena_3d(&ctx, "BASELINE_3D", seed + 999u);
    analyze_trajectories_3d("BEFORE", ctx.traj, TRAJ_MAX);

    if (!quiet_csv) {
        printf("stage,phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans\n");
    }

    // === 1. STAGE 1: BLIND-SEED 6-DoF + 360° FLANK RADAR DEVELOPMENT ===
    double ms_s1 = run_drone3d_stage(&ctx, "1_FLIGHT3D", 0u, phys_steps, 0.42f, 0.45f, quiet_csv);
    ArenaEval3D ev_s1 = eval_frozen_arena_3d(&ctx, "TRAINED_3D", seed + 999u);
    uint32_t best_ep = analyze_trajectories_3d("AFTER", ctx.traj, TRAJ_MAX);
    if (verify) audit_topology(&ctx, "STAGE1", NULL, 0u);

    if (render_prefix) {
        snprintf(path, sizeof(path), "%s_1_trained_brain.png", render_prefix);
        render_brain_png(&rctx, &ctx, path, -26.0f, 22.0f, 18.5f);
        snprintf(path, sizeof(path), "%s_1_trained_flight3d.png", render_prefix);
        render_arena_3d_png(path, ctx.traj, TRAJ_MAX);
    }

    // === LIVE 1080P SPLIT-SCREEN MP4 OF THE BEST EPISODE! ===
    if (video_frames > 0u) {
        record_split_screen_video(&rctx, &ctx, best_ep, ev_s1.ep_rng[best_ep],
                                  video_frames, video_mp4, render_prefix);
    }

    // === OPTIONAL 3D MID-FLIGHT SURGERY ===
    uint8_t lesion_mask[GRID_N];
    uint32_t killed = 0u, refilled = 0u;
    ArenaEval3D ev_stroke = ev_s1, ev_healed = ev_s1;
    double ms_s2 = 0.0;

    if (lesion_pct > 0u && rec_steps > 0u) {
        killed = apply_cortical_lesion(&ctx, lesion_pct, lesion_focal, seed, lesion_mask);
        ev_stroke = eval_frozen_arena_3d(&ctx, "POST_STROKE_3D", seed + 999u);
        analyze_trajectories_3d("POST_STROKE", ctx.traj, TRAJ_MAX);
        ms_s2 = run_drone3d_stage(&ctx, "2_RECOVER3D", phys_steps, rec_steps, 0.40f, 0.40f, quiet_csv);
        ev_healed = eval_frozen_arena_3d(&ctx, "HEALED_3D", seed + 999u);
        analyze_trajectories_3d("HEALED", ctx.traj, TRAJ_MAX);
        if (verify) refilled = audit_topology(&ctx, "STAGE2", lesion_mask, killed);
    }

    printf("[V33 SUMMARY] seed=%u | Base(G=%u,C=%u,Dyn=%u) -> Trained3D(G=%u,C=%u,Dyn=%u,R=%+.3f,Clr=%.2f) | Active=%u | GPU=%.1f ms (%.3f ms/pstep)",
           seed, ev_base.goals, ev_base.collisions, ev_base.dyn_collisions,
           ev_s1.goals, ev_s1.collisions, ev_s1.dyn_collisions, ev_s1.avg_reward, ev_s1.avg_sdf,
           ctx.st->active_count, ms_s1, ms_s1 / (double)phys_steps);
    if (killed > 0u) {
        printf(" | Stroke-%u(G=%u,C=%u) -> Healed(G=%u,C=%u,Refill=%u/%u,RecGPU=%.1f ms)",
               killed, ev_stroke.goals, ev_stroke.collisions,
               ev_healed.goals, ev_healed.collisions, refilled, killed, ms_s2);
    }
    printf("\n");

    render_ctx_destroy(&rctx, dev);
    vkDestroyQueryPool(dev, qpool, NULL);
    vkDestroyCommandPool(dev, cmdPool, NULL);
    vkDestroyDescriptorPool(dev, dp, NULL);
    vkDestroyPipeline(dev, pipes[0], NULL);
    vkDestroyPipeline(dev, pipes[1], NULL);
    vkDestroyPipeline(dev, pipes[2], NULL);
    vkDestroyPipelineLayout(dev, plBrain, NULL);
    vkDestroyPipelineLayout(dev, plEnv, NULL);
    vkDestroyDescriptorSetLayout(dev, dslBrain, NULL);
    vkDestroyDescriptorSetLayout(dev, dslEnv, NULL);
    vkDestroyShaderModule(dev, smStep, NULL);
    vkDestroyShaderModule(dev, smMorph, NULL);
    vkDestroyShaderModule(dev, smEnv, NULL);
    vkUnmapMemory(dev, memStage); vkUnmapMemory(dev, memStats);
    vkUnmapMemory(dev, memAgent); vkUnmapMemory(dev, memTraj);
    vkDestroyBuffer(dev, bufA, NULL);      vkFreeMemory(dev, memA, NULL);
    vkDestroyBuffer(dev, bufB, NULL);      vkFreeMemory(dev, memB, NULL);
    vkDestroyBuffer(dev, bufBackup, NULL); vkFreeMemory(dev, memBackup, NULL);
    vkDestroyBuffer(dev, bufStats, NULL);  vkFreeMemory(dev, memStats, NULL);
    vkDestroyBuffer(dev, bufAgent, NULL);  vkFreeMemory(dev, memAgent, NULL);
    vkDestroyBuffer(dev, bufTraj, NULL);   vkFreeMemory(dev, memTraj, NULL);
    vkDestroyBuffer(dev, bufStage, NULL);  vkFreeMemory(dev, memStage, NULL);
    vkDestroyDevice(dev, NULL);
    vkDestroyInstance(inst, NULL);
    return 0;
}
