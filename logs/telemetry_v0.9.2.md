# PRISM-NEURO-VOX v0.9.2 3-Bit Parity Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 13:46 +03:00`
- **Command (`test/commands.md`):**
  ```bash
  for S in 101 202 303 404 505 1337; do
    RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
      ./build/prism-neuro-vox --steps 16384 --max 300 --seed $S --quiet-csv --verify \
      | grep -E "PROBE PARITY3|FINAL_PARITY3 SUMMARY|TOPOLOGY|VERIFY|V09 SUMMARY"
  done | tee logs/run_v092_parity3_6seeds.txt
  ```

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`PHYSICAL_DEVICE_TYPE_DISCRETE_GPU`, `type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run | Post-Run |
|---|---|---|
| RAM `total` | 3338 MB | 3338 MB |
| RAM `used` | 1863 MB | 1927 MB |
| RAM `free` | 413 MB | 232 MB |
| RAM `available` | 1475 MB | 1411 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 43.0°C (`43000` m°C) | +50.0°C (`835 MHz` sclk / `300 MHz` mclk) |
| CPU `k10temp-pci-00c3` | — | +48.8°C |

## 3. 6-Seed 3-Bit Parity Stress Test (`logs/run_v092_parity3_6seeds.txt`)
```text
[PROBE PARITY3] FIRST 8/8 HIT at step 12288 (1275.28 GPU ms) | Frozen_MAE=0.4412 | Active=236 | MYELINATED
[FINAL_PARITY3 SUMMARY] Accuracy=8/8 | Frozen_MAE=0.4059
[TOPOLOGY] Layers X4..X9: [6 | 40, 57, 72, 57 | 4] | Axons(to_in=167, internal=250) | RelayBias(0:96, +0.85:0, -0.85:102, Octant-1.85:28)
[VERIFY] Active=236 (stats=236) | LongAxons=417 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=101 | Final=8/8(MAE=0.4059) | BestProbe=8/8(0.4059) | First8/8=@12288 st(1275.3 ms) | Active=236 | GPU=1695.4 ms
[PROBE PARITY3] FIRST 8/8 HIT at step 14336 (1488.57 GPU ms) | Frozen_MAE=0.4423 | Active=212 | MYELINATED
[FINAL_PARITY3 SUMMARY] Accuracy=8/8 | Frozen_MAE=0.4444
[TOPOLOGY] Layers X4..X9: [6 | 38, 51, 66, 47 | 4] | Axons(to_in=165, internal=209) | RelayBias(0:86, +0.85:0, -0.85:88, Octant-1.85:28)
[VERIFY] Active=212 (stats=212) | LongAxons=374 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=202 | Final=8/8(MAE=0.4444) | BestProbe=8/8(0.4423) | First8/8=@14336 st(1488.6 ms) | Active=212 | GPU=1697.5 ms
[PROBE PARITY3] FIRST 8/8 HIT at step 8192 (849.38 GPU ms) | Frozen_MAE=0.5781 | Active=300 | MYELINATED
[FINAL_PARITY3 SUMMARY] Accuracy=8/8 | Frozen_MAE=0.5350
[TOPOLOGY] Layers X4..X9: [6 | 64, 75, 78, 73 | 4] | Axons(to_in=169, internal=294) | RelayBias(0:116, +0.85:0, -0.85:122, Octant-1.85:52)
[VERIFY] Active=300 (stats=300) | LongAxons=463 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=303 | Final=8/8(MAE=0.5350) | BestProbe=8/8(0.5350) | First8/8=@8192 st(849.4 ms) | Active=300 | GPU=1691.4 ms
[PROBE PARITY3] FIRST 8/8 HIT at step 9216 (947.10 GPU ms) | Frozen_MAE=0.5659 | Active=300 | MYELINATED
[FINAL_PARITY3 SUMMARY] Accuracy=7/8 | Frozen_MAE=0.5542
[TOPOLOGY] Layers X4..X9: [6 | 64, 74, 78, 74 | 4] | Axons(to_in=174, internal=296) | RelayBias(0:107, +0.85:1, -0.85:151, Octant-1.85:31)
[VERIFY] Active=300 (stats=300) | LongAxons=470 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=404 | Final=7/8(MAE=0.5542) | BestProbe=8/8(0.5587) | First8/8=@9216 st(947.1 ms) | Active=300 | GPU=1683.5 ms
[PROBE PARITY3] FIRST 8/8 HIT at step 8192 (850.98 GPU ms) | Frozen_MAE=0.5418 | Active=298 | MYELINATED
[FINAL_PARITY3 SUMMARY] Accuracy=8/8 | Frozen_MAE=0.4616
[TOPOLOGY] Layers X4..X9: [6 | 62, 75, 78, 73 | 4] | Axons(to_in=170, internal=299) | RelayBias(0:119, +0.85:3, -0.85:127, Octant-1.85:39)
[VERIFY] Active=298 (stats=298) | LongAxons=469 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=505 | Final=8/8(MAE=0.4616) | BestProbe=8/8(0.4614) | First8/8=@8192 st(851.0 ms) | Active=298 | GPU=1688.0 ms
[PROBE PARITY3] FIRST 8/8 HIT at step 8192 (846.05 GPU ms) | Frozen_MAE=0.5683 | Active=300 | MYELINATED
[FINAL_PARITY3 SUMMARY] Accuracy=8/8 | Frozen_MAE=0.5014
[TOPOLOGY] Layers X4..X9: [6 | 63, 74, 79, 74 | 4] | Axons(to_in=157, internal=309) | RelayBias(0:118, +0.85:1, -0.85:123, Octant-1.85:48)
[VERIFY] Active=300 (stats=300) | LongAxons=466 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=1337 | Final=8/8(MAE=0.5014) | BestProbe=8/8(0.5014) | First8/8=@8192 st(846.0 ms) | Active=300 | GPU=1682.5 ms
```
