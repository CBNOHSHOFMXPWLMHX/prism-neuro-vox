mkdir -p logs/pictures
make clean && make all

# 1. Полный Embodied Closed-Loop прогон Seed 101 + Dual 1080p PNG (3D Brain + SDF Arena Map!)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 8192 --max 300 --seed 101 --verify \
  --render-prefix logs/pictures/v20_embodied_s101 \
  | tee logs/run_v20_embodied_s101.csv

# 2. 4-сидовый мульти-тест (честная проверка Before -> After на разных слепых сидах)
for S in 101 202 303 404; do
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 8192 --max 300 --seed $S --quiet-csv --verify \
    | grep -E "BASELINE_UNTRAINED|FINAL_EMBODIED|TOPOLOGY|VERIFY|V20 SUMMARY"
done | tee logs/run_v20_embodied_4seeds.txt
