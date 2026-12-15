#define _POSIX_C_SOURCE 200809L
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

#define VK_CHECK(x) do { VkResult vk_err_ = (x); if (vk_err_ != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at %s:%d\n", vk_err_, __FILE__, __LINE__); exit(1); } } while (0)

static uint32_t flat_idx(uint32_t x, uint32_t y, uint32_t z) { return x + (y << 5u) + (z << 10u); }

static uint32_t hash32_u(uint32_t x) {
    x ^= x >> 16u; x *= 0x7FEB352Du;
    x ^= x >> 15u; x *= 0x846CA68Bu;
    x ^= x >> 16u;
    return x;
}

static uint32_t pack_eye_gene(float az_rad, float el_rad, uint32_t mode, uint32_t anchor) {
    int32_t az = (int32_t)lroundf((az_rad / 2.35f) * 127.0f);
    int32_t el = (int32_t)lroundf((el_rad / 1.25f) * 127.0f);
    if (az < -127) az = -127; if (az > 127) az = 127;
    if (el < -127) el = -127; if (el > 127) el = 127;
    return (uint32_t)(az & 0xFF) | ((uint32_t)(el & 0xFF) << 8u) |
           ((mode & 1u) << 16u) | ((anchor & 1u) << 17u);
}

static uint32_t seed_blind_organism(NeuroMetaCluster *pool, uint32_t seed) {
    memset(pool, 0, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    uint32_t active = 0u;

    static const float INIT_ANGLES[12][2] = {
        { 0.00f,  0.00f}, {-0.30f,  0.00f}, { 0.30f,  0.00f}, { 0.00f,  0.30f},
        { 0.00f, -0.30f}, {-0.75f,  0.00f}, { 0.75f,  0.00f}, {-0.55f,  0.40f},
        { 0.55f,  0.40f}, {-0.55f, -0.40f}, { 0.55f, -0.40f}, { 1.40f,  0.00f}
    };
    for (uint32_t i = 0u; i < 12u; ++i) {
        uint32_t x = 6u, y = 12u + (i & 3u) * 2u, z = 12u + (i >> 2u) * 3u;
        uint32_t id = flat_idx(x, y, z);
        uint32_t h = hash32_u(seed ^ (i * 0x9E3779B9u));
        uint32_t gene = pack_eye_gene(INIT_ANGLES[i][0], INIT_ANGLES[i][1], i & 1u, 1u);
        gene |= ((h >> 10u) & 63u) << 18u;
        pool[id].flags_role     = ROLE_INPUT;
        pool[id].w_local_packed = gene;
        pool[id].w_lat_lo       = 0x00000018u;
        pool[id].w_lat_hi       = 0u;
        pool[id].energy         = 1.0f;
        pool[id].axon_dst0      = 0xFFFFFFFFu;
        pool[id].axon_dst1      = 0xFFFFFFFFu;
        pool[id].seed_hash      = h | 1u;
        active++;
    }

    for (uint32_t x = 7u; x <= 11u; ++x) {
        for (uint32_t y = 13u; y <= 17u; ++y) {
            for (uint32_t z = 13u; z <= 17u; ++z) {
                uint32_t id = flat_idx(x, y, z);
                uint32_t h  = hash32_u(seed ^ (id * 0x9E3779B9u));
                if ((h & 3u) == 0u || ((y == 14u || y == 16u) && (z == 15u || z == 16u))) {
                    pool[id].flags_role     = ROLE_RELAY;
                    pool[id].energy         = 0.90f;
                    pool[id].w_lat_lo       = ((h & 1u) != 0u) ? 0x10F010F0u : 0xF010F010u;
                    pool[id].w_lat_hi       = ((h & 2u) != 0u) ? 0xF01010F0u : 0x10F0F010u;
                    pool[id].w_local_packed = ((h & 1u) != 0u) ? 0x00006969u : 0x00009696u;
                    pool[id].active_mask    = 0xFFu;
                    pool[id].axon_dst0      = 0xFFFFFFFFu;
                    pool[id].axon_dst1      = 0xFFFFFFFFu;
                    pool[id].seed_hash      = h | 1u;
                    active++;
                }
            }
        }
    }

    for (uint32_t y = 14u; y <= 16u; ++y) {
        for (uint32_t z = 15u; z <= 16u; ++z) {
            uint32_t id = flat_idx(12u, y, z);
            uint32_t h  = hash32_u(seed ^ (id * 747796405u));
            pool[id].flags_role     = ROLE_OUTPUT;
            pool[id].energy         = 1.0f;
            pool[id].w_local_packed = ((z & 1u) == 1u) ? 0x00005555u : 0x00005A5Au;
            pool[id].active_mask    = 0xFFu;
            pool[id].axon_dst0      = 0xFFFFFFFFu;
            pool[id].axon_dst1      = 0xFFFFFFFFu;
            pool[id].seed_hash      = h | 1u;
            active++;
        }
    }
    return active;
}

int prism_neuro_init(PrismNeuroCore *nc, PrismVkCtx *vk, VkDescriptorSetLayout dslBus,
                     uint32_t max_clusters, uint32_t seed, const char *load_brain_path,
                     uint32_t *out_lifetime_steps, int *out_loaded) {
    memset(nc, 0, sizeof(*nc));
    nc->max_clusters = max_clusters;

    nc->poolSz       = (VkDeviceSize)PRISM_GRID_N * sizeof(NeuroMetaCluster);
    nc->swarmPoolSz  = nc->poolSz * PRISM_SWARM_N;
    nc->hotSz        = (VkDeviceSize)PRISM_GRID_N * sizeof(uint32_t);
    nc->swarmHotSz   = nc->hotSz * PRISM_SWARM_N;
    nc->swarmCacheSz = (VkDeviceSize)PRISM_SWARM_GRID_N * sizeof(StepCacheNode);
    nc->bricksSz     = (VkDeviceSize)PRISM_SWARM_MAX_BRICKS * sizeof(uint32_t);

    prism_vk_create_buf(vk->dev, vk->pd, nc->swarmPoolSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufA, &nc->memA);
    prism_vk_create_buf(vk->dev, vk->pd, nc->swarmPoolSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufB, &nc->memB);
    prism_vk_create_buf(vk->dev, vk->pd, nc->poolSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufBackup, &nc->memBackup);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(NeuroStats) * PRISM_SWARM_N,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &nc->bufStats, &nc->memStats);
    prism_vk_create_buf(vk->dev, vk->pd, nc->swarmPoolSz,
                        VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &nc->bufStage, &nc->memStage);
    prism_vk_create_buf(vk->dev, vk->pd, nc->bricksSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufActiveBricks, &nc->memActiveBricks);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(IndirectDispatchBuf),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &nc->bufIndirect, &nc->memIndirect);
    prism_vk_create_buf(vk->dev, vk->pd, nc->swarmHotSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufHotA, &nc->memHotA);
    prism_vk_create_buf(vk->dev, vk->pd, nc->swarmHotSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufHotB, &nc->memHotB);
    prism_vk_create_buf(vk->dev, vk->pd, nc->swarmCacheSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufStepCache, &nc->memStepCache);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(PrismRawStats),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &nc->bufRawStats, &nc->memRawStats);
    VkDeviceSize dnaSz = (VkDeviceSize)PRISM_SWARM_N * PRISM_GRID_N * sizeof(uint32_t) * 2u;
    prism_vk_create_buf(vk->dev, vk->pd, dnaSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &nc->bufDna, &nc->memDna);
    prism_vk_create_buf(vk->dev, vk->pd, dnaSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                        &nc->bufDnaTmp, &nc->memDnaTmp);

    nc->rtrlSz    = (VkDeviceSize)PRISM_SWARM_N * PRISM_GRID_N * sizeof(uint32_t) * 2u; /* 4x fp16 = 8B/cell */
    nc->pcStatsSz = (VkDeviceSize)PRISM_SWARM_N * PRISM_GRID_N * sizeof(float) * 4u;    /* e_fast,e_slow,mu,var */
    prism_vk_create_buf(vk->dev, vk->pd, nc->rtrlSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufRtrl, &nc->memRtrl);
    prism_vk_create_buf(vk->dev, vk->pd, nc->pcStatsSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufPcStats, &nc->memPcStats);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_SWARM_N * 2048u * sizeof(uint32_t),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufActiveVoxels, &nc->memActiveVoxels);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_SWARM_N * sizeof(uint32_t),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &nc->bufActiveCounts, &nc->memActiveCounts);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_SWARM_GRID_N * sizeof(uint32_t),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufVoxToLocal, &nc->memVoxToLocal);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_SWARM_N * PRISM_NEO_DENSE_CAP * sizeof(PrismDenseNeoCore),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufDenseNodes, &nc->memDenseNodes);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_SWARM_N * 6u * sizeof(PrismDenseMotorM2),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufDenseM2, &nc->memDenseM2);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_SWARM_N * PRISM_NEO_DENSE_CAP * sizeof(PrismDenseNeoDyn),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufDenseDyn, &nc->memDenseDyn);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_SWARM_N * PRISM_NEO_DENSE_EYES_CAP * sizeof(PrismDenseEye),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufDenseEyes, &nc->memDenseEyes);
    prism_vk_create_buf(vk->dev, vk->pd, (VkDeviceSize)PRISM_SWARM_N * sizeof(uint32_t),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &nc->bufDenseEyeCounts, &nc->memDenseEyeCounts);
    void *pAC = NULL;
    VK_CHECK(vkMapMemory(vk->dev, nc->memActiveCounts, 0, (VkDeviceSize)PRISM_SWARM_N * sizeof(uint32_t), 0, &pAC));
    nc->activeCounts = (uint32_t *)pAC;
    memset(nc->activeCounts, 0, sizeof(uint32_t) * PRISM_SWARM_N);

    void *pSt, *pInd, *pStg, *pRaw, *pDna;
    VK_CHECK(vkMapMemory(vk->dev, nc->memStats,    0, sizeof(NeuroStats) * PRISM_SWARM_N, 0, &pSt));
    VK_CHECK(vkMapMemory(vk->dev, nc->memIndirect, 0, sizeof(IndirectDispatchBuf),        0, &pInd));
    VK_CHECK(vkMapMemory(vk->dev, nc->memStage,    0, nc->swarmPoolSz,                    0, &pStg));
    VK_CHECK(vkMapMemory(vk->dev, nc->memRawStats, 0, sizeof(PrismRawStats),              0, &pRaw));
    VK_CHECK(vkMapMemory(vk->dev, nc->memDna,      0, dnaSz,                              0, &pDna));
    nc->st     = (NeuroStats *)pSt;
    nc->ind    = (IndirectDispatchBuf *)pInd;
    nc->pStage = (NeuroMetaCluster *)pStg;
    nc->rawSt  = (PrismRawStats *)pRaw;
    nc->dna    = (uint32_t *)pDna;
    nc->gest_alpha_q16 = 0u;
    nc->bio_sex = 0u;
    nc->generation = 0u;
    nc->gamete_chrom = 0u;
    nc->lineage_seed = seed;
    memset(nc->dna,   0, (size_t)dnaSz);
    memset(nc->st,    0, sizeof(NeuroStats) * PRISM_SWARM_N);
    memset(nc->ind,   0, sizeof(IndirectDispatchBuf));
    memset(nc->rawSt, 0, sizeof(PrismRawStats));
    nc->ind->y = 1u;
    nc->ind->z = 1u;

    uint32_t lifetime = 0u;
    int loaded = 0, has_raw = 0, has_dna = 0;
    uint32_t *b7_critic_w = NULL;
    PrismWish *b7_wishes  = NULL;
    uint32_t  b7_wish_n   = 0u;
    int       has_b7_codebook = 0;
    PrismCodebook b7_codebook;
    memset(&b7_codebook, 0, sizeof(b7_codebook));
    int b7_has_exec = 0;
    PrismExecState b7_exec;
    memset(&b7_exec, 0, sizeof(b7_exec));
    PrismNeoVoxel *b7_dormant_voxels = NULL;
    uint32_t  b7_dormant_n = 0u;
    int is_prs7 = 0;
    if (load_brain_path) {
        FILE *fp7 = fopen(load_brain_path, "rb");
        if (fp7) {
            char m4[4] = {0};
            if (fread(m4, 1, 4, fp7) == 4 && memcmp(m4, PRISM_CHUNK_MAGIC, 4) == 0) is_prs7 = 1;
            fclose(fp7);
        }
    }
    if (is_prs7) {
        PrismBrain b7;
        if (prism_chunk_load_pnv(load_brain_path, &b7) == 0 && b7.sub_block_count > 0u && b7.sub_node_count > 0u) {
            loaded = 1;
            lifetime = b7.age_steps;
            nc->bio_sex      = b7.header.bio_sex;
            nc->generation   = b7.header.generation;
            nc->lineage_seed = b7.header.lineage_seed;
            nc->st[0].nan_count    = 0u;
            memcpy(nc->rawSt->ema_mean, b7.raw_mean, sizeof(b7.raw_mean));
            memcpy(nc->rawSt->ema_var,  b7.raw_var,  sizeof(b7.raw_var));
            nc->rawSt->probe_samples = b7.probe_samples ? b7.probe_samples : 32u;
            memset(nc->pStage, 0, nc->swarmPoolSz);
            if (b7.neo_vox_count > 0u && b7.neo_voxels) {
                uint32_t b0_off = b7.sub_blocks[0].neuron_offset;
                uint32_t b0_cnt = b7.sub_blocks[0].neuron_count;
                for (uint32_t i = 0u; i < b0_cnt; ++i) {
                    const PrismSubNode *nd = &b7.sub_nodes[b0_off + i];
                    uint32_t vox = nd->extra_meta >> 16u;
                    uint32_t r   = nd->flags_role & 3u;
                    if (vox < PRISM_GRID_N && r != ROLE_OUTPUT) {
                        nc->pStage[vox].flags_role = 128u | (r << 2u);
                        nc->pStage[vox].morph_y    = 0.20f;
                    }
                }
                uint32_t exact_active = 0u, exact_eyes = 0u;
                for (uint32_t i = 0u; i < b7.neo_vox_count; ++i) {
                    const PrismNeoVoxel *nv = &b7.neo_voxels[i];
                    uint32_t vox = nv->voxel_idx;
                    if (vox >= PRISM_GRID_N) continue;
                    memcpy(&nc->pStage[vox], nv->cell_words, sizeof(NeuroMetaCluster));
                    if (nc->dna) {
                        nc->dna[2u * vox]      = nv->dna_lo;
                        nc->dna[2u * vox + 1u] = nv->dna_hi;
                    }
                    uint32_t r = nc->pStage[vox].flags_role & 3u;
                    if (r != 0u) exact_active++;
                    if (r == ROLE_INPUT) {
                        exact_eyes++;
                        if ((nc->pStage[vox].active_mask >> 16u) & 1u) {
                            uint32_t domCh = 0u; float bestA = -1.0f;
                            for (int ch = 0; ch < 8; ++ch) {
                                uint32_t w = (ch < 4) ? nc->pStage[vox].w_lat_lo : nc->pStage[vox].w_lat_hi;
                                int8_t kq = (int8_t)((w >> ((ch & 3) * 8)) & 0xFFu);
                                float kf = (float)kq / 127.0f;
                                nc->rawSt->coverage[ch] += kf * kf;
                                if (fabsf(kf) > bestA) { bestA = fabsf(kf); domCh = (uint32_t)ch; }
                            }
                            nc->rawSt->born_per_ch[domCh] += 16u;
                        }
                    }
                }
                nc->st[0].active_count = exact_active;
                nc->st[0].eye_count    = exact_eyes;
                for (uint32_t i = 1u; i < PRISM_SWARM_N; ++i) {
                    memcpy(nc->pStage + (size_t)i * PRISM_GRID_N, nc->pStage, nc->poolSz);
                    if (nc->dna) memcpy(nc->dna + (size_t)i * PRISM_GRID_N * 2u, nc->dna, sizeof(uint32_t) * 2u * PRISM_GRID_N);
                    nc->st[i] = nc->st[0];
                }
            } else {
                nc->st[0].active_count = b7.sub_node_count;
                for (uint32_t i = 1u; i < PRISM_SWARM_N; ++i) nc->st[i] = nc->st[0];
            }

            VkDeviceSize szBlk = (VkDeviceSize)b7.sub_block_count * sizeof(PrismSubBlock);
            VkDeviceSize szNod = (VkDeviceSize)b7.sub_node_count  * sizeof(PrismSubNode);
            nc->sub_blocks_cpu = malloc(szBlk);
            nc->sub_nodes_cpu  = malloc(szNod);
            if (nc->sub_blocks_cpu) memcpy(nc->sub_blocks_cpu, b7.sub_blocks, szBlk);
            if (nc->sub_nodes_cpu)  memcpy(nc->sub_nodes_cpu,  b7.sub_nodes,  szNod);
            VkDeviceSize szCtr = sizeof(PrismCtrlIndirect);
            VkDeviceSize szHot = (VkDeviceSize)PRISM_SWARM_N * b7.sub_node_count * sizeof(uint32_t);
            VkDeviceSize szMem = (VkDeviceSize)PRISM_SWARM_N * b7.sub_node_count * sizeof(float);
            VkDeviceSize szOut = (VkDeviceSize)PRISM_SWARM_N * 64u * sizeof(float);
            VkMemoryPropertyFlags hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            VkBufferUsageFlags su = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;

            prism_vk_create_buf(vk->dev, vk->pd, szBlk, su, hv, &nc->bufSubBlocks, &nc->memSubBlocks);
            prism_vk_create_buf(vk->dev, vk->pd, szNod, su, hv, &nc->bufSubNodes,  &nc->memSubNodes);
            prism_vk_create_buf(vk->dev, vk->pd, szCtr, su, hv, &nc->bufSubCtrl,   &nc->memSubCtrl);
            prism_vk_create_buf(vk->dev, vk->pd, szHot, su, hv, &nc->bufSubHot,    &nc->memSubHot);
            prism_vk_create_buf(vk->dev, vk->pd, szMem, su, hv, &nc->bufSubMem,    &nc->memSubMem);
            prism_vk_create_buf(vk->dev, vk->pd, szOut, su, hv, &nc->bufSubOut,    &nc->memSubOut);

            void *pm = NULL;
            vkMapMemory(vk->dev, nc->memSubBlocks, 0, szBlk, 0, &pm); memcpy(pm, b7.sub_blocks, szBlk); vkUnmapMemory(vk->dev, nc->memSubBlocks);
            vkMapMemory(vk->dev, nc->memSubNodes,  0, szNod, 0, &pm); memcpy(pm, b7.sub_nodes,  szNod); vkUnmapMemory(vk->dev, nc->memSubNodes);
            vkMapMemory(vk->dev, nc->memSubCtrl,   0, szCtr, 0, &nc->pSubCtrl); memset(nc->pSubCtrl, 0, szCtr);
            vkMapMemory(vk->dev, nc->memSubHot,    0, szHot, 0, &pm); memset(pm, 0, szHot); vkUnmapMemory(vk->dev, nc->memSubHot);
            vkMapMemory(vk->dev, nc->memSubMem,    0, szMem, 0, &pm); memset(pm, 0, szMem); vkUnmapMemory(vk->dev, nc->memSubMem);
            vkMapMemory(vk->dev, nc->memSubOut,    0, szOut, 0, &pm); memset(pm, 0, szOut); vkUnmapMemory(vk->dev, nc->memSubOut);

            VkDescriptorSetLayoutBinding bTh[2], bSub[8];
            for (uint32_t i = 0u; i < 2u; ++i) bTh[i]  = (VkDescriptorSetLayoutBinding){ i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };
            for (uint32_t i = 0u; i < 8u; ++i) bSub[i] = (VkDescriptorSetLayoutBinding){ i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };
            VkDescriptorSetLayoutCreateInfo ciTh  = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 2, .pBindings = bTh  };
            VkDescriptorSetLayoutCreateInfo ciSub = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 8, .pBindings = bSub };
            VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &ciTh,  NULL, &nc->dslThalamus));
            VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &ciSub, NULL, &nc->dslSubcortex));

            VkDescriptorSetLayout slTh[2]  = { nc->dslThalamus,  dslBus };
            VkDescriptorSetLayout slSub[2] = { nc->dslSubcortex, dslBus };
            VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 16u };
            VkPipelineLayoutCreateInfo plciTh  = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = slTh,  .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
            VkPipelineLayoutCreateInfo plciSub = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = slSub, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
            VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciTh,  NULL, &nc->plThalamus));
            VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciSub, NULL, &nc->plSubcortex));

            nc->smThalamus  = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/thalamus_route.spv");
            nc->smSubcortex = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/subcortex_csr.spv");
            VkComputePipelineCreateInfo cpci[2] = {
                { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smThalamus,  .pName = "main" }, .layout = nc->plThalamus  },
                { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smSubcortex, .pName = "main" }, .layout = nc->plSubcortex }
            };
            VkPipeline pipes[2];
            VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));
            nc->pipeThalamus  = pipes[0];
            nc->pipeSubcortex = pipes[1];

            VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 10 };
            VkDescriptorPoolCreateInfo dpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps };
            VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &nc->dpSubcortex));

            VkDescriptorSetLayout lays[2] = { nc->dslThalamus, nc->dslSubcortex };
            VkDescriptorSet ds[2];
            VkDescriptorSetAllocateInfo dsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = nc->dpSubcortex, .descriptorSetCount = 2, .pSetLayouts = lays };
            VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, ds));
            nc->dsThalamus  = ds[0];
            nc->dsSubcortex = ds[1];

            VkDescriptorBufferInfo biTh[2]  = { {nc->bufSubBlocks,0,szBlk}, {nc->bufSubCtrl,0,szCtr} };
            VkDescriptorBufferInfo biSub[8] = { {nc->bufSubBlocks,0,szBlk}, {nc->bufSubNodes,0,szNod}, {nc->bufSubCtrl,0,szCtr},
                                                {nc->bufSubHot,0,szHot},    {nc->bufSubMem,0,szMem},   {nc->bufSubOut,0,szOut},
                                                {nc->bufHotA,0,nc->swarmHotSz}, {nc->bufHotB,0,nc->swarmHotSz} };
            VkWriteDescriptorSet wd[10];
            memset(wd, 0, sizeof(wd));
            for (uint32_t i = 0u; i < 2u; ++i) {
                wd[i] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = nc->dsThalamus, .dstBinding = i, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biTh[i] };
            }
            for (uint32_t i = 0u; i < 8u; ++i) {
                wd[2u + i] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = nc->dsSubcortex, .dstBinding = i, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &biSub[i] };
            }
            vkUpdateDescriptorSets(vk->dev, 10, wd, 0, NULL);

            nc->sub_enabled     = 1;
            nc->sub_block_count = b7.sub_block_count;
            nc->sub_node_count  = b7.sub_node_count;
            printf("[PRS7 LOAD] Awakened Subcortex <- %s | Blocks=%u | SubNodes=%u | NeoVoxels=%u | Sex=%s | Gen=%u | Age=%u\n",
                   load_brain_path, b7.sub_block_count, b7.sub_node_count, b7.neo_vox_count,
                   nc->bio_sex ? "XY Male" : "XX Female", nc->generation, lifetime);
            if (b7.has_critic && b7.critic_w) {
                b7_critic_w = b7.critic_w;
                b7.critic_w = NULL;
            }
            if (b7.wish_count > 0u && b7.wishes) {
                b7_wishes = b7.wishes;
                b7_wish_n = b7.wish_count;
                b7.wishes = NULL;
            }
            if (b7.has_codebook) {
                b7_codebook = b7.codebook;
                has_b7_codebook = 1;
            }
            if (b7.dormant_count > 0u && b7.dormant_voxels) {
                b7_dormant_voxels = b7.dormant_voxels;
                b7_dormant_n = b7.dormant_count;
                b7.dormant_voxels = NULL;
            }
            if (b7.has_exec) {
                b7_exec = b7.exec_state;
                b7_has_exec = 1;
            }
            prism_brain_free(&b7);
        }
    }
    if (!loaded && load_brain_path && prism_pnv_load(load_brain_path, nc->pStage, nc->st, &lifetime, nc->rawSt, &has_raw, nc->dna, &has_dna,
                                          &nc->bio_sex, &nc->generation, &nc->lineage_seed)) {
        loaded = 1;
        nc->st[0].nan_count = 0u;
        if (!has_dna) {
            for (uint32_t j = 0u; j < PRISM_GRID_N; ++j) {
                const NeuroMetaCluster *c = &nc->pStage[j];
                if ((c->flags_role & 3u) == ROLE_RELAY && ((c->w_local_packed >> 26u) & 3u) >= 2u) {
                    prism_seed_dna_from_op((c->flags_role >> 4u) & 7u, &nc->dna[2u * j], &nc->dna[2u * j + 1u]);
                }
            }
        }
        for (uint32_t i = 1u; i < PRISM_SWARM_N; ++i) {
            memcpy(nc->dna + (size_t)i * PRISM_GRID_N * 2u, nc->dna, sizeof(uint32_t) * 2u * PRISM_GRID_N);
        }
        if (!has_raw) {
            for (uint32_t j = 0u; j < PRISM_GRID_N; ++j) {
                const NeuroMetaCluster *c = &nc->pStage[j];
                if ((c->flags_role & 3u) == 2u && ((c->active_mask >> 16u) & 1u)) {
                    uint32_t domCh = 0u;
                    float bestA = -1.0f;
                    for (int ch = 0; ch < 8; ++ch) {
                        uint32_t w = (ch < 4) ? c->w_lat_lo : c->w_lat_hi;
                        int8_t kq = (int8_t)((w >> ((ch & 3) * 8)) & 0xFFu);
                        float kf = (float)kq / 127.0f;
                        nc->rawSt->coverage[ch] += kf * kf;
                        if (fabsf(kf) > bestA) { bestA = fabsf(kf); domCh = (uint32_t)ch; }
                    }
                    nc->rawSt->born_per_ch[domCh] += 16u;
                }
            }
        }
        for (uint32_t i = 1u; i < PRISM_SWARM_N; ++i) {
            memcpy(nc->pStage + (size_t)i * PRISM_GRID_N, nc->pStage, nc->poolSz);
            nc->st[i] = nc->st[0];
        }
    } else if (!loaded) {
        uint32_t init_active = seed_blind_organism(nc->pStage, seed);
        nc->st[0].active_count = init_active;
        nc->st[0].eye_count    = 12u;
        for (uint32_t i = 1u; i < PRISM_SWARM_N; ++i) {
            memcpy(nc->pStage + (size_t)i * PRISM_GRID_N, nc->pStage, nc->poolSz);
            nc->st[i] = nc->st[0];
        }
    }
    if (out_lifetime_steps) *out_lifetime_steps = lifetime;
    if (out_loaded) *out_loaded = loaded;

    /* Set 0: Neuro-Private (15 SSBO bindings shared across all neuro shaders) */
    VkDescriptorSetLayoutBinding bnd[15] = {
        {0,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {3,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {4,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {5,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {6,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {7,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {8,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {9,  VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {10, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {11, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {12, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {13, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {14, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 15, .pBindings = bnd
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslci, NULL, &nc->dslNeuro));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 30 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &dps
    };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &nc->dpNeuro));

    VkDescriptorSetLayout lays[2] = { nc->dslNeuro, nc->dslNeuro };
    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = nc->dpNeuro, .descriptorSetCount = 2, .pSetLayouts = lays
    };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, nc->dsNeuro));

    VkDescriptorBufferInfo biHA  = { nc->bufHotA, 0, nc->swarmHotSz };
    VkDescriptorBufferInfo biHB  = { nc->bufHotB, 0, nc->swarmHotSz };
    VkDescriptorBufferInfo biSC  = { nc->bufStepCache, 0, nc->swarmCacheSz };
    VkDescriptorBufferInfo biA   = { nc->bufA, 0, nc->swarmPoolSz };
    VkDescriptorBufferInfo biB   = { nc->bufB, 0, nc->swarmPoolSz };
    VkDescriptorBufferInfo biS   = { nc->bufStats, 0, sizeof(NeuroStats) * PRISM_SWARM_N };
    VkDescriptorBufferInfo biAB  = { nc->bufActiveBricks, 0, nc->bricksSz };
    VkDescriptorBufferInfo biInd = { nc->bufIndirect, 0, sizeof(IndirectDispatchBuf) };
    VkDescriptorBufferInfo biRaw = { nc->bufRawStats, 0, sizeof(PrismRawStats) };
    VkDescriptorBufferInfo biDna = { nc->bufDna, 0, dnaSz };
    VkDescriptorBufferInfo biDnaTmp = { nc->bufDnaTmp, 0, dnaSz };
    VkDescriptorBufferInfo biRtrl   = { nc->bufRtrl, 0, nc->rtrlSz };
    VkDescriptorBufferInfo biPcSt   = { nc->bufPcStats, 0, nc->pcStatsSz };
    VkDescriptorBufferInfo biAVox   = { nc->bufActiveVoxels, 0, (VkDeviceSize)PRISM_SWARM_N * 2048u * sizeof(uint32_t) };
    VkDescriptorBufferInfo biACnt   = { nc->bufActiveCounts, 0, (VkDeviceSize)PRISM_SWARM_N * sizeof(uint32_t) };
    VkDescriptorBufferInfo biV2L    = { nc->bufVoxToLocal,   0, (VkDeviceSize)PRISM_SWARM_GRID_N * sizeof(uint32_t) };
    VkDescriptorBufferInfo biDN     = { nc->bufDenseNodes,     0, (VkDeviceSize)PRISM_SWARM_N * PRISM_NEO_DENSE_CAP * sizeof(PrismDenseNeoCore) };
    VkDescriptorBufferInfo biDM2    = { nc->bufDenseM2,        0, (VkDeviceSize)PRISM_SWARM_N * 6u * sizeof(PrismDenseMotorM2) };
    VkDescriptorBufferInfo biDDyn   = { nc->bufDenseDyn,       0, (VkDeviceSize)PRISM_SWARM_N * PRISM_NEO_DENSE_CAP * sizeof(PrismDenseNeoDyn) };
    VkDescriptorBufferInfo biDEye   = { nc->bufDenseEyes,      0, (VkDeviceSize)PRISM_SWARM_N * PRISM_NEO_DENSE_EYES_CAP * sizeof(PrismDenseEye) };
    VkDescriptorBufferInfo biDECnt  = { nc->bufDenseEyeCounts, 0, (VkDeviceSize)PRISM_SWARM_N * sizeof(uint32_t) };

    VkDescriptorBufferInfo *infos0[15] = { &biHA, &biHB, &biSC, &biA, &biB, &biS, &biAB, &biInd, &biRaw, &biDna, &biDnaTmp, &biRtrl, &biPcSt, &biAVox, &biACnt };
    VkDescriptorBufferInfo *infos1[15] = { &biHB, &biHA, &biSC, &biA, &biB, &biS, &biAB, &biInd, &biRaw, &biDna, &biDnaTmp, &biRtrl, &biPcSt, &biAVox, &biACnt };
    VkWriteDescriptorSet wd[30];
    memset(wd, 0, sizeof(wd));
    for (uint32_t i = 0; i < 15; ++i) {
        wd[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wd[i].dstSet = nc->dsNeuro[0];
        wd[i].dstBinding = i;
        wd[i].descriptorCount = 1;
        wd[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        wd[i].pBufferInfo = infos0[i];

        wd[15 + i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wd[15 + i].dstSet = nc->dsNeuro[1];
        wd[15 + i].dstBinding = i;
        wd[15 + i].descriptorCount = 1;
        wd[15 + i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        wd[15 + i].pBufferInfo = infos1[i];
    }
    vkUpdateDescriptorSets(vk->dev, 30, wd, 0, NULL);

    VkDescriptorSetLayout setLaysBus[2] = { nc->dslNeuro, dslBus };
    VkPushConstantRange pcrN = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush) };
    VkPipelineLayoutCreateInfo plciN = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = setLaysBus,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrN
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciN, NULL, &nc->plHot));
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciN, NULL, &nc->plLearn));
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciN, NULL, &nc->plGrowth));

    prism_exec_init(nc, vk, b7_has_exec ? &b7_exec : NULL);
    prism_sys2_init(nc, vk, dslBus, b7_critic_w, b7_wishes, b7_wish_n);
    free(b7_critic_w);
    free(b7_wishes);
    b7_critic_w = NULL;
    b7_wishes   = NULL;
    VkDescriptorBufferInfo biExec = { nc->bufExec, 0, (VkDeviceSize)PRISM_SWARM_N * sizeof(PrismExecState) };
    VkDescriptorBufferInfo biWish = { nc->bufWish, 0, (VkDeviceSize)PRISM_SWARM_N * sizeof(PrismWish) };

    /* Clean dedicated Set 0 layouts for Dense 1D Pack (11), Eyes (7), Step (9), Learn (16) */
    VkDescriptorSetLayoutBinding bDense[16];
    for (uint32_t i = 0u; i < 16u; ++i) {
        bDense[i] = (VkDescriptorSetLayoutBinding){ i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };
    }
    VkDescriptorSetLayoutCreateInfo dslPackCi  = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 11, .pBindings = bDense };
    VkDescriptorSetLayoutCreateInfo dslDEyeCi  = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 7,  .pBindings = bDense };
    VkDescriptorSetLayoutCreateInfo dslDStepCi = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 9,  .pBindings = bDense };
    VkDescriptorSetLayoutCreateInfo dslDLrnCi  = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 16, .pBindings = bDense };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslPackCi,  NULL, &nc->dslPack));
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslDEyeCi,  NULL, &nc->dslDenseEyes));
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslDStepCi, NULL, &nc->dslDenseStep));
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslDLrnCi,  NULL, &nc->dslDenseLearn));

    VkDescriptorPoolSize dpsDense = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 43 };
    VkDescriptorPoolCreateInfo dpciDense = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 4, .poolSizeCount = 1, .pPoolSizes = &dpsDense };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpciDense, NULL, &nc->dpDense));
    VkDescriptorSetLayout dLays[4] = { nc->dslPack, nc->dslDenseEyes, nc->dslDenseStep, nc->dslDenseLearn };
    VkDescriptorSet dSets[4];
    VkDescriptorSetAllocateInfo dsaiDense = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = nc->dpDense, .descriptorSetCount = 4, .pSetLayouts = dLays };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsaiDense, dSets));
    nc->dsPack       = dSets[0];
    nc->dsDenseEyes  = dSets[1];
    nc->dsDenseStep  = dSets[2];
    nc->dsDenseLearn = dSets[3];

    VkDescriptorBufferInfo *infPack[11]  = { &biAVox, &biACnt, &biV2L, &biSC, &biA, &biDna, &biDN, &biDDyn, &biDM2, &biDEye, &biDECnt };
    VkDescriptorBufferInfo *infDEye[7]   = { &biDEye, &biDECnt, &biA, &biRaw, &biHB, &biExec, &biWish };
    VkDescriptorBufferInfo *infDStep[9]  = { &biHA, &biHB, &biDN, &biDDyn, &biDM2, &biA, &biS, &biACnt, &biExec };
    VkDescriptorBufferInfo *infDLrn[16]  = { &biHA, &biHB, &biSC, &biA, &biS, &biRaw, &biDna, &biRtrl, &biPcSt, &biDEye, &biACnt, &biV2L, &biDN, &biDDyn, &biDM2, &biExec };
    VkWriteDescriptorSet wdDense[43];
    memset(wdDense, 0, sizeof(wdDense));
    uint32_t widx = 0u;
    for (uint32_t i = 0u; i < 11u; ++i) wdDense[widx++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = nc->dsPack,       .dstBinding = i, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = infPack[i] };
    for (uint32_t i = 0u; i < 7u;  ++i) wdDense[widx++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = nc->dsDenseEyes,  .dstBinding = i, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = infDEye[i] };
    for (uint32_t i = 0u; i < 9u;  ++i) wdDense[widx++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = nc->dsDenseStep,  .dstBinding = i, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = infDStep[i] };
    for (uint32_t i = 0u; i < 16u; ++i) wdDense[widx++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = nc->dsDenseLearn, .dstBinding = i, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = infDLrn[i] };
    vkUpdateDescriptorSets(vk->dev, 43, wdDense, 0, NULL);

    VkPipelineLayoutCreateInfo plciPack = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &nc->dslPack, .pushConstantRangeCount = 0, .pPushConstantRanges = NULL };
    VkDescriptorSetLayout setDEye[2]  = { nc->dslDenseEyes,  dslBus };
    VkDescriptorSetLayout setDStep[2] = { nc->dslDenseStep,  dslBus };
    VkDescriptorSetLayout setDLrn[2]  = { nc->dslDenseLearn, dslBus };
    VkPipelineLayoutCreateInfo plciDEye  = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = setDEye,  .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrN };
    VkPipelineLayoutCreateInfo plciDStep = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = setDStep, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrN };
    VkPipelineLayoutCreateInfo plciDLrn  = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = setDLrn,  .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrN };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciPack,  NULL, &nc->plPack));
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciDEye,  NULL, &nc->plEyesDense));
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciDStep, NULL, &nc->plHotDense));
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciDLrn,  NULL, &nc->plLearnDense));

    VkPushConstantRange pcrM = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(MitosisPush) };
    VkPipelineLayoutCreateInfo plciM = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = setLaysBus,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcrM
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plciM, NULL, &nc->plMitosis));

    nc->smHot        = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/neuro_step_hot.spv");
    nc->smLearn      = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/neuro_learn_indirect.spv");
    nc->smGrowth     = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/neuro_growth_sparse.spv");
    nc->smMitosis    = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/swarm_mitosis.spv");
    nc->smPack       = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/neocortex_pack.spv");
    nc->smEyesDense  = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/neocortex_eyes_dense.spv");
    nc->smHotDense   = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/neocortex_step_dense.spv");
    nc->smLearnDense = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/neocortex_learn_dense.spv");

    VkComputePipelineCreateInfo cpci[8] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smHot,        .pName = "main" }, .layout = nc->plHot },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smLearn,      .pName = "main" }, .layout = nc->plLearn },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smGrowth,     .pName = "main" }, .layout = nc->plGrowth },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smMitosis,    .pName = "main" }, .layout = nc->plMitosis },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smPack,       .pName = "main" }, .layout = nc->plPack },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smEyesDense,  .pName = "main" }, .layout = nc->plEyesDense },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smHotDense,   .pName = "main" }, .layout = nc->plHotDense },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smLearnDense, .pName = "main" }, .layout = nc->plLearnDense }
    };
    VkPipeline pipes[8];
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 8, cpci, NULL, pipes));
    nc->pipeHot        = pipes[0];
    nc->pipeLearn      = pipes[1];
    nc->pipeGrowth     = pipes[2];
    nc->pipeMitosis    = pipes[3];
    nc->pipePack       = pipes[4];
    nc->pipeEyesDense  = pipes[5];
    nc->pipeHotDense   = pipes[6];
    nc->pipeLearnDense = pipes[7];

    /* Initial upload + dry sync */
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkBufferCopy reg = { 0, 0, nc->swarmPoolSz };
    VkMemoryBarrier initBar = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
    };
    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
    vkCmdCopyBuffer(vk->cmd, nc->bufStage, nc->bufA, 1, &reg);
    if (loaded) {
        VkMemoryBarrier mBar = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT
        };
        MitosisPush fanPc = {0};
        fanPc.mut_seed = seed ^ 0x563u;
        fanPc.gen_id   = 0u;
        VkDescriptorSet msets[2] = { nc->dsNeuro[0], vk->dsBus };
        VkBufferCopy dnaFanCp = { 0, 0, (VkDeviceSize)PRISM_SWARM_N * PRISM_GRID_N * sizeof(uint32_t) * 2u };
        vkCmdCopyBuffer(vk->cmd, nc->bufDna, nc->bufDnaTmp, 1, &dnaFanCp);
        vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &initBar, 0, NULL, 0, NULL);
        vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeMitosis);
        vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plMitosis, 0, 2, msets, 0, NULL);
        vkCmdPushConstants(vk->cmd, nc->plMitosis, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(MitosisPush), &fanPc);
        vkCmdDispatch(vk->cmd, 8, 8, 8u * PRISM_SWARM_N);
        vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &mBar, 0, NULL, 0, NULL);
        vkCmdCopyBuffer(vk->cmd, nc->bufB, nc->bufA, 1, &reg);
    }
    vkCmdFillBuffer(vk->cmd, nc->bufHotA, 0, nc->swarmHotSz, 0);
    vkCmdFillBuffer(vk->cmd, nc->bufHotB, 0, nc->swarmHotSz, 0);
    vkCmdFillBuffer(vk->cmd, nc->bufRtrl, 0, nc->rtrlSz, 0);
    vkCmdFillBuffer(vk->cmd, nc->bufPcStats, 0, nc->pcStatsSz, 0);
    vkCmdFillBuffer(vk->cmd, nc->bufIndirect, 0, 4, 0);
    vkCmdFillBuffer(vk->cmd, nc->bufActiveCounts, 0, sizeof(uint32_t) * PRISM_SWARM_N, 0);
    vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &initBar, 0, NULL, 0, NULL);

    VkDescriptorSet gsets[2] = { nc->dsNeuro[0], vk->dsBus };
    NeuroPush dryPc = { .lr = 0.0f, .growth_thresh = 999.0f, .prune_thresh = 0.0f, .phys_step = 0u, .subtick = 0u, .max_clusters = max_clusters, .pad1 = 3u };
    vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeGrowth);
    vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plGrowth, 0, 2, gsets, 0, NULL);
    vkCmdPushConstants(vk->cmd, nc->plGrowth, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &dryPc);
    vkCmdDispatch(vk->cmd, 3, 8, 8u * PRISM_SWARM_N);
    nc->use_dense_neo = (nc->sub_enabled && getenv("PRISM_LEGACY_BRICKS") == NULL) ? 1 : 0;
    if (nc->sub_enabled) {
        printf("[NEOCORTEX RUNTIME] Mode=%s (use_dense_neo=%d)\n",
               nc->use_dense_neo ? "DENSE_1D_LDS" : "LEGACY_3D_BRICKS", nc->use_dense_neo);
    }
    if (nc->use_dense_neo) {
        VkMemoryBarrier pkBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
        vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &pkBar, 0, NULL, 0, NULL);
        vkCmdFillBuffer(vk->cmd, nc->bufVoxToLocal, 0, (VkDeviceSize)PRISM_SWARM_GRID_N * sizeof(uint32_t), 0xFFFFFFFFu);
        vkCmdFillBuffer(vk->cmd, nc->bufDenseEyeCounts, 0, sizeof(uint32_t) * PRISM_SWARM_N, 0);
        vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &initBar, 0, NULL, 0, NULL);
        vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipePack);
        vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plPack, 0, 1, &nc->dsPack, 0, NULL);
        vkCmdDispatch(vk->cmd, PRISM_SWARM_N, 1u, 1u);
    }
    VK_CHECK(vkEndCommandBuffer(vk->cmd));
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(vk->queue));
    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) nc->st[i].ballot_skipped = 0u;
    prism_homeo_init(&nc->homeo);
    prism_social_init(&nc->social, 5u);
    nc->homeo_enabled = 1;
    nc->dormant_bank  = calloc(PRISM_DORMANT_MAX, sizeof(PrismNeoVoxel));
    if (has_b7_codebook) {
        nc->codebook = b7_codebook;
    } else {
        prism_codebook_init(&nc->codebook, seed);
    }
    if (b7_dormant_voxels && b7_dormant_n > 0u) {
        uint32_t cp = (b7_dormant_n > PRISM_DORMANT_MAX) ? PRISM_DORMANT_MAX : b7_dormant_n;
        memcpy(nc->dormant_bank, b7_dormant_voxels, (size_t)cp * sizeof(PrismNeoVoxel));
        nc->dormant_count = cp;
    }
    free(b7_dormant_voxels);
    return 1;
}

