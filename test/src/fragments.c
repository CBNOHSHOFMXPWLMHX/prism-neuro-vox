agent_env.comp


vec4 dynAsteroid(int idx, float t) {
    if (idx == 0) return vec4(4.4 * cos(t * 0.65),        4.4 * sin(t * 0.65),        3.0 * sin(t * 1.15), 1.30);
    if (idx == 1) return vec4(6.2 * cos(-t * 0.48 + 2.1), 6.2 * sin(-t * 0.48 + 2.1), 3.4 * cos(t * 0.85), 1.25);
    if (idx == 2) return vec4(6.0 * sin(t * 0.55 + 0.7),  2.8 * cos(t * 0.42),       -3.3 * sin(t * 0.78), 1.20);
    return               vec4(2.8 * cos(t * 0.44 + 1.3),  6.0 * sin(t * 0.52 + 1.9),  3.4 * cos(t * 0.95), 1.20);
}


    float dStat = min(min(10.0 - abs(p.x), 10.0 - abs(p.y)), 5.5 - abs(p.z));


    // Horizon-Mode Pitch: cmdPitch=0 -> плавный горизонт, >0 -> набор, <0 -> пикирование (0 залипания в потолок!)
    float npitch = clamp(0.70 * pitch + 0.35 * cmdPitch, -0.95, 0.95);










neuro_step_lds.comp


            float dfa = 0.24 * (yA + yB) + 0.24 * (pA + pB) + 0.08 * (tA + tB);



neuro_morpho.comp

            if (pc.prune_thresh > 0.0 && stats.active_count > 215u && age > 96u &&
                (c.energy < pc.prune_thresh || synCnt == 0u || c.morph_y < 0.006)) {







main_deploy.c


    if (killed > 0u) {
        printf(" | Stroke-%u(G=%u,C=%u) -> Healed(G=%u,C=%u,Refill=%u/%u,RecGPU=%.1f ms)",
               killed, ev_stroke.goals, ev_stroke.collisions,
               ev_healed.goals, ev_healed.collisions, refilled, killed, ms_s2);
    }









