#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "prism_neuro.h"
#include "prism_subcortex.h"
#include "prism_engine.h"

#ifndef SHADER_DIR
#define SHADER_DIR "build/spv"
#endif

static uint32_t sub_flat_idx(int x, int y, int z) {
    return (uint32_t)x + ((uint32_t)y << 5u) + ((uint32_t)z << 10u);
}

static uint32_t sub_cell_owner(const NeuroMetaCluster *c) {
    uint32_t r = c->flags_role & 3u;
    if (r == ROLE_INPUT) {
        uint32_t is_self = (c->active_mask >> 16u) & 1u;
        return is_self ? ((c->w_local_packed >> 26u) & 3u) : 0u;
    }
    if (r == ROLE_RELAY) return (c->w_local_packed >> 26u) & 3u;
    return 0u;
}

static void pack_src_slot(PrismSubNode *nd, int slot, uint32_t val16) {
    uint32_t v = val16 & 0xFFFFu;
    int w = slot >> 1;
    if ((slot & 1) == 0) nd->src_pack[w] = (nd->src_pack[w] & 0xFFFF0000u) | v;
    else                 nd->src_pack[w] = (nd->src_pack[w] & 0x0000FFFFu) | (v << 16u);
}

static int crystallize_block(
    PrismBrain *b, const NeuroMetaCluster *pool,
    uint32_t owner_mask, int col1_blend,
    const float centroid[8], const float var[8],
    uint32_t epoch_born, uint32_t out_mask)
{
    uint32_t *vox_list  = (uint32_t *)malloc(sizeof(uint32_t) * PRISM_GRID_N);
    int32_t  *vox_to_id = (int32_t  *)malloc(sizeof(int32_t)  * PRISM_GRID_N);
    if (!vox_list || !vox_to_id) { free(vox_list); free(vox_to_id); return -1; }
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) vox_to_id[i] = -1;

    uint32_t cnt = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        const NeuroMetaCluster *c = &pool[i];
        uint32_t r = c->flags_role & 3u;
        if (!r) continue;
        uint32_t own = sub_cell_owner(c);
        if (r != ROLE_OUTPUT && ((owner_mask & (1u << own)) == 0u)) continue;
        uint32_t x = i & 31u;
        if (x < 6u || x > 12u) continue;
        vox_to_id[i]    = (int32_t)cnt;
        vox_list[cnt++] = i;
    }
    if (cnt == 0u) { free(vox_list); free(vox_to_id); return 0; }

    PrismSubNode *tmp = (PrismSubNode *)calloc(cnt, sizeof(PrismSubNode));
    if (!tmp) { free(vox_list); free(vox_to_id); return -1; }

    for (uint32_t i = 0u; i < cnt; ++i) {
        uint32_t vox = vox_list[i];
        const NeuroMetaCluster *c = &pool[vox];
        uint32_t r  = c->flags_role & 3u;
        int gx = (int)(vox & 31u);
        int gy = (int)((vox >> 5u) & 31u);
        int gz = (int)((vox >> 10u) & 31u);
        uint32_t bid = (uint32_t)((gx >> 2) | ((gy >> 2) << 3) | ((gz >> 2) << 6));
        uint32_t lid = (uint32_t)((gx & 3) | ((gy & 3) << 2) | ((gz & 3) << 4));
        uint32_t out_ax = (r == ROLE_OUTPUT && gy >= 14 && gy <= 16 && gz >= 15 && gz <= 16)
                        ? (uint32_t)((gy - 14) * 2 + (gz - 15)) : 0u;

        PrismSubNode nd;
        memset(&nd, 0, sizeof(nd));
        nd.w_local_packed = c->w_local_packed;
        nd.flags_role     = c->flags_role;
        nd.seed_hash      = c->seed_hash;
        nd.bias_exact     = (float)(int8_t)((c->flags_role >> 8u) & 0xFFu) * 0.025f;
        uint32_t mm       = (r == ROLE_RELAY && gx >= 9 && gx <= 11) ? ((c->w_local_packed >> 24u) & 3u) : 0u;
        nd.tau_exact      = (mm == 1u) ? 0.88f : ((mm == 2u) ? 0.95f : ((mm == 3u) ? 0.98f : 0.0f));
        nd.extra_meta     = (vox & 0xFFFFu) << 16u;

        int st = (gx >= 10) ? 2 : 1;
        const int off[6][3] = {
            {-1,  0,  0}, {-1, -st,  0}, {-1,  st,  0},
            {-1,  0, -st}, {-1,  0,  st}, {-2,  0,  0}
        };
        uint32_t col1_mask = 0u;
        for (int k = 0; k < 10; ++k) {
            int32_t loc = -1;
            uint32_t src_vox = 0xFFFFFFFFu;
            if (k < 6) {
                int nx = gx + off[k][0], ny = gy + off[k][1], nz = gz + off[k][2];
                if (nx >= 0 && nx < 32 && ny >= 0 && ny < 32 && nz >= 0 && nz < 32) {
                    src_vox = sub_flat_idx(nx, ny, nz);
                }
            } else if (k == 6) {
                src_vox = c->axon_dst0;
            } else if (k == 7) {
                src_vox = c->axon_dst1;
            } else if (r == ROLE_OUTPUT && col1_blend) {
                uint32_t res = (k == 8) ? (c->crc32c & 0xFFFFu) : (c->crc32c >> 16u);
                if (res > 0u && res < PRISM_GRID_N && sub_cell_owner(&pool[res]) == 1u) src_vox = res;
            }
            if (src_vox < PRISM_GRID_N) {
                loc = vox_to_id[src_vox];
                if (loc >= 0 && sub_cell_owner(&pool[src_vox]) == 1u) col1_mask |= (1u << (uint32_t)k);
            }
            pack_src_slot(&nd, k, (loc >= 0) ? (uint32_t)loc : 0xFFFFu);
        }

        nd.layout_meta = (bid & 511u)
                       | ((lid & 7u) << 9u)
                       | (((uint32_t)gx & 31u) << 12u)
                       | ((out_ax & 15u) << 17u)
                       | (((uint32_t)(col1_blend ? 1u : 0u)) << 21u)
                       | ((col1_mask & 0x3FFu) << 22u);
        tmp[i] = nd;
    }

    uint32_t b_idx = b->sub_block_count;
    uint32_t n_off = b->sub_node_count;
    b->sub_blocks = (PrismSubBlock *)realloc(b->sub_blocks, (size_t)(b_idx + 1u)  * sizeof(PrismSubBlock));
    b->sub_nodes  = (PrismSubNode  *)realloc(b->sub_nodes,  (size_t)(n_off + cnt) * sizeof(PrismSubNode));

    PrismSubBlock blk;
    memset(&blk, 0, sizeof(blk));
    memcpy(blk.centroid, centroid, sizeof(blk.centroid));
    memcpy(blk.var,      var,      sizeof(blk.var));
    blk.neuron_offset = n_off;
    blk.neuron_count  = cnt;
    blk.epoch_born    = epoch_born;
    blk.out_mask      = out_mask;

    b->sub_blocks[b_idx] = blk;
    memcpy(b->sub_nodes + n_off, tmp, (size_t)cnt * sizeof(PrismSubNode));
    b->sub_block_count++;
    b->sub_node_count += cnt;
    b->header.feature_mask |= (PRISM_FEAT_SUBCORTEX_CSR | PRISM_FEAT_THALAMUS_LOCK);

    free(tmp); free(vox_list); free(vox_to_id);
    return (int)cnt;
}

