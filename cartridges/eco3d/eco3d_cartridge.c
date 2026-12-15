#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "prism_abi.h"
#include "prism_eco.h"
#include "prism_atlas.h"
#include "prism_cavern.h"
#include "prism_neuro.h"
#include "prism_subcortex.h"
#include "prism_engine.h"

#ifndef SHADER_DIR
#define SHADER_DIR "build/spv"
#endif

#define VK_CHECK(x) do { VkResult e_ = (x); if (e_ != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at %s:%d\n", e_, __FILE__, __LINE__); exit(1); } } while (0)

typedef struct {
    EcoWorldState         st;
    uint32_t              seed;
    float                 cur_night_phase;
    float                 cur_burn_scale;
    VkBuffer              bufAgents, bufRes, bufMates, bufSocial;
    VkDeviceMemory        memAgents, memRes, memMates, memSocial;
    EcoAgentMeta         *pAgents;
    EcoResource          *pRes;
    struct { uint32_t mate_count, deaths_epoch, births_res, pad0; EcoMateEvent mates[16]; } *pMates;
    EcoSocialMatrix      *pSocial;
    CavernPool           *cav;
    VkBuffer              bufBricks, bufHash, bufAspects, bufReactions, bufMask;
    VkDeviceMemory        memBricks, memHash, memAspects, memReactions, memMask;
    CavernBrick          *pBricks;
    int32_t              *pHash;
    AspectDef            *pAspects;
    ReactionRule         *pReactions;
    uint32_t             *pMask;
    VkDescriptorSetLayout dslEco;
    VkDescriptorPool      dpEco;
    VkDescriptorSet       dsEco;
    VkPipelineLayout      plWorld, plPhys;
    VkShaderModule        smWorld, smPhys;
    VkPipeline            pipeWorld, pipePhys;
} Eco3DCtx;

static float eco_fp16_to_f32(uint16_t h) {
    uint32_t s = ((uint32_t)(h & 0x8000u)) << 16u;
    uint32_t e = (h >> 10u) & 0x1Fu;
    uint32_t m = h & 0x3FFu;
    uint32_t f;
    if (e == 0u) {
        if (m == 0u) f = s;
        else {
            e = 113u;
            while ((m & 0x400u) == 0u) { m <<= 1u; e--; }
            m &= 0x3FFu;
            f = s | (e << 23u) | (m << 13u);
        }
    } else if (e == 31u) {
        f = s | 0x7F800000u | (m << 13u);
    } else {
        f = s | ((e + 112u) << 23u) | (m << 13u);
    }
    float out;
    memcpy(&out, &f, sizeof(out));
    return isfinite(out) ? out : 0.0f;
}

static void eco_spawn_food(EcoWorldState *w, uint32_t count, uint32_t flag_type, uint32_t seed) {
    uint32_t s = seed ^ (w->epoch_idx * 2654435761u + 1337u);
    uint32_t placed = 0u;
    for (uint32_t i = 0u; i < PRISM_ECO_RESOURCES && placed < count; ++i) {
        if (w->resources[i].flags != 0u) continue;
        s ^= s >> 16u; s *= 0x7FEB352Du; s ^= s >> 15u;
        float ang = (float)(s & 1023u) * (6.2831853f / 1024.0f);
        float rad = 2.4f + (float)((s >> 10u) & 255u) * (5.6f / 255.0f);
        float zz  = -2.2f + (float)((s >> 18u) & 255u) * (4.4f / 255.0f);
        w->resources[i].x           = cosf(ang) * rad;
        w->resources[i].y           = sinf(ang) * rad;
        w->resources[i].z           = zz;
        w->resources[i].radius      = 1.05f;
        w->resources[i].biomass     = 1.0f;
        w->resources[i].max_biomass = 1.0f;
        w->resources[i].regen_rate  = (flag_type == 2u) ? 0.0012f : 0.0032f;
        w->resources[i].flags       = flag_type;
        placed++;
    }
}

static void eco_spawn_hearths(EcoWorldState *w) {
    uint32_t hearths = 0u;
    for (uint32_t r = 0u; r < PRISM_ECO_RESOURCES; ++r) {
        if (w->resources[r].flags == 3u) hearths++;
    }
    if (hearths >= 2u) return;
    const float hx[2] = { -2.2f, 2.2f };
    for (uint32_t r = 20u; r < PRISM_ECO_RESOURCES && hearths < 2u; ++r) {
        if (w->resources[r].flags != 0u) continue;
        w->resources[r].x           = hx[hearths];
        w->resources[r].y           = 0.0f;
        w->resources[r].z           = 0.0f;
        w->resources[r].radius      = 1.20f;
        w->resources[r].biomass     = 1.0f;
        w->resources[r].max_biomass = 1.0f;
        w->resources[r].regen_rate  = 0.0f;
        w->resources[r].flags       = 3u;
        hearths++;
    }
}

static void eco_recompute_kinship(EcoWorldState *w) {
    for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
        for (uint32_t j = 0u; j < PRISM_ECO_AGENTS; ++j) {
            if (i == j) { w->social.kin_r[i * 16u + j] = 1.0f; continue; }
            const EcoAgentMeta *a = &w->agents[i], *b = &w->agents[j];
            float r = 0.0f;
            if (a->lineage_hash && (b->parent_xx == a->lineage_hash || b->parent_xy == a->lineage_hash)) r = 1.0f;
            else if (b->lineage_hash && (a->parent_xx == b->lineage_hash || a->parent_xy == b->lineage_hash)) r = 1.0f;
            else if ((a->parent_xx && a->parent_xx == b->parent_xx) || (a->parent_xy && a->parent_xy == b->parent_xy)) r = 0.5f;
            else if (a->generation > 0u && a->generation == b->generation && a->lineage_hash && a->lineage_hash == b->lineage_hash) r = 0.5f;
            w->social.kin_r[i * 16u + j] = r;
        }
    }
}

