# PRISM-NEURO-VOX v3.0 3D Dynamic Flight Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 16:21 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed 202 --verify --render-prefix logs/pictures/v30_flight3d_s202 | tee logs/run_v30_flight3d_s202.csv`
  2. `for S in 101 202 303 404; do echo "=== SEED $S ==="; RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed $S --quiet-csv --verify | grep -E "BASELINE_3D|TRAINED_3D|3D TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V30 SUMMARY"; done | tee logs/run_v30_flight3d_4seeds.txt`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 1 warning: `src/main_deploy.c:1198:12: warning: variable 'ms_s2' set but not used [-Wunused-but-set-variable]`; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/agent_env.spv`, `build/prism-neuro-vox`; updated `include/neuro-vox.h`, `shaders/agent_env.comp`, `shaders/neuro_step_lds.comp`, `shaders/neuro_morpho.comp`, `src/main_deploy.c`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 202`) | Pre-Run (`4 seeds`) | Post-Run (`4 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1889 MB | — | 1902 MB |
| RAM `free` | 378 MB | — | 336 MB |
| RAM `available` | 1449 MB | — | 1436 MB |
| Swap `total` / `used` / `free` | 12543 / 4 / 12539 MB | — | 12543 / 4 / 12539 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 43.0°C (`43000` m°C) | 44.0°C (`44000` m°C) | +53.0°C (`835 MHz` sclk / `300 MHz` mclk / `1.17 V` vddgfx) |
| iGPU `amdgpu-pci-0008` (`edge`) | — | — | +50.0°C (`300 MHz` sclk) |
| CPU `k10temp-pci-00c3` (`temp1`) | — | — | +50.5°C |
| Power `fam15h_power-pci-00c4` | — | — | 24.00 W |

## 3. Seed `202` 3D Flight Run & Renders (`logs/run_v30_flight3d_s202.csv`)
```text
[PRISM-NEURO-VOX v3.0 3D DYNAMIC FLIGHT] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=202 | steps=10240+0 | max=320
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=164 (DynAst=2) | AvgReward=-1.293 | AvgClr=1.06
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=29(S:29,D: 0) | Path3D= 64.3 | ZSpan= 1.7 | Vol3D=   538 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=38(S:36,D: 2) | Path3D= 63.5 | ZSpan= 1.3 | Vol3D=   405 | Slalom=22 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=64(S:64,D: 0) | Path3D= 64.2 | ZSpan= 0.4 | Vol3D=    48 | Slalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=33(S:33,D: 0) | Path3D= 64.5 | ZSpan= 4.7 | Vol3D=  1118 | Slalom=17 | -> WALL_GRINDER
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v30_flight3d_s202_0_before_flight3d.png (1920x1080, 1024 pts)
stage,phys_step,active,o0_saved_pct,born,pruned,synapses,goals,collisions,avg_reward,wave64_skips,gpu_ms_pstep,nans
1_FLIGHT3D,256,320,92.19,503,198,1694,0,5,-0.645,48,0.4457,0
1_FLIGHT3D,512,320,92.19,661,356,1670,0,5,-0.606,48,0.4996,0
1_FLIGHT3D,768,320,92.19,752,447,1689,0,9,-1.317,48,0.5145,0
1_FLIGHT3D,1024,320,92.19,848,543,1657,0,2,-0.443,48,0.4524,0
1_FLIGHT3D,1280,320,92.19,942,637,1731,0,1,+0.003,48,0.4873,0
1_FLIGHT3D,1536,320,92.19,1022,717,1702,0,5,-0.869,48,0.5091,0
1_FLIGHT3D,1792,320,92.19,1103,798,1712,1,3,+0.181,48,0.4552,0
1_FLIGHT3D,2048,319,92.21,1171,867,1714,1,8,+0.293,48,0.4675,0
1_FLIGHT3D,2304,320,92.19,1237,932,1677,0,0,+0.346,48,0.5156,0
1_FLIGHT3D,2560,320,92.19,1304,999,1698,0,2,-0.502,48,0.4739,0
1_FLIGHT3D,2816,320,92.19,1373,1068,1660,1,3,-0.031,48,0.4780,0
1_FLIGHT3D,3072,320,92.19,1455,1150,1656,1,1,+0.182,48,0.5160,0
1_FLIGHT3D,3328,320,92.19,1538,1233,1639,0,1,+0.179,48,0.4727,0
1_FLIGHT3D,3584,320,92.19,1606,1301,1626,0,11,-1.255,48,0.4758,0
1_FLIGHT3D,3840,320,92.19,1672,1367,1577,0,0,+0.021,48,0.5192,0
1_FLIGHT3D,4096,319,92.21,1742,1438,1606,1,3,-0.161,48,0.4657,0
1_FLIGHT3D,4352,320,92.19,1816,1511,1585,0,10,-0.846,48,0.4800,0
1_FLIGHT3D,4608,320,92.19,1932,1627,1516,1,0,+0.982,48,0.5104,0
1_FLIGHT3D,4864,318,92.24,2020,1717,1481,2,1,+0.229,48,0.4538,0
1_FLIGHT3D,5120,319,92.21,2090,1786,1471,1,2,+0.322,48,0.4534,0
1_FLIGHT3D,5376,320,92.19,2161,1856,1473,0,3,-0.345,48,0.4927,0
1_FLIGHT3D,5632,320,92.19,2224,1919,1461,1,3,+0.310,48,0.4731,0
1_FLIGHT3D,5888,320,92.19,2294,1989,1457,1,3,+0.370,48,0.4647,0
1_FLIGHT3D,6144,320,92.19,2362,2057,1455,1,6,-0.178,48,0.5038,0
1_FLIGHT3D,6400,320,92.19,2457,2152,1443,0,3,-0.224,48,0.5069,0
1_FLIGHT3D,6656,320,92.19,2537,2232,1457,0,4,-0.521,48,0.4639,0
1_FLIGHT3D,6912,277,93.24,2537,2275,1243,1,1,+0.618,48,0.4733,0
1_FLIGHT3D,7168,262,93.60,2537,2290,1165,0,6,-0.371,48,0.4851,0
1_FLIGHT3D,7424,262,93.60,2537,2290,1174,2,0,+0.694,48,0.4540,0
1_FLIGHT3D,7680,259,93.68,2537,2293,1164,0,13,-1.890,48,0.4420,0
1_FLIGHT3D,7936,238,94.19,2537,2314,1078,1,5,+0.259,48,0.5044,0
1_FLIGHT3D,8192,238,94.19,2537,2314,1082,2,0,+1.128,48,0.4834,0
1_FLIGHT3D,8448,206,94.97,2537,2346,926,0,7,-1.017,48,0.4471,0
1_FLIGHT3D,8704,193,95.29,2537,2359,856,0,5,-0.298,48,0.5216,0
1_FLIGHT3D,8960,182,95.56,2537,2370,797,1,2,+0.325,48,0.5049,0
1_FLIGHT3D,9216,176,95.70,2537,2376,763,1,0,+0.566,48,0.4444,0
1_FLIGHT3D,9472,174,95.75,2537,2378,762,1,0,+0.621,48,0.4973,0
1_FLIGHT3D,9728,174,95.75,2537,2378,760,0,6,-0.705,48,0.5094,0
1_FLIGHT3D,9984,174,95.75,2537,2378,764,1,5,-0.230,48,0.4476,0
1_FLIGHT3D,10240,172,95.80,2537,2380,749,1,1,-0.073,48,0.4744,0
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=46 (DynAst=0) | AvgReward=-0.371 | AvgClr=1.25
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=12(S:12,D: 0) | Path3D= 62.8 | ZSpan= 8.7 | Vol3D=  3051 | Slalom= 0 | -> 3D_DRIFTER
  ep1: Goals= 0 | Cols=15(S:15,D: 0) | Path3D= 57.1 | ZSpan= 2.1 | Vol3D=   340 | Slalom=32 | -> 3D_DRIFTER
  ep2: Goals= 0 | Cols=11(S:11,D: 0) | Path3D= 59.5 | ZSpan= 7.9 | Vol3D=  1624 | Slalom=21 | -> 3D_DRIFTER
  ep3: Goals= 0 | Cols= 8(S: 8,D: 0) | Path3D= 59.7 | ZSpan= 4.3 | Vol3D=  1452 | Slalom= 0 | -> 3D_DRIFTER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 27, 32, 49, 49 | 6] | Axons(to_in=100, internal=127) | RelayBias(0:75, +:12, mid:52, deep:18)
