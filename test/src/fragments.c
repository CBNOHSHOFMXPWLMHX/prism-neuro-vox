neuro_morpho.comp





layout(std430, binding = 3) readonly buffer BufAgent {
    float px, py, pz, yaw;
    float pitch, speed, goal_x, goal_y;
    float goal_z, prev_dist, prev_min_sdf, prev_cos_goal;
    float prev_lC, baseline_r, last_r, last_td;
    float err_yaw, err_pitch, err_thr, sim_time;
    float cur_sens[12];
    float next_sens[12];
    float next_px, next_py, next_pz, next_yaw;
    float next_pitch, next_speed, reward_accum, dist_accum;
    float min_sdf_accum, z_span_accum, pad0, pad1;
    uint  goals_hit, collisions, dyn_collisions, steps_done;
    uint  rng_state, traj_count, episode_step, eval_mode;
} ag;