static void eco_seat_children(EcoWorldState *w, const char *seat_tsv) {
    if (!seat_tsv) return;
    FILE *f = fopen(seat_tsv, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char cpath[128] = {0};
        uint32_t mom_sl = 0u, dad_sl = 0u;
        if (sscanf(line, "%127s\t%u\t%u", cpath, &mom_sl, &dad_sl) != 3) continue;

        /* Prefer dead slot first; if all alive, replace youngest non-elder */
        int target = -1;
        for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
            if (!w->agents[i].alive) { target = (int)i; break; }
        }
        if (target < 0) {
            float low_e = 99.0f;
            for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
                if (w->agents[i].epistemic_rank < 0.70f && w->agents[i].energy < low_e) {
                    low_e = w->agents[i].energy;
                    target = (int)i;
                }
            }
        }
        if (target < 0) break;

        uint32_t m_hash = (mom_sl < PRISM_ECO_AGENTS) ? w->agents[mom_sl].lineage_hash : 0u;
        uint32_t d_hash = (dad_sl < PRISM_ECO_AGENTS) ? w->agents[dad_sl].lineage_hash : 0u;
        EcoAgentMeta *ea = &w->agents[target];
        memset(ea, 0, sizeof(*ea));
        ea->energy         = 1.05f;
        ea->health         = 1.00f;
        ea->fatigue        = 0.00f;
        ea->warmth         = 1.00f;
        ea->epistemic_rank = 0.55f;
        ea->fertility      = 0.90f;
        ea->alive          = 1u;
        ea->parent_xx   = m_hash;
        ea->parent_xy   = d_hash;
        snprintf(w->brain_paths[target], sizeof(w->brain_paths[target]), "%s", cpath);
        w->total_births += 1u;
        printf("  >>> [ECO SEAT] Newborn %s seated in Slot #%d (Mom=#%u, Dad=#%u)\n",
               cpath, target, mom_sl, dad_sl);
    }
    fclose(f);
}

static void eco_print_elder_council_wishes(EcoWorldState *w, const PrismNeuroCore *nc) {
    static const char *CH_NAMES[8] = {
        "ch0(Geometry/Depth)", "ch1(Nourishment/Field)", "ch2(Biomass/Resource)",
        "ch3(ElderBeacon/Shelter)", "ch4(Mating/Pheromone)", "ch5(Thermal/Tribe)",
        "ch6(SurfGradX)", "ch7(SurfGradZ)"
    };
    const PrismWish *ws = (nc && nc->sys2_enabled && nc->pWish) ? (const PrismWish *)nc->pWish : NULL;
    double ch_acc[8] = {0}, dyn_acc[4] = {0}, dv_acc = 0.0, w_sum = 0.0;
    uint32_t disc_alive = 0u, alive_cnt = 0u, tot_eaten = 0u, tot_shared = 0u, tot_delib = 0u;
    uint32_t tot_shelter = 0u, tot_explore = 0u, tot_built = 0u, tot_cooked = 0u;
    uint32_t tot_disc_helps = 0u, tot_kin = 0u, tot_str = 0u, tot_mem = 0u;
    uint32_t tot_sleep = 0u, tot_startle = 0u;
    double sum_bond = 0.0;
    uint32_t bond_cnt = 0u;

    for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
        const EcoAgentMeta *ea = &w->agents[i];
        tot_eaten      += ea->food_eaten;
        tot_shared     += ea->food_shared;
        tot_delib      += ea->deliberate_ticks;
        tot_shelter    += ea->shelter_ticks;
        tot_explore    += ea->explore_ticks;
        tot_sleep      += ea->sleep_ticks;
        tot_startle    += ea->startle_wakes;
        tot_built      += (ea->built_cooked & 0xFFFFu);
        tot_cooked     += (ea->built_cooked >> 16u);
        tot_disc_helps += w->social.discoverer_helps[i];
        tot_kin        += w->social.kin_helps[i];
        tot_str        += w->social.stranger_helps[i];
        tot_mem        += w->social.memorial_takes[i];
        for (uint32_t j = 0u; j < PRISM_ECO_AGENTS; ++j) {
            if (i != j && w->social.bond[i * 16u + j] > 0.01f) {
                sum_bond += w->social.bond[i * 16u + j];
                bond_cnt++;
            }
        }
        if (ea->alive) {
            alive_cnt++;
            if (ea->epistemic_rank >= 0.45f) disc_alive++;
        }
        if (ws) {
            double wt = ea->alive ? (1.0 + 2.0 * (double)ea->epistemic_rank) : 0.5;
            w_sum += wt;
            dv_acc += wt * (double)ws[i].delta_v_gain;
            for (int c = 0; c < 8; ++c) ch_acc[c]  += wt * (double)ws[i].ch_gain[c];
            for (int d = 0; d < 4; ++d) dyn_acc[d] += wt * (double)ws[i].dyn_warp[d];
        }
    }

    int top_ch = 0;
    double top_val = -1.0;
    for (int c = 0; c < 8; ++c) {
        float avg = (w_sum > 0.0) ? (float)(ch_acc[c] / w_sum) : 1.0f;
        w->wish_ch_consensus[c] = avg;
        if (avg > top_val) { top_val = avg; top_ch = c; }
    }
    for (int d = 0; d < 4; ++d) {
        w->wish_dyn_consensus[d] = (w_sum > 0.0) ? (float)(dyn_acc[d] / w_sum) : 0.0f;
    }

    const char *era_lbl = (w->era == 0u) ? "LATENT GENESIS" : ((w->era == 1u) ? "FIRST BOUNTY" : "TRADITIONS");
    printf("\n=== [ELDER COUNCIL & TRADITIONS REPORT | Epoch %u | Era %u (%s)] ===\n",
           w->epoch_idx, w->era, era_lbl);
    printf("  Population: Alive=%u/16 (Disc=%u) | Eaten=%u | Cooked=%u | Built=%u | Shelter=%u | Explore=%u | Sleep=%u | Startle=%u | Matings=%u | Deaths=%u\n",
           alive_cnt, disc_alive, tot_eaten, tot_cooked, tot_built, tot_shelter, tot_explore, tot_sleep, tot_startle, w->mate_count, w->total_deaths);
    printf("  Trad: Aid=%u (Kin=%u/Str=%u) | DiscHelps=%u | Bond=%.3f | Mem=%u | DelibTicks=%u\n",
           tot_shared, tot_kin, tot_str, tot_disc_helps, bond_cnt ? (sum_bond / bond_cnt) : 0.0, tot_mem, tot_delib);
    printf("  Council Wish Intensity: dV_gain=%.4f | Top Desire -> %s (gain=%.3f)\n",
           (w_sum > 0.0) ? (dv_acc / w_sum) : 0.0, CH_NAMES[top_ch], (float)top_val);
    printf("  Channel Consensus: [%.3f, %.3f, %.3f, %.3f, %.3f, %.3f, %.3f, %.3f]\n",
           w->wish_ch_consensus[0], w->wish_ch_consensus[1], w->wish_ch_consensus[2], w->wish_ch_consensus[3],
           w->wish_ch_consensus[4], w->wish_ch_consensus[5], w->wish_ch_consensus[6], w->wish_ch_consensus[7]);
    printf("  Dynamics Warp Desire: [yaw=%+.2f, pitch=%+.2f, thrust=%+.2f, pace=%+.2f]\n",
           w->wish_dyn_consensus[0], w->wish_dyn_consensus[1], w->wish_dyn_consensus[2], w->wish_dyn_consensus[3]);
    if (w->wish_manifest_enabled && (w->wish_ch_consensus[1] > 1.03f || w->wish_ch_consensus[2] > 1.03f)) {
        printf("  >>> [WISH MANIFESTATION] Elder Council prayed for nourishment -> sprouting 4 proto-blooms for next Epoch!\n");
    }
}

