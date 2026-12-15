# 🧠 PRISM-NEURO-VOX
[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.24798838.svg)](https://doi.org/10.5281/zenodo.24798838)

**Domain-Blind 3D Neuro-Voxel Organisms, Sexual Reproduction & Pure Physical Culture on Bare-Metal Vulkan Compute (`v8.5.1 PURE CULTURE`)**  
*No Backpropagation · Zero Domain Hardcoding (`PURITY_HITS = 0`) · Subgroup-Agnostic (`SG_HITS = 0`) · Pure C11 + GLSL Compute*

> Evolving `PRS7` hybrid 3D brains (`1,699` frozen subcortical nodes + dense LDS neocortex) inside a **2015 AMD Radeon R7 M360 (384 cores, RADV ACO)** — from zero-shot multi-world benchmarks to **16-agent subterranean colonies** digging an infinite Fog-of-War cavern (`120` aspects, `20` reactions, **`0.51 MB` VRAM** for 129 bricks), crafting bronze and fused glass blind, raising `Gen 4` offspring via `XX × XY` meiosis, and building culture with **zero telepathy and zero neural shortcuts**.

![PRISM v8.5.1 Cavern Colony 1080p Showcase](logs/media/cavern_final.png)
*Left: 2D voxel slice of the procedural Fog-of-War cavern (`v1` ancient tunnels + `v2` Deep Strata veins, hearths, and resources). Right: 3D isometric cavern & live social bond network (`ALLY` / `KIN`) driven by domain-blind `PRS7` brains on R7 M360.*

---

## ⚡ Why This Exists

Modern AI scales static dense tensors with global backprop on datacenter GPUs, while most "artificial life" simulations cheat with hardcoded RPG rules (`if (is_elder) boost_learning()`). **PRISM-NEURO-VOX** pushes the opposite extreme:

1. **Strict Neural Blindness (`PURITY_HITS = 0`):** Every file under `neuro/` is audited by grep to contain **zero** world concepts (`cavern`, `heist`, `food`, `goal`, `is_elder`, `collective`, etc.). Brains only perceive 8 anonymous sensory channels (`WorldPack` + `WorldAttr`) and output 6-DoF motor vectors.
2. **Dual-Tier `PRS7` Hybrid Cortex (`Subcortex + Dense 1D LDS Neocortex`):**
   - **Frozen `float32` CSR Subcortex:** Crystallized ancestral reflex blocks (`SubBlocks = 2`, `SubNodes = 1,699`) routed by a subgroup-agnostic Mahalanobis Thalamus with `0%` catastrophic forgetting.
   - **Dense 1D LDS Neocortex (up to `2,048` active cells):** `SelfBornEyes` emergent channel receptors, zero-multiply ternary BitNet weights `{-1, 0, +1}`, continuous 6D Cognitive DNA (`Lin / Bind / Veto / Delta / Mem / Loop`), CfC liquid time-constants, 4-pole `fp16` Diagonal RTRL, and 2-bit ternary Highway Error Projections (`HEP`).
   - **System-2 EFE + `4.0 KB` DreamerV3 Critic + Executive `F1–F4`:** Symlog 16-bin twohot critic with online `p5/p95` quantile norm, 1-step Sophisticated Inference, Wish Engine, Active Fovea Gaze (`F1`), interruptible Macro-Actions (`F2`), Dale's Law E/I + 4 neuromodulators (`F3`), and morphogen-guided `NDP` mitosis (`F4`).
3. **Biological `XX × XY` Reproduction & Zero-Lobotomy Gestation (`PRS7`):**
   - Only `XY` males distill `.pseed` gametes (50/50 `X`/`Y`-sperm meiosis); only `XX` females gestate (`--implant`, `--gestate`).
   - Mothers save exact pre-pregnancy cognitive, critic, wish, and executive state (`--save-mother`, zero lobotomy), while newborns inherit both subcortical reflex blocks and neocortical cognitive DNA plus a `~73%` Codebook Iterated Learning Bottleneck (`--birth`).
4. **Pure Physical & Social Culture (`v8.5.1` — Zero Telepathy):**
   - Centralized collective-mind overlays were completely removed. Culture emerges strictly from **material stigmergy** (tunnels, hearths, frescoes, sanctuaries), local 16-symbol `Codebook` signaling (FSCL + MHNG), Tit-for-Tat reciprocal `bond`, exact Hamilton kinship `kin_r`, Leading-Eight (`L1–L8`) reputation, autonomous `SLEEP` + `Startle Wake`, and 48-tick Last Will `Memorials`.
5. **Infinite Procedural Fog-of-War Cavern with Zero-Wipe Expansions:**
   - Unexplored rock costs **`0` bytes of VRAM**. Sparse `8×8×8` bricks (`4,128 B` each, max `2,048` bricks = `~8.1 MB` VRAM pool) allocate lazily at the fog frontier and lock their immutable `gen_version` (`v1`, `v2`, ...). New `+60`-aspect world packs spawn strictly beyond unexplored walls without wiping ancient tunnels or settlements.

---

## 🏗️ System Architecture

```text
┌──────────────────────────────────────────────────────────────────────────────┐
│                     AMD Radeon R7 M360 (GCN 1.2 / RADV ACO)                  │
│                                                                              │
│  [1] cartridges/eco3d/shaders/cavern_world.comp                              │
│       Sparse 8x8x8 Bricks (v1/v2) + Fog-of-War ──► 8 Anonymous Bus Channels  │
│                     │                                                        │
│                     ▼                                                        │
│  [2] neuro/shaders/thalamus_route.comp + subcortex_csr.comp                  │
│       Mahalanobis Router + LDS-Fused Frozen Subcortex (0% interference)      │
│                     │                                                        │
│                     ▼                                                        │
│  [3] neuro/shaders/neocortex_{eyes,step,learn}_dense.comp + system2_efe.comp │
│       SelfBornEyes -> Dense 1D LDS (5 subticks) -> 4KB DreamerV3 EFE Critic  │
│       4-Pole fp16 RTRL · 2-bit HEP · F1-F4 Exec · O-Info/REPAIR/1D-BMR Sleep │
│                     │                                                        │
│                     ▼                                                        │
│  [4] cartridges/eco3d/shaders/cavern_phys.comp  (120 Aspects · 20 Reactions) │
│       Expensive Digging · Roof Cave-Ins · Metallurgy · Fauna · Hydraulics    │
│       Tit-for-Tat Bonds · Hamilton kin_r · XX x XY Mating · Last Will        │
│                     │                                                        │
│                     ▼                                                        │
│  [5] engine/render_1080p.c + atlas/atlas_export.c                            │
│       Zero-Dep 1080p PNG + ffmpeg MP4 Pipe · Mermaid Pedigree & Culture Maps │
└──────────────────────────────────────────────────────────────────────────────┘
```

### Core Binary Contracts (`std430` / C11 `_Static_assert` Verified)

| Structure | Size | File | Purpose |
|---|---|---|---|
| **`NeuroMetaCluster`** | `64 B` | `include/prism_neuro.h` | 1 GPU cache line: activation, trace, local error, 8× ternary + int8 shadow weights, 2 long axons, EMA morph stats |
| **`PrismFileHeader`** | `64 B` | `include/prism_subcortex.h` | `PRS7` chunked brain header (`SUBC`, `NVXS`, `CRIT`, `WISH`, `CDBC`, `DORM`, `EXEC`) + `O(1)` 6D DNA centroid mate check |
| **`PrismExecState`** | `64 B` | `include/prism_executive.h` | Active Fovea Gaze (`F1`), Macro-Action TTL/target (`F2`), packed `DA/ACh/NE/5-HT` neuromodulators (`F3`), `NDP` births (`F4`) |
| **`CavernVoxel` / `CavernBrick`** | `8 B` / `4,128 B` | `include/prism_cavern.h` | Packed material (`1..120`), dig HP, temp, gas/moisture, glow/resonance, roof stress, stigmergy mark; `8×8×8` brick + immutable `gen_version` |
| **`AspectDef` / `ReactionRule`** | `32 B` / `16 B` | `include/prism_cavern.h` | Data-driven physics tables (hardness, dig energy/fatigue tax, thermal emit, calories, toxicity, acoustic resonance, cross-pack reactions) |
| **`EcoAgentMeta` / `EcoWorldState`** | `112 B` / `38,592 B` | `include/prism_eco.h` | Live metabolism (`energy`, `health`, `fatigue`, `warmth`), packed `held_item`/noise, `lineage_hash`, `parent_xx/xy`, `EcoSocialMatrix` |

---

## 🖥️ Reference Hardware & Runtime Envelope

All numbers below were measured on real bare-metal hardware (`PURITY_HITS = 0`, `SG_HITS = 0`, `NaN = 0` across every run):

| Component | Specification / Measured Envelope |
|---|---|
| **Discrete GPU** | AMD Radeon R7 M360 (`RADV ICELAND` / Topaz XT, GCN 1.2, `SG = 64`, `ballot = 1`, `tsPeriod = 37.04 ns`) |
| **Host System** | Linux, `RADV_PERFTEST=aco DRI_PRIME=1`, optional `/dev/hetero_accel` (`CoreShield Head2/3`, `DPM_Lock 1021/1000 MHz`, `--no-ring0` fallback) |
| **Toolchain** | `clang` (`-std=c11 -O3 -march=native -Wall -Wextra`), `glslc` (`--target-env=vulkan1.2`) |
| **Dependencies** | `-lvulkan -lm` only (optional `ffmpeg` CLI for direct 1080p MP4 / GIF piping) |
| **Subcortex Eval Speed** | **`0.544–0.705 ms/pstep`** (`~557–722 ms` per 1,024-step frozen 4-episode eval) |
| **Gestation Swarm Speed** | **`1.985–2.488 ms/pstep`** (16 parallel hybrid organisms in `DENSE_1D_LDS` mode) |
| **Cavern Colony Speed** | **`~413 steps/sec`** (`~74,376` live 16-agent physics + learning steps per 3-minute wall-clock epoch) |
| **Cavern VRAM Footprint** | **`0.51 MB` VRAM** for `129 / 2,048` open `8×8×8` bricks (`~8.1 MB` hard cap at full 2,048-brick pool) |

---

## 📊 Experimental Milestones (`v8.3.0 → v8.5.1 PURE CULTURE`)

### 1. Zero-Wipe Subterranean Colony Progression (`eco3d` — 3-Min Epochs, 1 Day = 1 Min)

All three epochs ran sequentially on the **same persistent `eco_world.bin` + `.cav` cavern** with wall-clock `180s` epochs (`60s` day/night cycles, 3 full days per epoch) and instant early-exit on colony extinction.

| Epoch / Build | Active Cohort | Bricks Opened (`VRAM`) | Aspects Discovered | Key Emergent Events (Zero Hints, `PURITY_HITS = 0`) |
|---|---|---|---|---|
| **Epoch 0** (`v8.3.0`, `gen_ver=1`) | `16/16 → 1/16` (`8 XX + 8 XY`) | `74 → 111` (`v1=111`, `0.44 MB`) | **`29 / 60`** | Excavated `396` voxels, triggered `FiredBrick`, `CoalHearth`, `SporeBloomFood`, `SaltPreserves`, `CrackedBasalt`, `ResinMasonry`, `SlimeTorch`, `CaveInRubble`; `8` live matings → **4 `PRS7` newborns (`Gen 2..4`)** |
| **Epoch 1** (`v8.4.0`, `gen_ver=2`) | `1/16 → 0/16` (`agent_12` solo) | `111 → 113` (`v1=111, v2=2`, `0.44 MB`) | **`30 / 120`** | **Zero-wipe upgrade verified:** all `111` `v1` bricks preserved intact; solo survivor breached fog frontier into `v2`, crafted **`[100] FermentPaste`**, perished at `02:21/03:00` → instant `[CAVERN EXTINCTION ABORT]` |
| **Epoch 2** (`v8.5.1 PURE CULTURE`) | `4/16 → 2/16` (4 orphans `Gen 2..4`, **0 telepathy**) | `113 → 129` (`v1=111, v2=18`, **`0.51 MB`**) | **`34 / 120`** | Descendants dug `92` voxels into `v2` Deep Strata, discovered **`[62] TinOre`** & **`[79] BurrowLarva`**, blindly crafted **`[91] BronzeShard`** & **`[99] FusedGlass`**, mated → birthed `Gen 3` `XY` son (`Viability = 100.0/100`), `[ECO LUCID REM] MeanAct=0.513 | Surprise=0.021` |

### 2. Verified `v8.5.1` Descendant Reproduction & Zero-Shot Multi-World Audit

During Epoch 2 (`v8.5.1 PURE CULTURE`), `Slot #0` (`child_e2_s0x1_0.pnv`, `XY Male`, `Gen 2`, `Age = 74,376`) and `Slot #1` (`child_e2_s2x1_1.pnv`, `XX Female`, `Gen 2`) mated live inside the cavern and produced a `Gen 3` `XY` male via native `PRS7` meiosis + gestation:

| Brain Artifact (`PRS7 SubBlocks=2`) | Role / Lineage | `Heist3D` Frozen Eval (`lr=0, eps=0`) | `Viability` | `CodebookEnt` / Chunks |
|---|---|---|---|---|
| `child_e2_s0x1_0.pnv` | Sire (`XY`, `Gen 2`, `Age 74,376`) | `Heists=4 | Keys=4 | Alarms=0 | WallCols=3 | R=+0.383` | **`100.0/100`** | `[SUBC, WISH, DORM, EXEC]` |
| `child_e2_s1x0_0.pnv` | Newborn (`XY`, `Gen 3`, `Age 0`) | Gestation `Base(0H, 339C) → Trained(3H, 22C, R=+0.249)` | **`100.0/100`** | **`0.914`** · `NeoActive=380`, `SelfBornEyes=64`, `NonLinOps=310` |

### 3. Visual Showcases & 1080p Cavern Renders

| Day 1 — Initial Excavation (`eco3d`, 1080p) | Day 3 — Deep Strata Breach (`v2`, 1080p) | Final Colony State (`eco3d`, 1080p) |
|---|---|---|
| ![Cavern Day 1](logs/media/cavern_day1.png) | ![Cavern Day 3](logs/media/cavern_day3.png) | ![Cavern Final](logs/media/cavern_final.png) |

![Cavern Colony Timelapse Preview](logs/media/cavern_preview.gif)

🎥 **Full 1080p Cavern Excavation & Social Network Timelapse (zero-disk `ffmpeg` rawvideo pipe):** [`logs/media/cavern_timelapse.mp4`](logs/media/cavern_timelapse.mp4)

---

### 4. Data-Driven Cavern World (`120` Aspects · `20` Emergent Reactions)

| Pack / Strata | Domains (`10` Aspects Each) | Notable Emergent Physics & Cross-Pack Reactions |
|---|---|---|
| **Pack #1** (`ID 1–60`, `v1`) | Geology (`SoftClay`→`Obsidian`), Cave Biology (`GlowMoss`, `RootTuber`, `ToxicMold`), Fluids/Gases (`GroundWater`, `MethanePocket`, `CO2Fog`), Reaction Products, Structural Stress, Acoustic/Sanctuary Crystals | `Clay + Heat → FiredBrick` · `Coal + Spark → CoalHearth` · `Spore + Water → SporeBloomFood` · `Salt + Root → SaltPreserves` · `Methane + Spark → BLAST_3x3` · `Basalt + Water → CrackedBasalt` · Unsupported wide roofs trigger `CaveInRubble` |
| **Pack #2** (`ID 61–120`, `v2 Deep Strata`) | Metallurgy & Geothermal (`CopperOre`, `TinOre`, `Sulfur`, `MagmaVein`, `Pyrite`), Living Fauna (`BurrowLarva`, `SilkWeaver`, `ChitinCrab`, `CavernStalker`), Hydraulics (`PressAquifer`, `AcidSeep`, `CrudeOil`), Proto-Tech, Piezo-Conduction, Material Relics | `Copper + Tin → BronzeShard` (**3× dig efficiency**) · `Quartz + Magma → FusedGlass` · `RootTuber + Water → FermentPaste` · `Sulfur + Hearth → SulfurWard` (repels noise-hunting `CavernStalker`) · `Pyrite + Methane → BLAST_3x3` · `PressAquifer` breaches flood tunnels |

### 5. Pluggable 3D Cartridges & Civilization Atlas (`atlas/`)

| Cartridge | Domain | Primary Cognitive Test |
|---|---|---|
| **`eco3d`** | Infinite Fog-of-War Cavern | Survival, digging, 120-aspect reactions, social bonds, `XX × XY` colony lineage |
| **`maze3d`** | 3D Slalom & Asteroid Storm | 6-DoF flight, dynamic obstacle avoidance, 1080p trajectory render |
| **`chase3d`** | 3D Pursuit & Evasion | Prey capture under active hunter threat |
| **`literacy3d`** | 3D Glyph Classification (`O/X/L/T`) | Shape-invariant visual recognition without portal hints |
| **`discovery3d`** | Monochrome + Spectral Classification | `SelfBornEyes` emergent channel discovery (`WorldAttr`) |
| **`loophole3d`** | Rule-Exploitation Arena | Hidden kill-switches, phantom walls, and stealth speed limits |
| **`heist3d`** | Multi-Step Security Vault | Sequential key/breaker acquisition, ceiling vents, scanner dodging |

Every `eco3d` epoch also auto-exports four inspectable files under `atlas/` (Mermaid `.mmd` files render natively on GitHub):
- [`atlas/genetic_map/pedigree.mmd`](atlas/genetic_map/pedigree.mmd) — `XX`/`XY` ancestry graph with generation, lineage hashes, and epistemic rank.
- [`atlas/cultural_map/culture_network.mmd`](atlas/cultural_map/culture_network.mmd) — Pure social graph (`ALLY` / `KIN` bonds, digging, cooking, mutual aid).
- [`atlas/fusion_view/gene_x_culture.mmd`](atlas/fusion_view/gene_x_culture.mmd) — Bloodline × cross-clan alliance overlay.
- [`atlas/world_map/cavern_report.txt`](atlas/world_map/cavern_report.txt) — 2D ASCII slice (`z = 0`), VRAM footprint, `v1`/`v2` brick breakdown, and discovered aspect inventory.

---

## 🛠️ Build & Reproduce

### Requirements
- Vulkan 1.2 compatible GPU + driver (tested on Mesa `RADV` ACO)
- `clang`, `glslc` (from `shaderc`), `make`, `libvulkan-dev`
- Optional: `ffmpeg` (only if recording 1080p MP4 timelapses)

### Compile
```bash
make clean && make
```

### Run the Procedural Cavern Colony (`v8.5.1 PURE CULTURE`)
```bash
# Default: 3-minute epoch, 1-minute day/night cycle, Packs #1–#2 (120 aspects)
bash scripts/run_cavern_genesis.sh

# Fresh world reset with custom timing:
CAVERN_RESET=1 EPOCH_SEC=180 DAY_SEC=60 CAVERN_GEN_VER=2 bash scripts/run_cavern_genesis.sh
```

### Run Standalone Benchmarks, `PRS7` Breeding & 1080p Renders
```bash
# Zero-shot Heist3D eval + full VRAM/purity topology verification
RADV_PERFTEST=aco DRI_PRIME=1 ./build/prism-cli --cartridge heist3d --steps 0 \
  --world-stage 0 --seed 303 --eval-unseen --verify \
  --load-brain gene_pool/v8_sovereign_g3.pnv

# Render 1080p 3D Flight trajectory (maze3d)
RADV_PERFTEST=aco DRI_PRIME=1 ./build/prism-cli --cartridge maze3d --steps 0 \
  --world-stage 2 --seed 303 --eval-unseen \
  --load-brain gene_pool/v8_sovereign_g3.pnv \
  --render-prefix logs/media/maze3d

# Full multi-lineage MAP-Elites + DRQ + Leading-Eight production sweep
bash scripts/run_v8_production_sweep.sh
```

### CLI Flags Reference (`apps/prism_cli.c`)
| Flag | Default | Description |
|---|---|---|
| `--cartridge NAME` | `maze3d` | `eco3d`, `maze3d`, `chase3d`, `literacy3d`, `discovery3d`, `loophole3d`, `heist3d` |
| `--steps N` | `30720` | Training steps (`0` = frozen 4-episode zero-shot evaluation) |
| `--max N` | `1000` | Metabolic neocortex cluster cap |
| `--load-brain PATH` / `--save-brain PATH` | `NULL` | Load or save `PRS7` chunked (or legacy `PNV1`) brain |
| `--distill PATH` / `--distill-keep F` | `0.35` | Distill `XY` male `.pseed` meiosis gamete (`50/50` X/Y sperm) |
| `--implant PATH` / `--gestate` | `off` | Implant male gamete into `XX` female host and run gestation swarm |
| `--save-mother PATH` / `--birth PATH` | `NULL` | Save zero-lobotomy mother & extract newborn `PRS7` child |
| `--eco-world PATH` / `--eco-init-roster TSV` | `NULL` | Persistent `eco_world.bin` (+ `.cav` bricks) and 16-agent colony roster |
| `--eco-seat-list TSV` / `--eco-mating-out TSV` | `NULL` | Seat newborns into dead slots / export live `XX × XY` mating pairs |
| `--epoch-sec S` / `--day-sec D` | `180` / `60` | Real-time wall-clock epoch duration and day/night cycle length |
| `--cavern-gen-ver V` | `2` | World expansion version (`1` = 60 aspects, `2` = 120 aspects) for newly opened bricks |
| `--social-norm N` | `5` | Leading-Eight indirect reciprocity norm (`0..7` → `L1..L8`, default `L6` Stern Judging) |
| `--drq-archive BIN` / `--map-elites BIN` | `NULL` | Update `8–16` champion DRQ sparring roster and `4×4` Baldwin MAP-Elites grid |
| `--render-prefix PREFIX` | `NULL` | Save 1080p PNG renders (flight trajectory / cavern keyframes) |
| `--verify` / `--quiet-csv` / `--no-ring0` | `off` | Full topology & `NaN` audit / suppress CSV spam / disable `/dev/hetero_accel` |

---

## 📁 Repository Layout

```text
├── apps/
│   └── prism_cli.c                # Unified CLI entrypoint for all 7 cartridges & PRS7 breeding
├── atlas/
│   ├── atlas_export.c             # Mermaid pedigree, pure culture network & ASCII cavern exporter
│   ├── genetic_map/               # Auto-exported pedigree.mmd
│   ├── cultural_map/              # Auto-exported culture_network.mmd
│   ├── fusion_view/               # Auto-exported gene_x_culture.mmd
│   └── world_map/                 # Auto-exported cavern_report.txt
├── cartridges/
│   ├── eco3d/                     # Infinite Fog-of-War cavern (p1 + p2 aspects, cavern_{world,phys}.comp)
│   ├── maze3d/ chase3d/ literacy3d/ discovery3d/ loophole3d/ heist3d/
├── engine/
│   ├── vk_core.c                  # Vulkan 1.2 device, shared I/O bus & optional ring-0 DPM lock
│   ├── swarm_trainer.c            # 16-agent swarm loop, Hall-of-Fame, Baldwin MAP-Elites & DRQ
│   └── render_1080p.c             # Zero-dependency 1080p RGB24 PNG writer & 3D projector
├── gene_pool/                     # Verified PRS7 lineage brains, gametes & MAP-Elites/DRQ archives
├── include/                       # C11/std430 ABI contracts (PRS7, Cavern, Eco, Executive, Neuro)
├── logs/                          # Verified run telemetry & 1080p PNG/MP4 media
├── milestone/                     # Archived version snapshots
├── neuro/                         # Domain-blind neural core (PURITY_HITS = 0) & Vulkan 1.2 shaders
├── scripts/                       # Colony, dynasty, and production sweep runners
└── Makefile                       # Zero-dependency C11 + SPIR-V build
```

---

## 🔬 Honest Engineering Notes

- **Why `RADV_PERFTEST=aco`?** Mesa's ACO compiler generates tightly scheduled GCN 1.2 code for the Dense 1D LDS neocortex (`neocortex_step_dense.comp`) and `subgroupBallot` paths without spilling VGPRs. All `v7+` / `v8.5.1` shaders are strictly subgroup-agnostic (`SG_HITS = 0`), avoiding `Wave64` hardcodes.
- **Why was the centralized Collective Mind removed in `v8.5.1`?** Early `v8.2.x` experiments revealed that a shared VRAM collective hub created shortcut "telepathy" (false-positive emergence). Stripping it out completely (`v8.5.1 PURE CULTURE`) forces all cultural coordination to pass strictly through rock stigmergy, local acoustic `Codebook` signaling, Tit-for-Tat bonds, and `Memorials`.
- **Zero-wipe binary compatibility:** `EcoWorldState` preserves its exact `38,592 B` layout (`reserved_legacy[29872]`) so existing `eco_world.bin` saves and opened `v1`/`v2` cavern bricks load byte-exact across upgrades without resetting the colony's excavated world.
- **Zero cherry-picked evals:** All benchmark scores (`Heists`, `Goals`, `Cols`, `Viability`) are measured under strict **Frozen Eval** (`lr = 0`, `eps = 0`) across 4 unseen/corner episodes, and every `eco3d` run checks `PURITY_HITS = 0` and `SG_HITS = 0` before launching.

---

## 📜 License

**PRISM-NEURO-VOX** is dual-licensed under **GNU AGPLv3** ([`LICENSE`](LICENSE)) for open-source and academic research, and a separate **Commercial License** ([`COMMERCIAL-LICENSE.md`](COMMERCIAL-LICENSE.md)) for proprietary, closed-source, or commercial deployments. See [`NOTICE`](NOTICE) for attribution requirements.