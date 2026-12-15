#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "prism_neuro.h"
#include "prism_executive.h"
#include "prism_engine.h"

#define VK_CHECK(x) do { VkResult vk_err_ = (x); if (vk_err_ != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at %s:%d\n", vk_err_, __FILE__, __LINE__); exit(1); } } while (0)

int prism_exec_init(PrismNeuroCore *nc, PrismVkCtx *vk, const PrismExecState *init_slot0) {
    if (!nc || !vk) return 0;
    VkDeviceSize sz = (VkDeviceSize)PRISM_SWARM_N * sizeof(PrismExecState);
    VkMemoryPropertyFlags hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

    prism_vk_create_buf(vk->dev, vk->pd, sz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hv,
                        &nc->bufExec, &nc->memExec);
    void *p = NULL;
    VK_CHECK(vkMapMemory(vk->dev, nc->memExec, 0, sz, 0, &p));
    nc->pExec = p;

    PrismExecState *es = (PrismExecState *)nc->pExec;
    memset(es, 0, (size_t)sz);
    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
        if (init_slot0 && i == 0u) {
            es[i] = *init_slot0;
            es[i].macro_ttl     = 0u;
            es[i].macro_commits = 0u;
            es[i].macro_aborts  = 0u;
        } else {
            es[i].fovea_gain    = 1.0f;
            if (init_slot0) es[i].neuromod_s8x4 = init_slot0->neuromod_s8x4;
        }
    }
    nc->exec_enabled = 1;
    return 1;
}

void prism_exec_destroy(PrismNeuroCore *nc, void *vk_dev_ptr) {
    if (!nc || !nc->exec_enabled) return;
    VkDevice dev = (VkDevice)vk_dev_ptr;
    vkUnmapMemory(dev, nc->memExec);
    vkDestroyBuffer(dev, nc->bufExec, NULL);
    vkFreeMemory(dev, nc->memExec, NULL);
    nc->pExec        = NULL;
    nc->exec_enabled = 0;
}

void prism_exec_reset_slot0(PrismNeuroCore *nc) {
    if (!nc || !nc->exec_enabled || !nc->pExec) return;
    PrismExecState *e0 = &((PrismExecState *)nc->pExec)[0];
    e0->gaze_az       = 0.0f;
    e0->gaze_el       = 0.0f;
    e0->alpha_lock    = 0.0f;
    e0->fovea_gain    = 1.0f;
    e0->macro_ttl     = 0u;
    e0->macro_sym     = 0u;
    e0->macro_commits = 0u;
    e0->macro_aborts  = 0u;
    memset(e0->macro_u, 0, sizeof(e0->macro_u));
}

void prism_exec_print_audit(const PrismNeuroCore *nc, uint32_t ei_exc, uint32_t ei_inh, uint32_t ndp_cnt) {
    if (!nc || !nc->exec_enabled || !nc->pExec) return;
    const PrismExecState *es = (const PrismExecState *)nc->pExec;
    const PrismExecState *e0 = &es[0];
    const PrismExecState *e2 = &es[2];

    uint32_t tot_commits = 0u, tot_aborts = 0u, bad = 0u;
    for (uint32_t i = 0u; i < PRISM_SWARM_N; ++i) {
        tot_commits += es[i].macro_commits;
        tot_aborts  += es[i].macro_aborts;
        if (!isfinite(es[i].gaze_az) || !isfinite(es[i].gaze_el) || !isfinite(es[i].alpha_lock)) bad++;
    }

    uint32_t nm = e2->neuromod_s8x4;
    float da  = (float)(int8_t)(nm & 0xFFu) / 127.0f;
    float ach = (float)(int8_t)((nm >>  8u) & 0xFFu) / 127.0f;
    float ne  = (float)(int8_t)((nm >> 16u) & 0xFFu) / 127.0f;
    float sht = (float)(int8_t)((nm >> 24u) & 0xFFu) / 127.0f;
    float inh_pct = (ei_exc + ei_inh > 0u) ? (100.0f * (float)ei_inh / (float)(ei_exc + ei_inh)) : 0.0f;

    printf("[EXEC F1-F4] F1_Gaze(az=%+.2f,el=%+.2f,Lock=%.2f) | F2_Macro(S0=%u,Swarm=%u,Abort=%u) | F3_Dale(E:%u,I:%u [%.1f%%]) Mod[DA=%+.2f,ACh=%+.2f,NE=%+.2f,5HT=%+.2f] | F4_NDP=%u | NaN=%u\n",
           e0->gaze_az, e0->gaze_el, e0->alpha_lock,
           e0->macro_commits, tot_commits, tot_aborts,
           ei_exc, ei_inh, inh_pct, da, ach, ne, sht, ndp_cnt, bad);
}
