#pragma once
#include <stdint.h>
#include <stddef.h>
#include "prism_executive.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// PRISM CHUNKED & SUBCORTEX ABI (std430 aligned / Cross-Vendor / PURITY = 0)
// ============================================================================

#define PRISM_CHUNK_MAGIC         "PRS7"
#define PRISM_ABI_VER             851u
#define PRISM_NEO_DENSE_CAP       2048u // Fits 1,216+ cell multi-gen pregnancies without clipping!
#define PRISM_NEO_DENSE_EYES_CAP  128u
#define PRISM_SLEEP_SNAP_FRAMES   64u   // Minimum N >= 64 frames for exact Gaussian O-Info!
#define PRISM_DORMANT_MAX         256u  // Max archived dormant modules in "DORM" chunk
#define PRISM_MAP_ELITES_DIM      4u    // 4 x 4 = 16 behavioral niches
#define PRISM_MAP_ELITES_CELLS    16u
#define PRISM_SOCIAL_NORMS_CNT    8u    // Leading-Eight (L1..L8)
#define PRISM_SUB_MAX_BLOCK_NODES 1024u
#define PRISM_CRITIC_TAPS         128u
#define PRISM_CRITIC_BINS         16u
#define PRISM_CRITIC_WORDS        1024u // 128 x 16 x fp16 = exact 4,096 B VRAM!
#define PRISM_DRQ_MAX_ROSTER      16u
#define PRISM_OUT_DIM             16u   // 4 x vec4: u[0..5] kin | u[6..9] emit | u[10] mode | u[11] xfer | u[12..15] hooks
#define PRISM_MAX_COLS            16u   // col_id 0..15
#define PRISM_MAX_SUB_BLOCKS      16u
#define PRISM_ACTIVE_SUB_TOP      4u
#define PRISM_CODEBOOK_SIZE       16u
#define PRISM_DREAM_BRANCHES      4u
#define PRISM_NEOCORTEX_CAP       2048u
#define PRISM_SUB_PRUNE_LIMIT     30000u

#define PRISM_FEAT_SUBCORTEX_CSR  (1u << 0)
#define PRISM_FEAT_THALAMUS_LOCK  (1u << 1)
#define PRISM_FEAT_PC_LOCAL       (1u << 2)
#define PRISM_FEAT_DREAM_EFE      (1u << 3)
#define PRISM_FEAT_CODEBOOK_VQ    (1u << 4)
#define PRISM_FEAT_DORMANT_BANK   (1u << 5)

// [0..1] role | [2..5] col_id | [6..7] depth | [8..10] c_birth | [11] active
// [12..27] parent_idx (16b) | [28..29] ei_type | [30..31] stream_role
static inline uint32_t prism_pack_meta(
    uint32_t role, uint32_t col_id, uint32_t depth, uint32_t c_birth,
    uint32_t active, uint32_t parent_idx, uint32_t ei_type, uint32_t stream_role)
{
    return (role         & 0x3u)
         | ((col_id      & 0xFu)    << 2)
         | ((depth       & 0x3u)    << 6)
         | ((c_birth     & 0x7u)    << 8)
         | ((active      & 0x1u)    << 11)
         | ((parent_idx  & 0xFFFFu) << 12)
         | ((ei_type     & 0x3u)    << 28)
         | ((stream_role & 0x3u)    << 30);
}

static inline uint32_t prism_meta_col(uint32_t m)    { return (m >> 2)  & 0xFu; }
static inline uint32_t prism_meta_active(uint32_t m) { return (m >> 11) & 0x1u; }
static inline uint32_t prism_meta_parent(uint32_t m) { return (m >> 12) & 0xFFFFu; }

typedef struct {
    float act;
    float prev_act;
    float pred_act;
    float mem_echo;
} PrismHot;

typedef struct {
    uint32_t dna_lo;
    uint32_t dna_hi;
    uint32_t meta;
    uint32_t homology_id;
} PrismGenome;

typedef struct {
    float e_fast;
    float e_slow;
    float mu_act;
    float var_act;
} PrismPcStats;

typedef struct {
    uint16_t vitality_u16;
    uint8_t  fused_gen;
    uint8_t  v_flags;      // [0..2] core | [3] macro_anchor | [4] plast_lock | [5] ndp_born | [6..7] clock_tier
    uint16_t partner_idx;
    uint16_t synergy_u16;
} PrismVitality;

