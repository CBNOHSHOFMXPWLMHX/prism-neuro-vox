#version 450

layout(local_size_x = 1, local_size_y = 1, local_size_z = 1) in;

struct NeuroMetaCluster {
    float act, trace, pred_err, energy;
    uint  w_local_packed, w_lat_lo, w_lat_hi, axon_dst0;
    uint  axon_dst1;
    float morph_x, morph_y, morph_z;
    uint  flags_role, active_mask, seed_hash, crc32c;
};

layout(std430, binding = 0) readonly buffer BufPool { NeuroMetaCluster Pool[]; };
layout(std430, binding = 1) coherent buffer BufAgent {
    float px, py, heading, speed;
    float goal_x, goal_y, prev_dist, prev_min_sdf;
    float prev_cos_goal, baseline_r, last_r, last_td;
    float eps_steer, eps_thr, err_steer, err_thr;
    float cur_sens[6];
    float next_sens[6];
    float next_px, next_py, next_heading, next_speed;
    uint  goals_hit, collisions, steps_done, rng_state;
    uint  traj_count, episode_step, eval_mode, pad0;
    float reward_accum, dist_accum, min_sdf_accum, pad1;
} ag;
layout(std430, binding = 2) writeonly buffer BufTraj { vec4 Traj[]; };

layout(push_constant) uniform Push {
    uint  phase;
    uint  phys_step;
    float eps_scale;
    uint  eval_mode;
    float start_x;
    float start_y;
    float start_h;
    uint  ep_id;
} pc;

const vec3 PILLARS[6] = vec3[6](
    vec3( 0.0,  0.0, 1.75),
    vec3(-4.5, -3.5, 1.55),
    vec3( 4.5,  3.5, 1.55),
    vec3(-4.2,  4.2, 1.45),
    vec3( 4.2, -4.2, 1.45),
    vec3( 0.0, -6.2, 1.20)
);

const vec2 GOAL_SPOTS[8] = vec2[8](
    vec2( 7.2,  7.2), vec2(-7.2, -7.2), vec2(-7.2,  7.2), vec2( 7.2, -7.2),
    vec2( 0.0,  6.8), vec2( 7.6,  0.0), vec2(-7.6,  0.0), vec2( 3.2, -7.6)
);

uint flatIdx(ivec3 p) {
    return uint(p.x) + (uint(p.y) << 4u) + (uint(p.z) << 8u);
}

uint nextRng(inout uint s) {
    s ^= s << 13u;
    s ^= s >> 17u;
    s ^= s << 5u;
    return s;
}

float randSym(inout uint s) {
    return float(nextRng(s) & 0xFFFFu) * (2.0 / 65535.0) - 1.0;
}

float arenaSdf(vec2 p) {
    float d = min(10.0 - abs(p.x), 10.0 - abs(p.y));
    for (int i = 0; i < 6; ++i) {
        d = min(d, length(p - PILLARS[i].xy) - PILLARS[i].z);
    }
    return d;
}

vec2 sdfGrad(vec2 p) {
    const float e = 0.05;
    vec2 g = vec2(
        arenaSdf(p + vec2(e, 0.0)) - arenaSdf(p - vec2(e, 0.0)),
        arenaSdf(p + vec2(0.0, e)) - arenaSdf(p - vec2(0.0, e))
    );
    float l = length(g);
    return (l > 1e-5) ? (g / l) : vec2(1.0, 0.0);
}

float castLidar(vec2 ro, float ang) {
    vec2 rd = vec2(cos(ang), sin(ang));
    float t = 0.45;
    for (int i = 0; i < 16; ++i) {
        float d = arenaSdf(ro + rd * t);
        if (d < 0.06) break;
        t += d;
        if (t >= 6.5) { t = 6.5; break; }
    }
    return clamp((t / 6.5) * 2.0 - 1.0, -1.0, 1.0);
}

void computeSensors(vec2 p, float h, vec2 g, out float s[6]) {
    float lL = castLidar(p, h + 0.65);
    float lC = castLidar(p, h);
    float lR = castLidar(p, h - 0.65);
    vec2 toG = g - p;
    float rel = atan(toG.y, toG.x) - h;

    s[0] = lL;
    s[1] = lC;
    s[2] = lR;
    s[3] = sin(rel);
    s[4] = cos(rel);
    s[5] = clamp(lL - lR, -1.0, 1.0);
}

vec2 pickGoal(vec2 p, inout uint rng) {
    uint start = nextRng(rng) & 7u;
    for (uint k = 0u; k < 8u; ++k) {
        vec2 cand = GOAL_SPOTS[(start + k) & 7u];
        if (length(cand - p) > 6.5) return cand;
    }
    return GOAL_SPOTS[start];
}

