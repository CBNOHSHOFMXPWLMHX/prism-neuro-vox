#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "prism_abi.h"
#include "prism_neuro.h"
#include "prism_subcortex.h"
#include "prism_engine.h"

extern const PrismCartridge PRISM_CARTRIDGE_MAZE3D;
extern const PrismCartridge PRISM_CARTRIDGE_CHASE3D;
extern const PrismCartridge PRISM_CARTRIDGE_LITERACY3D;
extern const PrismCartridge PRISM_CARTRIDGE_DISCOVERY3D;
extern const PrismCartridge PRISM_CARTRIDGE_LOOPHOLE3D;
extern const PrismCartridge PRISM_CARTRIDGE_HEIST3D;
extern const PrismCartridge PRISM_CARTRIDGE_ECO3D;

int main(int argc, char **argv) {
    PrismRunCfg cfg = {
        .steps = 30720u,
        .max_clusters = 1000u,
        .seed = 303u,
        .world_stage = 2u,
        .dream_steps = 0u,
        .curriculum = 0,
        .eval_unseen = 0,
        .verify = 0,
        .quiet_csv = 0,
        .load_brain = NULL,
        .save_brain = NULL,
        .render_prefix = NULL,
        .render_video = NULL,
        .render_every = 64u,
        .render_brain = NULL,
        .social_norm = 5u,
        .epoch_sec = 180u,
        .day_sec = 60u,
        .cavern_gen_ver = 2u
    };
    const char *cart_name = "maze3d";
    const char *distill_out = NULL;
    float distill_keep = 0.35f;
    int distill_col = 0; /* 0=auto, 1=core, 2=active */
    const char *breed_a = NULL, *breed_b = NULL;
    int set_sex = -1, force_founder = 0;
    uint32_t meiosis_seed = 0u;

    for (int i = 1; i < argc; ++i) {
        if      (!strcmp(argv[i], "--cartridge")     && i + 1 < argc) cart_name       = argv[++i];
        else if (!strcmp(argv[i], "--steps")         && i + 1 < argc) cfg.steps       = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--max")           && i + 1 < argc) cfg.max_clusters = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seed")          && i + 1 < argc) cfg.seed        = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--world-stage")   && i + 1 < argc) cfg.world_stage = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--start-stage")   && i + 1 < argc) cfg.start_stage = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--dream-steps")   && i + 1 < argc) cfg.dream_steps = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--load-brain")    && i + 1 < argc) cfg.load_brain  = argv[++i];
        else if (!strcmp(argv[i], "--save-brain")    && i + 1 < argc) cfg.save_brain  = argv[++i];
        else if (!strcmp(argv[i], "--distill")       && i + 1 < argc) distill_out     = argv[++i];
        else if (!strcmp(argv[i], "--distill-keep")  && i + 1 < argc) distill_keep    = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--distill-col")   && i + 1 < argc) {
            const char *m = argv[++i];
            if (!strcmp(m, "core")) distill_col = 1;
            else if (!strcmp(m, "active")) distill_col = 2;
            else distill_col = 0;
        }
        else if (!strcmp(argv[i], "--breed")         && i + 2 < argc) { breed_a = argv[++i]; breed_b = argv[++i]; }
        else if (!strcmp(argv[i], "--implant")       && i + 1 < argc) cfg.implant_seed = argv[++i];
        else if (!strcmp(argv[i], "--save-mother")   && i + 1 < argc) cfg.save_mother  = argv[++i];
        else if (!strcmp(argv[i], "--birth")         && i + 1 < argc) cfg.birth_child  = argv[++i];
        else if (!strcmp(argv[i], "--gestate"))                       cfg.gestate      = 1;
        else if (!strcmp(argv[i], "--set-sex")       && i + 1 < argc) {
            const char *sx = argv[++i];
            if (!strcmp(sx, "male") || !strcmp(sx, "xy") || !strcmp(sx, "1")) set_sex = 1;
            else if (!strcmp(sx, "female") || !strcmp(sx, "xx") || !strcmp(sx, "0")) set_sex = 0;
        }
        else if (!strcmp(argv[i], "--meiosis-seed")  && i + 1 < argc) meiosis_seed = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--force-founder"))                 force_founder = 1;
        else if (!strcmp(argv[i], "--render-prefix") && i + 1 < argc) cfg.render_prefix = argv[++i];
        else if (!strcmp(argv[i], "--render-video")  && i + 1 < argc) cfg.render_video  = argv[++i];
        else if (!strcmp(argv[i], "--render-every")  && i + 1 < argc) cfg.render_every  = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--render-brain")  && i + 1 < argc) cfg.render_brain  = argv[++i];
        else if (!strcmp(argv[i], "--curriculum"))  cfg.curriculum  = 1;
        else if (!strcmp(argv[i], "--eval-unseen")) cfg.eval_unseen = 1;
        else if (!strcmp(argv[i], "--verify"))      cfg.verify      = 1;
        else if (!strcmp(argv[i], "--quiet-csv"))   cfg.quiet_csv   = 1;
        else if (!strcmp(argv[i], "--no-ring0"))    cfg.no_ring0    = 1;
        else if (!strcmp(argv[i], "--upgrade-pnv") && i + 2 < argc) {
            cfg.upgrade_in  = argv[++i];
            cfg.upgrade_out = argv[++i];
        }
        else if (!strcmp(argv[i], "--test-chunk-skip") && i + 1 < argc) cfg.test_chunk_path = argv[++i];
        else if (!strcmp(argv[i], "--bench-subcortex") && i + 1 < argc) cfg.bench_subcortex_path = argv[++i];
        else if (!strcmp(argv[i], "--drq-archive")     && i + 1 < argc) cfg.drq_archive = argv[++i];
        else if (!strcmp(argv[i], "--map-elites")      && i + 1 < argc) cfg.map_elites_path = argv[++i];
        else if (!strcmp(argv[i], "--social-norm")     && i + 1 < argc) cfg.social_norm = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--check-mate")      && i + 2 < argc) {
            cfg.check_mate_a = argv[++i];
            cfg.check_mate_b = argv[++i];
        }
        else if (!strcmp(argv[i], "--eco-world")       && i + 1 < argc) cfg.eco_world_path  = argv[++i];
        else if (!strcmp(argv[i], "--eco-init-roster") && i + 1 < argc) cfg.eco_init_roster = argv[++i];
        else if (!strcmp(argv[i], "--eco-mating-out")  && i + 1 < argc) cfg.eco_mating_out  = argv[++i];
        else if (!strcmp(argv[i], "--eco-seat-list")   && i + 1 < argc) cfg.eco_seat_list   = argv[++i];
        else if (!strcmp(argv[i], "--eco-era")         && i + 1 < argc) cfg.eco_era         = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--epoch-sec")       && i + 1 < argc) cfg.epoch_sec       = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--day-sec")         && i + 1 < argc) cfg.day_sec         = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--cavern-gen-ver")  && i + 1 < argc) cfg.cavern_gen_ver  = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--wish-manifest"))                    cfg.wish_manifest   = 1;
    }

    PrismVkCtx vk;
    if (!prism_vk_init(&vk, cfg.no_ring0)) return 1;

    if (cfg.check_mate_a && cfg.check_mate_b) {
        int ok = prism_mate_check_headers(cfg.check_mate_a, cfg.check_mate_b);
        prism_vk_destroy(&vk);
        return ok ? 0 : 1;
    }

    if (cfg.render_brain) {
        char png_path[512];
        if (cfg.render_prefix && cfg.render_prefix[0]) {
            snprintf(png_path, sizeof(png_path), "%s.png", cfg.render_prefix);
        } else {
            snprintf(png_path, sizeof(png_path), "brain_turntable.png");
        }
        int ok = prism_render_brain_turntable(cfg.render_brain, png_path, cfg.render_video);
        prism_vk_destroy(&vk);
        return ok ? 0 : 1;
    }

    if (cfg.upgrade_in && cfg.upgrade_out) {
        int ok = prism_subcortex_upgrade_pnv(cfg.upgrade_in, cfg.upgrade_out, cfg.seed);
        prism_vk_destroy(&vk);
        return ok ? 0 : 1;
    }
    if (cfg.test_chunk_path) {
        int ok = prism_subcortex_test_chunk_skip(cfg.test_chunk_path);
        prism_vk_destroy(&vk);
        return ok ? 0 : 1;
    }
    if (cfg.bench_subcortex_path) {
        int ok = prism_subcortex_bench(&vk, cfg.bench_subcortex_path);
        prism_vk_destroy(&vk);
        return ok ? 0 : 1;
    }

    if (breed_a && breed_b) {
        const char *out_pnv = cfg.save_brain ? cfg.save_brain : "brains/child_gen0.pnv";
        int ok = prism_seed_breed(breed_a, breed_b, out_pnv, cfg.seed, cfg.verify, &vk);
        prism_vk_destroy(&vk);
        return ok ? 0 : 1;
    }

    const PrismCartridge *cart = NULL;
    if (strcmp(cart_name, "maze3d") == 0)     cart = &PRISM_CARTRIDGE_MAZE3D;
    if (strcmp(cart_name, "chase3d") == 0)    cart = &PRISM_CARTRIDGE_CHASE3D;
    if (strcmp(cart_name, "literacy3d") == 0)  cart = &PRISM_CARTRIDGE_LITERACY3D;
    if (strcmp(cart_name, "discovery3d") == 0) cart = &PRISM_CARTRIDGE_DISCOVERY3D;
    if (strcmp(cart_name, "loophole3d") == 0)  cart = &PRISM_CARTRIDGE_LOOPHOLE3D;
    if (strcmp(cart_name, "heist3d") == 0)     cart = &PRISM_CARTRIDGE_HEIST3D;
    if (strcmp(cart_name, "eco3d") == 0)       cart = &PRISM_CARTRIDGE_ECO3D;
    if (!cart) {
        fprintf(stderr, "[ERR] Unknown cartridge: %s\n", cart_name);
        prism_vk_destroy(&vk);
        return 1;
    }

    PrismNeuroCore nc;
    uint32_t lifetime_steps = 0u;
    int loaded = 0;
    if (!prism_neuro_init(&nc, &vk, vk.dslBus, cfg.max_clusters, cfg.seed,
                          cfg.load_brain, &lifetime_steps, &loaded)) {
        prism_vk_destroy(&vk);
        return 1;
    }
    prism_social_init(&nc.social, cfg.social_norm);
    if (set_sex >= 0) nc.bio_sex = (uint8_t)set_sex;
    if (meiosis_seed == 0u) meiosis_seed = cfg.seed;

    if (cfg.implant_seed) {
        if (!prism_gestation_implant(&nc, &vk, cfg.implant_seed, cfg.seed)) {
            prism_neuro_destroy(&nc, vk.dev);
            prism_vk_destroy(&vk);
            return 1;
        }
    }

    void *cart_ctx = NULL;
    if (!cart->init(&cart_ctx, &vk, cfg.world_stage, cfg.seed, cfg.eval_unseen)) {
        prism_neuro_destroy(&nc, vk.dev);
        prism_vk_destroy(&vk);
        return 1;
    }

    int rc = prism_engine_run(&vk, &nc, cart, cart_ctx, &cfg, lifetime_steps);
    if (rc == 0 && distill_out) {
        if (!prism_seed_distill(&nc, &vk, distill_out, distill_keep, vk.ctrl[0].context_phase & 3u,
                                distill_col, meiosis_seed, force_founder)) rc = 1;
    }
    if (rc == 0 && cfg.save_mother) {
        if (!prism_gestation_save_mother(&nc, &vk, cfg.save_mother, lifetime_steps, cfg.seed)) rc = 1;
    }
    if (rc == 0 && cfg.birth_child) {
        if (!prism_gestation_birth(&nc, &vk, cfg.birth_child, cfg.seed, cfg.verify)) rc = 1;
    }

    cart->destroy(cart_ctx, &vk);
    prism_neuro_destroy(&nc, vk.dev);
    prism_vk_destroy(&vk);
    return rc;
}
