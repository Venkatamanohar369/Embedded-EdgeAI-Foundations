/**
 * @file pid_controller.h
 * @brief Public API for discrete-time PID controller with anti-windup and LPF derivative.
 */

#ifndef EMBEDDED_EDGEAI_PID_CONTROLLER_H
#define EMBEDDED_EDGEAI_PID_CONTROLLER_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PID_OK = 0,
    PID_ERR_INVALID_ARG = -1
} pid_status_t;

typedef struct {
    float kp;
    float ki;
    float kd;
    float dt_s;
    float tau_d_s;
    float out_min;
    float out_max;
} pid_config_t;

typedef struct {
    pid_config_t cfg;
    float integrator;
    float prev_measurement;
    float filtered_derivative;
    float last_output;
    bool initialized;
    bool has_prev_sample;
} pid_controller_t;

/**
 * @brief Validate configuration and initialize PID controller state.
 */
pid_status_t pid_init(pid_controller_t *pid, const pid_config_t *cfg);

/**
 * @brief Reset integrator and derivative filter state (bumpless on `current_measurement`).
 */
void pid_reset(pid_controller_t *pid, float current_measurement);

/**
 * @brief Update Kp/Ki/Kd gains at runtime without clearing integrator state.
 */
pid_status_t pid_set_gains(pid_controller_t *pid, float kp, float ki, float kd);

/**
 * @brief Execute one discrete PID step and write saturated control output.
 */
pid_status_t pid_update(pid_controller_t *pid,
                        float setpoint,
                        float measurement,
                        float *out_command);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_PID_CONTROLLER_H */
