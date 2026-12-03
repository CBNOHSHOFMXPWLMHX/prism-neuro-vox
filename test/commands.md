make clean && make all

# 1. Hero 3D Flight Seed 202 (проверяем, исчез ли SPIN_TRAP и пошли ли 3D-маяки!)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 10240 --max 320 --seed 202 --verify \
  --render-prefix logs/pictures/v32_flight3d_s202 \
  | tee logs/run_v32_flight3d_s202.csv

# 2. 4-сидовый 6-DoF стресс-тест
for S in 101 202 303 404; do
  echo "=== SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 10240 --max 320 --seed $S --quiet-csv --verify \
    | grep -E "BASELINE_3D|TRAINED_3D|3D TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V30 SUMMARY"
done | tee logs/run_v32_flight3d_4seeds.txt