void prism_neuro_destroy(PrismNeuroCore *nc, VkDevice dev) {
    prism_exec_destroy(nc, dev);
    prism_sys2_destroy(nc, dev);
    free(nc->dormant_bank);
    if (nc->sub_enabled) {
        vkDestroyPipeline(dev, nc->pipeThalamus, NULL);
        vkDestroyPipeline(dev, nc->pipeSubcortex, NULL);
        vkDestroyPipelineLayout(dev, nc->plThalamus, NULL);
        vkDestroyPipelineLayout(dev, nc->plSubcortex, NULL);
        vkDestroyShaderModule(dev, nc->smThalamus, NULL);
        vkDestroyShaderModule(dev, nc->smSubcortex, NULL);
        vkDestroyDescriptorPool(dev, nc->dpSubcortex, NULL);
        vkDestroyDescriptorSetLayout(dev, nc->dslThalamus, NULL);
        vkDestroyDescriptorSetLayout(dev, nc->dslSubcortex, NULL);
        if (nc->pSubCtrl) vkUnmapMemory(dev, nc->memSubCtrl);
        vkDestroyBuffer(dev, nc->bufSubBlocks, NULL); vkFreeMemory(dev, nc->memSubBlocks, NULL);
        vkDestroyBuffer(dev, nc->bufSubNodes,  NULL); vkFreeMemory(dev, nc->memSubNodes,  NULL);
        vkDestroyBuffer(dev, nc->bufSubCtrl,   NULL); vkFreeMemory(dev, nc->memSubCtrl,   NULL);
        vkDestroyBuffer(dev, nc->bufSubHot,    NULL); vkFreeMemory(dev, nc->memSubHot,    NULL);
        vkDestroyBuffer(dev, nc->bufSubMem,    NULL); vkFreeMemory(dev, nc->memSubMem,    NULL);
        vkDestroyBuffer(dev, nc->bufSubOut,    NULL); vkFreeMemory(dev, nc->memSubOut,    NULL);
        free(nc->sub_blocks_cpu);
        free(nc->sub_nodes_cpu);
    }
    vkDestroyPipeline(dev, nc->pipeHot, NULL);
    vkDestroyPipeline(dev, nc->pipeLearn, NULL);
    vkDestroyPipeline(dev, nc->pipeGrowth, NULL);
    vkDestroyPipeline(dev, nc->pipeMitosis, NULL);
    vkDestroyPipeline(dev, nc->pipePack, NULL);
    vkDestroyPipeline(dev, nc->pipeEyesDense, NULL);
    vkDestroyPipeline(dev, nc->pipeHotDense, NULL);
    vkDestroyPipeline(dev, nc->pipeLearnDense, NULL);
    vkDestroyPipelineLayout(dev, nc->plHot, NULL);
    vkDestroyPipelineLayout(dev, nc->plLearn, NULL);
    vkDestroyPipelineLayout(dev, nc->plGrowth, NULL);
    vkDestroyPipelineLayout(dev, nc->plMitosis, NULL);
    vkDestroyPipelineLayout(dev, nc->plPack, NULL);
    vkDestroyPipelineLayout(dev, nc->plEyesDense, NULL);
    vkDestroyPipelineLayout(dev, nc->plHotDense, NULL);
    vkDestroyPipelineLayout(dev, nc->plLearnDense, NULL);
    vkDestroyShaderModule(dev, nc->smHot, NULL);
    vkDestroyShaderModule(dev, nc->smLearn, NULL);
    vkDestroyShaderModule(dev, nc->smGrowth, NULL);
    vkDestroyShaderModule(dev, nc->smMitosis, NULL);
    vkDestroyShaderModule(dev, nc->smPack, NULL);
    vkDestroyShaderModule(dev, nc->smEyesDense, NULL);
    vkDestroyShaderModule(dev, nc->smHotDense, NULL);
    vkDestroyShaderModule(dev, nc->smLearnDense, NULL);
    vkDestroyDescriptorPool(dev, nc->dpNeuro, NULL);
    vkDestroyDescriptorPool(dev, nc->dpDense, NULL);
    vkDestroyDescriptorSetLayout(dev, nc->dslNeuro, NULL);
    vkDestroyDescriptorSetLayout(dev, nc->dslPack, NULL);
    vkDestroyDescriptorSetLayout(dev, nc->dslDenseEyes, NULL);
    vkDestroyDescriptorSetLayout(dev, nc->dslDenseStep, NULL);
    vkDestroyDescriptorSetLayout(dev, nc->dslDenseLearn, NULL);
    vkUnmapMemory(dev, nc->memActiveCounts);
    vkUnmapMemory(dev, nc->memStage);
    vkUnmapMemory(dev, nc->memStats);
    vkUnmapMemory(dev, nc->memIndirect);
    vkUnmapMemory(dev, nc->memRawStats);
    vkUnmapMemory(dev, nc->memDna);
    vkDestroyBuffer(dev, nc->bufDnaTmp, NULL);       vkFreeMemory(dev, nc->memDnaTmp, NULL);
    vkDestroyBuffer(dev, nc->bufActiveVoxels, NULL); vkFreeMemory(dev, nc->memActiveVoxels, NULL);
    vkDestroyBuffer(dev, nc->bufActiveCounts, NULL); vkFreeMemory(dev, nc->memActiveCounts, NULL);
    vkDestroyBuffer(dev, nc->bufVoxToLocal, NULL);   vkFreeMemory(dev, nc->memVoxToLocal, NULL);
    vkDestroyBuffer(dev, nc->bufDenseNodes, NULL);   vkFreeMemory(dev, nc->memDenseNodes, NULL);
    vkDestroyBuffer(dev, nc->bufDenseM2, NULL);      vkFreeMemory(dev, nc->memDenseM2, NULL);
    vkDestroyBuffer(dev, nc->bufDenseDyn, NULL);       vkFreeMemory(dev, nc->memDenseDyn, NULL);
    vkDestroyBuffer(dev, nc->bufDenseEyes, NULL);      vkFreeMemory(dev, nc->memDenseEyes, NULL);
    vkDestroyBuffer(dev, nc->bufDenseEyeCounts, NULL); vkFreeMemory(dev, nc->memDenseEyeCounts, NULL);
    vkDestroyBuffer(dev, nc->bufRtrl, NULL);         vkFreeMemory(dev, nc->memRtrl, NULL);
    vkDestroyBuffer(dev, nc->bufPcStats, NULL);      vkFreeMemory(dev, nc->memPcStats, NULL);
    vkDestroyBuffer(dev, nc->bufDna, NULL);          vkFreeMemory(dev, nc->memDna, NULL);
    vkDestroyBuffer(dev, nc->bufA, NULL);            vkFreeMemory(dev, nc->memA, NULL);
    vkDestroyBuffer(dev, nc->bufB, NULL);            vkFreeMemory(dev, nc->memB, NULL);
    vkDestroyBuffer(dev, nc->bufBackup, NULL);       vkFreeMemory(dev, nc->memBackup, NULL);
    vkDestroyBuffer(dev, nc->bufStats, NULL);        vkFreeMemory(dev, nc->memStats, NULL);
    vkDestroyBuffer(dev, nc->bufStage, NULL);        vkFreeMemory(dev, nc->memStage, NULL);
    vkDestroyBuffer(dev, nc->bufRawStats, NULL);     vkFreeMemory(dev, nc->memRawStats, NULL);
    vkDestroyBuffer(dev, nc->bufActiveBricks, NULL); vkFreeMemory(dev, nc->memActiveBricks, NULL);
    vkDestroyBuffer(dev, nc->bufIndirect, NULL);     vkFreeMemory(dev, nc->memIndirect, NULL);
    vkDestroyBuffer(dev, nc->bufHotA, NULL);         vkFreeMemory(dev, nc->memHotA, NULL);
    vkDestroyBuffer(dev, nc->bufHotB, NULL);         vkFreeMemory(dev, nc->memHotB, NULL);
    vkDestroyBuffer(dev, nc->bufStepCache, NULL);    vkFreeMemory(dev, nc->memStepCache, NULL);
}