static int eco_load_roster_tsv(EcoWorldState *w, const char *tsv_path) {
    FILE *f = fopen(tsv_path, "r");
    if (!f) return 0;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        uint32_t sl = 0u, sx = 0u, el = 0u;
        char bpath[128] = {0};
        if (sscanf(line, "%u\t%u\t%u\t%127s", &sl, &sx, &el, bpath) == 4 && sl < PRISM_ECO_AGENTS) {
            EcoAgentMeta *ea = &w->agents[sl];
            memset(ea, 0, sizeof(*ea));
            ea->energy         = 1.05f;
            ea->health         = 1.00f;
            ea->fatigue        = 0.00f;
            ea->warmth         = 1.00f;
            ea->age_epochs     = el ? 2.0f : 0.0f;
            ea->epistemic_rank = el ? 0.80f : 0.55f;
            ea->fertility      = el ? 0.25f : 0.90f;
            ea->bio_sex        = sx & 1u;
            ea->alive          = 1u;
            snprintf(w->brain_paths[sl], sizeof(w->brain_paths[sl]), "%s", bpath);
        }
    }
    fclose(f);
    return 1;
}

int prism_eco_run_epoch(PrismVkCtx *vk, PrismNeuroCore *nc, void *cart_ctx, const PrismRunCfg *cfg) {
    Eco3DCtx *ec = (Eco3DCtx *)cart_ctx;
    EcoWorldState *w = &ec->st;
    memset(w, 0, sizeof(*w));

    int loaded_world = 0;
    if (cfg->eco_world_path) {
        FILE *wf = fopen(cfg->eco_world_path, "rb");
        if (wf) {
            if (fread(w, sizeof(*w), 1, wf) == 1 && w->magic == PRISM_ECO_MAGIC) {
                loaded_world = 1;
                w->epoch_idx += 1u;
            }
            fclose(wf);
        }
    }
    if (!loaded_world) {
        w->magic = PRISM_ECO_MAGIC;
        w->epoch_idx = 0u;
        w->seed = cfg->seed;
        if (cfg->eco_init_roster) eco_load_roster_tsv(w, cfg->eco_init_roster);
    }

    w->era = cfg->eco_era;
    w->wish_manifest_enabled = cfg->wish_manifest ? 1u : 0u;
    w->mate_count = 0u;

    if (cfg->eco_seat_list) eco_seat_children(w, cfg->eco_seat_list);

    uint32_t pre_alive = 0u;
    for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
        if (w->agents[i].alive) pre_alive++;
    }
    if (w->era >= 1u && pre_alive == 0u) {
        for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
            if (w->brain_paths[i][0]) {
                w->agents[i].alive  = 1u;
                w->agents[i].energy = 1.05f;
                w->agents[i].warmth = 1.00f;
            }
        }
    }

    /* Reset per-epoch stats for living agents and replenish food/hearths */
    for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
        EcoAgentMeta *ea = &w->agents[i];
        ea->food_eaten       = 0u;
        ea->food_shared      = 0u;
        ea->mates_count      = 0u;
        ea->deliberate_ticks = 0u;
        ea->mate_cooldown    = 0u;
        ea->shelter_ticks    = 0u;
        ea->explore_ticks    = 0u;
        ea->held_item        = 0u;
        ea->built_cooked     = 0u;
        ea->memorial_timer   = 0u;
        ea->sleep_ticks      = 0u;
        ea->startle_wakes    = 0u;
        ea->mode_state       = 0u;
        if (ea->alive) {
            ea->energy  = (ea->energy < 0.85f) ? 0.95f : ea->energy;
            ea->health  = (ea->health < 0.85f) ? 1.00f : ea->health;
            ea->fatigue = 0.00f;
            ea->warmth  = 1.0f;
        }
    }
    if (w->era >= 1u) {
        uint32_t existing = 0u;
        for (uint32_t r = 0u; r < PRISM_ECO_RESOURCES; ++r) {
            if (w->resources[r].flags == 1u || w->resources[r].flags == 2u) existing++;
        }
        if (existing < 10u) eco_spawn_food(w, 12u - existing, 1u, cfg->seed + w->epoch_idx * 97u);
    }
    if (w->era >= 2u) {
        eco_spawn_hearths(w);
    }

    /* Load all 16 individual brains + extract PRS7 lineage_hash/parents for Hamilton kin_r */
    for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
        if (!w->agents[i].alive || !w->brain_paths[i][0]) continue;
        uint8_t sx = 0u, gn = 0u;
        char slot_path[256];
        snprintf(slot_path, sizeof(slot_path), "%s", w->brain_paths[i]);
        PrismBrain hb;
        if (prism_chunk_load_pnv(slot_path, &hb) == 0) {
            w->agents[i].lineage_hash = hb.header.lineage_seed;
            if (!w->agents[i].parent_xx) w->agents[i].parent_xx = hb.header.parent_xx_hash;
            if (!w->agents[i].parent_xy) w->agents[i].parent_xy = hb.header.parent_xy_hash;
            prism_brain_free(&hb);
        }
        if (prism_neuro_load_slot(nc, vk, i, slot_path, &sx, &gn)) {
            w->agents[i].bio_sex    = sx;
            w->agents[i].generation = gn;
        }
    }
    eco_recompute_kinship(w);

    /* Sync packed Dense 1D buffers after loading 16 distinct slots */
    {
        VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
        VkMemoryBarrier fillBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
        VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
        prism_neuro_record_growth(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, 0u, 1, &fillBar);
        VK_CHECK(vkEndCommandBuffer(vk->cmd));
        VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(vk->queue));
        {
            struct timespec gpu_yield = { 0, 200000L }; /* 0.2ms yield prevents AMDGPU TDR */
            nanosleep(&gpu_yield, NULL);
        }
    }

    memcpy(ec->pAgents, w->agents,    sizeof(w->agents));
    memcpy(ec->pRes,    w->resources, sizeof(w->resources));
    memset(ec->pMates,  0,            sizeof(*ec->pMates));
    memcpy(ec->pSocial, &w->social,   sizeof(w->social));

    /* Load or initialize sparse CavernPool (zero-wipe gen_version) */
    int loaded_cav = 0;
    if (cfg->eco_world_path) {
        char cpath[512];
        snprintf(cpath, sizeof(cpath), "%s.cav", cfg->eco_world_path);
        FILE *cf = fopen(cpath, "rb");
        if (cf) {
            if (fread(ec->cav, sizeof(*ec->cav), 1, cf) == 1 && ec->cav->magic == PRISM_CAVERN_MAGIC) {
                loaded_cav = 1;
            }
            fclose(cf);
        }
    }
    if (!loaded_cav) {
        cavern_init_pack1(ec->cav, cfg->seed);
    } else {
        /* Preserve all existing v1 bricks untouched; refresh Pack #2 aspect & reaction tables! */
        ec->cav->reaction_count = 10u;
        cavern_register_pack2(ec->cav->aspects, ec->cav->reactions, &ec->cav->reaction_count);
    }
    ec->cav->current_gen_ver = (cfg->cavern_gen_ver > 0u) ? cfg->cavern_gen_ver : 2u;
    w->current_gen_ver = ec->cav->current_gen_ver;
    memcpy(ec->pBricks,    ec->cav->bricks,    sizeof(CavernBrick) * CAVERN_MAX_BRICKS);
    memcpy(ec->pHash,      ec->cav->brick_hash, sizeof(int32_t) * CAVERN_HASH_CAP);
    memcpy(ec->pAspects,   ec->cav->aspects,   sizeof(AspectDef) * CAVERN_MAX_ASPECTS);
    memcpy(ec->pReactions, ec->cav->reactions, sizeof(ReactionRule) * CAVERN_MAX_REACTIONS);
    memcpy(ec->pMask,      w->discovered_mask, sizeof(w->discovered_mask));

    float expected_steps = (float)((cfg->epoch_sec > 0u) ? cfg->epoch_sec : 180u) * 460.0f;
    float burn_scale = fmaxf(0.025f, fminf(1.0f, 3400.0f / expected_steps));
    ec->cur_burn_scale  = burn_scale;
    ec->cur_night_phase = 0.0f;

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };

    /* Reset episode spawn */
    VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
    struct { uint32_t era, pstep, wseed, rst; float eps, bs, np; uint32_t rcnt; } ppc0 = {
        w->era, 0u, cfg->seed, 1u, 0.08f, burn_scale, 0.0f, ec->cav->reaction_count
    };
    vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->pipePhys);
    vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plPhys, 0, 1, &ec->dsEco, 0, NULL);
    vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plPhys, 1, 1, &vk->dsBus, 0, NULL);
    vkCmdPushConstants(vk->cmd, ec->plPhys, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ppc0), &ppc0);
    vkCmdDispatch(vk->cmd, 1u, 1u, 1u);
    VK_CHECK(vkEndCommandBuffer(vk->cmd));
    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(vk->queue));

    struct timespec t0, tnow;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    double last_hb_sec = -10.0;
    double day_sec = (cfg->day_sec > 0u) ? (double)cfg->day_sec : 60.0;

    uint32_t max_steps = (cfg->steps > 0u) ? cfg->steps : 2000000u;
    uint32_t pstep = 0u;
    uint32_t r_every = (cfg->render_every > 0u) ? cfg->render_every : 64u;
    uint32_t last_render_day = 0u;
    uint32_t *render_fb = NULL;
    PrismVideoPipe vpipe;
    memset(&vpipe, 0, sizeof(vpipe));
    if ((cfg->render_prefix && cfg->render_prefix[0]) || (cfg->render_video && cfg->render_video[0])) {
        render_fb = (uint32_t *)malloc(1920u * 1080u * sizeof(uint32_t));
        if (render_fb && cfg->render_video && cfg->render_video[0]) {
            prism_video_open(&vpipe, cfg->render_video, 1920u, 1080u, 30u);
        }
    }
    for (; pstep < max_steps; pstep += 8u) {
        clock_gettime(CLOCK_MONOTONIC, &tnow);
        double el_now   = (double)(tnow.tv_sec - t0.tv_sec) + 1e-9 * (double)(tnow.tv_nsec - t0.tv_nsec);
        double day_prog = fmod(el_now, day_sec) / day_sec;
        float night_phase = 0.5f - 0.5f * cosf(6.2831853f * (float)day_prog);
        ec->cur_night_phase = night_phase;

        VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
        for (uint32_t k = 0u; k < 8u && (pstep + k) < max_steps; ++k) {
            uint32_t cur_s = pstep + k + 1u;

            if ((cur_s & 3u) == 1u) {
                struct { uint32_t era, pstep, wseed, pad0; float np, p1, p2, p3; } wpc = {
                    w->era, cur_s, cfg->seed, 0u, night_phase, 0.0f, 0.0f, 0.0f
                };
                vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->pipeWorld);
                vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plWorld, 0, 1, &ec->dsEco, 0, NULL);
                vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plWorld, 1, 1, &vk->dsBus, 0, NULL);
                vkCmdPushConstants(vk->cmd, ec->plWorld, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(wpc), &wpc);
                vkCmdDispatch(vk->cmd, 4u, 4u, 8u);
                vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                     0, 1, &compBar, 0, NULL, 0, NULL);
            }

            prism_neuro_record_step(nc, vk->cmd, vk->dsBus, 0.014f, 0.48f, 0.12f, cur_s, 0u, &compBar);

            struct { uint32_t era, pstep, wseed, rst; float eps, bs, np; uint32_t rcnt; } ppc = {
                w->era, cur_s, cfg->seed, 0u, 0.05f, burn_scale, night_phase, ec->cav->reaction_count
            };
            vkCmdBindPipeline(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->pipePhys);
            vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plPhys, 0, 1, &ec->dsEco, 0, NULL);
            vkCmdBindDescriptorSets(vk->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plPhys, 1, 1, &vk->dsBus, 0, NULL);
            vkCmdPushConstants(vk->cmd, ec->plPhys, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ppc), &ppc);
            vkCmdDispatch(vk->cmd, 1u, 1u, 1u);
            vkCmdPipelineBarrier(vk->cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                 0, 1, &compBar, 0, NULL, 0, NULL);

            prism_neuro_record_learn(nc, vk->cmd, vk->dsBus, 0.014f, 0.48f, 0.12f, cur_s, &compBar);
        }
        VK_CHECK(vkEndCommandBuffer(vk->cmd));
        VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(vk->queue));
        {
            struct timespec gpu_yield = { 0, 200000L }; /* 0.2ms yield prevents AMDGPU TDR */
            nanosleep(&gpu_yield, NULL);
        }

        /* Zero-Race Lazy Fog-of-War Brick Allocation every 8 steps */
        {
            float apos[16][3];
            uint32_t aalive[16];
            for (uint32_t a = 0u; a < 16u; ++a) {
                aalive[a]  = ec->pAgents[a].alive;
                apos[a][0] = vk->body[a].pos_yaw[0];
                apos[a][1] = vk->body[a].pos_yaw[1];
                apos[a][2] = vk->body[a].pos_yaw[2];
            }
            if (cavern_ensure_bricks_near_agents(ec->cav, cfg->seed, w->epoch_idx, apos, aalive) > 0u) {
                for (uint32_t bi = 0u; bi < ec->cav->brick_count; ++bi) {
                    if (ec->cav->bricks[bi].flags & 2u) {
                        memcpy(&ec->pBricks[bi], &ec->cav->bricks[bi], sizeof(CavernBrick));
                        ec->cav->bricks[bi].flags &= ~2u;
                    }
                }
                memcpy(ec->pHash, ec->cav->brick_hash, sizeof(int32_t) * CAVERN_HASH_CAP);
            }
        }

        clock_gettime(CLOCK_MONOTONIC, &tnow);
        double elapsed_sec = (double)(tnow.tv_sec - t0.tv_sec) + 1e-9 * (double)(tnow.tv_nsec - t0.tv_nsec);
        uint32_t day_num = (uint32_t)(elapsed_sec / day_sec) + 1u;

        if (render_fb) {
            int need_vid = (vpipe.fp && (pstep % r_every) == 0u);
            int need_day = (cfg->render_prefix && cfg->render_prefix[0] && day_num > last_render_day);
            if (need_vid || need_day) {
                float rpos[16][3];
                for (uint32_t a = 0u; a < 16u; ++a) {
                    rpos[a][0] = vk->body[a].pos_yaw[0];
                    rpos[a][1] = vk->body[a].pos_yaw[1];
                    rpos[a][2] = vk->body[a].pos_yaw[2];
                }
                memcpy(ec->cav->bricks, ec->pBricks, sizeof(CavernBrick) * ec->cav->brick_count);
                memcpy(w->agents, ec->pAgents, sizeof(w->agents));
                memcpy(&w->social, ec->pSocial, sizeof(w->social));
                memcpy(w->discovered_mask, ec->pMask, sizeof(w->discovered_mask));
                prism_render_cavern_frame(render_fb, w, ec->cav, rpos, ec->cur_night_phase, pstep, day_num);
                if (need_vid) prism_video_write_frame(&vpipe, render_fb);
                if (need_day) {
                    last_render_day = day_num;
                    char dpath[512];
                    snprintf(dpath, sizeof(dpath), "%s_day%u.png", cfg->render_prefix, day_num);
                    prism_write_png_rgb24(dpath, render_fb, 1920u, 1080u);
                }
            }
        }

        uint32_t alive_cnt = 0u, disc_alive = 0u, tot_eaten = 0u;
        uint32_t tot_built = 0u, tot_sleep = 0u, tot_shared = 0u, tot_kin = 0u, tot_str = 0u, tot_mem = 0u;
        double sum_e = 0.0, sum_h = 0.0, sum_bond = 0.0;
        uint32_t bond_cnt = 0u;
        for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
            const EcoAgentMeta *ea = &ec->pAgents[i];
            tot_eaten  += ea->food_eaten;
            tot_sleep  += ea->sleep_ticks;
            tot_built  += (ea->built_cooked & 0xFFFFu);
            tot_shared += ea->food_shared;
            tot_kin    += ec->pSocial->kin_helps[i];
            tot_str    += ec->pSocial->stranger_helps[i];
            tot_mem    += ec->pSocial->memorial_takes[i];
            for (uint32_t j = i + 1u; j < PRISM_ECO_AGENTS; ++j) {
                float b = ec->pSocial->bond[i * 16u + j];
                if (b > 0.01f) { sum_bond += b; bond_cnt++; }
            }
            if (ea->alive) {
                alive_cnt++;
                sum_e += ea->energy;
                sum_h += ea->health;
                if (ea->epistemic_rank >= 0.45f) disc_alive++;
            }
        }
        uint32_t asp_cnt = 0u, v1_cnt = 0u, v2_cnt = 0u;
        for (uint32_t id = 1u; id <= 120u; ++id) {
            if (ec->pMask[id >> 5u] & (1u << (id & 31u))) asp_cnt++;
        }
        for (uint32_t bi = 0u; bi < ec->cav->brick_count; ++bi) {
            if (ec->cav->bricks[bi].gen_version >= 2u) v2_cnt++;
            else v1_cnt++;
        }
        if (elapsed_sec - last_hb_sec >= 15.0 || alive_cnt == 0u) {
            last_hb_sec = elapsed_sec;
            double avg_e = alive_cnt ? (sum_e / alive_cnt) : 0.0;
            double avg_h = alive_cnt ? (sum_h / alive_cnt) : 0.0;
            double mean_b = bond_cnt ? (sum_bond / bond_cnt) : 0.0;
            printf("[CAVERN LIVE | Ep=%u Day=%u | t=%02d:%02d/%02d:%02d | step=%u | %s | Alive=%u/16(Disc=%u) | AvgE=%.2f AvgH=%.2f | Eat=%u Dig=%u Slp=%u Bricks=%u(v1=%u,v2=%u) Asp=%u/120 | Trad: Aid=%u(%u/%u) Bond=%.2f Mem=%u | Mate=%u]\n",
                   w->epoch_idx, day_num,
                   (int)elapsed_sec / 60, (int)elapsed_sec % 60,
                   (int)cfg->epoch_sec / 60, (int)cfg->epoch_sec % 60,
                   pstep + 8u, (ec->cur_night_phase > 0.55f ? "NIGHT" : "DAY  "),
                   alive_cnt, disc_alive, avg_e, avg_h,
                   tot_eaten, tot_built, tot_sleep, ec->cav->brick_count, v1_cnt, v2_cnt, asp_cnt,
                   tot_shared, tot_kin, tot_str, mean_b, tot_mem,
                   ec->pMates->mate_count);
            fflush(stdout);
            if (alive_cnt == 0u) {
                printf("[CAVERN EXTINCTION ABORT | Ep=%u Day=%u | t=%02d:%02d/%02d:%02d] All 16 perished early — stopping immediately!\n",
                       w->epoch_idx, day_num, (int)elapsed_sec / 60, (int)elapsed_sec % 60,
                       (int)cfg->epoch_sec / 60, (int)cfg->epoch_sec % 60);
                break;
            }
        }
        if (cfg->epoch_sec > 0u && elapsed_sec >= (double)cfg->epoch_sec) {
            break;
        }
    }

    memcpy(w->agents,    ec->pAgents, sizeof(w->agents));
    memcpy(w->resources, ec->pRes,    sizeof(w->resources));
    w->mate_count     = (ec->pMates->mate_count < PRISM_ECO_MAX_MATES) ? ec->pMates->mate_count : PRISM_ECO_MAX_MATES;
    memcpy(w->mates, ec->pMates->mates, sizeof(w->mates));
    memcpy(&w->social, ec->pSocial, sizeof(w->social));
    w->total_deaths  += ec->pMates->deaths_epoch;
    w->total_matings += w->mate_count;

    /* Age surviving agents naturally without hardcoded RPG elder buffs */
    for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
        EcoAgentMeta *ea = &w->agents[i];
        if (!ea->alive) continue;
        ea->age_epochs += 1.0f;
    }

    memcpy(ec->cav->bricks, ec->pBricks, sizeof(CavernBrick) * ec->cav->brick_count);
    memcpy(w->discovered_mask, ec->pMask, sizeof(w->discovered_mask));
    {
        float fpos[16][3];
        for (uint32_t a = 0u; a < 16u; ++a) {
            fpos[a][0] = vk->body[a].pos_yaw[0];
            fpos[a][1] = vk->body[a].pos_yaw[1];
            fpos[a][2] = vk->body[a].pos_yaw[2];
        }
        prism_atlas_export_epoch(w, "atlas");
        prism_atlas_export_cavern(w, ec->cav, fpos, "atlas");
        if (render_fb) {
            if (cfg->render_prefix && cfg->render_prefix[0]) {
                char fpath[512];
                snprintf(fpath, sizeof(fpath), "%s_final.png", cfg->render_prefix);
                uint32_t fday = last_render_day ? last_render_day : 1u;
                prism_render_cavern_frame(render_fb, w, ec->cav, fpos, ec->cur_night_phase, pstep, fday);
                prism_write_png_rgb24(fpath, render_fb, 1920u, 1080u);
                if (vpipe.fp) prism_video_write_frame(&vpipe, render_fb);
            }
            prism_video_close(&vpipe);
            free(render_fb);
            render_fb = NULL;
        }
    }
    if (cfg->eco_world_path) {
        char cpath[512];
        snprintf(cpath, sizeof(cpath), "%s.cav", cfg->eco_world_path);
        FILE *cf = fopen(cpath, "wb");
        if (cf) {
            fwrite(ec->cav, sizeof(*ec->cav), 1, cf);
            fclose(cf);
        }
    }
    eco_print_elder_council_wishes(w, nc);

    /* 32 steps of Lucid Wish-Driven REM + honest HotB fp16 MeanAct/Surprise readback */
    {
        VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
        for (uint32_t s = 0u; s < 32u; ++s) {
            prism_neuro_record_step(nc, vk->cmd, vk->dsBus, 0.0f, 999.0f, 0.0f, 910000u + s, 1u, &compBar);
            prism_neuro_record_copy_hot(nc, vk->cmd);
        }
        VK_CHECK(vkEndCommandBuffer(vk->cmd));
        VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
        VK_CHECK(vkQueueWaitIdle(vk->queue));
        {
            struct timespec gpu_yield = { 0, 200000L }; /* 0.2ms yield prevents AMDGPU TDR */
            nanosleep(&gpu_yield, NULL);
        }

        VkDeviceSize hotSliceSz = (VkDeviceSize)PRISM_GRID_N * sizeof(uint32_t);
        uint32_t *hb = (uint32_t *)malloc((size_t)hotSliceSz);
        double mean_act = 0.0, mean_surp = 0.0;
        uint32_t nz = 0u;
        if (hb) {
            for (uint32_t a = 0u; a < PRISM_ECO_AGENTS; ++a) {
                if (!w->agents[a].alive) continue;
                VkBufferCopy cp = { (VkDeviceSize)a * hotSliceSz, 0, hotSliceSz };
                VK_CHECK(vkResetCommandBuffer(vk->cmd, 0));
                VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
                vkCmdCopyBuffer(vk->cmd, nc->bufHotB, nc->bufStage, 1, &cp);
                VK_CHECK(vkEndCommandBuffer(vk->cmd));
                VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
                VK_CHECK(vkQueueWaitIdle(vk->queue));
                memcpy(hb, nc->pStage, (size_t)hotSliceSz);
                for (uint32_t v = 0u; v < PRISM_GRID_N; ++v) {
                    uint32_t u = hb[v];
                    if (u == 0u) continue;
                    mean_act  += fabsf(eco_fp16_to_f32((uint16_t)(u & 0xFFFFu)));
                    mean_surp += fabsf(eco_fp16_to_f32((uint16_t)(u >> 16u)));
                    nz++;
                }
            }
            free(hb);
        }
        printf("  [ECO LUCID REM] MeanAct=%.3f | Surprise=%.3f\n",
               nz ? (mean_act / nz) : 0.0, nz ? (mean_surp / nz) : 0.0);
    }

    /* Save living brains back to their individual paths */
    for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
        if (!w->agents[i].alive || !w->brain_paths[i][0]) continue;
        prism_neuro_save_slot(nc, vk, i, w->brain_paths[i],
                              (uint8_t)w->agents[i].bio_sex,
                              (uint8_t)w->agents[i].generation,
                              pstep);
    }

    /* Write mating_out.tsv for native PRS7 reproduction */
    if (cfg->eco_mating_out) {
        FILE *mf = fopen(cfg->eco_mating_out, "w");
        if (mf) {
            for (uint32_t m = 0u; m < w->mate_count; ++m) {
                uint32_t ms = w->mates[m].mom_slot, ds = w->mates[m].dad_slot;
                if (ms < PRISM_ECO_AGENTS && ds < PRISM_ECO_AGENTS && w->brain_paths[ms][0] && w->brain_paths[ds][0]) {
                    fprintf(mf, "%s\t%s\t%u\t%u\n", w->brain_paths[ms], w->brain_paths[ds], ms, ds);
                }
            }
            fclose(mf);
        }
    }

    /* Manifest Elder Council nourishment wish if enabled */
    if (w->wish_manifest_enabled && (w->wish_ch_consensus[1] > 1.03f || w->wish_ch_consensus[2] > 1.03f)) {
        eco_spawn_food(w, 4u, 2u, cfg->seed + w->epoch_idx * 7919u);
    }

    if (cfg->eco_world_path) {
        FILE *wf = fopen(cfg->eco_world_path, "wb");
        if (wf) {
            fwrite(w, sizeof(*w), 1, wf);
            fclose(wf);
        }
    }
    return 0;
}

