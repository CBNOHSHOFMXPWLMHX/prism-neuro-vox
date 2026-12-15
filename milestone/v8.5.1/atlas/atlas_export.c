#include "prism_atlas.h"
#include <stdio.h>
#include <sys/stat.h>

static void ensure_dir(const char *p) {
    mkdir(p, 0755);
}

void prism_atlas_export_epoch(const EcoWorldState *w, const char *atlas_dir) {
    if (!w || !atlas_dir) return;

    char d_gen[512], d_cul[512], d_fus[512];
    ensure_dir(atlas_dir);
    snprintf(d_gen, sizeof(d_gen), "%s/genetic_map", atlas_dir);
    snprintf(d_cul, sizeof(d_cul), "%s/cultural_map", atlas_dir);
    snprintf(d_fus, sizeof(d_fus), "%s/fusion_view", atlas_dir);
    ensure_dir(d_gen);
    ensure_dir(d_cul);
    ensure_dir(d_fus);

    /* 1. Genetic Map (pedigree.mmd) */
    char f_gen[560];
    snprintf(f_gen, sizeof(f_gen), "%s/pedigree.mmd", d_gen);
    FILE *fg = fopen(f_gen, "w");
    if (fg) {
        fprintf(fg, "graph TD\n");
        fprintf(fg, "    %% PRISM v8.5.1 PURE CULTURE — Epoch %u Pedigree\n", w->epoch_idx);
        for (uint32_t a = 0; a < 16u; a++) {
            const EcoAgentMeta *ea = &w->agents[a];
            const char *sex = (ea->bio_sex == 0u) ? "XX" : "XY";
            const char *st = ea->alive ? "ALIVE" : "DEAD";
            fprintf(fg, "    A%u[\"Slot %u %s G%u %s<br/>L:%08X E:%.2f Ep:%.2f\"]\n",
                    a, a, sex, ea->generation, st, ea->lineage_hash, ea->energy, ea->epistemic_rank);
            if (ea->parent_xx != 0u) {
                fprintf(fg, "    P%08X[\"Anc %08X\"] --> A%u\n", ea->parent_xx, ea->parent_xx, a);
            }
            if (ea->parent_xy != 0u && ea->parent_xy != ea->parent_xx) {
                fprintf(fg, "    P%08X[\"Anc %08X\"] --> A%u\n", ea->parent_xy, ea->parent_xy, a);
            }
        }
        fclose(fg);
    }

    /* 2. CULTURAL MAP — Real Social Bonds, Mutual Aid & Stigmergy (NO 17th Mind!) */
    char f_cul[560];
    snprintf(f_cul, sizeof(f_cul), "%s/culture_network.mmd", d_cul);
    FILE *fc = fopen(f_cul, "w");
    if (fc) {
        fprintf(fc, "graph LR\n  %% PRISM v8.5.1 Pure Culture Network — Epoch %u\n", w->epoch_idx);
        for (uint32_t i = 0; i < PRISM_ECO_AGENTS; ++i) {
            const EcoAgentMeta *ea = &w->agents[i];
            uint32_t built  = ea->built_cooked & 0xFFFFu;
            uint32_t cooked = ea->built_cooked >> 16u;
            fprintf(fc, "  P%u[\"S#%u %s G%u | %s | Ep=%.2f | Dig=%u Cook=%u Aid=%u\"]\n",
                    i, i, ea->bio_sex ? "XY" : "XX", ea->generation,
                    ea->alive ? "ALIVE" : "DEAD",
                    ea->epistemic_rank, built, cooked, ea->food_shared);
        }
        for (uint32_t i = 0; i < PRISM_ECO_AGENTS; ++i) {
            for (uint32_t j = i + 1u; j < PRISM_ECO_AGENTS; ++j) {
                float b = w->social.bond[i * 16u + j];
                float r = w->social.kin_r[i * 16u + j];
                if (b > 0.15f) {
                    fprintf(fc, "  P%u <-->|Bond=%.2f %s| P%u\n",
                            i, b, (r >= 0.5f ? "KIN" : "ALLY"), j);
                }
            }
        }
        fclose(fc);
    }

    /* 3. FUSION VIEW — Bloodline (XX/XY) x Real Social Traditions */
    char f_fus[560];
    snprintf(f_fus, sizeof(f_fus), "%s/gene_x_culture.mmd", d_fus);
    FILE *ff = fopen(f_fus, "w");
    if (ff) {
        fprintf(ff, "graph TD\n  %% Gene x Pure Culture Fusion — Epoch %u\n", w->epoch_idx);
        for (uint32_t i = 0; i < PRISM_ECO_AGENTS; ++i) {
            const EcoAgentMeta *ea = &w->agents[i];
            fprintf(ff, "  F%u[\"S#%u G%u %s | Ep=%.2f Aid=%u\"]\n",
                    i, i, ea->generation, ea->bio_sex ? "XY" : "XX",
                    ea->epistemic_rank, ea->food_shared);
            for (uint32_t p = 0; p < PRISM_ECO_AGENTS; ++p) {
                if (p == i || !w->agents[p].lineage_hash) continue;
                if (ea->parent_xx == w->agents[p].lineage_hash) fprintf(ff, "  F%u -->|XX Mom| F%u\n", p, i);
                if (ea->parent_xy == w->agents[p].lineage_hash) fprintf(ff, "  F%u -->|XY Dad| F%u\n", p, i);
            }
            for (uint32_t j = i + 1u; j < PRISM_ECO_AGENTS; ++j) {
                float b = w->social.bond[i * 16u + j];
                if (b > 0.25f) {
                    float r = w->social.kin_r[i * 16u + j];
                    fprintf(ff, "  F%u -.->|%s %.2f| F%u\n",
                            i, (r >= 0.5f ? "KIN-BOND" : "CROSS-CLAN"), b, j);
                }
            }
        }
        fclose(ff);
    }
}