typedef struct {
    uint16_t src_idx;
    uint16_t dst_idx;
    int16_t  w_snorm;
    uint16_t flags;        // [0..3] col_id | [4] active | [5..10] age_6b | [11..12] ei_pair | [13] ndp | [14..15] hep_gate
} PrismPredAxon;

typedef struct {
    uint32_t w_local_packed; // Ternary weights [0..19], memMode [24..25], owner [26..27], or eye gene
    uint32_t flags_role;     // [1:0]=role, [15:8]=biasSh, [31:16]=age
    uint32_t seed_hash;      // AssocHub bit = (seed_hash & 15u) == 0u
    uint32_t layout_meta;    // [8:0]=brick_id | [11:9]=lid&7 | [16:12]=x_layer
                             // [20:17]=out_axis | [21]=col1_blend | [31:22]=src_col1_mask (10b)
    uint32_t src_pack[5];    // 10 x uint16 local indices (0xFFFF = none): a0..a5, ax0, ax1, res0, res1
    uint32_t extra_meta;     // [15:0]=flags | [31:16]=orig_voxel_id
    float    bias_exact;     // Exact float32 bias = biasSh * 0.025f
    float    tau_exact;      // Exact float32 mem alpha (0.88 / 0.95 / 0.98)
} PrismSubNode;

typedef struct {
    float    centroid[8];
    float    var[8];
    uint32_t slice_offset[8]; // [X6..X12, end]
    uint32_t neuron_offset;
    uint32_t neuron_count;
    uint32_t edge_offset;
    uint32_t edge_count;
    uint32_t epoch_born;
    uint32_t use_counter;
    uint32_t out_mask;        // Legacy blocks = 0x003F
    uint32_t block_flags;
} PrismSubBlock;

typedef struct {
    float    proto[PRISM_CODEBOOK_SIZE][4];
    uint32_t usage_cnt[PRISM_CODEBOOK_SIZE];
} PrismCodebook;

typedef struct {
    uint8_t  self_ring[4];
    uint8_t  ext_ring[4];
    float    thought_gain;
    uint32_t thought_steps;
} PrismInnerRec;

typedef struct {
    int16_t  trial_u[PRISM_OUT_DIM]; // 32 B snorm16
    float    rollout_val;
    float    rollout_unc;
    float    rollout_epistemic;
    uint32_t steps_run;
    uint32_t macro_gaze_meta[4];
} PrismDreamBranch;

typedef struct {
    float    ch_gain[8];
    float    dyn_warp[4];
    float    eff_grad[2];
    float    delta_v_gain;
    uint32_t origin_id;
} PrismWish;

typedef struct {
    float    thalamus_w[4];   // offset 0..15  (16B aligned -> matches GLSL vec4!)
    uint32_t dream_cmd[3];    // offset 16..27
    uint32_t active_mode;     // offset 28..31
    uint32_t sleep_cmd[3];    // offset 32..43
    uint32_t neuromod_s8x4;   // offset 44..47
    uint32_t aux_cmd[3];      // offset 48..59
    uint32_t feature_flags;   // offset 60..63
} PrismCtrlIndirect;          // = 64 B exact in BOTH C11 & GLSL std430!

typedef struct {
    char     magic[4];        // "PRS7"
    uint32_t abi_version;     // 700
    uint8_t  bio_sex;         // 0 = XX, 1 = XY
    uint8_t  generation;
    uint16_t species_id;
    uint32_t lineage_seed;
    uint32_t parent_xx_hash;
    uint32_t parent_xy_hash;
    uint32_t chunk_count;
    uint32_t total_crc32;
    float    dna_centroid[6];
    uint32_t feature_mask;
    uint32_t schema_meta;
} PrismFileHeader;

typedef struct {
    char     tag[4];          // "SUBC","NEOC","PRED","CDBC","DORM","META","WISH" (+ skip unknown)
    uint32_t version;
    uint32_t byte_size;
    uint32_t crc32;
} PrismChunkHeader;

