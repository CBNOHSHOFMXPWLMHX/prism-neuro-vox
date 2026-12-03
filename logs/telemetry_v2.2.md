# PRISM-NEURO-VOX v2.2 Embodied SDF Arena Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 15:44 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --max 300 --seed 101 --verify --render-prefix logs/pictures/v22_embodied_s101 | tee logs/run_v22_embodied_s101.csv`
  2. `for S in 101 202 303 404; do echo "=== SEED $S ==="; RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --max 300 --seed $S --quiet-csv --verify | grep -E "BASELINE_UNTRAINED|FINAL_EMBODIED|TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V20 SUMMARY"; done | tee logs/run_v22_embodied_4seeds.txt`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/agent_env.spv`, `build/prism-neuro-vox`; updated `shaders/agent_env.comp`, `shaders/neuro_morpho.comp`, and `src/main_deploy.c` with `#include "neuro-vox.h"`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 101`) | Pre-Run (`4 seeds`) | Post-Run (`4 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1820 MB | — | 1840 MB |
| RAM `free` | 543 MB | — | 498 MB |
| RAM `available` | 1517 MB | — | 1497 MB |
| Swap `total` / `used` / `free` | 12543 / 4 / 12539 MB | — | 12543 / 4 / 12539 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 43.0°C (`43000` m°C) | 45.0°C (`45000` m°C) | +51.0°C (`835 MHz` sclk / `300 MHz` mclk / `1.17 V` vddgfx) |
| iGPU `amdgpu-pci-0008` (`edge`) | — | — | +54.0°C (`300 MHz` sclk) |
| CPU `k10temp-pci-00c3` (`temp1`) | — | — | +51.4°C |
| Power `fam15h_power-pci-00c4` | — | — | 39.51 W |

## 3. Seed `101` Run & Renders (`logs/run_v22_embodied_s101.csv`)
```text
[PRISM-NEURO-VOX v2.2 EMBODIED SDF] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=101 | steps=8192 | max=300
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=3 | Collisions=162 | AvgReward=-0.808 | AvgClearance=1.24
[BEFORE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=32 | Path= 59.5 | BoxArea=255.5 | Turn=81.0 rad | CenterSlalom=14 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=67 | Path= 53.8 | BoxArea=321.6 | Turn=155.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 1 | Cols=33 | Path= 58.7 | BoxArea=286.7 | Turn=73.0 rad | CenterSlalom=22 | -> WALL_GRINDER
  ep3: Goals= 1 | Cols=30 | Path= 59.0 | BoxArea=322.1 | Turn=84.9 rad | CenterSlalom= 0 | -> WALL_GRINDER
[RENDER ARENA 1080P] SAVED -> logs/pictures/v22_embodied_s101_arena_before_1080p.png (1080x1080, 1024 traj pts)
phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans
256,300,92.68,484,194,1600,0,0,-0.334,48,0.4226,0
512,299,92.70,609,320,1610,0,2,-0.060,48,0.4626,0
768,300,92.68,709,419,1622,2,4,+0.616,48,0.4916,0
1024,300,92.68,807,517,1635,1,0,+0.794,48,0.4640,0
1280,298,92.72,899,611,1643,1,1,+0.840,48,0.4220,0
1536,300,92.68,972,682,1672,0,4,-0.478,48,0.4586,0
1792,300,92.68,1043,753,1697,0,1,+0.294,48,0.4897,0
2048,300,92.68,1094,804,1729,0,4,+0.128,48,0.4635,0
2304,300,92.68,1142,852,1795,0,3,-0.353,48,0.4221,0
2560,300,92.68,1192,902,1840,0,0,-0.307,48,0.4491,0
2816,300,92.68,1378,1088,1689,0,2,-0.395,48,0.4764,0
3072,298,92.72,1533,1245,1606,2,0,+0.905,48,0.4810,0
3328,300,92.68,1628,1338,1621,0,8,-0.446,48,0.4266,0
3584,300,92.68,1696,1406,1625,0,0,-0.351,48,0.4418,0
3840,300,92.68,1752,1462,1663,0,0,-0.248,48,0.4920,0
4096,300,92.68,1815,1525,1660,1,0,+0.279,48,0.4652,0
4352,300,92.68,1870,1580,1632,1,1,+0.797,48,0.4737,0
4608,300,92.68,1926,1636,1625,1,3,+0.172,48,0.4235,0
4864,299,92.70,1983,1694,1597,1,1,+0.735,48,0.4676,0
5120,300,92.68,2039,1749,1575,1,1,+1.085,48,0.4694,0
5376,294,92.82,2091,1807,1548,1,4,+0.268,48,0.4395,0
5632,274,93.31,2091,1827,1452,1,18,-0.761,48,0.4172,0
5888,272,93.36,2091,1829,1439,2,0,+1.251,48,0.4144,0
6144,272,93.36,2091,1829,1442,1,8,-0.519,48,0.4546,0
6400,271,93.38,2091,1830,1431,2,1,+1.000,48,0.4677,0
6656,271,93.38,2091,1830,1443,0,2,+0.359,48,0.4167,0
6912,271,93.38,2091,1830,1443,1,1,+0.374,48,0.4161,0
7168,271,93.38,2091,1830,1446,1,0,+1.126,48,0.4778,0
7424,271,93.38,2091,1830,1452,1,4,-0.038,48,0.4670,0
7680,269,93.43,2091,1832,1441,0,1,-0.545,48,0.4618,0
7936,269,93.43,2091,1832,1442,1,4,+0.853,48,0.4511,0
8192,266,93.51,2091,1835,1432,1,4,+0.433,48,0.4147,0
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=11 | Collisions=100 | AvgReward=-0.052 | AvgClearance=1.32
[AFTER TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 3 | Cols=32 | Path= 91.1 | BoxArea=344.6 | Turn=51.3 rad | CenterSlalom=20 | -> WALL_GRINDER
  ep1: Goals= 5 | Cols=11 | Path= 95.6 | BoxArea=285.3 | Turn=26.3 rad | CenterSlalom=20 | -> DRIFTER
  ep2: Goals= 2 | Cols=33 | Path= 91.7 | BoxArea=318.0 | Turn=58.7 rad | CenterSlalom=37 | -> WALL_GRINDER
  ep3: Goals= 1 | Cols=24 | Path= 92.1 | BoxArea=332.1 | Turn=52.2 rad | CenterSlalom=10 | -> WALL_GRINDER
[TOPOLOGY] Layers X4..X9: [6 | 40, 62, 77, 77 | 4] | Axons(to_in=161, internal=303) | RelayBias(0:52, +:12, mid:66, deep:126)
[VERIFY] Active=266 (stats=266) | LongAxons=464 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v22_embodied_s101_brain_1080p.png | GPU=10.19 ms | Active=266
[RENDER ARENA 1080P] SAVED -> logs/pictures/v22_embodied_s101_arena_after_1080p.png (1080x1080, 1024 traj pts)
[V20 SUMMARY] seed=101 | Base(G=3,C=162,R=-0.808) -> Trained(G=11,C=100,R=-0.052,Clr=1.32) | Active=266 | GPU=3706.9 ms (0.452 ms/pstep)
```

