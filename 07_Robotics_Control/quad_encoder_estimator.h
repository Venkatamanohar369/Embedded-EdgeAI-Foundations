/**
 * @file quad_encoder_estimator.h
 * @brief Hardware-counter wrap-safe quadrature encoder position & RPM estimator.
 */

#ifndef EMBEDDED_EDGEAI_QUAD_ENCODER_ESTIMATOR_H
#define EMBEDDED_EDGEAI_QUAD_ENCODER_ESTIMATOR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t counts_per_rev; /**< Effective 4x quadrature edges per shaft revolution. */
    uint32_t counter_mask;   /**< Timer mask (e.g., 0xFFFFU for 16-bit TIMx->CNT, 0xFFFFFFFFU for 32-bit). */
    float dt_s;              /**< Fixed control-loop sample interval in seconds. */
    float vel_lpf_tau_s;     /**< Low-pass time constant for RPM smoothing (0 = unfiltered). */
} quad_enc_config_t;

typedef struct {
    quad_enc_config_t cfg;
    uint32_t prev_raw_cnt;
    int64_t total_counts;
    float velocity_rpm;
    float velocity_rad_s;
    bool initialized;
    bool has_prev;
} quad_enc_t;

/**
 * @brief Initialize quadrature encoder estimator and zero position accumulators.
 */
bool quad_enc_init(quad_enc_t *enc, const quad_enc_config_t *cfg, uint32_t initial_raw_cnt);

/**
 * @brief Update accumulated position and filtered angular velocity from raw timer count.
 *
 * Uses two's-complement wrap-around arithmetic over `counter_mask` so 16-bit
 * and 32-bit hardware encoder timers roll over cleanly in both directions.
 */
bool quad_enc_update(quad_enc_t *enc, uint32_t raw_cnt);

/**
 * @brief Return cumulative shaft revolutions since initialization.
 */
double quad_enc_revolutions(const quad_enc_t *enc);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_QUAD_ENCODER_ESTIMATOR_H */
