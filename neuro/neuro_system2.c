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

typedef struct {
    uint32_t phys_step;
    uint32_t mode;
    uint32_t dream_mode;
    uint32_t is_gest;
    float    lr;
    float    beta_amb;
} Sys2Push;

int prism_sys2_init(PrismNeuroCore *nc, PrismVkCtx *vk, VkDescriptorSetLayout dslBus,
                    const uint32_t *init_critic_w, const void *init_wishes, uint32_t init_wish_n)
{
    VkDeviceSize szCW = PRISM_CRITIC_WORDS * sizeof(uint32_t);              /* Exact 4,096 B */
    VkDeviceSize szCS = PRISM_SWARM_N * sizeof(PrismCriticState);           /* 1,024 B */
    VkDeviceSize szBr = PRISM_SWARM_N * PRISM_DREAM_BRANCHES * sizeof(PrismDreamBranch); /* 4,096 B */
    VkDeviceSize szWs = PRISM_SWARM_N * sizeof(PrismWish);                  /* 1,024 B */

    VkMemoryPropertyFlags hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    prism_vk_create_buf(vk->dev, vk->pd, szCW, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &nc->bufCriticW,  &nc->memCriticW);
    prism_vk_create_buf(vk->dev, vk->pd, szCS, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &nc->bufCriticSt, &nc->memCriticSt);
    prism_vk_create_buf(vk->dev, vk->pd, szBr, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &nc->bufDreamBr,  &nc->memDreamBr);
    prism_vk_create_buf(vk->dev, vk->pd, szWs, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv, &nc->bufWish,     &nc->memWish);

    VK_CHECK(vkMapMemory(vk->dev, nc->memCriticW,  0, szCW, 0, &nc->pCriticW));
    VK_CHECK(vkMapMemory(vk->dev, nc->memCriticSt, 0, szCS, 0, &nc->pCriticSt));
    VK_CHECK(vkMapMemory(vk->dev, nc->memWish,     0, szWs, 0, &nc->pWish));

    if (init_critic_w) memcpy(nc->pCriticW, init_critic_w, (size_t)szCW);
    else               memset(nc->pCriticW, 0,             (size_t)szCW);

    PrismCriticState *cs = (PrismCriticState *)nc->pCriticSt;
    memset(cs, 0, (size_t)szCS);
    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
        cs[i].p5        = -1.0f;
        cs[i].p95       =  1.0f;
        cs[i].gamma_pol =  1.0f;
    }

    memset(nc->pWish, 0, (size_t)szWs);
    if (init_wishes && init_wish_n > 0u) {
        uint32_t cp = (init_wish_n > PRISM_SWARM_N) ? PRISM_SWARM_N : init_wish_n;
        memcpy(nc->pWish, init_wishes, (size_t)cp * sizeof(PrismWish));
    }

    VkDescriptorSetLayoutBinding bnd[7];
    for (uint32_t i = 0u; i < 7u; ++i) {
        bnd[i] = (VkDescriptorSetLayoutBinding){ i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };
    }
    VkDescriptorSetLayoutCreateInfo dci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 7, .pBindings = bnd
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dci, NULL, &nc->dslSys2));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 7 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &dps
    };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &nc->dpSys2));

    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = nc->dpSys2, .descriptorSetCount = 1, .pSetLayouts = &nc->dslSys2
    };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, &nc->dsSys2));

    VkDescriptorBufferInfo bi[7] = {
        { nc->bufCriticW,  0, szCW },
        { nc->bufCriticSt, 0, szCS },
        { nc->bufDreamBr,  0, szBr },
        { nc->bufWish,     0, szWs },
        { nc->bufHotB,     0, nc->swarmHotSz },
        { nc->bufPcStats,  0, nc->pcStatsSz  },
        { nc->bufExec,     0, (VkDeviceSize)PRISM_SWARM_N * sizeof(PrismExecState) }
    };
    VkWriteDescriptorSet wd[7];
    memset(wd, 0, sizeof(wd));
    for (uint32_t i = 0u; i < 7u; ++i) {
        wd[i].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wd[i].dstSet          = nc->dsSys2;
        wd[i].dstBinding      = i;
        wd[i].descriptorCount = 1;
        wd[i].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        wd[i].pBufferInfo     = &bi[i];
    }
    vkUpdateDescriptorSets(vk->dev, 7, wd, 0, NULL);

    VkDescriptorSetLayout lays[2] = { nc->dslSys2, dslBus };
    VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Sys2Push) };
    VkPipelineLayoutCreateInfo plci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2, .pSetLayouts = lays,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr
    };
    VK_CHECK(vkCreatePipelineLayout(vk->dev, &plci, NULL, &nc->plSys2));

    nc->smSys2 = prism_vk_load_spv(vk->dev, SHADER_DIR "/neuro/system2_efe.spv");
    VkComputePipelineCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                   .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = nc->smSys2, .pName = "main" },
        .layout = nc->plSys2
    };
    VK_CHECK(vkCreateComputePipelines(vk->dev, VK_NULL_HANDLE, 1, &cpci, NULL, &nc->pipeSys2));

    nc->sys2_enabled = 1;
    return 1;
}

