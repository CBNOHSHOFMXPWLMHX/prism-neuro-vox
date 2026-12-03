make clean && make all

for S in 101 202 303 404 505 1337; do
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 16384 --max 300 --seed $S --quiet-csv --verify \
    | grep -E "PROBE PARITY3|FINAL_PARITY3 SUMMARY|TOPOLOGY|VERIFY|V09 SUMMARY"
done | tee logs/run_v091_parity3_6seeds.txt