[VERIFY STAGE1] Active=172 (stats=172) | LongAxons=227 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v30_flight3d_s202_1_trained_brain.png | GPU=9.98 ms | Active=172
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v30_flight3d_s202_1_trained_flight3d.png (1920x1080, 1024 pts)
[V30 SUMMARY] seed=202 | Base(G=0,C=164,Dyn=2) -> Trained3D(G=0,C=46,Dyn=0,R=-0.371,Clr=1.25) | Active=172 | GPU=4961.4 ms (0.485 ms/pstep)
```

## 4. 4-Seed 3D Audit (`logs/run_v30_flight3d_4seeds.txt`)
```text
=== SEED 101 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=161 (DynAst=7) | AvgReward=-1.322 | AvgClr=1.07
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=32(S:32,D: 0) | Path3D= 64.4 | ZSpan= 0.6 | Vol3D=   190 | Slalom= 8 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=70(S:69,D: 1) | Path3D= 63.2 | ZSpan= 1.3 | Vol3D=   373 | Slalom=20 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=28(S:22,D: 6) | Path3D= 63.1 | ZSpan= 0.7 | Vol3D=   232 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=31(S:31,D: 0) | Path3D= 64.4 | ZSpan= 3.2 | Vol3D=  1011 | Slalom=17 | -> WALL_GRINDER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=41 (DynAst=0) | AvgReward=-0.313 | AvgClr=1.28
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=16(S:16,D: 0) | Path3D= 33.0 | ZSpan= 5.5 | Vol3D=   333 | Slalom= 0 | -> 3D_DRIFTER
  ep1: Goals= 0 | Cols= 4(S: 4,D: 0) | Path3D= 32.1 | ZSpan= 8.7 | Vol3D=   482 | Slalom= 2 | -> 3D_DRIFTER
  ep2: Goals= 0 | Cols= 8(S: 8,D: 0) | Path3D= 32.5 | ZSpan= 2.8 | Vol3D=   249 | Slalom=38 | -> 3D_DRIFTER
  ep3: Goals= 0 | Cols=13(S:13,D: 0) | Path3D= 32.7 | ZSpan= 8.3 | Vol3D=   536 | Slalom=35 | -> 3D_DRIFTER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 12, 21, 39, 43 | 6] | Axons(to_in=52, internal=78) | RelayBias(0:82, +:5, mid:28, deep:0)
