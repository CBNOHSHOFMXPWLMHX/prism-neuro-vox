#ifndef PRISM_ENGINE_H
#define PRISM_ENGINE_H

#include <stdio.h>
#include <stdint.h>
#include <vulkan/vulkan.h>
#include "prism_abi.h"
#include "prism_neuro.h"
#include "prism_eco.h"
#include "prism_cavern.h"

struct PrismVkCtx {
    VkInstance       inst;
    VkPhysicalDevice pd;
    VkDevice         dev;
    VkQueue          queue;
    uint32_t         qf;
    VkCommandPool    cmdPool;
    VkCommandBuffer  cmd;
    VkQueryPool      qpool;
    double           tsPeriodNs;

    /* Descriptor Set 1: Shared I/O Bus */
    VkBuffer       bufWorld, bufWorldAttr, bufBody, bufMotor, bufCtrl;
    VkDeviceMemory memWorld, memWorldAttr, memBody, memMotor, memCtrl;
    PrismBodyState *body;
    PrismMotorOut  *motor;
    PrismNeuroCtrl *ctrl;

    VkDescriptorSetLayout dslBus;
    VkDescriptorPool      dpBus;
    VkDescriptorSet       dsBus;

    int hetero_fd;
    uint32_t sg_size, sg_min, sg_max;
    int      has_sg_ctrl, has_sg_ballot, no_ring0;
};

typedef struct {
    uint32_t steps;
    uint32_t max_clusters;
    uint32_t seed;
    uint32_t world_stage;
    uint32_t start_stage;
    uint32_t dream_steps;
    int      curriculum;
    int      eval_unseen;
    int      verify;
    int      quiet_csv;
    const char *load_brain;
    const char *save_brain;
    const char *render_prefix;
    const char *render_video;
    uint32_t    render_every;
    const char *render_brain;
    const char *implant_seed;
    const char *save_mother;
    const char *birth_child;
    int         gestate;
    int         no_ring0;
    const char *upgrade_in;
    const char *upgrade_out;
    const char *test_chunk_path;
    const char *bench_subcortex_path;
    const char *drq_archive;
    const char *map_elites_path;
    const char *check_mate_a;
    const char *check_mate_b;
    uint32_t    social_norm; /* 0..7 => L1..L8 (default 5 => L6 Stern Judging) */

    /* v8.1.0 GENESIS Ecosystem & Latent Goals */
    const char *eco_world_path;
    const char *eco_init_roster;
    const char *eco_mating_out;
    const char *eco_seat_list;
    uint32_t    eco_era;
    uint32_t    epoch_sec;
    uint32_t    day_sec;
    uint32_t    cavern_gen_ver;
    int         wish_manifest;
} PrismRunCfg;

uint32_t prism_vk_find_mem(VkPhysicalDevice pd, uint32_t bits, VkMemoryPropertyFlags req);
void     prism_vk_create_buf(VkDevice dev, VkPhysicalDevice pd, VkDeviceSize sz,
                             VkBufferUsageFlags usage, VkMemoryPropertyFlags props,
                             VkBuffer *buf, VkDeviceMemory *mem);
VkShaderModule prism_vk_load_spv(VkDevice dev, const char *path);

int  prism_vk_init(PrismVkCtx *vk, int no_ring0);
void prism_vk_destroy(PrismVkCtx *vk);

int  prism_engine_run(PrismVkCtx *vk, PrismNeuroCore *nc, const PrismCartridge *cart,
                      void *cart_ctx, const PrismRunCfg *cfg, uint32_t lifetime_steps);

void prism_render_arena_3d_png(const char *path, const float *traj, uint32_t count);

typedef struct {
    FILE    *fp;
    uint8_t *rgb_tmp;
    uint32_t width;
    uint32_t height;
} PrismVideoPipe;

int  prism_write_png_rgb24(const char *path, const uint32_t *rgba, uint32_t w, uint32_t h);
int  prism_video_open(PrismVideoPipe *vp, const char *out_path, uint32_t w, uint32_t h, uint32_t fps);
void prism_video_write_frame(PrismVideoPipe *vp, const uint32_t *rgba);
void prism_video_close(PrismVideoPipe *vp);

void prism_render_cavern_frame(uint32_t *fb_1920x1080, const EcoWorldState *w,
                               const CavernPool *pool, const float agent_pos[16][3],
                               float night_phase, uint32_t step, uint32_t day_num);
int  prism_render_brain_turntable(const char *pnv_path, const char *out_png, const char *out_mp4);

#endif
