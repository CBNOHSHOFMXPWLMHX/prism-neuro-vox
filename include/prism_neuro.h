#ifndef PRISM_NEURO_H
#define PRISM_NEURO_H

#include <stdint.h>
#include <vulkan/vulkan.h>
#include "prism_abi.h"
#include "prism_subcortex.h"

#define ROLE_AIR    0u
#define ROLE_RELAY  1u
#define ROLE_INPUT  2u
#define ROLE_OUTPUT 3u

#define PNV_MAGIC   0x31564E50u

typedef struct __attribute__((aligned(16))) {
    uint32_t w_local_packed;
    uint32_t flags_role;
    uint32_t axons_packed;
    uint32_t seed_hash;
} StepCacheNode;

_Static_assert(sizeof(StepCacheNode) == 16, "StepCacheNode MUST be 16 bytes!");

typedef struct {
    uint32_t x;
    uint32_t y;
    uint32_t z;
    uint32_t pad;
} IndirectDispatchBuf;

typedef struct {
    uint32_t src_idx[16];
    uint32_t mut_seed;
    uint32_t gen_id;
    uint32_t pad0, pad1;
} MitosisPush;

typedef struct __attribute__((aligned(64))) {
    float    act;
    float    trace;
    float    pred_err;
    float    energy;
    uint32_t w_local_packed;
    uint32_t w_lat_lo;
    uint32_t w_lat_hi;
    uint32_t axon_dst0;
    uint32_t axon_dst1;
    float    morph_x;
    float    morph_y;
    float    morph_z;
    uint32_t flags_role;
    uint32_t active_mask;
    uint32_t seed_hash;
    uint32_t crc32c;
} NeuroMetaCluster;

_Static_assert(sizeof(NeuroMetaCluster) == 64, "NeuroMetaCluster MUST be 64 bytes!");

typedef struct {
    uint32_t active_count;
    uint32_t total_born;
    uint32_t total_pruned;
    uint32_t nan_count;
    uint32_t err_accum_q16;
    uint32_t err_samples;
    uint32_t synapse_count;
    uint32_t ballot_skipped;
    uint32_t eye_count;
    uint32_t surprise_accum_q16;
    uint32_t surprise_samples;
    uint32_t eyes_born;
} NeuroStats;

_Static_assert(sizeof(NeuroStats) == 48, "NeuroStats MUST be 48 bytes!");

typedef struct {
    float    lr;
    float    growth_thresh;
    float    prune_thresh;
    uint32_t phys_step;
    uint32_t subtick;
    uint32_t max_clusters;
    uint32_t dream_mode;
    uint32_t pad1;
} NeuroPush;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t grid_x, grid_y, grid_z;
    uint32_t lifetime_steps;
    uint32_t seed;
    uint32_t reserved;
} PnvHeader;

typedef struct __attribute__((aligned(16))) {
    float    ema_mean[8];
    float    ema_var[8];
    float    coverage[8];
    uint32_t born_per_ch[8];
    uint32_t mitosis_splits;
    uint32_t probe_samples;
    uint32_t pad0;
    uint32_t pad1;
} PrismRawStats;

_Static_assert(sizeof(PrismRawStats) == 144, "PrismRawStats MUST be 144 bytes!");