[VERIFY STAGE1] Active=130 (stats=130) | LongAxons=130 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=101 | Base(G=0,C=161,Dyn=7) -> Trained3D(G=0,C=41,Dyn=0,R=-0.313,Clr=1.28) | Active=130 | GPU=4958.0 ms (0.484 ms/pstep)
=== SEED 202 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=164 (DynAst=2) | AvgReward=-1.293 | AvgClr=1.06
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=29(S:29,D: 0) | Path3D= 64.3 | ZSpan= 1.7 | Vol3D=   538 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=38(S:36,D: 2) | Path3D= 63.5 | ZSpan= 1.3 | Vol3D=   405 | Slalom=22 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=64(S:64,D: 0) | Path3D= 64.2 | ZSpan= 0.4 | Vol3D=    48 | Slalom= 0 | -> SPIN_TRAP
  ep3: Goals= 0 | Cols=33(S:33,D: 0) | Path3D= 64.5 | ZSpan= 4.7 | Vol3D=  1118 | Slalom=17 | -> WALL_GRINDER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=81 (DynAst=0) | AvgReward=-0.879 | AvgClr=0.88
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=22(S:22,D: 0) | Path3D= 38.5 | ZSpan= 2.5 | Vol3D=   179 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=22(S:22,D: 0) | Path3D= 37.8 | ZSpan= 8.7 | Vol3D=   201 | Slalom= 0 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=15(S:15,D: 0) | Path3D= 37.2 | ZSpan= 2.8 | Vol3D=   144 | Slalom= 0 | -> 3D_DRIFTER
  ep3: Goals= 0 | Cols=22(S:22,D: 0) | Path3D= 37.9 | ZSpan= 8.2 | Vol3D=   243 | Slalom= 0 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 19, 25, 47, 52 | 6] | Axons(to_in=77, internal=111) | RelayBias(0:81, +:11, mid:43, deep:8)
