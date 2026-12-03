# 🧠 PRISM-NEURO-VOX
[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.24798838.svg)](https://doi.org/10.5281/zenodo.24798838)


**Zero-Multiply, Self-Growing 3D Ternary Neural Tissue on Bare-Metal Vulkan Compute**  
*No Backpropagation · No Supervised Labels (v2+) · No PyTorch/CUDA · Pure C11 + 4 GLSL Compute Shaders*

> Growing 14–18 KB living 3D brains from 10–18 bare I/O seeds directly inside GDDR3 on a **2015 AMD Radeon R7 M360 (384 cores, 3.3 GB Host RAM)** — solving 3-Bit Parity, recovering from 35% focal strokes, flying 6-DoF through moving 3D asteroids, and raytracing itself in **1080p at 46–100 FPS** with zero external libraries.

![Live Split-Screen 1080p Showcase](logs/pictures/v33_cinema_s101_split_f085.png)
*Left: GPU-raytraced 6-DoF drone dodging dynamic 3D asteroids with 7 live lidar beams (`v3.3`). Right: The exact 278-cluster 64B ternary cortex controlling it in real time (`21.52 ms/frame` / `46.5 FPS` @ 1920×1080 on R7 M360).*

---

## ⚡ Why This Exists

Modern deep learning assumes static dense tensors, floating-point matrix multiplies, global backpropagation, and datacenter GPUs. **PRISM-NEURO-VOX** tests the opposite extreme:

1. **64-Byte Cache-Line Neurons:** Every cluster in the `16×16×16` 3D voxel cortex (`4,096` slots = `256 KB` total VRAM) is strictly aligned to a single GPU cache line (`sizeof(NeuroMetaCluster) == 64`).
2. **Zero-Multiply Ternary Forward Pass:** Local and long-range synapses are packed as 2-bit BitNet weights `{-1, 0, +1}` with int8 hysteresis shadow accumulators.
3. **Centroid O(0) Void Skipping:** Inactive 4×4×4 bricks are skipped in hardware via `GL_KHR_shader_subgroup_ballot` (`Wave64`), leaving `92–99.6%` of the grid empty until neurogenesis grows tissue where surprise demands it.
4. **100% Local Biological Learning (Zero Backprop):**
   - **Blind Morphogenesis:** Starts with `0` hidden relays and `0` axons (`10` I/O seeds for Parity/2D, `18` I/O seeds for 3D).
   - **Direct Feedback Alignment (DFA) + Stochastic Ternary Hebbian Plasticity.**
   - **Homeostatic Intrinsic Plasticity:** Automatically differentiates relays into sparse high-threshold non-linear detectors (`Octant-1.85` / `deep` clusters).
   - **Blind Variance Chemotaxis:** Long-range axons autonomously hunt high-variance sensory and relay sources across layers `X4..X9`.
   - **Cerebellar Causal Advantage (v2.2+):** Decoupled per-axis SPSA eliminates state-value confounding and RL spin-traps without any teacher targets.
5. **100% GPU-Resident Pipeline + Zero-Dep 1080p Raytracer:** Physics, lidar, learning, morphogenesis, and Full HD tiled LDS raytracing (`~8 KB` SRAM/Wave64) all run in GDDR3 — plus a 60-line zero-dependency C11 RGB24 PNG encoder and zero-disk `ffmpeg` rawvideo pipe.

---

## 🏗️ System Architecture

```text
┌──────────────────────────────────────────────────────────────────────────────┐
│                     AMD Radeon R7 M360 (GCN 1.2 / RADV ACO)                  │
│                                                                              │
│  [1] shaders/neuro_step_lds.comp   ──► 6x Zero-Multiply 3D DAG forward ticks │
│       (4x4x4 Wave64 + LDS + Ballot)    + Subtick 6: 3-Axis Dopamine DFA      │
│                     │                                                        │
│                     ▼                                                        │
│  [2] shaders/agent_env.comp        ──► 6-DoF 3D Dynamic SDF Arena (20x20x11) │
│       (1-thread GPU physics)           7-Ray 360° Lidar + 4 Moving Asteroids │
│                                        + 3-Axis Cerebellar Causal Advantage  │
│                     │                                                        │
│                     ▼                                                        │
│  [3] shaders/neuro_morpho.comp     ──► Blind Neurogenesis, Ternary Hebbian,  │
│       (Local structural plasticity)    Intrinsic Plasticity, Chemotaxis,     │
│                                        Metabolic Energy Pruning -> O(0) Void │
│                     │                                                        │
│                     ▼                                                        │
│  [4] shaders/neuro_render_lds.comp ──► 1920x1080 Tiled LDS Raytracer (~8 KB) │
│       (8x8 Wave64, 0 divergence)       Mode 0: Full 3D Brain (~10 ms/100 FPS)│
│                                        Mode 1: Live Split-Screen (46.5 FPS)  │
└──────────────────────────────────────────────────────────────────────────────┘
```

### 64-Byte `NeuroMetaCluster` Memory Layout (`include/neuro-vox.h`)

| Offset | Fields | Purpose |
|---|---|---|
| `0..15` | `act`, `trace`, `pred_err`, `energy` | Live activation, eligibility, local DFA error, metabolic budget |
| `16..27` | `w_local_packed`, `w_lat_lo`, `w_lat_hi` | 8× 2-bit ternary weights `{-1,0,+1}` + 8× int8 shadow weights |
| `28..35` | `axon_dst0`, `axon_dst1` | 2 dynamic long-range chemotaxis axons (`0xFFFFFFFF` = unattached) |
| `36..47` | `morph_x`, `morph_y`, `morph_z` | EMA mean, EMA variance/info score, error magnitude |
| `48..63` | `flags_role`, `active_mask`, `seed_hash`, `crc32c` | Role, homeostatic bias tag/shadow, age, bitmask, spatial PRNG, integrity |

---

## 🖥️ Reference Hardware & Thermal Envelope

All numbers below were measured on real bare-metal hardware (no simulation estimates, `0 NaN/Inf`, `100% PASS` topology verification across every run):

| Component | Specification / Measured Envelope |
|---|---|
| **Discrete GPU** | AMD Radeon R7 M360 (`RADV ICELAND` / Topaz XT, GCN 1.2, `tsPeriod = 37.04 ns`) |
| **Host System** | AMD Beema APU, `3338 MB` total RAM, Arch/Linux, `RADV_PERFTEST=aco DRI_PRIME=1` |
| **Toolchain** | `clang 23.1.4` (`-std=c11 -Wall -Wextra`, **0 errors, 0 warnings**), `glslc` (`vulkan1.2`) |
| **Dependencies** | `-lvulkan -lm` only (optional `ffmpeg` CLI for direct MP4 streaming) |
| **Thermals & Power** | dGPU `48–56°C`, CPU `46–55°C`, total package `24–39 W` |
| **Compute Speed** | `~0.44–0.49 ms` per full 3D physics step (6 forward ticks + 3D SDF + DFA + morphogenesis) |
| **1080p Render Speed** | **`9.62–10.41 ms`** full 3D brain (**~98–104 FPS**), **`21.52 ms`** live split-screen (**46.5 FPS**) |

---

## 📊 Experimental Milestones (`v1.0 → v3.3`)

### 1. Blind-Seed 3-Bit Parity & 35% Focal Stroke Regeneration (`v1.0.1` / `v1.1`)

Starting from **10 bare I/O clusters** (`6` inputs on `X=4`, `4` outputs on `X=9`, `0` relays, `0` axons), the tissue grows a non-linear 3D detector core solving all 8 octants of 3-Bit Parity (`100%` frozen eval, `lr=0`). Then **35% of the central cortex** around `(6.5, 7.5, 7.5)` is ablated back into Centroid O(0) void and left to regenerate.

**Result: `6/6` blind seeds (`100%`) recovered to `8/8` accuracy in `0.53–1.12 s` of GPU time.**

| Blind Seed | Stage 1 (Pre-Stroke) | 35% Focal Stroke | Healed `8/8` Time (GPU) | Final Active | Crater Refilled | Notable Effect |
|---|---|---|---|---|---|---|
| `505` | `7/8` (`MAE 0.566`) | `-71` → `4/8` | `+5120 st` (**`533.5 ms`**) | `299` (`0.544`) | `98.6%` (`70/71`) | **Therapeutic Stroke** (`7/8 → 8/8`) |
| `303` | `8/8` (`0.471`, `585.7 ms`) | `-102` → `4/8` | `+5632 st` (**`587.9 ms`**) | `300` (`0.533`) | **`100.0%`** (`102/102`) | Symmetric regrowth time |
| `1337` | `8/8` (`0.584`, `635.8 ms`) | `-102` → `4/8` | `+7168 st` (`745.8 ms`) | `300` (`0.551`) | `99.0%` (`101/102`) | Better MAE post-stroke |
| `202` | `6/8` (`MAE 0.514`) | `-73` → `4/8` | `+7680 st` (`800.3 ms`) | `300` (`0.641`) | **`100.0%`** (`73/73`) | **Therapeutic Stroke** (`6/8 → 8/8`) |
| `101` | `8/8` (`0.642`, `902.0 ms`) | `-102` → `4/8` | `+8192 st` (`852.0 ms`) | **`253`** (`0.481`) | `95.1%` (`97/102`) | Leaner & sharper post-stroke |
| `404` | `8/8` (`0.534`, `639.4 ms`) | `-101` → **`1/8`** | `+10752 st` (`1115.2 ms`) | **`211`** (`0.551`) | `82.2%` (`83/101`) | Survived catastrophic `1/8` drop |

| Healthy `8/8` (`300` clusters) | Focal 35% Crater (`198` clusters, `4/8`) | Healed `8/8` (`233` clusters, `86.3%` refill) |
|---|---|---|
| ![Healthy Brain](logs/pictures/v11_surgery_s101_1_healthy.png) | ![Crater Brain](logs/pictures/v11_surgery_s101_2_crater.png) | ![Healed Brain](logs/pictures/v11_surgery_s101_3_healed.png) |

*(36-frame 360° 1080p orbit rendered in `365.39 ms` total GPU time / `98.5 FPS`: [`logs/pictures/brain_v11_orbit.mp4`](logs/pictures/brain_v11_orbit.mp4))*

---

### 2. Embodied 2D SDF Slalom & Mid-Flight Neurosurgery (`v2.2` / `v2.3`)

Transitioning from boolean logic to closed-loop embodied RL (`0` teacher labels). Adding **Cerebellar Causal Advantage** (`v2.2`) eliminated the naive TD spin-trap and unlocked aggressive high-speed pillar slalom (`1,024` frozen eval steps, `lr=0, eps=0`, `~3.7 s` GPU training):

| Blind Seed (`v2.2`) | Untrained Baseline (`Goals / Cols / Rew`) | Trained Brain (`Goals / Cols / Rew`) | Active / `deep` | Peak Episode Audit |
|---|---|---|---|---|
| **`202`** 🥇 | `2 / 132 / -0.739` | **`20 / 13 / +0.937`** (`×10` goals, `÷10` cols!) | `265 / 102` | `ep2: 5G / 1C` (`SLALOM_NAV`), `ep3: 6G / 3C` |
| **`303`** 🥈 | `3 / 141 / -0.613` | **`20 / 38 / +0.685`** | `252 / 103` | `5` goals in every single episode |
| **`101`** | `3 / 162 / -0.808` | **`13 / 63 / +0.332`** | `222 / 81` | `ep1: 4G / 10C`, `ep3: 4G / 17C` |
| **`404`** | `2 / 205 / -1.031` | **`8 / 44 / +0.187`** | `195 / 96` | `ep2: 0G / 2C` (`EXPLORER`) |

**Mid-Flight 35% Focal Stroke (`v2.3`):** Ablating 35% of the central cortex induced textbook **motor hemineglect (`circling syndrome` / `SPIN_TRAP`, `0` goals in `5/5` runs)**. After `4,096` steps (`1.86 s` GPU) of live flight recovery, `seed 202` refilled `81.0%` of the crater and jumped **`4G → 0G (stroke) → 13G (healed)`**, while `seed 101` refilled `96.7%` and improved from `11G/91C (-0.068)` to **`12G/46C (+0.270)`**.

| Healthy Cruise (`130` cl, `4G/14C`) | Post-Stroke Hemineglect (`88` cl, `0G/55C`) | Healed Slalom (`238` cl, `13G/53C`) |
|---|---|---|
| ![Healthy Arena](logs/pictures/v23_surgery_s202_1_healthy_arena.png) | ![Stroke Arena](logs/pictures/v23_surgery_s202_2_crater_arena.png) | ![Healed Arena](logs/pictures/v23_surgery_s202_3_healed_arena.png) |
| ![Healthy 2D Brain](logs/pictures/v23_surgery_s202_1_healthy_brain.png) | ![Stroke 2D Brain](logs/pictures/v23_surgery_s202_2_crater_brain.png) | ![Healed 2D Brain](logs/pictures/v23_surgery_s202_3_healed_brain.png) |

---

### 3. 6-DoF 3D Dynamic Flight, Moving Asteroids & 360° Wing-Flank Radar (`v3.2` / `v3.3`)

Scaling to a full `20×20×11` 3D volume with **3 vertical spires, 2 aerial horizontal beams at `Z=0`, and 4 orbiting 3D asteroids**, controlled by `18` blind I/O seeds (`12` sensors on `X=4`: 5 front/vertical lidar + 3D goal bearing + optical flow + 3 wing-flank `±90°` radar channels; `6` motor clusters on `X=9`: Yaw, FPV Angle-Mode Pitch, Throttle).

- **360° Wing-Flank Radar (`v3.3` vs `v3.2`):** Slashed moving-asteroid collisions (`DynAst`) by **3.1×** across the 4-seed suite (`59 → 19`).
- **Flawless Zero-Hit 3D Flight (`seed 303`):** `Base(0G, 177C, Dyn=4)` → **`Trained(7G, 20C, Dyn=3, AvgReward=+0.203, Clr=1.52)`**, with **`ep0: 2 Goals / 0 Static Hits / 0 Asteroid Hits`**.
- **3D Mid-Flight Surgery (`v3.2`, `seed 101`):** A 35% focal stroke triggered severe **3D vertical corkscrew spins (`0G / 159C`)**; in `2.97 s` of GPU flight, the brain refilled **`88.0%` (`81/92`)** of its core and restored static collision avoidance **1:1 (`187 → 35 → 159 → 36`)**.

| Blind Seed (`v3.3`) | Untrained 3D Baseline (`G / Cols / DynAst`) | Trained 6-DoF 3D (`G / Cols / DynAst`) | `AvgReward` / `Clr` | Active / Axons | Highlight |
|---|---|---|---|---|---|
| **`303`** 🏆 | `0 / 177 / 4` | **`7 / 20 / 3`** (`÷8.9` cols!) | **`+0.203`** / **`1.52`** | `294 / 518` | **`ep0: 2G / 0C (0S, 0D)` Flawless!** (`3× 3D_SLALOM`) |
| **`101`** *(suite)* | `0 / 192 / 5` | `2 / 28 / 6` (`÷6.9` cols) | `-0.202` / `1.49` | `274 / 473` | `3×` fewer asteroid hits vs `v3.2` |
| **`404`** | `0 / 200 / 2` | `2 / 45 / 10` (`÷4.4` cols) | `-0.309` / `1.46` | `275 / 474` | `2× 3D_NAVIGATOR`, `2×` fewer `DynAst` |
| **`202`** | `0 / 158 / 4` | `2 / 86 / 0` | `-0.733` / `1.05` | `288 / 501` | **`0` dynamic asteroid collisions** in 1,024 steps |

| 3D Flight Before (Flat 2D Rails) | 3D Post-Stroke Vertical Corkscrews | 3D Healed Flight (`88%` Core Refill) |
|---|---|---|
| ![3D Before](logs/pictures/v32_surgery3d_s101_0_before_flight3d.png) | ![3D Crater](logs/pictures/v32_surgery3d_s101_2_crater_flight3d.png) | ![3D Healed](logs/pictures/v32_surgery3d_s101_3_healed_flight3d.png) |

| Live 1080p Split-Screen (`f170`) | 12-Sensor 6-DoF 3D Cortex (`11.08 ms`) | Triple-Panel 3D Flight Map (`v3.3`) |
|---|---|---|
| ![Split f170](logs/pictures/v33_cinema_s101_split_f170.png) | ![3D Brain v33](logs/pictures/v33_cinema_s101_1_trained_brain.png) | ![3D Map v33](logs/pictures/v33_cinema_s101_1_trained_flight3d.png) |

🎥 **Full 1080p Live Split-Screen Video (`46.5 FPS` GPU raytrace, zero temp PNGs):** [`logs/pictures/prism_v33_live_split_s101_1080p.mp4`](logs/pictures/prism_v33_live_split_s101_1080p.mp4)

---

## 🛠️ Build & Reproduce

### Requirements
- Vulkan 1.2 compatible GPU + driver (tested on Mesa `RADV` ACO)
- `clang` (or `gcc`), `glslc` (from `shaderc`), `make`
- Optional: `ffmpeg` (only if using `--video-mp4`)

### Compile
```bash
make clean && make all
```

### Run 6-DoF 3D Dynamic Flight + Live 1080p Split-Screen MP4 (`v3.3`)
```bash
mkdir -p logs/pictures

# Flawless zero-hit showcase (seed 303) + 256-frame 1080p split-screen MP4
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 10240 --max 320 --seed 303 --quiet-csv --verify \
  --render-prefix logs/pictures/v33_cinema_s303 \
  --video-frames 256 --video-mp4 logs/pictures/prism_v33_live_split_s303_1080p.mp4
```

### Run 3D Mid-Flight 35% Focal Surgery
```bash
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 10240 --rec-steps 6144 --max 320 --seed 101 \
  --lesion-pct 35 --lesion-mode focal --quiet-csv --verify \
  --render-prefix logs/pictures/v33_surgery3d_s101
```

### CLI Flags Reference
| Flag | Default | Description |
|---|---|---|
| `--steps N` | `10240` | Stage 1 blind-seed development physics steps |
| `--rec-steps N` | `0` | Stage 2 post-stroke regeneration steps (`>0` enables surgery) |
| `--lesion-pct P` | `0` | Percentage of relay cortex ablated to Centroid O(0) (`e.g. 35`) |
| `--lesion-mode M` | `focal` | `focal` (central 3D sphere crater) or `diffuse` (random ablation) |
| `--max N` | `320` | Hard metabolic cluster cap (out of 4,096 grid slots) |
| `--seed S` | `101` | Deterministic spatial PRNG seed |
| `--render-prefix P` | `NULL` | Saves 1080p brain PNG, triple-panel 3D flight PNG, and split keyframes |
| `--video-frames N` | `0` | Replays best frozen episode into live 1080p split-screen frames |
| `--video-mp4 PATH` | `NULL` | Pipes raw RGBA frames directly into `ffmpeg` H.264 MP4 (zero disk temp) |
| `--verify` | `off` | Full VRAM readback topology, axon, and `NaN/Inf` integrity audit |
| `--quiet-csv` | `off` | Suppresses per-256-step CSV telemetry rows |

---

## 📁 Repository Layout

```text
├── include/neuro-vox.h          # 64B NeuroMetaCluster + 256B AgentState contracts
├── shaders/
│   ├── neuro_step_lds.comp      # Zero-multiply 3D ternary DAG + LDS + Wave64 ballot + DFA
│   ├── neuro_morpho.comp        # Blind neurogenesis, intrinsic plasticity, chemotaxis, pruning
│   ├── agent_env.comp           # 6-DoF 3D dynamic SDF world, 7-ray 360° lidar, 3-axis SPSA
│   └── neuro_render_lds.comp    # Dual-mode 1080p tiled LDS raytracer (Brain & Live Split-Screen)
├── src/main_deploy.c            # Bare-metal Vulkan host, zero-dep PNG writer, trajectory forensics
├── logs/pictures/               # Verified 1080p PNG triptychs & MP4 videos
└── Makefile                     # Zero-dependency C11 + SPIR-V build
```

---

## 🔬 Honest Engineering Notes

- **Why `RADV_PERFTEST=aco`?** Mesa's ACO compiler produces tightly scheduled Wave64 GCN 1.2 code for the 8 KB LDS raytracer and `subgroupBallot` paths without spilling registers.
- **Stochasticity across runs:** Because neurogenesis and blind chemotaxis depend on atomic race order across 64 concurrent Wave64 workgroups, exact cluster counts vary slightly between runs of the same seed while macro-behavior (collision suppression, 3D altitude mastery, post-stroke regeneration) stays consistent across blind seeds.
- **Zero cherry-picked physics:** Every reported metric (`Goals`, `Cols`, `DynAst`, `AvgReward`) is measured under strict **Frozen Eval** (`lr = 0`, `eps = 0`, `PoolA` backed up and restored) across 4 corner starts at opposite altitudes (`Z = ±2.8..±3.2`).


## 📜 License

**PRISM-NEURO-VOX** is dual-licensed under **GNU AGPLv3** ([`LICENSE`](LICENSE)) for open-source and academic research, and a separate **Commercial License** ([`COMMERCIAL-LICENSE.md`](COMMERCIAL-LICENSE.md)) for proprietary, closed-source, or commercial deployments. See [`NOTICE`](NOTICE) for attribution requirements.
