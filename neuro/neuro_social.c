#include <stdio.h>
#include <string.h>
#include <math.h>
#include "prism_neuro.h"
#include "prism_subcortex.h"

extern void prism_codebook_mhng_step(PrismCodebook *cb, const float peer_vec[4], uint32_t sym,
                                     float accept_prob, uint32_t rng_seed);

/* Leading-Eight indirect reciprocity assessment table (Ohtsuki & Iwasa):
 * Index bitmask: (donor_rep << 2) | (recip_rep << 1) | action_coop
 * Bits [0..7] encode whether donor is judged GOOD(1) or BAD(0) for each 3-bit case. */
static const uint8_t LEADING_EIGHT_LUT[PRISM_SOCIAL_NORMS_CNT] = {
    0xEAu, /* L1: Standing       */
    0xE2u, /* L2: Consistent     */
    0xBAu, /* L3: Simple Standing*/
    0xB2u, /* L4: Generous       */
    0xCAu, /* L5: Stern-A        */
    0xC2u, /* L6: Stern Judging  (default: help GOOD->G, punish BAD->G, help BAD->B) */
    0x8Au, /* L7: Strict-A       */
    0x82u  /* L8: Strict-B       */
};

static uint8_t assess_leading_eight(uint32_t norm_id, uint8_t donor_g, uint8_t recip_g, uint8_t coop) {
    uint32_t nid = (norm_id < PRISM_SOCIAL_NORMS_CNT) ? norm_id : 5u;
    uint32_t bit = (((uint32_t)donor_g & 1u) << 2u)
                 | (((uint32_t)recip_g & 1u) << 1u)
                 | ((uint32_t)coop & 1u);
    return (uint8_t)((LEADING_EIGHT_LUT[nid] >> bit) & 1u);
}

void prism_social_init(PrismSocialState *ss, uint32_t norm_id) {
    if (!ss) return;
    memset(ss, 0, sizeof(*ss));
    ss->norm_id = (norm_id < PRISM_SOCIAL_NORMS_CNT) ? norm_id : 5u;
    for (uint32_t i = 0u; i < 16u; ++i) {
        ss->aura[i] = 0.50f;
        ss->rep[i]  = 1u; /* Start with neutral-good standing */
    }
}

void prism_social_step_gen(PrismSocialState *ss, PrismHomeoState *homeo,
                           PrismCodebook *cb, const float fitness[16],
                           const float motor_sig[16][4], uint32_t gen_id)
{
    if (!ss || !fitness) return;

    /* 1. Compute median fitness threshold for honest competence signal */
    float sorted[16];
    memcpy(sorted, fitness, sizeof(sorted));
    for (uint32_t i = 0u; i < 16u; ++i) {
        for (uint32_t j = i + 1u; j < 16u; ++j) {
            if (sorted[j] < sorted[i]) {
                float t = sorted[i]; sorted[i] = sorted[j]; sorted[j] = t;
            }
        }
    }
    float med_fit = 0.5f * (sorted[7] + sorted[8]);
    float top_fit = sorted[15];
    float span    = fmaxf(top_fit - sorted[0], 1.0f);

    /* 2. Decaying Aura update: exponential decay 0.90x + honest competence refresh */
    for (uint32_t i = 0u; i < 16u; ++i) {
        float rel = fmaxf(0.0f, (fitness[i] - med_fit) / span);
        ss->aura[i] = fminf(1.0f, 0.90f * ss->aura[i] + 0.35f * rel);
        /* Low-fitness freeloaders drop standing if aura decays below 0.30 */
        if (ss->aura[i] < 0.28f && fitness[i] < med_fit) ss->rep[i] = 0u;
    }

    /* 3. Pairwise Leading-Eight & Costly Trade-Off Signaling (top mentors -> peer learners) */
    for (uint32_t d = 0u; d < 16u; ++d) {
        if (fitness[d] < med_fit) continue; /* Only competent peers act as mentors */
        uint32_t r = (d + 5u + (gen_id & 7u)) & 15u;
        if (r == d) r = (r + 1u) & 15u;

        /* Costly signaling requires available metabolic reserve (> 0.25) AND GOOD recipient */
        int can_pay = (!homeo) || (homeo->reserve > 0.25f);
        uint8_t will_coop = (uint8_t)((can_pay && ss->rep[r] == 1u && ss->aura[d] >= 0.42f) ? 1u : 0u);

        if (will_coop) {
            ss->coop_good++;
            if (homeo) {
                float cost = 0.008f;
                homeo->reserve = fmaxf(0.05f, homeo->reserve - cost);
                ss->signaling_cost += cost;
            }
            /* Honest Trade-Off Signal: broadcast mentor's 4D symbol into shared FSCL/MHNG codebook */
            if (cb && motor_sig) {
                uint32_t sym = prism_codebook_fscl_quantize(cb, motor_sig[d], 1, 0.08f);
                if (sym > 0u) {
                    prism_codebook_mhng_step(cb, motor_sig[d], sym, 0.65f, gen_id * 97u + d * 13u + r);
                    ss->mentor_transfers++;
                }
            }
            ss->aura[d] = fminf(1.0f, ss->aura[d] + 0.08f);
            ss->aura[r] = fminf(1.0f, ss->aura[r] + 0.05f);
        } else if (ss->rep[r] == 0u) {
            ss->refuse_bad++;
        }

        ss->rep[d] = assess_leading_eight(ss->norm_id, ss->rep[d], ss->rep[r], will_coop);
    }
}

void prism_social_print_audit(const PrismSocialState *ss, const PrismCodebook *cb) {
    if (!ss) return;
    uint32_t good_cnt = 0u;
    double sum_aura = 0.0;
    for (uint32_t i = 0u; i < 16u; ++i) {
        if (ss->rep[i]) good_cnt++;
        sum_aura += (double)ss->aura[i];
    }
    float cb_ent = cb ? prism_codebook_entropy(cb) : 0.0f;
    printf("[SOCIAL L%u] RepGood=%u/16 | MeanAura=%.3f | MentorTx=%u (CoopG=%u, RefuseB=%u) | SigCost=%.3f | CodebookEnt=%.3f\n",
           ss->norm_id + 1u, good_cnt, sum_aura / 16.0, ss->mentor_transfers,
           ss->coop_good, ss->refuse_bad, ss->signaling_cost, cb_ent);
}