// Чистая скалярная физическая награда R(s, a) — общая для реального мира и мозжечковой пробы
float evalStepReward(vec2 p, float h, vec2 g,
                     float prevDist, float prevSdf, float prevCos, float prevLC,
                     float steer, float thr) {
    float nh = h + 0.24 * steer;
    float nv = 0.24 + 0.14 * thr; // [0.10 .. 0.38]
    vec2  np = p + vec2(cos(nh), sin(nh)) * nv;
    float nsdf = arenaSdf(np);
    float crashed = (nsdf < 0.48) ? 1.0 : 0.0;

    float ndist = length(g - np);
    vec2  toG   = g - np;
    float ncos  = cos(atan(toG.y, toG.x) - nh);
    float newLC = castLidar(np, nh);
    float hitGoal = (ndist < 1.35) ? 1.0 : 0.0;

    // Нелинейное переключение: когда столб близко — приоритет оптического потока лидара, когда чисто — курс на маяк!
    float loomUrg = smoothstep(0.25, -0.55, prevLC);
    float sdfUrg  = smoothstep(1.65,  0.55, prevSdf);
    float painUrg = max(loomUrg, sdfUrg);

    float progress   = clamp((prevDist - ndist) / 0.38, -1.0, 1.0);
    float alignDelta = clamp((ncos - prevCos) * 4.0, -1.0, 1.0);
    float clearDelta = clamp((nsdf - prevSdf) * 3.0, -1.0, 1.0);
    float loomRelief = clamp((newLC - prevLC) * 2.5, -1.0, 1.0);

    return (1.0 - 0.72 * painUrg) * (1.80 * progress + 1.65 * alignDelta)
         + (0.15 + 0.85 * painUrg) * (1.65 * clearDelta + 1.90 * loomRelief)
         + 5.00 * hitGoal
         - 2.60 * crashed
         - 0.12 * steer * steer;
}

