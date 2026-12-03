    neuro_step_lds.

    
    // --- 4x3 СЕНСОРНАЯ КОРА X=4 (y∈[5..8], z∈[6..8]) -> 12 3D + 360° ФЛАНГОВЫХ КАНАЛОВ ---
    if (role == 2u) {
        uint ch = uint(gp.y - 5) + uint(gp.z - 6) * 4u;
        float stim = (ch < 12u) ? ag.cur_sens[ch] : 0.0;
