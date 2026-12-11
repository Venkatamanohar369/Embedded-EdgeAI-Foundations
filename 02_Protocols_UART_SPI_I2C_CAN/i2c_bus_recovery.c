/**
 * @file i2c_bus_recovery.c
 * @brief Implementation of 9-clock I2C stuck-SDA bus recovery.
 */

#include "i2c_bus_recovery.h"

#include <stddef.h>

#define I2C_MAX_RECOVERY_CLOCKS 9U

static bool is_valid_ops(const i2c_gpio_ops_t *ops) {
    return (ops != NULL) &&
           (ops->set_scl != NULL) &&
           (ops->set_sda != NULL) &&
           (ops->read_sda != NULL) &&
           (ops->delay_half_period != NULL);
}

i2c_recovery_status_t i2c_recover_bus(const i2c_gpio_ops_t *ops, uint8_t *out_clocks_sent) {
    if (!is_valid_ops(ops)) {
        return I2C_REC_ERR_INVALID_ARG;
    }

    if (out_clocks_sent != NULL) {
        *out_clocks_sent = 0U;
    }

    /* Release both open-drain lines and verify whether SDA is actually stuck LOW. */
    ops->set_sda(true, ops->ctx);
    ops->set_scl(true, ops->ctx);
    ops->delay_half_period(ops->ctx);

    if (ops->read_sda(ops->ctx)) {
        return I2C_REC_OK_ALREADY_IDLE;
    }

    uint8_t clocks = 0U;
    for (uint8_t i = 0U; i < I2C_MAX_RECOVERY_CLOCKS; ++i) {
        ops->set_scl(false, ops->ctx);
        ops->delay_half_period(ops->ctx);
        ops->set_scl(true, ops->ctx);
        ops->delay_half_period(ops->ctx);
        clocks++;

        if (ops->read_sda(ops->ctx)) {
            break;
        }
    }

    if (out_clocks_sent != NULL) {
        *out_clocks_sent = clocks;
    }

    if (!ops->read_sda(ops->ctx)) {
        return I2C_REC_ERR_STUCK_LOW;
    }

    /* Issue STOP condition: pull SDA LOW while SCL LOW, raise SCL, then release SDA HIGH. */
    ops->set_scl(false, ops->ctx);
    ops->delay_half_period(ops->ctx);
    ops->set_sda(false, ops->ctx);
    ops->delay_half_period(ops->ctx);
    ops->set_scl(true, ops->ctx);
    ops->delay_half_period(ops->ctx);
    ops->set_sda(true, ops->ctx);
    ops->delay_half_period(ops->ctx);

    return ops->read_sda(ops->ctx) ? I2C_REC_OK_RECOVERED : I2C_REC_ERR_STUCK_LOW;
}
