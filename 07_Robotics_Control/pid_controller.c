/**
 * @file pid_controller.c
 * @brief Discrete-time PID controller with anti-windup and derivative filtering.
 *
 * Features:
 *   - Zero dynamic allocation; fixed sample period `dt_s`.
 *   - Derivative-on-measurement to eliminate setpoint kick.
 *   - First-order low-pass derivative filter (`tau_d_s`) to attenuate sensor noise.
 *   - Conditional integration + integral clamping to prevent windup during
 *     actuator saturation.
 */

#include "pid_controller.h"

#include <math.h>
#include <stddef.h>

static float clampf_range(float value, float min_val, float max_val) {
    if (value < min_val) {
        return min_val;
    }
    if (value > max_val) {
        return max_val;
    }
    return value;
}

static bool is_valid_config(const pid_config_t *cfg) {
    if (cfg == NULL) {
        return false;
    }
    if (!isfinite(cfg->kp) || !isfinite(cfg->ki) || !isfinite(cfg->kd) ||
        !isfinite(cfg->dt_s) || !isfinite(cfg->tau_d_s) ||
        !isfinite(cfg->out_min) || !isfinite(cfg->out_max)) {
        return false;
    }
    if ((cfg->dt_s <= 0.0f) || (cfg->tau_d_s < 0.0f) || (cfg->out_min >= cfg->out_max)) {
        return false;
    }
    return true;
}

void pid_reset(pid_controller_t *pid, float current_measurement) {
    if ((pid == NULL) || !pid->initialized) {
        return;
    }

    pid->integrator = 0.0f;
    pid->filtered_derivative = 0.0f;
    pid->last_output = clampf_range(0.0f, pid->cfg.out_min, pid->cfg.out_max);
    if (isfinite(current_measurement)) {
        pid->prev_measurement = current_measurement;
        pid->has_prev_sample = true;
    } else {
        pid->prev_measurement = 0.0f;
        pid->has_prev_sample = false;
    }
}

pid_status_t pid_init(pid_controller_t *pid, const pid_config_t *cfg) {
    if ((pid == NULL) || !is_valid_config(cfg)) {
        return PID_ERR_INVALID_ARG;
    }

    pid->cfg = *cfg;
    pid->initialized = true;
    pid_reset(pid, 0.0f);
    pid->has_prev_sample = false;

    return PID_OK;
}

pid_status_t pid_set_gains(pid_controller_t *pid, float kp, float ki, float kd) {
    if ((pid == NULL) || !pid->initialized) {
        return PID_ERR_INVALID_ARG;
    }
    if (!isfinite(kp) || !isfinite(ki) || !isfinite(kd)) {
        return PID_ERR_INVALID_ARG;
    }

    pid->cfg.kp = kp;
    pid->cfg.ki = ki;
    pid->cfg.kd = kd;
    return PID_OK;
}

pid_status_t pid_update(pid_controller_t *pid,
                        float setpoint,
                        float measurement,
                        float *out_command) {
    if ((pid == NULL) || (out_command == NULL) || !pid->initialized) {
        return PID_ERR_INVALID_ARG;
    }
    if (!isfinite(setpoint) || !isfinite(measurement)) {
        return PID_ERR_INVALID_ARG;
    }

    const float error = setpoint - measurement;
    const float p_term = pid->cfg.kp * error;

    /* Derivative-on-measurement avoids abrupt spikes on setpoint step changes. */
    float d_term = 0.0f;
    if (pid->has_prev_sample) {
        const float raw_d_meas = (measurement - pid->prev_measurement) / pid->cfg.dt_s;
        if (pid->cfg.tau_d_s > 0.0f) {
            const float alpha = pid->cfg.dt_s / (pid->cfg.tau_d_s + pid->cfg.dt_s);
            pid->filtered_derivative += alpha * ((-raw_d_meas) - pid->filtered_derivative);
        } else {
            pid->filtered_derivative = -raw_d_meas;
        }
        d_term = pid->cfg.kd * pid->filtered_derivative;
    } else {
        pid->filtered_derivative = 0.0f;
        pid->has_prev_sample = true;
    }
    pid->prev_measurement = measurement;

    /* Conditional integration: freeze integrator if saturated and error pushes further. */
    if (pid->cfg.ki != 0.0f) {
        const float candidate_i = pid->integrator + (pid->cfg.ki * error * pid->cfg.dt_s);
        const float unclamped_sum = p_term + candidate_i + d_term;

        const bool sat_high = (unclamped_sum > pid->cfg.out_max) && (error > 0.0f);
        const bool sat_low = (unclamped_sum < pid->cfg.out_min) && (error < 0.0f);

        if (!sat_high && !sat_low) {
            const float i_min = (pid->cfg.out_min < 0.0f) ? pid->cfg.out_min : 0.0f;
            const float i_max = (pid->cfg.out_max > 0.0f) ? pid->cfg.out_max : 0.0f;
            pid->integrator = clampf_range(candidate_i, i_min, i_max);
        }
    }

    const float output = clampf_range(p_term + pid->integrator + d_term,
                                      pid->cfg.out_min,
                                      pid->cfg.out_max);
    pid->last_output = output;
    *out_command = output;

    return PID_OK;
}
