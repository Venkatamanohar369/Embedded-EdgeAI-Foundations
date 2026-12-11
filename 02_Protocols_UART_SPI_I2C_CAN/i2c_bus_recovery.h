/**
 * @file i2c_bus_recovery.h
 * @brief I2C stuck-SDA recovery via 9-clock bit-bang and STOP generation.
 *
 * When an MCU resets mid-I2C transaction, an open-drain slave can remain stuck
 * driving SDA LOW. Clocking SCL up to 9 times until SDA releases, followed by a
 * valid STOP transition (SCL HIGH while SDA rises LOW->HIGH), frees the bus.
 */

#ifndef EMBEDDED_EDGEAI_I2C_BUS_RECOVERY_H
#define EMBEDDED_EDGEAI_I2C_BUS_RECOVERY_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    I2C_REC_OK_ALREADY_IDLE = 0,
    I2C_REC_OK_RECOVERED = 1,
    I2C_REC_ERR_INVALID_ARG = -1,
    I2C_REC_ERR_STUCK_LOW = -2
} i2c_recovery_status_t;

typedef struct {
    void (*set_scl)(bool high, void *ctx);
    void (*set_sda)(bool high, void *ctx);
    bool (*read_sda)(void *ctx);
    void (*delay_half_period)(void *ctx);
    void *ctx;
} i2c_gpio_ops_t;

/**
 * @brief Attempt to recover a locked I2C bus using up to 9 SCL clock pulses + STOP.
 *
 * @param ops              Hardware GPIO open-drain callbacks (true = Hi-Z/pull-up HIGH, false = drive LOW).
 * @param out_clocks_sent  Optional counter populated with the number of SCL pulses issued (0..9).
 */
i2c_recovery_status_t i2c_recover_bus(const i2c_gpio_ops_t *ops, uint8_t *out_clocks_sent);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_I2C_BUS_RECOVERY_H */