void main() {
    uint rng = ag.rng_state;

    // --- PHASE 0: СБРОС ЭПИЗОДА ---
    if (pc.phase == 0u) {
        vec2 p = vec2(pc.start_x, pc.start_y);
        float h = pc.start_h;
        vec2 g = pickGoal(p, rng);

        ag.px = p.x; ag.py = p.y; ag.heading = h; ag.speed = 0.24;
        ag.goal_x = g.x; ag.goal_y = g.y;
        ag.prev_dist = length(g - p);
        ag.prev_min_sdf = arenaSdf(p);
        vec2 toG = g - p;
        ag.prev_cos_goal = cos(atan(toG.y, toG.x) - h);
        ag.err_steer = 0.0; ag.err_thr = 0.0;
        ag.eps_steer = 0.0; ag.eps_thr = 0.0;
        ag.episode_step = 0u;
        ag.eval_mode = pc.eval_mode;

        float s[6];
        computeSensors(p, h, g, s);
        for (int i = 0; i < 6; ++i) {
            ag.cur_sens[i] = s[i];
            ag.next_sens[i] = s[i];
        }
        ag.rng_state = rng;
        return;
    }

    // --- PHASE 1: ФИЗИКА + CEREBELLAR CAUSAL ADVANTAGE (ZERO STATE CONFOUNDING!) ---
    if (pc.phase == 1u) {
        vec2  p = vec2(ag.px, ag.py);
        vec2  g = vec2(ag.goal_x, ag.goal_y);
        float h = ag.heading;
        float prevLC = ag.cur_sens[1];

        float steerRaw = 0.5 * (Pool[flatIdx(ivec3(9, 7, 7))].act + Pool[flatIdx(ivec3(9, 7, 8))].act);
        float thrRaw   = 0.5 * (Pool[flatIdx(ivec3(9, 8, 7))].act + Pool[flatIdx(ivec3(9, 8, 8))].act);

        // Отражаем пробу внутрь [-1, 1], чтобы моторная кора не залипала в насыщении
        float dS = 0.0, dT = 0.0;
        if (pc.eval_mode == 0u) {
            float uS = randSym(rng);
            float uT = randSym(rng);
            // Минимальная амплитуда зонда 0.35 * eps_scale -> чистый сигнал без деления на 0
            dS = ((uS >= 0.0) ? (0.35 + 0.65 * uS) : (-0.35 + 0.65 * uS)) * pc.eps_scale;
            dT = ((uT >= 0.0) ? (0.35 + 0.65 * uT) : (-0.35 + 0.65 * uT)) * pc.eps_scale;
            if (steerRaw + dS >  1.0 || steerRaw + dS < -1.0) dS = -dS;
            if (thrRaw   + dT >  1.0 || thrRaw   + dT < -1.0) dT = -dT;
        }

        float steer = clamp(steerRaw + dS, -1.0, 1.0);
        float thr   = clamp(thrRaw   + dT, -1.0, 1.0);
        float actual_dS = steer - steerRaw;
        float actual_dT = thr   - thrRaw;

        // 1. Реальный шаг в SDF-мире
        float nh = h + 0.24 * steer;
        float nv = 0.24 + 0.14 * thr;
        vec2  np = p + vec2(cos(nh), sin(nh)) * nv;
        float nsdf = arenaSdf(np);

        float r_real = evalStepReward(p, h, g, ag.prev_dist, ag.prev_min_sdf, ag.prev_cos_goal, prevLC, steer, thr);

        float eventCode = 0.0;
        if (nsdf < 0.48) {
            eventCode = -1.0;
            ag.collisions++;
            vec2 grad = sdfGrad(np);
            np += grad * (0.68 - nsdf);
            np = clamp(np, vec2(-9.3), vec2(9.3));
            nh += ((randSym(rng) >= 0.0) ? 0.55 : -0.55);
            nsdf = arenaSdf(np);
        }

        float ndist = length(g - np);
        if (ndist < 1.35) {
            eventCode = 1.0;
            ag.goals_hit++;
            g = pickGoal(np, rng);
            ag.goal_x = g.x;
            ag.goal_y = g.y;
        }

        // 2. Мозжечковый причинный Advantage (развязка руля и тяги, 0% фонового шума!)
        float errS = 0.0, errT = 0.0;
        if (pc.eval_mode == 0u) {
            float r_base = evalStepReward(p, h, vec2(ag.goal_x, ag.goal_y),
                                          ag.prev_dist, ag.prev_min_sdf, ag.prev_cos_goal, prevLC, steerRaw, thrRaw);
            // Для честного сравнения при сборе маяка используем исходную точку маяка g_orig
            vec2 g_orig = (eventCode > 0.5) ? (np) : vec2(ag.goal_x, ag.goal_y);
            if (eventCode <= 0.5) {
                float r_s = evalStepReward(p, h, g_orig, ag.prev_dist, ag.prev_min_sdf, ag.prev_cos_goal, prevLC, steer,    thrRaw);
                float r_t = evalStepReward(p, h, g_orig, ag.prev_dist, ag.prev_min_sdf, ag.prev_cos_goal, prevLC, steerRaw, thr);
                float gS = (abs(actual_dS) > 0.03) ? ((r_s - r_base) / actual_dS) : 0.0;
                float gT = (abs(actual_dT) > 0.03) ? ((r_t - r_base) / actual_dT) : 0.0;
                errS = clamp(gS * 0.85, -1.8, 1.8);
                errT = clamp(gT * 1.25, -1.8, 1.8);
            }
        }

        ag.err_steer = errS;
        ag.err_thr   = errT;
        ag.eps_steer = actual_dS;
        ag.eps_thr   = actual_dT;
        ag.last_r    = r_real;
        ag.last_td   = clamp(0.5 * (abs(errS) + abs(errT)), 0.0, 2.0);
        ag.reward_accum  += r_real;
        ag.dist_accum    += ndist;
        ag.min_sdf_accum += nsdf;

        ag.next_px = np.x;
        ag.next_py = np.y;
        ag.next_heading = nh;
        ag.next_speed = nv;

        float ns[6];
        computeSensors(np, nh, g, ns);
        for (int i = 0; i < 6; ++i) ag.next_sens[i] = ns[i];

        if (pc.eval_mode != 0u && ag.traj_count < 1024u) {
            Traj[ag.traj_count] = vec4(np.x, np.y, float(pc.ep_id), eventCode);
            ag.traj_count++;
        }

        ag.rng_state = rng;
        return;
    }

    // --- PHASE 2: КОММИТ S_{t+1} ---
    if (pc.phase == 2u) {
        ag.px = ag.next_px;
        ag.py = ag.next_py;
        ag.heading = ag.next_heading;
        ag.speed = ag.next_speed;
        vec2 p = vec2(ag.px, ag.py);
        vec2 g = vec2(ag.goal_x, ag.goal_y);
        ag.prev_dist = length(g - p);
        ag.prev_min_sdf = arenaSdf(p);
        vec2 toG = g - p;
        ag.prev_cos_goal = cos(atan(toG.y, toG.x) - ag.heading);
        for (int i = 0; i < 6; ++i) ag.cur_sens[i] = ag.next_sens[i];
        ag.steps_done++;
        ag.episode_step++;
    }
}
