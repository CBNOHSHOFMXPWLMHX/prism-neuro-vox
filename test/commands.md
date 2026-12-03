
make clean && make all

# 1. Seed 101: 3D Brain + BEFORE Arena + AFTER Arena + [TRAJ AUDIT]
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 8192 --max 300 --seed 101 --verify \
  --render-prefix logs/pictures/v22_embodied_s101 \
  | tee logs/run_v22_embodied_s101.csv

# 2. 4-сидовый стресс-тест с разбором стиля вождения (SLALOM_NAV vs SPIN_TRAP)
for S in 101 202 303 404; do
  echo "=== SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 8192 --max 300 --seed $S --quiet-csv --verify \
    | grep -E "BASELINE_UNTRAINED|FINAL_EMBODIED|TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V20 SUMMARY"
done | tee logs/run_v22_embodied_4seeds.txt
