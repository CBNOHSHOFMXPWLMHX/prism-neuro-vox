CC          := clang
AR          := ar
CFLAGS      := -O3 -march=native -std=c11 -Wall -Wextra -Iinclude -DSHADER_DIR=\"build/spv\"
LDFLAGS     := -lvulkan -lm

BUILD_DIR   := build
SPV_NEURO   := $(BUILD_DIR)/spv/neuro
SPV_MAZE3D  := $(BUILD_DIR)/spv/maze3d
SPV_CHASE3D := $(BUILD_DIR)/spv/chase3d
SPV_LIT3D   := $(BUILD_DIR)/spv/literacy3d
SPV_DISC3D  := $(BUILD_DIR)/spv/discovery3d
SPV_LOOP3D  := $(BUILD_DIR)/spv/loophole3d
SPV_HEIST3D := $(BUILD_DIR)/spv/heist3d
SPV_ECO3D   := $(BUILD_DIR)/spv/eco3d

LIB_NEURO   := $(BUILD_DIR)/libprism_neuro.a
LIB_ENGINE  := $(BUILD_DIR)/libprism_engine.a
LIB_MAZE3D  := $(BUILD_DIR)/libcart_maze3d.a
LIB_CHASE3D := $(BUILD_DIR)/libcart_chase3d.a
LIB_LIT3D   := $(BUILD_DIR)/libcart_literacy3d.a
LIB_DISC3D  := $(BUILD_DIR)/libcart_discovery3d.a
LIB_LOOP3D  := $(BUILD_DIR)/libcart_loophole3d.a
LIB_HEIST3D := $(BUILD_DIR)/libcart_heist3d.a
LIB_ECO3D   := $(BUILD_DIR)/libcart_eco3d.a
CLI_TARGET  := $(BUILD_DIR)/prism-cli

NEURO_OBJS  := $(BUILD_DIR)/neuro_core.o $(BUILD_DIR)/neuro_pnv_io.o $(BUILD_DIR)/prism_seed.o \
               $(BUILD_DIR)/prism_pnv_chunk.o $(BUILD_DIR)/neuro_subcortex.o \
               $(BUILD_DIR)/neuro_system2.o $(BUILD_DIR)/neuro_consolidate.o \
               $(BUILD_DIR)/neuro_genetics.o $(BUILD_DIR)/neuro_social.o \
               $(BUILD_DIR)/neuro_executive.o
ENGINE_OBJS := $(BUILD_DIR)/vk_core.o $(BUILD_DIR)/swarm_trainer.o $(BUILD_DIR)/render_1080p.o \
               $(BUILD_DIR)/atlas_export.o
MAZE3D_OBJS := $(BUILD_DIR)/maze3d_cartridge.o
CHASE3D_OBJS:= $(BUILD_DIR)/chase3d_cartridge.o
LIT3D_OBJS  := $(BUILD_DIR)/literacy3d_cartridge.o
DISC3D_OBJS := $(BUILD_DIR)/discovery3d_cartridge.o
LOOP3D_OBJS := $(BUILD_DIR)/loophole3d_cartridge.o
HEIST3D_OBJS:= $(BUILD_DIR)/heist3d_cartridge.o
ECO3D_OBJS  := $(BUILD_DIR)/eco3d_cartridge.o $(BUILD_DIR)/cavern_aspects_p1.o $(BUILD_DIR)/cavern_aspects_p2.o

NEURO_SPVS  := $(SPV_NEURO)/neuro_step_hot.spv $(SPV_NEURO)/neuro_learn_indirect.spv \
               $(SPV_NEURO)/neuro_growth_sparse.spv $(SPV_NEURO)/swarm_mitosis.spv \
               $(SPV_NEURO)/thalamus_route.spv $(SPV_NEURO)/subcortex_csr.spv \
               $(SPV_NEURO)/system2_efe.spv $(SPV_NEURO)/neocortex_pack.spv \
               $(SPV_NEURO)/neocortex_eyes_dense.spv \
               $(SPV_NEURO)/neocortex_step_dense.spv $(SPV_NEURO)/neocortex_learn_dense.spv
