/**
 * @file hal_gpio_uart.h
 * @brief Testable register-level STM32-style GPIO & UART HAL using reg_utils.h.
 *
 * Accepts explicit volatile register block pointers so the exact driver code
 * runs both on real Cortex-M MMIO peripherals and in host unit tests.
 */

#ifndef EMBEDDED_EDGEAI_HAL_GPIO_UART_H
#define EMBEDDED_EDGEAI_HAL_GPIO_UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    volatile uint32_t MODER;   /* 0x00: Mode register (2 bits/pin) */
    volatile uint32_t OTYPER;  /* 0x04: Output type register */
    volatile uint32_t OSPEEDR; /* 0x08: Output speed register */
    volatile uint32_t PUPDR;   /* 0x0C: Pull-up/pull-down register */
    volatile uint32_t IDR;     /* 0x10: Input data register */
    volatile uint32_t ODR;     /* 0x14: Output data register */
    volatile uint32_t BSRR;    /* 0x18: Atomic bit set/reset register */
} mmio_gpio_t;

typedef struct {
    volatile uint32_t SR;   /* 0x00: Status register (TXE=bit7, RXNE=bit5, TC=bit6) */
    volatile uint32_t DR;   /* 0x04: Data register */
    volatile uint32_t BRR;  /* 0x08: Baud rate register */
    volatile uint32_t CR1;  /* 0x0C: Control register 1 (UE=bit13, TE=bit3, RE=bit2) */
} mmio_uart_t;

#define HAL_UART_SR_RXNE_BIT 5U
#define HAL_UART_SR_TC_BIT   6U
#define HAL_UART_SR_TXE_BIT  7U

#define HAL_UART_CR1_RE_BIT  2U
#define HAL_UART_CR1_TE_BIT  3U
#define HAL_UART_CR1_UE_BIT  13U

typedef enum {
    GPIO_MODE_INPUT = 0U,
    GPIO_MODE_OUTPUT = 1U,
    GPIO_MODE_AF = 2U,
    GPIO_MODE_ANALOG = 3U
} hal_gpio_mode_t;

typedef enum {
    GPIO_PULL_NONE = 0U,
    GPIO_PULL_UP = 1U,
    GPIO_PULL_DOWN = 2U
} hal_gpio_pull_t;

bool hal_gpio_config_pin(mmio_gpio_t *port,
                         uint8_t pin,
                         hal_gpio_mode_t mode,
                         hal_gpio_pull_t pull);

void hal_gpio_write_pin(mmio_gpio_t *port, uint8_t pin, bool high);

bool hal_gpio_read_pin(const mmio_gpio_t *port, uint8_t pin);

bool hal_uart_init(mmio_uart_t *uart, uint32_t pclk_hz, uint32_t baud_rate);

bool hal_uart_write_byte(mmio_uart_t *uart, uint8_t byte, uint32_t timeout_iters);

size_t hal_uart_write_buffer(mmio_uart_t *uart,
                             const uint8_t *data,
                             size_t len,
                             uint32_t per_byte_timeout);

bool hal_uart_read_byte(const mmio_uart_t *uart, uint8_t *out_byte);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_HAL_GPIO_UART_H */
