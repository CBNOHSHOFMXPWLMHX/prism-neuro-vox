agent_env.comp

    // 1. True FPV Angle-Mode Pitch: cmdPitch=0 -> мгновенный горизонт, +/-1 -> +/-52° (0 залипания в потолок!)
    // 2. Cruise Floor [0.20 .. 0.38]: убивает стоячий штопор Vol3D=5!
    float turnRate = 0.25 - 0.04 * cmdThr;
    float nyaw   = yaw + turnRate * cmdYaw;
    float npitch = 0.90 * cmdPitch;
    float nv     = 0.29 + 0.09 * cmdThr;


    float penDepth = max(0.50 - nsdf, 0.0); // Гладкий градиент ВНУТРИ коллизии -> SPSA мгновенно отталкивает от потолка/пола!
    float proxPen  = smoothstep(1.25, 0.50, nsdf);

    return (1.0 - 0.72 * painUrg) * (2.10 * progress + 2.05 * alignDelta + 0.30 * ncos)
         + (0.15 + 0.85 * painUrg) * (1.85 * clearDelta + 2.00 * loomRelief)
         - 0.55 * proxPen
         + 6.50 * hitGoal
         - 2.40 * crashed
         - 6.00 * penDepth
         - 0.14 * (cmdYaw * cmdYaw + cmdPitch * cmdPitch);



neuro_morpho.comp

        float wScale = (role == 3u) ? 14.0 : 10.0;



        } else if (!myelinated && (pc.phys_step & 15u) == 15u && age >= 32u) {
            if      (c.morph_x < 0.16) newBiasSh = clamp(biasSh + 4, -64, 24);
            else if (c.morph_x > 0.36) newBiasSh = clamp(biasSh - 4, -64, 24);
        }







main_deploy.c


        if      (goals >= 3 && cols <= 10 && z_span >= 3.5f) verdict = "3D_ACE_PILOT";
        else if (goals >= 2 && cols <= 14 && z_span >= 2.5f) verdict = "3D_SLALOM";
        else if (goals >= 1 && cols <= 15)                   verdict = "3D_NAVIGATOR";
        else if (z_span < 1.2f)                              verdict = "2D_FLAT_FLYER";
        else if (vol3d < 120.0f && turn_rad > 14.0f)         verdict = "SPIN_TRAP";
        else if (cols >= 18)                                 verdict = "WALL_GRINDER";
        else if (vol3d > 600.0f && cols <= 8)                verdict = "3D_EXPLORER";




И в заголовке main() поправь строку на [PRISM-NEURO-VOX v3.2 3D DYNAMIC FLIGHT], чтобы логи не путались




