# PRISM-NEURO-VOX (Vertical Slice v0.1)

**Hardware-Native Morphogenetic 3D Neural Tissue on Vulkan Compute (GCN 1.2 / Wave64)**

Минимальный автономный прототип растущей и самоструктурирующейся 3D-нейросети внутри разреженной воксельной сетки `16x16x16` (4 096 слотов × 64 байта = **256 КБ VRAM**).

### Архитектурные примитивы
* **64B `NeuroMetaCluster` (`alignas(64)`):** один кэшлайн GCN 1.2 содержит активацию, eligibility trace, локальную ошибку предсказания, энергию, 8 тернарных весов BitNet `{-1, 0, +1}`, 8 shadow-весов `int8`, 2 дальних аксона и 3D-морфогенный градиент.
* **Pass 1 (`neuro_step_lds.comp`):** `4x4x4 = 64` потока (ровно 1 Wave64) загружают активации и ошибки в **768 Б SRAM LDS**, пропускают пустые блоки за 1 такт через `subgroupBallot` (`v_ballot_b64`) и выполняют **Zero-Multiply BitNet** распространение импульсов + локальный Predictive Coding.
* **Pass 2 (`neuro_morpho.comp`):** pull-based нейрогенез из пустоты **Centroid O(0)**, локальное обучение **Three-Factor Ternary Hebbian** (без Backprop), проброс дальних аксонов (Chemotaxis) и метаболический прунинг обратно в O(0).
* **Smoke-тест:** пространственный XOR между входной гранью (`X=4`) и выходной (`X=11`) с честным замером GPU Timestamp Queries и проверкой `--verify`.

---

## Target Hardware & Host Constraints

* **Host Platform:** AMD Beema A6-6310 APU (4× Puma+ cores, 3.3 GB DDR3-1600) + **AMD Radeon R7 M360 dGPU (Topaz XT, GCN 1.2, 384 SP, 2 GB GDDR3, 14.4 GB/s)**.
* **OS / Toolchain:** CachyOS Linux (`7.2.7-1-cachyos`), Clang/LLVM, Mesa RADV ACO (`vulkan-radeon`), Hyprland Wayland.
* **Memory Budget:** `< 1 MB` total VRAM (`VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT`), zero host swap pressure.

---

## 🤖 INSTRUCTIONS FOR AUTONOMOUS DEPLOYMENT AGENT

Ты — автономный инженер-сборщик на целевом ноутбуке (**Beema Host**). Выполняй шаги **строго по порядку**. Любые поддельные метрики, заглушки или обход проверок **строго запрещены** (принцип «Тока чесна»).

### Step 0: Hard Safety Guardrails (НЕ НАРУШАТЬ)
1. **НЕ трогай Hyprland / Wayland и системные конфиги** (`/etc`, ядро, `sysctl`, модули ядра).
2. **Всегда изолируй запуск на ядрах Head 2/3:** используй `taskset -c 2,3` (ядра 0 и 1 зарезервированы под Hyprland/ввод/звук).
3. **Строго дискретный GPU (`Topaz XT`):** запрещено запускать бенчмарк на встроенной `Radeon R4 (Mullins)`. Если Vulkan выбирает iGPU, передавай `DRI_PRIME=1` или `MESA_VK_DEVICE_SELECT`.
4. **Защита от GPU Reset (TDR):** не ставь размер батча внутри одного `vkQueueSubmit` больше `32`, а `--max` больше `4096`.
5. **Контроль памяти и температур:** перед запуском проверь `free -m` (должно быть ≥ 400 MB `available`) и температуру GPU (`sensors` или `/sys/class/drm/card*/device/hwmon/hwmon*/temp1_input`). Если температура dGPU выше `82°C` — прерви запуск и сообщи пользователю.

---

### Step 1: Pre-Flight Environment Audit
Выполни диагностику окружения и зафиксируй результаты:

```bash
uname -a
clang --version | head -n 1
command -v glslc || command -v glslangValidator || echo "MISSING_SHADER_COMPILER"
vulkaninfo --summary 2>/dev/null | grep -E "deviceName|deviceType|apiVersion|driverInfo"
free -m
```

**Условия продолжения:**
* Если отсутствуют `glslc` и `glslangValidator` — остановись и предложи установить пакет `shaderc` (`sudo pacman -S --needed shaderc vulkan-headers vulkan-icd-loader`), **не устанавливай пакеты без подтверждения**, если у тебя нет явного разрешения на `sudo`.
* Убедись, что в выводе `vulkaninfo` присутствует дискретный GPU **Topaz XT / Radeon R7 M360** (`PHYSICAL_DEVICE_TYPE_DISCRETE_GPU`) с `apiVersion >= 1.2`.

---

### Step 2: Source Integrity & Shader Path Verification
1. Проверь наличие файлов:
   * `include/neuro_vox.h`
   * `shaders/neuro_step_lds.comp`
   * `shaders/neuro_morpho.comp`
   * `src/main_deploy.c`
   * `Makefile`
2. Проверь загрузку `.spv` в `src/main_deploy.c`:
   * Убедись, что `load_spv(dev, ...)` читает пути через макрос `SHADER_DIR`:
     ```c
     #ifndef SHADER_DIR
     #define SHADER_DIR "build"
     #endif
     // ...
     VkShaderModule smStep  = load_spv(dev, SHADER_DIR "/neuro_step_lds.spv");
     VkShaderModule smMorph = load_spv(dev, SHADER_DIR "/neuro_morpho.spv");
     ```
   * Если в `src/main_deploy.c` прописаны старые пути без `SHADER_DIR`, аккуратно пропатчь эти две строки перед сборкой.