void prism_neuro_reset_subcortex_state(PrismNeuroCore *nc, VkCommandBuffer cmd,
                                       int clear_hot_mem, const VkMemoryBarrier *fillBar) {
    if (!nc || !nc->sub_enabled) return;
    vkCmdFillBuffer(cmd, nc->bufSubCtrl, 0, sizeof(PrismCtrlIndirect), 0);
    if (clear_hot_mem) {
        vkCmdFillBuffer(cmd, nc->bufSubHot, 0, (VkDeviceSize)PRISM_SWARM_N * nc->sub_node_count * sizeof(uint32_t), 0);
        vkCmdFillBuffer(cmd, nc->bufSubMem, 0, (VkDeviceSize)PRISM_SWARM_N * nc->sub_node_count * sizeof(float), 0);
    }
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, fillBar, 0, NULL, 0, NULL);
}

void prism_neuro_record_step(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                             float lr, float g_thr, float p_thr, uint32_t phys_step,
                             uint32_t dream_mode, const VkMemoryBarrier *compBar) {
    if (nc->sub_enabled) {
        uint32_t has_neo = (nc->ind->x > 0u) ? 1u : 0u;
        struct { uint32_t bc, step; float tau, ema; } tpc = { nc->sub_block_count, phys_step & 255u, 0.15f, 0.88f };
        VkDescriptorSet tsets[2] = { nc->dsThalamus, dsBus };
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeThalamus);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plThalamus, 0, 2, tsets, 0, NULL);
        vkCmdPushConstants(cmd, nc->plThalamus, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(tpc), &tpc);
        vkCmdDispatch(cmd, 1u, 1u, 1u);
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             0, 1, compBar, 0, NULL, 0, NULL);

        struct { uint32_t stride, write_motors, scatter_hot, is_gest; } spc = {
            nc->sub_node_count,
            has_neo ? 2u : 1u,
            has_neo ? 1u : 0u,
            (nc->gest_alpha_q16 >> 16u) & 1u
        };
        VkDescriptorSet ssets[2] = { nc->dsSubcortex, dsBus };
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeSubcortex);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plSubcortex, 0, 2, ssets, 0, NULL);
        vkCmdPushConstants(cmd, nc->plSubcortex, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(spc), &spc);
        uint32_t agents = nc->eval_single_agent ? 1u : PRISM_SWARM_N;
        vkCmdDispatch(cmd, agents, nc->sub_block_count, 1u);
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             0, 1, compBar, 0, NULL, 0, NULL);

        if (!has_neo) return;
    }
    if (nc->use_dense_neo) {
        NeuroPush npc = {
            .lr = lr, .growth_thresh = g_thr, .prune_thresh = p_thr,
            .phys_step = phys_step, .subtick = 0u, .max_clusters = nc->max_clusters,
            .dream_mode = dream_mode, .pad1 = nc->gest_alpha_q16 | (nc->sub_enabled ? (1u << 17u) : 0u)
        };
        uint32_t agents = nc->eval_single_agent ? 1u : PRISM_SWARM_N;
        VkDescriptorSet esets[2] = { nc->dsDenseEyes, dsBus };
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeEyesDense);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plEyesDense, 0, 2, esets, 0, NULL);
        vkCmdPushConstants(cmd, nc->plEyesDense, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &npc);
        vkCmdDispatch(cmd, agents, 1u, 1u);
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             0, 1, compBar, 0, NULL, 0, NULL);

        VkDescriptorSet sets[2] = { nc->dsDenseStep, dsBus };
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeHotDense);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plHotDense, 0, 2, sets, 0, NULL);
        vkCmdPushConstants(cmd, nc->plHotDense, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &npc);
        vkCmdDispatch(cmd, agents, 1u, 1u);
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             0, 1, compBar, 0, NULL, 0, NULL);
    } else {
        for (uint32_t sub = 0u; sub < PRISM_STEP_TICKS; ++sub) {
            NeuroPush npc = {
                .lr = lr, .growth_thresh = g_thr, .prune_thresh = p_thr,
                .phys_step = phys_step, .subtick = sub, .max_clusters = nc->max_clusters,
                .dream_mode = dream_mode, .pad1 = nc->gest_alpha_q16 | (nc->sub_enabled ? (1u << 17u) : 0u)
            };
            VkDescriptorSet sets[2] = { nc->dsNeuro[sub & 1u], dsBus };
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeHot);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plHot, 0, 2, sets, 0, NULL);
            vkCmdPushConstants(cmd, nc->plHot, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &npc);
            vkCmdDispatchIndirect(cmd, nc->bufIndirect, 0);
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                 0, 1, compBar, 0, NULL, 0, NULL);
        }
    }
    prism_sys2_record(nc, cmd, dsBus, phys_step, 0u, dream_mode, lr, compBar);
}

