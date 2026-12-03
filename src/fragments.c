static uint32_t seed_initial_brain(NeuroMetaCluster *pool, uint32_t seed) {
    memset(pool, 0, sizeof(NeuroMetaCluster) * GRID_N);
    for (uint32_t i = 0; i < GRID_N; ++i) {
        pool[i].axon_dst0 = 0xFFFFFFFFu;
        pool[i].axon_dst1 = 0xFFFFFFFFu;
        pool[i].seed_hash = (i + 1u) * 2654435761u ^ (seed * 0x9E3779B9u);
    }
    uint32_t active = 0;
    // 4 Input clusters on face X=4 (NO relays, NO axons!)
    for (uint32_t y = 6; y <= 9; ++y) {
        uint32_t id = flat_idx(4, y, 8);
        pool[id].flags_role = ROLE_INPUT;
        pool[id].energy = 1.0f;
        active++;
    }
    // 2 Output clusters on face X=9 (NO pre-wired axons: axon_dst0/1 = 0xFFFFFFFF!)
    for (uint32_t y = 7; y <= 8; ++y) {
        uint32_t id = flat_idx(9, y, 8);
        pool[id].flags_role = ROLE_OUTPUT;
        pool[id].energy = 1.0f;
        pool[id].w_lat_lo = 0x16EA16EAu;
        pool[id].w_lat_hi = 0xEA1616EAu;
        pool[id].w_local_packed = 0x00006969u;
        pool[id].active_mask = 0xFFu;
        pool[id].axon_dst0 = 0xFFFFFFFFu;
        pool[id].axon_dst1 = 0xFFFFFFFFu;
        active++;
    }
    // ZERO relays in X=5..8 -> 6/4096 active (99.85% empty O(0) void at step 0!)
    return active;
}



        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = (uint32_t)atoi(argv[++i]);





            float prog   = (float)step / (float)(total_steps > 1 ? total_steps - 1 : 1);
            float lr_now = (prog < 0.60f)
                ? (0.42f - 0.22f * (prog / 0.60f))
                : (0.20f - 0.15f * ((prog - 0.60f) / 0.40f));
            float g_thr  = (prog < 0.60f) ? 0.50f : 1.50f;
            float p_thr  = (prog < 0.60f) ? 0.18f : (0.18f + 0.16f * ((prog - 0.60f) / 0.40f));




        uint32_t layer_cnt[16] = {0}, axons_to_in = 0, axons_internal = 0;
        for (uint32_t i = 0; i < GRID_N; ++i) {
            if (isnan(out[i].act) || isinf(out[i].act) || isnan(out[i].energy)) cnt_bad++;
            if ((out[i].flags_role & 3u) != 0u) {
                cnt_act++;
                layer_cnt[i & 15u]++;
                uint32_t dsts[2] = { out[i].axon_dst0, out[i].axon_dst1 };
                for (int d = 0; d < 2; ++d) {
                    if (dsts[d] < GRID_N) {
                        cnt_axons++;
                        if ((dsts[d] & 15u) == 4u) axons_to_in++;
                        else axons_internal++;
                    }
                }
            }
        }
        printf("[TOPOLOGY] Layers X4..X9: [%u | %u, %u, %u, %u | %u] | Axons(to_in=%u, internal=%u)\n",
               layer_cnt[4], layer_cnt[5], layer_cnt[6], layer_cnt[7], layer_cnt[8], layer_cnt[9],
               axons_to_in, axons_internal);




