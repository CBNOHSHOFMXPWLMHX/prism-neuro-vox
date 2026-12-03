# PRISM-NEURO-VOX v0.8 Stroke Recovery & XOR->XNOR Flip Telemetry (Beema Host)

- **Timestamp:** `2026-12-03 05:23 +03:00`
- **Commands (`test/commands.md`):**
  1. `RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./build/prism-neuro-vox --steps 6144 --rec-steps 3072 --flip-steps 4096 --max 224 --seed 404 --lesion-pct 35 --lesion-mode focal --verify`
  2. `for S in 1337 101 202 303 404 505; do ... --lesion-pct 35 --lesion-mode focal --quiet-csv --verify ...; done`
  3. `for S in 404 1337; do ... --lesion-pct 35 --lesion-mode diffuse --quiet-csv --verify ...; done`

## 1. Environment & Build Status
- **C Compiler:** `clang version 23.1.4`
- **Shader Compiler:** `/usr/bin/glslc` (`--target-env=vulkan1.2`)
- **Target GPU:** `AMD Radeon R7 M360 (RADV ICELAND)` (`PHYSICAL_DEVICE_TYPE_DISCRETE_GPU`, `type=2`, `tsPeriod=37.04 ns`)
- **Build (`make clean && make all`):** `PASS` (0 errors, 0 warnings)

## 2. Thermal & Memory Telemetry
| Metric | Pre-Run (`seed 404`) | Pre-Run (`diffuse`) | Post-Run (`diffuse`) |
|---|---|---|---|
| RAM `total` | 3338 MB | — | 3338 MB |
| RAM `used` | 2488 MB | — | 2476 MB |
| RAM `free` | 436 MB | — | 439 MB |
| RAM `available` | 849 MB | — | 861 MB |
| dGPU `amdgpu-pci-0100` (`edge`) | 46.0°C (`46000` m°C) | 50.0°C (`50000` m°C) | +52.0°C (`835 MHz` sclk / `300 MHz` mclk) |
| CPU `k10temp-pci-00c3` | — | — | +51.5°C |

