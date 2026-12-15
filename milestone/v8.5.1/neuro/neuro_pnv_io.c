#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "prism_neuro.h"
#include "prism_subcortex.h"

static uint32_t pnv_cell_owner(const NeuroMetaCluster *c) {
    uint32_t r = c->flags_role & 3u;
    if (r == ROLE_INPUT) {
        uint32_t is_self = (c->active_mask >> 16u) & 1u;
        return is_self ? ((c->w_local_packed >> 26u) & 3u) : 0u;
    }
    if (r == ROLE_RELAY) return (c->w_local_packed >> 26u) & 3u;
    return 0u;
}

int prism_prs7_save_from_buffers(const char *path, const PrismNeuroCore *nc,
                                 const NeuroMetaCluster *pool, const uint32_t *dna0,
                                 const PrismCodebook *cb_override,
                                 uint8_t bio_sex, uint8_t generation, uint32_t lineage_seed,
                                 uint32_t lifetime_steps, uint32_t parent_xx_hash, uint32_t parent_xy_hash,
                                 int include_neo_voxels)
{
    if (!path || !nc || !nc->sub_enabled || !nc->sub_blocks_cpu || !nc->sub_nodes_cpu) return 0;

    PrismBrain b;
    memset(&b, 0, sizeof(b));
    memcpy(b.header.magic, PRISM_CHUNK_MAGIC, 4);
    b.header.abi_version    = PRISM_ABI_VER;
    b.header.bio_sex        = bio_sex & 1u;
    b.header.generation     = generation;
    b.header.lineage_seed   = lineage_seed;
    b.header.parent_xx_hash = parent_xx_hash;
    b.header.parent_xy_hash = parent_xy_hash;
    b.header.feature_mask   = PRISM_FEAT_SUBCORTEX_CSR | PRISM_FEAT_THALAMUS_LOCK;
    b.age_steps             = lifetime_steps;

    if (nc->rawSt) {
        memcpy(b.raw_mean, nc->rawSt->ema_mean, sizeof(b.raw_mean));
        memcpy(b.raw_var,  nc->rawSt->ema_var,  sizeof(b.raw_var));
        b.probe_samples = nc->rawSt->probe_samples ? nc->rawSt->probe_samples : 32u;
    } else {
        b.probe_samples = 32u;
    }

    b.sub_block_count = nc->sub_block_count;
    b.sub_node_count  = nc->sub_node_count;
    b.sub_blocks      = (PrismSubBlock *)malloc((size_t)b.sub_block_count * sizeof(PrismSubBlock));
    b.sub_nodes       = (PrismSubNode  *)malloc((size_t)b.sub_node_count  * sizeof(PrismSubNode));
    if (!b.sub_blocks || !b.sub_nodes) { prism_brain_free(&b); return 0; }
    memcpy(b.sub_blocks, nc->sub_blocks_cpu, (size_t)b.sub_block_count * sizeof(PrismSubBlock));
    memcpy(b.sub_nodes,  nc->sub_nodes_cpu,  (size_t)b.sub_node_count  * sizeof(PrismSubNode));

    if (include_neo_voxels && pool) {
        uint32_t cap = 0u;
        for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
            uint32_t x = i & 31u, y = (i >> 5u) & 31u, z = (i >> 10u) & 31u;
            uint32_t r = pool[i].flags_role & 3u;
            if (r == ROLE_OUTPUT) cap++;
            else if ((r == ROLE_RELAY || r == ROLE_INPUT) && pnv_cell_owner(&pool[i]) >= 2u) cap++;
            else if (x == 13u && y >= 14u && y <= 16u && z >= 15u && z <= 16u) {
                if (pool[i].w_local_packed | pool[i].w_lat_lo | pool[i].w_lat_hi |
                    pool[i].axon_dst0 | pool[i].axon_dst1 | pool[i].seed_hash) cap++;
            }
        }
        if (cap > 0u) {
            b.neo_voxels = (PrismNeoVoxel *)calloc(cap, sizeof(PrismNeoVoxel));
            if (!b.neo_voxels) { prism_brain_free(&b); return 0; }
            uint32_t w = 0u;
            for (uint32_t i = 0u; i < PRISM_GRID_N && w < cap; ++i) {
                uint32_t x = i & 31u, y = (i >> 5u) & 31u, z = (i >> 10u) & 31u;
                uint32_t r = pool[i].flags_role & 3u;
                int take = 0;
                if (r == ROLE_OUTPUT) take = 1;
                else if ((r == ROLE_RELAY || r == ROLE_INPUT) && pnv_cell_owner(&pool[i]) >= 2u) take = 1;
                else if (x == 13u && y >= 14u && y <= 16u && z >= 15u && z <= 16u) {
                    if (pool[i].w_local_packed | pool[i].w_lat_lo | pool[i].w_lat_hi |
                        pool[i].axon_dst0 | pool[i].axon_dst1 | pool[i].seed_hash) take = 1;
                }
                if (!take) continue;
                b.neo_voxels[w].voxel_idx = i;
                b.neo_voxels[w].dna_lo    = dna0 ? dna0[2u * i]     : 0u;
                b.neo_voxels[w].dna_hi    = dna0 ? dna0[2u * i + 1] : 0u;
                memcpy(b.neo_voxels[w].cell_words, &pool[i], sizeof(NeuroMetaCluster));
                w++;
            }
            b.neo_vox_count = w;
        }
        if (dna0) {
            /* Compute exact 6D cognitive DNA centroid for O(1) 64B header mate check */
            double mabs[6] = {0};
            uint32_t cnt = 0u;
            for (uint32_t j = 0u; j < PRISM_GRID_N; ++j) {
                const NeuroMetaCluster *c = &pool[j];
                if ((c->flags_role & 3u) != ROLE_RELAY) continue;
                if (((c->w_local_packed >> 26u) & 3u) != 3u || (c->flags_role & 128u) != 0u) continue;
                uint32_t lo = dna0[2u * j], hi = dna0[2u * j + 1u];
                mabs[0] += fabsf((float)(int8_t)(lo & 0xFFu) / 127.0f);
                mabs[1] += fabsf((float)(int8_t)((lo >>  8u) & 0xFFu) / 127.0f);
                mabs[2] += fabsf((float)(int8_t)((lo >> 16u) & 0xFFu) / 127.0f);
                mabs[3] += fabsf((float)(int8_t)((lo >> 24u) & 0xFFu) / 127.0f);
                mabs[4] += fabsf((float)(int8_t)(hi & 0xFFu) / 127.0f);
                mabs[5] += fabsf((float)(int8_t)((hi >>  8u) & 0xFFu) / 127.0f);
                cnt++;
            }
            if (cnt > 0u) {
                for (int q = 0; q < 6; ++q) b.header.dna_centroid[q] = (float)(mabs[q] / (double)cnt);
            }
        }
    }

    if (nc->sys2_enabled && nc->pCriticW) {
        b.has_critic = 1u;
        b.critic_w   = (uint32_t *)malloc(PRISM_CRITIC_WORDS * sizeof(uint32_t));
        if (b.critic_w) memcpy(b.critic_w, nc->pCriticW, PRISM_CRITIC_WORDS * sizeof(uint32_t));
        b.header.feature_mask |= PRISM_FEAT_DREAM_EFE;
    }
    if (nc->sys2_enabled && nc->pWish && include_neo_voxels) {
        b.wish_count = PRISM_SWARM_N;
        b.wishes     = (PrismWish *)malloc(PRISM_SWARM_N * sizeof(PrismWish));
        if (b.wishes) memcpy(b.wishes, nc->pWish, PRISM_SWARM_N * sizeof(PrismWish));
    }
    if (cb_override) {
        b.has_codebook = 1u;
        b.codebook     = *cb_override;
        b.header.feature_mask |= PRISM_FEAT_CODEBOOK_VQ;
    } else if (nc->homeo_enabled) {
        b.has_codebook = 1u;
        b.codebook     = nc->codebook;
        b.header.feature_mask |= PRISM_FEAT_CODEBOOK_VQ;
    }
    if (nc->dormant_count > 0u && nc->dormant_bank && include_neo_voxels) {
        b.dormant_count  = nc->dormant_count;
        b.dormant_voxels = (PrismNeoVoxel *)malloc((size_t)nc->dormant_count * sizeof(PrismNeoVoxel));
        if (b.dormant_voxels) memcpy(b.dormant_voxels, nc->dormant_bank, (size_t)nc->dormant_count * sizeof(PrismNeoVoxel));
        b.header.feature_mask |= PRISM_FEAT_DORMANT_BANK;
    }
    if (nc->exec_enabled && nc->pExec && include_neo_voxels) {
        b.has_exec   = 1u;
        b.exec_state = ((const PrismExecState *)nc->pExec)[0];
        b.header.feature_mask |= PRISM_FEAT_EXEC_F1F4;
    }

    int rc = prism_chunk_save_pnv(path, &b);
    printf("[PRS7 SAVE] %s -> %s | Sex=%s | Gen=%u | SubBlocks=%u | SubNodes=%u | NeoVoxels=%u | Age=%u\n",
           (b.neo_vox_count > 0u) ? "Hybrid Brain" : "Pure Subcortex",
           path, (b.header.bio_sex ? "XY Male" : "XX Female"), b.header.generation,
           b.sub_block_count, b.sub_node_count, b.neo_vox_count, lifetime_steps);
    prism_brain_free(&b);
    return (rc == 0) ? 1 : 0;
}

