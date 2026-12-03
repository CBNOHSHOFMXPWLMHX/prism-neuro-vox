# PRISM-NEURO-VOX v2.3 Embodied Surgery Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 16:01 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --rec-steps 4096 --max 300 --seed 202 --lesion-pct 35 --lesion-mode focal --verify --render-prefix logs/pictures/v23_surgery_s202 | tee logs/run_v23_surgery_s202.csv`
  2. `for S in 101 202 303 404; do echo "=== SEED $S ==="; RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 8192 --rec-steps 4096 --max 300 --seed $S --lesion-pct 35 --lesion-mode focal --quiet-csv --verify | grep -E "BASELINE_UNTRAINED|STAGE1_HEALTHY|POST_STROKE|STAGE2_HEALED|LESION|TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V23 SUMMARY"; done | tee logs/run_v23_surgery_4seeds.txt`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/agent_env.spv`, `build/prism-neuro-vox`; updated `shaders/agent_env.comp` and `src/main_deploy.c` with `#include "neuro-vox.h"`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 202`) | Pre-Run (`4 seeds`) | Post-Run (`4 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1863 MB | — | 1930 MB |
| RAM `free` | 460 MB | — | 350 MB |
| RAM `available` | 1474 MB | — | 1407 MB |
| Swap `total` / `used` / `free` | 12543 / 4 / 12539 MB | — | 12543 / 4 / 12539 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 43.0°C (`43000` m°C) | 45.0°C (`45000` m°C) | +53.0°C (`835 MHz` sclk / `300 MHz` mclk / `1.17 V` vddgfx) |
| iGPU `amdgpu-pci-0008` (`edge`) | — | — | +51.0°C (`300 MHz` sclk) |
| CPU `k10temp-pci-00c3` (`temp1`) | — | — | +51.0°C |
| Power `fam15h_power-pci-00c4` | — | — | 26.21 W |

