mkdir -p logs/pictures
make clean && make all

снять 1080p 360° видео-облёт зажившего мозга для репо — просто докинь --turntable 36 к первой команде, а потом ffmpeg -y -framerate 18 -i logs/pictures/v11_surgery_s101_spin_%03d.png -c:v libx264 -pix_fmt yuv420p logs/pictures/brain_v11_orbit.mp4


# 1. Главный шоу-кейс Seed 101: Здоровый 8/8 -> 35% Focal Кратер -> Заживший 8/8 (3 честных 1080p PNG!)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 16384 --rec-steps 12288 --max 300 --seed 101 \
  --lesion-pct 35 --lesion-mode focal --quiet-csv --verify \
  --render-prefix logs/pictures/v11_surgery_s101 \
  | tee logs/run_v11_surgery_s101.txt

# 2. 6-сидовый стресс-тест на воспроизводимость регенерации 8-октантной памяти (без лишних PNG)
for S in 101 202 303 404 505 1337; do
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 16384 --rec-steps 12288 --max 300 --seed $S \
    --lesion-pct 35 --lesion-mode focal --quiet-csv --verify \
    | grep -E "PROBE|LESION|POST_LESION_PARITY3 SUMMARY|TOPOLOGY|VERIFY|V11 SUMMARY"
done | tee logs/run_v11_surgery_6seeds.txt
