# PRISM-NEURO-VOX v2.0 Embodied Closed-Loop SDF Arena Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 15:09 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --max 300 --seed 101 --verify --render-prefix logs/pictures/v20_embodied_s101 | tee logs/run_v20_embodied_s101.csv`
  2. `for S in 101 202 303 404; do RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --max 300 --seed $S --quiet-csv --verify | grep -E "BASELINE_UNTRAINED|FINAL_EMBODIED|TOPOLOGY|VERIFY|V20 SUMMARY"; done | tee logs/run_v20_embodied_4seeds.txt`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/agent_env.spv`, `build/prism-neuro-vox`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 101`) | Pre-Run (`4 seeds`) | Post-Run (`4 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1841 MB | — | 1867 MB |
| RAM `free` | 543 MB | — | 502 MB |
| RAM `available` | 1496 MB | — | 1470 MB |
| Swap `total` / `used` / `free` | — | — | 12543 / 4 / 12539 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 46.0°C (`46000` m°C) | 45.0°C (`45000` m°C) | +51.0°C (`835 MHz` sclk / `300 MHz` mclk / `1.17 V` vddgfx) |
| iGPU `amdgpu-pci-0008` (`edge`) | — | — | +50.0°C (`300 MHz` sclk) |
| CPU `k10temp-pci-00c3` (`temp1`) | — | — | +49.2°C |
| Power `fam15h_power-pci-00c4` | — | — | 23.98 W |

## 3. Seed `101` Run & Renders (`logs/run_v20_embodied_s101.csv`)
```text
[PRISM-NEURO-VOX v2.0 EMBODIED SDF] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=101 | steps=8192 | max=300
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=1 | Collisions=190 | AvgReward=-0.434 | AvgClearance=1.07
phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans
256,300,92.68,672,382,1585,0,14,-0.483,48,0.4407,0
512,300,92.68,1024,734,1595,0,2,+0.258,48,0.4257,0
768,299,92.70,1457,1168,1564,0,5,-0.359,48,0.4448,0
1024,290,92.92,1880,1600,1531,1,0,+0.176,48,0.4772,0
1280,297,92.75,2289,2002,1550,1,7,-0.174,48,0.4300,0
1536,294,92.82,2745,2461,1502,0,13,-0.540,48,0.4130,0
1792,295,92.80,3199,2914,1501,0,0,+0.306,48,0.4492,0
2048,296,92.77,3752,3466,1534,0,10,-0.356,48,0.4634,0
2304,300,92.68,4160,3870,1535,0,1,+0.119,48,0.4728,0
2560,299,92.70,4562,4273,1521,0,1,+0.025,48,0.4431,0
2816,299,92.70,4932,4643,1502,0,14,-0.220,48,0.4153,0
3072,300,92.68,5287,4997,1476,0,16,-0.518,48,0.4327,0
3328,297,92.75,5603,5316,1463,0,1,-0.063,48,0.4692,0
3584,299,92.70,5912,5623,1482,0,13,-0.291,48,0.4512,0
3840,300,92.68,6216,5926,1465,0,3,+0.032,48,0.4124,0
4096,300,92.68,6523,6233,1493,0,4,-0.070,48,0.4131,0
4352,300,92.68,6824,6534,1458,0,17,-0.544,48,0.4231,0
4608,300,92.68,7141,6851,1490,0,0,-0.310,48,0.4769,0
4864,300,92.68,7441,7151,1469,0,0,-0.000,48,0.4666,0
5120,300,92.68,7737,7447,1464,0,0,-0.075,48,0.4415,0
5376,256,93.75,7948,7702,1210,0,8,-0.071,48,0.4250,0
5632,206,94.97,7948,7752,951,0,2,-0.008,48,0.4209,0
5888,203,95.04,7948,7755,930,0,0,-0.056,48,0.4659,0
6144,198,95.17,7948,7760,907,0,3,-0.089,48,0.4476,0
6400,196,95.21,7948,7762,904,0,12,-0.304,48,0.4360,0
6656,194,95.26,7948,7764,895,0,1,-0.081,48,0.4083,0
6912,192,95.31,7948,7766,890,0,0,+0.355,48,0.3997,0
7168,192,95.31,7948,7766,896,0,7,+0.035,48,0.4411,0
7424,192,95.31,7948,7766,892,0,2,+0.208,48,0.4523,0
7680,192,95.31,7948,7766,892,0,2,+0.315,48,0.4367,0
7936,191,95.34,7948,7767,889,0,0,+0.240,48,0.4223,0
8192,190,95.36,7948,7768,888,0,1,-0.053,48,0.3996,0
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=6 | AvgReward=+0.057 | AvgClearance=1.58
[TOPOLOGY] Layers X4..X9: [6 | 41, 48, 54, 37 | 4] | Axons(to_in=159, internal=166) | RelayBias(0:96, +:16, mid:59, deep:9)
[VERIFY] Active=190 (stats=190) | LongAxons=325 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v20_embodied_s101_brain_1080p.png | GPU=9.62 ms | Active=190
[RENDER ARENA 1080P] SAVED -> logs/pictures/v20_embodied_s101_arena_1080p.png (1080x1080, 1024 traj pts)
[V20 SUMMARY] seed=101 | Base(G=1,C=190,R=-0.434) -> Trained(G=0,C=6,R=+0.057,Clr=1.58) | Active=190 | GPU=3596.7 ms (0.439 ms/pstep)
```

## 4. 4-Seed Verification (`logs/run_v20_embodied_4seeds.txt`)
```text
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=1 | Collisions=190 | AvgReward=-0.434 | AvgClearance=1.07
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=6 | AvgReward=+0.033 | AvgClearance=1.84
[TOPOLOGY] Layers X4..X9: [6 | 3, 4, 6, 3 | 4] | Axons(to_in=13, internal=5) | RelayBias(0:11, +:1, mid:4, deep:0)
[VERIFY] Active=26 (stats=26) | LongAxons=18 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=101 | Base(G=1,C=190,R=-0.434) -> Trained(G=0,C=6,R=+0.033,Clr=1.84) | Active=26 | GPU=3559.4 ms (0.434 ms/pstep)
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=6 | Collisions=135 | AvgReward=-0.246 | AvgClearance=1.22
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=0 | AvgReward=-0.044 | AvgClearance=1.71
[TOPOLOGY] Layers X4..X9: [6 | 42, 57, 74, 63 | 4] | Axons(to_in=165, internal=276) | RelayBias(0:60, +:0, mid:100, deep:76)
[VERIFY] Active=246 (stats=246) | LongAxons=441 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=202 | Base(G=6,C=135,R=-0.246) -> Trained(G=0,C=0,R=-0.044,Clr=1.71) | Active=246 | GPU=3606.0 ms (0.440 ms/pstep)
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=2 | Collisions=92 | AvgReward=-0.117 | AvgClearance=1.21
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=0 | AvgReward=-0.043 | AvgClearance=2.09
[TOPOLOGY] Layers X4..X9: [6 | 18, 15, 16, 10 | 4] | Axons(to_in=61, internal=29) | RelayBias(0:49, +:4, mid:6, deep:0)
[VERIFY] Active=69 (stats=69) | LongAxons=90 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=303 | Base(G=2,C=92,R=-0.117) -> Trained(G=0,C=0,R=-0.043,Clr=2.09) | Active=69 | GPU=3434.4 ms (0.419 ms/pstep)
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=204 | AvgReward=-0.441 | AvgClearance=1.08
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=64 | AvgReward=-0.142 | AvgClearance=1.42
[TOPOLOGY] Layers X4..X9: [6 | 6, 8, 8, 11 | 4] | Axons(to_in=22, internal=11) | RelayBias(0:25, +:4, mid:4, deep:0)
[VERIFY] Active=43 (stats=43) | LongAxons=33 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=404 | Base(G=0,C=204,R=-0.441) -> Trained(G=0,C=64,R=-0.142,Clr=1.42) | Active=43 | GPU=3591.1 ms (0.438 ms/pstep)
```

## 5. Rendered Images (`logs/pictures/`)
- `logs/pictures/v20_embodied_s101_brain_1080p.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v20_embodied_s101_arena_1080p.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`