## 3. Seed `202` Surgery & 6x 1080p Renders (`logs/run_v23_surgery_s202.csv`)
```text
[PRISM-NEURO-VOX v2.3 EMBODIED SURGERY] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=202 | steps=8192+4096 | lesion=35%(focal)
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=2 | Collisions=132 | AvgReward=-1.037 | AvgClearance=1.30
[BASELINE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=28 | Path= 59.8 | BoxArea=322.5 | Turn=69.3 rad | CenterSlalom=12 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=35 | Path= 59.5 | BoxArea=361.3 | Turn=74.0 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=45 | Path= 57.3 | BoxArea=222.1 | Turn=99.6 rad | CenterSlalom=16 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=24 | Path= 59.8 | BoxArea=360.7 | Turn=69.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
stage,phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans
1_TRAIN,256,300,92.68,502,212,1604,0,6,-0.464,48,0.4686,0
1_TRAIN,512,300,92.68,646,356,1631,1,0,+0.644,48,0.4682,0
1_TRAIN,768,300,92.68,746,456,1631,0,5,-0.660,48,0.4237,0
1_TRAIN,1024,299,92.70,825,536,1667,0,0,+0.356,48,0.4436,0
1_TRAIN,1280,300,92.68,900,610,1753,0,0,-0.009,48,0.4804,0
1_TRAIN,1536,300,92.68,963,673,1826,0,0,+0.021,48,0.4748,0
1_TRAIN,1792,300,92.68,1028,738,1891,0,0,+0.054,48,0.4279,0
1_TRAIN,2048,299,92.70,1111,822,1833,0,0,-0.063,48,0.4444,0
1_TRAIN,2304,300,92.68,1198,908,1818,0,1,-0.419,48,0.4852,0
1_TRAIN,2560,299,92.70,1274,985,1784,1,0,+0.224,48,0.4735,0
1_TRAIN,2816,300,92.68,1341,1051,1788,0,0,+0.007,48,0.4515,0
1_TRAIN,3072,299,92.70,1399,1110,1782,1,0,+0.405,48,0.4223,0
1_TRAIN,3328,300,92.68,1459,1169,1769,1,0,+0.515,48,0.4809,0
1_TRAIN,3584,300,92.68,1523,1233,1744,2,6,+0.675,48,0.4664,0
1_TRAIN,3840,300,92.68,1582,1292,1677,0,10,-1.011,48,0.4479,0
1_TRAIN,4096,299,92.70,1642,1353,1661,0,0,+0.395,48,0.4241,0
1_TRAIN,4352,300,92.68,1695,1405,1646,2,0,+1.589,48,0.4654,0
1_TRAIN,4608,300,92.68,1748,1458,1606,1,0,+1.121,48,0.4756,0
1_TRAIN,4864,299,92.70,1804,1515,1599,1,1,+0.252,48,0.4516,0
1_TRAIN,5120,300,92.68,1854,1564,1586,2,0,+1.505,48,0.4215,0
1_TRAIN,5376,286,93.02,1897,1621,1486,1,4,+0.313,48,0.4592,0
1_TRAIN,5632,274,93.31,1897,1633,1433,1,1,+0.539,48,0.4500,0
1_TRAIN,5888,242,94.09,1897,1665,1206,0,4,-0.481,48,0.4706,0
1_TRAIN,6144,217,94.70,1897,1690,1029,0,16,-1.817,48,0.4228,0
1_TRAIN,6400,205,95.00,1897,1702,967,0,0,+0.278,48,0.4300,0
1_TRAIN,6656,205,95.00,1897,1702,977,0,0,+0.219,48,0.4705,0
1_TRAIN,6912,205,95.00,1897,1702,979,0,0,+0.471,48,0.4680,0
1_TRAIN,7168,191,95.34,1897,1716,904,0,2,-0.068,48,0.4380,0
1_TRAIN,7424,166,95.95,1897,1741,792,0,7,-0.842,49,0.4166,0
1_TRAIN,7680,159,96.12,1897,1748,756,0,4,-0.557,49,0.4679,0
1_TRAIN,7936,159,96.12,1897,1748,756,0,6,-0.976,49,0.4858,0
1_TRAIN,8192,130,96.83,1897,1777,572,0,2,-0.668,49,0.4452,0
[STAGE1_HEALTHY] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=4 | Collisions=14 | AvgReward=+0.016 | AvgClearance=1.68
[HEALTHY TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols= 1 | Path= 32.2 | BoxArea=280.4 | Turn=9.2 rad | CenterSlalom= 0 | -> EXPLORER
  ep1: Goals= 0 | Cols= 2 | Path= 31.6 | BoxArea=264.1 | Turn=10.6 rad | CenterSlalom= 0 | -> EXPLORER
  ep2: Goals= 2 | Cols=10 | Path= 32.9 | BoxArea=241.0 | Turn=53.9 rad | CenterSlalom= 0 | -> DRIFTER
  ep3: Goals= 2 | Cols= 1 | Path= 33.1 | BoxArea=277.4 | Turn=9.5 rad | CenterSlalom= 0 | -> NAVIGATOR
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 22, 27, 40, 31 | 4] | Axons(to_in=71, internal=111) | RelayBias(0:76, +:5, mid:24, deep:15)
[VERIFY STAGE1] Active=130 (stats=130) | LongAxons=182 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v23_surgery_s202_1_healthy_brain.png | GPU=9.74 ms | Active=130
[RENDER ARENA 1080P] SAVED -> logs/pictures/v23_surgery_s202_1_healthy_arena.png (1080x1080, 1024 traj pts)
[LESION] Mode=FOCAL_STROKE | Ablated=42/120 relays (35.0%) -> Centroid O(0) | Crater X5..X8=[11,13,12,6] | ActiveNow=88
[POST_STROKE] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=55 | AvgReward=-0.540 | AvgClearance=1.26
[POST_STROKE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=16 | Path= 33.8 | BoxArea= 29.3 | Turn=86.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=11 | Path= 33.9 | BoxArea= 25.8 | Turn=58.5 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=17 | Path= 33.8 | BoxArea= 48.4 | Turn=88.5 rad | CenterSlalom= 8 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=11 | Path= 33.9 | BoxArea= 24.7 | Turn=57.2 rad | CenterSlalom= 0 | -> SPIN_TRAP
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v23_surgery_s202_2_crater_brain.png | GPU=9.63 ms | Active=88
[RENDER ARENA 1080P] SAVED -> logs/pictures/v23_surgery_s202_2_crater_arena.png (1080x1080, 1024 traj pts)
2_RECOVER,8448,299,92.70,2251,1962,1470,0,0,-0.417,48,0.4487,0
2_RECOVER,8704,300,92.68,2357,2067,1506,0,0,-0.004,48,0.4769,0
2_RECOVER,8960,299,92.70,2436,2147,1509,2,0,+0.861,48,0.4761,0
2_RECOVER,9216,300,92.68,2499,2209,1519,1,4,+0.194,48,0.4214,0
2_RECOVER,9472,300,92.68,2552,2262,1535,1,2,-0.053,48,0.4488,0
2_RECOVER,9728,300,92.68,2610,2320,1553,2,0,+1.115,48,0.4871,0
2_RECOVER,9984,300,92.68,2667,2377,1556,0,0,+0.445,48,0.4688,0
2_RECOVER,10240,300,92.68,2724,2434,1561,0,7,-0.494,48,0.4270,0
2_RECOVER,10496,300,92.68,2776,2486,1540,1,2,+0.600,48,0.4417,0
2_RECOVER,10752,300,92.68,2831,2541,1525,1,12,-1.129,48,0.4864,0
2_RECOVER,11008,276,93.26,2851,2585,1410,0,15,-1.271,48,0.4872,0
2_RECOVER,11264,265,93.53,2851,2596,1330,1,4,+0.175,48,0.4205,0
2_RECOVER,11520,265,93.53,2851,2596,1333,1,0,+0.748,48,0.4278,0
2_RECOVER,11776,264,93.55,2851,2597,1325,1,0,+0.735,48,0.4380,0
2_RECOVER,12032,240,94.14,2851,2621,1195,1,2,+0.425,48,0.4722,0
2_RECOVER,12288,238,94.19,2851,2623,1181,1,5,+0.245,48,0.4507,0
[STAGE2_HEALED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=13 | Collisions=53 | AvgReward=+0.210 | AvgClearance=1.38
[HEALED TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 4 | Cols=11 | Path= 70.2 | BoxArea=278.6 | Turn=41.6 rad | CenterSlalom=29 | -> DRIFTER
  ep1: Goals= 3 | Cols=18 | Path= 69.4 | BoxArea=255.4 | Turn=57.3 rad | CenterSlalom=39 | -> WALL_GRINDER
  ep2: Goals= 3 | Cols=11 | Path= 71.5 | BoxArea=273.6 | Turn=34.1 rad | CenterSlalom=35 | -> DRIFTER
  ep3: Goals= 3 | Cols=13 | Path= 70.7 | BoxArea=252.6 | Turn=38.6 rad | CenterSlalom=25 | -> WALL_GRINDER
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 36, 48, 73, 71 | 4] | Axons(to_in=139, internal=246) | RelayBias(0:77, +:15, mid:64, deep:72) | CraterRefilled=34/42 (81.0%)
[VERIFY STAGE2] Active=238 (stats=238) | LongAxons=385 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v23_surgery_s202_3_healed_brain.png | GPU=10.06 ms | Active=238
[RENDER ARENA 1080P] SAVED -> logs/pictures/v23_surgery_s202_3_healed_arena.png (1080x1080, 1024 traj pts)
[V23 SUMMARY] seed=202 | Base(G=2,C=132) -> Healthy(G=4,C=14,R=+0.016,Clr=1.68) -> Stroke-42(G=0,C=55,R=-0.540) -> Healed(G=13,C=53,R=+0.210,Clr=1.38,Refill=34/42) | GPU=3705.2+1865.5 ms
```