3. Проверь, что `_Static_assert(sizeof(NeuroMetaCluster) == 64, ...)` проходит без предупреждений компилятора.

---

### Step 3: Clean Build
Собери шейдеры в SPIR-V 1.2 и бинарник через Clang:

```bash
make clean && make all
```

**Критерии успеха сборки:**
* `0` ошибок и `0` предупреждений компилятора (`-Wall -Wextra`).
* Созданы файлы: `build/neuro_step_lds.spv`, `build/neuro_morpho.spv`, `build/prism-neuro-vox`.
* Если `glslc`/`glslangValidator` ругается на расширение `GL_KHR_shader_subgroup_ballot` — убедись, что передан флаг `--target-env=vulkan1.2` (в Vulkan 1.2 subgroup ballot входит в core SPIR-V 1.3+).

---

### Step 4: Bare-Metal Deployment & Verification Run
Запусти верификационный прогон на дискретном **Topaz XT** с экранированием CPU на ядрах 2 и 3:

```bash
RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 \
  ./build/prism-neuro-vox --steps 1024 --max 2048 --verify \
  | tee logs/run_baseline.csv
```

*(Опционально, если на хосте активен Ring 0 драйвер `/dev/hetero_accel` и утилита DPM lock, запускай при заблокированных частотах Topaz XT, чтобы исключить троттлинг P-state на первом замере.)*

---

### Step 5: Automated Pass/Fail Acceptance Gates
Проанализируй `logs/run_baseline.csv` и проверь **6 жёстких критериев**:

| # | Критерий | Ожидаемое значение (PASS) | Действие при FAIL |
|---|---|---|---|
| 1 | **Целевой GPU** | В заголовке лога `type=2` (`DISCRETE_GPU`, Topaz XT / R7 M360) | Перезапусти с `MESA_VK_DEVICE_SELECT` на Topaz XT |
| 2 | **Целостность ткани** | Строка `[VERIFY]` содержит `NaN/Inf=0` и `100% PASS` (`Active == stats`) | Зафиксируй баг, проверь ping-pong барьеры |
| 3 | **Нейрогенез (Рост)** | `total_born > 0` и `active` вырос относительно стартовых `30` | Проверь `growth_thresh` / `inCorridor` |
| 4 | **Гомеостаз & O(0) Прунинг** | `total_pruned > 0` и `active < max_clusters (2048)` | Зафиксируй: риск перероста («рак ткани») или вымирания |
| 5 | **Wave64 Ballot Zero-Skip** | `wave64_skips > 0` (из 64 воркгрупп пустые блоки пропускаются) | Проверь `subgroupBallot` в `neuro_step_lds.comp` |
| 6 | **Честная латентность GPU** | `gpu_ms_step` стабилен (`< 0.50 ms/step` на Topaz XT) | Проверь DPM частоты GPU и отсутствие fallback на llvmpipe |

---

### Step 6: Troubleshooting Playbook (для агента)
* **`VK_ERROR_INCOMPATIBLE_DRIVER` / `llvmpipe` выбран вместо Topaz XT:**
  Проверь `VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/radeon_icd.x86_64.json` и `ls /dev/dri/renderD*`.
* **Выбрана встроенная R4 (`Mullins`) вместо дискретной R7 M360 (`Topaz XT`):**
  Убедись, что в `main_deploy.c` цикл выбора устройства ищет `VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU` и передан `DRI_PRIME=1`.
* **Ошибка компиляции `isnan`/`isinf` в C:**
  Убедись, что подключён `<math.h>` и передан `-lm` в `LDFLAGS`.
* **Мёртвая сеть (`total_born == 0`) или взрыв к `2048` (`total_pruned == 0`):**
  **Не меняй алгоритмическую суть без отчёта.** Сначала сохрани исходный `logs/run_baseline.csv`, затем в отчёте предложи конкретные корректировки гиперпараметров (`lr`, `growth_thresh`, `prune_thresh`) для следующей итерации.

---

### Step 7: Required Final Report Format
После выполнения шагов 1–5 выдай пользователю компактный отчёт строго в таком формате:

1. **Hardware & Build Status:** обнаруженный GPU (`deviceName`, `type`), компиляторы, статус `make all` (`PASS/FAIL`).
2. **Verify Gate:** полная строка `[VERIFY] ...` из лога.
3. **Dynamics Summary (Start vs Mid vs End):**
   * Step 16: `active`, `o0_saved_pct`, `synapses`, `avg_err`, `gpu_ms_step`
   * Step 512: `active`, `o0_saved_pct`, `born`, `pruned`, `synapses`, `avg_err`, `gpu_ms_step`
   * Step 1024: `active`, `o0_saved_pct`, `born`, `pruned`, `synapses`, `avg_err`, `wave64_skips`, `gpu_ms_step`
4. **Honest Diagnosis:** падает ли `avg_err`, работает ли гомеостаз роста/прунинга, какие параметры стоит подкрутить в v0.2.
5. **Thermal / Memory Check:** свободная RAM и температура dGPU после прогона.