typedef struct PrismNeuroCore {
    VkBuffer       bufA, bufB, bufBackup, bufStats, bufStage, bufRawStats, bufDna, bufDnaTmp;
    VkBuffer       bufActiveBricks, bufIndirect, bufHotA, bufHotB, bufStepCache;
    VkDeviceMemory memA, memB, memBackup, memStats, memStage, memRawStats, memDna, memDnaTmp;
    VkDeviceMemory memActiveBricks, memIndirect, memHotA, memHotB, memStepCache;

    VkDeviceSize   poolSz, swarmPoolSz, hotSz, swarmHotSz, swarmCacheSz, bricksSz;
    /* v7.1.0 Local Learning State (DEVICE_LOCAL: 4-pole fp16 RTRL + iPC stats) */
    VkBuffer       bufRtrl, bufPcStats;
    VkDeviceMemory memRtrl, memPcStats;
    VkDeviceSize   rtrlSz, pcStatsSz;
    NeuroStats          *st;
    IndirectDispatchBuf *ind;
    NeuroMetaCluster    *pStage;
    PrismRawStats       *rawSt;
    uint32_t            *dna;

    VkDescriptorSetLayout dslNeuro;
    VkDescriptorPool      dpNeuro;
    VkDescriptorSet       dsNeuro[2]; /* ping-pong HotA<->HotB */

    VkPipelineLayout plHot, plLearn, plGrowth, plMitosis;
    VkShaderModule   smHot, smLearn, smGrowth, smMitosis;
    VkPipeline       pipeHot, pipeLearn, pipeGrowth, pipeMitosis;

    uint32_t max_clusters;
    uint32_t gest_alpha_q16;
    uint8_t  bio_sex;      /* 0 = XX Female, 1 = XY Male */
    uint8_t  generation;
    uint8_t  gamete_chrom; /* 0 = X-sperm, 1 = Y-sperm */
    uint8_t  bio_pad;
    uint32_t lineage_seed;

    /* Dense LDS-Fused Subcortex Runtime (active when loading PRS7 chunked .pnv) */
    int            sub_enabled;
    int            eval_single_agent;
    uint32_t       sub_block_count;
    uint32_t       sub_node_count;
    void          *sub_blocks_cpu; /* Preserved CPU copy for PRS7 round-trip save */
    void          *sub_nodes_cpu;
    VkBuffer       bufSubBlocks, bufSubNodes, bufSubCtrl, bufSubHot, bufSubMem, bufSubOut;
    VkDeviceMemory memSubBlocks, memSubNodes, memSubCtrl, memSubHot, memSubMem, memSubOut;
    void          *pSubCtrl;
    VkDescriptorSetLayout dslThalamus, dslSubcortex;
    VkDescriptorPool      dpSubcortex;
    VkDescriptorSet       dsThalamus, dsSubcortex;
    VkPipelineLayout      plThalamus, plSubcortex;
    VkShaderModule        smThalamus, smSubcortex;
    VkPipeline            pipeThalamus, pipeSubcortex;

    /* v7.2.0 4KB DreamerV3 Critic + System-2 EFE + Wish Engine */
    int            sys2_enabled;
    VkBuffer       bufCriticW, bufCriticSt, bufDreamBr, bufWish;
    VkDeviceMemory memCriticW, memCriticSt, memDreamBr, memWish;
    void          *pCriticW, *pCriticSt, *pWish;
    VkDescriptorSetLayout dslSys2;
    VkDescriptorPool      dpSys2;
    VkDescriptorSet       dsSys2;
    VkPipelineLayout      plSys2;
    VkShaderModule        smSys2;
    VkPipeline            pipeSys2;

    /* v7.3.0 Homeostasis + 16-sym FSCL Codebook + Dormant Bank */
    int              homeo_enabled;
    PrismHomeoState  homeo;
    PrismCodebook    codebook;
    uint32_t         dormant_count;
    void            *dormant_bank; /* PRISM_DORMANT_MAX * sizeof(PrismNeoVoxel) */
    PrismSocialState social;
    int              has_mother_x12_backup;
    uint32_t         implant_xy_hash;
    NeuroMetaCluster mother_x12_backup[12]; /* Exact X12(6) + X13(6) snapshot for zero-lobotomy birth */

    /* Dense 1D Neocortex Runtime (16 compact workgroups instead of 4,400 sparse bricks) */
    int              use_dense_neo;
    VkBuffer         bufActiveVoxels, bufActiveCounts;
    VkDeviceMemory   memActiveVoxels, memActiveCounts;
    uint32_t        *activeCounts;
    VkBuffer              bufVoxToLocal, bufDenseNodes, bufDenseM2, bufDenseDyn;
    VkDeviceMemory        memVoxToLocal, memDenseNodes, memDenseM2, memDenseDyn;
    VkBuffer              bufDenseEyes, bufDenseEyeCounts;
    VkDeviceMemory        memDenseEyes, memDenseEyeCounts;
    VkDescriptorSetLayout dslPack, dslDenseEyes, dslDenseStep, dslDenseLearn;
    VkDescriptorPool      dpDense;
    VkDescriptorSet       dsPack, dsDenseEyes, dsDenseStep, dsDenseLearn;
    VkPipelineLayout      plPack, plEyesDense, plHotDense, plLearnDense;
    VkShaderModule        smPack, smEyesDense, smHotDense, smLearnDense;
    VkPipeline            pipePack, pipeEyesDense, pipeHotDense, pipeLearnDense;

    /* Exact hybrid mother backup for 100% zero-lobotomy multi-world birth */
    PrismRawStats    mother_raw_backup;
    uint32_t         mother_critic_backup[PRISM_CRITIC_WORDS];

    /* v8.0.0 F1-F4 Executive State (Active Fovea Gaze, Macro-Actions, Dale/Neuromod, NDP) */
    int            exec_enabled;
    VkBuffer       bufExec;
    VkDeviceMemory memExec;
    void          *pExec;

    /* v8.1.0 Exact mother EXEC/WISH backup for zero-lobotomy birth */
    PrismExecState mother_exec_backup;
    PrismWish      mother_wish_backup[PRISM_SWARM_N];
} PrismNeuroCore;

