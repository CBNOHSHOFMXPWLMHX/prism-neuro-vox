Makefile
Просто допиши SPV_RENDER в существующий Makefile (флаги линкера остаются ровно -lvulkan -lm, никаких лишних пакетов!)


SPV_STEP    := $(BUILD_DIR)/neuro_step_lds.spv
SPV_MORPHO  := $(BUILD_DIR)/neuro_morpho.spv
SPV_RENDER  := $(BUILD_DIR)/neuro_render_lds.spv

shaders: $(SPV_STEP) $(SPV_MORPHO) $(SPV_RENDER)





main_deploy.c

Добавляем 4 чистых блока в текущий v0.9.2 src/main_deploy.c (весь цикл обучения и телеметрия v0.9.2 остаются на 100% нетронутыми!)


#define RENDER_W 1920u
#define RENDER_H 1080u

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

// 100% стандартный RGB24 PNG без libpng и zlib (RFC 1950/1951 stored deflate blocks)
static int write_png_rgb24(const char *path, const uint32_t *rgba, uint32_t w, uint32_t h) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "[ERR] Cannot open %s for PNG write\n", path); return 0; }

    size_t row_bytes = 1u + (size_t)w * 3u;
    size_t raw_len   = (size_t)h * row_bytes;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw) { fclose(f); return 0; }

    for (uint32_t y = 0; y < h; ++y) {
        uint8_t *row = raw + (size_t)y * row_bytes;
        row[0] = 0u; // Filter type 0 (None)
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
    idat[p++] = 0x78u; // zlib CMF (deflate, 32K)
    idat[p++] = 0x01u; // zlib FLG (check bits valid: 0x7801 % 31 == 0)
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
    ihdr[8] = 8u; // 8-bit
    ihdr[9] = 2u; // Truecolor RGB
    write_png_chunk(f, "IHDR", ihdr, 13u);
    write_png_chunk(f, "IDAT", idat, (uint32_t)p);
    write_png_chunk(f, "IEND", NULL, 0u);

    free(idat);
    free(raw);
    fclose(f);
    return 1;
}


