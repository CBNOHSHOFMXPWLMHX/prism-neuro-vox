#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "prism_neuro.h"
#include "prism_subcortex.h"
#include "prism_engine.h"

static uint32_t cons_hash32(uint32_t x) {
    x ^= x >> 16u; x *= 0x7FEB352Du;
    x ^= x >> 15u; x *= 0x846CA68Bu;
    x ^= x >> 16u;
    return x;
}

static int8_t clamp_snorm8(float v) {
    int q = (int)lroundf(v * 127.0f);
    if (q < -127) q = -127;
    if (q >  127) q =  127;
    return (int8_t)q;
}

static uint32_t pack_snorm4(const float v[4]) {
    return ((uint32_t)(uint8_t)clamp_snorm8(v[0]))
         | ((uint32_t)(uint8_t)clamp_snorm8(v[1]) << 8u)
         | ((uint32_t)(uint8_t)clamp_snorm8(v[2]) << 16u)
         | ((uint32_t)(uint8_t)clamp_snorm8(v[3]) << 24u);
}

static void unpack_snorm4(uint32_t w, float out[4]) {
    out[0] = (float)(int8_t)(w & 0xFFu) / 127.0f;
    out[1] = (float)(int8_t)((w >>  8u) & 0xFFu) / 127.0f;
    out[2] = (float)(int8_t)((w >> 16u) & 0xFFu) / 127.0f;
    out[3] = (float)(int8_t)((w >> 24u) & 0xFFu) / 127.0f;
}

// ============================================================================
// 1. 16-SYMBOL ANTI-COLLAPSE CODEBOOK (FSCL Conscience + MHNG Peer Consensus)
// ============================================================================

void prism_codebook_init(PrismCodebook *cb, uint32_t seed) {
    if (!cb) return;
    memset(cb, 0, sizeof(*cb));
    /* proto[0] = zero/idle attractor; proto[1..15] = unit-norm attractors */
    for (uint32_t s = 1u; s < PRISM_CODEBOOK_SIZE; ++s) {
        float n2 = 0.0f;
        for (uint32_t k = 0u; k < 4u; ++k) {
            uint32_t h = cons_hash32(seed ^ (s * 0x9E3779B9u) ^ (k * 747796405u));
            float v = (float)(int32_t)(h & 0xFFFFu) / 32767.5f - 1.0f;
            cb->proto[s][k] = v;
            n2 += v * v;
        }
        float inv = 1.0f / sqrtf(fmaxf(n2, 1e-6f));
        for (uint32_t k = 0u; k < 4u; ++k) cb->proto[s][k] *= inv;
        cb->usage_cnt[s] = 1u;
    }
}

uint32_t prism_codebook_fscl_quantize(PrismCodebook *cb, const float vec4_in[4],
                                      int do_update, float lr)
{
    if (!cb || !vec4_in) return 0u;
    float in_n2 = vec4_in[0]*vec4_in[0] + vec4_in[1]*vec4_in[1]
                + vec4_in[2]*vec4_in[2] + vec4_in[3]*vec4_in[3];
    if (in_n2 < 1e-4f) {
        cb->usage_cnt[0]++;
        return 0u;
    }
    float inv_in = 1.0f / sqrtf(in_n2);
    float u[4] = { vec4_in[0]*inv_in, vec4_in[1]*inv_in, vec4_in[2]*inv_in, vec4_in[3]*inv_in };

    /* FSCL Conscience: penalize overused symbols proportionally to usage share */
    double tot_u = 15.0;
    for (uint32_t s = 1u; s < PRISM_CODEBOOK_SIZE; ++s) tot_u += (double)cb->usage_cnt[s];

    uint32_t best_s = 1u;
    float best_cost = 1e9f;
    for (uint32_t s = 1u; s < PRISM_CODEBOOK_SIZE; ++s) {
        float d2 = 0.0f;
        for (uint32_t k = 0u; k < 4u; ++k) {
            float df = u[k] - cb->proto[s][k];
            d2 += df * df;
        }
        float freq_ratio = (float)((double)(cb->usage_cnt[s] + 1u) / (tot_u / 15.0));
        float fscl_cost  = d2 * powf(fmaxf(freq_ratio, 0.25f), 0.45f);
        if (fscl_cost < best_cost) { best_cost = fscl_cost; best_s = s; }
    }

    cb->usage_cnt[best_s]++;
    if (do_update && lr > 0.0f) {
        float n2 = 0.0f;
        for (uint32_t k = 0u; k < 4u; ++k) {
            cb->proto[best_s][k] = (1.0f - lr) * cb->proto[best_s][k] + lr * u[k];
            n2 += cb->proto[best_s][k] * cb->proto[best_s][k];
        }
        float inv = 1.0f / sqrtf(fmaxf(n2, 1e-6f));
        for (uint32_t k = 0u; k < 4u; ++k) cb->proto[best_s][k] *= inv;
    }
    return best_s;
}