int  prism_neuro_init(PrismNeuroCore *nc, PrismVkCtx *vk, VkDescriptorSetLayout dslBus,
                      uint32_t max_clusters, uint32_t seed, const char *load_brain_path,
                      uint32_t *out_lifetime_steps, int *out_loaded);
void prism_neuro_destroy(PrismNeuroCore *nc, VkDevice dev);

int  prism_neuro_load_slot(PrismNeuroCore *nc, PrismVkCtx *vk, uint32_t slot, const char *pnv_path,
                           uint8_t *out_sex, uint8_t *out_gen);
int  prism_neuro_save_slot(PrismNeuroCore *nc, PrismVkCtx *vk, uint32_t slot, const char *pnv_path,
                           uint8_t bio_sex, uint8_t generation, uint32_t age_steps);

void     prism_codebook_init(PrismCodebook *cb, uint32_t seed);
uint32_t prism_codebook_fscl_quantize(PrismCodebook *cb, const float vec4_in[4], int do_update, float lr);
void     prism_codebook_newborn_bottleneck(PrismCodebook *cb, uint32_t seed);
float    prism_codebook_entropy(const PrismCodebook *cb);
void     prism_homeo_init(PrismHomeoState *h);
int      prism_homeo_step_gen(PrismHomeoState *h, uint32_t active_neo, uint32_t idle_cells,
                              float mean_lp, float traced_err, float avg_reward, uint32_t cols);
int      prism_sleep_consolidate(PrismNeuroCore *nc, PrismVkCtx *vk,
                                 const float *act_hist, const float *y_hist,
                                 uint32_t n_frames, uint32_t max_nodes_hist,
                                 const uint32_t *hist_vox_ids, uint32_t hist_node_cnt);
void     prism_neuro_compute_dna_centroid(const PrismNeuroCore *nc, const NeuroMetaCluster *pool,
                                          float out_centroid[6], float *out_hyb_ratio, float *out_temporal_depth);

void prism_neuro_record_step(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                             float lr, float g_thr, float p_thr, uint32_t phys_step,
                             uint32_t dream_mode, const VkMemoryBarrier *compBar);
void prism_neuro_record_learn(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                              float lr, float g_thr, float p_thr, uint32_t phys_step,
                              const VkMemoryBarrier *compBar);
void prism_neuro_record_growth(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                               float lr, float g_thr, float p_thr, uint32_t phys_step,
                               int sync_only, const VkMemoryBarrier *fillBar);
