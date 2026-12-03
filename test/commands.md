make clean && make all

# 1. Детальный Blind-Seed прогон 3-Bit Parity (10 -> 300 -> pruned, 16384 шага)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 16384 --max 300 --seed 1337 --verify \
  | tee logs/run_v09_parity3_1337.csv

# 2. 6-сидовый стресс-тест на воспроизводимость 8/8 Frozen Eval
for S in 101 202 303 404 505 1337; do
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 16384 --max 300 --seed $S --quiet-csv --verify \
    | grep -E "PROBE PARITY3|FINAL_PARITY3 SUMMARY|TOPOLOGY|VERIFY|V09 SUMMARY"
done | tee logs/run_v09_parity3_6seeds.txt
