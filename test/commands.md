RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 10240 --max 320 --seed 303 --quiet-csv --verify \
  --render-prefix logs/pictures/v33_cinema_s303 \
  --video-frames 256 --video-mp4 logs/pictures/prism_v33_live_split_s303_1080p.mp4 \
  | tee logs/run_v33_cinema_s303.txt
