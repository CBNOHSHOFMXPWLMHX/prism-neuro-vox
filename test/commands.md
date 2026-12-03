make clean && make all

# 1. Детальный прогон Seed 404 (лидер v0.7) — Focal 35% Stroke + XOR->XNOR Flip
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 6144 --rec-steps 3072 --flip-steps 4096 \
  --max 224 --seed 404 --lesion-pct 35 --lesion-mode focal --verify \
  | tee logs/run_v08_focal_404.csv

# 2. 6-сидовый стресс-тест на воспроизводимость Focal 35% Stroke + XNOR Flip
for S in 1337 101 202 303 404 505; do
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 6144 --rec-steps 3072 --flip-steps 4096 \
    --max 224 --seed $S --lesion-pct 35 --lesion-mode focal --quiet-csv --verify \
    | grep -E "LESION|PROBE|TOPOLOGY|VERIFY|V08 SUMMARY"
done | tee logs/run_v08_focal_6seeds.txt

# 3. Контрольное сравнение: Diffuse 35% Stroke (Seed 404 & 1337)
for S in 404 1337; do
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 6144 --rec-steps 3072 --flip-steps 4096 \
    --max 224 --seed $S --lesion-pct 35 --lesion-mode diffuse --quiet-csv --verify \
    | grep -E "LESION|PROBE|TOPOLOGY|VERIFY|V08 SUMMARY"
done | tee logs/run_v08_diffuse_check.txt
