# PRISM-NEURO-VOX v3.1 3D Horizon-Pitch Flight Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 16:36 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed 202 --verify --render-prefix logs/pictures/v31_flight3d_s202 | tee logs/run_v31_flight3d_s202.csv`
  2. `for S in 101 202 303 404; do echo "=== SEED $S ==="; RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed $S --quiet-csv --verify | grep -E "BASELINE_3D|TRAINED_3D|3D TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V30 SUMMARY"; done | tee logs/run_v31_flight3d_4seeds.txt`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/agent_env.spv`, `build/prism-neuro-vox`; patched `shaders/agent_env.comp`, `shaders/neuro_step_lds.comp`, `shaders/neuro_morpho.comp`, and `src/main_deploy.c` per `test/src/fragments.c`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 202`) | Pre-Run (`4 seeds`) | Post-Run (`4 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1877 MB | — | 1954 MB |
| RAM `free` | 357 MB | — | 261 MB |
| RAM `available` | 1460 MB | — | 1383 MB |
| Swap `total` / `used` / `free` | 12543 / 4 / 12539 MB | — | 12543 / 4 / 12539 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 41.0°C (`41000` m°C) | 43.0°C (`43000` m°C) | +52.0°C (`835 MHz` sclk / `300 MHz` mclk / `1.17 V` vddgfx) |
| iGPU `amdgpu-pci-0008` (`edge`) | — | — | +53.0°C (`300 MHz` sclk) |
| CPU `k10temp-pci-00c3` (`temp1`) | — | — | +51.6°C |
| Power `fam15h_power-pci-00c4` | — | — | 39.16 W |

## 3. Seed `202` 3D Flight Run & Renders (`logs/run_v31_flight3d_s202.csv`)
```text
[PRISM-NEURO-VOX v3.0 3D DYNAMIC FLIGHT] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=202 | steps=10240+0 | max=320
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=142 (DynAst=0) | AvgReward=-1.162 | AvgClr=1.24
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=28(S:28,D: 0) | Path3D= 64.1 | ZSpan= 0.1 | Vol3D=    19 | Slalom= 0 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols=44(S:44,D: 0) | Path3D= 62.6 | ZSpan= 0.1 | Vol3D=    20 | Slalom=22 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=57(S:57,D: 0) | Path3D= 63.4 | ZSpan= 0.1 | Vol3D=    19 | Slalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=13(S:13,D: 0) | Path3D= 64.1 | ZSpan= 0.1 | Vol3D=    20 | Slalom=17 | -> SPIN_TRAP
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v31_flight3d_s202_0_before_flight3d.png (1920x1080, 1024 pts)
stage,phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans
1_FLIGHT3D,256,320,92.19,504,199,1652,0,1,+0.313,48,0.4526,0
1_FLIGHT3D,512,320,92.19,629,324,1677,0,0,-0.034,48,0.4718,0
1_FLIGHT3D,768,320,92.19,728,423,1774,0,0,+0.164,48,0.5195,0
1_FLIGHT3D,1024,320,92.19,813,508,1791,0,0,+0.211,48,0.4930,0
1_FLIGHT3D,1280,320,92.19,885,580,1798,0,0,-0.304,48,0.4805,0
1_FLIGHT3D,1536,319,92.21,944,640,1824,0,0,-0.096,48,0.5331,0
1_FLIGHT3D,1792,320,92.19,1014,709,1852,0,0,-0.293,48,0.4689,0
1_FLIGHT3D,2048,320,92.19,1086,781,1853,0,6,-0.884,48,0.4545,0
1_FLIGHT3D,2304,320,92.19,1162,857,1835,1,2,+0.104,48,0.5216,0
1_FLIGHT3D,2560,320,92.19,1241,936,1827,0,2,+0.011,48,0.4917,0
1_FLIGHT3D,2816,319,92.21,1317,1013,1812,0,6,-0.770,48,0.4584,0
1_FLIGHT3D,3072,320,92.19,1392,1087,1772,1,6,-0.769,48,0.4993,0
1_FLIGHT3D,3328,319,92.21,1469,1165,1766,0,7,-0.300,48,0.4923,0
1_FLIGHT3D,3584,320,92.19,1551,1246,1724,0,11,-0.825,48,0.4666,0
1_FLIGHT3D,3840,320,92.19,1629,1324,1708,1,1,+0.387,48,0.4859,0
1_FLIGHT3D,4096,320,92.19,1699,1394,1694,1,2,+0.827,48,0.5266,0
1_FLIGHT3D,4352,319,92.21,1754,1450,1679,0,0,-0.181,48,0.4704,0
1_FLIGHT3D,4608,320,92.19,1841,1536,1669,1,2,+0.663,48,0.4903,0
1_FLIGHT3D,4864,320,92.19,1923,1618,1654,0,4,-0.076,48,0.5160,0
1_FLIGHT3D,5120,320,92.19,1994,1689,1680,0,0,+0.143,48,0.4541,0
1_FLIGHT3D,5376,320,92.19,2066,1761,1671,0,0,-0.450,48,0.5051,0
1_FLIGHT3D,5632,320,92.19,2126,1821,1665,0,0,-0.106,48,0.5024,0
1_FLIGHT3D,5888,320,92.19,2188,1883,1663,0,0,-0.194,48,0.4707,0
1_FLIGHT3D,6144,320,92.19,2259,1954,1674,0,0,-0.250,48,0.4872,0
1_FLIGHT3D,6400,320,92.19,2333,2028,1685,0,1,+0.185,48,0.5141,0
1_FLIGHT3D,6656,320,92.19,2393,2088,1694,0,0,-0.189,48,0.4682,0
1_FLIGHT3D,6912,290,92.92,2393,2118,1547,0,0,-0.172,48,0.4591,0
1_FLIGHT3D,7168,290,92.92,2393,2118,1550,0,0,-0.080,48,0.5086,0
1_FLIGHT3D,7424,290,92.92,2393,2118,1555,0,0,-0.058,48,0.4932,0
1_FLIGHT3D,7680,288,92.97,2393,2120,1553,0,0,+0.275,48,0.4412,0
1_FLIGHT3D,7936,288,92.97,2393,2120,1556,0,0,-0.165,48,0.5137,0
1_FLIGHT3D,8192,287,92.99,2393,2121,1551,0,0,+0.109,48,0.5090,0
1_FLIGHT3D,8448,286,93.02,2393,2122,1548,0,0,-0.124,48,0.4475,0
1_FLIGHT3D,8704,286,93.02,2393,2122,1553,0,0,+0.019,48,0.4974,0
1_FLIGHT3D,8960,286,93.02,2393,2122,1557,0,0,-0.105,48,0.4862,0
1_FLIGHT3D,9216,280,93.16,2393,2128,1524,0,0,+0.111,48,0.4557,0
1_FLIGHT3D,9472,280,93.16,2393,2128,1527,0,0,-0.166,48,0.4833,0
1_FLIGHT3D,9728,280,93.16,2393,2128,1530,0,0,+0.046,48,0.5004,0
1_FLIGHT3D,9984,279,93.19,2393,2129,1527,0,0,-0.217,48,0.4743,0
1_FLIGHT3D,10240,278,93.21,2393,2130,1521,0,0,-0.227,48,0.4663,0
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=10 (DynAst=0) | AvgReward=-0.173 | AvgClr=1.42
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols= 0(S: 0,D: 0) | Path3D= 35.4 | ZSpan= 1.2 | Vol3D=     5 | Slalom= 0 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols= 4(S: 4,D: 0) | Path3D= 37.7 | ZSpan= 1.8 | Vol3D=    15 | Slalom= 0 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols= 0(S: 0,D: 0) | Path3D= 36.1 | ZSpan= 1.9 | Vol3D=    12 | Slalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols= 6(S: 6,D: 0) | Path3D= 38.5 | ZSpan= 2.2 | Vol3D=    40 | Slalom= 0 | -> SPIN_TRAP
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 45, 60, 79, 79 | 6] | Axons(to_in=181, internal=311) | RelayBias(0:38, +:8, mid:55, deep:162)
[VERIFY STAGE1] Active=278 (stats=278) | LongAxons=492 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v31_flight3d_s202_1_trained_brain.png | GPU=10.41 ms | Active=278
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v31_flight3d_s202_1_trained_flight3d.png (1920x1080, 1024 pts)
[V30 SUMMARY] seed=202 | Base(G=0,C=142,Dyn=0) -> Trained3D(G=0,C=10,Dyn=0,R=-0.173,Clr=1.42) | Active=278 | GPU=4973.8 ms (0.486 ms/pstep)
```

## 4. 4-Seed 6-DoF Audit (`logs/run_v31_flight3d_4seeds.txt`)
```text
=== SEED 101 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=184 (DynAst=14) | AvgReward=-1.428 | AvgClr=1.16
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=32(S:31,D: 1) | Path3D= 64.4 | ZSpan= 0.2 | Vol3D=    59 | Slalom= 7 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols=70(S:70,D: 0) | Path3D= 63.7 | ZSpan= 0.1 | Vol3D=    17 | Slalom=22 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=36(S:23,D:13) | Path3D= 62.4 | ZSpan= 0.6 | Vol3D=   158 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=46(S:46,D: 0) | Path3D= 63.9 | ZSpan= 0.1 | Vol3D=    20 | Slalom=17 | -> SPIN_TRAP
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=1 | Cols=246 (DynAst=0) | AvgReward=-2.061 | AvgClr=0.76
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=58(S:58,D: 0) | Path3D= 48.8 | ZSpan= 8.1 | Vol3D=   167 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=69(S:69,D: 0) | Path3D= 49.3 | ZSpan= 1.8 | Vol3D=    48 | Slalom= 0 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=56(S:56,D: 0) | Path3D= 51.5 | ZSpan= 7.8 | Vol3D=   308 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=63(S:63,D: 0) | Path3D= 51.2 | ZSpan= 2.2 | Vol3D=   374 | Slalom= 5 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 34, 38, 68, 60 | 6] | Axons(to_in=127, internal=192) | RelayBias(0:67, +:23, mid:51, deep:59)
[VERIFY STAGE1] Active=215 (stats=215) | LongAxons=319 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=101 | Base(G=0,C=184,Dyn=14) -> Trained3D(G=1,C=246,Dyn=0,R=-2.061,Clr=0.76) | Active=215 | GPU=4959.3 ms (0.484 ms/pstep)
=== SEED 202 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=142 (DynAst=0) | AvgReward=-1.162 | AvgClr=1.24
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=28(S:28,D: 0) | Path3D= 64.1 | ZSpan= 0.1 | Vol3D=    19 | Slalom= 0 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols=44(S:44,D: 0) | Path3D= 62.6 | ZSpan= 0.1 | Vol3D=    20 | Slalom=22 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=57(S:57,D: 0) | Path3D= 63.4 | ZSpan= 0.1 | Vol3D=    19 | Slalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=13(S:13,D: 0) | Path3D= 64.1 | ZSpan= 0.1 | Vol3D=    20 | Slalom=17 | -> SPIN_TRAP
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=1 | Cols=282 (DynAst=5) | AvgReward=-2.110 | AvgClr=0.80
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=60(S:55,D: 5) | Path3D= 47.7 | ZSpan= 8.1 | Vol3D=  1359 | Slalom=53 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=74(S:74,D: 0) | Path3D= 44.1 | ZSpan= 1.8 | Vol3D=   123 | Slalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=59(S:59,D: 0) | Path3D= 45.6 | ZSpan= 7.7 | Vol3D=   701 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=88(S:88,D: 0) | Path3D= 45.0 | ZSpan= 2.4 | Vol3D=   226 | Slalom=33 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 39, 49, 56, 56 | 6] | Axons(to_in=149, internal=187) | RelayBias(0:71, +:12, mid:52, deep:65)
[VERIFY STAGE1] Active=215 (stats=215) | LongAxons=336 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=202 | Base(G=0,C=142,Dyn=0) -> Trained3D(G=1,C=282,Dyn=5,R=-2.110,Clr=0.80) | Active=215 | GPU=4861.8 ms (0.475 ms/pstep)
=== SEED 303 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=142 (DynAst=2) | AvgReward=-1.182 | AvgClr=1.19
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=23(S:22,D: 1) | Path3D= 64.0 | ZSpan= 0.2 | Vol3D=    56 | Slalom= 4 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols=56(S:55,D: 1) | Path3D= 64.8 | ZSpan= 0.2 | Vol3D=    13 | Slalom=18 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=20(S:20,D: 0) | Path3D= 63.7 | ZSpan= 0.1 | Vol3D=    19 | Slalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=43(S:43,D: 0) | Path3D= 63.6 | ZSpan= 0.1 | Vol3D=    20 | Slalom=17 | -> SPIN_TRAP
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=4 | Cols=75 (DynAst=34) | AvgReward=-0.197 | AvgClr=1.32
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 2 | Cols=18(S:13,D: 5) | Path3D= 53.4 | ZSpan= 6.8 | Vol3D=  1706 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 1 | Cols=40(S:13,D:27) | Path3D= 64.6 | ZSpan= 6.7 | Vol3D=  1427 | Slalom=26 | -> WALL_GRINDER
  ep2: Goals= 1 | Cols= 6(S: 6,D: 0) | Path3D= 45.8 | ZSpan= 5.7 | Vol3D=  1422 | Slalom= 0 | -> 3D_NAVIGATOR
  ep3: Goals= 0 | Cols=11(S: 9,D: 2) | Path3D= 49.2 | ZSpan= 4.1 | Vol3D=   358 | Slalom= 0 | -> 3D_DRIFTER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 41, 51, 66, 65 | 6] | Axons(to_in=165, internal=218) | RelayBias(0:69, +:8, mid:54, deep:92)
