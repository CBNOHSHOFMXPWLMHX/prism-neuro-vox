make clean && make all

# 1. Основной Blind-Seed прогон (0 релеев, 0 аксонов на старте)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 6144 --max 224 --seed 1337 --verify \
  | tee logs/run_v07_blind_1337.csv

# 2. Мульти-сидовый стресс-тест (5 разных сидов)
for S in 101 202 303 404 505; do
  echo "=== BLIND SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 6144 --max 224 --seed $S --verify \
    | grep -E "FROZEN|TOPOLOGY|VERIFY"
done | tee logs/run_v07_blind_5seeds.txt