MAZE3D_SPVS := $(SPV_MAZE3D)/world_sdf.spv $(SPV_MAZE3D)/agent_env.spv
CHASE3D_SPVS:= $(SPV_CHASE3D)/world_chase.spv $(SPV_CHASE3D)/chase_env.spv
LIT3D_SPVS  := $(SPV_LIT3D)/world_literacy.spv $(SPV_LIT3D)/literacy_env.spv
DISC3D_SPVS := $(SPV_DISC3D)/world_discovery.spv $(SPV_DISC3D)/discovery_env.spv
LOOP3D_SPVS := $(SPV_LOOP3D)/world_loophole.spv $(SPV_LOOP3D)/loophole_env.spv
HEIST3D_SPVS:= $(SPV_HEIST3D)/world_heist.spv $(SPV_HEIST3D)/heist_env.spv
ECO3D_SPVS  := $(SPV_ECO3D)/eco3d_world.spv $(SPV_ECO3D)/eco3d_phys.spv \
               $(SPV_ECO3D)/cavern_world.spv $(SPV_ECO3D)/cavern_phys.spv

GLSLC       := $(shell command -v glslc 2>/dev/null)

.PHONY: all shaders clean

all: $(CLI_TARGET) shaders

$(BUILD_DIR) $(SPV_NEURO) $(SPV_MAZE3D) $(SPV_CHASE3D) $(SPV_LIT3D) $(SPV_DISC3D) $(SPV_LOOP3D) $(SPV_HEIST3D) $(SPV_ECO3D):
	@mkdir -p $@

shaders: $(NEURO_SPVS) $(MAZE3D_SPVS) $(CHASE3D_SPVS) $(LIT3D_SPVS) $(DISC3D_SPVS) $(LOOP3D_SPVS) $(HEIST3D_SPVS) $(ECO3D_SPVS)

$(SPV_NEURO)/%.spv: neuro/shaders/%.comp neuro/shaders/prism_io_bus.glsl | $(SPV_NEURO)
	$(GLSLC) -O -I neuro/shaders --target-env=vulkan1.2 -fshader-stage=compute $< -o $@

$(SPV_MAZE3D)/%.spv: cartridges/maze3d/shaders/%.comp neuro/shaders/prism_io_bus.glsl | $(SPV_MAZE3D)
	$(GLSLC) -O -I neuro/shaders --target-env=vulkan1.2 -fshader-stage=compute $< -o $@

$(SPV_CHASE3D)/%.spv: cartridges/chase3d/shaders/%.comp neuro/shaders/prism_io_bus.glsl | $(SPV_CHASE3D)
	$(GLSLC) -O -I neuro/shaders --target-env=vulkan1.2 -fshader-stage=compute $< -o $@

$(SPV_LIT3D)/%.spv: cartridges/literacy3d/shaders/%.comp neuro/shaders/prism_io_bus.glsl | $(SPV_LIT3D)
	$(GLSLC) -O -I neuro/shaders --target-env=vulkan1.2 -fshader-stage=compute $< -o $@

$(SPV_DISC3D)/%.spv: cartridges/discovery3d/shaders/%.comp neuro/shaders/prism_io_bus.glsl | $(SPV_DISC3D)
	$(GLSLC) -O -I neuro/shaders --target-env=vulkan1.2 -fshader-stage=compute $< -o $@

$(SPV_LOOP3D)/%.spv: cartridges/loophole3d/shaders/%.comp neuro/shaders/prism_io_bus.glsl | $(SPV_LOOP3D)
	$(GLSLC) -O -I neuro/shaders --target-env=vulkan1.2 -fshader-stage=compute $< -o $@

