# PRISM-NEURO-VOX v1.0 1080p Render & Parity-3 Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 14:08 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 16384 --max 300 --seed 101 --quiet-csv --verify --render-png logs/brain_v10_parity3_seed101_1080p.png`
  2. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 16384 --max 300 --seed 303 --quiet-csv --verify --cam-yaw 28 --cam-pitch 26 --render-png logs/brain_v10_parity3_seed303_1080p.png`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`PHYSICAL_DEVICE_TYPE_DISCRETE_GPU`, `type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/prism-neuro-vox`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run | Post-Run |
|---|---|---|
| RAM `total` | 3338 MB | 3338 MB |
| RAM `used` | 1895 MB | 1934 MB |
| RAM `free` | 255 MB | 197 MB |
| RAM `available` | 1443 MB | 1403 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 44.0°C (`44000` m°C) | +49.0°C (`600 MHz` sclk / `300 MHz` mclk) |
| CPU `k10temp-pci-00c3` | — | +46.2°C |

## 3. Seed `101` Output & 1080p Render
```text
[PRISM-NEURO-VOX v0.9 PARITY-3] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=101 | max=300
[PROBE PARITY3] FIRST 8/8 HIT at step 10240 (1060.51 GPU ms) | Frozen_MAE=0.4621 | Active=300 | MYELINATED
[FINAL_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
  pat(-1,-1,-1) -> out=-0.3480 [-0.88 -0.45 -0.13 +0.06] | tgt=-0.8 | OK
  pat(+1,-1,-1) -> out=+0.4019 [+0.52 +0.39 +0.24 +0.46] | tgt=+0.8 | OK
  pat(-1,+1,-1) -> out=+0.3322 [+0.45 +0.31 +0.15 +0.43] | tgt=+0.8 | OK
  pat(+1,+1,-1) -> out=-0.4461 [-0.41 -0.17 -0.85 -0.35] | tgt=-0.8 | OK
  pat(-1,-1,+1) -> out=+0.1899 [+0.46 -0.04 +0.08 +0.26] | tgt=+0.8 | OK
  pat(+1,-1,+1) -> out=-0.2514 [-0.17 -0.59 -0.35 +0.11] | tgt=-0.8 | OK
  pat(-1,+1,+1) -> out=-0.2522 [-0.38 -0.27 -0.16 -0.20] | tgt=-0.8 | OK
  pat(+1,+1,+1) -> out=+0.5171 [+0.37 +0.63 +0.59 +0.48] | tgt=+0.8 | OK
[FINAL_PARITY3 SUMMARY] Accuracy=8/8 | Frozen_MAE=0.4577
[TOPOLOGY] Layers X4..X9: [6 | 67, 70, 79, 74 | 4] | Axons(to_in=167, internal=305) | RelayBias(0:104, +0.85:0, -0.85:134, Octant-1.85:52)
[VERIFY] Active=300 (stats=300) | LongAxons=472 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=101 | Final=8/8(MAE=0.4577) | BestProbe=8/8(0.4503) | First8/8=@10240 st(1060.5 ms) | Active=300 | GPU=1694.4 ms
[RENDER 1080P] SAVED -> logs/brain_v10_parity3_seed101_1080p.png (1920x1080, yaw=-26.0, pitch=22.0) | GPU=13.24 ms | Active=300
```

## 4. Seed `303` Output & 1080p Render
```text
[PRISM-NEURO-VOX v0.9 PARITY-3] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=303 | max=300
[PROBE PARITY3] FIRST 8/8 HIT at step 11264 (1169.04 GPU ms) | Frozen_MAE=0.4890 | Active=220 | MYELINATED
[FINAL_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
  pat(-1,-1,-1) -> out=-0.2344 [+0.03 -0.10 -0.34 -0.53] | tgt=-0.8 | OK
  pat(+1,-1,-1) -> out=+0.4242 [+0.38 +0.70 +0.58 +0.03] | tgt=+0.8 | OK
  pat(-1,+1,-1) -> out=+0.3634 [+0.12 +0.65 +0.23 +0.45] | tgt=+0.8 | OK
  pat(+1,+1,-1) -> out=+0.0760 [+0.45 -0.46 +0.40 -0.08] | tgt=-0.8 | MISS
  pat(-1,-1,+1) -> out=-0.0159 [+0.02 -0.15 +0.11 -0.05] | tgt=+0.8 | MISS
  pat(+1,-1,+1) -> out=-0.7420 [-0.85 -0.66 -0.54 -0.92] | tgt=-0.8 | OK
  pat(-1,+1,+1) -> out=-0.2841 [+0.01 -0.24 -0.70 -0.21] | tgt=-0.8 | OK
  pat(+1,+1,+1) -> out=+0.5676 [+0.45 +0.65 +0.65 +0.52] | tgt=+0.8 | OK
[FINAL_PARITY3 SUMMARY] Accuracy=6/8 | Frozen_MAE=0.4845
[TOPOLOGY] Layers X4..X9: [6 | 40, 56, 65, 49 | 4] | Axons(to_in=167, internal=223) | RelayBias(0:84, +0.85:1, -0.85:91, Octant-1.85:34)
[VERIFY] Active=220 (stats=220) | LongAxons=390 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=303 | Final=6/8(MAE=0.4845) | BestProbe=8/8(0.4889) | First8/8=@11264 st(1169.0 ms) | Active=220 | GPU=1686.6 ms
[RENDER 1080P] SAVED -> logs/brain_v10_parity3_seed303_1080p.png (1920x1080, yaw=28.0, pitch=26.0) | GPU=13.34 ms | Active=220
```

## 5. PNG Verification
```text
logs/brain_v10_parity3_seed101_1080p.png: PNG image data, 1920 x 1080, 8-bit/color RGB, non-interlaced
logs/brain_v10_parity3_seed303_1080p.png: PNG image data, 1920 x 1080, 8-bit/color RGB, non-interlaced
-rw-r--r-- 1 ccccccccccc ccccccccccc 6,0M дек  3 14:08 logs/brain_v10_parity3_seed101_1080p.png
-rw-r--r-- 1 ccccccccccc ccccccccccc 6,0M дек  3 14:08 logs/brain_v10_parity3_seed303_1080p.png
```
