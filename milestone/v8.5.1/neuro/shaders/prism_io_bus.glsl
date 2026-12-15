#ifndef PRISM_IO_BUS_GLSL
#define PRISM_IO_BUS_GLSL

struct PrismBodyState {
    vec4 pos_yaw;
    vec4 att_meta;
    vec4 emit0;
    vec4 emit1;
};

struct PrismMotorOut {
    float axis[6];
    float mean_act;
    float surprise;
};

struct PrismNeuroCtrl {
    float reward;
    float lr;
    float eps;
    uint  context_phase;
    uint  slot_flags;
    uint  step_seed;
    uint  pad0;
    uint  pad1;
};

layout(std430, set = 1, binding = 0) buffer BufWorldBus { uint WorldPack[]; };
layout(std430, set = 1, binding = 1) buffer BufBodyBus  { PrismBodyState Body[]; };
layout(std430, set = 1, binding = 2) buffer BufMotorBus { PrismMotorOut Motor[]; };
layout(std430, set = 1, binding = 3) buffer BufCtrlBus  { PrismNeuroCtrl Ctrl[]; };
layout(std430, set = 1, binding = 4) buffer BufWorldAttrBus { uint WorldAttr[]; };

#endif