static int eco3d_init(void **out_ctx, PrismVkCtx *vk, uint32_t stage, uint32_t seed, int eval_unseen) {
    (void)stage; (void)eval_unseen;
    Eco3DCtx *ec = (Eco3DCtx *)calloc(1, sizeof(Eco3DCtx));
    if (!ec) return 0;
    ec->cav = (CavernPool *)calloc(1, sizeof(CavernPool));
    if (!ec->cav) { free(ec); return 0; }
    ec->seed = seed;

    VkMemoryPropertyFlags hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(EcoAgentMeta) * PRISM_ECO_AGENTS,       VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufAgents, &ec->memAgents);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(EcoResource)  * PRISM_ECO_RESOURCES,    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufRes,    &ec->memRes);
    prism_vk_create_buf(vk->dev, vk->pd, 16u + sizeof(EcoMateEvent) * PRISM_ECO_MAX_MATES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufMates, &ec->memMates);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(EcoSocialMatrix),                       VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufSocial, &ec->memSocial);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(CavernBrick)  * CAVERN_MAX_BRICKS,      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufBricks,    &ec->memBricks);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(int32_t)      * CAVERN_HASH_CAP,        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufHash,      &ec->memHash);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(AspectDef)    * CAVERN_MAX_ASPECTS,     VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufAspects,   &ec->memAspects);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(ReactionRule) * CAVERN_MAX_REACTIONS,   VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufReactions, &ec->memReactions);
    prism_vk_create_buf(vk->dev, vk->pd, sizeof(uint32_t)     * 8u,                     VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &ec->bufMask,      &ec->memMask);

    void *pA, *pR, *pM, *pS, *pBr, *pHa, *pAs, *pRe, *pMk;
    VK_CHECK(vkMapMemory(vk->dev, ec->memAgents,    0, VK_WHOLE_SIZE, 0, &pA));
    VK_CHECK(vkMapMemory(vk->dev, ec->memRes,       0, VK_WHOLE_SIZE, 0, &pR));
    VK_CHECK(vkMapMemory(vk->dev, ec->memMates,     0, VK_WHOLE_SIZE, 0, &pM));
    VK_CHECK(vkMapMemory(vk->dev, ec->memSocial,    0, VK_WHOLE_SIZE, 0, &pS));
    VK_CHECK(vkMapMemory(vk->dev, ec->memBricks,    0, VK_WHOLE_SIZE, 0, &pBr));
    VK_CHECK(vkMapMemory(vk->dev, ec->memHash,      0, VK_WHOLE_SIZE, 0, &pHa));
    VK_CHECK(vkMapMemory(vk->dev, ec->memAspects,   0, VK_WHOLE_SIZE, 0, &pAs));
    VK_CHECK(vkMapMemory(vk->dev, ec->memReactions, 0, VK_WHOLE_SIZE, 0, &pRe));
    VK_CHECK(vkMapMemory(vk->dev, ec->memMask,      0, VK_WHOLE_SIZE, 0, &pMk));
    ec->pAgents    = (EcoAgentMeta *)pA;
    ec->pRes       = (EcoResource *)pR;
    ec->pMates     = pM;
    ec->pSocial    = (EcoSocialMatrix *)pS;
    ec->pBricks    = (CavernBrick *)pBr;
    ec->pHash      = (int32_t *)pHa;
    ec->pAspects   = (AspectDef *)pAs;
    ec->pReactions = (ReactionRule *)pRe;
    ec->pMask      = (uint32_t *)pMk;

    VkDescriptorSetLayoutBinding bnd[9] = {
        { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 7, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 8, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL }
    };
    VkDescriptorSetLayoutCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 9, .pBindings = bnd };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dci, NULL, &ec->dslEco));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 9 };
    VkDescriptorPoolCreateInfo dpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &dps };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &ec->dpEco));

    VkDescriptorSetAllocateInfo dsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = ec->dpEco, .descriptorSetCount = 1, .pSetLayouts = &ec->dslEco };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, &ec->dsEco));

    VkDescriptorBufferInfo bi[9] = {
        { ec->bufAgents,    0, sizeof(EcoAgentMeta) * PRISM_ECO_AGENTS },
        { ec->bufRes,       0, sizeof(EcoResource)  * PRISM_ECO_RESOURCES },
        { ec->bufMates,     0, 16u + sizeof(EcoMateEvent) * PRISM_ECO_MAX_MATES },
        { ec->bufSocial,    0, sizeof(EcoSocialMatrix) },
        { ec->bufBricks,    0, sizeof(CavernBrick)  * CAVERN_MAX_BRICKS },
        { ec->bufHash,      0, sizeof(int32_t)      * CAVERN_HASH_CAP },
        { ec->bufAspects,   0, sizeof(AspectDef)    * CAVERN_MAX_ASPECTS },
        { ec->bufReactions, 0, sizeof(ReactionRule) * CAVERN_MAX_REACTIONS },
        { ec->bufMask,      0, sizeof(uint32_t)     * 8u }
    };
    VkWriteDescriptorSet wd[9];
    memset(wd, 0, sizeof(wd));
    for (uint32_t i = 0u; i < 9u; ++i) {
        wd[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wd[i].dstSet = ec->dsEco; wd[i].dstBinding = i; wd[i].descriptorCount = 1;
        wd[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; wd[i].pBufferInfo = &bi[i];
    }
    vkUpdateDescriptorSets(vk->dev, 9, wd, 0, NULL);

    VkDescriptorSetLayout lays[2] = { ec->dslEco, vk->dslBus };
    VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 32 };
    VkPipelineLayoutCreateInfo plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = lays, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plci, NULL, &ec->plWorld));
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plci, NULL, &ec->plPhys));

    ec->smWorld = prism_vk_load_spv(vk->dev, SHADER_DIR "/eco3d/cavern_world.spv");
    ec->smPhys  = prism_vk_load_spv(vk->dev, SHADER_DIR "/eco3d/cavern_phys.spv");
    VkComputePipelineCreateInfo cpci[2] = {
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = ec->smWorld, .pName = "main" }, .layout = ec->plWorld },
        { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = ec->smPhys,  .pName = "main" }, .layout = ec->plPhys }
    };
    VkPipeline pipes[2];
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 2, cpci, NULL, pipes));
    ec->pipeWorld = pipes[0];
    ec->pipePhys  = pipes[1];

    *out_ctx = ec;
    return 1;
}