void prism_atlas_export_cavern(
    const EcoWorldState *w,
    const CavernPool *pool,
    const float agent_pos[16][3],
    const char *atlas_dir)
{
    if (!w || !pool || !atlas_dir) return;
    char d_wld[512], f_rep[560];
    ensure_dir(atlas_dir);
    snprintf(d_wld, sizeof(d_wld), "%s/world_map", atlas_dir);
    ensure_dir(d_wld);
    snprintf(f_rep, sizeof(f_rep), "%s/cavern_report.txt", d_wld);

    FILE *fr = fopen(f_rep, "w");
    if (!fr) return;

    uint32_t disc_cnt = 0u, v1_cnt = 0u, v2_cnt = 0u;
    for (uint32_t id = 1u; id <= 120u; ++id) {
        if (w->discovered_mask[id >> 5u] & (1u << (id & 31u))) disc_cnt++;
    }
    for (uint32_t bi = 0u; bi < pool->brick_count; ++bi) {
        if (pool->bricks[bi].gen_version >= 2u) v2_cnt++;
        else v1_cnt++;
    }

    fprintf(fr, "=== PRISM v8.5.1 PURE CULTURE — WORLD REPORT ===\n");
    fprintf(fr, "Epoch=%u | gen_version=%u | OpenBricks=%u/%u (v1=%u, v2=%u | %.2f MB VRAM) | DiscoveredAspects=%u/120\n\n",
            w->epoch_idx, pool->current_gen_ver, pool->brick_count, CAVERN_MAX_BRICKS, v1_cnt, v2_cnt,
            (double)(pool->brick_count * sizeof(CavernBrick)) / (1024.0 * 1024.0), disc_cnt);

    fprintf(fr, "2D ASCII Slice (z = 0, x = -24..23, y = -16..15) [. tunnel, # rock, ^ hearth, * quartz/food, @ agent, ? fog]:\n");
    for (int32_t y = 15; y >= -16; --y) {
        for (int32_t x = -24; x <= 23; ++x) {
            char ch = ' ';
            int agent_here = 0;
            for (uint32_t a = 0u; a < 16u; ++a) {
                if (!w->agents[a].alive) continue;
                int32_t ax = (int32_t)agent_pos[a][0];
                int32_t ay = (int32_t)agent_pos[a][1];
                if (ax == x && ay == y) { agent_here = 1; break; }
            }
            if (agent_here) {
                ch = '@';
            } else {
                int32_t bx = (x >= 0) ? (x >> 3) : ((x - 7) >> 3);
                int32_t by = (y >= 0) ? (y >> 3) : ((y - 7) >> 3);
                int32_t bi = cavern_lookup_brick_cpu(pool, bx, by, 0);
                if (bi < 0) {
                    ch = '?';
                } else {
                    uint32_t lv = (uint32_t)(x & 7) + ((uint32_t)(y & 7) << 3u); /* z=0 */
                    uint8_t mat = pool->bricks[bi].vox[lv].mat_id;
                    if (mat == 0u) ch = '.';
                    else if (mat == 32u || mat == 39u) ch = '^';
                    else if (mat == 5u || mat == 51u || mat == 58u ||
                             (mat >= 11u && mat <= 14u) || mat == 33u || mat == 34u || mat == 40u) ch = '*';
                    else ch = '#';
                }
            }
            fputc(ch, fr);
        }
        fputc('\n', fr);
    }

    fprintf(fr, "\nDiscovered Aspects (%u/120):\n", disc_cnt);
    for (uint32_t id = 1u; id <= 120u; ++id) {
        if (w->discovered_mask[id >> 5u] & (1u << (id & 31u))) {
            fprintf(fr, "  [%3u]%s %s\n", id, (id >= 61u ? " [v2]" : "     "), cavern_aspect_name(id));
        }
    }
    fclose(fr);
}