## 3. Detailed Seed `404` Focal 35% Stroke + XNOR Flip (`logs/run_v08_focal_404.csv`)
```text
[PRISM-NEURO-VOX v0.8] GPU: AMD Radeon R7 M360 (RADV ICELAND) (type=2, tsPeriod=37.04 ns) | seed=404 | lesion=35% (focal)
1_XOR,64,20,99.51,14,0,76,0.8000,60,0.0967,0
1_XOR,3072,215,94.75,1618,1409,1045,0.5445,56,0.1017,0
1_XOR,6144,140,96.58,1873,1739,682,0.4518,56,0.0977,0
[STAGE1_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
  pat(-1,-1) -> out=-0.5689 (y0=-0.4177, y1=-0.7202) | tgt=-0.8 | OK
  pat(-1,+1) -> out=+0.3799 (y0=+0.3799, y1=+0.3799) | tgt=+0.8 | OK
  pat(+1,-1) -> out=+0.2667 (y0=+0.3799, y1=+0.1534) | tgt=+0.8 | OK
  pat(+1,+1) -> out=-0.1771 (y0=-0.4813, y1=+0.1271) | tgt=-0.8 | OK
[STAGE1_XOR SUMMARY] Accuracy=4/4 | Frozen_MAE=0.4518
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 35, 42, 34, 23 | 2] | Axons(to_in=136, internal=96)
[VERIFY STAGE1] Active=140 (stats=140) | LongAxons=232 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=47/134 relays (35.1%) -> Centroid O(0) | Crater X5..X8=[8,14,17,8] | ActiveNow=93
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
  pat(-1,-1) -> out=+0.3799 (y0=+0.3799, y1=+0.3799) | tgt=-0.8 | MISS
  pat(-1,+1) -> out=+0.3799 (y0=+0.3799, y1=+0.3799) | tgt=+0.8 | OK
  pat(+1,-1) -> out=+0.3799 (y0=+0.3799, y1=+0.3799) | tgt=+0.8 | OK
  pat(+1,+1) -> out=+0.3799 (y0=+0.3799, y1=+0.3799) | tgt=-0.8 | MISS
[POST_LESION_XOR SUMMARY] Accuracy=2/4 | Frozen_MAE=0.8000
2_RECOVER,6208,212,94.82,1992,1786,1029,0.8216,56,0.0999,0
2_RECOVER,8704,161,96.07,2858,2703,787,0.4511,56,0.0976,0
[PROBE 2_RECOVER] FIRST 4/4 HIT at +2560 steps (255.47 GPU ms) | Frozen_MAE=0.3715 | Active=161
2_RECOVER,9216,160,96.09,2858,2704,779,0.3697,56,0.0977,0
[STAGE2_RECOVERED_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
  pat(-1,-1) -> out=-0.2856 (y0=-0.2091, y1=-0.3621) | tgt=-0.8 | OK
  pat(-1,+1) -> out=+0.3578 (y0=+0.3799, y1=+0.3357) | tgt=+0.8 | OK
  pat(+1,-1) -> out=+0.5455 (y0=+0.3799, y1=+0.7111) | tgt=+0.8 | OK
  pat(+1,+1) -> out=-0.5321 (y0=-0.3027, y1=-0.7614) | tgt=-0.8 | OK
[STAGE2_RECOVERED_XOR SUMMARY] Accuracy=4/4 | Frozen_MAE=0.3698
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 40, 42, 45, 27 | 2] | Axons(to_in=149, internal=136) | CraterRefilled=42/47 (89.4%)
[VERIFY STAGE2] Active=160 (stats=160) | LongAxons=285 | NaN/Inf=0 | 100% PASS
[PRE_FLIP_XNOR] Task=XNOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
  pat(-1,-1) -> out=-0.2856 (y0=-0.2091, y1=-0.3621) | tgt=+0.8 | MISS
  pat(-1,+1) -> out=+0.3578 (y0=+0.3799, y1=+0.3357) | tgt=-0.8 | MISS
  pat(+1,-1) -> out=+0.5455 (y0=+0.3799, y1=+0.7111) | tgt=-0.8 | MISS
  pat(+1,+1) -> out=-0.5321 (y0=-0.3027, y1=-0.7614) | tgt=+0.8 | MISS
[PRE_FLIP_XNOR SUMMARY] Accuracy=0/4 | Frozen_MAE=1.2302
3_XNOR,9280,224,94.53,2922,2704,1086,1.2655,56,0.1020,0
3_XNOR,10752,218,94.68,3497,3285,1079,0.3549,56,0.1012,0
[PROBE 3_XNOR] FIRST 4/4 HIT at +1536 steps (154.82 GPU ms) | Frozen_MAE=0.3536 | Active=218
3_XNOR,13312,165,95.97,3751,3592,790,0.6509,56,0.0994,0
[STAGE3_FLIPPED_XNOR] Task=XNOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
  pat(-1,-1) -> out=+0.1666 (y0=+0.3331, y1=+0.0000) | tgt=+0.8 | OK
  pat(-1,+1) -> out=-0.1428 (y0=+0.1750, y1=-0.4607) | tgt=-0.8 | OK
  pat(+1,-1) -> out=-0.2379 (y0=-0.4759, y1=-0.0000) | tgt=-0.8 | OK
  pat(+1,+1) -> out=+0.0491 (y0=+0.2604, y1=-0.1622) | tgt=+0.8 | MISS
[STAGE3_FLIPPED_XNOR SUMMARY] Accuracy=3/4 | Frozen_MAE=0.6509
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 37, 46, 42, 34 | 2] | Axons(to_in=143, internal=138)
[VERIFY STAGE3] Active=165 (stats=165) | LongAxons=281 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=404 | S1_XOR=4/4(0.452) | PostLesion=2/4(0.800, -47) | S2_Rec=4/4(0.370, 4/4@+2560 st/255.5 ms) | PreFlip_XNOR=0/4 | S3_XNOR=3/4(0.651, 4/4@+1536 st/154.8 ms)
```

