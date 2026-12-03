    // 2 Output clusters on face X=9 (dendritic tree reads 6 X=8/X=7 points + 2 skip axons)
    for (uint32_t y = 7; y <= 8; ++y) {
        uint32_t id = flat_idx(9, y, 8);
        pool[id].flags_role = ROLE_OUTPUT;
        pool[id].energy = 1.0f;
        pool[id].w_lat_lo = 0x18E818E8u;
        pool[id].w_lat_hi = 0xE81818E8u;
        pool[id].w_local_packed = 0x00006969u;
        pool[id].active_mask = 0xFFu;
        pool[id].axon_dst0 = flat_idx(6, y - 1u, 8);
        pool[id].axon_dst1 = flat_idx(6, y + 1u, 8);
        active++;
    }
    // 16 initial Relay seeds bridging X=5..8 with all 4 (in0, in1) sign quadrants
    for (uint32_t x = 5; x <= 8; ++x) {
        for (uint32_t y = 6; y <= 9; ++y) {
            uint32_t id = flat_idx(x, y, 8);
            uint32_t q = (y - 6u) & 3u; // 0:++, 1:+-, 2:-+, 3:--
            uint32_t b6 = (q & 1u) ? 0xEAu : 0x16u; // -22 or +22 for axon0 (in0)
            uint32_t b7 = (q & 2u) ? 0xEAu : 0x16u; // -22 or +22 for axon1 (in1)
            uint32_t t6 = (q & 1u) ? 2u : 1u;
            uint32_t t7 = (q & 2u) ? 2u : 1u;

            pool[id].flags_role = ROLE_RELAY;
            pool[id].energy = 0.85f;
            pool[id].w_lat_lo = ((x + y) & 1) ? 0x18E8E818u : 0xE81818E8u;
            pool[id].w_lat_hi = 0x0000E818u | (b6 << 16u) | (b7 << 24u);
            pool[id].w_local_packed = 0x00000659u | (t6 << 12u) | (t7 << 14u);
            pool[id].active_mask = 0xFFu;
            pool[id].axon_dst0 = flat_idx(4, 6, 8); // in0
            pool[id].axon_dst1 = flat_idx(4, 7, 8); // in1
            active++;
        }
    }