int prism_subcortex_upgrade_pnv(const char *in_path, const char *out_path, uint32_t fallback_seed) {
    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, PRISM_GRID_N * sizeof(NeuroMetaCluster));
    uint32_t *dna          = (uint32_t *)calloc(PRISM_GRID_N * 2u, sizeof(uint32_t));
    if (!pool || !dna) { free(pool); free(dna); return 0; }
    memset(pool, 0, PRISM_GRID_N * sizeof(NeuroMetaCluster));

    NeuroStats st = {0};
    PrismRawStats raw = {0};
    uint32_t age = 0u, lseed = fallback_seed;
    int has_raw = 0, has_dna = 0;
    uint8_t sex = 0u, gen = 0u;

    if (!prism_pnv_load(in_path, pool, &st, &age, &raw, &has_raw, dna, &has_dna, &sex, &gen, &lseed)) {
        free(pool); free(dna);
        return 0;
    }

    PrismBrain b;
    memset(&b, 0, sizeof(b));
    memcpy(b.header.magic, PRISM_CHUNK_MAGIC, 4);
    b.header.abi_version  = PRISM_ABI_VER;
    b.header.bio_sex      = sex;
    b.header.generation   = gen;
    b.header.lineage_seed = lseed ? lseed : fallback_seed;
    b.age_steps           = age;
    b.probe_samples       = raw.probe_samples ? raw.probe_samples : 32u;
    memcpy(b.raw_mean, raw.ema_mean, sizeof(b.raw_mean));
    memcpy(b.raw_var,  raw.ema_var,  sizeof(b.raw_var));

    // Sensory bus centroids: [dSolid*0.1, fField, emit0.w, emit1.w, wa0..3]
    float c0[8] = { 0.35f, 0.0f, 1.0f,  0.00f, 0.0f, 0.0f, 0.0f, 0.0f };
    float v0[8] = { 0.35f, 0.25f, 0.20f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f };
    float c1[8] = { 0.35f, 0.0f, 1.0f, -1.15f, 0.0f, 0.0f, 0.0f, 0.0f };
    float v1[8] = { 0.35f, 0.25f, 0.20f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f };

    uint32_t col1_cnt = 0u, neo_cog_cnt = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        uint32_t r = pool[i].flags_role & 3u;
        if (!r || r == ROLE_OUTPUT) continue;
        uint32_t own = sub_cell_owner(&pool[i]);
        if (own == 1u) col1_cnt++;
        else if (own >= 2u) neo_cog_cnt++;
    }

    int n0 = crystallize_block(&b, pool, (1u << 0), 0, c0, v0, 0u, 0x003Fu);
    int n1 = (col1_cnt > 0u) ? crystallize_block(&b, pool, (1u << 0) | (1u << 1), 1, c1, v1, 1u, 0x003Fu) : 0;

    if (neo_cog_cnt > 0u) {
        uint32_t cap = neo_cog_cnt + 16u;
        b.neo_voxels = (PrismNeoVoxel *)calloc(cap, sizeof(PrismNeoVoxel));
        uint32_t w = 0u;
        for (uint32_t i = 0u; i < PRISM_GRID_N && w < cap; ++i) {
            uint32_t x = i & 31u, y = (i >> 5u) & 31u, z = (i >> 10u) & 31u;
            uint32_t r = pool[i].flags_role & 3u;
            int take = 0;
            if (r == ROLE_OUTPUT) take = 1;
            else if ((r == ROLE_RELAY || r == ROLE_INPUT) && sub_cell_owner(&pool[i]) >= 2u) take = 1;
            else if (x == 13u && y >= 14u && y <= 16u && z >= 15u && z <= 16u) {
                if (pool[i].w_local_packed | pool[i].w_lat_lo | pool[i].w_lat_hi |
                    pool[i].axon_dst0 | pool[i].axon_dst1 | pool[i].seed_hash) take = 1;
            }
            if (!take) continue;
            b.neo_voxels[w].voxel_idx = i;
            b.neo_voxels[w].dna_lo    = dna[2u * i];
            b.neo_voxels[w].dna_hi    = dna[2u * i + 1u];
            memcpy(b.neo_voxels[w].cell_words, &pool[i], sizeof(NeuroMetaCluster));
            w++;
        }
        b.neo_vox_count = w;
    }

    int rc = prism_chunk_save_pnv(out_path, &b);
    printf("[SUBCORTEX UPGRADE] %s -> %s | SubBlocks=%u (B0:%d, B1:%d, SubNodes=%u) | NeoVoxels=%u | %s\n",
           in_path, out_path, b.sub_block_count, n0, n1, b.sub_node_count,
           b.neo_vox_count, (rc == 0) ? "PASS" : "FAIL");

    prism_brain_free(&b);
    free(pool); free(dna);
    return (rc == 0) ? 1 : 0;
}