void prism_neuro_record_mitosis(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                                const MitosisPush *mpc, const VkMemoryBarrier *compBar,
                                const VkMemoryBarrier *fillBar);
void prism_neuro_record_copy_hot(PrismNeuroCore *nc, VkCommandBuffer cmd);
void prism_neuro_reset_subcortex_state(PrismNeuroCore *nc, VkCommandBuffer cmd,
                                       int clear_hot_mem, const VkMemoryBarrier *fillBar);

int  prism_sys2_init(PrismNeuroCore *nc, PrismVkCtx *vk, VkDescriptorSetLayout dslBus,
                     const uint32_t *init_critic_w, const void *init_wishes, uint32_t init_wish_n);
void prism_sys2_destroy(PrismNeuroCore *nc, VkDevice dev);
void prism_sys2_reset_eval_state(PrismNeuroCore *nc);
void prism_sys2_record(PrismNeuroCore *nc, VkCommandBuffer cmd, VkDescriptorSet dsBus,
                       uint32_t phys_step, uint32_t mode, uint32_t dream_mode,
                       float lr, const VkMemoryBarrier *compBar);
void prism_sys2_print_audit(const PrismNeuroCore *nc);

void prism_neuro_readback_slice(PrismNeuroCore *nc, PrismVkCtx *vk, uint32_t aid, NeuroMetaCluster *out);
void prism_neuro_upload_slice(PrismNeuroCore *nc, PrismVkCtx *vk, uint32_t aid, const NeuroMetaCluster *in);
uint32_t prism_neuro_audit_topology(PrismNeuroCore *nc, PrismVkCtx *vk, const char *tag, int do_verify);
void prism_neuro_run_dream(PrismNeuroCore *nc, PrismVkCtx *vk, VkDescriptorSet dsBus,
                           uint32_t dream_steps);

#define PNV_TRAILER_MAGIC 0x50525336u /* "PRS6" */
#define PSEED_MAGIC       0x50534544u /* "PSED" */

int  prism_prs7_save_from_buffers(const char *path, const PrismNeuroCore *nc,
                                  const NeuroMetaCluster *pool, const uint32_t *dna0,
                                  const PrismCodebook *cb_override,
                                  uint8_t bio_sex, uint8_t generation, uint32_t lineage_seed,
                                  uint32_t lifetime_steps, uint32_t parent_xx_hash, uint32_t parent_xy_hash,
                                  int include_neo_voxels);
int  prism_pnv_save(const char *path, PrismNeuroCore *nc, PrismVkCtx *vk,
                    uint32_t lifetime_steps, uint32_t seed);
int  prism_pnv_load(const char *path, NeuroMetaCluster *pool_out, NeuroStats *st_out,
                    uint32_t *lifetime_out, PrismRawStats *raw_out, int *has_raw_out,
                    uint32_t *dna_out, int *has_dna_out,
                    uint8_t *out_sex, uint8_t *out_gen, uint32_t *out_lin);
void prism_seed_dna_from_op(uint32_t op, uint32_t *out_lo, uint32_t *out_hi);

int  prism_seed_distill(PrismNeuroCore *nc, PrismVkCtx *vk, const char *out_path,
                        float keep_ratio, uint32_t context_phase, int col_mode,
                        uint32_t meiosis_seed, int force_founder);
int  prism_seed_breed(const char *seed_a_path, const char *seed_b_path, const char *out_pnv_path,
                      uint32_t seed, int do_verify, PrismVkCtx *vk);

int  prism_gestation_implant(PrismNeuroCore *nc, PrismVkCtx *vk, const char *male_seed_path, uint32_t seed);
int  prism_gestation_save_mother(PrismNeuroCore *nc, PrismVkCtx *vk, const char *out_path,
                                 uint32_t lifetime_steps, uint32_t seed);
int  prism_gestation_birth(PrismNeuroCore *nc, PrismVkCtx *vk, const char *out_path,
                           uint32_t seed, int do_verify);

#endif
