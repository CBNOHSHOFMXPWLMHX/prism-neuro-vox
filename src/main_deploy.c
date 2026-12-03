    const uint32_t BATCH = 64; // Ровно 1 полная эпоха XOR (4 паттерна x 16 тиков)
    VkMemoryBarrier compBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };
    VkMemoryBarrier fillBar = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT };

    for (uint32_t base = 0; base < total_steps; base += BATCH) {
        uint32_t run = (base + BATCH <= total_steps) ? BATCH : (total_steps - base);
        VK_CHECK(vkResetCommandBuffer(cmd, 0));
        VK_CHECK(vkBeginCommandBuffer(cmd, &binfo));
        vkCmdResetQueryPool(cmd, qpool, 0, 2);

        // Сброс err_accum_q16 & err_samples РАЗ на всю 4-паттерновую эпоху (64 тика)
        vkCmdFillBuffer(cmd, bufStats, 16, 16, 0);
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, qpool, 0);

        for (uint32_t k = 0; k < run; ++k) {
            uint32_t step = base + k;
            uint32_t pat = (step / 16u) & 3u;
            float in0 = (pat & 1u) ? 1.0f : -1.0f;
            float in1 = (pat & 2u) ? 1.0f : -1.0f;
            float tgt = (in0 * in1 > 0.0f) ? -0.8f : 0.8f;

            NeuroPush pc = {
                .in0 = in0, .in1 = in1, .target_out = tgt,
                .lr = 0.45f, .growth_thresh = 0.58f, .prune_thresh = 0.20f,
                .step_idx = step, .max_clusters = max_clusters
            };

            // На последнем тике эпохи обнуляем только мгновенные счётчики synapses & ballot_skipped
            if (k == run - 1u) {
                vkCmdFillBuffer(cmd, bufStats, 24, 8, 0);
                vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &fillBar, 0, NULL, 0, NULL);
            }

            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[0]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &dsets[0], 0, NULL);
            vkCmdPushConstants(cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &pc);
            vkCmdDispatch(cmd, 4, 4, 4);
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);

            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[1]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &dsets[1], 0, NULL);
            vkCmdPushConstants(cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(NeuroPush), &pc);
            vkCmdDispatch(cmd, 4, 4, 4);
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &compBar, 0, NULL, 0, NULL);
        }