int prism_subcortex_test_chunk_skip(const char *pnv_path) {
    char tmp_path[512];
    snprintf(tmp_path, sizeof(tmp_path), "%s.skip_test.pnv", pnv_path);

    FILE *src = fopen(pnv_path, "rb");
    FILE *dst = fopen(tmp_path, "wb");
    if (!src || !dst) { if (src) fclose(src); if (dst) fclose(dst); return 0; }
    uint8_t buf[4096];
    size_t nr;
    while ((nr = fread(buf, 1, sizeof(buf), src)) > 0) fwrite(buf, 1, nr, dst);
    fclose(src); fclose(dst);

    FILE *f = fopen(tmp_path, "r+b");
    if (!f) return 0;
    PrismFileHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, f) != 1) { fclose(f); return 0; }
    uint8_t dummy[64];
    for (int i = 0; i < 64; ++i) dummy[i] = (uint8_t)(0xA0 ^ i);
    PrismChunkHeader ch;
    memcpy(ch.tag, "HSRC", 4);
    ch.version   = 900u;
    ch.byte_size = sizeof(dummy);
    ch.crc32     = prism_crc32(dummy, sizeof(dummy));
    fseek(f, 0, SEEK_END);
    fwrite(&ch, sizeof(ch), 1, f);
    fwrite(dummy, 1, sizeof(dummy), f);
    hdr.chunk_count++;
    fseek(f, 0, SEEK_SET);
    fwrite(&hdr, sizeof(hdr), 1, f);
    fclose(f);

    PrismBrain b1, b2;
    int r1 = prism_chunk_load_pnv(pnv_path, &b1);
    int r2 = prism_chunk_load_pnv(tmp_path, &b2);
    int ok = (r1 == 0 && r2 == 0
              && b2.skipped_unknown_chunks == 1u
              && b1.sub_node_count   == b2.sub_node_count
              && b1.sub_block_count  == b2.sub_block_count
              && b1.neo_active_count == b2.neo_active_count);
    printf("[CHUNK SKIP TEST] Loaded=%s | SkippedUnknown=%u | SubBlocks=%u | SubNodes=%u | %s\n",
           (r2 == 0) ? "OK" : "FAIL", b2.skipped_unknown_chunks,
           b2.sub_block_count, b2.sub_node_count, ok ? "100% PASS" : "FAIL");
    prism_brain_free(&b1);
    prism_brain_free(&b2);
    remove(tmp_path);
    return ok;
}

