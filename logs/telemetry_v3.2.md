# PRISM-NEURO-VOX v3.2 3D Angle-Mode Flight Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 16:49 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed 202 --verify --render-prefix logs/pictures/v32_flight3d_s202 | tee logs/run_v32_flight3d_s202.csv`
  2. `for S in 101 202 303 404; do echo "=== SEED $S ==="; RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed $S --quiet-csv --verify | grep -E "BASELINE_3D|TRAINED_3D|3D TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V30 SUMMARY"; done | tee logs/run_v32_flight3d_4seeds.txt`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/agent_env.spv`, `build/prism-neuro-vox`; patched `shaders/agent_env.comp`, `shaders/neuro_morpho.comp`, and `src/main_deploy.c` per `test/src/fragments.c`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 202`) | Pre-Run (`4 seeds`) | Post-Run (`4 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1918 MB | — | 1956 MB |
| RAM `free` | 293 MB | — | 245 MB |
| RAM `available` | 1419 MB | — | 1381 MB |
| Swap `total` / `used` / `free` | 12543 / 4 / 12539 MB | — | 12543 / 4 / 12539 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 42.0°C (`42000` m°C) | 44.0°C (`44000` m°C) | +53.0°C (`835 MHz` sclk / `300 MHz` mclk / `1.17 V` vddgfx) |
| iGPU `amdgpu-pci-0008` (`edge`) | — | — | +53.0°C (`300 MHz` sclk) |
| CPU `k10temp-pci-00c3` (`temp1`) | — | — | +51.4°C |
| Power `fam15h_power-pci-00c4` | — | — | 10.44 mW |

## 3. Seed `202` 3D Flight Run & Renders (`logs/run_v32_flight3d_s202.csv`)
```text
[PRISM-NEURO-VOX v3.2 3D DYNAMIC FLIGHT] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=202 | steps=10240+0 | max=320
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=158 (DynAst=4) | AvgReward=-1.456 | AvgClr=1.15
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=29(S:29,D: 0) | Path3D= 73.9 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=40(S:36,D: 4) | Path3D= 73.5 | ZSpan= 1.2 | Vol3D=   442 | Slalom=14 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=62(S:62,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=27(S:27,D: 0) | Path3D= 74.1 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v32_flight3d_s202_0_before_flight3d.png (1920x1080, 1024 pts)
stage,phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans
1_FLIGHT3D,256,319,92.21,487,183,1683,0,3,-0.559,48,0.4703,0
1_FLIGHT3D,512,320,92.19,612,307,1690,0,3,-0.417,48,0.4769,0
1_FLIGHT3D,768,319,92.21,704,400,1743,1,5,-0.611,48,0.4874,0
1_FLIGHT3D,1024,320,92.19,779,474,1792,0,7,-0.746,48,0.4715,0
1_FLIGHT3D,1280,320,92.19,847,542,1805,1,1,+0.326,48,0.4521,0
1_FLIGHT3D,1536,320,92.19,920,615,1822,0,10,-0.789,48,0.5093,0
1_FLIGHT3D,1792,320,92.19,998,693,1828,0,7,-0.784,48,0.5001,0
1_FLIGHT3D,2048,319,92.21,1069,765,1836,0,0,+0.077,48,0.4499,0
1_FLIGHT3D,2304,320,92.19,1141,836,1872,0,0,+0.074,48,0.5120,0
1_FLIGHT3D,2560,319,92.21,1202,898,1883,0,2,-0.098,48,0.5067,0
1_FLIGHT3D,2816,320,92.19,1262,957,1899,0,4,-0.455,48,0.4472,0
1_FLIGHT3D,3072,320,92.19,1331,1026,1856,0,14,-1.984,48,0.5179,0
1_FLIGHT3D,3328,320,92.19,1404,1099,1822,0,2,-0.132,48,0.5245,0
1_FLIGHT3D,3584,320,92.19,1468,1163,1782,0,12,-0.428,48,0.4516,0
1_FLIGHT3D,3840,319,92.21,1531,1227,1732,0,17,-1.476,48,0.5177,0
1_FLIGHT3D,4096,318,92.24,1588,1285,1700,1,11,-1.237,48,0.4789,0
1_FLIGHT3D,4352,320,92.19,1653,1348,1710,1,1,+0.843,48,0.4579,0
1_FLIGHT3D,4608,320,92.19,1722,1417,1683,1,1,+0.846,48,0.5032,0
1_FLIGHT3D,4864,320,92.19,1791,1486,1668,1,4,+0.449,48,0.5007,0
1_FLIGHT3D,5120,320,92.19,1852,1547,1640,1,1,+1.091,48,0.4507,0
1_FLIGHT3D,5376,320,92.19,1919,1614,1650,1,9,-0.711,48,0.5044,0
1_FLIGHT3D,5632,320,92.19,1980,1675,1639,0,14,-1.848,48,0.5261,0
1_FLIGHT3D,5888,320,92.19,2047,1742,1619,1,10,-1.022,48,0.4593,0
1_FLIGHT3D,6144,320,92.19,2110,1805,1617,0,5,-0.123,48,0.5084,0
1_FLIGHT3D,6400,320,92.19,2169,1864,1603,1,4,-0.108,48,0.4958,0
1_FLIGHT3D,6656,320,92.19,2232,1927,1603,1,0,+0.457,48,0.4650,0
1_FLIGHT3D,6912,289,92.94,2232,1958,1450,0,11,-0.628,48,0.4826,0
1_FLIGHT3D,7168,289,92.94,2232,1958,1450,0,3,+0.119,48,0.5076,0
1_FLIGHT3D,7424,282,93.12,2232,1965,1411,1,3,+0.719,48,0.4629,0
1_FLIGHT3D,7680,282,93.12,2232,1965,1415,1,11,-0.913,48,0.4739,0
1_FLIGHT3D,7936,282,93.12,2232,1965,1424,1,6,+0.237,48,0.5203,0
1_FLIGHT3D,8192,278,93.21,2232,1969,1401,1,1,+0.952,48,0.4780,0
1_FLIGHT3D,8448,278,93.21,2232,1969,1414,1,2,+0.162,48,0.4541,0
1_FLIGHT3D,8704,278,93.21,2232,1969,1410,1,3,+0.973,48,0.5215,0
1_FLIGHT3D,8960,278,93.21,2232,1969,1415,1,1,+0.524,48,0.4951,0
1_FLIGHT3D,9216,278,93.21,2232,1969,1414,1,1,+1.041,48,0.4467,0
1_FLIGHT3D,9472,277,93.24,2232,1970,1408,2,4,+0.792,48,0.5041,0
1_FLIGHT3D,9728,277,93.24,2232,1970,1406,1,0,+1.270,48,0.5210,0
1_FLIGHT3D,9984,277,93.24,2232,1970,1411,1,1,+1.184,48,0.4442,0
1_FLIGHT3D,10240,277,93.24,2232,1970,1410,0,2,+0.079,48,0.4841,0
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=7 | Cols=98 (DynAst=16) | AvgReward=-0.107 | AvgClr=1.36
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=19(S:16,D: 3) | Path3D= 78.4 | ZSpan= 6.8 | Vol3D=  1157 | Slalom=51 | -> WALL_GRINDER
  ep1: Goals= 2 | Cols=38(S:30,D: 8) | Path3D= 77.2 | ZSpan= 6.8 | Vol3D=  1905 | Slalom= 0 | -> WALL_GRINDER
  ep2: Goals= 2 | Cols=14(S:13,D: 1) | Path3D= 80.4 | ZSpan= 6.6 | Vol3D=  1877 | Slalom=53 | -> 3D_SLALOM
  ep3: Goals= 2 | Cols=27(S:23,D: 4) | Path3D= 79.1 | ZSpan= 4.9 | Vol3D=  1655 | Slalom= 0 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 46, 59, 78, 79 | 6] | Axons(to_in=176, internal=306) | RelayBias(0:66, +:22, mid:53, deep:121)
[VERIFY STAGE1] Active=277 (stats=277) | LongAxons=482 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v32_flight3d_s202_1_trained_brain.png | GPU=10.38 ms | Active=277
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v32_flight3d_s202_1_trained_flight3d.png (1920x1080, 1024 pts)
[V30 SUMMARY] seed=202 | Base(G=0,C=158,Dyn=4) -> Trained3D(G=7,C=98,Dyn=16,R=-0.107,Clr=1.36) | Active=277 | GPU=4972.1 ms (0.486 ms/pstep)
```

## 4. 4-Seed 6-DoF Stress Test (`logs/run_v32_flight3d_4seeds.txt`)
```text
=== SEED 101 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=192 (DynAst=5) | AvgReward=-1.749 | AvgClr=1.18
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=54(S:49,D: 5) | Path3D= 72.8 | ZSpan= 0.3 | Vol3D=    91 | Slalom= 7 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=58(S:58,D: 0) | Path3D= 71.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom=14 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=49(S:49,D: 0) | Path3D= 73.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=31(S:31,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=8 | Cols=40 (DynAst=18) | AvgReward=+0.237 | AvgClr=1.47
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=16(S: 5,D:11) | Path3D= 77.2 | ZSpan= 5.9 | Vol3D=  1506 | Slalom= 7 | -> 3D_DRIFTER
  ep1: Goals= 1 | Cols= 3(S: 3,D: 0) | Path3D= 78.0 | ZSpan= 4.6 | Vol3D=  1219 | Slalom=32 | -> 3D_NAVIGATOR
  ep2: Goals= 2 | Cols=15(S:11,D: 4) | Path3D= 79.0 | ZSpan= 6.0 | Vol3D=  1394 | Slalom= 0 | -> 3D_NAVIGATOR
  ep3: Goals= 4 | Cols= 6(S: 3,D: 3) | Path3D= 80.6 | ZSpan= 5.2 | Vol3D=  1478 | Slalom= 0 | -> 3D_ACE_PILOT
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 46, 61, 77, 79 | 6] | Axons(to_in=190, internal=304) | RelayBias(0:80, +:31, mid:60, deep:92)
[VERIFY STAGE1] Active=278 (stats=278) | LongAxons=494 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=101 | Base(G=0,C=192,Dyn=5) -> Trained3D(G=8,C=40,Dyn=18,R=+0.237,Clr=1.47) | Active=278 | GPU=4973.3 ms (0.486 ms/pstep)
=== SEED 202 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=158 (DynAst=4) | AvgReward=-1.456 | AvgClr=1.15
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=29(S:29,D: 0) | Path3D= 73.9 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=40(S:36,D: 4) | Path3D= 73.5 | ZSpan= 1.2 | Vol3D=   442 | Slalom=14 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=62(S:62,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=27(S:27,D: 0) | Path3D= 74.1 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=3 | Cols=56 (DynAst=10) | AvgReward=-0.308 | AvgClr=1.31
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=11(S: 9,D: 2) | Path3D= 82.1 | ZSpan= 2.1 | Vol3D=   305 | Slalom=52 | -> 3D_DRIFTER
  ep1: Goals= 1 | Cols= 5(S: 4,D: 1) | Path3D= 85.4 | ZSpan= 6.9 | Vol3D=  1780 | Slalom= 0 | -> 3D_NAVIGATOR
  ep2: Goals= 0 | Cols=16(S:16,D: 0) | Path3D= 82.6 | ZSpan= 2.4 | Vol3D=   541 | Slalom=27 | -> 3D_DRIFTER
  ep3: Goals= 2 | Cols=24(S:17,D: 7) | Path3D= 86.7 | ZSpan= 5.8 | Vol3D=   840 | Slalom= 5 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 45, 57, 80, 80 | 6] | Axons(to_in=179, internal=316) | RelayBias(0:65, +:34, mid:70, deep:93)
[VERIFY STAGE1] Active=277 (stats=277) | LongAxons=495 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=202 | Base(G=0,C=158,Dyn=4) -> Trained3D(G=3,C=56,Dyn=10,R=-0.308,Clr=1.31) | Active=277 | GPU=4895.8 ms (0.478 ms/pstep)
=== SEED 303 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=177 (DynAst=4) | AvgReward=-1.708 | AvgClr=1.14
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=32(S:28,D: 4) | Path3D= 72.3 | ZSpan= 0.4 | Vol3D=   104 | Slalom= 4 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=68(S:68,D: 0) | Path3D= 73.9 | ZSpan= 0.0 | Vol3D=     0 | Slalom=11 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=43(S:43,D: 0) | Path3D= 73.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=34(S:34,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=5 | Cols=38 (DynAst=10) | AvgReward=-0.054 | AvgClr=1.32
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols= 3(S: 3,D: 0) | Path3D= 80.2 | ZSpan= 7.0 | Vol3D=  1712 | Slalom=22 | -> 3D_NAVIGATOR
  ep1: Goals= 0 | Cols=16(S:10,D: 6) | Path3D= 73.7 | ZSpan= 5.9 | Vol3D=   485 | Slalom= 0 | -> 3D_DRIFTER
  ep2: Goals= 1 | Cols=12(S:10,D: 2) | Path3D= 75.6 | ZSpan= 7.1 | Vol3D=   870 | Slalom=12 | -> 3D_NAVIGATOR
  ep3: Goals= 3 | Cols= 7(S: 5,D: 2) | Path3D= 79.6 | ZSpan= 6.0 | Vol3D=  1702 | Slalom= 0 | -> 3D_ACE_PILOT
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 47, 65, 78, 79 | 6] | Axons(to_in=181, internal=322) | RelayBias(0:45, +:14, mid:44, deep:166)
[VERIFY STAGE1] Active=284 (stats=284) | LongAxons=503 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=303 | Base(G=0,C=177,Dyn=4) -> Trained3D(G=5,C=38,Dyn=10,R=-0.054,Clr=1.32) | Active=284 | GPU=4938.2 ms (0.482 ms/pstep)
=== SEED 404 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=200 (DynAst=2) | AvgReward=-1.836 | AvgClr=1.15
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=49(S:49,D: 0) | Path3D= 73.6 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=62(S:60,D: 2) | Path3D= 73.5 | ZSpan= 0.7 | Vol3D=   229 | Slalom=17 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=25(S:25,D: 0) | Path3D= 73.9 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=64(S:64,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=2 | Cols=41 (DynAst=21) | AvgReward=-0.110 | AvgClr=1.50
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols= 5(S: 3,D: 2) | Path3D= 68.8 | ZSpan= 7.0 | Vol3D=  1413 | Slalom= 5 | -> 3D_NAVIGATOR
  ep1: Goals= 0 | Cols=14(S: 7,D: 7) | Path3D= 76.3 | ZSpan= 4.8 | Vol3D=   471 | Slalom= 0 | -> 3D_DRIFTER
  ep2: Goals= 1 | Cols= 7(S: 0,D: 7) | Path3D= 77.1 | ZSpan= 6.4 | Vol3D=  1368 | Slalom= 8 | -> 3D_NAVIGATOR
  ep3: Goals= 0 | Cols=15(S:10,D: 5) | Path3D= 72.9 | ZSpan= 6.4 | Vol3D=  1362 | Slalom=39 | -> 3D_DRIFTER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 46, 64, 79, 80 | 6] | Axons(to_in=195, internal=307) | RelayBias(0:56, +:33, mid:55, deep:125)
[VERIFY STAGE1] Active=284 (stats=284) | LongAxons=502 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=404 | Base(G=0,C=200,Dyn=2) -> Trained3D(G=2,C=41,Dyn=21,R=-0.110,Clr=1.50) | Active=284 | GPU=4795.0 ms (0.468 ms/pstep)
```

## 5. Rendered Images (`logs/pictures/`)
- `logs/pictures/v32_flight3d_s202_0_before_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v32_flight3d_s202_1_trained_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v32_flight3d_s202_1_trained_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`

## 6. Seed `101` 3D Surgery Run & 7x 1080p Renders (`logs/run_v32_surgery3d_s101.txt`, `2026-12-03 18:56 +03:00`)
- **Command (`test/commands.md`):**
  `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --rec-steps 6144 --max 320 --seed 101 --lesion-pct 35 --lesion-mode focal --quiet-csv --verify --render-prefix logs/pictures/v32_surgery3d_s101 | tee logs/run_v32_surgery3d_s101.txt`
- **Thermal & Memory (`seed=101` surgery):**
  - Pre-Run: RAM `total=3338`, `used=1938`, `free=263`, `available=1399` MB; dGPU `43.0°C` (`43000` m°C)
  - Post-Run: RAM `total=3338`, `used=1912`, `free=247`, `available=1426` MB; dGPU `amdgpu-pci-0100` `+49.0°C` (`sclk: 600 MHz`, `mclk: 300 MHz`, `vddgfx: 1.12 V`); iGPU `amdgpu-pci-0008` `+50.0°C`; CPU `k10temp-pci-00c3` `+47.6°C`; `fam15h_power-pci-00c4` `34.21 W`
```text
[PRISM-NEURO-VOX v3.2 3D DYNAMIC FLIGHT] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=101 | steps=10240+6144 | max=320
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=192 (DynAst=5) | AvgReward=-1.749 | AvgClr=1.18
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=54(S:49,D: 5) | Path3D= 72.8 | ZSpan= 0.3 | Vol3D=    91 | Slalom= 7 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=58(S:58,D: 0) | Path3D= 71.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom=14 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=49(S:49,D: 0) | Path3D= 73.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=31(S:31,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v32_surgery3d_s101_0_before_flight3d.png (1920x1080, 1024 pts)
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=3 | Cols=36 (DynAst=1) | AvgReward=-0.061 | AvgClr=1.33
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols= 2(S: 2,D: 0) | Path3D= 74.2 | ZSpan= 5.3 | Vol3D=  1445 | Slalom= 8 | -> 3D_EXPLORER
  ep1: Goals= 1 | Cols= 9(S: 9,D: 0) | Path3D= 88.3 | ZSpan= 5.1 | Vol3D=  1619 | Slalom= 0 | -> 3D_NAVIGATOR
  ep2: Goals= 0 | Cols=19(S:18,D: 1) | Path3D= 86.2 | ZSpan= 4.9 | Vol3D=  1041 | Slalom=43 | -> WALL_GRINDER
  ep3: Goals= 2 | Cols= 6(S: 6,D: 0) | Path3D= 85.9 | ZSpan= 6.3 | Vol3D=  1892 | Slalom= 0 | -> 3D_SLALOM
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 45, 61, 80, 78 | 6] | Axons(to_in=190, internal=309) | RelayBias(0:82, +:39, mid:88, deep:55)
[VERIFY STAGE1] Active=279 (stats=279) | LongAxons=499 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v32_surgery3d_s101_1_trained_brain.png | GPU=10.36 ms | Active=279
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v32_surgery3d_s101_1_trained_flight3d.png (1920x1080, 1024 pts)
[LESION] Mode=FOCAL_STROKE | Ablated=92/264 relays (34.8%) -> Centroid O(0) | Crater X5..X8=[18,28,28,18] | ActiveNow=187
[POST_STROKE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=159 (DynAst=0) | AvgReward=-1.426 | AvgClr=0.82
[POST_STROKE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=37(S:37,D: 0) | Path3D= 63.7 | ZSpan= 8.1 | Vol3D=   133 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=39(S:39,D: 0) | Path3D= 65.3 | ZSpan= 1.7 | Vol3D=    27 | Slalom= 0 | -> SPIN_TRAP
  ep2: Goals= 0 | Cols=36(S:36,D: 0) | Path3D= 64.5 | ZSpan= 7.7 | Vol3D=   175 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=47(S:47,D: 0) | Path3D= 65.4 | ZSpan= 2.1 | Vol3D=    51 | Slalom= 0 | -> SPIN_TRAP
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v32_surgery3d_s101_2_crater_brain.png | GPU=10.09 ms | Active=187
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v32_surgery3d_s101_2_crater_flight3d.png (1920x1080, 1024 pts)
[HEALED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=2 | Cols=60 (DynAst=24) | AvgReward=-0.402 | AvgClr=1.47
[HEALED 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=17(S:13,D: 4) | Path3D= 78.3 | ZSpan= 5.3 | Vol3D=   278 | Slalom= 0 | -> 3D_DRIFTER
  ep1: Goals= 0 | Cols=15(S: 8,D: 7) | Path3D= 81.0 | ZSpan= 2.5 | Vol3D=   266 | Slalom=10 | -> 3D_DRIFTER
  ep2: Goals= 1 | Cols=10(S: 6,D: 4) | Path3D= 82.5 | ZSpan= 6.3 | Vol3D=  1287 | Slalom=35 | -> 3D_NAVIGATOR
  ep3: Goals= 0 | Cols=18(S: 9,D: 9) | Path3D= 85.6 | ZSpan= 1.4 | Vol3D=   347 | Slalom=10 | -> WALL_GRINDER
[TOPOLOGY STAGE2] Layers X4..X9: [9 | 43, 58, 74, 76 | 6] | Axons(to_in=174, internal=281) | RelayBias(0:77, +:25, mid:47, deep:102) | CraterRefilled=81/92 (88.0%)
[VERIFY STAGE2] Active=266 (stats=266) | LongAxons=455 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v32_surgery3d_s101_3_healed_brain.png | GPU=10.32 ms | Active=266
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v32_surgery3d_s101_3_healed_flight3d.png (1920x1080, 1024 pts)
[V30 SUMMARY] seed=101 | Base(G=0,C=192,Dyn=5) -> Trained3D(G=3,C=36,Dyn=1,R=-0.061,Clr=1.33) | Active=266 | GPU=4961.5 ms (0.485 ms/pstep) | Stroke-92(G=0,C=159) -> Healed(G=2,C=60,Refill=81/92,RecGPU=2969.6 ms)
```
- `logs/pictures/v32_surgery3d_s101_0_before_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v32_surgery3d_s101_1_trained_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v32_surgery3d_s101_1_trained_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v32_surgery3d_s101_2_crater_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v32_surgery3d_s101_2_crater_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v32_surgery3d_s101_3_healed_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v32_surgery3d_s101_3_healed_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