/* Decentralized MHNG consensus pull between two peer codebooks (Metropolis-Hastings acceptance) */
void prism_codebook_mhng_step(PrismCodebook *cb, const float peer_vec[4], uint32_t sym,
                              float accept_prob, uint32_t rng_seed)
{
    if (!cb || sym == 0u || sym >= PRISM_CODEBOOK_SIZE) return;
    float r01 = (float)(cons_hash32(rng_seed ^ sym) & 0xFFFFu) / 65535.0f;
    if (r01 > accept_prob) return;
    float n2 = 0.0f;
    for (uint32_t k = 0u; k < 4u; ++k) {
        cb->proto[sym][k] = 0.90f * cb->proto[sym][k] + 0.10f * peer_vec[k];
        n2 += cb->proto[sym][k] * cb->proto[sym][k];
    }
    float inv = 1.0f / sqrtf(fmaxf(n2, 1e-6f));
    for (uint32_t k = 0u; k < 4u; ++k) cb->proto[sym][k] *= inv;
}

/* Newborn Iterated Learning Bottleneck: reset ~70% (11/15) symbols at birth, keep top 4 ancestral! */
void prism_codebook_newborn_bottleneck(PrismCodebook *cb, uint32_t seed) {
    if (!cb) return;
    uint32_t order[15];
    for (uint32_t i = 0u; i < 15u; ++i) order[i] = i + 1u;
    for (uint32_t i = 0u; i < 15u; ++i) {
        for (uint32_t j = i + 1u; j < 15u; ++j) {
            if (cb->usage_cnt[order[j]] > cb->usage_cnt[order[i]]) {
                uint32_t t = order[i]; order[i] = order[j]; order[j] = t;
            }
        }
    }
    /* Keep top 4 most-used symbols; re-initialize remaining 11 (~73%) */
    for (uint32_t i = 4u; i < 15u; ++i) {
        uint32_t s = order[i];
        float n2 = 0.0f;
        for (uint32_t k = 0u; k < 4u; ++k) {
            uint32_t h = cons_hash32(seed ^ (s * 0x85EBCA6Bu) ^ (k * 2654435761u));
            float v = (float)(int32_t)(h & 0xFFFFu) / 32767.5f - 1.0f;
            cb->proto[s][k] = v;
            n2 += v * v;
        }
        float inv = 1.0f / sqrtf(fmaxf(n2, 1e-6f));
        for (uint32_t k = 0u; k < 4u; ++k) cb->proto[s][k] *= inv;
        cb->usage_cnt[s] = 1u;
    }
    for (uint32_t i = 0u; i < 4u; ++i) cb->usage_cnt[order[i]] = 4u;
}

