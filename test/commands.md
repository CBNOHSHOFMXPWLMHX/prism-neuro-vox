make clean && make all

# 1. Рендер нашего чемпиона seed 101 (8/8, MAE=0.4059, ~236 кластеров, 417 аксонов)
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 16384 --max 300 --seed 101 --quiet-csv --verify \
  --render-png logs/brain_v10_parity3_seed101_1080p.png

# 2. Рендер плотного мозга seed 303 (52 Octant-1.85 детектора, 463 аксона) + вид с другого ракурса
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 16384 --max 300 --seed 303 --quiet-csv --verify \
  --cam-yaw 28 --cam-pitch 26 --render-png logs/brain_v10_parity3_seed303_1080p.png

# Проверка честности PNG-файлов
file logs/brain_v10_parity3_*_1080p.png
ls -lh logs/brain_v10_parity3_*_1080p.png