int prism_pnv_save(const char *path, PrismNeuroCore *nc, PrismVkCtx *vk,
                   uint32_t lifetime_steps, uint32_t seed) {
    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    if (!pool) return 0;
    prism_neuro_readback_slice(nc, vk, 0u, pool);

    if (nc->sub_enabled && nc->sub_blocks_cpu && nc->sub_nodes_cpu) {
        int ok = prism_prs7_save_from_buffers(
            path, nc, pool, nc->dna, NULL,
            nc->bio_sex, nc->generation, nc->lineage_seed ? nc->lineage_seed : seed,
            lifetime_steps, 0u, 0u, 1);
        free(pool);
        return ok;
    }

    uint32_t exact_active = 0u, exact_eyes = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        uint32_t r = pool[i].flags_role & 3u;
        if (r != 0u) exact_active++;
        if (r == ROLE_INPUT) exact_eyes++;
    }
    nc->st[0].active_count = exact_active;
    nc->st[0].eye_count    = exact_eyes;
    nc->st[0].nan_count    = 0u;
    NeuroStats st_save = nc->st[0];

    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "[PNV SAVE] Failed to open %s\n", path);
        free(pool);
        return 0;
    }
    PnvHeader hdr = {
        .magic = PNV_MAGIC,
        .version = 660u,
        .grid_x = PRISM_GRID_X,
        .grid_y = PRISM_GRID_Y,
        .grid_z = PRISM_GRID_Z,
        .lifetime_steps = lifetime_steps,
        .seed = seed,
        .reserved = 0u
    };
    fwrite(&hdr, sizeof(hdr), 1, f);
    fwrite(&st_save, sizeof(NeuroStats), 1, f);
    fwrite(pool, sizeof(NeuroMetaCluster), PRISM_GRID_N, f);

    /* Versioned "PRS6" trailer (v691: RawStats + Cognitive DNA + XX/XY BioMeta) */
    uint32_t tmagic = PNV_TRAILER_MAGIC;
    uint32_t tver   = 691u;
    PrismRawStats raw_save;
    memset(&raw_save, 0, sizeof(raw_save));
    if (nc->rawSt) raw_save = *nc->rawSt;
    fwrite(&tmagic, sizeof(tmagic), 1, f);
    fwrite(&tver, sizeof(tver), 1, f);
    fwrite(&raw_save, sizeof(PrismRawStats), 1, f);
    if (nc->dna) {
        fwrite(nc->dna, sizeof(uint32_t) * 2u, PRISM_GRID_N, f);
    }
    uint8_t bio[4] = { nc->bio_sex, nc->generation, 0u, 0u };
    uint32_t lseed = nc->lineage_seed ? nc->lineage_seed : seed;
    fwrite(bio, 1, 4, f);
    fwrite(&lseed, sizeof(uint32_t), 1, f);

    fclose(f);
    printf("[PNV SAVE] Immortal Brain -> %s | Sex=%s | Gen=%u | Age=%u steps | Active=%u | Eyes=%u (Born=%u)\n",
           path, (nc->bio_sex ? "XY Male" : "XX Female"), nc->generation,
           lifetime_steps, st_save.active_count, st_save.eye_count, st_save.eyes_born);
    free(pool);
    return 1;
}