float prism_codebook_entropy(const PrismCodebook *cb) {
    if (!cb) return 0.0f;
    double tot = 0.0;
    for (uint32_t s = 1u; s < PRISM_CODEBOOK_SIZE; ++s) tot += (double)cb->usage_cnt[s];
    if (tot < 1e-6) return 0.0f;
    double ent = 0.0;
    for (uint32_t s = 1u; s < PRISM_CODEBOOK_SIZE; ++s) {
        double p = (double)cb->usage_cnt[s] / tot;
        if (p > 1e-9) ent -= p * log2(p);
    }
    return (float)(ent / log2(15.0)); /* [0..1] anti-collapse utilization score */
}

// ============================================================================
// 2. BIO-EPISTEMIC HOMEOSTASIS & AUTONOMOUS SLEEP TRIGGER
// ============================================================================

void prism_homeo_init(PrismHomeoState *h) {
    if (!h) return;
    memset(h, 0, sizeof(*h));
    h->reserve   = 0.85f;
    h->integrity = 1.00f;
    h->load      = 0.05f;
}

int prism_homeo_step_gen(PrismHomeoState *h, uint32_t active_neo, uint32_t idle_cells,
                         float mean_lp, float traced_err, float avg_reward, uint32_t cols)
{
    if (!h) return 0;
    /* Idle cells levy metabolic tax on reserve; active LP + positive reward replenish reserve */
    float idle_tax  = 0.0006f * (float)idle_cells;
    float base_cost = 0.00015f * (float)active_neo;
    float gain      = fmaxf(0.0f, avg_reward) * 0.25f + mean_lp * 4.0f;
    h->reserve = fminf(1.0f, fmaxf(0.0f, h->reserve + gain - base_cost - idle_tax));

    /* Structural penalties hit integrity; starvation at reserve==0 also drains integrity */
    float dmg = fminf(0.35f, 0.003f * (float)cols) + ((h->reserve < 0.05f) ? 0.15f : 0.0f);
    h->integrity = fminf(1.0f, fmaxf(0.05f, h->integrity - dmg));

    /* Fatigue / adenosine accumulates from wakefulness + high prediction surprise */
    h->load = fminf(1.0f, h->load + 0.28f + 0.35f * fminf(traced_err, 1.0f));
    h->epistemic_idx += mean_lp * 100.0f + (float)h->fused_bind_cnt * 0.5f;

    /* Autonomous sleep decision: enter SLEEP_CONSOLIDATION when load >= 0.72 or integrity <= 0.65 */
    if (h->load >= 0.72f || h->integrity <= 0.65f) {
        h->mode_state = 1u;
        return 1;
    }
    h->mode_state = 0u;
    return 0;
}

// ============================================================================
// 3. EXACT GAUSSIAN O-INFORMATION (Omega) + ZipIt!/REPAIR + BIND FUSION + 1D BMR
// ============================================================================

static float pearson_corr(const float *a, const float *b, uint32_t n) {
    double ma = 0.0, mb = 0.0;
    for (uint32_t i = 0u; i < n; ++i) { ma += a[i]; mb += b[i]; }
    ma /= (double)n; mb /= (double)n;
    double sab = 0.0, saa = 0.0, sbb = 0.0;
    for (uint32_t i = 0u; i < n; ++i) {
        double da = a[i] - ma, db = b[i] - mb;
        sab += da * db; saa += da * da; sbb += db * db;
    }
    double den = sqrt(saa * sbb);
    if (den < 1e-8) return 0.0f;
    double r = sab / den;
    if (r >  0.98) r =  0.98;
    if (r < -0.98) r = -0.98;
    return (float)r;
}

/* Exact 3-variable Gaussian O-Information:
 *   Omega > +0.08 -> Redundancy -> ZipIt! Merge + REPAIR Variance Reset
 *   Omega < -0.08 -> Synergy    -> Nonlinear BIND Composition (NEVER linear merge!) */