## 4. 4-Seed Stress Test (`logs/run_v22_embodied_4seeds.txt`)
```text
=== SEED 101 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=3 | Collisions=162 | AvgReward=-0.808 | AvgClearance=1.24
[BEFORE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=32 | Path= 59.5 | BoxArea=255.5 | Turn=81.0 rad | CenterSlalom=14 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=67 | Path= 53.8 | BoxArea=321.6 | Turn=155.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 1 | Cols=33 | Path= 58.7 | BoxArea=286.7 | Turn=73.0 rad | CenterSlalom=22 | -> WALL_GRINDER
  ep3: Goals= 1 | Cols=30 | Path= 59.0 | BoxArea=322.1 | Turn=84.9 rad | CenterSlalom= 0 | -> WALL_GRINDER
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=13 | Collisions=63 | AvgReward=+0.332 | AvgClearance=1.24
[AFTER TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 3 | Cols=17 | Path= 96.4 | BoxArea=209.3 | Turn=53.1 rad | CenterSlalom=30 | -> WALL_GRINDER
  ep1: Goals= 4 | Cols=10 | Path= 96.4 | BoxArea=287.1 | Turn=43.9 rad | CenterSlalom=16 | -> DRIFTER
  ep2: Goals= 2 | Cols=19 | Path= 95.7 | BoxArea=230.4 | Turn=47.2 rad | CenterSlalom=21 | -> WALL_GRINDER
  ep3: Goals= 4 | Cols=17 | Path= 96.1 | BoxArea=235.7 | Turn=43.8 rad | CenterSlalom=13 | -> WALL_GRINDER
[TOPOLOGY] Layers X4..X9: [6 | 35, 46, 66, 65 | 4] | Axons(to_in=133, internal=233) | RelayBias(0:56, +:12, mid:63, deep:81)
[VERIFY] Active=222 (stats=222) | LongAxons=366 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=101 | Base(G=3,C=162,R=-0.808) -> Trained(G=13,C=63,R=+0.332,Clr=1.24) | Active=222 | GPU=3695.7 ms (0.451 ms/pstep)
=== SEED 202 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=2 | Collisions=132 | AvgReward=-0.739 | AvgClearance=1.30
[BEFORE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=28 | Path= 59.8 | BoxArea=322.5 | Turn=69.3 rad | CenterSlalom=12 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=35 | Path= 59.5 | BoxArea=361.3 | Turn=74.0 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=45 | Path= 57.3 | BoxArea=222.1 | Turn=99.6 rad | CenterSlalom=16 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=24 | Path= 59.8 | BoxArea=360.7 | Turn=69.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=20 | Collisions=13 | AvgReward=+0.937 | AvgClearance=1.47
[AFTER TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 4 | Cols= 7 | Path= 92.3 | BoxArea=210.3 | Turn=42.2 rad | CenterSlalom=61 | -> DRIFTER
  ep1: Goals= 5 | Cols= 2 | Path= 92.3 | BoxArea=223.2 | Turn=40.4 rad | CenterSlalom=41 | -> SLALOM_NAV
  ep2: Goals= 5 | Cols= 1 | Path= 93.3 | BoxArea=235.2 | Turn=36.4 rad | CenterSlalom=17 | -> SLALOM_NAV
  ep3: Goals= 6 | Cols= 3 | Path= 93.8 | BoxArea=243.8 | Turn=40.3 rad | CenterSlalom=15 | -> SLALOM_NAV
[TOPOLOGY] Layers X4..X9: [6 | 41, 57, 78, 79 | 4] | Axons(to_in=155, internal=305) | RelayBias(0:73, +:25, mid:55, deep:102)
[VERIFY] Active=265 (stats=265) | LongAxons=460 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=202 | Base(G=2,C=132,R=-0.739) -> Trained(G=20,C=13,R=+0.937,Clr=1.47) | Active=265 | GPU=3701.8 ms (0.452 ms/pstep)
=== SEED 303 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=3 | Collisions=141 | AvgReward=-0.613 | AvgClearance=1.27
[BEFORE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=18 | Path= 60.3 | BoxArea=322.8 | Turn=52.9 rad | CenterSlalom=14 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=16 | Path= 60.4 | BoxArea=359.9 | Turn=39.7 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 1 | Cols=50 | Path= 56.8 | BoxArea=321.4 | Turn=101.5 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=57 | Path= 57.1 | BoxArea=321.8 | Turn=163.4 rad | CenterSlalom= 0 | -> WALL_GRINDER
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=20 | Collisions=38 | AvgReward=+0.685 | AvgClearance=1.42
[AFTER TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 5 | Cols=16 | Path= 94.0 | BoxArea=268.7 | Turn=46.3 rad | CenterSlalom=31 | -> WALL_GRINDER
  ep1: Goals= 5 | Cols=11 | Path= 94.7 | BoxArea=268.4 | Turn=39.8 rad | CenterSlalom=17 | -> DRIFTER
  ep2: Goals= 5 | Cols= 4 | Path= 95.7 | BoxArea=194.3 | Turn=35.1 rad | CenterSlalom=19 | -> NAVIGATOR
  ep3: Goals= 5 | Cols= 7 | Path= 95.0 | BoxArea=291.4 | Turn=39.5 rad | CenterSlalom=18 | -> DRIFTER
[TOPOLOGY] Layers X4..X9: [6 | 40, 59, 74, 69 | 4] | Axons(to_in=157, internal=273) | RelayBias(0:64, +:28, mid:47, deep:103)
[VERIFY] Active=252 (stats=252) | LongAxons=430 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=303 | Base(G=3,C=141,R=-0.613) -> Trained(G=20,C=38,R=+0.685,Clr=1.42) | Active=252 | GPU=3679.2 ms (0.449 ms/pstep)
=== SEED 404 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=2 | Collisions=205 | AvgReward=-1.031 | AvgClearance=1.11
[BEFORE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=53 | Path= 56.8 | BoxArea=189.8 | Turn=119.9 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=46 | Path= 58.0 | BoxArea=350.3 | Turn=96.4 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=33 | Path= 58.3 | BoxArea=339.9 | Turn=76.8 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=73 | Path= 57.0 | BoxArea=134.0 | Turn=213.1 rad | CenterSlalom= 0 | -> WALL_GRINDER
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=8 | Collisions=44 | AvgReward=+0.187 | AvgClearance=1.49
[AFTER TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 3 | Cols=14 | Path= 93.3 | BoxArea=308.8 | Turn=41.4 rad | CenterSlalom=35 | -> WALL_GRINDER
  ep1: Goals= 3 | Cols=21 | Path= 90.5 | BoxArea=308.5 | Turn=39.5 rad | CenterSlalom=13 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols= 2 | Path= 95.8 | BoxArea=227.1 | Turn=26.6 rad | CenterSlalom=34 | -> EXPLORER
  ep3: Goals= 2 | Cols= 7 | Path= 95.5 | BoxArea=244.2 | Turn=29.0 rad | CenterSlalom=33 | -> DRIFTER
[TOPOLOGY] Layers X4..X9: [6 | 29, 43, 58, 55 | 4] | Axons(to_in=117, internal=185) | RelayBias(0:40, +:3, mid:46, deep:96)
[VERIFY] Active=195 (stats=195) | LongAxons=302 | NaN/Inf=0 | 100% PASS
[V20 SUMMARY] seed=404 | Base(G=2,C=205,R=-1.031) -> Trained(G=8,C=44,R=+0.187,Clr=1.49) | Active=195 | GPU=3606.2 ms (0.440 ms/pstep)
```