void prism_neuro_record_learn(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                              float lr, float g_thr, float p_thr, uint32_t phys_step,
                              const VkMemoryBarrier *compBar) {
    NeuroPush fbpc = {
        .lr = lr, .growth_thresh = g_thr, .prune_thresh = p_thr,
        .phys_step = phys_step, .subtick = 0u, .max_clusters = nc->max_clusters,
        .dream_mode = 0u, .pad1 = nc->gest_alpha_q16 | (nc->sub_enabled ? (1u << 17u) : 0u)
    };
    if (nc->use_dense_neo) {
        VkDescriptorSet dsets[2] = { nc->dsDenseLearn, dsBus };
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeLearnDense);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plLearnDense, 0, 2, dsets, 0, NULL);
        vkCmdPushConstants(cmd, nc->plLearnDense, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &fbpc);
        uint32_t agents = nc->eval_single_agent ? 1u : PRISM_SWARM_N;
        vkCmdDispatch(cmd, agents, 1u, 1u);
    } else {
        VkDescriptorSet sets[2] = { nc->dsNeuro[0], dsBus };
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeLearn);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plLearn, 0, 2, sets, 0, NULL);
        vkCmdPushConstants(cmd, nc->plLearn, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &fbpc);
        vkCmdDispatchIndirect(cmd, nc->bufIndirect, 0);
    }
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, compBar, 0, NULL, 0, NULL);
    prism_sys2_record(nc, cmd, dsBus, phys_step, 1u, 0u, lr, compBar);
}