static float gaussian_o_info(float r_ab, float r_ay, float r_by) {
    double a = r_ab, b = r_ay, c = r_by;
    double det = 1.0 + 2.0 * a * b * c - (a * a + b * b + c * c);
    double den = (1.0 - a * a) * (1.0 - b * b) * (1.0 - c * c);
    if (det <= 1e-9 || den <= 1e-9) return 0.0f;
    double ratio = det / den;
    if (ratio <= 1e-9) return -4.0f;
    return (float)(0.5 * log(ratio));
}

/* Exact 1D Gaussian Savage-Dickey BMR log Bayes Factor (H0: utility = 0 vs H1: utility != 0).
 * Young neurons (small prec_lik) yield log_bf ~ 0 -> automatically protected! */
static float bmr_1d_log_bf01(float mean_u, float var_u, uint32_t age_steps) {
    double pi0      = 1.0;
    double n_eff    = fminf((float)age_steps / 32.0f, 128.0f);
    double prec_lik = n_eff / ((double)var_u + 0.02);
    double lam      = pi0 + prec_lik;
    double m_post   = (prec_lik / lam) * (double)mean_u;
    double log_bf   = 0.5 * log(lam / pi0) - 0.5 * lam * m_post * m_post;
    return (float)log_bf;
}

static uint32_t cons_owner(const NeuroMetaCluster *c) {
    uint32_t r = c->flags_role & 3u;
    if (r == ROLE_INPUT) {
        uint32_t is_self = (c->active_mask >> 16u) & 1u;
        return is_self ? ((c->w_local_packed >> 26u) & 3u) : 0u;
    }
    if (r == ROLE_RELAY) return (c->w_local_packed >> 26u) & 3u;
    return 0u;
}

