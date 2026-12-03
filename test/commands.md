mkdir -p logs/pictures
make clean && make all

# 1. Hero 3D Flight Seed 202: Before vs After (1920x1080 Triple-Panel 3D Flight Map + 1080p 3D Brain!)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 10240 --max 320 --seed 202 --verify \
  --render-prefix logs/pictures/v30_flight3d_s202 \
  | tee logs/run_v30_flight3d_s202.csv

# 2. 4-сидовый 3D-аудит (проверяем Goals, Static vs Dynamic Asteroid Hits и ZSpan!)
for S in 101 202 303 404; do
  echo "=== SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 10240 --max 320 --seed $S --quiet-csv --verify \
    | grep -E "BASELINE_3D|TRAINED_3D|3D TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V30 SUMMARY"
done | tee logs/run_v30_flight3d_4seeds.txt
