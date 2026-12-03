RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 8192 --max 300 --seed 202 --quiet-csv --verify \
  --render-prefix logs/pictures/v22_embodied_s202
