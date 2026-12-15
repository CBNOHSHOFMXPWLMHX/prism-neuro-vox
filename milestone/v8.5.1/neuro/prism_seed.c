#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "prism_neuro.h"
#include "prism_engine.h"

#define VK_CHECK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { fprintf(stderr, "[VK ERR] %d\n", (int)r_); return 0; } } while(0)

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t count;
    uint32_t parent_active;
    PrismRawStats raw_st;
    uint8_t  gamete_chrom;
    uint8_t  pad_b[3];
} PrismSeedHeader;

typedef struct __attribute__((aligned(16))) {
    uint32_t idx;
    uint32_t dna_lo;
    uint32_t dna_hi;
    uint32_t pad0;
    NeuroMetaCluster cell;
} PrismSeedEntry;

static uint32_t pack_ridx(uint32_t x, uint32_t y, uint32_t z) {
    return x + (y << 5u) + (z << 10u);
}

static void unpack_ridx(uint32_t idx, uint32_t *x, uint32_t *y, uint32_t *z) {
    *x = idx & 31u;
    *y = (idx >> 5u) & 31u;
    *z = (idx >> 10u) & 31u;
}

static uint32_t brick_id_of(uint32_t idx) {
    uint32_t x, y, z;
    unpack_ridx(idx, &x, &y, &z);
    return (x >> 2u) | ((y >> 2u) << 3u) | ((z >> 2u) << 6u);
}

static uint32_t encode_c2_slot(uint32_t ridx) {
    uint32_t x, y, z;
    unpack_ridx(ridx, &x, &y, &z);
    if (x < 10u || x > 11u || y < 6u || y >= 26u || z < 6u || z >= 26u) return 0u;
    return (x - 10u) * 400u + (y - 6u) * 20u + (z - 6u) + 1u;
}

static uint32_t decode_c2_slot(uint32_t code) {
    if (code == 0u || code > 800u) return 0xFFFFFFFFu;
    uint32_t cc = code - 1u;
    uint32_t x = 10u + (cc / 400u);
    uint32_t y = 6u + ((cc % 400u) / 20u);
    uint32_t z = 6u + (cc % 20u);
    return pack_ridx(x, y, z);
}

static inline int is_voxel_free(const NeuroMetaCluster *c) {
    return ((c->flags_role & 3u) == 0u) && ((c->flags_role & 128u) == 0u);
}

static uint32_t find_brick_cohesive_voxel(const NeuroMetaCluster *pool, const uint8_t brick_active[512],
                                          uint32_t target_idx) {
    if (is_voxel_free(&pool[target_idx])) return target_idx;
    uint32_t tx, ty, tz;
    unpack_ridx(target_idx, &tx, &ty, &tz);
    uint32_t bx = tx >> 2u, by = ty >> 2u, bz = tz >> 2u;

    /* 1. Search inside the SAME 4x4x4 brick first */
    uint32_t best = 0xFFFFFFFFu;
    int best_d2 = 1000000;
    for (uint32_t lx = 0u; lx < 4u; ++lx) {
        uint32_t cx = (bx << 2u) + lx;
        if (cx != tx) continue; /* keep same X layer */
        for (uint32_t ly = 0u; ly < 4u; ++ly) {
            uint32_t cy = (by << 2u) + ly;
            for (uint32_t lz = 0u; lz < 4u; ++lz) {
                uint32_t cz = (bz << 2u) + lz;
                uint32_t cand = pack_ridx(cx, cy, cz);
                if (is_voxel_free(&pool[cand])) {
                    int d2 = (int)(cy - ty) * (int)(cy - ty) + (int)(cz - tz) * (int)(cz - tz);
                    if (d2 < best_d2) { best_d2 = d2; best = cand; }
                }
            }
        }
    }
    if (best < PRISM_GRID_N) return best;

    /* 2. Search inside ALREADY-ACTIVE bricks in the same X brick-slice */
    for (uint32_t aby = 0u; aby < 8u; ++aby) {
        for (uint32_t abz = 0u; abz < 8u; ++abz) {
            uint32_t bid = bx | (aby << 3u) | (abz << 6u);
            if (!brick_active[bid]) continue;
            for (uint32_t ly = 0u; ly < 4u; ++ly) {
                uint32_t cy = (aby << 2u) + ly;
                if (cy < 2u || cy >= 30u) continue;
                for (uint32_t lz = 0u; lz < 4u; ++lz) {
                    uint32_t cz = (abz << 2u) + lz;
                    if (cz < 2u || cz >= 30u) continue;
                    uint32_t cand = pack_ridx(tx, cy, cz);
                    if (is_voxel_free(&pool[cand])) {
                        int d2 = (int)(cy - ty) * (int)(cy - ty) + (int)(cz - tz) * (int)(cz - tz);
                        if (d2 < best_d2) { best_d2 = d2; best = cand; }
                    }
                }
            }
        }
    }
    if (best < PRISM_GRID_N) return best;

    /* 3. Fallback: spiral search in same X layer */
    for (int rad = 1; rad <= 12; ++rad) {
        for (int dy = -rad; dy <= rad; ++dy) {
            for (int dz = -rad; dz <= rad; ++dz) {
                if (abs(dy) != rad && abs(dz) != rad) continue;
                int ny = (int)ty + dy;
                int nz = (int)tz + dz;
                if (ny < 2 || ny >= 30 || nz < 2 || nz >= 30) continue;
                uint32_t cand = pack_ridx(tx, (uint32_t)ny, (uint32_t)nz);
                if (is_voxel_free(&pool[cand])) return cand;
            }
        }
    }
    return 0xFFFFFFFFu;
}

static void eye_dir_vec(uint32_t wl, int is_self_eye, float out[3]) {
    int8_t azq = (int8_t)(wl & 0xFFu);
    int8_t elq = (int8_t)((wl >> 8u) & 0xFFu);
    float scale = is_self_eye ? 0.0174533f : 0.014f;
    float az = (float)azq * scale;
    float el = (float)elq * scale;
    float cp = cosf(el);
    out[0] = cp * cosf(az);
    out[1] = cp * sinf(az);
    out[2] = sinf(el);
}

static float eye_kernel_cos(const NeuroMetaCluster *a, const NeuroMetaCluster *b) {
    float dot = 0.0f, na = 0.0f, nb = 0.0f;
    for (int ch = 0; ch < 8; ++ch) {
        uint32_t wa = (ch < 4) ? a->w_lat_lo : a->w_lat_hi;
        uint32_t wb = (ch < 4) ? b->w_lat_lo : b->w_lat_hi;
        float ka = (float)(int8_t)((wa >> ((ch & 3) * 8)) & 0xFFu) / 127.0f;
        float kb = (float)(int8_t)((wb >> ((ch & 3) * 8)) & 0xFFu) / 127.0f;
        dot += ka * kb;
        na += ka * ka;
        nb += kb * kb;
    }
    if (na < 1e-6f || nb < 1e-6f) return 0.0f;
    return dot / sqrtf(na * nb);
}

static uint32_t cell_owner(const NeuroMetaCluster *c) {
    uint32_t r = c->flags_role & 3u;
    if (r == ROLE_INPUT) {
        uint32_t is_self = (c->active_mask >> 16u) & 1u;
        return is_self ? ((c->w_local_packed >> 26u) & 3u) : 0u;
    }
    if (r == ROLE_RELAY) return (c->w_local_packed >> 26u) & 3u;
    return 0u;
}

