/**
 * @file quad_encoder_estimator.c
 * @brief Implementation of wrap-safe quadrature encoder position and RPM estimator.
 */

#include "quad_encoder_estimator.h"

#include <math.h>
#include <stddef.h>

#define QUAD_TWO_PI_F 6.28318530718f

static bool is_power_of_two_mask(uint32_t mask) {
    /* Valid masks are (2^N - 1) for N in 8..32 (e.g. 0xFFFFU or 0xFFFFFFFFU). */
    if (mask == 0xFFFFFFFFU) {
        return true;
    }
    const uint32_t modulus = mask + 1U;
    return (modulus >= 256U) && ((modulus & (modulus - 1U)) == 0U);
}

static int32_t signed_wrap_delta(uint32_t now_cnt, uint32_t prev_cnt, uint32_t mask) {
    const uint32_t raw_diff = (now_cnt - prev_cnt) & mask;
    const uint32_t half_range = (mask >> 1U) + 1U;
    if (raw_diff >= half_range) {
        return (int32_t)raw_diff - (int32_t)(mask + 1U);
    }
    return (int32_t)raw_diff;
}

bool quad_enc_init(quad_enc_t *enc, const quad_enc_config_t *cfg, uint32_t initial_raw_cnt) {
    if ((enc == NULL) || (cfg == NULL)) {
        return false;
    }
    if ((cfg->counts_per_rev == 0U) || !is_power_of_two_mask(cfg->counter_mask) ||
        !isfinite(cfg->dt_s) || (cfg->dt_s <= 0.0f) ||
        !isfinite(cfg->vel_lpf_tau_s) || (cfg->vel_lpf_tau_s < 0.0f)) {
        return false;
    }

    enc->cfg = *cfg;
    enc->prev_raw_cnt = initial_raw_cnt & cfg->counter_mask;
    enc->total_counts = 0;
    enc->velocity_rpm = 0.0f;
    enc->velocity_rad_s = 0.0f;
    enc->initialized = true;
    enc->has_prev = true;
    return true;
}

bool quad_enc_update(quad_enc_t *enc, uint32_t raw_cnt) {
    if ((enc == NULL) || !enc->initialized) {
        return false;
    }

    const uint32_t masked = raw_cnt & enc->cfg.counter_mask;
    int32_t delta = 0;
    if (enc->has_prev) {
        if (enc->cfg.counter_mask == 0xFFFFFFFFU) {
            delta = (int32_t)(masked - enc->prev_raw_cnt);
        } else {
            delta = signed_wrap_delta(masked, enc->prev_raw_cnt, enc->cfg.counter_mask);
        }
    } else {
        enc->has_prev = true;
    }

    enc->prev_raw_cnt = masked;
    enc->total_counts += (int64_t)delta;

    const float revs = (float)delta / (float)enc->cfg.counts_per_rev;
    const float raw_rpm = (revs / enc->cfg.dt_s) * 60.0f;

    if (enc->cfg.vel_lpf_tau_s > 0.0f) {
        const float alpha = enc->cfg.dt_s / (enc->cfg.vel_lpf_tau_s + enc->cfg.dt_s);
        enc->velocity_rpm += alpha * (raw_rpm - enc->velocity_rpm);
    } else {
        enc->velocity_rpm = raw_rpm;
    }

    enc->velocity_rad_s = (enc->velocity_rpm / 60.0f) * QUAD_TWO_PI_F;
    return true;
}

double quad_enc_revolutions(const quad_enc_t *enc) {
    if ((enc == NULL) || !enc->initialized || (enc->cfg.counts_per_rev == 0U)) {
        return 0.0;
    }
    return (double)enc->total_counts / (double)enc->cfg.counts_per_rev;
}
