# PRISM-NEURO-VOX v3.3 360-Radar + Live Split Cinema Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 19:36 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed 101 --quiet-csv --verify --render-prefix logs/pictures/v33_cinema_s101 --video-frames 256 --video-mp4 logs/pictures/prism_v33_live_split_s101_1080p.mp4 | tee logs/run_v33_cinema_s101.txt`
  2. `for S in 101 202 303 404; do echo "=== SEED $S ==="; RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed $S --quiet-csv --verify | grep -E "BASELINE_3D|TRAINED_3D|3D TRAJ AUDIT|ep[0-3]:|TOPOLOGY|VERIFY|V33 SUMMARY"; done | tee logs/run_v33_radar360_4seeds.txt`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Video Encoder:** `/usr/bin/ffmpeg`
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings; compiled `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/neuro_render_lds.spv`, `build/agent_env.spv`, `build/prism-neuro-vox`; applied `test/shaders/agent_env.comp`, `test/shaders/neuro_render_lds.comp`, `test/src/main_deploy.c`, and `test/src/fragments.c` -> `shaders/neuro_step_lds.comp`)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 101`) | Pre-Run (`4 seeds`) | Post-Run (`4 seeds`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 1982 MB | — | 1786 MB |
| RAM `free` | 145 MB | — | 639 MB |
| RAM `available` | 1355 MB | — | 1551 MB |
| Swap `total` / `used` / `free` | 12543 / 4 / 12539 MB | — | 12543 / 192 / 12351 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 43.0°C (`43000` m°C) | 50.0°C (`50000` m°C) | +56.0°C (`835 MHz` sclk / `300 MHz` mclk / `1.17 V` vddgfx) |
| iGPU `amdgpu-pci-0008` (`edge`) | — | — | +58.0°C (`300 MHz` sclk) |
| CPU `k10temp-pci-00c3` (`temp1`) | — | — | +55.0°C |
| Power `fam15h_power-pci-00c4` | — | — | 35.06 W |

## 3. Seed `101` Hero Cinema Run (`logs/run_v33_cinema_s101.txt`)
```text
[PRISM-NEURO-VOX v3.3 360-RADAR + LIVE SPLIT] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=101 | steps=10240+0 | max=320
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=192 (DynAst=5) | AvgReward=-1.895 | AvgClr=1.18
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=54(S:49,D: 5) | Path3D= 72.8 | ZSpan= 0.3 | Vol3D=    91 | Slalom= 7 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=58(S:58,D: 0) | Path3D= 71.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom=14 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=49(S:49,D: 0) | Path3D= 73.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=31(S:31,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=2 | Cols=40 (DynAst=16) | AvgReward=-0.396 | AvgClr=1.41
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols= 8(S: 3,D: 5) | Path3D= 78.8 | ZSpan= 6.1 | Vol3D=   628 | Slalom= 7 | -> 3D_NAVIGATOR
  ep1: Goals= 0 | Cols=10(S: 4,D: 6) | Path3D= 77.6 | ZSpan= 3.6 | Vol3D=   708 | Slalom=13 | -> 3D_DRIFTER
  ep2: Goals= 1 | Cols=16(S:11,D: 5) | Path3D= 79.0 | ZSpan= 7.6 | Vol3D=  1737 | Slalom=22 | -> 3D_DRIFTER
  ep3: Goals= 0 | Cols= 6(S: 6,D: 0) | Path3D= 77.2 | ZSpan= 4.7 | Vol3D=   906 | Slalom=18 | -> 3D_EXPLORER
[TOPOLOGY STAGE1] Layers X4..X9: [12 | 47, 56, 78, 79 | 6] | Axons(to_in=204, internal=289) | RelayBias(0:92, +:19, mid:51, deep:98)
[VERIFY STAGE1] Active=278 (stats=278) | LongAxons=493 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v33_cinema_s101_1_trained_brain.png | GPU=11.08 ms | Active=278
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v33_cinema_s101_1_trained_flight3d.png (1920x1080, 1024 pts)
[KEYFRAME SPLIT 1080P] SAVED -> logs/pictures/v33_cinema_s101_split_f085.png (ep0, G=1, C=0, Dyn=0)
[KEYFRAME SPLIT 1080P] SAVED -> logs/pictures/v33_cinema_s101_split_f170.png (ep0, G=1, C=1, Dyn=0)
[VIDEO SPLIT 1080P] SAVED -> logs/pictures/prism_v33_live_split_s101_1080p.mp4 | ep0 (256 frames, G=1, C=8, Dyn=5) | RenderGPU=5510.2 ms (21.52 ms/frame, 46.5 FPS)
[V33 SUMMARY] seed=101 | Base(G=0,C=192,Dyn=5) -> Trained3D(G=2,C=40,Dyn=16,R=-0.396,Clr=1.41) | Active=278 | GPU=5028.0 ms (0.491 ms/pstep)
```

## 4. 4-Seed 360° Wing-Flank Radar Audit (`logs/run_v33_radar360_4seeds.txt`)
```text
=== SEED 101 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=192 (DynAst=5) | AvgReward=-1.895 | AvgClr=1.18
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=54(S:49,D: 5) | Path3D= 72.8 | ZSpan= 0.3 | Vol3D=    91 | Slalom= 7 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=58(S:58,D: 0) | Path3D= 71.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom=14 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=49(S:49,D: 0) | Path3D= 73.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=31(S:31,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=2 | Cols=28 (DynAst=6) | AvgReward=-0.202 | AvgClr=1.49
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols= 5(S: 5,D: 0) | Path3D= 75.3 | ZSpan= 6.8 | Vol3D=   902 | Slalom= 0 | -> 3D_NAVIGATOR
  ep1: Goals= 0 | Cols= 8(S: 8,D: 0) | Path3D= 84.1 | ZSpan= 1.6 | Vol3D=   312 | Slalom=54 | -> 3D_DRIFTER
  ep2: Goals= 1 | Cols=14(S: 9,D: 5) | Path3D= 80.6 | ZSpan= 5.6 | Vol3D=  1307 | Slalom= 0 | -> 3D_NAVIGATOR
  ep3: Goals= 0 | Cols= 1(S: 0,D: 1) | Path3D= 77.8 | ZSpan= 2.7 | Vol3D=   659 | Slalom= 0 | -> 3D_EXPLORER
[TOPOLOGY STAGE1] Layers X4..X9: [12 | 45, 60, 77, 74 | 6] | Axons(to_in=198, internal=275) | RelayBias(0:81, +:47, mid:65, deep:63)
[VERIFY STAGE1] Active=274 (stats=274) | LongAxons=473 | NaN/Inf=0 | 100% PASS
[V33 SUMMARY] seed=101 | Base(G=0,C=192,Dyn=5) -> Trained3D(G=2,C=28,Dyn=6,R=-0.202,Clr=1.49) | Active=274 | GPU=5028.3 ms (0.491 ms/pstep)
=== SEED 202 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=158 (DynAst=4) | AvgReward=-1.601 | AvgClr=1.15
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=29(S:29,D: 0) | Path3D= 73.9 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=40(S:36,D: 4) | Path3D= 73.5 | ZSpan= 1.2 | Vol3D=   442 | Slalom=14 | -> WALL_GRINDER
  ep2: Goals= 0 | Cols=62(S:62,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=27(S:27,D: 0) | Path3D= 74.1 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=2 | Cols=86 (DynAst=0) | AvgReward=-0.733 | AvgClr=1.05
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols= 9(S: 9,D: 0) | Path3D= 73.5 | ZSpan= 8.0 | Vol3D=  1708 | Slalom= 6 | -> 3D_NAVIGATOR
  ep1: Goals= 0 | Cols=24(S:24,D: 0) | Path3D= 78.7 | ZSpan= 1.7 | Vol3D=   424 | Slalom= 3 | -> WALL_GRINDER
  ep2: Goals= 1 | Cols=34(S:34,D: 0) | Path3D= 79.5 | ZSpan= 7.7 | Vol3D=  1828 | Slalom= 0 | -> WALL_GRINDER
  ep3: Goals= 0 | Cols=19(S:19,D: 0) | Path3D= 81.9 | ZSpan= 2.3 | Vol3D=   499 | Slalom=42 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [12 | 52, 61, 79, 78 | 6] | Axons(to_in=211, internal=290) | RelayBias(0:90, +:29, mid:72, deep:79)
[VERIFY STAGE1] Active=288 (stats=288) | LongAxons=501 | NaN/Inf=0 | 100% PASS
[V33 SUMMARY] seed=202 | Base(G=0,C=158,Dyn=4) -> Trained3D(G=2,C=86,Dyn=0,R=-0.733,Clr=1.05) | Active=288 | GPU=4883.9 ms (0.477 ms/pstep)
=== SEED 303 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=177 (DynAst=4) | AvgReward=-1.841 | AvgClr=1.14
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=32(S:28,D: 4) | Path3D= 72.3 | ZSpan= 0.4 | Vol3D=   104 | Slalom= 4 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=68(S:68,D: 0) | Path3D= 73.9 | ZSpan= 0.0 | Vol3D=     0 | Slalom=11 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=43(S:43,D: 0) | Path3D= 73.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=34(S:34,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=7 | Cols=20 (DynAst=3) | AvgReward=+0.203 | AvgClr=1.52
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 2 | Cols= 0(S: 0,D: 0) | Path3D= 58.4 | ZSpan= 5.9 | Vol3D=  1503 | Slalom= 0 | -> 3D_SLALOM
  ep1: Goals= 1 | Cols= 3(S: 3,D: 0) | Path3D= 54.2 | ZSpan= 5.2 | Vol3D=   701 | Slalom= 9 | -> 3D_NAVIGATOR
  ep2: Goals= 2 | Cols= 5(S: 3,D: 2) | Path3D= 58.4 | ZSpan= 5.1 | Vol3D=  1207 | Slalom=25 | -> 3D_SLALOM
  ep3: Goals= 2 | Cols=12(S:11,D: 1) | Path3D= 56.1 | ZSpan= 5.5 | Vol3D=   533 | Slalom=14 | -> 3D_SLALOM
[TOPOLOGY STAGE1] Layers X4..X9: [12 | 52, 65, 79, 80 | 6] | Axons(to_in=219, internal=299) | RelayBias(0:70, +:27, mid:55, deep:124)
[VERIFY STAGE1] Active=294 (stats=294) | LongAxons=518 | NaN/Inf=0 | 100% PASS
[V33 SUMMARY] seed=303 | Base(G=0,C=177,Dyn=4) -> Trained3D(G=7,C=20,Dyn=3,R=+0.203,Clr=1.52) | Active=294 | GPU=4936.6 ms (0.482 ms/pstep)
=== SEED 404 ===
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=200 (DynAst=2) | AvgReward=-2.017 | AvgClr=1.15
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=49(S:49,D: 0) | Path3D= 73.6 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=62(S:60,D: 2) | Path3D= 73.5 | ZSpan= 0.7 | Vol3D=   229 | Slalom=17 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=25(S:25,D: 0) | Path3D= 73.9 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=64(S:64,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=2 | Cols=45 (DynAst=10) | AvgReward=-0.309 | AvgClr=1.46
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols=11(S:11,D: 0) | Path3D= 59.5 | ZSpan= 6.0 | Vol3D=   381 | Slalom= 0 | -> 3D_NAVIGATOR
  ep1: Goals= 0 | Cols=26(S:16,D:10) | Path3D= 64.7 | ZSpan= 1.9 | Vol3D=   202 | Slalom= 3 | -> WALL_GRINDER
  ep2: Goals= 1 | Cols= 3(S: 3,D: 0) | Path3D= 61.3 | ZSpan= 5.5 | Vol3D=  1258 | Slalom= 0 | -> 3D_NAVIGATOR
  ep3: Goals= 0 | Cols= 5(S: 5,D: 0) | Path3D= 58.7 | ZSpan= 0.9 | Vol3D=   131 | Slalom= 0 | -> 2D_FLAT_FLYER
[TOPOLOGY STAGE1] Layers X4..X9: [12 | 47, 58, 73, 79 | 6] | Axons(to_in=200, internal=274) | RelayBias(0:77, +:44, mid:60, deep:76)
[VERIFY STAGE1] Active=275 (stats=275) | LongAxons=474 | NaN/Inf=0 | 100% PASS
[V33 SUMMARY] seed=404 | Base(G=0,C=200,Dyn=2) -> Trained3D(G=2,C=45,Dyn=10,R=-0.309,Clr=1.46) | Active=275 | GPU=4914.4 ms (0.480 ms/pstep)
```

## 5. Rendered Media (`logs/pictures/`)
- `logs/pictures/prism_v33_live_split_s101_1080p.mp4`: `1920 x 1080`, 256 frames, `8,6M`
- `logs/pictures/v33_cinema_s101_1_trained_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v33_cinema_s101_1_trained_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v33_cinema_s101_split_f085.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v33_cinema_s101_split_f170.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`

## 6. Seed `303` Cinema Run (`logs/run_v33_cinema_s303.txt`, `2026-12-03 19:57 +03:00`)
- **Command (`test/commands.md`):**
  `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 10240 --max 320 --seed 303 --quiet-csv --verify --render-prefix logs/pictures/v33_cinema_s303 --video-frames 256 --video-mp4 logs/pictures/prism_v33_live_split_s303_1080p.mp4 | tee logs/run_v33_cinema_s303.txt`
- **Thermal & Memory (`seed=303`):**
  - Pre-Run: RAM `total=3338`, `used=1953`, `free=350`, `available=1384` MB; dGPU `54.0°C` (`54000` m°C)
  - Post-Run: RAM `total=3338`, `used=1870`, `free=659`, `available=1467` MB; dGPU `amdgpu-pci-0100` `+54.0°C` (`sclk: 300 MHz`, `mclk: 300 MHz`, `vddgfx: 1.10 V`); iGPU `amdgpu-pci-0008` `+69.0°C`; CPU `k10temp-pci-00c3` `+67.6°C`; `fam15h_power-pci-00c4` `26.88 W`
```text
[PRISM-NEURO-VOX v3.3 360-RADAR + LIVE SPLIT] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=303 | steps=10240+0 | max=320
[BASELINE_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=0 | Cols=177 (DynAst=4) | AvgReward=-1.841 | AvgClr=1.14
[BEFORE 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 0 | Cols=32(S:28,D: 4) | Path3D= 72.3 | ZSpan= 0.4 | Vol3D=   104 | Slalom= 4 | -> 2D_FLAT_FLYER
  ep1: Goals= 0 | Cols=68(S:68,D: 0) | Path3D= 73.9 | ZSpan= 0.0 | Vol3D=     0 | Slalom=11 | -> 2D_FLAT_FLYER
  ep2: Goals= 0 | Cols=43(S:43,D: 0) | Path3D= 73.4 | ZSpan= 0.0 | Vol3D=     0 | Slalom= 0 | -> 2D_FLAT_FLYER
  ep3: Goals= 0 | Cols=34(S:34,D: 0) | Path3D= 74.2 | ZSpan= 0.0 | Vol3D=     0 | Slalom=15 | -> 2D_FLAT_FLYER
[TRAINED_3D] Frozen 4-Ep 3D Eval (1024 steps, lr=0, eps=0) | Goals=2 | Cols=47 (DynAst=10) | AvgReward=-0.290 | AvgClr=1.43
[AFTER 3D TRAJ AUDIT] Per-episode 6-DoF flight forensics (256 phys steps/ep):
  ep0: Goals= 1 | Cols= 9(S: 9,D: 0) | Path3D= 85.9 | ZSpan= 8.0 | Vol3D=  1678 | Slalom=33 | -> 3D_NAVIGATOR
  ep1: Goals= 0 | Cols= 5(S: 3,D: 2) | Path3D= 90.3 | ZSpan= 3.1 | Vol3D=   561 | Slalom=34 | -> 3D_DRIFTER
  ep2: Goals= 1 | Cols= 7(S: 0,D: 7) | Path3D= 88.8 | ZSpan= 6.9 | Vol3D=  1424 | Slalom=19 | -> 3D_NAVIGATOR
  ep3: Goals= 0 | Cols=26(S:25,D: 1) | Path3D= 83.2 | ZSpan= 2.4 | Vol3D=   482 | Slalom=27 | -> WALL_GRINDER
[TOPOLOGY STAGE1] Layers X4..X9: [12 | 51, 59, 79, 79 | 6] | Axons(to_in=206, internal=297) | RelayBias(0:70, +:26, mid:63, deep:109)
[VERIFY STAGE1] Active=286 (stats=286) | LongAxons=503 | NaN/Inf=0 | 100% PASS
[RENDER BRAIN 1080P] SAVED -> logs/pictures/v33_cinema_s303_1_trained_brain.png | GPU=11.12 ms | Active=286
[RENDER 3D FLIGHT 1080P] SAVED -> logs/pictures/v33_cinema_s303_1_trained_flight3d.png (1920x1080, 1024 pts)
[KEYFRAME SPLIT 1080P] SAVED -> logs/pictures/v33_cinema_s303_split_f085.png (ep2, G=1, C=0, Dyn=0)
[KEYFRAME SPLIT 1080P] SAVED -> logs/pictures/v33_cinema_s303_split_f170.png (ep2, G=1, C=4, Dyn=4)
[VIDEO SPLIT 1080P] SAVED -> logs/pictures/prism_v33_live_split_s303_1080p.mp4 | ep2 (256 frames, G=1, C=4, Dyn=4) | RenderGPU=5521.1 ms (21.57 ms/frame, 46.4 FPS)
[V33 SUMMARY] seed=303 | Base(G=0,C=177,Dyn=4) -> Trained3D(G=2,C=47,Dyn=10,R=-0.290,Clr=1.43) | Active=286 | GPU=5029.5 ms (0.491 ms/pstep)
```
- `logs/pictures/prism_v33_live_split_s303_1080p.mp4`: `1920 x 1080`, 256 frames, `8,9M`
- `logs/pictures/v33_cinema_s303_1_trained_brain.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v33_cinema_s303_1_trained_flight3d.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v33_cinema_s303_split_f085.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
- `logs/pictures/v33_cinema_s303_split_f170.png`: `1920 x 1080`, 8-bit/color RGB, `6,0M`
