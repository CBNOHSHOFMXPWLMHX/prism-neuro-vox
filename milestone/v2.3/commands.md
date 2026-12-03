mkdir -p logs/pictures
make clean && make all

# 1. Главный шоу-кейс Seed 202: Apex-Braking Slalom -> 35% Focal Stroke -> Live Regeneration (6 честных 1080p PNG!)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 8192 --rec-steps 4096 --max 300 --seed 202 \
  --lesion-pct 35 --lesion-mode focal --verify \
  --render-prefix logs/pictures/v23_surgery_s202 \
  | tee logs/run_v23_surgery_s202.csv

# 2. 4-сидовый стресс-тест на воспроизводимость Apex-Braking + Mid-Flight Regeneration
for S in 101 202 303 404; do
  echo "=== SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 8192 --rec-steps 4096 --max 300 --seed $S \
    --lesion-pct 35 --lesion-mode focal --quiet-csv --verify \
    | grep -E "BASELINE_UNTRAINED|STAGE1_HEALTHY|POST_STROKE|STAGE2_HEALED|LESION|TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V23 SUMMARY"
done | tee logs/run_v23_surgery_4seeds.txt