int prism_seed_distill(PrismNeuroCore *nc, PrismVkCtx *vk, const char *out_path,
                       float keep_ratio, uint32_t context_phase, int col_mode,
                       uint32_t meiosis_seed, int force_founder) {
    if (!nc || !vk || !out_path) return 0;
    if (!force_founder && nc->bio_sex != 1u) {
        fprintf(stderr, "[BIOLOGY REJECT] Donor is XX Female — only XY Males can distill mating gametes!\n");
        return 0;
    }
    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    if (!pool) return 0;
    prism_neuro_readback_slice(nc, vk, 0u, pool);

    float *motor_score = (float *)calloc(PRISM_GRID_N, sizeof(float));
    float *utility     = (float *)calloc(PRISM_GRID_N, sizeof(float));
    uint32_t *fanout   = (uint32_t *)calloc(PRISM_GRID_N, sizeof(uint32_t));
    uint8_t *keep      = (uint8_t *)calloc(PRISM_GRID_N, sizeof(uint8_t));
    if (!motor_score || !utility || !fanout || !keep) {
        free(pool); free(motor_score); free(utility); free(fanout); free(keep);
        return 0;
    }

    int use_specialist = (col_mode == 2) || (col_mode == 0 && context_phase >= 2u);
    uint32_t spec_phase = 3u;

    uint32_t parent_active = 0u, parent_axons = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        uint32_t r = pool[i].flags_role & 3u;
        if (!r) continue;
        parent_active++;
        if (pool[i].axon_dst0 < PRISM_GRID_N) {
            fanout[pool[i].axon_dst0]++;
            parent_axons++;
        }
        if (pool[i].axon_dst1 < PRISM_GRID_N) {
            fanout[pool[i].axon_dst1]++;
            parent_axons++;
        }
        if (r == ROLE_OUTPUT) {
            motor_score[i] = 1.0f;
            keep[i] = 1u;
            uint32_t r0 = pool[i].crc32c & 0xFFFFu;
            uint32_t r1 = pool[i].crc32c >> 16u;
            if (r0 > 0u && r0 < PRISM_GRID_N) motor_score[r0] += 1.0f;
            if (r1 > 0u && r1 < PRISM_GRID_N) motor_score[r1] += 1.0f;
            uint32_t c2 = decode_c2_slot((pool[i].w_local_packed >> 20u) & 1023u);
            if (c2 < PRISM_GRID_N) motor_score[c2] += 1.0f;
            if (i + 1u < PRISM_GRID_N && (pool[i + 1u].flags_role & 3u) == 0u) {
                const NeuroMetaCluster *m2 = &pool[i + 1u];
                uint32_t words[6] = { m2->w_local_packed, m2->w_lat_lo, m2->w_lat_hi,
                                      m2->axon_dst0, m2->axon_dst1, m2->seed_hash };
                for (int w = 0; w < 6; ++w) {
                    for (int s2 = 0; s2 < 2; ++s2) {
                        uint32_t ac = (words[w] >> (s2 * 12)) & 1023u;
                        uint32_t ridx = decode_c2_slot(ac);
                        if (ridx < PRISM_GRID_N) motor_score[ridx] += 0.9f;
                    }
                }
            }
        }
    }

    /* Propagate motor reach backward 3 hops along LongAxons & parent_id */
    for (int hop = 0; hop < 3; ++hop) {
        float decay = (hop == 0) ? 0.80f : ((hop == 1) ? 0.55f : 0.35f);
        for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
            uint32_t r = pool[i].flags_role & 3u;
            if (!r || motor_score[i] <= 0.0f) continue;
            float prop = fminf(motor_score[i], 2.0f) * decay;
            if (pool[i].axon_dst0 < PRISM_GRID_N) motor_score[pool[i].axon_dst0] += prop;
            if (pool[i].axon_dst1 < PRISM_GRID_N) motor_score[pool[i].axon_dst1] += prop;
            uint32_t owner = (pool[i].w_local_packed >> 26u) & 3u;
            uint32_t mem_mode = (pool[i].w_local_packed >> 24u) & 3u;
            if (r == ROLE_RELAY && owner >= 2u && mem_mode == 0u &&
                pool[i].crc32c > 0u && pool[i].crc32c < PRISM_GRID_N) {
                motor_score[pool[i].crc32c] += prop * 0.8f;
            }
        }
    }

    uint32_t cand_idx[PRISM_GRID_N];
    uint32_t n_cand = 0u, kept = 6u; /* 6 X12 motors already kept */

    if (!use_specialist) {
        /* CORE SPATIAL GAMETE: keep ALL Eyes + top keep_ratio of spatial relays preserving 3D mesh */
        uint32_t core_relays = 0u;
        for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
            uint32_t r = pool[i].flags_role & 3u;
            if (!r || r == ROLE_OUTPUT) continue;
            uint32_t owner = cell_owner(&pool[i]);
            if (owner >= 2u) continue;
            if (r == ROLE_INPUT) {
                keep[i] = 1u;
                kept++;
            } else {
                uint32_t x, y, z;
                unpack_ridx(i, &x, &y, &z);
                float nbr_deg = 0.0f;
                for (int dx = -1; dx <= 1; ++dx) {
                    for (int dy = -1; dy <= 1; ++dy) {
                        for (int dz = -1; dz <= 1; ++dz) {
                            if (dx == 0 && dy == 0 && dz == 0) continue;
                            int nx = (int)x + dx, ny = (int)y + dy, nz = (int)z + dz;
                            if (nx < 0 || nx >= 32 || ny < 0 || ny >= 32 || nz < 0 || nz >= 32) continue;
                            if ((pool[pack_ridx((uint32_t)nx, (uint32_t)ny, (uint32_t)nz)].flags_role & 3u) != 0u) {
                                nbr_deg += 1.0f;
                            }
                        }
                    }
                }
                utility[i] = (0.35f + fabsf(pool[i].act) + pool[i].morph_y + 0.15f * pool[i].energy)
                           + 0.50f * (nbr_deg / 26.0f)
                           + 0.80f * fminf(motor_score[i], 3.0f)
                           + ((owner == 1u) ? 0.35f : 0.0f);
                cand_idx[n_cand++] = i;
                core_relays++;
            }
        }
        uint32_t target_relays = (uint32_t)roundf((float)core_relays * keep_ratio);
        if (target_relays > core_relays) target_relays = core_relays;
        for (uint32_t k = 0u; k < n_cand && k < target_relays; ++k) {
            uint32_t best = k;
            for (uint32_t j = k + 1u; j < n_cand; ++j) {
                if (utility[cand_idx[j]] > utility[cand_idx[best]]) best = j;
            }
            uint32_t tmp = cand_idx[k];
            cand_idx[k] = cand_idx[best];
            cand_idx[best] = tmp;
            keep[cand_idx[k]] = 1u;
            kept++;
        }
    } else {
        /* COGNITIVE SPECIALIST GAMETE: ONLY owner == spec_phase (SelfBornEyes + Concept Tree + Ops) */
        uint32_t spec_relays = 0u;
        for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
            uint32_t r = pool[i].flags_role & 3u;
            if (!r || r == ROLE_OUTPUT) continue;
            uint32_t owner = cell_owner(&pool[i]);
            if (owner != spec_phase) continue;
            if (r == ROLE_INPUT) {
                keep[i] = 1u;
                kept++;
            } else {
                uint32_t depth = (pool[i].active_mask >> 16u) & 3u;
                uint32_t think_op = (pool[i].flags_role >> 4u) & 7u;
                float res_err = (float)((pool[i].active_mask >> 24u) & 0xFFu) / 255.0f;
                utility[i] = ((0.35f + fabsf(pool[i].act) + pool[i].morph_y + 0.15f * pool[i].energy)
                              * (1.0f + 0.8f * fminf(motor_score[i], 3.0f))
                              + 0.80f * (float)depth
                              + (think_op > 0u ? 1.20f : 0.0f))
                           / (1.0f + res_err);
                cand_idx[n_cand++] = i;
                spec_relays++;
            }
        }
        uint32_t target_relays = (uint32_t)roundf((float)spec_relays * keep_ratio);
        if (target_relays > spec_relays) target_relays = spec_relays;
        for (uint32_t k = 0u; k < n_cand && k < target_relays; ++k) {
            uint32_t best = k;
            for (uint32_t j = k + 1u; j < n_cand; ++j) {
                if (utility[cand_idx[j]] > utility[cand_idx[best]]) best = j;
            }
            uint32_t tmp = cand_idx[k];
            cand_idx[k] = cand_idx[best];
            cand_idx[best] = tmp;
            keep[cand_idx[k]] = 1u;
            kept++;
        }

        /* Recursively pull in ALL parent_id ancestors all the way to D0 */
        for (int pass = 0; pass < 4; ++pass) {
            for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
                if (!keep[i]) continue;
                uint32_t r = pool[i].flags_role & 3u;
                uint32_t mem_mode = (pool[i].w_local_packed >> 24u) & 3u;
                if (r == ROLE_RELAY && cell_owner(&pool[i]) >= 2u && mem_mode == 0u &&
                    pool[i].crc32c > 0u && pool[i].crc32c < PRISM_GRID_N &&
                    (pool[pool[i].crc32c].flags_role & 3u) == ROLE_RELAY &&
                    !keep[pool[i].crc32c]) {
                    keep[pool[i].crc32c] = 1u;
                    kept++;
                }
            }
        }
    }

    PrismSeedEntry *entries = (PrismSeedEntry *)aligned_alloc(64, sizeof(PrismSeedEntry) * kept);
    uint32_t out_n = 0u, seed_eyes = 0u, ops_nl = 0u, seed_axons = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        if (!keep[i]) continue;
        NeuroMetaCluster c;
        memcpy(&c, &pool[i], sizeof(NeuroMetaCluster));
        uint32_t r = c.flags_role & 3u;
        if (r == ROLE_INPUT) seed_eyes++;
        if (r == ROLE_RELAY && cell_owner(&c) >= 2u && ((c.flags_role >> 4u) & 7u) > 0u) ops_nl++;
        /* Preserve LongAxons to kept cells OR (for specialist) to owner==0 core coords / SUBCORTEX_SHADOW */
        uint32_t d0 = c.axon_dst0;
        int d0_sub = (d0 < PRISM_GRID_N) && ((pool[d0].flags_role & 128u) != 0u);
        if (d0 < PRISM_GRID_N && (keep[d0] || (use_specialist && (cell_owner(&pool[d0]) == 0u || d0_sub)))) {
            seed_axons++;
        } else {
            c.axon_dst0 = 0xFFFFFFFFu;
        }
        uint32_t d1 = c.axon_dst1;
        int d1_sub = (d1 < PRISM_GRID_N) && ((pool[d1].flags_role & 128u) != 0u);
        if (d1 < PRISM_GRID_N && (keep[d1] || (use_specialist && (cell_owner(&pool[d1]) == 0u || d1_sub)))) {
            seed_axons++;
        } else {
            c.axon_dst1 = 0xFFFFFFFFu;
        }
        entries[out_n].idx = i;
        entries[out_n].dna_lo = nc->dna ? nc->dna[2u * i] : 0u;
        entries[out_n].dna_hi = nc->dna ? nc->dna[2u * i + 1u] : 0u;
        entries[out_n].pad0 = 0u;
        memcpy(&entries[out_n].cell, &c, sizeof(NeuroMetaCluster));
        out_n++;
    }

    FILE *f = fopen(out_path, "wb");
    if (!f) {
        fprintf(stderr, "[PRISM-SEED DISTILL] Failed to open %s\n", out_path);
        free(entries); free(pool); free(motor_score); free(utility); free(fanout); free(keep);
        return 0;
    }
    uint32_t mh = meiosis_seed ^ nc->st[0].active_count ^ nc->lineage_seed ^ out_n ^ (uint32_t)nc->generation;
    mh ^= mh >> 16u; mh *= 0x7FEB352Du; mh ^= mh >> 15u; mh *= 0x846CA68Bu; mh ^= mh >> 16u;
    uint8_t gchrom = (uint8_t)(mh & 1u);

    PrismSeedHeader sh = {
        .magic = PSEED_MAGIC,
        .version = 691u,
        .count = out_n,
        .parent_active = parent_active,
        .gamete_chrom = gchrom
    };
    memset(&sh.raw_st, 0, sizeof(sh.raw_st));
    if (nc->rawSt) sh.raw_st = *nc->rawSt;
    fwrite(&sh, sizeof(sh), 1, f);
    fwrite(entries, sizeof(PrismSeedEntry), out_n, f);

    uint32_t m2_count = 0u;
    PrismSeedEntry m2_entries[6];
    for (uint32_t y = 14u; y <= 16u; ++y) {
        for (uint32_t z = 15u; z <= 16u; ++z) {
            uint32_t m2i = pack_ridx(13u, y, z);
            if (pool[m2i].w_local_packed || pool[m2i].w_lat_lo || pool[m2i].w_lat_hi ||
                pool[m2i].axon_dst0 || pool[m2i].axon_dst1 || pool[m2i].seed_hash) {
                m2_entries[m2_count].idx = m2i;
                memcpy(&m2_entries[m2_count].cell, &pool[m2i], sizeof(NeuroMetaCluster));
                m2_count++;
            }
        }
    }
    fwrite(&m2_count, sizeof(m2_count), 1, f);
    if (m2_count > 0u) fwrite(m2_entries, sizeof(PrismSeedEntry), m2_count, f);
    fclose(f);

    float pct = (parent_active > 0u) ? (100.0f * (float)out_n / (float)parent_active) : 0.0f;
    printf("[PRISM-SEED DISTILL] Donor(%s) -> Meiosis Gamete=%s-sperm | Parent(Active=%u, Axons=%u) -> Seed(Active=%u [%.1f%%], Eyes=%u, Ops_NonLin=%u, Axons=%u) -> %s\n",
           (nc->bio_sex ? "XY Male" : "XX Founder"), (gchrom ? "Y" : "X"),
           parent_active, parent_axons, out_n, pct, seed_eyes, ops_nl, seed_axons, out_path);

    free(entries); free(pool); free(motor_score); free(utility); free(fanout); free(keep);
    return 1;
}