[VERIFY STAGE1] Active=158 (stats=158) | LongAxons=188 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=202 | Base(G=0,C=164,Dyn=2) -> Trained3D(G=0,C=81,Dyn=0,R=-0.879,Clr=0.88) | Active=158 | GPU=4897.0 ms (0.478 ms/pstep)
=== SEED 303 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=147 (DynAst=11) | AvgReward=-1.205 | AvgClr=1.09
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=23(S:23,D: 0) | Path3D= 64.0 | ZSpan= 0.5 | Vol3D=   167 | Slalom= 4 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=53(S:51,D: 2) | Path3D= 64.0 | ZSpan= 1.3 | Vol3D=   138 | Slalom=19 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=36(S:36,D: 0) | Path3D= 63.8 | ZSpan= 0.7 | Vol3D=   219 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=35(S:26,D: 9) | Path3D= 64.4 | ZSpan= 3.3 | Vol3D=  1070 | Slalom=17 | -> WALL_GRINDER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=2 | Cols=81 (DynAst=0) | AvgReward=-0.635 | AvgClr=1.21
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=30(S:30,D: 0) | Path3D= 71.4 | ZSpan= 2.9 | Vol3D=   143 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 1 | Cols= 7(S: 7,D: 0) | Path3D= 72.3 | ZSpan= 8.5 | Vol3D=  1874 | Slalom= 0 | -> 3D_NAVIGATOR
  ep2: Goals= 0 | Cols=22(S:22,D: 0) | Path3D= 71.6 | ZSpan= 2.7 | Vol3D=   497 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 1 | Cols=22(S:22,D: 0) | Path3D= 72.0 | ZSpan= 8.1 | Vol3D=  1630 | Slalom=40 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 38, 46, 69, 68 | 6] | Axons(to_in=148, internal=223) | RelayBias(0:84, +:15, mid:69, deep:53)
[VERIFY STAGE1] Active=236 (stats=236) | LongAxons=371 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=303 | Base(G=0,C=147,Dyn=11) -> Trained3D(G=2,C=81,Dyn=0,R=-0.635,Clr=1.21) | Active=236 | GPU=4913.2 ms (0.480 ms/pstep)
=== SEED 404 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=178 (DynAst=2) | AvgReward=-1.378 | AvgClr=1.11
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=49(S:49,D: 0) | Path3D= 64.2 | ZSpan= 1.5 | Vol3D=   122 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=53(S:51,D: 2) | Path3D= 63.7 | ZSpan= 1.3 | Vol3D=   407 | Slalom=22 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=33(S:33,D: 0) | Path3D= 63.9 | ZSpan= 0.7 | Vol3D=   218 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=43(S:43,D: 0) | Path3D= 64.4 | ZSpan= 3.3 | Vol3D=  1061 | Slalom=17 | -> WALL_GRINDER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=1 | Cols=110 (DynAst=0) | AvgReward=-1.071 | AvgClr=0.90
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=29(S:29,D: 0) | Path3D= 36.8 | ZSpan= 2.5 | Vol3D=   146 | Slalom= 0 | -> WALL_GRINDER
  ep1: Goals= 0 | Cols=27(S:27,D: 0) | Path3D= 38.5 | ZSpan= 8.7 | Vol3D=   504 | Slalom=51 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=22(S:22,D: 0) | Path3D= 36.4 | ZSpan= 2.8 | Vol3D=   344 | Slalom=127 | -> WALL_GRINDER
  ep3: Goals= 1 | Cols=31(S:31,D: 0) | Path3D= 39.5 | ZSpan= 8.3 | Vol3D=   221 | Slalom= 0 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [9 | 25, 32, 52, 50 | 6] | Axons(to_in=93, internal=137) | RelayBias(0:65, +:11, mid:44, deep:39)
[VERIFY STAGE1] Active=174 (stats=174) | LongAxons=230 | NaN/Inf=0 | 100% PASS
[V30 SUMMARY] seed=404 | Base(G=0,C=178,Dyn=2) -> Trained3D(G=1,C=110,Dyn=0,R=-1.071,Clr=0.90) | Active=174 | GPU=4821.0 ms (0.471 ms/pstep)
```

## 5. Rendered Images (`logs/pictures/`)
- `logs/pictures/v30_flight3d_s202_0_before_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v30_flight3d_s202_1_trained_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v30_flight3d_s202_1_trained_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