void prism_neuro_record_growth(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                               float lr, float g_thr, float p_thr, uint32_t phys_step,
                               int sync_only, const VkMemoryBarrier *fillBar) {
    vkCmdFillBuffer(cmd, nc->bufIndirect, 0, 4, 0);
    vkCmdFillBuffer(cmd, nc->bufActiveCounts, 0, sizeof(uint32_t) * PRISM_SWARM_N, 0);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, fillBar, 0, NULL, 0, NULL);
    NeuroPush gpc = {
        .lr = lr, .growth_thresh = g_thr, .prune_thresh = p_thr,
        .phys_step = phys_step, .subtick = 0u, .max_clusters = nc->max_clusters,
        .dream_mode = 0u, .pad1 = ((uint32_t)sync_only & 3u) | (((uint32_t)nc->bio_sex & 1u) << 8u) | (nc->gest_alpha_q16 & 0xFFFF0000u) | (nc->sub_enabled ? (1u << 17u) : 0u)
    };
    VkDescriptorSet sets[2] = { nc->dsNeuro[0], dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeGrowth);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plGrowth, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, nc->plGrowth, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &gpc);
    uint32_t z_groups = nc->eval_single_agent ? 8u : (8u * PRISM_SWARM_N);
    vkCmdDispatch(cmd, 3, 8, z_groups);
    VkMemoryBarrier indBar = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_INDIRECT_COMMAND_READ_BIT
    };
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT,
                         0, 1, &indBar, 0, NULL, 0, NULL);
    if (nc->use_dense_neo) {
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0, 1, &indBar, 0, NULL, 0, NULL);
        vkCmdFillBuffer(cmd, nc->bufVoxToLocal, 0, (VkDeviceSize)PRISM_SWARM_GRID_N * sizeof(uint32_t), 0xFFFFFFFFu);
        vkCmdFillBuffer(cmd, nc->bufDenseEyeCounts, 0, sizeof(uint32_t) * PRISM_SWARM_N, 0);
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             0, 1, fillBar, 0, NULL, 0, NULL);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipePack);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plPack, 0, 1, &nc->dsPack, 0, NULL);
        uint32_t agents = nc->eval_single_agent ? 1u : PRISM_SWARM_N;
        vkCmdDispatch(cmd, agents, 1u, 1u);
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT,
                             0, 1, &indBar, 0, NULL, 0, NULL);
    }
}