## 4. 6-Seed Focal 35% Stroke Stress Test (`logs/run_v08_focal_6seeds.txt`)
```text
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 37, 40, 41, 24 | 2] | Axons(to_in=129, internal=122)
[VERIFY STAGE1] Active=148 (stats=148) | LongAxons=251 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=50/142 relays (35.2%) -> Centroid O(0) | Crater X5..X8=[7,17,18,8] | ActiveNow=98
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
[POST_LESION_XOR SUMMARY] Accuracy=2/4 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 4/4 HIT at +1536 steps (154.47 GPU ms) | Frozen_MAE=0.4798 | Active=215
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 40, 51, 42, 29 | 2] | Axons(to_in=145, internal=140) | CraterRefilled=42/50 (84.0%)
[VERIFY STAGE2] Active=168 (stats=168) | LongAxons=285 | NaN/Inf=0 | 100% PASS
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 37, 40, 40, 26 | 2] | Axons(to_in=139, internal=124)
[VERIFY STAGE3] Active=149 (stats=149) | LongAxons=263 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=1337 | S1_XOR=4/4(0.349) | PostLesion=2/4(0.800, -50) | S2_Rec=3/4(0.561, 4/4@+1536 st/154.5 ms) | PreFlip_XNOR=0/4 | S3_XNOR=2/4(0.690, 4/4@+-1 st/-1.0 ms)
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 39, 47, 46, 27 | 2] | Axons(to_in=146, internal=132)
[VERIFY STAGE1] Active=165 (stats=165) | LongAxons=278 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=56/159 relays (35.2%) -> Centroid O(0) | Crater X5..X8=[8,18,20,10] | ActiveNow=109
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
[POST_LESION_XOR SUMMARY] Accuracy=2/4 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 4/4 HIT at +1536 steps (155.00 GPU ms) | Frozen_MAE=0.4873 | Active=208
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 39, 43, 38, 25 | 2] | Axons(to_in=142, internal=116) | CraterRefilled=49/56 (87.5%)
[VERIFY STAGE2] Active=151 (stats=151) | LongAxons=258 | NaN/Inf=0 | 100% PASS
[PROBE 3_XNOR] FIRST 4/4 HIT at +2816 steps (282.69 GPU ms) | Frozen_MAE=0.4373 | Active=150
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 39, 40, 35, 24 | 2] | Axons(to_in=138, internal=111)
[VERIFY STAGE3] Active=144 (stats=144) | LongAxons=249 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=101 | S1_XOR=3/4(0.438) | PostLesion=2/4(0.800, -56) | S2_Rec=4/4(0.311, 4/4@+1536 st/155.0 ms) | PreFlip_XNOR=0/4 | S3_XNOR=4/4(0.451, 4/4@+2816 st/282.7 ms)
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 38, 43, 44, 25 | 2] | Axons(to_in=140, internal=132)
[VERIFY STAGE1] Active=156 (stats=156) | LongAxons=272 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=53/150 relays (35.3%) -> Centroid O(0) | Crater X5..X8=[8,15,18,12] | ActiveNow=103
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
[POST_LESION_XOR SUMMARY] Accuracy=2/4 | Frozen_MAE=0.7059
[PROBE 2_RECOVER] FIRST 4/4 HIT at +2816 steps (281.79 GPU ms) | Frozen_MAE=0.4122 | Active=161
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 39, 45, 42, 25 | 2] | Axons(to_in=147, internal=117) | CraterRefilled=44/53 (83.0%)
[VERIFY STAGE2] Active=157 (stats=157) | LongAxons=264 | NaN/Inf=0 | 100% PASS
[PROBE 3_XNOR] FIRST 4/4 HIT at +3328 steps (333.64 GPU ms) | Frozen_MAE=0.5714 | Active=128
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 31, 36, 36, 16 | 2] | Axons(to_in=118, internal=93)
[VERIFY STAGE3] Active=125 (stats=125) | LongAxons=211 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=202 | S1_XOR=4/4(0.255) | PostLesion=2/4(0.706, -53) | S2_Rec=4/4(0.450, 4/4@+2816 st/281.8 ms) | PreFlip_XNOR=0/4 | S3_XNOR=4/4(0.611, 4/4@+3328 st/333.6 ms)
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 34, 40, 37, 25 | 2] | Axons(to_in=139, internal=114)
[VERIFY STAGE1] Active=142 (stats=142) | LongAxons=253 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=48/136 relays (35.3%) -> Centroid O(0) | Crater X5..X8=[7,15,16,10] | ActiveNow=94
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
[POST_LESION_XOR SUMMARY] Accuracy=2/4 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 4/4 HIT at +768 steps (77.69 GPU ms) | Frozen_MAE=0.2876 | Active=204
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 37, 39, 42, 20 | 2] | Axons(to_in=137, internal=114) | CraterRefilled=40/48 (83.3%)
[VERIFY STAGE2] Active=144 (stats=144) | LongAxons=251 | NaN/Inf=0 | 100% PASS
[PROBE 3_XNOR] FIRST 4/4 HIT at +1280 steps (129.38 GPU ms) | Frozen_MAE=0.3435 | Active=214
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 35, 37, 35, 26 | 2] | Axons(to_in=128, internal=107)
[VERIFY STAGE3] Active=139 (stats=139) | LongAxons=235 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=303 | S1_XOR=4/4(0.277) | PostLesion=2/4(0.800, -48) | S2_Rec=4/4(0.362, 4/4@+768 st/77.7 ms) | PreFlip_XNOR=0/4 | S3_XNOR=4/4(0.117, 4/4@+1280 st/129.4 ms)
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 40, 45, 34, 25 | 2] | Axons(to_in=148, internal=109)
[VERIFY STAGE1] Active=150 (stats=150) | LongAxons=257 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=50/144 relays (34.7%) -> Centroid O(0) | Crater X5..X8=[8,18,14,10] | ActiveNow=100
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
[POST_LESION_XOR SUMMARY] Accuracy=2/4 | Frozen_MAE=0.7495
[PROBE 2_RECOVER] FIRST 4/4 HIT at +512 steps (52.17 GPU ms) | Frozen_MAE=0.4883 | Active=216
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 38, 40, 40, 28 | 2] | Axons(to_in=130, internal=131) | CraterRefilled=40/50 (80.0%)
[VERIFY STAGE2] Active=152 (stats=152) | LongAxons=261 | NaN/Inf=0 | 100% PASS
[PROBE 3_XNOR] FIRST 4/4 HIT at +2560 steps (257.63 GPU ms) | Frozen_MAE=0.5072 | Active=152
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 39, 42, 36, 24 | 2] | Axons(to_in=136, internal=110)
[VERIFY STAGE3] Active=147 (stats=147) | LongAxons=246 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=404 | S1_XOR=4/4(0.214) | PostLesion=2/4(0.749, -50) | S2_Rec=3/4(0.598, 4/4@+512 st/52.2 ms) | PreFlip_XNOR=0/4 | S3_XNOR=4/4(0.318, 4/4@+2560 st/257.6 ms)
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 37, 40, 44, 25 | 2] | Axons(to_in=141, internal=121)
[VERIFY STAGE1] Active=152 (stats=152) | LongAxons=262 | NaN/Inf=0 | 100% PASS
[LESION] Mode=FOCAL_STROKE | Ablated=51/146 relays (34.9%) -> Centroid O(0) | Crater X5..X8=[7,15,20,9] | ActiveNow=101
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
[POST_LESION_XOR SUMMARY] Accuracy=2/4 | Frozen_MAE=0.8000
[PROBE 2_RECOVER] FIRST 4/4 HIT at +768 steps (78.53 GPU ms) | Frozen_MAE=0.4408 | Active=219
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 34, 42, 38, 24 | 2] | Axons(to_in=137, internal=102) | CraterRefilled=38/51 (74.5%)
[VERIFY STAGE2] Active=144 (stats=144) | LongAxons=239 | NaN/Inf=0 | 100% PASS
[PROBE 3_XNOR] FIRST 4/4 HIT at +1280 steps (127.75 GPU ms) | Frozen_MAE=0.5340 | Active=213
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 32, 40, 39, 29 | 2] | Axons(to_in=135, internal=113)
[VERIFY STAGE3] Active=146 (stats=146) | LongAxons=248 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=505 | S1_XOR=4/4(0.313) | PostLesion=2/4(0.800, -51) | S2_Rec=4/4(0.485, 4/4@+768 st/78.5 ms) | PreFlip_XNOR=0/4 | S3_XNOR=4/4(0.421, 4/4@+1280 st/127.7 ms)
```