static void eco3d_bake_world(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                             float sim_t, uint32_t stage, uint32_t force_bake,
                             uint32_t world_seed, const VkMemoryBarrier *compBar) {
    (void)sim_t; (void)stage; (void)force_bake;
    Eco3DCtx *ec = (Eco3DCtx *)cart_ctx;
    struct { uint32_t era, pstep, wseed, pad0; float np, p1, p2, p3; } wpc = {
        ec->st.era, 0u, world_seed, 0u, ec->cur_night_phase, 0.0f, 0.0f, 0.0f
    };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->pipeWorld);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plWorld, 0, 1, &ec->dsEco, 0, NULL);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plWorld, 1, 1, &vk->dsBus, 0, NULL);
    vkCmdPushConstants(cmd, ec->plWorld, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(wpc), &wpc);
    vkCmdDispatch(cmd, 4u, 4u, 8u);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, compBar, 0, NULL, 0, NULL);
}

static void eco3d_step_physics(void *cart_ctx, PrismVkCtx *vk, VkCommandBuffer cmd,
                               uint32_t phys_step, uint32_t reset_flag, uint32_t ep,
                               float eps_explore, uint32_t stage, uint32_t world_seed,
                               const VkMemoryBarrier *compBar) {
    (void)ep; (void)stage;
    Eco3DCtx *ec = (Eco3DCtx *)cart_ctx;
    struct { uint32_t era, pstep, wseed, rst; float eps, bs, np; uint32_t pad; } ppc = {
        ec->st.era, phys_step, world_seed, reset_flag, eps_explore, ec->cur_burn_scale, ec->cur_night_phase, 0u
    };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->pipePhys);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plPhys, 0, 1, &ec->dsEco, 0, NULL);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ec->plPhys, 1, 1, &vk->dsBus, 0, NULL);
    vkCmdPushConstants(cmd, ec->plPhys, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ppc), &ppc);
    vkCmdDispatch(cmd, 1u, 1u, 1u);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, compBar, 0, NULL, 0, NULL);
}