static int load_pseed(const char *path, PrismSeedHeader *sh, PrismSeedEntry **entries,
                      PrismSeedEntry m2_out[6], uint32_t *m2_n) {
    *m2_n = 0u;
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "[PRISM-SEED] Failed to open %s\n", path);
        return 0;
    }
    if (fread(sh, sizeof(*sh), 1, f) != 1 || sh->magic != PSEED_MAGIC || sh->count == 0u || sh->count > PRISM_GRID_N) {
        fprintf(stderr, "[PRISM-SEED] Invalid seed %s\n", path);
        fclose(f);
        return 0;
    }
    *entries = (PrismSeedEntry *)aligned_alloc(64, sizeof(PrismSeedEntry) * sh->count);
    if (!*entries || fread(*entries, sizeof(PrismSeedEntry), sh->count, f) != sh->count) {
        fprintf(stderr, "[PRISM-SEED] Truncated entries in %s\n", path);
        free(*entries);
        fclose(f);
        return 0;
    }
    uint32_t mc = 0u;
    if (fread(&mc, sizeof(mc), 1, f) == 1 && mc <= 6u) {
        *m2_n = mc;
        if (mc > 0u && fread(m2_out, sizeof(PrismSeedEntry), mc, f) != mc) *m2_n = 0u;
    }
    fclose(f);
    return 1;
}