static int8_t quant_snorm(float v) {
    int q = (int)roundf(v * 127.0f);
    if (q < -127) q = -127;
    if (q >  127) q =  127;
    return (int8_t)q;
}

void prism_seed_dna_from_op(uint32_t op, uint32_t *out_lo, uint32_t *out_hi) {
    float g[6] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    if      (op == 1u) g[1] = 0.85f; /* BIND */
    else if (op == 2u) g[3] = 0.85f; /* DELTA */
    else if (op == 3u) g[4] = 0.85f; /* LATCH -> g_mem + latch_k=1 */
    else if (op == 4u) g[2] = 0.85f; /* VETO */
    else if (op == 5u) g[5] = 0.85f; /* LOOP */
    else               g[0] = 0.85f; /* LIN */
    float tau_snorm   = 0.65f; /* tau ~ 0.85 */
    float latch_snorm = (op == 3u) ? 1.0f : -1.0f;
    *out_lo = ((uint32_t)(uint8_t)quant_snorm(g[0]))
            | ((uint32_t)(uint8_t)quant_snorm(g[1]) << 8u)
            | ((uint32_t)(uint8_t)quant_snorm(g[2]) << 16u)
            | ((uint32_t)(uint8_t)quant_snorm(g[3]) << 24u);
    *out_hi = ((uint32_t)(uint8_t)quant_snorm(g[4]))
            | ((uint32_t)(uint8_t)quant_snorm(g[5]) << 8u)
            | ((uint32_t)(uint8_t)quant_snorm(tau_snorm) << 16u)
            | ((uint32_t)(uint8_t)quant_snorm(latch_snorm) << 24u);
}

void prism_neuro_record_mitosis(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                                const MitosisPush *mpc, const VkMemoryBarrier *compBar,
                                const VkMemoryBarrier *fillBar) {
    (void)fillBar;
    NeuroStats stSnap[PRISM_SWARM_N];
    memcpy(stSnap, nc->st, sizeof(stSnap));
    size_t sliceDnaSz = sizeof(uint32_t) * 2u * PRISM_GRID_N;
    uint32_t *dnaSnap = nc->dna ? (uint32_t *)malloc(sliceDnaSz * PRISM_SWARM_N) : NULL;
    if (dnaSnap) memcpy(dnaSnap, nc->dna, sliceDnaSz * PRISM_SWARM_N);
    for (uint32_t d = 0u; d < PRISM_SWARM_N; ++d) {
        uint32_t s = mpc->src_idx[d];
        if (s < PRISM_SWARM_N) {
            nc->st[d].active_count = stSnap[s].active_count;
            nc->st[d].eye_count    = stSnap[s].eye_count;
            if (dnaSnap) memcpy(nc->dna + (size_t)d * PRISM_GRID_N * 2u, dnaSnap + (size_t)s * PRISM_GRID_N * 2u, sliceDnaSz);
        }
    }
    free(dnaSnap);
    VkBufferCopy dnaCp = { 0, 0, (VkDeviceSize)PRISM_SWARM_N * PRISM_GRID_N * sizeof(uint32_t) * 2u };
    vkCmdCopyBuffer(cmd, nc->bufDna, nc->bufDnaTmp, 1, &dnaCp);
    vkCmdFillBuffer(cmd, nc->bufRtrl, nc->rtrlSz / PRISM_SWARM_N, nc->rtrlSz - nc->rtrlSz / PRISM_SWARM_N, 0);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, fillBar, 0, NULL, 0, NULL);
    MitosisPush mpc2 = *mpc;
    mpc2.pad1 = (uint32_t)(nc->bio_sex & 1u);
    VkDescriptorSet msets[2] = { nc->dsNeuro[0], dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeMitosis);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plMitosis, 0, 2, msets, 0, NULL);
    vkCmdPushConstants(cmd, nc->plMitosis, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(MitosisPush), &mpc2);
    vkCmdDispatch(cmd, 8, 8, 8u * PRISM_SWARM_N);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0, 1, compBar, 0, NULL, 0, NULL);
    VkBufferCopy mreg = { 0, 0, nc->swarmPoolSz };
    vkCmdCopyBuffer(cmd, nc->bufB, nc->bufA, 1, &mreg);
}

void prism_neuro_record_copy_hot(PrismNeuroCore *nc, VkCommandBuffer cmd) {
    if (nc->sub_enabled && nc->ind->x == 0u) return;
    VkBufferCopy hcp = { 0, 0, nc->hotSz };
    vkCmdCopyBuffer(cmd, nc->bufHotB, nc->bufHotA, 1, &hcp);
    VkMemoryBarrier cpBar = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT
    };
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, &cpBar, 0, NULL, 0, NULL);
}

void prism_neuro_readback_slice(PrismNeuroCore *nc, PrismVkCtx *vk, uint32_t aid, NeuroMetaCluster *out) {
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkBufferCopy reg = { (VkDeviceSize)aid * nc->poolSz, 0, nc->poolSz };
    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
    vkCmdCopyBuffer(vk->cmd, nc->bufA, nc->bufStage, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(vk->cmd));
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(vk->queue));
    memcpy(out, nc->pStage, nc->poolSz);
}

void prism_neuro_upload_slice(PrismNeuroCore *nc, PrismVkCtx *vk, uint32_t aid, const NeuroMetaCluster *in) {
    memcpy(nc->pStage, in, nc->poolSz);
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkBufferCopy reg = { 0, (VkDeviceSize)aid * nc->poolSz, nc->poolSz };
    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
    vkCmdCopyBuffer(vk->cmd, nc->bufStage, nc->bufA, 1, &reg);
    VK_CHECK(vkEndCommandBuffer(vk->cmd));
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(vk->queue));
}