[VERIFY STAGE1] Active=238 (stats=238) | LongAxons=383 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=303 | Base(G=0,C=142,Dyn=2) -> Trained3D(G=4,C=75,Dyn=34,R=-0.197,Clr=1.32) | Active=238 | GPU=4936.1 ms (0.482 ms/pstep)
=== SEED 404 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=178 (DynAst=1) | AvgReward=-1.376 | AvgClr=1.23
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=49(S:49,D: 0) | Path3D= 64.3 | ZSpan= 0.1 | Vol3D=     5 | Slalom= 0 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols=53(S:52,D: 1) | Path3D= 63.8 | ZSpan= 0.1 | Vol3D=    38 | Slalom=25 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=33(S:33,D: 0) | Path3D= 63.9 | ZSpan= 0.1 | Vol3D=    19 | Slalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=43(S:43,D: 0) | Path3D= 64.4 | ZSpan= 0.1 | Vol3D=    20 | Slalom=17 | -> SPIN_TRAP
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=87 (DynAst=0) | AvgReward=-0.907 | AvgClr=0.98
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=33(S:33,D: 0) | Path3D= 36.8 | ZSpan= 1.8 | Vol3D=     6 | Slalom= 0 | -> SPIN_TRAP
  ep1: Goals= 0 | Cols=12(S:12,D: 0) | Path3D= 37.4 | ZSpan= 8.2 | Vol3D=    47 | Slalom= 0 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=32(S:32,D: 0) | Path3D= 36.6 | ZSpan= 2.2 | Vol3D=     5 | Slalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=10(S:10,D: 0) | Path3D= 38.6 | ZSpan= 7.7 | Vol3D=    69 | Slalom= 0 | -> SPIN_TRAP
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 44, 63, 77, 78 | 6] | Axons(to_in=176, internal=304) | RelayBias(0:48, +:4, mid:46, deep:164)
[VERIFY STAGE1] Active=277 (stats=277) | LongAxons=480 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=404 | Base(G=0,C=178,Dyn=1) -> Trained3D(G=0,C=87,Dyn=0,R=-0.907,Clr=0.98) | Active=277 | GPU=4747.7 ms (0.464 ms/pstep)
```

## 5. Rendered Images (`logs/pictures/`)
- `logs/pictures/v31_flight3d_s202_0_before_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v31_flight3d_s202_1_trained_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v31_flight3d_s202_1_trained_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
