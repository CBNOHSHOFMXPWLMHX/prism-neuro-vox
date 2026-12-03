make clean && make all

# 1. Полный прогон Seed 101 + Before/After 1080p карты арены + 3D мозг + [TRAJ AUDIT]
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 8192 --max 300 --seed 101 --verify \
  --render-prefix logs/pictures/v21_embodied_s101 \
  | tee logs/run_v21_embodied_s101.csv

# 2. 4-сидовый аудит поведения (смотрим Goals, Collisions и диагнозы траекторий!)
for S in 101 202 303 404; do
  echo "=== SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 8192 --max 300 --seed $S --quiet-csv --verify \
    | grep -E "BASELINE_UNTRAINED|FINAL_EMBODIED|TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V20 SUMMARY"
done | tee logs/run_v21_embodied_4seeds.txt