int prism_pnv_load(const char *path, NeuroMetaCluster *pool_out, NeuroStats *st_out,
                   uint32_t *lifetime_out, PrismRawStats *raw_out, int *has_raw_out,
                   uint32_t *dna_out, int *has_dna_out,
                   uint8_t *out_sex, uint8_t *out_gen, uint32_t *out_lin) {
    if (has_raw_out) *has_raw_out = 0;
    if (has_dna_out) *has_dna_out = 0;
    if (out_sex) *out_sex = 0u;
    if (out_gen) *out_gen = 0u;
    if (out_lin) *out_lin = 0u;
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "[PNV LOAD] Failed to open %s\n", path);
        return 0;
    }
    PnvHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, f) != 1 || hdr.magic != PNV_MAGIC ||
        hdr.grid_x != PRISM_GRID_X || hdr.grid_y != PRISM_GRID_Y || hdr.grid_z != PRISM_GRID_Z) {
        fprintf(stderr, "[PNV LOAD] Invalid header in %s\n", path);
        fclose(f);
        return 0;
    }
    if (fread(st_out, sizeof(NeuroStats), 1, f) != 1 ||
        fread(pool_out, sizeof(NeuroMetaCluster), PRISM_GRID_N, f) != PRISM_GRID_N) {
        fprintf(stderr, "[PNV LOAD] Truncated brain data in %s\n", path);
        fclose(f);
        return 0;
    }
    uint32_t tmagic = 0u, tver = 0u;
    if (raw_out && fread(&tmagic, sizeof(tmagic), 1, f) == 1 && tmagic == PNV_TRAILER_MAGIC &&
        fread(&tver, sizeof(tver), 1, f) == 1 &&
        fread(raw_out, sizeof(PrismRawStats), 1, f) == 1) {
        if (has_raw_out) *has_raw_out = 1;
        if (tver >= 671u && dna_out &&
            fread(dna_out, sizeof(uint32_t) * 2u, PRISM_GRID_N, f) == PRISM_GRID_N) {
            if (has_dna_out) *has_dna_out = 1;
            if (tver >= 691u) {
                uint8_t bio[4] = {0}; uint32_t lseed = 0u;
                if (fread(bio, 1, 4, f) == 4 && fread(&lseed, sizeof(uint32_t), 1, f) == 1) {
                    if (out_sex) *out_sex = bio[0] & 1u;
                    if (out_gen) *out_gen = bio[1];
                    if (out_lin) *out_lin = lseed;
                }
            }
        }
    }
    fclose(f);
    if (lifetime_out) *lifetime_out = hdr.lifetime_steps;
    printf("[PNV LOAD] Awakened Brain <- %s | Sex=%s | Gen=%u | Age=%u steps | Active=%u | Eyes=%u (Born=%u)\n",
           path, ((out_sex && *out_sex) ? "XY Male" : "XX Female"), (out_gen ? *out_gen : 0u),
           hdr.lifetime_steps, st_out->active_count, st_out->eye_count, st_out->eyes_born);
    return 1;
}
