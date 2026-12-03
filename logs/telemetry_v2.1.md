# PRISM-NEURO-VOX v2.1 Embodied SDF Arena Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 15:20 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --max 300 --seed 101 --verify --render-prefix logs/pictures/v21_embodied_s101 | tee logs/run_v21_embodied_s101.csv`
  2. `for S in 101 202 303 404; do echo "=== SEED $S ==="; RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --max 300 --seed $S --quiet-csv --verify | grep -E "BASELINE_UNTRAINED|FINAL_EMBODIED|TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V20 SUMMARY"; done | tee logs/run_v21_embodied_4seeds.txt`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/agent_env.spv`, `build/prism-neuro-vox`; updated `shaders/agent_env.comp` from `test/shaders/agent_env.comp` and `p_thr` in `src/main_deploy.c` line 733 per `test/src/fragments.c`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 101`) | Pre-Run (`4 seeds`) | Post-Run (`4 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1801 MB | — | 1840 MB |
| RAM `free` | 571 MB | — | 513 MB |
| RAM `available` | 1537 MB | — | 1497 MB |
| Swap `total` / `used` / `free` | 12543 / 4 / 12539 MB | — | 12543 / 4 / 12539 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 46.0°C (`46000` m°C) | 44.0°C (`44000` m°C) | +51.0°C (`835 MHz` sclk / `300 MHz` mclk / `1.17 V` vddgfx) |
| iGPU `amdgpu-pci-0008` (`edge`) | — | — | +49.0°C (`300 MHz` sclk) |
| CPU `k10temp-pci-00c3` (`temp1`) | — | — | +49.8°C |
| Power `fam15h_power-pci-00c4` | — | — | 46.19 W |

## 3. Seed `101` Run & Renders (`logs/run_v21_embodied_s101.csv`)
```text
[PRISM-NEURO-VOX v2.0 EMBODIED SDF] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=101 | steps=8192 | max=300
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=1 | Collisions=185 | AvgReward=-0.833 | AvgClearance=1.11
phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans
256,298,92.72,720,432,1583,0,28,-1.670,48,0.4138,0
512,300,92.68,1182,892,1600,0,0,-0.234,48,0.4428,0
768,299,92.70,1719,1430,1583,0,15,-1.028,48,0.4799,0
1024,295,92.80,2233,1948,1523,0,1,-0.743,48,0.4564,0
1280,300,92.68,2733,2443,1582,1,6,-0.555,48,0.4233,0
1536,293,92.85,3192,2909,1530,0,2,-0.874,48,0.4160,0
1792,300,92.68,3693,3403,1593,0,5,-0.518,48,0.4720,0
2048,300,92.68,4273,3983,1577,0,5,-0.332,48,0.4838,0
2304,290,92.92,4762,4482,1523,0,10,-1.469,48,0.4473,0
2560,290,92.92,5273,4993,1516,0,1,-0.285,48,0.4137,0
2816,300,92.68,5741,5451,1582,0,0,-0.561,48,0.4246,0
3072,300,92.68,6071,5781,1548,0,0,-0.359,48,0.4692,0
3328,299,92.70,6390,6101,1534,0,1,-0.889,48,0.4718,0
3584,285,93.04,6831,6556,1411,0,3,-1.063,48,0.4470,0
3840,298,92.72,7365,7077,1562,0,2,-0.051,48,0.4156,0
4096,295,92.80,7783,7498,1504,0,0,-0.407,48,0.4543,0
4352,299,92.70,8289,8000,1576,0,2,-0.426,48,0.4791,0
4608,298,92.72,8685,8397,1533,0,0,-0.559,48,0.4673,0
4864,298,92.72,9036,8748,1546,0,4,-0.705,48,0.4136,0
5120,299,92.70,9473,9184,1516,0,0,-0.885,48,0.4162,0
5376,176,95.70,9831,9665,885,0,0,-0.968,48,0.4677,0
5632,97,97.63,9831,9744,467,0,4,-0.606,53,0.4560,0
5888,72,98.24,9831,9769,335,0,0,-0.233,54,0.4467,0
6144,70,98.29,9831,9771,323,0,0,+0.297,55,0.3949,0
6400,68,98.34,9831,9773,314,0,4,-0.512,55,0.3931,0
6656,68,98.34,9831,9773,315,0,4,-0.872,55,0.4035,0
6912,49,98.80,9831,9792,219,0,2,-0.227,55,0.4469,0
7168,42,98.97,9831,9799,186,0,6,-0.390,55,0.4445,0
7424,38,99.07,9831,9803,163,0,7,-0.538,55,0.4331,0
7680,35,99.15,9831,9806,144,0,5,-0.870,55,0.4177,0
7936,35,99.15,9831,9806,144,0,2,-0.704,55,0.3936,0
8192,23,99.44,9831,9818,90,0,1,-0.094,56,0.3956,0
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=1 | Collisions=75 | AvgReward=-0.545 | AvgClearance=1.24
[TOPOLOGY] Layers X4..X9: [6 | 2, 6, 2, 3 | 4] | Axons(to_in=10, internal=1) | RelayBias(0:11, +:0, mid:2, deep:0)
[VERIFY] Active=23 (stats=23) | LongAxons=11 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v21_embodied_s101_brain_1080p.png | GPU=7.19 ms | Active=23
[RENDER ARENA 1080P] SAVED -> logs/pictures/v21_embodied_s101_arena_1080p.png (1080x1080, 1024 traj pts)
[V20 SUMMARY] seed=101 | Base(G=1,C=185,R=-0.833) -> Trained(G=1,C=75,R=-0.545,Clr=1.24) | Active=23 | GPU=3584.1 ms (0.438 ms/pstep)
```

## 4. 4-Seed Verification (`logs/run_v21_embodied_4seeds.txt`)
```text
=== SEED 101 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=1 | Collisions=185 | AvgReward=-0.833 | AvgClearance=1.11
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=26 | AvgReward=-0.558 | AvgClearance=1.65
[TOPOLOGY] Layers X4..X9: [6 | 37, 47, 59, 41 | 4] | Axons(to_in=157, internal=181) | RelayBias(0:91, +:14, mid:60, deep:19)
[VERIFY] Active=194 (stats=194) | LongAxons=338 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=101 | Base(G=1,C=185,R=-0.833) -> Trained(G=0,C=26,R=-0.558,Clr=1.65) | Active=194 | GPU=3611.6 ms (0.441 ms/pstep)
=== SEED 202 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=3 | Collisions=133 | AvgReward=-0.668 | AvgClearance=1.24
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=5 | AvgReward=-0.488 | AvgClearance=1.58
[TOPOLOGY] Layers X4..X9: [6 | 5, 8, 4, 5 | 4] | Axons(to_in=25, internal=6) | RelayBias(0:12, +:4, mid:6, deep:0)
[VERIFY] Active=32 (stats=32) | LongAxons=31 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=202 | Base(G=3,C=133,R=-0.668) -> Trained(G=0,C=5,R=-0.488,Clr=1.58) | Active=32 | GPU=3582.9 ms (0.437 ms/pstep)
=== SEED 303 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=4 | Collisions=118 | AvgReward=-0.496 | AvgClearance=1.27
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=0 | AvgReward=-0.570 | AvgClearance=2.17
[TOPOLOGY] Layers X4..X9: [6 | 39, 56, 61, 44 | 4] | Axons(to_in=162, internal=205) | RelayBias(0:66, +:4, mid:85, deep:45)
[VERIFY] Active=210 (stats=210) | LongAxons=367 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=303 | Base(G=4,C=118,R=-0.496) -> Trained(G=0,C=0,R=-0.570,Clr=2.17) | Active=210 | GPU=3580.4 ms (0.437 ms/pstep)
=== SEED 404 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=1 | Collisions=180 | AvgReward=-0.838 | AvgClearance=1.16
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=80 | AvgReward=-0.798 | AvgClearance=1.39
[TOPOLOGY] Layers X4..X9: [6 | 40, 52, 53, 46 | 4] | Axons(to_in=161, internal=190) | RelayBias(0:97, +:12, mid:67, deep:15)
[VERIFY] Active=201 (stats=201) | LongAxons=351 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=404 | Base(G=1,C=180,R=-0.838) -> Trained(G=0,C=80,R=-0.798,Clr=1.39) | Active=201 | GPU=3536.0 ms (0.432 ms/pstep)
```

## 5. Rendered Images (`logs/pictures/`)
- `logs/pictures/v21_embodied_s101_brain_1080p.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v21_embodied_s101_arena_1080p.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`
