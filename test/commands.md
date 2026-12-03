make clean && make all
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 16384 --max 300 --seed 101 --quiet-csv --verify \
  --render-png logs/brain_v101_parity3_seed101_1080p.png

RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 16384 --max 300 --seed 303 --quiet-csv --verify \
  --cam-yaw 28 --cam-pitch 24 --render-png logs/brain_v101_parity3_seed303_1080p.png