int prism_seed_breed(const char *seed_a_path, const char *seed_b_path, const char *out_pnv_path,
                     uint32_t seed, int do_verify, PrismVkCtx *vk) {
    PrismSeedHeader shA, shB;
    PrismSeedEntry *entA = NULL, *entB = NULL;
    PrismSeedEntry m2A[6], m2B[6];
    uint32_t nm2A = 0u, nm2B = 0u;
    if (!load_pseed(seed_a_path, &shA, &entA, m2A, &nm2A)) return 0;
    if (!load_pseed(seed_b_path, &shB, &entB, m2B, &nm2B)) { free(entA); return 0; }

    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    uint32_t *remapA = (uint32_t *)malloc(sizeof(uint32_t) * PRISM_GRID_N);
    uint32_t *remapB = (uint32_t *)malloc(sizeof(uint32_t) * PRISM_GRID_N);
    uint8_t brick_active[512];
    if (!pool || !remapA || !remapB) {
        free(entA); free(entB); free(pool); free(remapA); free(remapB);
        return 0;
    }
    memset(pool, 0, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    memset(brick_active, 0, sizeof(brick_active));
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) { remapA[i] = 0xFFFFFFFFu; remapB[i] = 0xFFFFFFFFu; }

    /* 1. Shared X12 Motor Fusion */
    uint32_t motor_idx[6], n_motors = 0u;
    for (uint32_t i = 0u; i < shA.count; ++i) {
        if ((entA[i].cell.flags_role & 3u) == ROLE_OUTPUT) {
            uint32_t idx = entA[i].idx;
            memcpy(&pool[idx], &entA[i].cell, sizeof(NeuroMetaCluster));
            brick_active[brick_id_of(idx)] = 1u;
            remapA[idx] = idx;
            remapB[idx] = idx;
            if (n_motors < 6u) motor_idx[n_motors++] = idx;
        }
    }
    for (uint32_t i = 0u; i < shB.count; ++i) {
        if ((entB[i].cell.flags_role & 3u) == ROLE_OUTPUT) {
            uint32_t idx = entB[i].idx;
            if ((pool[idx].flags_role & 3u) == ROLE_OUTPUT) {
                int8_t bA = (int8_t)((pool[idx].flags_role >> 8u) & 0xFFu);
                int8_t bB = (int8_t)((entB[i].cell.flags_role >> 8u) & 0xFFu);
                int bM = (bA + bB) / 2;
                pool[idx].flags_role = (pool[idx].flags_role & 0xFFFF00FFu) | ((uint32_t)(bM & 0xFF) << 8u);
                uint32_t c2B = entB[i].cell.w_local_packed & 0xFFF00000u;
                pool[idx].w_local_packed = (pool[idx].w_local_packed & 0x000FFFFFu) | c2B;
            } else {
                memcpy(&pool[idx], &entB[i].cell, sizeof(NeuroMetaCluster));
                brick_active[brick_id_of(idx)] = 1u;
                if (n_motors < 6u) motor_idx[n_motors++] = idx;
            }
            remapB[idx] = idx;
        }
    }

    /* 2. Place ALL SeedA cells at their EXACT original (x, y, z) coordinates */
    uint32_t eyesA_idx[512], n_eyesA = 0u, child_eyes = 0u, dedup_eyes = 0u;
    uint32_t relA[512], n_relA = 0u, relB[512], n_relB = 0u;
    for (uint32_t i = 0u; i < shA.count; ++i) {
        uint32_t r = entA[i].cell.flags_role & 3u;
        if (r == ROLE_OUTPUT || r == 0u) continue;
        uint32_t dst = entA[i].idx;
        if ((pool[dst].flags_role & 3u) != 0u) continue;
        memcpy(&pool[dst], &entA[i].cell, sizeof(NeuroMetaCluster));
        brick_active[brick_id_of(dst)] = 1u;
        remapA[dst] = dst;
        if (r == ROLE_INPUT) {
            if (n_eyesA < 512u) eyesA_idx[n_eyesA++] = dst;
            child_eyes++;
        } else if (r == ROLE_RELAY) {
            uint32_t rx = dst & 31u;
            if (rx >= 8u && rx <= 10u && n_relA < 512u) relA[n_relA++] = dst;
        }
    }

    /* 3. Eye Deduplication & Brick-Cohesive SeedB Placement */
    for (uint32_t i = 0u; i < shB.count; ++i) {
        if ((entB[i].cell.flags_role & 3u) != ROLE_INPUT) continue;
        NeuroMetaCluster eb_copy;
        memcpy(&eb_copy, &entB[i].cell, sizeof(NeuroMetaCluster));
        const NeuroMetaCluster *eb = &eb_copy;
        uint32_t is_self_b = (eb->active_mask >> 16u) & 1u;
        float dirB[3];
        eye_dir_vec(eb->w_local_packed, (int)is_self_b, dirB);
        uint32_t matched = 0xFFFFFFFFu;
        for (uint32_t e = 0u; e < n_eyesA; ++e) {
            const NeuroMetaCluster *ea = &pool[eyesA_idx[e]];
            uint32_t is_self_a = (ea->active_mask >> 16u) & 1u;
            if (is_self_a != is_self_b) continue;
            float dirA[3];
            eye_dir_vec(ea->w_local_packed, (int)is_self_a, dirA);
            float ddot = dirA[0] * dirB[0] + dirA[1] * dirB[1] + dirA[2] * dirB[2];
            if (ddot < cosf(0.12f)) continue;
            if (is_self_b) {
                if (eye_kernel_cos(ea, eb) > 0.90f) { matched = eyesA_idx[e]; break; }
            } else {
                int tA = (int)((ea->w_local_packed >> 18u) & 63u);
                int tB = (int)((eb->w_local_packed >> 18u) & 63u);
                if (abs(tA - tB) <= 4) { matched = eyesA_idx[e]; break; }
            }
        }
        if (matched < PRISM_GRID_N) {
            remapB[entB[i].idx] = matched;
            dedup_eyes++;
        } else {
            uint32_t dst = find_brick_cohesive_voxel(pool, brick_active, entB[i].idx);
            if (dst < PRISM_GRID_N) {
                memcpy(&pool[dst], eb, sizeof(NeuroMetaCluster));
                brick_active[brick_id_of(dst)] = 1u;
                remapB[entB[i].idx] = dst;
                child_eyes++;
            }
        }
    }

    for (uint32_t i = 0u; i < shB.count; ++i) {
        if ((entB[i].cell.flags_role & 3u) == ROLE_RELAY) {
            uint32_t dst = find_brick_cohesive_voxel(pool, brick_active, entB[i].idx);
            if (dst < PRISM_GRID_N) {
                NeuroMetaCluster c;
                memcpy(&c, &entB[i].cell, sizeof(NeuroMetaCluster));
                c.w_local_packed = (c.w_local_packed & ~(3u << 26u)) | (3u << 26u);
                memcpy(&pool[dst], &c, sizeof(NeuroMetaCluster));
                brick_active[brick_id_of(dst)] = 1u;
                remapB[entB[i].idx] = dst;
                uint32_t rx = dst & 31u;
                if (rx >= 8u && rx <= 10u && n_relB < 512u) relB[n_relB++] = dst;
            }
        }
    }

    /* 4. Remap LongAxons (including SeedB -> SeedA exact coords), parent_id, and X12/X13 */
    for (uint32_t i = 0u; i < shA.count; ++i) {
        uint32_t dst = remapA[entA[i].idx];
        if (dst >= PRISM_GRID_N || (pool[dst].flags_role & 3u) == ROLE_OUTPUT) continue;
        uint32_t d0 = entA[i].cell.axon_dst0;
        uint32_t d1 = entA[i].cell.axon_dst1;
        pool[dst].axon_dst0 = (d0 < PRISM_GRID_N) ? remapA[d0] : 0xFFFFFFFFu;
        pool[dst].axon_dst1 = (d1 < PRISM_GRID_N) ? remapA[d1] : 0xFFFFFFFFu;
    }
    for (uint32_t i = 0u; i < shB.count; ++i) {
        uint32_t dst = remapB[entB[i].idx];
        if (dst >= PRISM_GRID_N) continue;
        if ((pool[dst].flags_role & 3u) == ROLE_OUTPUT) {
            uint32_t oc2 = decode_c2_slot((pool[dst].w_local_packed >> 20u) & 1023u);
            uint32_t nc2 = (oc2 < PRISM_GRID_N && remapB[oc2] < PRISM_GRID_N) ? encode_c2_slot(remapB[oc2]) : 0u;
            pool[dst].w_local_packed = (pool[dst].w_local_packed & ~(1023u << 20u)) | (nc2 << 20u);
            continue;
        }
        uint32_t d0 = entB[i].cell.axon_dst0;
        uint32_t d1 = entB[i].cell.axon_dst1;
        if (d0 < PRISM_GRID_N && remapB[d0] < PRISM_GRID_N) pool[dst].axon_dst0 = remapB[d0];
        else if (d0 < PRISM_GRID_N && (pool[d0].flags_role & 3u) != 0u) pool[dst].axon_dst0 = d0;
        else pool[dst].axon_dst0 = 0xFFFFFFFFu;

        if (d1 < PRISM_GRID_N && remapB[d1] < PRISM_GRID_N) pool[dst].axon_dst1 = remapB[d1];
        else if (d1 < PRISM_GRID_N && (pool[d1].flags_role & 3u) != 0u) pool[dst].axon_dst1 = d1;
        else pool[dst].axon_dst1 = 0xFFFFFFFFu;

        uint32_t mem_mode = (pool[dst].w_local_packed >> 24u) & 3u;
        if ((pool[dst].flags_role & 3u) == ROLE_RELAY && mem_mode == 0u &&
            entB[i].cell.crc32c > 0u && entB[i].cell.crc32c < PRISM_GRID_N) {
            uint32_t np = remapB[entB[i].cell.crc32c];
            pool[dst].crc32c = (np < PRISM_GRID_N) ? np : 0u;
        }
    }
    for (uint32_t m = 0u; m < nm2B; ++m) {
        uint32_t m2i = m2B[m].idx;
        NeuroMetaCluster m2;
        memcpy(&m2, &m2B[m].cell, sizeof(NeuroMetaCluster));
        uint32_t words[6] = { m2.w_local_packed, m2.w_lat_lo, m2.w_lat_hi, m2.axon_dst0, m2.axon_dst1, m2.seed_hash };
        for (int w = 0; w < 6; ++w) {
            for (int s2 = 0; s2 < 2; ++s2) {
                uint32_t slot12 = (words[w] >> (s2 * 12)) & 0xFFFu;
                uint32_t ac = slot12 & 1023u;
                uint32_t tq = (slot12 >> 10u) & 3u;
                uint32_t ridx = decode_c2_slot(ac);
                uint32_t nac = (ridx < PRISM_GRID_N && remapB[ridx] < PRISM_GRID_N) ? encode_c2_slot(remapB[ridx]) : 0u;
                if (nac == 0u) tq = 0u;
                uint32_t nslot = nac | (tq << 10u);
                words[w] = (words[w] & ~(0xFFFu << (s2 * 12))) | (nslot << (s2 * 12));
            }
        }
        m2.flags_role = 0u;
        m2.w_local_packed = words[0];
        m2.w_lat_lo = words[1];
        m2.w_lat_hi = words[2];
        m2.axon_dst0 = words[3];
        m2.axon_dst1 = words[4];
        m2.seed_hash = words[5];
        memcpy(&pool[m2i], &m2, sizeof(NeuroMetaCluster));
    }

    /* 5. Spawn 24 Cross-Parent Synthesis Bridges (BIND:14, VETO:10) packed into active bricks */
    uint32_t bridges_born = 0u, bind_n = 0u, veto_n = 0u;
    for (uint32_t b = 0u; b < 24u; ++b) {
        uint32_t bx = 10u + (b & 1u);
        uint32_t by = 8u + ((b * 3u) % 16u);
        uint32_t bz = 8u + ((b * 5u) % 16u);
        uint32_t dst = find_brick_cohesive_voxel(pool, brick_active, pack_ridx(bx, by, bz));
        if (dst >= PRISM_GRID_N) continue;
        uint32_t op = (b < 14u) ? 1u : 4u; /* 14 BIND, 10 VETO */
        uint32_t mem_mode = 1u + (b & 1u);
        NeuroMetaCluster br;
        memset(&br, 0, sizeof(br));
        br.flags_role = 1u | (op << 4u) | ((uint32_t)(-10 & 0xFF) << 8u);
        br.energy = 0.90f;
        br.morph_y = 0.15f;
        br.w_local_packed = 0x00006969u | (mem_mode << 24u) | (3u << 26u);
        br.w_lat_lo = 0x08F808F8u;
        br.w_lat_hi = 0xF80808F8u;
        br.active_mask = 0xFFu;
        br.seed_hash = (seed ^ (b * 0x9E3779B9u)) | 1u;
        br.axon_dst0 = (n_relA > 0u) ? relA[b % n_relA] : 0xFFFFFFFFu;
        br.axon_dst1 = (n_relB > 0u) ? relB[b % n_relB] : 0xFFFFFFFFu;
        memcpy(&pool[dst], &br, sizeof(NeuroMetaCluster));
        brick_active[brick_id_of(dst)] = 1u;
        bridges_born++;
        if (op == 1u) bind_n++; else veto_n++;

        uint32_t c2 = encode_c2_slot(dst);
        if (c2 > 0u && n_motors > 0u) {
            uint32_t mi = motor_idx[b % n_motors];
            uint32_t mx, my, mz;
            unpack_ridx(mi, &mx, &my, &mz);
            uint32_t m2i = pack_ridx(13u, my, mz);
            uint32_t *words[6] = { &pool[m2i].w_local_packed, &pool[m2i].w_lat_lo, &pool[m2i].w_lat_hi,
                                   &pool[m2i].axon_dst0, &pool[m2i].axon_dst1, &pool[m2i].seed_hash };
            int placed_m2 = 0;
            for (int w = 0; w < 6 && !placed_m2; ++w) {
                for (int s2 = 0; s2 < 2 && !placed_m2; ++s2) {
                    uint32_t ac = (*words[w] >> (s2 * 12)) & 1023u;
                    if (ac == 0u) {
                        uint32_t tq = (b & 1u) ? 1u : 2u;
                        *words[w] |= (c2 | (tq << 10u)) << (s2 * 12);
                        placed_m2 = 1;
                    }
                }
            }
        }
    }

    /* 6. Merge RawStats */
    PrismRawStats merged_raw;
    memset(&merged_raw, 0, sizeof(merged_raw));
    for (int ch = 0; ch < 8; ++ch) {
        float vA = shA.raw_st.ema_var[ch];
        float vB = shB.raw_st.ema_var[ch];
        float wsum = vA + vB;
        merged_raw.ema_mean[ch] = (wsum > 1e-6f)
            ? (shA.raw_st.ema_mean[ch] * vA + shB.raw_st.ema_mean[ch] * vB) / wsum
            : 0.5f * (shA.raw_st.ema_mean[ch] + shB.raw_st.ema_mean[ch]);
        merged_raw.ema_var[ch]  = fmaxf(vA, vB);
        merged_raw.coverage[ch] = shA.raw_st.coverage[ch] + shB.raw_st.coverage[ch];
        merged_raw.born_per_ch[ch] = (shA.raw_st.born_per_ch[ch] > shB.raw_st.born_per_ch[ch])
                                   ? shA.raw_st.born_per_ch[ch] : shB.raw_st.born_per_ch[ch];
    }
    merged_raw.probe_samples = (shA.raw_st.probe_samples > shB.raw_st.probe_samples)
                             ? shA.raw_st.probe_samples : shB.raw_st.probe_samples;
    if (merged_raw.probe_samples < 32u) merged_raw.probe_samples = 32u;

    uint32_t child_active = 0u, child_axons = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        if ((pool[i].flags_role & 3u) != 0u) {
            child_active++;
            if (pool[i].axon_dst0 < PRISM_GRID_N) child_axons++;
            if (pool[i].axon_dst1 < PRISM_GRID_N) child_axons++;
        }
    }

    PrismNeuroCore nc;
    if (!prism_neuro_init(&nc, vk, vk->dslBus, 1200u, seed, NULL, NULL, NULL)) {
        free(entA); free(entB); free(pool); free(remapA); free(remapB);
        return 0;
    }
    memcpy(nc.pStage, pool, nc.poolSz);
    nc.st[0].active_count = child_active;
    nc.st[0].eye_count    = child_eyes;
    nc.st[0].nan_count    = 0u;
    *nc.rawSt = merged_raw;
    prism_neuro_upload_slice(&nc, vk, 0u, pool);
    prism_pnv_save(out_pnv_path, &nc, vk, 0u, seed);

    printf("[PRISM-SEED BREED] SeedA(%u) + SeedB(%u) -> Child(Active=%u, Eyes=%u [Dedup=%u], Axons=%u, Bridges=%u [BIND:%u,VETO:%u]) -> %s\n",
           shA.count, shB.count, child_active, child_eyes, dedup_eyes, child_axons,
           bridges_born, bind_n, veto_n, out_pnv_path);

    if (do_verify) prism_neuro_audit_topology(&nc, vk, "BREED", 1);

    prism_neuro_destroy(&nc, vk->dev);
    free(entA); free(entB); free(pool); free(remapA); free(remapB);
    return 1;
}

