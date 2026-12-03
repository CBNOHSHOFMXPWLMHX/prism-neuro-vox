mkdir -p logs/pictures
make clean && make all

# 1. Hero Cinema Run (Seed 101): 360° Radar + 256-frame Live 1080p Split-Screen MP4 + 2 Split Keyframes!
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 10240 --max 320 --seed 101 --quiet-csv --verify \
  --render-prefix logs/pictures/v33_cinema_s101 \
  --video-frames 256 --video-mp4 logs/pictures/prism_v33_live_split_s101_1080p.mp4 \
  | tee logs/run_v33_cinema_s101.txt

# 2. 4-сидовый аудит 360° Wing-Flank Radar (проверяем, как просели DynAst по всем 4 сидам!)
for S in 101 202 303 404; do
  echo "=== SEED $S ==="
  RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
    ./build/prism-neuro-vox --steps 10240 --max 320 --seed $S --quiet-csv --verify \
    | grep -E "BASELINE_3D|TRAINED_3D|3D TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V33 SUMMARY"
done | tee logs/run_v33_radar360_4seeds.txt

ls -lh logs/pictures/prism_v33_live_split_s101_1080p.mp4 logs/pictures/v33_cinema_s101_split_*.png
