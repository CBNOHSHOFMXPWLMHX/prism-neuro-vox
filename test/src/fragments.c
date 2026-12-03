    shaders/neuro_step_lds.comp

    // Непрерывный гомеостатический порог покоя из flags_role[15:8] (int8 -> [-3.0 .. +3.0])
    // Все 8 синаптических весов остаются 100% Zero-Multiply тернарными {-1, 0, +1}!
    int   biasSh  = bitfieldExtract(int(c.flags_role), 8, 8);
    float biasVal = float(biasSh) * 0.025;

    float sum = biasVal;
    sum += ternaryAdd(c.w_local_packed, 0, a0);
    sum += ternaryAdd(c.w_local_packed, 1, a1);
    sum += ternaryAdd(c.w_local_packed, 2, a2);
    sum += ternaryAdd(c.w_local_packed, 3, a3);
    sum += ternaryAdd(c.w_local_packed, 4, a4);
    sum += ternaryAdd(c.w_local_packed, 5, a5);
    sum += ternaryAdd(c.w_local_packed, 6, ax0);
    sum += ternaryAdd(c.w_local_packed, 7, ax1);

    float rawAct = (role == 3u) ? tanh(sum * 0.85) : tanh(max(0.0, sum) * 0.90);



shaders/neuro_morpho.comp
        bool myelinated = (pc.growth_thresh > 2.0);
        float effLr = (role == 3u) ? pc.lr : (myelinated ? 0.0 : ((pc.growth_thresh > 1.0) ? (pc.lr * 0.22) : (pc.lr * 0.65)));




        // Выходы учат bias по ошибке; релеи самонастраивают порог покоя (Intrinsic Plasticity)
        // в разреженную нелинейную зону 1..2 из 8 октантов (morph_x ∈ [0.08, 0.22])!
        int newBiasSh = biasSh;
        if (role == 3u) {
            if (doLearn) newBiasSh = updateShadowStoch(biasSh, 1.0, effErr, effLr * 0.65, wScale, hash32(rnd + 777u));
        } else if (!myelinated && (pc.step_idx & 127u) == 127u && age >= 128u) {
            if      (c.morph_x < 0.08) newBiasSh = clamp(biasSh + 5, -115, 35);  // Спит -> будим!
            else if (c.morph_x > 0.22) newBiasSh = clamp(biasSh - 5, -115, 35);  // Линейный -> затачиваем в октант!
        }
        // Тег в битах [3:2] для телеметрии [TOPOLOGY]: 3 = глубокий октант (< -1.3), 2 = средний, 1 = +, 0 = ~0
        uint newBiasTq = (newBiasSh <= -52) ? 3u : ((newBiasSh <= -16) ? 2u : ((newBiasSh >= 16) ? 1u : 0u));



            float infoScore = clamp(c.morph_y * 5.5, 0.0, 1.0);


            // При prune_thresh <= 0.0 (миелинизация) топология заморожена на 100% — 0 смертей!
            if (pc.prune_thresh > 0.0 && age > 256u && (c.energy < pc.prune_thresh || synCnt == 0u || c.morph_y < 0.012)) {



src/main_deploy.c


            float lr_now, g_thr;
            if (consolidated == 2) {
                // Полная миелинизация (8/8 + MAE <= 0.35): абсолютная заморозка
                lr_now = 0.0f;
                g_thr  = 2.50f;
            } else if (consolidated == 1) {
                // 8/8 поймано: топология и релеи заморожены (g_thr=2.5, p_thr=0), мягко полируем только выходы
                lr_now = 0.05f;
                g_thr  = 2.50f;
            } else {
                lr_now = (prog < 0.65f)
                    ? (0.44f - 0.22f * (prog / 0.65f))
                    : (0.22f - 0.17f * ((prog - 0.65f) / 0.35f));
                g_thr = (prog < 0.65f) ? 0.48f : 1.50f;
            }





            if (pr.correct == 8) {
                if (first_8of8_step < 0) {
                    first_8of8_step = (int)done;
                    first_8of8_ms   = total_gpu_ms;
                    printf("[PROBE PARITY3] FIRST 8/8 HIT at step %u (%.2f GPU ms) | Frozen_MAE=%.4f | Active=%u | MYELINATED\n",
                           done, total_gpu_ms, pr.mae, st->active_count);
                }
                cur_p_thr    = 0.0f;
                consolidated = (pr.mae <= 0.35) ? 2 : 1;
            }