void prism_sys2_destroy(PrismNeuroCore *nc, VkDevice dev) {
    if (!nc || !nc->sys2_enabled) return;
    vkDestroyPipeline(dev, nc->pipeSys2, NULL);
    vkDestroyPipelineLayout(dev, nc->plSys2, NULL);
    vkDestroyShaderModule(dev, nc->smSys2, NULL);
    vkDestroyDescriptorPool(dev, nc->dpSys2, NULL);
    vkDestroyDescriptorSetLayout(dev, nc->dslSys2, NULL);
    vkUnmapMemory(dev, nc->memCriticW);
    vkUnmapMemory(dev, nc->memCriticSt);
    vkUnmapMemory(dev, nc->memWish);
    vkDestroyBuffer(dev, nc->bufCriticW,  NULL); vkFreeMemory(dev, nc->memCriticW,  NULL);
    vkDestroyBuffer(dev, nc->bufCriticSt, NULL); vkFreeMemory(dev, nc->memCriticSt, NULL);
    vkDestroyBuffer(dev, nc->bufDreamBr,  NULL); vkFreeMemory(dev, nc->memDreamBr,  NULL);
    vkDestroyBuffer(dev, nc->bufWish,     NULL); vkFreeMemory(dev, nc->memWish,     NULL);
    nc->sys2_enabled = 0;
}

void prism_sys2_reset_eval_state(PrismNeuroCore *nc) {
    if (!nc || !nc->sys2_enabled || !nc->pCriticSt) return;
    PrismCriticState *cs = (PrismCriticState *)nc->pCriticSt;
    cs[0].v_hat            = 0.0f;
    cs[0].last_rpe         = 0.0f;
    cs[0].gamma_pol        = 1.0f;
    cs[0].u_ood            = 0.0f;
    cs[0].i_gain           = 0.0f;
    cs[0].best_efe         = 0.0f;
    cs[0].best_branch      = 0u;
    cs[0].sys2_triggers    = 0u;
    cs[0].sys2_steps_total = 0u;
}

void prism_sys2_record(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                       uint32_t phys_step, uint32_t mode, uint32_t dream_mode,
                       float lr, const VkMemoryBarrier *compBar)
{
    if (!nc || !nc->sys2_enabled) return;
    if (nc->sub_enabled && nc->ind->x == 0u) return;

    Sys2Push pc = {
        .phys_step  = phys_step,
        .mode       = mode,
        .dream_mode = dream_mode,
        .is_gest    = (nc->gest_alpha_q16 >> 16u) & 1u,
        .lr         = lr,
        .beta_amb   = 0.35f
    };
    VkDescriptorSet sets[2] = { nc->dsSys2, dsBus };
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->pipeSys2);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, nc->plSys2, 0, 2, sets, 0, NULL);
    vkCmdPushConstants(cmd, nc->plSys2, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Sys2Push), &pc);
    uint32_t agents = nc->eval_single_agent ? 1u : PRISM_SWARM_N;
    vkCmdDispatch(cmd, agents, 1u, 1u);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 1, compBar, 0, NULL, 0, NULL);
}

