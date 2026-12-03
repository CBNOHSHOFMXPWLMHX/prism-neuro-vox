                float prog = (float)step / (float)(total_steps > 1 ? total_steps - 1 : 1);
            // Фаза 1 (0..55%): рост и разводка | Фаза 2 (55..100%): прунинг скелета и затухание LR
            float lr_now = 0.36f * (1.0f - 0.85f * prog);
            float g_thr  = (prog < 0.55f) ? 0.60f : 1.50f;
            float p_thr  = (prog < 0.55f) ? 0.24f : (0.24f + 0.28f * ((prog - 0.55f) / 0.45f));

            NeuroPush pc = {
                .in0 = in0, .in1 = in1, .target_out = tgt,
                .lr = lr_now, .growth_thresh = g_thr, .prune_thresh = p_thr,
                .step_idx = step, .max_clusters = max_clusters
            };

    
    
    
    Сразу перед if (verify) добавь честный Frozen-Weight 4/4 XOR Eval

    // --- HONEST FROZEN-WEIGHT 4-PATTERN XOR EVALUATION (lr = 0, ZERO weight updates) ---
    {
        const float inputs[4][2] = { {-1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f} };
        const float targets[4]   = { -0.8f, 0.8f, 0.8f, -0.8f };
        int correct = 0;
        double frozen_mae = 0.0;

        printf("[FROZEN EVAL] Weights & topology 100%% locked (Pass 1 only, 16 ticks/pattern):\n");
        for (int p = 0; p < 4; ++p) {
            NeuroPush fpc = {
                .in0 = inputs[p][0], .in1 = inputs[p][1], .target_out = targets[p],
                .lr = 0.0f, .growth_thresh = 2.0f, .prune_thresh = 0.0f,
                .step_idx = 0u, .max_clusters = max_clusters
            };
            VK_CHECK(vkResetCommandBuffer(cmd, 0));
            VK_CHECK(vkBeginCommandBuffer(cmd, &binfo));
            // 8 пар (16 тиков) ping-pong A->B->A: веса не меняются, PoolA получает финальное состояние
            for (int pair = 0; pair < 8; ++pair) {
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[0]);
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &dsets[0], 0, NULL);
                vkCmdPushConstants(cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &fpc);
                vkCmdDispatch(cmd, 4, 4, 4);
                vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);

                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &dsets[1], 0, NULL);
                vkCmdPushConstants(cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &fpc);
                vkCmdDispatch(cmd, 4, 4, 4);
                vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);
            }
            vkCmdCopyBuffer(cmd, bufA, bufStage, 1, &reg);
            VK_CHECK(vkEndCommandBuffer(cmd));
            VK_CHECK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
            VK_CHECK(vkQueueWaitIdle(queue));

            NeuroMetaCluster *snap = (NeuroMetaCluster *)pStage;
            float y0 = snap[flat_idx(11, 7, 8)].act;
            float y1 = snap[flat_idx(11, 8, 8)].act;
            float y  = 0.5f * (y0 + y1);
            int ok = ((y > 0.0f) == (targets[p] > 0.0f));
            if (ok) correct++;
            frozen_mae += fabs((double)targets[p] - (double)y);
            printf("  pat(%+.0f,%+.0f) -> out=%+.4f (y0=%+.4f, y1=%+.4f) | tgt=%+.1f | %s\n",
                   inputs[p][0], inputs[p][1], y, y0, y1, targets[p], ok ? "OK" : "MISS");
        }
        printf("[FROZEN SUMMARY] Accuracy=%d/4 | Frozen_MAE=%.4f\n", correct, frozen_mae * 0.25);
    }