## 5. Rendered Images (`logs/pictures/`)
- `logs/pictures/v22_embodied_s101_brain_1080p.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v22_embodied_s101_arena_before_1080p.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`
- `logs/pictures/v22_embodied_s101_arena_after_1080p.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`

## 6. Seed `202` Render Run (`logs/run_v22_embodied_s202.txt`, `2026-12-03 15:53 +03:00`)
- **Command (`test/commands.md`):**
  `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --max 300 --seed 202 --quiet-csv --verify --render-prefix logs/pictures/v22_embodied_s202`
- **Thermal & Memory (`seed=202`):**
  - Pre-Run: RAM `total=3338`, `used=1797`, `free=552`, `available=1540` MB; dGPU `43.0°C` (`43000` m°C)
  - Post-Run: RAM `total=3338`, `used=1839`, `free=498`, `available=1498` MB; dGPU `amdgpu-pci-0100` `+46.0°C` (`sclk: 835 MHz`, `mclk: 300 MHz`, `vddgfx: 1.17 V`); iGPU `amdgpu-pci-0008` `+48.0°C`; CPU `k10temp-pci-00c3` `+44.5°C`; `fam15h_power-pci-00c4` `22.01 W`
```text
[PRISM-NEURO-VOX v2.2 EMBODIED SDF] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=202 | steps=8192 | max=300
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=2 | Collisions=132 | AvgReward=-0.739 | AvgClearance=1.30
[BEFORE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=28 | Path= 59.8 | BoxArea=322.5 | Turn=69.3 rad | CenterSlalom=12 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=35 | Path= 59.5 | BoxArea=361.3 | Turn=74.0 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=45 | Path= 57.3 | BoxArea=222.1 | Turn=99.6 rad | CenterSlalom=16 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=24 | Path= 59.8 | BoxArea=360.7 | Turn=69.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
[RENDER ARENA 1080P] SAVED -> logs/pictures/v22_embodied_s202_arena_before_1080p.png (1080x1080, 1024 traj pts)
[FINAL_EMBODIED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=16 | Collisions=143 | AvgReward=+0.134 | AvgClearance=1.38
[AFTER TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 3 | Cols=44 | Path= 90.8 | BoxArea=317.8 | Turn=61.4 rad | CenterSlalom=34 | -> WALL_GRINDER
  ep1: Goals= 5 | Cols=24 | Path= 94.2 | BoxArea=316.8 | Turn=45.8 rad | CenterSlalom=38 | -> WALL_GRINDER
  ep2: Goals= 4 | Cols=55 | Path= 87.4 | BoxArea=321.6 | Turn=100.6 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep3: Goals= 4 | Cols=20 | Path= 93.1 | BoxArea=309.2 | Turn=37.0 rad | CenterSlalom=29 | -> WALL_GRINDER
[TOPOLOGY] Layers X4..X9: [6 | 42, 61, 74, 70 | 4] | Axons(to_in=164, internal=280) | RelayBias(0:71, +:16, mid:52, deep:108)
[VERIFY] Active=257 (stats=257) | LongAxons=444 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v22_embodied_s202_brain_1080p.png | GPU=10.15 ms | Active=257
[RENDER ARENA 1080P] SAVED -> logs/pictures/v22_embodied_s202_arena_after_1080p.png (1080x1080, 1024 traj pts)
[V20 SUMMARY] seed=202 | Base(G=2,C=132,R=-0.739) -> Trained(G=16,C=143,R=+0.134,Clr=1.38) | Active=257 | GPU=3728.5 ms (0.455 ms/pstep)
```
- `logs/pictures/v22_embodied_s202_brain_1080p.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v22_embodied_s202_arena_before_1080p.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`
- `logs/pictures/v22_embodied_s202_arena_after_1080p.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`