## 4. 4-Seed Stress Test (`logs/run_v23_surgery_4seeds.txt`)
```text
=== SEED 101 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=3 | Collisions=162 | AvgReward=-1.121 | AvgClearance=1.24
[BASELINE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=32 | Path= 59.5 | BoxArea=255.5 | Turn=81.0 rad | CenterSlalom=14 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=67 | Path= 53.8 | BoxArea=321.6 | Turn=155.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 1 | Cols=33 | Path= 58.7 | BoxArea=286.7 | Turn=73.0 rad | CenterSlalom=22 | -> WALL_GRINDER
  ep3: Goals= 1 | Cols=30 | Path= 59.0 | BoxArea=322.1 | Turn=84.9 rad | CenterSlalom= 0 | -> WALL_GRINDER
[STAGE1_HEALTHY] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=11 | Collisions=91 | AvgReward=-0.068 | AvgClearance=1.24
[HEALTHY TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 2 | Cols=31 | Path= 68.6 | BoxArea=191.9 | Turn=83.7 rad | CenterSlalom=82 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=22 | Path= 69.6 | BoxArea=287.9 | Turn=89.1 rad | CenterSlalom=20 | -> WALL_GRINDER
  ep2: Goals= 3 | Cols=20 | Path= 69.0 | BoxArea=305.4 | Turn=86.9 rad | CenterSlalom=10 | -> WALL_GRINDER
  ep3: Goals= 4 | Cols=18 | Path= 72.5 | BoxArea=266.6 | Turn=66.1 rad | CenterSlalom=25 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 42, 61, 79, 79 | 4] | Axons(to_in=174, internal=308) | RelayBias(0:51, +:7, mid:58, deep:145)
[VERIFY STAGE1] Active=271 (stats=271) | LongAxons=482 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=91/261 relays (34.9%) -> Centroid O(0) | Crater X5..X8=[18,28,27,18] | ActiveNow=180
[POST_STROKE] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=19 | AvgReward=-0.557 | AvgClearance=1.53
[POST_STROKE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols= 1 | Path= 71.6 | BoxArea=  6.2 | Turn=60.4 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols= 1 | Path= 71.4 | BoxArea=  5.8 | Turn=60.9 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols= 1 | Path= 71.5 | BoxArea=  6.1 | Turn=60.9 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=16 | Path= 70.0 | BoxArea=  9.4 | Turn=78.5 rad | CenterSlalom= 0 | -> SPIN_TRAP
[STAGE2_HEALED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=12 | Collisions=46 | AvgReward=+0.270 | AvgClearance=1.46
[HEALED TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 3 | Cols= 4 | Path= 44.4 | BoxArea=171.1 | Turn=37.5 rad | CenterSlalom=20 | -> NAVIGATOR
  ep1: Goals= 4 | Cols=16 | Path= 44.9 | BoxArea=150.3 | Turn=82.7 rad | CenterSlalom=46 | -> WALL_GRINDER
  ep2: Goals= 2 | Cols=22 | Path= 42.2 | BoxArea=220.5 | Turn=108.7 rad | CenterSlalom=36 | -> WALL_GRINDER
  ep3: Goals= 3 | Cols= 4 | Path= 45.9 | BoxArea=234.7 | Turn=44.7 rad | CenterSlalom= 0 | -> NAVIGATOR
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 42, 62, 78, 75 | 4] | Axons(to_in=162, internal=297) | RelayBias(0:56, +:8, mid:65, deep:128) | CraterRefilled=88/91 (96.7%)
[VERIFY STAGE2] Active=267 (stats=267) | LongAxons=459 | NaN/Inf=0 | 100% PASS
[V23 SUMMARY] seed=101 | Base(G=3,C=162) -> Healthy(G=11,C=91,R=-0.068,Clr=1.24) -> Stroke-91(G=0,C=19,R=-0.557) -> Healed(G=12,C=46,R=+0.270,Clr=1.46,Refill=88/91) | GPU=3722.1+1857.1 ms
=== SEED 202 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=2 | Collisions=132 | AvgReward=-1.037 | AvgClearance=1.30
[BASELINE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=28 | Path= 59.8 | BoxArea=322.5 | Turn=69.3 rad | CenterSlalom=12 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=35 | Path= 59.5 | BoxArea=361.3 | Turn=74.0 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=45 | Path= 57.3 | BoxArea=222.1 | Turn=99.6 rad | CenterSlalom=16 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=24 | Path= 59.8 | BoxArea=360.7 | Turn=69.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
[STAGE1_HEALTHY] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=15 | Collisions=38 | AvgReward=+0.326 | AvgClearance=1.43
[HEALTHY TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 3 | Cols= 6 | Path= 78.9 | BoxArea=241.7 | Turn=36.8 rad | CenterSlalom=17 | -> DRIFTER
  ep1: Goals= 5 | Cols=17 | Path= 75.7 | BoxArea=254.2 | Turn=53.4 rad | CenterSlalom=25 | -> WALL_GRINDER
  ep2: Goals= 3 | Cols= 9 | Path= 78.3 | BoxArea=282.8 | Turn=42.8 rad | CenterSlalom=34 | -> DRIFTER
  ep3: Goals= 4 | Cols= 6 | Path= 77.3 | BoxArea=296.2 | Turn=37.7 rad | CenterSlalom=16 | -> DRIFTER
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 40, 58, 77, 74 | 4] | Axons(to_in=160, internal=285) | RelayBias(0:72, +:17, mid:45, deep:115)
[VERIFY STAGE1] Active=259 (stats=259) | LongAxons=445 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=87/249 relays (34.9%) -> Centroid O(0) | Crater X5..X8=[17,26,26,18] | ActiveNow=172
[POST_STROKE] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=22 | AvgReward=-0.426 | AvgClearance=1.45
[POST_STROKE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols= 8 | Path= 76.4 | BoxArea= 14.2 | Turn=64.6 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols= 6 | Path= 76.6 | BoxArea= 14.0 | Turn=64.2 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols= 4 | Path= 76.4 | BoxArea= 15.9 | Turn=60.5 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols= 4 | Path= 76.5 | BoxArea= 14.7 | Turn=61.6 rad | CenterSlalom= 0 | -> SPIN_TRAP
[STAGE2_HEALED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=8 | Collisions=57 | AvgReward=+0.014 | AvgClearance=1.26
[HEALED TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 2 | Cols=17 | Path= 42.6 | BoxArea=180.9 | Turn=90.5 rad | CenterSlalom=106 | -> WALL_GRINDER
  ep1: Goals= 3 | Cols= 1 | Path= 49.1 | BoxArea=257.1 | Turn=31.1 rad | CenterSlalom=22 | -> SLALOM_NAV
  ep2: Goals= 1 | Cols=19 | Path= 47.7 | BoxArea=220.5 | Turn=103.2 rad | CenterSlalom=108 | -> WALL_GRINDER
  ep3: Goals= 2 | Cols=20 | Path= 44.4 | BoxArea=218.0 | Turn=105.5 rad | CenterSlalom=24 | -> WALL_GRINDER
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 42, 59, 67, 67 | 4] | Axons(to_in=159, internal=258) | RelayBias(0:92, +:29, mid:54, deep:60) | CraterRefilled=81/87 (93.1%)
[VERIFY STAGE2] Active=245 (stats=245) | LongAxons=417 | NaN/Inf=0 | 100% PASS
[V23 SUMMARY] seed=202 | Base(G=2,C=132) -> Healthy(G=15,C=38,R=+0.326,Clr=1.43) -> Stroke-87(G=0,C=22,R=-0.426) -> Healed(G=8,C=57,R=+0.014,Clr=1.26,Refill=81/87) | GPU=3670.3+1854.9 ms
=== SEED 303 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=3 | Collisions=141 | AvgReward=-0.904 | AvgClearance=1.27
[BASELINE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=18 | Path= 60.3 | BoxArea=322.8 | Turn=52.9 rad | CenterSlalom=14 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=16 | Path= 60.4 | BoxArea=359.9 | Turn=39.7 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 1 | Cols=50 | Path= 56.8 | BoxArea=321.4 | Turn=101.5 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=57 | Path= 57.1 | BoxArea=321.8 | Turn=163.4 rad | CenterSlalom= 0 | -> WALL_GRINDER
[STAGE1_HEALTHY] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=13 | Collisions=50 | AvgReward=+0.008 | AvgClearance=1.42
[HEALTHY TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 4 | Cols=13 | Path= 88.3 | BoxArea=317.2 | Turn=46.4 rad | CenterSlalom= 4 | -> WALL_GRINDER
  ep1: Goals= 1 | Cols=19 | Path= 83.7 | BoxArea=137.3 | Turn=49.5 rad | CenterSlalom=23 | -> WALL_GRINDER
  ep2: Goals= 3 | Cols=14 | Path= 88.8 | BoxArea=294.3 | Turn=54.1 rad | CenterSlalom=19 | -> WALL_GRINDER
  ep3: Goals= 5 | Cols= 4 | Path= 90.6 | BoxArea=287.5 | Turn=36.9 rad | CenterSlalom=16 | -> NAVIGATOR
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 33, 51, 74, 75 | 4] | Axons(to_in=139, internal=246) | RelayBias(0:63, +:5, mid:53, deep:112)
[VERIFY STAGE1] Active=243 (stats=243) | LongAxons=385 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=82/233 relays (35.2%) -> Centroid O(0) | Crater X5..X8=[15,24,25,18] | ActiveNow=161
[POST_STROKE] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=44 | AvgReward=-0.800 | AvgClearance=1.36
[POST_STROKE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=10 | Path= 92.3 | BoxArea= 22.4 | Turn=60.7 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols= 5 | Path= 93.7 | BoxArea= 15.3 | Turn=57.8 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols= 4 | Path= 93.5 | BoxArea= 15.0 | Turn=51.6 rad | CenterSlalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=25 | Path= 89.5 | BoxArea= 17.0 | Turn=74.9 rad | CenterSlalom= 0 | -> SPIN_TRAP
[STAGE2_HEALED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=1 | Collisions=141 | AvgReward=-1.252 | AvgClearance=1.14
[HEALED TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=40 | Path= 54.5 | BoxArea=117.3 | Turn=178.9 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=29 | Path= 55.0 | BoxArea= 83.5 | Turn=132.0 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=32 | Path= 50.3 | BoxArea=321.6 | Turn=121.2 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=40 | Path= 49.6 | BoxArea=287.3 | Turn=160.6 rad | CenterSlalom=20 | -> WALL_GRINDER
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 40, 59, 76, 73 | 4] | Axons(to_in=159, internal=294) | RelayBias(0:58, +:25, mid:59, deep:106) | CraterRefilled=79/82 (96.3%)
[VERIFY STAGE2] Active=258 (stats=258) | LongAxons=453 | NaN/Inf=0 | 100% PASS
[V23 SUMMARY] seed=303 | Base(G=3,C=141) -> Healthy(G=13,C=50,R=+0.008,Clr=1.42) -> Stroke-82(G=0,C=44,R=-0.800) -> Healed(G=1,C=141,R=-1.252,Clr=1.14,Refill=79/82) | GPU=3598.4+1776.2 ms
=== SEED 404 ===
[BASELINE_UNTRAINED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=2 | Collisions=205 | AvgReward=-1.445 | AvgClearance=1.11
[BASELINE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=53 | Path= 56.8 | BoxArea=189.8 | Turn=119.9 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=46 | Path= 58.0 | BoxArea=350.3 | Turn=96.4 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=33 | Path= 58.3 | BoxArea=339.9 | Turn=76.8 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=73 | Path= 57.0 | BoxArea=134.0 | Turn=213.1 rad | CenterSlalom= 0 | -> WALL_GRINDER
[STAGE1_HEALTHY] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=6 | Collisions=17 | AvgReward=+0.304 | AvgClearance=1.66
[HEALTHY TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 2 | Cols= 4 | Path= 58.1 | BoxArea=284.8 | Turn=18.2 rad | CenterSlalom= 0 | -> NAVIGATOR
  ep1: Goals= 2 | Cols= 2 | Path= 58.5 | BoxArea=269.4 | Turn=13.6 rad | CenterSlalom= 0 | -> NAVIGATOR
  ep2: Goals= 1 | Cols= 5 | Path= 58.5 | BoxArea=265.9 | Turn=21.5 rad | CenterSlalom= 0 | -> NAVIGATOR
  ep3: Goals= 1 | Cols= 6 | Path= 58.2 | BoxArea=268.0 | Turn=23.1 rad | CenterSlalom= 0 | -> DRIFTER
[TOPOLOGY STAGE1] Layers X4..X9: [6 | 29, 46, 71, 65 | 4] | Axons(to_in=124, internal=238) | RelayBias(0:69, +:28, mid:58, deep:56)
[VERIFY STAGE1] Active=221 (stats=221) | LongAxons=362 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=74/211 relays (35.1%) -> Centroid O(0) | Crater X5..X8=[11,23,24,16] | ActiveNow=147
[POST_STROKE] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=0 | Collisions=111 | AvgReward=-0.825 | AvgClearance=1.25
[POST_STROKE TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=28 | Path= 62.2 | BoxArea=283.3 | Turn=72.8 rad | CenterSlalom=28 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=17 | Path= 64.5 | BoxArea=186.1 | Turn=46.0 rad | CenterSlalom=31 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=51 | Path= 59.5 | BoxArea=202.0 | Turn=106.4 rad | CenterSlalom=14 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=15 | Path= 63.9 | BoxArea=191.4 | Turn=39.7 rad | CenterSlalom=34 | -> WALL_GRINDER
[STAGE2_HEALED] Frozen 4-Ep Eval (1024 steps, lr=0, eps=0) | Goals=4 | Collisions=51 | AvgReward=-0.215 | AvgClearance=1.50
[HEALED TRAJ AUDIT] Per-episode geometry forensics (256 phys steps/ep):
  ep0: Goals= 2 | Cols=18 | Path= 56.9 | BoxArea=322.1 | Turn=101.1 rad | CenterSlalom= 0 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=10 | Path= 63.2 | BoxArea=339.2 | Turn=37.5 rad | CenterSlalom= 0 | -> DRIFTER
  ep2: Goals= 0 | Cols=10 | Path= 62.5 | BoxArea=322.2 | Turn=39.4 rad | CenterSlalom= 0 | -> DRIFTER
  ep3: Goals= 0 | Cols=13 | Path= 57.9 | BoxArea=323.2 | Turn=59.3 rad | CenterSlalom= 0 | -> WALL_GRINDER
[TOPOLOGY STAGE2] Layers X4..X9: [6 | 41, 59, 79, 78 | 4] | Axons(to_in=152, internal=306) | RelayBias(0:82, +:11, mid:73, deep:91) | CraterRefilled=70/74 (94.6%)
[VERIFY STAGE2] Active=267 (stats=267) | LongAxons=458 | NaN/Inf=0 | 100% PASS
[V23 SUMMARY] seed=404 | Base(G=2,C=205) -> Healthy(G=6,C=17,R=+0.304,Clr=1.66) -> Stroke-74(G=0,C=111,R=-0.825) -> Healed(G=4,C=51,R=-0.215,Clr=1.50,Refill=70/74) | GPU=3713.2+1857.8 ms
```

## 5. Rendered Images (`logs/pictures/`)
- `logs/pictures/v23_surgery_s202_1_healthy_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v23_surgery_s202_1_healthy_arena.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`
- `logs/pictures/v23_surgery_s202_2_crater_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v23_surgery_s202_2_crater_arena.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`
- `logs/pictures/v23_surgery_s202_3_healed_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v23_surgery_s202_3_healed_arena.png`: `1080 x 1080`, 8-bit/color RGB, `3,4M`
