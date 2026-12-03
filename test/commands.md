make clean && make all

# 1. Seed 202: Before vs After 1080p Triple-Panel 3D Flight (проверяем нырки вниз и захват маяков!)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 10240 --max 320 --seed 202 --verify \
  --render-prefix logs/pictures/v31_flight3d_s202 \
  | tee logs/run_v31_flight3d_s202.csv

# 2. 4-сидовый 6-DoF аудит
for S in 101 202 303 404; do
  echo "=== SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 10240 --max 320 --seed $S --quiet-csv --verify \
    | grep -E "BASELINE_3D|TRAINED_3D|3D TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V30 SUMMARY"
done | tee logs/run_v31_flight3d_4seeds.txt
