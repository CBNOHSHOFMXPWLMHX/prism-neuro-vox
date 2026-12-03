# PRISM-NEURO-VOX v0.9.1 3-Bit Parity Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 05:46 +03:00`
- **Command (`test/commands.md`):**
  ```bash
  for S in 101 202 303 404 505 1337; do
    RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
      ./build/prism-neuro-vox --steps 16384 --max 300 --seed $S --quiet-csv --verify \
      | grep -E "PROBE PARITY3|FINAL_PARITY3 SUMMARY|TOPOLOGY|VERIFY|V09 SUMMARY"
  done | tee logs/run_v091_parity3_6seeds.txt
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
| RAM `used` | 2532 MB | 2534 MB |
| RAM `free` | 401 MB | 361 MB |
| RAM `available` | 805 MB | 803 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 47.0°C (`47000` m°C) | +54.0°C (`835 MHz` sclk / `300 MHz` mclk) |
| CPU `k10temp-pci-00c3` | — | +51.4°C |

## 3. 6-Seed 3-Bit Parity Stress Test (`logs/run_v091_parity3_6seeds.txt`)
```text
[FINAL_PARITY3 SUMMARY] Accuracy=7/8 | Frozen_MAE=0.6452
[TOPOLOGY] Layers X4..X9: [6 | 37, 56, 57, 52 | 4] | Axons(to_in=158, internal=195) | RelayBias(0:163, +0.85:0, -0.85:33, Octant-1.85:6)
[VERIFY] Active=212 (stats=212) | LongAxons=353 | BrakeHits=3 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=101 | Final=7/8(MAE=0.6452) | BestProbe=7/8(0.6127) | First8/8=@-1 st(-1.0 ms) | Active=212 | GPU=1681.3 ms
[FINAL_PARITY3 SUMMARY] Accuracy=6/8 | Frozen_MAE=0.5993
[TOPOLOGY] Layers X4..X9: [6 | 33, 50, 60, 48 | 4] | Axons(to_in=147, internal=195) | RelayBias(0:151, +0.85:0, -0.85:34, Octant-1.85:6)
[VERIFY] Active=201 (stats=201) | LongAxons=342 | BrakeHits=31 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=202 | Final=6/8(MAE=0.5993) | BestProbe=7/8(0.5314) | First8/8=@-1 st(-1.0 ms) | Active=201 | GPU=1679.2 ms
[FINAL_PARITY3 SUMMARY] Accuracy=5/8 | Frozen_MAE=0.6102
[TOPOLOGY] Layers X4..X9: [6 | 39, 48, 69, 55 | 4] | Axons(to_in=156, internal=239) | RelayBias(0:159, +0.85:0, -0.85:43, Octant-1.85:9)
[VERIFY] Active=221 (stats=221) | LongAxons=395 | BrakeHits=10 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=303 | Final=5/8(MAE=0.6102) | BestProbe=7/8(0.5818) | First8/8=@-1 st(-1.0 ms) | Active=221 | GPU=1677.9 ms
[PROBE PARITY3] FIRST 8/8 HIT at step 12288 (1255.90 GPU ms) | Frozen_MAE=0.6045 | Active=227
[FINAL_PARITY3 SUMMARY] Accuracy=6/8 | Frozen_MAE=0.6416
[TOPOLOGY] Layers X4..X9: [6 | 41, 53, 62, 58 | 4] | Axons(to_in=156, internal=236) | RelayBias(0:170, +0.85:0, -0.85:38, Octant-1.85:6)
[VERIFY] Active=224 (stats=224) | LongAxons=392 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=404 | Final=6/8(MAE=0.6416) | BestProbe=8/8(0.6045) | First8/8=@12288 st(1255.9 ms) | Active=224 | GPU=1669.3 ms
[FINAL_PARITY3 SUMMARY] Accuracy=6/8 | Frozen_MAE=0.4958
[TOPOLOGY] Layers X4..X9: [6 | 38, 53, 61, 62 | 4] | Axons(to_in=159, internal=236) | RelayBias(0:164, +0.85:0, -0.85:44, Octant-1.85:6)
[VERIFY] Active=224 (stats=224) | LongAxons=395 | BrakeHits=2 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=505 | Final=6/8(MAE=0.4958) | BestProbe=7/8(0.4666) | First8/8=@-1 st(-1.0 ms) | Active=224 | GPU=1672.8 ms
[PROBE PARITY3] FIRST 8/8 HIT at step 13312 (1389.21 GPU ms) | Frozen_MAE=0.5384 | Active=224
[FINAL_PARITY3 SUMMARY] Accuracy=7/8 | Frozen_MAE=0.5479
[TOPOLOGY] Layers X4..X9: [6 | 38, 50, 63, 61 | 4] | Axons(to_in=158, internal=227) | RelayBias(0:167, +0.85:0, -0.85:37, Octant-1.85:8)
[VERIFY] Active=222 (stats=222) | LongAxons=385 | BrakeHits=0 | NaN/Inf=0 | 100% PASS
[V09 SUMMARY] seed=1337 | Final=7/8(MAE=0.5479) | BestProbe=8/8(0.5384) | First8/8=@13312 st(1389.2 ms) | Active=222 | GPU=1704.0 ms
```