uint32_t prism_neuro_audit_topology(PrismNeuroCore *nc, PrismVkCtx *vk, const char *tag, int do_verify) {
    NeuroMetaCluster *pool = (NeuroMetaCluster *)malloc(sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    prism_neuro_readback_slice(nc, vk, 0u, pool);
    uint32_t layers[7] = {0}, eyes = 0, rods = 0, cones = 0, born = 0;
    uint32_t long_to_in = 0, long_int = 0;
    uint32_t bias_tags[4] = {0};
    uint32_t cpu_active = 0, bad_fp = 0, mem_cells = 0, task_cells = 0, task_motor_axons = 0;
    uint32_t cols[4] = {0};
    uint32_t self_born_eyes = 0, dom_ch[8] = {0}, depths[4] = {0}, ops[6] = {0};

    for (uint32_t idx = 0; idx < PRISM_GRID_N; ++idx) {
        const NeuroMetaCluster *c = &pool[idx];
        uint32_t role = c->flags_role & 3u;
        if (!role) continue;
        cpu_active++;
        if (!isfinite(c->act) || !isfinite(c->trace) || !isfinite(c->pred_err) || !isfinite(c->energy)) bad_fp++;
        uint32_t x = idx & 31u;
        if (x >= 6u && x <= 12u) layers[x - 6u]++;
        if (role == ROLE_INPUT) {
            uint32_t is_self_eye = ((c->active_mask >> 16u) & 1u);
            uint32_t eye_owner = is_self_eye ? ((c->w_local_packed >> 26u) & 3u) : 0u;
            eyes++;
            cols[eye_owner]++;
            if (eye_owner == 0u) {
                if ((c->w_local_packed >> 16u) & 1u) cones++; else rods++;
                if (!((c->w_local_packed >> 17u) & 1u)) born++;
            } else {
                self_born_eyes++;
                task_cells++;
                int best_abs = -1;
                uint32_t best_c = 0u;
                for (uint32_t ch = 0u; ch < 8u; ++ch) {
                    uint32_t wword = (ch < 4u) ? c->w_lat_lo : c->w_lat_hi;
                    int8_t kv = (int8_t)((wword >> ((ch & 3u) * 8u)) & 0xFFu);
                    int av = (kv < 0) ? -kv : kv;
                    if (av > best_abs) { best_abs = av; best_c = ch; }
                }
                dom_ch[best_c]++;
            }
        } else if (role == ROLE_RELAY) {
            bias_tags[(c->flags_role >> 2u) & 3u]++;
            if (((c->w_local_packed >> 24u) & 3u) != 0u) mem_cells++;
            uint32_t owner = (c->w_local_packed >> 26u) & 3u;
            cols[owner]++;
            if (owner != 0u) task_cells++;
            if (owner >= 2u) {
                depths[(c->active_mask >> 16u) & 3u]++;
                uint32_t op = (c->flags_role >> 4u) & 7u;
                if (op < 6u) ops[op]++;
            }
        } else if (role == ROLE_OUTPUT) {
            cols[0]++;
            uint32_t res0 = c->crc32c & 0xFFFFu;
            uint32_t res1 = c->crc32c >> 16u;
            if (res0 > 0u && res0 < PRISM_GRID_N && ((pool[res0].w_local_packed >> 26u) & 3u) != 0u) task_motor_axons++;
            if (res1 > 0u && res1 < PRISM_GRID_N && ((pool[res1].w_local_packed >> 26u) & 3u) != 0u) task_motor_axons++;
            if (((c->w_local_packed >> 20u) & 1023u) != 0u) task_motor_axons++;
            if (idx + 1u < PRISM_GRID_N && (pool[idx + 1u].flags_role & 3u) == 0u) {
                const NeuroMetaCluster *m2 = &pool[idx + 1u];
                uint32_t words[6] = { m2->w_local_packed, m2->w_lat_lo, m2->w_lat_hi, m2->axon_dst0, m2->axon_dst1, m2->seed_hash };
                for (int w = 0; w < 6; ++w) {
                    for (int s2 = 0; s2 < 2; ++s2) {
                        uint32_t ac = (words[w] >> (s2 * 12)) & 1023u;
                        if (ac > 0u && ac <= 800u) task_motor_axons++;
                    }
                }
            }
            if (c->axon_dst0 < PRISM_GRID_N && ((pool[c->axon_dst0].w_local_packed >> 26u) & 3u) != 0u) task_motor_axons++;
            if (c->axon_dst1 < PRISM_GRID_N && ((pool[c->axon_dst1].w_local_packed >> 26u) & 3u) != 0u) task_motor_axons++;
        }
        if (c->axon_dst0 < PRISM_GRID_N) {
            if ((pool[c->axon_dst0].flags_role & 3u) == ROLE_INPUT) long_to_in++; else long_int++;
        }
        if (c->axon_dst1 < PRISM_GRID_N) {
            if ((pool[c->axon_dst1].flags_role & 3u) == ROLE_INPUT) long_to_in++; else long_int++;
        }
    }

    printf("[TOPOLOGY %s] Layers X6..X12: [%u | %u,%u,%u,%u,%u | %u] | Eyes=%u(Rods=%u,Cones=%u,Born=%u) | Axons(to_in=%u, internal=%u) | RelayBias(0:%u, +:%u, mid:%u, deep:%u)\n",
           tag, layers[0], layers[1], layers[2], layers[3], layers[4], layers[5], layers[6],
           eyes, rods, cones, born, long_to_in, long_int,
           bias_tags[0], bias_tags[1], bias_tags[2], bias_tags[3]);
    if (do_verify) {
        int pure_sub = (nc->sub_enabled && cpu_active == 0u && nc->sub_node_count > 0u);
        int pass = (bad_fp == 0u && nc->st->nan_count == 0u && (pure_sub || cpu_active == nc->st->active_count));
        printf("[VERIFY %s] Active=%u (stats=%u) | LongAxons=%u | Cols(0:%u,1:%u,2:%u,3:%u) | TaskCells=%u | TaskMotorAxons=%u | MemCells=%u | NaN/Inf=%u | %s\n",
               tag, pure_sub ? nc->sub_node_count : cpu_active, nc->st->active_count, long_to_in + long_int,
               cols[0], cols[1], cols[2], cols[3], task_cells, task_motor_axons, mem_cells,
               bad_fp + nc->st->nan_count, pass ? "100% PASS" : "FAIL");
        if (nc->rawSt) {
            const float *rv = nc->rawSt->ema_var;
            printf("[SENSOR GENESIS] SelfBornEyes=%u | RawVar=[%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f] | DominantCh=[%u,%u,%u,%u,%u,%u,%u,%u]\n",
                   self_born_eyes, rv[0], rv[1], rv[2], rv[3], rv[4], rv[5], rv[6], rv[7],
                   dom_ch[0], dom_ch[1], dom_ch[2], dom_ch[3], dom_ch[4], dom_ch[5], dom_ch[6], dom_ch[7]);
            printf("[CONCEPT TREE] Depths(D0:%u,D1:%u,D2:%u,D3:%u) | MitosisSplits=%u | TaskMotorAxons=%u\n",
                   depths[0], depths[1], depths[2], depths[3], nc->rawSt->mitosis_splits, task_motor_axons);
            printf("[THINKING MODES] Col(3) Ops(SUM:%u, BIND:%u, DELTA:%u, LATCH:%u, VETO:%u, LOOP:%u)\n",
                   ops[0], ops[1], ops[2], ops[3], ops[4], ops[5]);
            if (nc->dna) {
                double mabs[6] = {0}, sum_tau = 0.0, sum_latch = 0.0, sum_ent = 0.0;
                uint32_t cnt3 = 0u, hybrids = 0u;
                for (uint32_t j = 0u; j < PRISM_GRID_N; ++j) {
                    const NeuroMetaCluster *c = &pool[j];
                    if ((c->flags_role & 3u) != ROLE_RELAY) continue;
                    if (((c->w_local_packed >> 26u) & 3u) != 3u || (c->flags_role & 128u) != 0u) continue;
                    uint32_t lo = nc->dna[2u * j], hi = nc->dna[2u * j + 1u];
                    float g[6];
                    g[0] = fabsf((float)(int8_t)(lo & 0xFFu) / 127.0f);
                    g[1] = fabsf((float)(int8_t)((lo >> 8u) & 0xFFu) / 127.0f);
                    g[2] = fabsf((float)(int8_t)((lo >> 16u) & 0xFFu) / 127.0f);
                    g[3] = fabsf((float)(int8_t)((lo >> 24u) & 0xFFu) / 127.0f);
                    g[4] = fabsf((float)(int8_t)(hi & 0xFFu) / 127.0f);
                    g[5] = fabsf((float)(int8_t)((hi >> 8u) & 0xFFu) / 127.0f);
                    float tz = (float)(int8_t)((hi >> 16u) & 0xFFu) / 127.0f;
                    float lk = (float)(int8_t)((hi >> 24u) & 0xFFu) / 127.0f;
                    float tau = 0.15f + (0.995f - 0.15f) * (tz * 0.5f + 0.5f);
                    float lkv = fminf(fmaxf(lk * 0.5f + 0.5f, 0.0f), 1.0f);
                    double sg = 0.0; int active_g = 0;
                    for (int q = 0; q < 6; ++q) { mabs[q] += g[q]; sg += g[q]; if (g[q] >= 0.25f) active_g++; }
                    if (active_g >= 2) hybrids++;
                    if (sg > 1e-6) {
                        double ent = 0.0;
                        for (int q = 0; q < 6; ++q) {
                            double p = g[q] / sg;
                            if (p > 1e-9) ent -= p * log2(p);
                        }
                        sum_ent += ent;
                    }
                    sum_tau += tau; sum_latch += lkv; cnt3++;
                }
                double invC = (cnt3 > 0u) ? (1.0 / (double)cnt3) : 0.0;
                printf("[COGNITIVE DNA] Col(3) MeanAbs=[Lin:%.2f, Bind:%.2f, Veto:%.2f, Delta:%.2f, Mem:%.2f, Loop:%.2f] | Hybrids=%u (AvgEnt=%.2f) | MeanTau=%.3f | MeanLatch=%.2f\n",
                       mabs[0]*invC, mabs[1]*invC, mabs[2]*invC, mabs[3]*invC, mabs[4]*invC, mabs[5]*invC,
                       hybrids, (sum_ent * invC) / 1.79175947, sum_tau*invC, sum_latch*invC);
            }
            {
                VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
                VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
                VkDeviceSize slotPcSz   = (VkDeviceSize)PRISM_GRID_N * sizeof(float) * 4u;
                VkDeviceSize slotRtrlSz = (VkDeviceSize)PRISM_GRID_N * sizeof(uint32_t) * 2u;
                float *pc_cpu = (float *)malloc((size_t)slotPcSz);
                uint32_t *rt_cpu = (uint32_t *)malloc((size_t)slotRtrlSz);
                if (pc_cpu && rt_cpu) {
                    VkBufferCopy cpPc = { 0, 0, slotPcSz };
                    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
                    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
                    vkCmdCopyBuffer(vk->cmd, nc->bufPcStats, nc->bufStage, 1, &cpPc);
                    VK_CHECK(vkEndCommandBuffer(vk->cmd));
                    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
                    VK_CHECK(vkQueueWaitIdle(vk->queue));
                    memcpy(pc_cpu, nc->pStage, (size_t)slotPcSz);

                    VkBufferCopy cpRt = { 0, 0, slotRtrlSz };
                    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
                    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
                    vkCmdCopyBuffer(vk->cmd, nc->bufRtrl, nc->bufStage, 1, &cpRt);
                    VK_CHECK(vkEndCommandBuffer(vk->cmd));
                    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
                    VK_CHECK(vkQueueWaitIdle(vk->queue));
                    memcpy(rt_cpu, nc->pStage, (size_t)slotRtrlSz);

                    double sum_ef = 0.0, sum_es = 0.0, sum_lp = 0.0, sum_var = 0.0;
                    uint32_t c_n = 0u, low_var = 0u, rtrl_live = 0u, pc_nan = 0u;
                    for (uint32_t j = 0u; j < PRISM_GRID_N; ++j) {
                        const NeuroMetaCluster *c = &pool[j];
                        if ((c->flags_role & 3u) != ROLE_RELAY) continue;
                        if (((c->w_local_packed >> 26u) & 3u) != 3u || (c->flags_role & 128u) != 0u) continue;
                        float ef = pc_cpu[j * 4u + 0u], es = pc_cpu[j * 4u + 1u];
                        float mu = pc_cpu[j * 4u + 2u], vr = pc_cpu[j * 4u + 3u];
                        if (!isfinite(ef) || !isfinite(es) || !isfinite(mu) || !isfinite(vr)) { pc_nan++; continue; }
                        float lp = (es > ef) ? (es - ef) : 0.0f;
                        sum_ef += ef; sum_es += es; sum_lp += lp; sum_var += vr;
                        if (vr < 0.12f) low_var++;
                        if ((rt_cpu[j * 2u] | rt_cpu[j * 2u + 1u]) != 0u) rtrl_live++;
                        c_n++;
                    }
                    double invN = c_n ? (1.0 / (double)c_n) : 0.0;
                    printf("[IPC/CFC/RTRL] Col(3) Cells=%u | MeanErr(fast=%.3f,slow=%.3f) | MeanLP=%.4f | MeanVar=%.3f (LowVar=%u) | RtrlLive=%u | PcNaN=%u\n",
                           c_n, sum_ef * invN, sum_es * invN, sum_lp * invN, sum_var * invN, low_var, rtrl_live, pc_nan);
                }
                free(pc_cpu);
                free(rt_cpu);
            }
            prism_sys2_print_audit(nc);
            prism_social_print_audit(&nc->social, &nc->codebook);
            {
                uint32_t ei_exc = 0u, ei_inh = 0u, ndp_cnt = 0u;
                for (uint32_t j = 0u; j < PRISM_GRID_N; ++j) {
                    const NeuroMetaCluster *c = &pool[j];
                    if ((c->flags_role & 3u) != ROLE_RELAY) continue;
                    if (((c->w_local_packed >> 26u) & 3u) != 3u || (c->flags_role & 128u) != 0u) continue;
                    if ((c->seed_hash % 5u) == 0u) ei_inh++; else ei_exc++;
                    if (c->active_mask & PRISM_NDP_BORN_BIT) ndp_cnt++;
                }
                if (nc->exec_enabled && nc->pExec) ((PrismExecState *)nc->pExec)[0].ndp_births = ndp_cnt;
                prism_exec_print_audit(nc, ei_exc, ei_inh, ndp_cnt);
            }
        }
    }
    free(pool);
    return cpu_active;
}

void prism_neuro_run_dream(PrismNeuroCore *nc, PrismVkCtx *vk, VkDescriptorSet dsBus, uint32_t dream_steps) {
    if (dream_steps == 0u) return;
    NeuroMetaCluster *pool = (NeuroMetaCluster *)malloc(sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    prism_neuro_readback_slice(nc, vk, 0u, pool);
    uint32_t eyes = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        if ((pool[i].flags_role & 3u) == ROLE_INPUT) eyes++;
    }
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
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
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };

    nc->st->surprise_accum_q16 = 0u;
    nc->st->surprise_samples   = 0u;
    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
    for (uint32_t s = 0u; s < dream_steps; ++s) {
        prism_neuro_record_step(nc, vk->cmd, dsBus, 0.0f, 999.0f, 0.0f, 900000u + s, 1u, &compBar);
        prism_neuro_record_copy_hot(nc, vk->cmd);
    }
    prism_neuro_record_growth(nc, vk->cmd, dsBus, 0.0f, 999.0f, 0.0f, 900000u + dream_steps, 1, &fillBar);
    VK_CHECK(vkEndCommandBuffer(vk->cmd));
    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(vk->queue));

    NeuroMetaCluster *after = (NeuroMetaCluster *)malloc(sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    prism_neuro_readback_slice(nc, vk, 0u, after);
    double sum_act = 0.0, sum_d = 0.0;
    uint32_t cnt = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        if ((after[i].flags_role & 3u) != 0u) {
            sum_act += fabs((double)after[i].act);
            sum_d   += fabs((double)after[i].act - (double)pool[i].act);
            cnt++;
        }
    }
    double surp = (nc->st->surprise_samples > 0u)
        ? ((double)nc->st->surprise_accum_q16 / (65536.0 * (double)nc->st->surprise_samples)) : 0.0;
    printf("[REM DREAM 3D] Living Veins Closed-Loop (%u steps, Eyes=%u, sensors=OFF) | MeanAct=%.3f | DreamDelta=%.4f | Surprise=%.3f\n",
           dream_steps, eyes, cnt ? (sum_act / cnt) : 0.0, cnt ? (sum_d / cnt) : 0.0, surp);
    free(pool);
    free(after);
}