int prism_subcortex_bench(PrismVkCtx *vk, const char *pnv_path) {
    PrismBrain b;
    if (prism_chunk_load_pnv(pnv_path, &b) != 0 || b.sub_block_count == 0u || b.sub_node_count == 0u) {
        fprintf(stderr, "[SUBCORTEX BENCH] Cannot load Subcortex from %s\n", pnv_path);
        return 0;
    }

    VkDeviceSize szBlk = (VkDeviceSize)b.sub_block_count * sizeof(PrismSubBlock);
    VkDeviceSize szNod = (VkDeviceSize)b.sub_node_count  * sizeof(PrismSubNode);
    VkDeviceSize szCtr = sizeof(PrismCtrlIndirect);
    VkDeviceSize szHot = (VkDeviceSize)b.sub_node_count * sizeof(uint32_t);
    VkDeviceSize szMem = (VkDeviceSize)b.sub_node_count * sizeof(float);
    VkDeviceSize szOut = 64u * sizeof(float);

    VkBuffer bBlk, bNod, bCtr, bHot, bMem, bOut;
    VkDeviceMemory mBlk, mNod, mCtr, mHot, mMem, mOut;
    VkMemoryPropertyFlags hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

    prism_vk_create_buf(vk->dev, vk->pd, szBlk, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &bBlk, &mBlk);
    prism_vk_create_buf(vk->dev, vk->pd, szNod, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &bNod, &mNod);
    prism_vk_create_buf(vk->dev, vk->pd, szCtr, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &bCtr, &mCtr);
    prism_vk_create_buf(vk->dev, vk->pd, szHot, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &bHot, &mHot);
    prism_vk_create_buf(vk->dev, vk->pd, szMem, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &bMem, &mMem);
    prism_vk_create_buf(vk->dev, vk->pd, szOut, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &bOut, &mOut);

    void *p;
    vkMapMemory(vk->dev, mBlk, 0, szBlk, 0, &p); memcpy(p, b.sub_blocks, szBlk); vkUnmapMemory(vk->dev, mBlk);
    vkMapMemory(vk->dev, mNod, 0, szNod, 0, &p); memcpy(p, b.sub_nodes,  szNod); vkUnmapMemory(vk->dev, mNod);
    vkMapMemory(vk->dev, mCtr, 0, szCtr, 0, &p); memset(p, 0, szCtr);            vkUnmapMemory(vk->dev, mCtr);
    vkMapMemory(vk->dev, mHot, 0, szHot, 0, &p); memset(p, 0, szHot);            vkUnmapMemory(vk->dev, mHot);
    vkMapMemory(vk->dev, mMem, 0, szMem, 0, &p); memset(p, 0, szMem);            vkUnmapMemory(vk->dev, mMem);

    vk->body[0].pos_yaw[0] = 0.0f; vk->body[0].pos_yaw[1] = 0.0f; vk->body[0].pos_yaw[2] = 0.0f;
    vk->body[0].emit0[3] = 1.0f;
    vk->body[0].emit1[3] = 0.0f;

    VkDescriptorSetLayoutBinding bTh[2], bSub[6];
    for (uint32_t i = 0u; i < 2u; ++i) bTh[i]  = (VkDescriptorSetLayoutBinding){ i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };
    for (uint32_t i = 0u; i < 6u; ++i) bSub[i] = (VkDescriptorSetLayoutBinding){ i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };

    VkDescriptorSetLayout dslTh, dslSub;
    VkDescriptorSetLayoutCreateInfo ciTh  = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 2, .pBindings = bTh  };
    VkDescriptorSetLayoutCreateInfo ciSub = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 6, .pBindings = bSub };
    vkCreateDescriptorSetLayout(vk->dev, &ciTh,  NULL, &dslTh);
    vkCreateDescriptorSetLayout(vk->dev, &ciSub, NULL, &dslSub);

    VkDescriptorSetLayout slTh[2]  = { dslTh,  vk->dslBus };
    VkDescriptorSetLayout slSub[2] = { dslSub, vk->dslBus };
    VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 16u };
    VkPipelineLayout plTh, plSub;
    VkPipelineLayoutCreateInfo plciTh  = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = slTh,  .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
    VkPipelineLayoutCreateInfo plciSub = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = slSub, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
    vkCreatePipelineLayout(vk->dev, &plciTh,  NULL, &plTh);
    vkCreatePipelineLayout(vk->dev, &plciSub, NULL, &plSub);

    VkShaderModule smTh  = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/thalamus_route.spv");
    VkShaderModule smSub = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/subcortex_csr.spv");

    VkComputePipelineCreateInfo cpci[2] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = smTh,  .pName = "main" }, .layout = plTh  },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = smSub, .pName = "main" }, .layout = plSub }
    };
    VkPipeline pipes[2];
    vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes);

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 8 };
    VkDescriptorPool dp;
    VkDescriptorPoolCreateInfo dpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps };
    vkCreateDescriptorPool(vk->dev, &dpci, NULL, &dp);

    VkDescriptorSetLayout lays[2] = { dslTh, dslSub };
    VkDescriptorSet ds[2];
    VkDescriptorSetAllocateInfo dsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp, .descriptorSetCount = 2, .pSetLayouts = lays };
    vkAllocateDescriptorSets(vk->dev, &dsai, ds);

    VkDescriptorBufferInfo biTh[2]  = { {bBlk,0,szBlk}, {bCtr,0,szCtr} };
    VkDescriptorBufferInfo biSub[6] = { {bBlk,0,szBlk}, {bNod,0,szNod}, {bCtr,0,szCtr},
                                        {bHot,0,szHot}, {bMem,0,szMem}, {bOut,0,szOut} };
    VkWriteDescriptorSet wd[8];
    memset(wd, 0, sizeof(wd));
    for (uint32_t i = 0u; i < 2u; ++i) {
        wd[i] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds[0], .dstBinding = i, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biTh[i] };
    }
    for (uint32_t i = 0u; i < 6u; ++i) {
        wd[2u + i] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds[1], .dstBinding = i, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biSub[i] };
    }
    vkUpdateDescriptorSets(vk->dev, 8, wd, 0, NULL);

    VkMemoryBarrier bar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    const uint32_t STEPS = 1024u;

    vkResetCommandBuffer(vk->cmd, 0);
    vkBeginCommandBuffer(vk->cmd, &binfo);
    vkCmdResetQueryPool(vk->cmd, vk->qpool, 0, 2);
    vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, vk->qpool, 0);
    for (uint32_t s = 0u; s < STEPS; ++s) {
        struct { uint32_t bc, step; float tau, ema; } tpc = { b.sub_block_count, s, 0.15f, 0.88f };
        VkDescriptorSet ts[2] = { ds[0], vk->dsBus };
        vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[0]);
        vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, plTh, 0, 2, ts, 0, NULL);
        vkCmdPushConstants(vk->cmd, plTh, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(tpc), &tpc);
        vkCmdDispatch(vk->cmd, 1, 1, 1);
        vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &bar, 0, NULL, 0, NULL);

        struct { uint32_t stride, write_motors, p0, p1; } spc = { b.sub_node_count, 1u, 0u, 0u };
        VkDescriptorSet ss[2] = { ds[1], vk->dsBus };
        vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[1]);
        vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, plSub, 0, 2, ss, 0, NULL);
        vkCmdPushConstants(vk->cmd, plSub, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(spc), &spc);
        vkCmdDispatch(vk->cmd, 1, b.sub_block_count, 1);
        vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &bar, 0, NULL, 0, NULL);
    }
    vkCmdWriteTimestamp(vk->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk->qpool, 1);
    vkEndCommandBuffer(vk->cmd);

    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE);
    vkQueueWaitIdle(vk->queue);

    uint64_t ts[2] = {0, 0};
    vkGetQueryPoolResults(vk->dev, vk->qpool, 0, 2, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
    double ms_per_step = ((double)(ts[1] - ts[0]) * vk->tsPeriodNs * 1e-6) / (double)STEPS;

    PrismCtrlIndirect ctrl_out;
    vkMapMemory(vk->dev, mCtr, 0, szCtr, 0, &p); memcpy(&ctrl_out, p, szCtr); vkUnmapMemory(vk->dev, mCtr);
    float out_u[16];
    vkMapMemory(vk->dev, mOut, 0, 64, 0, &p); memcpy(out_u, p, 64); vkUnmapMemory(vk->dev, mOut);
    uint32_t bad = 0u;
    for (int i = 0; i < 6; ++i) if (!isfinite(out_u[i])) bad++;

    printf("[SUBCORTEX BENCH] %s | Blocks=%u | SubNodes=%u | ThalamusW=[%.2f,%.2f] (Lock=%u) | GPU=%.4f ms/pstep | NaN=%u | %s\n",
           pnv_path, b.sub_block_count, b.sub_node_count,
           ctrl_out.thalamus_w[0], ctrl_out.thalamus_w[1],
           (ctrl_out.feature_flags >> 31u) & 1u, ms_per_step, bad,
           (bad == 0u && ms_per_step <= 0.40) ? "100% PASS" : "CHECK");

    vkDestroyDescriptorPool(vk->dev, dp, NULL);
    vkDestroyPipeline(vk->dev, pipes[0], NULL); vkDestroyPipeline(vk->dev, pipes[1], NULL);
    vkDestroyShaderModule(vk->dev, smTh, NULL); vkDestroyShaderModule(vk->dev, smSub, NULL);
    vkDestroyPipelineLayout(vk->dev, plTh, NULL); vkDestroyPipelineLayout(vk->dev, plSub, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, dslTh, NULL); vkDestroyDescriptorSetLayout(vk->dev, dslSub, NULL);
    vkDestroyBuffer(vk->dev, bBlk, NULL); vkFreeMemory(vk->dev, mBlk, NULL);
    vkDestroyBuffer(vk->dev, bNod, NULL); vkFreeMemory(vk->dev, mNod, NULL);
    vkDestroyBuffer(vk->dev, bCtr, NULL); vkFreeMemory(vk->dev, mCtr, NULL);
    vkDestroyBuffer(vk->dev, bHot, NULL); vkFreeMemory(vk->dev, mHot, NULL);
    vkDestroyBuffer(vk->dev, bMem, NULL); vkFreeMemory(vk->dev, mMem, NULL);
    vkDestroyBuffer(vk->dev, bOut, NULL); vkFreeMemory(vk->dev, mOut, NULL);
    prism_brain_free(&b);
    return (bad == 0u);
}