## 5. Diffuse 35% Stroke Check (`logs/run_v08_diffuse_check.txt`)
```text
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 38, 47, 40, 25 | 2] | Axons(to_in=151, internal=112)
[VERIFY STAGE1] Active=156 (stats=156) | LongAxons=263 | NaN/Inf=0 | 100% PASS
[LESION] Mode=DIFFUSE | Ablated=53/150 relays (35.3%) -> Centroid O(0) | Crater X5..X8=[15,15,14,9] | ActiveNow=103
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
[POST_LESION_XOR SUMMARY] Accuracy=4/4 | Frozen_MAE=0.4932
[PROBE 2_RECOVER] FIRST 4/4 HIT at +256 steps (26.07 GPU ms) | Frozen_MAE=0.2096 | Active=206
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 38, 44, 41, 36 | 2] | Axons(to_in=145, internal=132) | CraterRefilled=44/53 (83.0%)
[VERIFY STAGE2] Active=165 (stats=165) | LongAxons=277 | NaN/Inf=0 | 100% PASS
[PROBE 3_XNOR] FIRST 4/4 HIT at +3072 steps (307.66 GPU ms) | Frozen_MAE=0.6702 | Active=162
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 37, 41, 35, 27 | 2] | Axons(to_in=141, internal=103)
[VERIFY STAGE3] Active=146 (stats=146) | LongAxons=244 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=404 | S1_XOR=4/4(0.223) | PostLesion=4/4(0.493, -53) | S2_Rec=4/4(0.360, 4/4@+256 st/26.1 ms) | PreFlip_XNOR=0/4 | S3_XNOR=3/4(0.643, 4/4@+3072 st/307.7 ms)
[TOPOLOGY STAGE1] Layers X4..X9: [4 | 38, 41, 36, 26 | 2] | Axons(to_in=143, internal=105)
[VERIFY STAGE1] Active=147 (stats=147) | LongAxons=248 | NaN/Inf=0 | 100% PASS
[LESION] Mode=DIFFUSE | Ablated=49/141 relays (34.8%) -> Centroid O(0) | Crater X5..X8=[13,11,17,8] | ActiveNow=98
[POST_LESION_XOR] Task=XOR | Weights & topology 100% locked (Pass 1 only, 16 ticks/pattern):
[POST_LESION_XOR SUMMARY] Accuracy=2/4 | Frozen_MAE=0.7508
[PROBE 2_RECOVER] FIRST 4/4 HIT at +768 steps (77.80 GPU ms) | Frozen_MAE=0.2989 | Active=205
[TOPOLOGY STAGE2] Layers X4..X9: [4 | 38, 46, 38, 33 | 2] | Axons(to_in=138, internal=128) | CraterRefilled=36/49 (73.5%)
[VERIFY STAGE2] Active=161 (stats=161) | LongAxons=266 | NaN/Inf=0 | 100% PASS
[PROBE 3_XNOR] FIRST 4/4 HIT at +1536 steps (154.99 GPU ms) | Frozen_MAE=0.5232 | Active=218
[TOPOLOGY STAGE3] Layers X4..X9: [4 | 39, 44, 44, 29 | 2] | Axons(to_in=145, internal=136)
[VERIFY STAGE3] Active=162 (stats=162) | LongAxons=281 | NaN/Inf=0 | 100% PASS
[V08 SUMMARY] seed=1337 | S1_XOR=4/4(0.308) | PostLesion=2/4(0.751, -49) | S2_Rec=4/4(0.393, 4/4@+768 st/77.8 ms) | PreFlip_XNOR=0/4 | S3_XNOR=4/4(0.277, 4/4@+1536 st/155.0 ms)
```
