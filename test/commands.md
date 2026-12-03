make clean && make all

# 1. Основной Blind-Seed прогон (6144 шага с 6 стартовых кластеров и 0 аксонов)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 6144 --max 360 --seed 1337 --verify \
  | tee logs/run_v06_blind_1337.csv

# 2. Мульти-сидовый стресс-тест на воспроизводимость (5 разных сидов)
for S in 101 202 303 404 505; do
  echo "=== BLIND SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 6144 --max 360 --seed $S --verify \
    | grep -E "FROZEN|TOPOLOGY|VERIFY"
done | tee logs/run_v06_blind_5seeds.txt
