# PRISM-NEURO-VOX v1.1 Live Neurosurgery & 360° Orbit Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 14:40 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 16384 --rec-steps 12288 --max 300 --seed 101 --lesion-pct 35 --lesion-mode focal --quiet-csv --verify --render-prefix logs/pictures/v11_surgery_s101 --turntable 36`
  2. `ffmpeg -y -framerate 18 -i logs/pictures/v11_surgery_s101_spin_%03d.png -c:v libx264 -pix_fmt yuv420p logs/pictures/brain_v11_orbit.mp4`
  3. `for S in 101 202 303 404 505 1337; do ... --steps 16384 --rec-steps 12288 --max 300 --seed $S --lesion-pct 35 --lesion-mode focal --quiet-csv --verify ...; done`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`PHYSICAL_DEVICE_TYPE_DISCRETE_GPU`, `type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; note: fixed `VK_CHECK` local variable `r` -> `vk_err_` in `src/main_deploy.c` to avoid shadowing `RenderCtx *r`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 101`) | Pre-Run (`6 seeds`) | Post-Run (`6 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1899 MB | — | 1766 MB |
| RAM `free` | 221 MB | — | 660 MB |
| RAM `available` | 1439 MB | — | 1572 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 43.0°C (`43000` m°C) | 49.0°C (`49000` m°C) | +50.0°C (`835 MHz` sclk / `300 MHz` mclk) |
| CPU `k10temp-pci-00c3` | — | — | +49.8°C |

## 3. Seed `101` Surgery & 360° Orbit (`logs/run_v11_surgery_s101.txt`)
```text
[PRISM-NEURO-VOX v1.1 SURGERY] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=101 | max=300 | lesion=35%(focal)
[PROBE 1_PARITY3] FIRST 8/8 HIT at +7680 steps (799.36 GPU ms) | Frozen_MAE=0.4976 | Active=300 | MYELINATED
[STAGE1_HEALTHY] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
  pat(-1,-1,-1) -> out=-0.1046 [+0.53 -0.13 -0.25 -0.56] | tgt=-0.8 | OK
  pat(+1,-1,-1) -> out=+0.3753 [+0.21 +0.60 +0.47 +0.21] | tgt=+0.8 | OK
  pat(-1,+1,-1) -> out=+0.4330 [+0.38 +0.61 +0.34 +0.40] | tgt=+0.8 | OK
  pat(+1,+1,-1) -> out=-0.5306 [-0.78 -0.39 -0.60 -0.36] | tgt=-0.8 | OK
  pat(-1,-1,+1) -> out=+0.2277 [+0.05 +0.12 +0.26 +0.48] | tgt=+0.8 | OK
  pat(+1,-1,+1) -> out=-0.2469 [-0.11 -0.68 +0.36 -0.55] | tgt=-0.8 | OK
  pat(-1,+1,+1) -> out=-0.1636 [+0.21 -0.34 -0.45 -0.07] | tgt=-0.8 | OK
  pat(+1,+1,+1) -> out=+0.3378 [+0.65 +0.09 +0.23 +0.38] | tgt=+0.8 | OK
[STAGE1_HEALTHY SUMMARY] Accuracy=8/8 | Frozen_MAE=0.4976
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 62, 76, 75, 77 | 4] | Axons(to_in=164, internal=303) | RelayBias(0:118, +0.85:1, -0.85:125, Octant-1.85:46)
[VERIFY STAGE1] Active=300 (stats=300) | LongAxons=467 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[RENDER 1080P] SAVED -> logs/pictures/v11_surgery_s101_1_healthy.png (1920x1080, yaw=-26.0, pitch=22.0) | GPU=10.18 ms | Active=300
[LESION] Mode=FOCAL_STROKE | Ablated=102/290 relays (35.2%) -> Centroid O(0) | Crater X5..X8=[21,30,29,22] | ActiveNow=198
[POST_LESION_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
  pat(-1,-1,-1) -> out=+0.3771 [+0.21 +0.67 +0.23 +0.40] | tgt=-0.8 | MISS
  pat(+1,-1,-1) -> out=+0.3771 [+0.21 +0.67 +0.23 +0.40] | tgt=+0.8 | OK
  pat(-1,+1,-1) -> out=+0.3771 [+0.21 +0.67 +0.23 +0.40] | tgt=+0.8 | OK
  pat(+1,+1,-1) -> out=+0.3771 [+0.21 +0.67 +0.23 +0.40] | tgt=-0.8 | MISS
  pat(-1,-1,+1) -> out=+0.3771 [+0.21 +0.67 +0.23 +0.40] | tgt=+0.8 | OK
  pat(+1,-1,+1) -> out=+0.3771 [+0.21 +0.67 +0.23 +0.40] | tgt=-0.8 | MISS
  pat(-1,+1,+1) -> out=+0.3771 [+0.21 +0.67 +0.23 +0.40] | tgt=-0.8 | MISS
  pat(+1,+1,+1) -> out=+0.3771 [+0.21 +0.67 +0.23 +0.40] | tgt=+0.8 | OK
[POST_LESION_PARITY3 SUMMARY] Accuracy=4/8 | Frozen_MAE=0.8000
[RENDER 1080P] SAVED -> logs/pictures/v11_surgery_s101_2_crater.png (1920x1080, yaw=-26.0, pitch=22.0) | GPU=9.89 ms | Active=198
[PROBE 2_RECOVER] FIRST 8/8 HIT at +8704 steps (907.69 GPU ms) | Frozen_MAE=0.5316 | Active=233 | MYELINATED
[STAGE2_HEALED] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
  pat(-1,-1,-1) -> out=-0.2366 [-0.67 +0.37 -0.58 -0.07] | tgt=-0.8 | OK
  pat(+1,-1,-1) -> out=+0.0919 [+0.25 +0.03 -0.39 +0.48] | tgt=+0.8 | OK
  pat(-1,+1,-1) -> out=+0.2688 [+0.25 +0.13 +0.17 +0.53] | tgt=+0.8 | OK
  pat(+1,+1,-1) -> out=-0.3006 [-0.07 -0.19 -0.12 -0.82] | tgt=-0.8 | OK
  pat(-1,-1,+1) -> out=+0.5258 [+0.38 +0.70 +0.57 +0.45] | tgt=+0.8 | OK
  pat(+1,-1,+1) -> out=-0.1566 [-0.81 +0.13 +0.17 -0.12] | tgt=-0.8 | OK
  pat(-1,+1,+1) -> out=-0.3189 [-0.07 -0.44 -0.26 -0.51] | tgt=-0.8 | OK
  pat(+1,+1,+1) -> out=+0.2479 [+0.38 +0.18 +0.17 +0.26] | tgt=+0.8 | OK
[STAGE2_HEALED SUMMARY] Accuracy=8/8 | Frozen_MAE=0.5316
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 41, 57, 70, 55 | 4] | Axons(to_in=163, internal=241) | RelayBias(0:88, +0.85:0, -0.85:110, Octant-1.85:25) | CraterRefilled=88/102 (86.3%)
[VERIFY STAGE2] Active=233 (stats=233) | LongAxons=404 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[RENDER 1080P] SAVED -> logs/pictures/v11_surgery_s101_3_healed.png (1920x1080, yaw=-26.0, pitch=22.0) | GPU=10.03 ms | Active=233
[TURNTABLE 1080P] Rendered 36 frames (logs/pictures/v11_surgery_s101_spin_000..035.png) | TotalGPU=365.39 ms (10.15 ms/frame, 98.5 FPS)
[V11 SUMMARY] seed=101 | S1=8/8(0.498, @7680 st/799.4 ms) | PostStroke=4/8(0.800, -102) | S2_Healed=8/8(0.532, 8/8@+8704 st/907.7 ms) | Active=233
```

## 4. 6-Seed Regeneration Stress Test (`logs/run_v11_surgery_6seeds.txt`)
```text
[PROBE 1_PARITY3] FIRST 8/8 HIT at +8704 steps (902.01 GPU ms) | Frozen_MAE=0.6416 | Active=300 | MYELINATED
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 66, 75, 77, 72 | 4] | Axons(to_in=168, internal=294) | RelayBias(0:112, +0.85:0, -0.85:138, Octant-1.85:40)
[VERIFY STAGE1] Active=300 (stats=300) | LongAxons=462 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=102/290 relays (35.2%) -> Centroid O(0) | Crater X5..X8=[22,31,29,20] | ActiveNow=198
[POST_LESION_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
[POST_LESION_PARITY3 SUMMARY] Accuracy=4/8 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 8/8 HIT at +8192 steps (852.04 GPU ms) | Frozen_MAE=0.4812 | Active=253 | MYELINATED
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 49, 64, 70, 60 | 4] | Axons(to_in=168, internal=253) | RelayBias(0:104, +0.85:1, -0.85:118, Octant-1.85:20) | CraterRefilled=97/102 (95.1%)
[VERIFY STAGE2] Active=253 (stats=253) | LongAxons=421 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V11 SUMMARY] seed=101 | S1=8/8(0.642, @8704 st/902.0 ms) | PostStroke=4/8(0.800, -102) | S2_Healed=8/8(0.481, 8/8@+8192 st/852.0 ms) | Active=253
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 41, 54, 69, 45 | 4] | Axons(to_in=169, internal=213) | RelayBias(0:89, +0.85:1, -0.85:95, Octant-1.85:24)
[VERIFY STAGE1] Active=219 (stats=219) | LongAxons=382 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=73/209 relays (34.9%) -> Centroid O(0) | Crater X5..X8=[16,23,21,13] | ActiveNow=146
[POST_LESION_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
[POST_LESION_PARITY3 SUMMARY] Accuracy=4/8 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 8/8 HIT at +7680 steps (800.26 GPU ms) | Frozen_MAE=0.6405 | Active=300 | MYELINATED
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 65, 71, 78, 76 | 4] | Axons(to_in=168, internal=305) | RelayBias(0:121, +0.85:1, -0.85:127, Octant-1.85:41) | CraterRefilled=73/73 (100.0%)
[VERIFY STAGE2] Active=300 (stats=300) | LongAxons=473 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V11 SUMMARY] seed=202 | S1=6/8(0.514, @-1 st/-1.0 ms) | PostStroke=4/8(0.800, -73) | S2_Healed=8/8(0.641, 8/8@+7680 st/800.3 ms) | Active=300
[PROBE 1_PARITY3] FIRST 8/8 HIT at +5632 steps (585.71 GPU ms) | Frozen_MAE=0.4706 | Active=300 | MYELINATED
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 68, 68, 80, 74 | 4] | Axons(to_in=163, internal=310) | RelayBias(0:110, +0.85:1, -0.85:118, Octant-1.85:61)
[VERIFY STAGE1] Active=300 (stats=300) | LongAxons=473 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=102/290 relays (35.2%) -> Centroid O(0) | Crater X5..X8=[22,30,29,21] | ActiveNow=198
[POST_LESION_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
[POST_LESION_PARITY3 SUMMARY] Accuracy=4/8 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 8/8 HIT at +5632 steps (587.86 GPU ms) | Frozen_MAE=0.5333 | Active=300 | MYELINATED
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 65, 71, 78, 76 | 4] | Axons(to_in=163, internal=309) | RelayBias(0:122, +0.85:1, -0.85:122, Octant-1.85:45) | CraterRefilled=102/102 (100.0%)
[VERIFY STAGE2] Active=300 (stats=300) | LongAxons=472 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V11 SUMMARY] seed=303 | S1=8/8(0.471, @5632 st/585.7 ms) | PostStroke=4/8(0.800, -102) | S2_Healed=8/8(0.533, 8/8@+5632 st/587.9 ms) | Active=300
[PROBE 1_PARITY3] FIRST 8/8 HIT at +6144 steps (639.36 GPU ms) | Frozen_MAE=0.5335 | Active=299 | MYELINATED
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 62, 71, 78, 78 | 4] | Axons(to_in=173, internal=300) | RelayBias(0:109, +0.85:1, -0.85:133, Octant-1.85:46)
[VERIFY STAGE1] Active=299 (stats=299) | LongAxons=473 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=101/289 relays (34.9%) -> Centroid O(0) | Crater X5..X8=[22,29,28,22] | ActiveNow=198
[POST_LESION_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
[POST_LESION_PARITY3 SUMMARY] Accuracy=1/8 | Frozen_MAE=0.7882
[PROBE 2_RECOVER] FIRST 8/8 HIT at +10752 steps (1115.23 GPU ms) | Frozen_MAE=0.5507 | Active=211 | MYELINATED
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 42, 54, 60, 45 | 4] | Axons(to_in=165, internal=196) | RelayBias(0:90, +0.85:0, -0.85:85, Octant-1.85:26) | CraterRefilled=83/101 (82.2%)
[VERIFY STAGE2] Active=211 (stats=211) | LongAxons=361 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V11 SUMMARY] seed=404 | S1=8/8(0.534, @6144 st/639.4 ms) | PostStroke=1/8(0.788, -101) | S2_Healed=8/8(0.551, 8/8@+10752 st/1115.2 ms) | Active=211
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 39, 55, 62, 47 | 4] | Axons(to_in=162, internal=206) | RelayBias(0:87, +0.85:2, -0.85:86, Octant-1.85:28)
[VERIFY STAGE1] Active=213 (stats=213) | LongAxons=368 | BrakeHits=1 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=71/203 relays (35.0%) -> Centroid O(0) | Crater X5..X8=[16,23,20,12] | ActiveNow=142
[POST_LESION_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
[POST_LESION_PARITY3 SUMMARY] Accuracy=4/8 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 8/8 HIT at +5120 steps (533.52 GPU ms) | Frozen_MAE=0.5443 | Active=299 | MYELINATED
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 62, 73, 78, 76 | 4] | Axons(to_in=169, internal=304) | RelayBias(0:113, +0.85:0, -0.85:124, Octant-1.85:52) | CraterRefilled=70/71 (98.6%)
[VERIFY STAGE2] Active=299 (stats=299) | LongAxons=473 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V11 SUMMARY] seed=505 | S1=7/8(0.566, @-1 st/-1.0 ms) | PostStroke=4/8(0.800, -71) | S2_Healed=8/8(0.544, 8/8@+5120 st/533.5 ms) | Active=299
[PROBE 1_PARITY3] FIRST 8/8 HIT at +6144 steps (635.83 GPU ms) | Frozen_MAE=0.5840 | Active=300 | MYELINATED
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 64, 77, 76, 73 | 4] | Axons(to_in=162, internal=303) | RelayBias(0:118, +0.85:0, -0.85:120, Octant-1.85:52)
[VERIFY STAGE1] Active=300 (stats=300) | LongAxons=465 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=102/290 relays (35.2%) -> Centroid O(0) | Crater X5..X8=[22,30,29,21] | ActiveNow=198
[POST_LESION_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
[POST_LESION_PARITY3 SUMMARY] Accuracy=4/8 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 8/8 HIT at +7168 steps (745.77 GPU ms) | Frozen_MAE=0.5512 | Active=300 | MYELINATED
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 67, 71, 78, 74 | 4] | Axons(to_in=171, internal=297) | RelayBias(0:113, +0.85:3, -0.85:121, Octant-1.85:53) | CraterRefilled=101/102 (99.0%)
[VERIFY STAGE2] Active=300 (stats=300) | LongAxons=468 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V11 SUMMARY] seed=1337 | S1=8/8(0.584, @6144 st/635.8 ms) | PostStroke=4/8(0.800, -102) | S2_Healed=8/8(0.551, 8/8@+7168 st/745.8 ms) | Active=300
```

## 5. Rendered Artifacts (`logs/pictures/`)
- `logs/pictures/v11_surgery_s101_1_healthy.png` (`6.0M`, `1920x1080`, `10.18 ms`)
- `logs/pictures/v11_surgery_s101_2_crater.png` (`6.0M`, `1920x1080`, `9.89 ms`)
- `logs/pictures/v11_surgery_s101_3_healed.png` (`6.0M`, `1920x1080`, `10.03 ms`)
- `logs/pictures/brain_v11_orbit.mp4` (`1.8M`, `1920x1080`, `18 fps`, `36 frames`, `10.15 ms/frame` / `98.5 FPS` render)