void prism_neuro_compute_dna_centroid(const PrismNeuroCore *nc, const NeuroMetaCluster *pool,
                                      float out_centroid[6], float *out_hyb_ratio, float *out_temporal_depth)
{
    memset(out_centroid, 0, sizeof(float) * 6u);
    if (out_hyb_ratio)      *out_hyb_ratio      = 0.0f;
    if (out_temporal_depth) *out_temporal_depth = 0.0f;
    if (!nc || !nc->dna || !pool) return;

    double mabs[6] = {0}, sum_tau = 0.0;
    uint32_t cnt = 0u, hyb = 0u, mem_n = 0u;
    for (uint32_t j = 0u; j < PRISM_GRID_N; ++j) {
        const NeuroMetaCluster *c = &pool[j];
        if ((c->flags_role & 3u) != ROLE_RELAY) continue;
        if (((c->w_local_packed >> 26u) & 3u) != 3u || (c->flags_role & 128u) != 0u) continue;
        uint32_t lo = nc->dna[2u * j], hi = nc->dna[2u * j + 1u];
        float g[6];
        g[0] = fabsf((float)(int8_t)(lo & 0xFFu) / 127.0f);
        g[1] = fabsf((float)(int8_t)((lo >>  8u) & 0xFFu) / 127.0f);
        g[2] = fabsf((float)(int8_t)((lo >> 16u) & 0xFFu) / 127.0f);
        g[3] = fabsf((float)(int8_t)((lo >> 24u) & 0xFFu) / 127.0f);
        g[4] = fabsf((float)(int8_t)(hi & 0xFFu) / 127.0f);
        g[5] = fabsf((float)(int8_t)((hi >>  8u) & 0xFFu) / 127.0f);
        float tz = (float)(int8_t)((hi >> 16u) & 0xFFu) / 127.0f;
        float tau = 0.15f + (0.995f - 0.15f) * (tz * 0.5f + 0.5f);
        int ag = 0;
        for (int q = 0; q < 6; ++q) { mabs[q] += g[q]; if (g[q] >= 0.25f) ag++; }
        if (ag >= 2) hyb++;
        if (((c->w_local_packed >> 24u) & 3u) != 0u) mem_n++;
        sum_tau += tau;
        cnt++;
    }
    if (cnt == 0u) return;
    double inv = 1.0 / (double)cnt;
    for (int q = 0; q < 6; ++q) out_centroid[q] = (float)(mabs[q] * inv);
    if (out_hyb_ratio) *out_hyb_ratio = (float)((double)hyb * inv);
    if (out_temporal_depth) {
        float mt = (float)(sum_tau * inv);
        float mr = (float)((double)mem_n * inv);
        *out_temporal_depth = fminf(1.0f, 0.60f * mt + 0.40f * mr);
    }
}

int prism_neuro_load_slot(PrismNeuroCore *nc, PrismVkCtx *vk, uint32_t slot, const char *pnv_path,
                          uint8_t *out_sex, uint8_t *out_gen)
{
    if (!nc || !vk || slot >= PRISM_SWARM_N || !pnv_path) return 0;
    PrismBrain b;
    memset(&b, 0, sizeof(b));
    if (prism_chunk_load_pnv(pnv_path, &b) != 0) return 0;
    if (b.sub_node_count != nc->sub_node_count) {
        fprintf(stderr, "[WARN] Slot %u (%s): SubNodes=%u != shared=%u — skipping slot save overwrite!\n",
                slot, pnv_path, b.sub_node_count, nc->sub_node_count);
    }
    if (out_sex) *out_sex = b.header.bio_sex & 1u;
    if (out_gen) *out_gen = b.header.generation;

    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    if (!pool) { prism_brain_free(&b); return 0; }
    memset(pool, 0, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    uint32_t *dna_s = nc->dna ? (nc->dna + (size_t)slot * PRISM_GRID_N * 2u) : NULL;
    if (dna_s) memset(dna_s, 0, sizeof(uint32_t) * 2u * PRISM_GRID_N);

    for (uint32_t i = 0u; i < b.neo_vox_count; ++i) {
        uint32_t vi = b.neo_voxels[i].voxel_idx;
        if (vi >= PRISM_GRID_N) continue;
        memcpy(&pool[vi], b.neo_voxels[i].cell_words, sizeof(NeuroMetaCluster));
        if (dna_s) {
            dna_s[2u * vi]     = b.neo_voxels[i].dna_lo;
            dna_s[2u * vi + 1] = b.neo_voxels[i].dna_hi;
        }
    }
    prism_neuro_upload_slice(nc, vk, slot, pool);
    if (b.has_exec && nc->exec_enabled && nc->pExec) {
        PrismExecState *es = (PrismExecState *)nc->pExec;
        es[slot] = b.exec_state;
        es[slot].macro_ttl = 0u;
    }
    if (b.wish_count > 0u && b.wishes && nc->sys2_enabled && nc->pWish) {
        ((PrismWish *)nc->pWish)[slot] = b.wishes[0];
    }
    free(pool);
    prism_brain_free(&b);
    return 1;
}

int prism_neuro_save_slot(PrismNeuroCore *nc, PrismVkCtx *vk, uint32_t slot, const char *pnv_path,
                          uint8_t bio_sex, uint8_t generation, uint32_t age_steps)
{
    if (!nc || !vk || slot >= PRISM_SWARM_N || !pnv_path) return 0;
    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    if (!pool) return 0;
    memset(pool, 0, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    prism_neuro_readback_slice(nc, vk, slot, pool);
    const uint32_t *dna_s = nc->dna ? (nc->dna + (size_t)slot * PRISM_GRID_N * 2u) : NULL;

    PrismExecState saved_e0;
    PrismWish      saved_w0;
    int sw_e = 0, sw_w = 0;
    if (slot != 0u && nc->exec_enabled && nc->pExec) {
        PrismExecState *es = (PrismExecState *)nc->pExec;
        saved_e0 = es[0]; es[0] = es[slot]; sw_e = 1;
    }
    if (slot != 0u && nc->sys2_enabled && nc->pWish) {
        PrismWish *ws = (PrismWish *)nc->pWish;
        saved_w0 = ws[0]; ws[0] = ws[slot]; sw_w = 1;
    }
    int ok = prism_prs7_save_from_buffers(
        pnv_path, nc, pool, dna_s, &nc->codebook,
        bio_sex, generation, (uint32_t)(0x9E3779B9u ^ (slot * 2654435761u) ^ age_steps),
        age_steps, 0u, 0u, 1);
    if (sw_e) ((PrismExecState *)nc->pExec)[0] = saved_e0;
    if (sw_w) ((PrismWish *)nc->pWish)[0]      = saved_w0;
    free(pool);
    return ok;
}