$(SPV_HEIST3D)/%.spv: cartridges/heist3d/shaders/%.comp neuro/shaders/prism_io_bus.glsl | $(SPV_HEIST3D)
	$(GLSLC) -O -I neuro/shaders --target-env=vulkan1.2 -fshader-stage=compute $< -o $@

$(SPV_ECO3D)/%.spv: cartridges/eco3d/shaders/%.comp neuro/shaders/prism_io_bus.glsl | $(SPV_ECO3D)
	$(GLSLC) -O -I neuro/shaders --target-env=vulkan1.2 -fshader-stage=compute $< -o $@

$(BUILD_DIR)/neuro_core.o: neuro/neuro_core.c include/prism_abi.h include/prism_neuro.h include/prism_subcortex.h include/prism_executive.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(filter-out -O3,$(CFLAGS)) -O2 -c $< -o $@

$(BUILD_DIR)/neuro_pnv_io.o: neuro/neuro_pnv_io.c include/prism_abi.h include/prism_neuro.h include/prism_subcortex.h include/prism_executive.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(filter-out -O3,$(CFLAGS)) -O2 -c $< -o $@

$(BUILD_DIR)/%.o: neuro/%.c include/prism_abi.h include/prism_neuro.h include/prism_subcortex.h include/prism_executive.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: engine/%.c include/prism_abi.h include/prism_neuro.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: atlas/%.c include/prism_eco.h include/prism_atlas.h include/prism_cavern.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: cartridges/maze3d/%.c include/prism_abi.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: cartridges/chase3d/%.c include/prism_abi.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: cartridges/literacy3d/%.c include/prism_abi.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: cartridges/discovery3d/%.c include/prism_abi.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: cartridges/loophole3d/%.c include/prism_abi.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: cartridges/heist3d/%.c include/prism_abi.h include/prism_engine.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/eco3d_cartridge.o: cartridges/eco3d/eco3d_cartridge.c include/prism_abi.h include/prism_engine.h include/prism_eco.h include/prism_atlas.h include/prism_cavern.h | $(BUILD_DIR)
	$(CC) $(filter-out -O3,$(CFLAGS)) -O2 -c $< -o $@

$(BUILD_DIR)/%.o: cartridges/eco3d/%.c include/prism_abi.h include/prism_engine.h include/prism_eco.h include/prism_cavern.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB_NEURO): $(NEURO_OBJS)
	$(AR) rcs $@ $^

$(LIB_ENGINE): $(ENGINE_OBJS)
	$(AR) rcs $@ $^

$(LIB_MAZE3D): $(MAZE3D_OBJS)
	$(AR) rcs $@ $^

$(LIB_CHASE3D): $(CHASE3D_OBJS)
	$(AR) rcs $@ $^

$(LIB_LIT3D): $(LIT3D_OBJS)
	$(AR) rcs $@ $^

$(LIB_DISC3D): $(DISC3D_OBJS)
	$(AR) rcs $@ $^

$(LIB_LOOP3D): $(LOOP3D_OBJS)
	$(AR) rcs $@ $^

$(LIB_HEIST3D): $(HEIST3D_OBJS)
	$(AR) rcs $@ $^

$(LIB_ECO3D): $(ECO3D_OBJS)
	$(AR) rcs $@ $^

$(CLI_TARGET): apps/prism_cli.c $(LIB_NEURO) $(LIB_ENGINE) $(LIB_MAZE3D) $(LIB_CHASE3D) $(LIB_LIT3D) $(LIB_DISC3D) $(LIB_LOOP3D) $(LIB_HEIST3D) $(LIB_ECO3D)
	$(CC) $(CFLAGS) $< -Wl,--start-group $(LIB_MAZE3D) $(LIB_CHASE3D) $(LIB_LIT3D) $(LIB_DISC3D) $(LIB_LOOP3D) $(LIB_HEIST3D) $(LIB_ECO3D) $(LIB_ENGINE) $(LIB_NEURO) -Wl,--end-group -o $@ $(LDFLAGS)

clean:
	rm -rf $(BUILD_DIR)
