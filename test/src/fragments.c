            neuro_morpho.comp

            
            
            float corridorDensity = clamp(float(stats.active_count) / 320.0, 0.0, 1.0);
            float infoScore   = clamp(c.morph_y * 7.0, 0.0, 1.0);
            float avgStrength = (synCnt > 0u) ? (weightStrength / float(synCnt)) : 0.0;
            float axonTax = ((c.axon_dst0 < 4096u) ? 0.0010 : 0.0) + ((c.axon_dst1 < 4096u) ? 0.0014 : 0.0);

            NeuroMetaCluster dn = PoolIn[flatIdx(gp + ivec3(1, 0, 0))];
            uint dnRole = dn.flags_role & 3u;
            float trophicBonus = 0.0;
            if (infoScore > 0.15) {
                if (dnRole == 3u) trophicBonus = 0.016;
                else if (dnRole == 1u && dn.energy > 0.50) trophicBonus = 0.007;
            }

            float baseCost   = 0.0045 + 0.014 * corridorDensity + axonTax;
            float rewardGain = 0.046 * (0.70 * infoScore + 0.30 * avgStrength) * float(synCnt >= 1u) + trophicBonus;
            c.energy = clamp(c.energy + rewardGain - baseCost, 0.0, 1.0);

            // Гомеостатический пол 130 кластеров защищает кору от каскадного вымирания в Фазе 2!
            if (pc.prune_thresh > 0.0 && stats.active_count > 130u && age > 96u &&
                (c.energy < pc.prune_thresh || synCnt == 0u || c.morph_y < 0.006)) {