static uint32_t find_compact_voxel_x(const NeuroMetaCluster *pool, const uint8_t *brick_active, uint32_t sx) {
    for (int pass = 0; pass < 3; ++pass) {
        for (uint32_t sy = (pass == 1 ? 12u : 8u); sy <= (pass == 1 ? 19u : 23u); ++sy) {
            for (uint32_t sz = (pass == 1 ? 12u : 8u); sz <= (pass == 1 ? 19u : 23u); ++sz) {
                uint32_t idx = pack_ridx(sx, sy, sz);
                if (pass == 0 && !brick_active[brick_id_of(idx)]) continue;
                if (is_voxel_free(&pool[idx])) return idx;
            }
        }
    }
    return 0xFFFFFFFFu;
}

int prism_gestation_implant(PrismNeuroCore *nc, PrismVkCtx *vk, const char *male_seed_path, uint32_t seed) {
    (void)seed;
    if (!nc || !vk || !male_seed_path) return 0;
    if (nc->bio_sex != 0u) {
        fprintf(stderr, "[BIOLOGY REJECT] Host is XY Male — only XX Females can gestate!\n");
        return 0;
    }
    PrismSeedHeader shM;
    PrismSeedEntry *entM = NULL;
    PrismSeedEntry m2M[6];
    uint32_t nm2M = 0u;
    if (!load_pseed(male_seed_path, &shM, &entM, m2M, &nm2M)) return 0;

    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    uint32_t *remapM = (uint32_t *)malloc(sizeof(uint32_t) * PRISM_GRID_N);
    uint8_t brick_active[512];
    if (!pool || !remapM) { free(entM); free(pool); free(remapM); return 0; }
    prism_neuro_readback_slice(nc, vk, 0u, pool);
    if (nc->sub_enabled && nc->sub_blocks_cpu && nc->sub_nodes_cpu) {
        const PrismSubBlock *blks = (const PrismSubBlock *)nc->sub_blocks_cpu;
        const PrismSubNode  *nds  = (const PrismSubNode  *)nc->sub_nodes_cpu;
        uint32_t b0_off = blks[0].neuron_offset;
        uint32_t b0_cnt = blks[0].neuron_count;
        for (uint32_t i = 0u; i < b0_cnt; ++i) {
            const PrismSubNode *nd = &nds[b0_off + i];
            uint32_t vox = nd->extra_meta >> 16u;
            uint32_t r   = nd->flags_role & 3u;
            if (vox >= PRISM_GRID_N) continue;
            if (r == ROLE_OUTPUT) {
                if ((pool[vox].flags_role & 3u) != ROLE_OUTPUT) {
                    memset(&pool[vox], 0, sizeof(NeuroMetaCluster));
                    pool[vox].w_local_packed = nd->w_local_packed;
                    pool[vox].flags_role     = nd->flags_role;
                    pool[vox].seed_hash      = nd->seed_hash;
                    pool[vox].energy         = 1.0f;
                    pool[vox].active_mask    = 0xFFu;
                    uint32_t l6 = nd->src_pack[3] & 0xFFFFu;
                    uint32_t l7 = nd->src_pack[3] >> 16u;
                    pool[vox].axon_dst0 = (l6 < b0_cnt) ? (nds[b0_off + l6].extra_meta >> 16u) : 0xFFFFFFFFu;
                    pool[vox].axon_dst1 = (l7 < b0_cnt) ? (nds[b0_off + l7].extra_meta >> 16u) : 0xFFFFFFFFu;
                    uint32_t wlo = 0u, whi = 0u;
                    for (int k = 0; k < 8; ++k) {
                        uint32_t tq = (nd->w_local_packed >> (uint32_t)(k * 2)) & 3u;
                        int8_t sh   = (tq == 1u) ? 18 : ((tq == 2u) ? -18 : 0);
                        if (k < 4) wlo |= ((uint32_t)(uint8_t)sh) << (uint32_t)(k * 8);
                        else       whi |= ((uint32_t)(uint8_t)sh) << (uint32_t)((k - 4) * 8);
                    }
                    pool[vox].w_lat_lo = wlo;
                    pool[vox].w_lat_hi = whi;
                }
            } else if ((pool[vox].flags_role & 3u) == 0u) {
                pool[vox].flags_role = 128u | (r << 2u);
                pool[vox].morph_y    = 0.20f;
            }
        }
    }
    uint32_t bk = 0u;
    for (uint32_t y = 14u; y <= 16u; ++y) {
        for (uint32_t z = 15u; z <= 16u; ++z) {
            nc->mother_x12_backup[bk++] = pool[pack_ridx(12u, y, z)];
            nc->mother_x12_backup[bk++] = pool[pack_ridx(13u, y, z)];
        }
    }
    nc->has_mother_x12_backup = 1;
    nc->implant_xy_hash = prism_crc32(&shM, sizeof(shM));
    if (nc->rawSt) nc->mother_raw_backup = *nc->rawSt;
    if (nc->sys2_enabled && nc->pCriticW) {
        memcpy(nc->mother_critic_backup, nc->pCriticW, PRISM_CRITIC_WORDS * sizeof(uint32_t));
    }
    if (nc->exec_enabled && nc->pExec) {
        nc->mother_exec_backup = ((const PrismExecState *)nc->pExec)[0];
    }
    if (nc->sys2_enabled && nc->pWish) {
        memcpy(nc->mother_wish_backup, nc->pWish, sizeof(nc->mother_wish_backup));
    }
    memset(brick_active, 0, sizeof(brick_active));
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) remapM[i] = 0xFFFFFFFFu;

    uint32_t mother_active = 0u, mother_eyes = 0u;
    uint32_t m_rods[256], n_mrods = 0u, motors[6], n_motors = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        uint32_t r = pool[i].flags_role & 3u;
        if (!r) continue;
        if (cell_owner(&pool[i]) >= 2u) pool[i].flags_role |= 128u;
        mother_active++;
        brick_active[brick_id_of(i)] = 1u;
        if (r == ROLE_INPUT) {
            mother_eyes++;
            if (((pool[i].active_mask >> 16u) & 1u) == 0u && n_mrods < 256u) m_rods[n_mrods++] = i;
        } else if (r == ROLE_OUTPUT && n_motors < 6u) {
            motors[n_motors++] = i;
            remapM[i] = i;
        }
    }

    /* Graft Male gamete into compact free voxels tagged owner = 3u (Father's Cognitive Column) */
    uint32_t *dna0 = (uint32_t *)calloc(PRISM_GRID_N * 2u, sizeof(uint32_t));
    if (nc->dna && dna0) memcpy(dna0, nc->dna, sizeof(uint32_t) * 2u * PRISM_GRID_N);
    uint32_t male_eyes_idx[128], n_meyes = 0u, male_relays[512], n_mrel = 0u;
    uint32_t male_active = 0u, male_eyes = 0u, male_nonlin = 0u;
    for (uint32_t i = 0u; i < shM.count; ++i) {
        uint32_t r = entM[i].cell.flags_role & 3u;
        if (r == 0u || r == ROLE_OUTPUT) continue;
        uint32_t ex, ey, ez;
        unpack_ridx(entM[i].idx, &ex, &ey, &ez);
        uint32_t dst = find_compact_voxel_x(pool, brick_active, ex);
        if (dst >= PRISM_GRID_N) dst = find_brick_cohesive_voxel(pool, brick_active, entM[i].idx);
        if (dst >= PRISM_GRID_N) continue;
        NeuroMetaCluster c;
        memcpy(&c, &entM[i].cell, sizeof(NeuroMetaCluster));
        c.w_local_packed = (c.w_local_packed & ~(3u << 26u)) | (3u << 26u);
        c.flags_role &= ~128u;
        memcpy(&pool[dst], &c, sizeof(NeuroMetaCluster));
        if (dna0) {
            dna0[2u * dst]     = entM[i].dna_lo;
            dna0[2u * dst + 1] = entM[i].dna_hi;
        }
        brick_active[brick_id_of(dst)] = 1u;
        remapM[entM[i].idx] = dst;
        male_active++;
        if (r == ROLE_INPUT) {
            male_eyes++;
            if (n_meyes < 128u) male_eyes_idx[n_meyes++] = dst;
        } else if (r == ROLE_RELAY) {
            if (((c.flags_role >> 4u) & 7u) > 0u || (dna0 && (dna0[2u * dst] | dna0[2u * dst + 1]) != 0u)) male_nonlin++;
            if (n_mrel < 512u) male_relays[n_mrel++] = dst;
        }
    }

    /* Remap Male LongAxons, parent_id, and X12/X13 pointers */
    for (uint32_t i = 0u; i < shM.count; ++i) {
        uint32_t dst = remapM[entM[i].idx];
        if (dst >= PRISM_GRID_N) continue;
        if ((pool[dst].flags_role & 3u) == ROLE_OUTPUT) {
            uint32_t oc2 = decode_c2_slot((entM[i].cell.w_local_packed >> 20u) & 1023u);
            uint32_t nc2 = (oc2 < PRISM_GRID_N && remapM[oc2] < PRISM_GRID_N) ? encode_c2_slot(remapM[oc2]) : 0u;
            pool[dst].w_local_packed = (pool[dst].w_local_packed & ~(1023u << 20u)) | (nc2 << 20u);
            continue;
        }
        uint32_t d0 = entM[i].cell.axon_dst0, d1 = entM[i].cell.axon_dst1;
        if (d0 < PRISM_GRID_N && remapM[d0] < PRISM_GRID_N) pool[dst].axon_dst0 = remapM[d0];
        else if (d0 < PRISM_GRID_N && !is_voxel_free(&pool[d0])) pool[dst].axon_dst0 = d0;
        else pool[dst].axon_dst0 = 0xFFFFFFFFu;
        if (d1 < PRISM_GRID_N && remapM[d1] < PRISM_GRID_N) pool[dst].axon_dst1 = remapM[d1];
        else if (d1 < PRISM_GRID_N && !is_voxel_free(&pool[d1])) pool[dst].axon_dst1 = d1;
        else pool[dst].axon_dst1 = 0xFFFFFFFFu;
        uint32_t mem_mode = (pool[dst].w_local_packed >> 24u) & 3u;
        if ((pool[dst].flags_role & 3u) == ROLE_RELAY && mem_mode == 0u &&
            entM[i].cell.crc32c > 0u && entM[i].cell.crc32c < PRISM_GRID_N) {
            uint32_t np = remapM[entM[i].cell.crc32c];
            pool[dst].crc32c = (np < PRISM_GRID_N) ? np : 0u;
        }
    }
    for (uint32_t m = 0u; m < nm2M; ++m) {
        uint32_t m2i = m2M[m].idx;
        NeuroMetaCluster m2;
        memcpy(&m2, &m2M[m].cell, sizeof(NeuroMetaCluster));
        uint32_t words[6] = { m2.w_local_packed, m2.w_lat_lo, m2.w_lat_hi, m2.axon_dst0, m2.axon_dst1, m2.seed_hash };
        for (int w = 0; w < 6; ++w) {
            for (int s2 = 0; s2 < 2; ++s2) {
                uint32_t slot12 = (words[w] >> (s2 * 12)) & 0xFFFu;
                uint32_t ac = slot12 & 1023u, tq = (slot12 >> 10u) & 3u;
                uint32_t ridx = decode_c2_slot(ac);
                uint32_t nac = (ridx < PRISM_GRID_N && remapM[ridx] < PRISM_GRID_N) ? encode_c2_slot(remapM[ridx]) : 0u;
                if (nac == 0u) tq = 0u;
                uint32_t nslot = nac | (tq << 10u);
                words[w] = (words[w] & ~(0xFFFu << (s2 * 12))) | (nslot << (s2 * 12));
            }
        }
        m2.flags_role = 0u;
        m2.w_local_packed = words[0]; m2.w_lat_lo = words[1]; m2.w_lat_hi = words[2];
        m2.axon_dst0 = words[3]; m2.axon_dst1 = words[4]; m2.seed_hash = words[5];
        memcpy(&pool[m2i], &m2, sizeof(NeuroMetaCluster));
    }

    /* Wire 16 cross-parent bridges from Mother's X8..X10 (owner=0) relays -> Father's owner=3u tree */
    uint32_t m_x810[256], n_mx810 = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N && n_mx810 < 256u; ++i) {
        uint32_t mx, my, mz;
        unpack_ridx(i, &mx, &my, &mz);
        uint32_t pr = pool[i].flags_role & 3u;
        int is_mom_rel = (pr == ROLE_RELAY && cell_owner(&pool[i]) == 0u)
                      || (pr == 0u && ((pool[i].flags_role & 128u) != 0u) && (((pool[i].flags_role >> 2u) & 3u) == ROLE_RELAY));
        if (mx >= 8u && mx <= 10u && is_mom_rel) {
            m_x810[n_mx810++] = i;
        }
    }
    for (uint32_t b = 0u; b < 16u && n_mrel > 0u && n_mx810 > 0u; ++b) {
        uint32_t mr = male_relays[(b * 13u) % n_mrel];
        if (pool[mr].axon_dst1 >= PRISM_GRID_N) {
            pool[mr].axon_dst1 = m_x810[(b * 7u) % n_mx810];
        }
    }

    uint32_t preg_active = mother_active + male_active;
    uint32_t preg_eyes   = mother_eyes + male_eyes;
    for (uint32_t aid = 0u; aid < PRISM_SWARM_N; ++aid) {
        prism_neuro_upload_slice(nc, vk, aid, pool);
        if (nc->dna && dna0) memcpy(nc->dna + (size_t)aid * PRISM_GRID_N * 2u, dna0, sizeof(uint32_t) * 2u * PRISM_GRID_N);
        nc->st[aid].active_count = preg_active;
        nc->st[aid].eye_count    = preg_eyes;
        nc->st[aid].nan_count    = 0u;
    }
    free(dna0);
    nc->gamete_chrom = shM.gamete_chrom & 1u;
    if (nc->rawSt) {
        for (int ch = 0; ch < 8; ++ch) {
            if (shM.raw_st.ema_var[ch] > nc->rawSt->ema_var[ch]) {
                nc->rawSt->ema_mean[ch] = shM.raw_st.ema_mean[ch];
                nc->rawSt->ema_var[ch]  = shM.raw_st.ema_var[ch];
            }
            nc->rawSt->coverage[ch] += shM.raw_st.coverage[ch];
            if (shM.raw_st.born_per_ch[ch] > nc->rawSt->born_per_ch[ch])
                nc->rawSt->born_per_ch[ch] = shM.raw_st.born_per_ch[ch];
        }
        if (shM.raw_st.probe_samples > nc->rawSt->probe_samples)
            nc->rawSt->probe_samples = shM.raw_st.probe_samples;
    }

    if (nc->sub_enabled) {
        VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
        VkMemoryBarrier fillBar = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
        };
        VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
        prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, 0u, 3, &fillBar);
        VK_CHECK(vkEndCommandBuffer(vk->cmd));
        VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(vk->queue));
    }

    printf("[GESTATION IMPLANT] Mother(Active=%u) + MaleSeed(Active=%u, Eyes=%u, NonLin=%u) + Bridges=16 -> Pregnant(Active=%u)\n",
           mother_active, male_active, male_eyes, male_nonlin, preg_active);

    free(entM); free(pool); free(remapM);
    return 1;
}

