# PRISM-NEURO-VOX v0.9 3-Bit Parity Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 05:38 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 16384 --max 300 --seed 1337 --verify`
  2. `for S in 101 202 303 404 505 1337; do ... --steps 16384 --max 300 --seed $S --quiet-csv --verify ...; done`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`PHYSICAL_DEVICE_TYPE_DISCRETE_GPU`, `type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 1337`) | Pre-Run (`6 seeds`) | Post-Run (`6 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 2529 MB | — | 2475 MB |
| RAM `free` | 336 MB | — | 497 MB |
| RAM `available` | 808 MB | — | 862 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 50.0°C (`50000` m°C) | 49.0°C (`49000` m°C) | +54.0°C (`835 MHz` sclk / `300 MHz` mclk) |
| CPU `k10temp-pci-00c3` | — | — | +51.8°C |

## 3. Blind Seed `1337` Gates & Dynamics Summary (`logs/run_v09_parity3_1337.csv`)
- **Step 128:** `active=86`, `o0_saved_pct=97.90`, `born=76`, `pruned=0`, `synapses=397`, `avg_err=0.8339`, `p_thr=0.160`, `wave64_skips=56`, `gpu_ms_step=0.0988`, `nans=0`
- **Step 8192:** `active=298`, `o0_saved_pct=92.72`, `born=3523`, `pruned=3235`, `synapses=1480`, `avg_err=0.7519`, `p_thr=0.160`, `wave64_skips=48`, `gpu_ms_step=0.1077`, `nans=0`
- **Step 15360:** `[PROBE PARITY3] FIRST 8/8 HIT at step 15360 (1571.27 GPU ms) | Frozen_MAE=0.4514 | Active=161`
- **Step 16384:** `active=157`, `o0_saved_pct=96.17`, `born=4579`, `pruned=4432`, `synapses=769`, `avg_err=0.5174`, `p_thr=0.197`, `wave64_skips=50`, `gpu_ms_step=0.1015`, `nans=0`
- **Final Frozen Eval (`seed 1337`):**
```text
[FINAL_PARITY3] Task=3-BIT PARITY (8 octants) | Weights & topology 100% locked (Pass 1 only, 16 ticks/pat):
  pat(-1,-1,-1) -> out=-0.3513 [-0.23 -0.48 -0.38 -0.31] | tgt=-0.8 | OK
  pat(+1,-1,-1) -> out=+0.3670 [+0.37 +0.37 +0.37 +0.37] | tgt=+0.8 | OK
  pat(-1,+1,-1) -> out=+0.0980 [-0.12 +0.37 +0.27 -0.12] | tgt=+0.8 | OK
  pat(+1,+1,-1) -> out=-0.6998 [-0.56 -0.66 -0.75 -0.84] | tgt=-0.8 | OK
  pat(-1,-1,+1) -> out=+0.0750 [+0.24 +0.05 +0.23 -0.22] | tgt=+0.8 | OK
  pat(+1,-1,+1) -> out=-0.4268 [-0.22 -0.95 -0.26 -0.28] | tgt=-0.8 | OK
  pat(-1,+1,+1) -> out=-0.6755 [-0.69 -0.80 -0.43 -0.78] | tgt=-0.8 | OK
  pat(+1,+1,+1) -> out=-0.3383 [-0.35 -0.20 -0.45 -0.35] | tgt=+0.8 | MISS
[FINAL_PARITY3 SUMMARY] Accuracy=7/8 | Frozen_MAE=0.5056
[TOPOLOGY] Layers X4..X9: [6 | 34, 40, 36, 37 | 4] | Axons(to_in=146, internal=121) | RelayBias(0:69, +0.85:3, -0.85:63, Octant-1.85:12)
[VERIFY] Active=157 (stats=157) | LongAxons=267 | BrakeHits=14 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=1337 | Final=7/8(MAE=0.5056) | BestProbe=8/8(0.4514) | First8/8=@15360 st(1571.3 ms) | Active=157 | GPU=1674.0 ms
```

## 4. 6-Seed 3-Bit Parity Stress Test (`logs/run_v09_parity3_6seeds.txt`)
```text
[FINAL_PARITY3 SUMMARY] Accuracy=5/8 | Frozen_MAE=0.6193
[TOPOLOGY] Layers X4..X9: [6 | 36, 40, 47, 31 | 4] | Axons(to_in=150, internal=141) | RelayBias(0:94, +0.85:5, -0.85:44, Octant-1.85:11)
[VERIFY] Active=164 (stats=164) | LongAxons=291 | BrakeHits=9 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=101 | Final=5/8(MAE=0.6193) | BestProbe=7/8(0.5979) | First8/8=@-1 st(-1.0 ms) | Active=164 | GPU=1672.7 ms
[FINAL_PARITY3 SUMMARY] Accuracy=7/8 | Frozen_MAE=0.6363
[TOPOLOGY] Layers X4..X9: [6 | 39, 47, 55, 48 | 4] | Axons(to_in=157, internal=194) | RelayBias(0:126, +0.85:12, -0.85:45, Octant-1.85:6)
[VERIFY] Active=199 (stats=199) | LongAxons=351 | BrakeHits=10 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=202 | Final=7/8(MAE=0.6363) | BestProbe=7/8(0.6363) | First8/8=@-1 st(-1.0 ms) | Active=199 | GPU=1676.5 ms
[FINAL_PARITY3 SUMMARY] Accuracy=6/8 | Frozen_MAE=0.6239
[TOPOLOGY] Layers X4..X9: [6 | 40, 51, 56, 39 | 4] | Axons(to_in=167, internal=175) | RelayBias(0:114, +0.85:6, -0.85:53, Octant-1.85:13)
[VERIFY] Active=196 (stats=196) | LongAxons=342 | BrakeHits=35 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=303 | Final=6/8(MAE=0.6239) | BestProbe=7/8(0.6240) | First8/8=@-1 st(-1.0 ms) | Active=196 | GPU=1687.3 ms
[FINAL_PARITY3 SUMMARY] Accuracy=6/8 | Frozen_MAE=0.6086
[TOPOLOGY] Layers X4..X9: [6 | 39, 44, 45, 44 | 4] | Axons(to_in=152, internal=152) | RelayBias(0:128, +0.85:9, -0.85:33, Octant-1.85:2)
[VERIFY] Active=182 (stats=182) | LongAxons=304 | BrakeHits=10 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=404 | Final=6/8(MAE=0.6086) | BestProbe=7/8(0.5435) | First8/8=@-1 st(-1.0 ms) | Active=182 | GPU=1691.6 ms
[FINAL_PARITY3 SUMMARY] Accuracy=7/8 | Frozen_MAE=0.5305
[TOPOLOGY] Layers X4..X9: [6 | 38, 42, 45, 39 | 4] | Axons(to_in=154, internal=147) | RelayBias(0:97, +0.85:7, -0.85:49, Octant-1.85:11)
[VERIFY] Active=174 (stats=174) | LongAxons=301 | BrakeHits=1 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=505 | Final=7/8(MAE=0.5305) | BestProbe=7/8(0.5305) | First8/8=@-1 st(-1.0 ms) | Active=174 | GPU=1675.2 ms
[FINAL_PARITY3 SUMMARY] Accuracy=6/8 | Frozen_MAE=0.5614
[TOPOLOGY] Layers X4..X9: [6 | 38, 44, 42, 42 | 4] | Axons(to_in=151, internal=147) | RelayBias(0:101, +0.85:7, -0.85:48, Octant-1.85:10)
[VERIFY] Active=176 (stats=176) | LongAxons=298 | BrakeHits=1 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=1337 | Final=6/8(MAE=0.5614) | BestProbe=7/8(0.5571) | First8/8=@-1 st(-1.0 ms) | Active=176 | GPU=1661.7 ms
```