static void render_brain_1080p(VkCtx *ctx, VkPhysicalDevice pd, const char *png_path,
                               float yaw_deg, float pitch_deg, float cam_dist) {
    VkDeviceSize fbSz = (VkDeviceSize)RENDER_W * (VkDeviceSize)RENDER_H * sizeof(uint32_t);
    VkBuffer bufFb, bufFbStage;
    VkDeviceMemory memFb, memFbStage;
    create_buf(ctx->dev, pd, fbSz,
               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &bufFb, &memFb);
    create_buf(ctx->dev, pd, fbSz,
               VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &bufFbStage, &memFbStage);

    VkDescriptorSetLayoutBinding rbnd[2] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayout rdsl;
    VkDescriptorSetLayoutCreateInfo rdslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 2, .pBindings = rbnd };
    VK_CHECK(vkCreateDescriptorSetLayout(ctx->dev, &rdslci, NULL, &rdsl));

    VkPushConstantRange rpcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(RenderPush) };
    VkPipelineLayout rpl;
    VkPipelineLayoutCreateInfo rplci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &rdsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &rpcr };
    VK_CHECK(vkCreatePipelineLayout(ctx->dev, &rplci, NULL, &rpl));

    VkShaderModule smRend = load_spv(ctx->dev, SHADER_DIR "/neuro_render_lds.spv");
    VkComputePipelineCreateInfo rcpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = smRend, .pName = "main" },
        .layout = rpl
    };
    VkPipeline pipeRend;
    VK_CHECK(vkCreateComputePipelines(ctx->dev, VK_NULL_HANDLE, 1, &rcpci, NULL, &pipeRend));

    VkDescriptorPoolSize rdps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2 };
    VkDescriptorPool rdp;
    VkDescriptorPoolCreateInfo rdpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &rdps };
    VK_CHECK(vkCreateDescriptorPool(ctx->dev, &rdpci, NULL, &rdp));

    VkDescriptorSet rdset;
    VkDescriptorSetAllocateInfo rdsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = rdp, .descriptorSetCount = 1, .pSetLayouts = &rdsl };
    VK_CHECK(vkAllocateDescriptorSets(ctx->dev, &rdsai, &rdset));

    VkDescriptorBufferInfo rbiPool = { ctx->bufA, 0, ctx->poolSz };
    VkDescriptorBufferInfo rbiFb   = { bufFb, 0, fbSz };
    VkWriteDescriptorSet rwd[2] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = rdset, .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &rbiPool },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = rdset, .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &rbiFb }
    };
    vkUpdateDescriptorSets(ctx->dev, 2, rwd, 0, NULL);

    // Строим ортонормированный базис 3/4 камеры: X=4 (входы) слева, X=9 (выходы) справа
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

    // right = normalize(cross(fwd, (0,1,0))) = normalize((-fwd.z, 0, fwd.x))
    float rgt[3] = { -fwd[2], 0.0f, fwd[0] };
    float rl = sqrtf(rgt[0]*rgt[0] + rgt[2]*rgt[2]);
    rgt[0] /= rl; rgt[2] /= rl;

    // up = cross(right, fwd)
    float up[3] = {
        rgt[1]*fwd[2] - rgt[2]*fwd[1],
        rgt[2]*fwd[0] - rgt[0]*fwd[2],
        rgt[0]*fwd[1] - rgt[1]*fwd[0]
    };

    RenderPush rpc = {
        .camPos   = { eye[0], eye[1], eye[2], 0.0f },
        .camRight = { rgt[0], rgt[1], rgt[2], tanf(21.0f * deg2rad) },
        .camUp    = { up[0],  up[1],  up[2],  (float)RENDER_W / (float)RENDER_H },
        .camFwd   = { fwd[0], fwd[1], fwd[2], 0.0f },
        .width    = RENDER_W,
        .height   = RENDER_H,
        .show_grid = 1u,
        .pad0     = 0u
    };

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkMemoryBarrier fbBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT };
    VkBufferCopy fbReg = { 0, 0, fbSz };

    VK_CHECK(vkResetCommandBuffer(ctx->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(ctx->cmd, &binfo));
    vkCmdResetQueryPool(ctx->cmd, ctx->qpool, 0, 2);
    vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ctx->qpool, 0);

    vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeRend);
    vkCmdBindDescriptorSets(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, rpl, 0, 1, &rdset, 0, NULL);
    vkCmdPushConstants(ctx->cmd, rpl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(RenderPush), &rpc);
    vkCmdDispatch(ctx->cmd, (RENDER_W + 7u) / 8u, (RENDER_H + 7u) / 8u, 1u);

    vkCmdWriteTimestamp(ctx->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, ctx->qpool, 1);
    vkCmdPipelineBarrier(ctx->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &fbBar, 0, NULL, 0, NULL);
    vkCmdCopyBuffer(ctx->cmd, bufFb, bufFbStage, 1, &fbReg);
    VK_CHECK(vkEndCommandBuffer(ctx->cmd));

    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd };
    VK_CHECK(vkQueueSubmit(ctx->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(ctx->queue));

    uint64_t ts[2] = {0, 0};
    VK_CHECK(vkGetQueryPoolResults(ctx->dev, ctx->qpool, 0, 2, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
    double gpu_ms = (double)(ts[1] - ts[0]) * ctx->tsPeriodNs * 1e-6;

    void *pFb = NULL;
    VK_CHECK(vkMapMemory(ctx->dev, memFbStage, 0, fbSz, 0, &pFb));
    int ok = write_png_rgb24(png_path, (const uint32_t *)pFb, RENDER_W, RENDER_H);
    vkUnmapMemory(ctx->dev, memFbStage);

    printf("[RENDER 1080P] %s -> %s (%ux%u, yaw=%.1f, pitch=%.1f) | GPU=%.2f ms | Active=%u\n",
           ok ? "SAVED" : "FAIL", png_path, RENDER_W, RENDER_H, yaw_deg, pitch_deg, gpu_ms, ctx->st->active_count);

    vkDestroyDescriptorPool(ctx->dev, rdp, NULL);
    vkDestroyPipeline(ctx->dev, pipeRend, NULL);
    vkDestroyPipelineLayout(ctx->dev, rpl, NULL);
    vkDestroyDescriptorSetLayout(ctx->dev, rdsl, NULL);
    vkDestroyShaderModule(ctx->dev, smRend, NULL);
    vkDestroyBuffer(ctx->dev, bufFb, NULL);      vkFreeMemory(ctx->dev, memFb, NULL);
    vkDestroyBuffer(ctx->dev, bufFbStage, NULL); vkFreeMemory(ctx->dev, memFbStage, NULL);
}







    const char *render_png = NULL;
    float cam_yaw   = -26.0f; // X4 (входы) слева, X9 (выходы) справа
    float cam_pitch =  22.0f;
    float cam_dist  =  14.2f;



        else if (!strcmp(argv[i], "--render-png") && i + 1 < argc) render_png = argv[++i];
        else if (!strcmp(argv[i], "--cam-yaw")    && i + 1 < argc) cam_yaw    = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--cam-pitch")  && i + 1 < argc) cam_pitch  = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--cam-dist")   && i + 1 < argc) cam_dist   = (float)atof(argv[++i]);





    if (render_png) {
        render_brain_1080p(&ctx, pd, render_png, cam_yaw, cam_pitch, cam_dist);
    }

