int prism_gestation_save_mother(PrismNeuroCore *nc, PrismVkCtx *vk, const char *out_path,
                                uint32_t lifetime_steps, uint32_t seed) {
    if (!nc || !vk || !out_path) return 0;
    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    uint32_t *dna_m        = (uint32_t *)calloc(PRISM_GRID_N * 2u, sizeof(uint32_t));
    if (!pool || !dna_m) { free(pool); free(dna_m); return 0; }
    prism_neuro_readback_slice(nc, vk, 0u, pool);

    uint32_t exact_active = 0u, exact_eyes = 0u, mom_cog = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        uint32_t x, y, z;
        unpack_ridx(i, &x, &y, &z);
        if (x == 14u) { memset(&pool[i], 0, sizeof(NeuroMetaCluster)); continue; }
        if (x == 13u) continue; /* filter X13 slots in pass 2 after surviving cells are known */
        uint32_t r = pool[i].flags_role & 3u;
        if (!r) continue;
        if (r != ROLE_OUTPUT && cell_owner(&pool[i]) >= 2u) {
            if ((pool[i].flags_role & 128u) != 0u) {
                pool[i].flags_role &= ~128u;
                if (nc->dna) {
                    dna_m[2u * i]     = nc->dna[2u * i];
                    dna_m[2u * i + 1] = nc->dna[2u * i + 1];
                }
                mom_cog++;
            } else {
                memset(&pool[i], 0, sizeof(NeuroMetaCluster));
                continue;
            }
        }
        exact_active++;
        if (r == ROLE_INPUT) exact_eyes++;
    }

    /* Pass 2: Restore exact 768 B Mother X12/X13 snapshot if available, else filter pointers */
    if (nc->has_mother_x12_backup) {
        uint32_t bk = 0u;
        for (uint32_t y = 14u; y <= 16u; ++y) {
            for (uint32_t z = 15u; z <= 16u; ++z) {
                pool[pack_ridx(12u, y, z)] = nc->mother_x12_backup[bk++];
                pool[pack_ridx(13u, y, z)] = nc->mother_x12_backup[bk++];
            }
        }
    } else {
        for (uint32_t y = 14u; y <= 16u; ++y) {
            for (uint32_t z = 15u; z <= 16u; ++z) {
                uint32_t mi  = pack_ridx(12u, y, z);
                uint32_t m2i = pack_ridx(13u, y, z);
                if (mom_cog == 0u) {
                    pool[mi].w_local_packed &= 0x000FFFFFu;
                    memset(&pool[m2i], 0, sizeof(NeuroMetaCluster));
                } else {
                    uint32_t c2 = decode_c2_slot((pool[mi].w_local_packed >> 20u) & 1023u);
                    if (c2 >= PRISM_GRID_N || (pool[c2].flags_role & 3u) == 0u) {
                        pool[mi].w_local_packed &= 0x000FFFFFu;
                    }
                    uint32_t *words[6] = { &pool[m2i].w_local_packed, &pool[m2i].w_lat_lo, &pool[m2i].w_lat_hi,
                                           &pool[m2i].axon_dst0, &pool[m2i].axon_dst1, &pool[m2i].seed_hash };
                    for (int w = 0; w < 6; ++w) {
                        for (int s2 = 0; s2 < 2; ++s2) {
                            uint32_t ac = (*words[w] >> (s2 * 12)) & 1023u;
                            uint32_t ridx = decode_c2_slot(ac);
                            if (ac > 0u && (ridx >= PRISM_GRID_N || (pool[ridx].flags_role & 3u) == 0u)) {
                                *words[w] &= ~(0xFFFu << (s2 * 12));
                            }
                        }
                    }
                }
            }
        }
    }

    if (nc->sub_enabled) {
        PrismRawStats saved_raw;
        uint32_t saved_crit[PRISM_CRITIC_WORDS];
        PrismExecState saved_exec;
        PrismWish saved_wish[PRISM_SWARM_N];
        int swapped_raw = 0, swapped_crit = 0, swapped_exec = 0, swapped_wish = 0;
        if (nc->has_mother_x12_backup && nc->rawSt) {
            saved_raw = *nc->rawSt;
            *nc->rawSt = nc->mother_raw_backup;
            swapped_raw = 1;
        }
        if (nc->has_mother_x12_backup && nc->sys2_enabled && nc->pCriticW) {
            memcpy(saved_crit, nc->pCriticW, sizeof(saved_crit));
            memcpy(nc->pCriticW, nc->mother_critic_backup, sizeof(saved_crit));
            swapped_crit = 1;
        }
        if (nc->has_mother_x12_backup && nc->exec_enabled && nc->pExec) {
            saved_exec = ((PrismExecState *)nc->pExec)[0];
            ((PrismExecState *)nc->pExec)[0] = nc->mother_exec_backup;
            swapped_exec = 1;
        }
        if (nc->has_mother_x12_backup && nc->sys2_enabled && nc->pWish) {
            memcpy(saved_wish, nc->pWish, sizeof(saved_wish));
            memcpy(nc->pWish, nc->mother_wish_backup, sizeof(saved_wish));
            swapped_wish = 1;
        }
        int ok = prism_prs7_save_from_buffers(
            out_path, nc, pool, dna_m, &nc->codebook,
            nc->bio_sex, nc->generation, nc->lineage_seed ? nc->lineage_seed : seed,
            lifetime_steps, 0u, 0u, (mom_cog > 0u) ? 1 : 0);
        if (swapped_raw)  *nc->rawSt = saved_raw;
        if (swapped_crit) memcpy(nc->pCriticW, saved_crit, sizeof(saved_crit));
        if (swapped_exec) ((PrismExecState *)nc->pExec)[0] = saved_exec;
        if (swapped_wish) memcpy(nc->pWish, saved_wish, sizeof(saved_wish));
        free(dna_m); free(pool);
        return ok;
    }

    PrismNeuroCore nc_m;
    if (!prism_neuro_init(&nc_m, vk, vk->dslBus, 1200u, seed, NULL, NULL, NULL)) {
        free(dna_m); free(pool); return 0;
    }
    memcpy(nc_m.pStage, pool, nc_m.poolSz);
    if (nc_m.dna) {
        for (uint32_t aid = 0u; aid < PRISM_SWARM_N; ++aid) {
            memcpy(nc_m.dna + (size_t)aid * PRISM_GRID_N * 2u, dna_m, sizeof(uint32_t) * 2u * PRISM_GRID_N);
        }
    }
    free(dna_m);
    nc_m.st[0].active_count = exact_active;
    nc_m.st[0].eye_count    = exact_eyes;
    nc_m.st[0].nan_count    = 0u;
    nc_m.bio_sex      = nc->bio_sex;
    nc_m.generation   = nc->generation;
    nc_m.lineage_seed = nc->lineage_seed;
    if (nc->rawSt) *nc_m.rawSt = *nc->rawSt;
    prism_neuro_upload_slice(&nc_m, vk, 0u, pool);
    int ok = prism_pnv_save(out_path, &nc_m, vk, lifetime_steps, seed);
    prism_neuro_destroy(&nc_m, vk->dev);
    free(pool);
    return ok;
}

