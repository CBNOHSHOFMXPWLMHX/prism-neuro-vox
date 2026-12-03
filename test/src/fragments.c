        shaders/neuro_morpho.comp

        // Порог учится ТОЛЬКО у выходов (role == 3u); у релеев клеточный тип (Octant-1.85 / -0.85 / 0) заморожен!
        int  newBiasSh = (role == 3u && doLearn)
            ? updateShadowStoch(biasSh, 1.0, effErr, effLr * 0.65, wScale, hash32(rnd + 777u))
            : biasSh;
        uint newBiasTq = (role == 3u) ? quantizeBias4(newBiasSh, biasTq) : biasTq;



src/main_deploy.c

    int consolidated = 0;


            float lr_now, g_thr;
            if (consolidated) {
                // Early-Consolidation Lock: 0 роста, 0 прунинга, мягкая полировка выходов
                lr_now = 0.08f;
                g_thr  = 1.50f;
            } else {
                lr_now = (prog < 0.65f)
                    ? (0.44f - 0.22f * (prog / 0.65f))
                    : (0.22f - 0.17f * ((prog - 0.65f) / 0.35f));
                g_thr = (prog < 0.65f) ? 0.48f : 1.50f;
            }





        if (!consolidated && done_prog >= 0.65f) {
            if (avg_err < best_p2_err) best_p2_err = avg_err;
            float target_p = 0.16f + 0.12f * ((done_prog - 0.65f) / 0.35f);
            if (avg_err > best_p2_err + 0.07) {
                cur_p_thr = fmaxf(0.14f, cur_p_thr - 0.015f);
                brake_hits++;
            } else if (cur_p_thr < target_p) {
                cur_p_thr = fminf(target_p, cur_p_thr + 0.008f);
            }
        }






make clean && make all

for S in 101 202 303 404 505 1337; do
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 16384 --max 300 --seed $S --quiet-csv --verify \
    | grep -E "PROBE PARITY3|FINAL_PARITY3 SUMMARY|TOPOLOGY|VERIFY|V09 SUMMARY"
done | tee logs/run_v091_parity3_6seeds.txt

