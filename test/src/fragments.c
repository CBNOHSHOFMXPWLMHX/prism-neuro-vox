        shaders/neuro_render_lds.comp
        if (role == 2u) {
            baseCol = vec3(0.00, 0.96, 1.00); // Sensory Input (X=4): Electric Cyan
            wRad    = 0.28;
            glow    = 0.90;
        } else if (role == 3u) {
            baseCol = vec3(0.05, 1.00, 0.56); // Motor Output (X=9): Radiant Emerald
            wRad    = 0.31;
            glow    = 1.00;
        } else {
            float infoBoost = clamp(c.morph_y * 4.5, 0.25, 1.0);
            if (biasTq == 3u) {
                baseCol = vec3(1.00, 0.10, 0.55); // Octant-1.85 3D Detector: Deep Neon Magenta
                wRad    = 0.23;
                glow    = 0.85 * infoBoost;
            } else if (biasTq == 2u) {
                baseCol = vec3(1.00, 0.56, 0.08); // Mid -0.85 Detector: Deep Amber
                wRad    = 0.17;
                glow    = 0.35 * infoBoost;
            } else if (biasTq == 1u) {
                baseCol = vec3(0.66, 0.28, 1.00); // Positive +0.85: Violet
                wRad    = 0.16;
                glow    = 0.30 * infoBoost;
            } else {
                baseCol = vec3(0.20, 0.52, 1.00); // Neutral ~0 Relay: Cobalt Blue
                wRad    = 0.14;
                glow    = 0.22 * infoBoost;
            }
        }





                    if (tq != 0u) {
                        if (isToIn) {
                            styleCode = (tq == 1u) ? 1.0 : 2.0;
                            alpha = 0.52;
                        } else {
                            styleCode = (tq == 1u) ? 3.0 : 4.0;
                            alpha = (role == 3u) ? 0.85 : 0.48;
                        }
                    }






        if (b < 0.0 && cg.w > 0.55) {
            float d2 = dot(oc, oc) - b * b;
            float rGlow = nr.w * 1.65;
            float gTerm = exp(-d2 / (rGlow * rGlow * 0.38));
            haloAccum += cg.rgb * (0.075 * cg.w * gTerm);
        }







    // Мягкий компрессор и на аксоны, и на ореолы -> 0 выгорания в белый!
    col += axonAccum / (vec3(1.0) + axonAccum * 0.45);
    col += haloAccum / (vec3(1.0) + haloAccum * 1.25);





src/main_deploy.c
В main(): меняем дефолт float cam_dist = 18.5f; (вместо 14.2f).
Bullet В блоке if (pr.correct == 8): ставим сразу жёсткий миелиновый замок consolidated = 2