int prism_gestation_birth(PrismNeuroCore *nc, PrismVkCtx *vk, const char *out_path,
                          uint32_t seed, int do_verify) {
    if (!nc || !vk || !out_path) return 0;
    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    NeuroMetaCluster *child = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    if (!pool || !child) { free(pool); free(child); return 0; }
    prism_neuro_readback_slice(nc, vk, 0u, pool);
    memset(child, 0, sizeof(NeuroMetaCluster) * PRISM_GRID_N);

    uint32_t rods_copied = 0u, self_eyes = 0u, tree_deep = 0u, nonlin = 0u, active_n = 0u;
    uint32_t *dna_c = (uint32_t *)calloc(PRISM_GRID_N * 2u, sizeof(uint32_t));
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        uint32_t x, y, z;
        unpack_ridx(i, &x, &y, &z);
        if (x == 14u) continue;
        if (x == 13u) {
            memcpy(&child[i], &pool[i], sizeof(NeuroMetaCluster));
            continue;
        }
        uint32_t r = pool[i].flags_role & 3u;
        if (!r) continue;
        if ((pool[i].flags_role & 128u) != 0u) continue;
        if (r == ROLE_OUTPUT) {
            /* Keep Mother's exact-coordinate X12 motor weights, biases, AND X13/c2 cognitive axons */
            memcpy(&child[i], &pool[i], sizeof(NeuroMetaCluster));
            active_n++;
        } else if (cell_owner(&pool[i]) == 0u && r == ROLE_RELAY) {
            /* Exact-Coordinate Maternal Flight Chromosome (owner = 0u) */
            memcpy(&child[i], &pool[i], sizeof(NeuroMetaCluster));
            active_n++;
        } else if (cell_owner(&pool[i]) >= 2u) {
            NeuroMetaCluster c;
            memcpy(&c, &pool[i], sizeof(NeuroMetaCluster));
            if (r == ROLE_INPUT) {
                self_eyes++;
            } else if (r == ROLE_RELAY) {
                if (cell_owner(&pool[i]) == 2u || (c.flags_role & 128u) != 0u) {
                    /* Promote owner=2u Embryo Flight Core -> owner = 0u (native maze3d!) */
                    c.flags_role &= ~128u;
                    c.w_local_packed &= ~(3u << 26u);
                } else {
                    uint32_t dp = (c.active_mask >> 16u) & 3u;
                    if (dp > 0u) tree_deep++;
                    if (nc->dna && dna_c) {
                        dna_c[2u * i]     = nc->dna[2u * i];
                        dna_c[2u * i + 1] = nc->dna[2u * i + 1];
                        if ((dna_c[2u * i] | dna_c[2u * i + 1]) != 0u) nonlin++;
                    }
                }
            }
            memcpy(&child[i], &c, sizeof(NeuroMetaCluster));
            active_n++;
        } else if (r == ROLE_INPUT && ((pool[i].active_mask >> 16u) & 1u) == 0u) {
            memcpy(&child[i], &pool[i], sizeof(NeuroMetaCluster));
            rods_copied++;
            active_n++;
        }
    }

    if (nc->sub_enabled) {
        PrismCodebook child_cb = nc->codebook;
        prism_codebook_newborn_bottleneck(&child_cb, seed);
        uint8_t child_sex = nc->gamete_chrom & 1u;
        uint8_t child_gen = (uint8_t)(nc->generation + 1u);
        uint32_t xx_h = prism_crc32(&nc->lineage_seed, sizeof(nc->lineage_seed));
        uint32_t xy_h = nc->implant_xy_hash;
        int ok = prism_prs7_save_from_buffers(
            out_path, nc, child, dna_c, &child_cb,
            child_sex, child_gen, seed, 0u, xx_h, xy_h, 1);
        printf("[PRS7 BIRTH] Newborn Sex=%s (Mother:XX + Father:%s) | Gen=%u | SubBlocks=%u | NeoActive=%u | SelfBornEyes=%u | TreeD1..D3=%u | NonLinOps=%u | CodebookEnt=%.3f -> %s\n",
               (child_sex ? "XY Male" : "XX Female"), (child_sex ? "Y" : "X"), child_gen,
               nc->sub_block_count, active_n, self_eyes, tree_deep, nonlin,
               prism_codebook_entropy(&child_cb), out_path);
        free(dna_c); free(pool); free(child);
        return ok;
    }

    PrismNeuroCore nc_c;
    if (!prism_neuro_init(&nc_c, vk, vk->dslBus, 1200u, seed, NULL, NULL, NULL)) {
        free(dna_c); free(pool); free(child); return 0;
    }
    memcpy(nc_c.pStage, child, nc_c.poolSz);
    if (nc_c.dna && dna_c) {
        for (uint32_t aid = 0u; aid < PRISM_SWARM_N; ++aid) {
            memcpy(nc_c.dna + (size_t)aid * PRISM_GRID_N * 2u, dna_c, sizeof(uint32_t) * 2u * PRISM_GRID_N);
        }
    }
    free(dna_c);
    for (uint32_t aid = 0u; aid < PRISM_SWARM_N; ++aid) {
        nc_c.st[aid].active_count = active_n;
        nc_c.st[aid].eye_count    = rods_copied + self_eyes;
        nc_c.st[aid].nan_count    = 0u;
        prism_neuro_upload_slice(&nc_c, vk, aid, child);
    }
    nc_c.bio_sex      = nc->gamete_chrom & 1u;
    nc_c.generation   = (uint8_t)(nc->generation + 1u);
    nc_c.lineage_seed = seed;
    if (nc->rawSt) *nc_c.rawSt = *nc->rawSt;

    /* Densely rebuild active bricks on GPU */
    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    VkMemoryBarrier fillBar = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
    };
    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
    prism_neuro_record_growth(&nc_c, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, 0u, 3, &fillBar);
    VK_CHECK(vkEndCommandBuffer(vk->cmd));
    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(vk->queue));
    uint32_t bricks = nc_c.ind->x;

    nc_c.codebook = nc->codebook;
    prism_codebook_newborn_bottleneck(&nc_c.codebook, seed);
    prism_pnv_save(out_path, &nc_c, vk, 0u, seed);
    printf("[GESTATION BIRTH] Newborn Sex=%s (Mother:XX + Father:%s) | Gen=%u | Active=%u, Rods=%u, SelfBornEyes=%u, TreeD1..D3=%u, NonLinOps=%u, Bricks=%u -> %s\n",
           (nc_c.bio_sex ? "XY Male" : "XX Female"), (nc_c.bio_sex ? "Y" : "X"), nc_c.generation,
           active_n, rods_copied, self_eyes, tree_deep, nonlin, bricks, out_path);

    if (do_verify) prism_neuro_audit_topology(&nc_c, vk, "BIRTH", 1);

    prism_neuro_destroy(&nc_c, vk->dev);
    free(pool); free(child);
    return 1;
}
