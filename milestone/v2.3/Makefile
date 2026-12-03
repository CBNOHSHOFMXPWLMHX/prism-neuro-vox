CC          := clang
CFLAGS      := -O3 -march=native -std=c11 -Wall -Wextra -Iinclude -DSHADER_DIR=\"build\"
LDFLAGS     := -lvulkan -lm

BUILD_DIR   := build
TARGET      := $(BUILD_DIR)/prism-neuro-vox
SPV_STEP    := $(BUILD_DIR)/neuro_step_lds.spv
SPV_MORPHO  := $(BUILD_DIR)/neuro_morpho.spv
SPV_RENDER  := $(BUILD_DIR)/neuro_render_lds.spv
SPV_ENV     := $(BUILD_DIR)/agent_env.spv

# Авто-выбор компилятора шейдеров (glslc или glslangValidator)
GLSLC       := $(shell command -v glslc 2>/dev/null)
GLSLANG     := $(shell command -v glslangValidator 2>/dev/null)

.PHONY: all shaders run verify clean

all: $(TARGET) shaders

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR) logs

shaders: $(SPV_STEP) $(SPV_MORPHO) $(SPV_RENDER) $(SPV_ENV)

$(BUILD_DIR)/%.spv: shaders/%.comp | $(BUILD_DIR)
ifneq ($(GLSLC),)
	$(GLSLC) -O --target-env=vulkan1.2 -fshader-stage=compute $< -o $@
else ifneq ($(GLSLANG),)
	$(GLSLANG) -V --target-env vulkan1.2 -S comp $< -o $@
else
	$(error Neither glslc nor glslangValidator found! Install shaderc or glslang.)
endif

$(TARGET): src/main_deploy.c include/neuro-vox.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) src/main_deploy.c -o $(TARGET) $(LDFLAGS)

verify: all
	RADV_PERFTEST=aco DRI_PRIME=1 taskset -c 2,3 ./$(TARGET) --steps 1024 --max 2048 --verify | tee logs/verify_run.csv

clean:
	rm -rf $(BUILD_DIR)
