Makefile

SPV_STEP    := $(BUILD_DIR)/neuro_step_lds.spv
SPV_MORPHO  := $(BUILD_DIR)/neuro_morpho.spv
SPV_RENDER  := $(BUILD_DIR)/neuro_render_lds.spv
SPV_ENV     := $(BUILD_DIR)/agent_env.spv

shaders: $(SPV_STEP) $(SPV_MORPHO) $(SPV_RENDER) $(SPV_ENV)