int prism_sleep_consolidate(PrismNeuroCore *nc, PrismVkCtx *vk,
                            const float *act_hist, const float *y_hist,
                            uint32_t n_frames, uint32_t max_nodes_hist,
                            const uint32_t *hist_vox_ids, uint32_t hist_node_cnt)
{
    if (!nc || !vk || !nc->homeo_enabled) return 0;

    NeuroMetaCluster *pool = (NeuroMetaCluster *)aligned_alloc(64, sizeof(NeuroMetaCluster) * PRISM_GRID_N);
    if (!pool) return 0;
    prism_neuro_readback_slice(nc, vk, 0u, pool);

    /* Readback PcStats for Slot #0 (512 KB) to drive exact 1D BMR + REPAIR */
    VkDeviceSize slotPcSz = (VkDeviceSize)PRISM_GRID_N * sizeof(float) * 4u;
    float *pc_cpu = (float *)calloc(PRISM_GRID_N * 4u, sizeof(float));
    if (pc_cpu && nc->bufPcStats) {
        VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
        VkBufferCopy cp = { 0, 0, slotPcSz };
        vkResetCommandBuffer(vk->cmd, 0);
        vkBeginCommandBuffer(vk->cmd, &binfo);
        vkCmdCopyBuffer(vk->cmd, nc->bufPcStats, nc->bufStage, 1, &cp);
        vkEndCommandBuffer(vk->cmd);
        vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE);
        vkQueueWaitIdle(vk->queue);
        memcpy(pc_cpu, nc->pStage, (size_t)slotPcSz);
    }

    uint32_t zip_merges = 0u, repair_resets = 0u, bind_fusions = 0u;
    uint32_t bmr_pruned = 0u, young_protected = 0u;
    int pool_dirty = 0;

    uint32_t *dna1 = nc->dna ? (nc->dna + PRISM_GRID_N * 2u) : NULL;
    if (dna1) memcpy(dna1, nc->dna, sizeof(uint32_t) * 2u * PRISM_GRID_N);

    /* 1. Exact Gaussian O-Information (strictly gated on N >= 64 snapshots!) */
    if (act_hist && y_hist && hist_vox_ids && n_frames >= PRISM_SLEEP_SNAP_FRAMES && hist_node_cnt >= 2u) {
        uint8_t *consumed = (uint8_t *)calloc(hist_node_cnt, 1);
        uint32_t max_pairs = (hist_node_cnt < 96u) ? hist_node_cnt : 96u;

        for (uint32_t a = 0u; a < max_pairs && zip_merges < 12u; ++a) {
            if (consumed[a]) continue;
            uint32_t va = hist_vox_ids[a];
            if (va >= PRISM_GRID_N || (pool[va].flags_role & 3u) != ROLE_RELAY) continue;
            if (cons_owner(&pool[va]) != 3u || (pool[va].flags_role & 128u) != 0u) continue;
            uint32_t xa = va & 31u;

            const float *sa = act_hist + (size_t)a * n_frames;
            float r_ay = pearson_corr(sa, y_hist, n_frames);

            for (uint32_t b = a + 1u; b < max_pairs; ++b) {
                if (consumed[b]) continue;
                uint32_t vb = hist_vox_ids[b];
                if (vb >= PRISM_GRID_N || (pool[vb].flags_role & 3u) != ROLE_RELAY) continue;
                if (cons_owner(&pool[vb]) != 3u || (pool[vb].flags_role & 128u) != 0u) continue;
                if ((vb & 31u) != xa) continue; /* Same cortical layer */

                const float *sb = act_hist + (size_t)b * n_frames;
                float r_ab = pearson_corr(sa, sb, n_frames);
                float r_by = pearson_corr(sb, y_hist, n_frames);
                float omega = gaussian_o_info(r_ab, r_ay, r_by);

                if (omega > 0.08f && r_ab > 0.55f && zip_merges < 12u) {
                    /* REDUNDANCY -> ZipIt! Merge (B -> A) + MANDATORY REPAIR Variance Reset! */
                    float repair_gain = sqrtf(2.0f / (1.0f + fmaxf(r_ab, 0.0f)));
                    if (repair_gain > 1.414f) repair_gain = 1.414f;

                    /* Merge shadow weights w_lat_lo/hi and apply REPAIR variance rescale */
                    uint32_t new_lo = 0u, new_hi = 0u;
                    for (int s = 0; s < 8; ++s) {
                        uint32_t wa = (s < 4) ? pool[va].w_lat_lo : pool[va].w_lat_hi;
                        uint32_t wb = (s < 4) ? pool[vb].w_lat_lo : pool[vb].w_lat_hi;
                        int sh_a = (int)(int8_t)((wa >> ((s & 3) * 8)) & 0xFFu);
                        int sh_b = (int)(int8_t)((wb >> ((s & 3) * 8)) & 0xFFu);
                        int merged = (int)lroundf(0.5f * (float)(sh_a + sh_b) * repair_gain);
                        if (merged < -120) merged = -120;
                        if (merged >  120) merged =  120;
                        if (s < 4) new_lo |= ((uint32_t)(uint8_t)merged) << ((s & 3) * 8);
                        else       new_hi |= ((uint32_t)(uint8_t)merged) << ((s & 3) * 8);
                    }
                    pool[va].w_lat_lo = new_lo;
                    pool[va].w_lat_hi = new_hi;

                    /* Merge DNA + REPAIR norm restoration (Slot #1 challenger) */
                    if (dna1) {
                        float la[4], lb[4], ha[4], hb[4], lm[4], hm[4];
                        unpack_snorm4(dna1[2u * va],     la);
                        unpack_snorm4(dna1[2u * vb],     lb);
                        unpack_snorm4(dna1[2u * va + 1], ha);
                        unpack_snorm4(dna1[2u * vb + 1], hb);
                        float n2 = 0.0f;
                        for (int q = 0; q < 4; ++q) { lm[q] = 0.5f * (la[q] + lb[q]) * repair_gain; n2 += lm[q] * lm[q]; }
                        hm[0] = 0.5f * (ha[0] + hb[0]) * repair_gain; n2 += hm[0] * hm[0];
                        hm[1] = 0.5f * (ha[1] + hb[1]) * repair_gain; n2 += hm[1] * hm[1];
                        hm[2] = 0.5f * (ha[2] + hb[2]);
                        hm[3] = 0.5f * (ha[3] + hb[3]);
                        float scl = (n2 > 1.56f) ? (1.25f / sqrtf(n2)) : 1.0f;
                        for (int q = 0; q < 4; ++q) lm[q] *= scl;
                        hm[0] *= scl; hm[1] *= scl;
                        dna1[2u * va]     = pack_snorm4(lm);
                        dna1[2u * va + 1] = pack_snorm4(hm);
                    }

                    /* Recycle redundant cell B into reserve (Autophagy) */
                    memset(&pool[vb], 0, sizeof(NeuroMetaCluster));
                    pool[vb].axon_dst0 = 0xFFFFFFFFu;
                    pool[vb].axon_dst1 = 0xFFFFFFFFu;
                    consumed[a] = 1u;
                    consumed[b] = 1u;
                    zip_merges++;
                    repair_resets++;
                    nc->homeo.reserve = fminf(1.0f, nc->homeo.reserve + 0.015f);
                    pool_dirty = 1;
                    break;
                } else if (omega < -0.08f && bind_fusions < 16u) {
                    /* SYNERGY (1+1=3) -> NEVER linear merge! Compose nonlinear BIND gate! */
                    if (pool[vb].axon_dst1 >= PRISM_GRID_N || pool[vb].axon_dst1 == va) {
                        pool[vb].axon_dst1 = va;
                    }
                    if (dna1) {
                        float l4[4], h4[4];
                        unpack_snorm4(dna1[2u * vb],     l4);
                        unpack_snorm4(dna1[2u * vb + 1], h4);
                        l4[1] = fminf(1.0f, l4[1] + 0.35f); /* Boost g_bind! */
                        dna1[2u * vb] = pack_snorm4(l4);
                    }
                    pool[vb].flags_role = (pool[vb].flags_role & ~(7u << 4u)) | (1u << 4u); /* BIND tag */
                    consumed[a] = 1u;
                    consumed[b] = 1u;
                    bind_fusions++;
                    pool_dirty = 1;
                    break;
                }
            }
        }
        free(consumed);
    }

    /* 2. Exact 1D Gaussian BMR Autophagy (Savage-Dickey) -> Archive useful to "DORM" or recycle */
    uint32_t live_col3 = 0u;
    for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
        if ((pool[i].flags_role & 3u) == ROLE_RELAY && cons_owner(&pool[i]) == 3u && (pool[i].flags_role & 128u) == 0u) {
            live_col3++;
        }
    }

    for (uint32_t i = 0u; i < PRISM_GRID_N && bmr_pruned < 16u && live_col3 > 160u; ++i) {
        NeuroMetaCluster *c = &pool[i];
        if ((c->flags_role & 3u) != ROLE_RELAY) continue;
        if (cons_owner(c) != 3u || (c->flags_role & 128u) != 0u) continue;

        uint32_t age = c->flags_role >> 16u;
        float var_u  = pc_cpu ? pc_cpu[i * 4u + 3u] : c->morph_y;
        float mean_u = c->morph_y + 0.5f * fabsf(c->act);
        float log_bf = bmr_1d_log_bf01(mean_u, var_u, age);

        if (age < 128u) {
            young_protected++;
            continue;
        }
        if (log_bf > 1.65f && c->energy < 0.35f) {
            /* If cell had historical utility (high energy trace or deep tree), archive into DORM bank! */
            uint32_t depth = (c->active_mask >> 16u) & 3u;
            if ((depth >= 1u || c->trace > 0.25f) && nc->dormant_count < PRISM_DORMANT_MAX && nc->dormant_bank) {
                PrismNeoVoxel *bank = (PrismNeoVoxel *)nc->dormant_bank;
                PrismNeoVoxel *slot = &bank[nc->dormant_count++];
                slot->voxel_idx = i;
                slot->dna_lo    = nc->dna ? nc->dna[2u * i]     : 0u;
                slot->dna_hi    = nc->dna ? nc->dna[2u * i + 1] : 0u;
                slot->pad0      = age;
                memcpy(slot->cell_words, c, sizeof(NeuroMetaCluster));
            }
            memset(c, 0, sizeof(NeuroMetaCluster));
            c->axon_dst0 = 0xFFFFFFFFu;
            c->axon_dst1 = 0xFFFFFFFFu;
            bmr_pruned++;
            live_col3--;
            nc->homeo.reserve = fminf(1.0f, nc->homeo.reserve + 0.01f);
            pool_dirty = 1;
        }
    }

    /* 3. Update FSCL Codebook from active motor/cortex prototypes + MHNG peer pull */
    for (uint32_t aid = 0u; aid < 4u; ++aid) {
        float proto_v[4] = {
            vk->motor[aid].axis[0], vk->motor[aid].axis[1],
            vk->motor[aid].axis[2], vk->motor[aid].axis[3]
        };
        uint32_t sym = prism_codebook_fscl_quantize(&nc->codebook, proto_v, 1, 0.12f);
        if (aid > 0u && sym > 0u) {
            prism_codebook_mhng_step(&nc->codebook, proto_v, sym, 0.40f, nc->homeo.sleep_cycles * 131u + aid);
        }
    }

    /* 4. Sleep physiological restoration: spend reserve to heal integrity & flush fatigue load */
    if (nc->homeo.reserve >= 0.25f) {
        float heal = fminf(1.0f - nc->homeo.integrity, 0.35f);
        nc->homeo.integrity += heal;
        nc->homeo.reserve    = fmaxf(0.10f, nc->homeo.reserve - 0.12f * heal);
    }
    nc->homeo.load            = 0.08f;
    nc->homeo.mode_state      = 0u;
    nc->homeo.sleep_cycles   += 1u;
    nc->homeo.fused_bind_cnt += bind_fusions;
    nc->homeo.merged_zip_cnt += zip_merges;
    nc->homeo.bmr_pruned_cnt += bmr_pruned;
    nc->homeo.dormant_cnt     = nc->dormant_count;

    if (pool_dirty) {
        uint32_t exact_active = 0u, exact_eyes = 0u;
        for (uint32_t i = 0u; i < PRISM_GRID_N; ++i) {
            uint32_t r = pool[i].flags_role & 3u;
            if (r != 0u) exact_active++;
            if (r == ROLE_INPUT) exact_eyes++;
        }
        nc->st[1].active_count = exact_active;
        nc->st[1].eye_count    = exact_eyes;
        prism_neuro_upload_slice(nc, vk, 1u, pool); /* Write consolidated challenger to Slot #1, protect HoF Slot #0! */
        VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
        VkMemoryBarrier fillBar = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
        };
        vkResetCommandBuffer(vk->cmd, 0);
        vkBeginCommandBuffer(vk->cmd, &binfo);
        prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, 0u, 1, &fillBar);
        vkEndCommandBuffer(vk->cmd);
        vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE);
        vkQueueWaitIdle(vk->queue);
    }

    float cb_ent = prism_codebook_entropy(&nc->codebook);
    printf("[SLEEP CONSOLIDATE #%u] O-Info(N=%u): ZipIt+REPAIR=%u/%u | SynBIND=%u | 1D-BMR(Pruned=%u,YoungProt=%u,Dormant=%u) | CodebookEnt=%.3f | Homeo(Res=%.2f,Int=%.2f,Load=%.2f)\n",
           nc->homeo.sleep_cycles, n_frames, zip_merges, repair_resets, bind_fusions,
           bmr_pruned, young_protected, nc->dormant_count, cb_ent,
           nc->homeo.reserve, nc->homeo.integrity, nc->homeo.load);

    (void)max_nodes_hist;
    free(pc_cpu);
    free(pool);
    return 1;
}