static void eco3d_reset_exam_metrics(void *cart_ctx, int is_eval, uint32_t eval_seed, uint32_t out_ep_rng[4]) {
    (void)cart_ctx; (void)is_eval; (void)eval_seed;
    if (out_ep_rng) { for (int i = 0; i < 4; ++i) out_ep_rng[i] = eval_seed + (uint32_t)i * 101u; }
}

static float eco3d_compute_fitness(void *cart_ctx, uint32_t slot, uint32_t cur_stage, uint32_t exam_steps,
                                   uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols) {
    (void)cur_stage; (void)exam_steps;
    Eco3DCtx *ec = (Eco3DCtx *)cart_ctx;
    const EcoAgentMeta *ea = &ec->pAgents[slot];
    if (out_goals)    *out_goals    = ea->food_eaten + ea->mates_count;
    if (out_cols)     *out_cols     = 0u;
    if (out_dyn_cols) *out_dyn_cols = ea->shelter_ticks;
    return ea->energy * 100.0f + (float)ea->food_eaten * 50.0f + (float)ea->mates_count * 120.0f;
}

static void eco3d_print_eval_audit(void *cart_ctx, PrismVkCtx *vk, const char *label,
                                   uint32_t eval_steps, const uint32_t ep_rng[4],
                                   uint32_t *out_goals, uint32_t *out_cols, uint32_t *out_dyn_cols,
                                   double *out_avg_reward, double *out_avg_clr, const char *render_prefix) {
    (void)cart_ctx; (void)vk; (void)label; (void)eval_steps; (void)ep_rng; (void)render_prefix;
    if (out_goals) *out_goals = 0u;
    if (out_cols)  *out_cols  = 0u;
    if (out_dyn_cols) *out_dyn_cols = 0u;
    if (out_avg_reward) *out_avg_reward = 0.0;
    if (out_avg_clr) *out_avg_clr = 0.0;
}

