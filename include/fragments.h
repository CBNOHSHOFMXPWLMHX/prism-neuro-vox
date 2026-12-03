    // 2 Output clusters on face X=9 (compact 4-layer cortical depth)
    for (uint32_t y = 7; y <= 8; ++y) {
        uint32_t id = flat_idx(9, y, 8);
        pool[id].flags_role = ROLE_OUTPUT;
        pool[id].energy = 1.0f;
        pool[id].w_lat_lo = 0x1AE61C18u;
        pool[id].w_lat_hi = 0xE61A18E4u;
        pool[id].w_local_packed = 0x00009565u;
        pool[id].active_mask = 0xFFu;
        pool[id].axon_dst0 = flat_idx(4, 8, 8); // Direct +1 tonic bias reference
        pool[id].axon_dst1 = flat_idx(6, y, 8); // Skip highway from hidden core
        active++;
    }
    // 16 initial Relay seeds bridging X=5..8 (всего 22 из 4096 = 99.46% O(0)!)
    for (uint32_t x = 5; x <= 8; ++x) {
        for (uint32_t y = 6; y <= 9; ++y) {
            uint32_t id = flat_idx(x, y, 8);
            pool[id].flags_role = ROLE_RELAY;
            pool[id].energy = 0.85f;
            pool[id].w_lat_lo = ((x + y) & 1) ? 0x1CE4E41Cu : 0xE41C1C18u;
            pool[id].w_lat_hi = 0x1AE61CE4u;
            pool[id].w_local_packed = ((x + y) & 1) ? 0x00009659u : 0x00006965u;
            pool[id].active_mask = 0xFFu;
            pool[id].axon_dst0 = flat_idx(4, 6 + ((x + y) & 3u), 8); // Сенсорный луч (in0/in1/bias)
            pool[id].axon_dst1 = flat_idx(4, 6 + ((x + y + 1u) & 3u), 8);
            active++;
        }
    }




            float prog   = (float)step / (float)(total_steps > 1 ? total_steps - 1 : 1);
            float lr_now = 0.40f * (1.0f - 0.80f * prog);
            float g_thr  = (prog < 0.55f) ? 0.55f : 1.50f;
            float p_thr  = (prog < 0.55f) ? 0.20f : (0.20f + 0.10f * ((prog - 0.55f) / 0.45f));






            float y0 = snap[flat_idx(9, 7, 8)].act;
            float y1 = snap[flat_idx(9, 8, 8)].act;
            float y  = 0.5f * (y0 + y1);
            int ok   = (fabsf(y) > 0.05f) && ((y > 0.0f) == (targets[p] > 0.0f));