_Static_assert(sizeof(PrismHot)          == 16,  "PrismHot must be 16B");
_Static_assert(sizeof(PrismGenome)       == 16,  "PrismGenome must be 16B");
_Static_assert(sizeof(PrismPcStats)      == 16,  "PrismPcStats must be 16B");
_Static_assert(sizeof(PrismVitality)     == 8,   "PrismVitality must be 8B");
_Static_assert(sizeof(PrismPredAxon)     == 8,   "PrismPredAxon must be 8B");
_Static_assert(sizeof(PrismSubNode)      == 48,  "PrismSubNode must be 48B");
_Static_assert(sizeof(PrismSubBlock)     == 128, "PrismSubBlock must be 128B");
_Static_assert(sizeof(PrismCodebook)     == 320, "PrismCodebook must be 320B");
_Static_assert(sizeof(PrismInnerRec)     == 16,  "PrismInnerRec must be 16B");
_Static_assert(sizeof(PrismDreamBranch)  == 64,  "PrismDreamBranch must be 64B");
_Static_assert(sizeof(PrismWish)         == 64,  "PrismWish must be 64B");
_Static_assert(sizeof(PrismCtrlIndirect) == 64,  "PrismCtrlIndirect must be 64B");
_Static_assert(sizeof(PrismFileHeader)   == 64,  "PrismFileHeader must be 64B");
_Static_assert(sizeof(PrismChunkHeader)  == 16,  "PrismChunkHeader must be 16B");

typedef struct {
    float    p5;
    float    p95;
    float    v_hat;
    float    last_rpe;
    float    gamma_pol;
    float    u_ood;
    float    i_gain;
    float    best_efe;
    uint32_t best_branch;
    uint32_t sys2_triggers;
    uint32_t sys2_steps_total;
    uint32_t wish_count;
    float    traced_err;
    float    regret_ema;
    float    pad0;
    float    pad1;
} PrismCriticState;

_Static_assert(sizeof(PrismCriticState) == 64, "PrismCriticState must be 64B");

typedef struct {
    uint32_t voxel_idx;
    uint32_t dna_lo;
    uint32_t dna_hi;
    uint32_t pad0;
    uint32_t cell_words[16]; // Exact 64B NeuroMetaCluster payload
} PrismNeoVoxel;

_Static_assert(sizeof(PrismNeoVoxel) == 80, "PrismNeoVoxel must be 80B");

typedef struct {
    float    reserve;         // [0..1] Metabolic ATP reserve (penalized by idle cells)
    float    integrity;       // [0..1] Structural integrity (damaged by penalties, healed in sleep)
    float    load;            // [0..1] Fatigue / adenosine pressure (triggers autonomous sleep)
    float    epistemic_idx;   // Cumulative fused + preserved knowledge score
    uint32_t mode_state;      // 0 = WAKE | 1 = SLEEP_CONSOLIDATION
    uint32_t sleep_cycles;    // Total autonomous/scheduled sleep cycles run
    uint32_t fused_bind_cnt;  // Nonlinear BIND synergy fusions (Omega < -0.08)
    uint32_t merged_zip_cnt;  // Redundant ZipIt! + REPAIR merges (Omega > +0.08)
    uint32_t bmr_pruned_cnt;  // 1D Gaussian BMR autophaged cells
    uint32_t dormant_cnt;     // High-value cells archived into "DORM" bank
    uint32_t pad0;
    uint32_t pad1;
} PrismHomeoState;

_Static_assert(sizeof(PrismHomeoState) == 48, "PrismHomeoState must be 48B");

typedef struct {
    PrismFileHeader  header;
    float            raw_mean[8];
    float            raw_var[8];
    uint32_t         age_steps;
    uint32_t         probe_samples;
    uint32_t         sub_block_count;
    PrismSubBlock   *sub_blocks;
    uint32_t         sub_node_count;
    PrismSubNode    *sub_nodes;
    uint32_t         neo_active_count;
    PrismHot        *neo_hot;
    PrismGenome     *neo_genome;
    PrismPcStats    *neo_pc;
    PrismVitality   *neo_vitality;
    uint32_t         pred_axon_count;
    PrismPredAxon   *pred_axons;
    uint32_t          neo_vox_count;
    PrismNeoVoxel    *neo_voxels;
    uint32_t          has_critic;
    uint32_t         *critic_w;        // PRISM_CRITIC_WORDS uint32_t (4,096 B)
    uint32_t          wish_count;
    PrismWish        *wishes;
    uint32_t          skipped_unknown_chunks;
    uint32_t          has_codebook;
    PrismCodebook     codebook;
    uint32_t          dormant_count;
    PrismNeoVoxel    *dormant_voxels;
    uint32_t          has_exec;
    PrismExecState    exec_state;
} PrismBrain;

struct PrismVkCtx;

uint32_t prism_crc32(const void *data, size_t len);
int      prism_chunk_save_pnv(const char *path, const PrismBrain *brain);
int      prism_chunk_load_pnv(const char *path, PrismBrain *out_brain);
void     prism_brain_free(PrismBrain *brain);

