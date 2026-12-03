RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 10240 --rec-steps 6144 --max 320 --seed 101 \
  --lesion-pct 35 --lesion-mode focal --quiet-csv --verify \
  --render-prefix logs/pictures/v32_surgery3d_s101 \
  | tee logs/run_v32_surgery3d_s101.txt