static void eco3d_destroy(void *cart_ctx, PrismVkCtx *vk) {
    Eco3DCtx *ec = (Eco3DCtx *)cart_ctx;
    if (!ec) return;
    vkDestroyPipeline(vk->dev, ec->pipeWorld, NULL);
    vkDestroyPipeline(vk->dev, ec->pipePhys,  NULL);
    vkDestroyShaderModule(vk->dev, ec->smWorld, NULL);
    vkDestroyShaderModule(vk->dev, ec->smPhys,  NULL);
    vkDestroyPipelineLayout(vk->dev, ec->plWorld, NULL);
    vkDestroyPipelineLayout(vk->dev, ec->plPhys,  NULL);
    vkDestroyDescriptorPool(vk->dev, ec->dpEco, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, ec->dslEco, NULL);
    vkUnmapMemory(vk->dev, ec->memAgents);
    vkUnmapMemory(vk->dev, ec->memRes);
    vkUnmapMemory(vk->dev, ec->memMates);
    vkUnmapMemory(vk->dev, ec->memSocial);
    vkUnmapMemory(vk->dev, ec->memBricks);
    vkUnmapMemory(vk->dev, ec->memHash);
    vkUnmapMemory(vk->dev, ec->memAspects);
    vkUnmapMemory(vk->dev, ec->memReactions);
    vkUnmapMemory(vk->dev, ec->memMask);
    vkDestroyBuffer(vk->dev, ec->bufAgents, NULL); vkFreeMemory(vk->dev, ec->memAgents, NULL);
    vkDestroyBuffer(vk->dev, ec->bufRes,    NULL); vkFreeMemory(vk->dev, ec->memRes,    NULL);
    vkDestroyBuffer(vk->dev, ec->bufMates,  NULL); vkFreeMemory(vk->dev, ec->memMates,  NULL);
    vkDestroyBuffer(vk->dev, ec->bufSocial, NULL); vkFreeMemory(vk->dev, ec->memSocial, NULL);
    vkDestroyBuffer(vk->dev, ec->bufBricks,    NULL); vkFreeMemory(vk->dev, ec->memBricks,    NULL);
    vkDestroyBuffer(vk->dev, ec->bufHash,      NULL); vkFreeMemory(vk->dev, ec->memHash,      NULL);
    vkDestroyBuffer(vk->dev, ec->bufAspects,   NULL); vkFreeMemory(vk->dev, ec->memAspects,   NULL);
    vkDestroyBuffer(vk->dev, ec->bufReactions, NULL); vkFreeMemory(vk->dev, ec->memReactions, NULL);
    vkDestroyBuffer(vk->dev, ec->bufMask,      NULL); vkFreeMemory(vk->dev, ec->memMask,      NULL);
    free(ec->cav);
    free(ec);
}

const PrismCartridge PRISM_CARTRIDGE_ECO3D = {
    .name = "eco3d",
    .init = eco3d_init,
    .bake_world = eco3d_bake_world,
    .step_physics = eco3d_step_physics,
    .reset_exam_metrics = eco3d_reset_exam_metrics,
    .compute_fitness = eco3d_compute_fitness,
    .print_eval_audit = eco3d_print_eval_audit,
    .destroy = eco3d_destroy
};