int      prism_subcortex_upgrade_pnv(const char *in_path, const char *out_path, uint32_t fallback_seed);
int      prism_subcortex_test_chunk_skip(const char *pnv_path);
int      prism_subcortex_bench(struct PrismVkCtx *vk, const char *pnv_path);
int      prism_drq_spar_and_update(const char *archive_path, const char *champ_path,
                                   float fitness, float regret_ema, float traced_err,
                                   const float dna_centroid[6], uint32_t generation);

typedef struct {
    uint32_t w_local_packed; // c0.x
    uint32_t dna_lo;         // c0.y
    uint32_t dna_hi;         // c0.z
    uint32_t meta_pack;      // c0.w: [1:0]=role | [9:2]=bid(0..191) | [12:10]=blid&7 | [17:13]=gx | [18]=isAssocHub | [19]=isOwner4 | [23:20]=out_ax | [31:24]=biasSh(int8)
    uint32_t src_pack[4];    // c1: 8 x uint16 (bit15=0 -> LDS 0..1023, bit15=1 -> Col0 shadow HotA, 0xFFFF=none)
} PrismDenseNeoCore;

typedef struct {
    float    morph_z;        // dyn.x (live opEcho)
    float    mem_echo;       // dyn.y (live memEcho)
    uint32_t aux_z;          // dyn.z: [14:0]=voxel_idx | [15]=has_p/c2_ok | [25:16]=parent_or_c2_loc | [27:26]=c2_tq
    uint32_t aux_w;          // dyn.w: Motor: [7:0]=core_mask, [15:8]=col3_mask | Eye: eye_slot (0..127)
} PrismDenseNeoDyn;

typedef struct {
    uint32_t local_id;
    uint32_t voxel_idx;
    uint32_t w_local_packed;
    uint32_t seed_hash;
    uint32_t eye_lat_lo;
    uint32_t eye_lat_hi;
    uint32_t eye_flags;      // [0]=diff_p | [1]=isSelfE | [2]=eyeProt | [4:3]=eyeOwn
    float    trace;
} PrismDenseEye;

_Static_assert(sizeof(PrismDenseNeoCore) == 32, "PrismDenseNeoCore must be 32B");
_Static_assert(sizeof(PrismDenseNeoDyn)  == 16, "PrismDenseNeoDyn must be 16B");
_Static_assert(sizeof(PrismDenseEye)     == 32, "PrismDenseEye must be 32B");

typedef struct {
    uint32_t m2_pack[6];     // 12 x uint16: [9:0]=local_id, [11:10]=tq, [12]=valid
    uint32_t pad0;
    uint32_t pad1;
} PrismDenseMotorM2;

_Static_assert(sizeof(PrismDenseMotorM2) == 32, "PrismDenseMotorM2 must be 32B");

typedef struct {
    float    baseline_fit;
    float    trained_fit;
    float    baldwin_delta;     // (trained_fit - baseline_fit)
    float    learn_velocity;    // baldwin_delta per 1024 steps
    float    baldwin_score;     // Composite: trained_fit + 0.35 * max(0, baldwin_delta)
    float    hybrid_ratio;      // Behavioral descriptor X in [0..1]
    float    temporal_depth;    // Behavioral descriptor Y in [0..1]
    uint32_t niche_x;           // 0..3
    uint32_t niche_y;           // 0..3
} PrismBaldwinReport;

typedef struct {
    float    aura[16];          // Decaying honest-signaling aura [0..1]
    uint8_t  rep[16];           // Leading-Eight reputation: 0=BAD, 1=GOOD
    uint32_t norm_id;           // 0..7 => L1..L8 (default 5 => L6 Stern Judging)
    uint32_t mentor_transfers;  // Costly codebook transmissions completed
    uint32_t coop_good;         // Justified cooperation events
    uint32_t refuse_bad;        // Justified sanction events
    float    signaling_cost;    // Total metabolic reserve paid for signaling
} PrismSocialState;

int  prism_map_elites_update(const char *archive_path, const char *champ_path,
                             const PrismBaldwinReport *br, const float dna_centroid[6],
                             uint8_t bio_sex, uint8_t generation);
int  prism_mate_check_headers(const char *path_a, const char *path_b);

void prism_social_init(PrismSocialState *ss, uint32_t norm_id);
void prism_social_step_gen(PrismSocialState *ss, PrismHomeoState *homeo,
                           PrismCodebook *cb, const float fitness[16],
                           const float motor_sig[16][4], uint32_t gen_id);
void prism_social_print_audit(const PrismSocialState *ss, const PrismCodebook *cb);

#ifdef __cplusplus
}
#endif