void prism_sys2_print_audit(const PrismNeuroCore *nc) {
    if (!nc || !nc->sys2_enabled || !nc->pCriticSt) return;
    const PrismCriticState *cs = (const PrismCriticState *)nc->pCriticSt;
    uint32_t tot_trig = 0u, tot_wish = 0u, bad = 0u;
    double mean_gp = 0.0, mean_tr = 0.0, mean_reg = 0.0;
    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
        tot_trig += cs[i].sys2_triggers;
        tot_wish += cs[i].wish_count;
        mean_gp  += cs[i].gamma_pol;
        mean_tr  += cs[i].traced_err;
        mean_reg += cs[i].regret_ema;
        if (!isfinite(cs[i].v_hat) || !isfinite(cs[i].gamma_pol) || !isfinite(cs[i].p95)) bad++;
    }
    const PrismCriticState *c2 = &cs[2];
    printf("[SYS2/CRITIC 4KB] Slot0(V=%.3f,U=%.3f,I=%.3f,Trig=%u) | Quantile[p5=%.2f,p95=%.2f] | GammaPol=%.2f | TRACED=%.3f | Regret=%.3f | Wishes=%u | NaN=%u\n",
           cs[0].v_hat, cs[0].u_ood, cs[0].i_gain, cs[0].sys2_triggers,
           c2->p5, c2->p95, mean_gp / (double)PRISM_SWARM_N,
           mean_tr / (double)PRISM_SWARM_N, mean_reg / (double)PRISM_SWARM_N,
           tot_wish, bad);
    (void)tot_trig;
}

// ============================================================================
// DRQ (8-16 Champion Sparring Archive) — Anti-Collapse Frontier Tracking
// ============================================================================

typedef struct {
    uint32_t magic;
    uint32_t count;
} DrqFileHeader;

typedef struct {
    char     path[128];
    float    fitness;
    float    regret_ema;
    float    traced_err;
    float    dna_centroid[6];
    uint32_t generation;
    uint32_t wins;
} DrqEntry;

#define DRQ_MAGIC 0x31515244u /* "DRQ1" */

int prism_drq_spar_and_update(const char *archive_path, const char *champ_path,
                              float fitness, float regret_ema, float traced_err,
                              const float dna_centroid[6], uint32_t generation)
{
    if (!archive_path || !champ_path) return 0;
    DrqEntry roster[PRISM_DRQ_MAX_ROSTER];
    uint32_t count = 0u;

    FILE *f = fopen(archive_path, "rb");
    if (f) {
        DrqFileHeader h;
        if (fread(&h, sizeof(h), 1, f) == 1 && h.magic == DRQ_MAGIC && h.count <= PRISM_DRQ_MAX_ROSTER) {
            count = (uint32_t)fread(roster, sizeof(DrqEntry), h.count, f);
        }
        fclose(f);
    }

    uint32_t beat = 0u;
    float min_dist = (count > 0u) ? 1e9f : 1.0f;
    uint32_t worst_idx = 0u;
    for (uint32_t i = 0u; i < count; ++i) {
        if (fitness >= roster[i].fitness) beat++;
        if (roster[i].fitness < roster[worst_idx].fitness) worst_idx = i;
        float d2 = 0.0f;
        for (int q = 0; q < 6; ++q) {
            float df = dna_centroid[q] - roster[i].dna_centroid[q];
            d2 += df * df;
        }
        float d = sqrtf(d2);
        if (d < min_dist) min_dist = d;
    }

    int promoted = 0;
    DrqEntry cand;
    memset(&cand, 0, sizeof(cand));
    strncpy(cand.path, champ_path, sizeof(cand.path) - 1);
    cand.fitness    = fitness;
    cand.regret_ema = regret_ema;
    cand.traced_err = traced_err;
    memcpy(cand.dna_centroid, dna_centroid, sizeof(cand.dna_centroid));
    cand.generation = generation;
    cand.wins       = beat;

    if (count < PRISM_DRQ_MAX_ROSTER) {
        roster[count++] = cand;
        promoted = 1;
    } else if (fitness > roster[worst_idx].fitness || min_dist > 0.15f) {
        roster[worst_idx] = cand;
        promoted = 1;
    }

    f = fopen(archive_path, "wb");
    if (f) {
        DrqFileHeader h = { DRQ_MAGIC, count };
        fwrite(&h, sizeof(h), 1, f);
        fwrite(roster, sizeof(DrqEntry), count, f);
        fclose(f);
    }

    printf("[DRQ ARCHIVE] %s | Roster=%u/%u | SparBeat=%u/%u | DnaNovelty=%.3f | Fit=%+.1f | %s\n",
           archive_path, count, PRISM_DRQ_MAX_ROSTER, beat, (count > 0u ? count - (uint32_t)promoted : 0u),
           min_dist, fitness, promoted ? "PROMOTED" : "RETAINED");
    return 1;
}
