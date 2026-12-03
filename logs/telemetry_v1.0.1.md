# PRISM-NEURO-VOX v1.0.1 1080p Render & Parity-3 Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 14:25 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 16384 --max 300 --seed 101 --quiet-csv --verify --render-png logs/brain_v101_parity3_seed101_1080p.png`
  2. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 16384 --max 300 --seed 303 --quiet-csv --verify --cam-yaw 28 --cam-pitch 24 --render-png logs/brain_v101_parity3_seed303_1080p.png`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`PHYSICAL_DEVICE_TYPE_DISCRETE_GPU`, `type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run | Post-Run |
|---|---|---|
| RAM `total` | 3338 MB | 3338 MB |
| RAM `used` | 1883 MB | 1930 MB |
| RAM `free` | 256 MB | 196 MB |
| RAM `available` | 1454 MB | 1407 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 44.0°C (`44000` m°C) | +48.0°C (`300 MHz` sclk / `300 MHz` mclk) |
| CPU `k10temp-pci-00c3` | — | +47.5°C |

## 3. Seed `101` Output & 1080p Render
```text
[PRISM-NEURO-VOX v0.9 PARITY-3] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=101 | max=300
[PROBE PARITY3] FIRST 8/8 HIT at step 13312 (1376.97 GPU ms) | Frozen_MAE=0.4642 | Active=225 | MYELINATED
[FINAL_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
  pat(-1,-1,-1) -> out=-0.1481 [-0.21 -0.40 +0.20 -0.17] | tgt=-0.8 | OK
  pat(+1,-1,-1) -> out=+0.2789 [+0.32 -0.00 +0.25 +0.54] | tgt=+0.8 | OK
  pat(-1,+1,-1) -> out=+0.5504 [+0.62 +0.70 +0.54 +0.35] | tgt=+0.8 | OK
  pat(+1,+1,-1) -> out=-0.5728 [-0.42 -0.95 -0.71 -0.21] | tgt=-0.8 | OK
  pat(-1,-1,+1) -> out=+0.2084 [+0.05 +0.27 +0.32 +0.20] | tgt=+0.8 | OK
  pat(+1,-1,+1) -> out=-0.3310 [-0.50 +0.19 -0.30 -0.72] | tgt=-0.8 | OK
  pat(-1,+1,+1) -> out=-0.3493 [-0.06 -0.53 -0.48 -0.32] | tgt=-0.8 | OK
  pat(+1,+1,+1) -> out=+0.2472 [+0.39 +0.18 +0.09 +0.32] | tgt=+0.8 | OK
[FINAL_PARITY3 SUMMARY] Accuracy=8/8 | Frozen_MAE=0.4642
[TOPOLOGY] Layers X4..X9: [6 | 41, 56, 67, 51 | 4] | Axons(to_in=165, internal=230) | RelayBias(0:86, +0.85:0, -0.85:107, Octant-1.85:22)
[VERIFY] Active=225 (stats=225) | LongAxons=395 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=101 | Final=8/8(MAE=0.4642) | BestProbe=8/8(0.4642) | First8/8=@13312 st(1377.0 ms) | Active=225 | GPU=1689.4 ms
[RENDER 1080P] SAVED -> logs/brain_v101_parity3_seed101_1080p.png (1920x1080, yaw=-26.0, pitch=22.0) | GPU=10.01 ms | Active=225
```

## 4. Seed `303` Output & 1080p Render
```text
[PRISM-NEURO-VOX v0.9 PARITY-3] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=303 | max=300
[PROBE PARITY3] FIRST 8/8 HIT at step 6144 (639.70 GPU ms) | Frozen_MAE=0.5882 | Active=300 | MYELINATED
[FINAL_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
  pat(-1,-1,-1) -> out=-0.1174 [-0.21 -0.03 -0.62 +0.39] | tgt=-0.8 | OK
  pat(+1,-1,-1) -> out=+0.1549 [-0.10 +0.48 -0.23 +0.47] | tgt=+0.8 | OK
  pat(-1,+1,-1) -> out=+0.3925 [+0.40 +0.45 +0.38 +0.34] | tgt=+0.8 | OK
  pat(+1,+1,-1) -> out=-0.2577 [+0.12 -0.64 -0.15 -0.36] | tgt=-0.8 | OK
  pat(-1,-1,+1) -> out=+0.0978 [+0.43 -0.31 +0.18 +0.09] | tgt=+0.8 | OK
  pat(+1,-1,+1) -> out=-0.2623 [-0.05 -0.41 -0.13 -0.46] | tgt=-0.8 | OK
  pat(-1,+1,+1) -> out=-0.2952 [-0.11 -0.68 -0.07 -0.32] | tgt=-0.8 | OK
  pat(+1,+1,+1) -> out=+0.1170 [-0.02 +0.34 +0.01 +0.14] | tgt=+0.8 | OK
[FINAL_PARITY3 SUMMARY] Accuracy=8/8 | Frozen_MAE=0.5882
[TOPOLOGY] Layers X4..X9: [6 | 65, 74, 79, 72 | 4] | Axons(to_in=169, internal=298) | RelayBias(0:102, +0.85:2, -0.85:128, Octant-1.85:58)
[VERIFY] Active=300 (stats=300) | LongAxons=467 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=303 | Final=8/8(MAE=0.5882) | BestProbe=8/8(0.5882) | First8/8=@6144 st(639.7 ms) | Active=300 | GPU=1690.7 ms
[RENDER 1080P] SAVED -> logs/brain_v101_parity3_seed303_1080p.png (1920x1080, yaw=28.0, pitch=24.0) | GPU=10.41 ms | Active=300
```

## 5. PNG Verification (`logs/pictures/`)
```text
logs/pictures/brain_v101_parity3_seed101_1080p.png: PNG image data, 1920 x 1080, 8-bit/color RGB, non-interlaced
logs/pictures/brain_v101_parity3_seed303_1080p.png: PNG image data, 1920 x 1080, 8-bit/color RGB, non-interlaced
logs/pictures/brain_v10_parity3_seed101_1080p.png:  PNG image data, 1920 x 1080, 8-bit/color RGB, non-interlaced
logs/pictures/brain_v10_parity3_seed303_1080p.png:  PNG image data, 1920 x 1080, 8-bit/color RGB, non-interlaced
```
