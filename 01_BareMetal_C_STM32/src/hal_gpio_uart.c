/**
 * @file hal_gpio_uart.c
 * @brief Implementation of testable register-level GPIO & UART driver helpers.
 */

#include "hal_gpio_uart.h"
#include "reg_utils.h"

#define HAL_GPIO_MAX_PINS 16U

bool hal_gpio_config_pin(mmio_gpio_t *port,
                         uint8_t pin,
                         hal_gpio_mode_t mode,
                         hal_gpio_pull_t pull) {
    if ((port == NULL) || (pin >= HAL_GPIO_MAX_PINS)) {
        return false;
    }

    const uint8_t shift = (uint8_t)(pin * 2U);
    REG_WRITE_FIELD(port->MODER, shift, 2U, (uint32_t)mode);
    REG_WRITE_FIELD(port->PUPDR, shift, 2U, (uint32_t)pull);
    return true;
}

void hal_gpio_write_pin(mmio_gpio_t *port, uint8_t pin, bool high) {
    if ((port == NULL) || (pin >= HAL_GPIO_MAX_PINS)) {
        return;
    }

    if (high) {
        port->BSRR = BIT32(pin);
    } else {
        port->BSRR = BIT32((uint32_t)pin + 16U);
    }
}

bool hal_gpio_read_pin(const mmio_gpio_t *port, uint8_t pin) {
    if ((port == NULL) || (pin >= HAL_GPIO_MAX_PINS)) {
        return false;
    }

    return REG_TEST_BITS(port->IDR, BIT32(pin));
}

bool hal_uart_init(mmio_uart_t *uart, uint32_t pclk_hz, uint32_t baud_rate) {
    if ((uart == NULL) || (baud_rate == 0U) || (pclk_hz < baud_rate)) {
        return false;
    }

    /* Disable USART before updating BRR, then enable TX/RX and USART. */
    REG_CLR_BITS(uart->CR1, BIT32(HAL_UART_CR1_UE_BIT));

    /* Rounded integer division for oversampling by 16 (pclk / baud). */
    const uint32_t brr = (pclk_hz + (baud_rate / 2U)) / baud_rate;
    uart->BRR = brr;

    REG_SET_BITS(uart->CR1,
                 BIT32(HAL_UART_CR1_UE_BIT) |
                     BIT32(HAL_UART_CR1_TE_BIT) |
                     BIT32(HAL_UART_CR1_RE_BIT));
    return true;
}

bool hal_uart_write_byte(mmio_uart_t *uart, uint8_t byte, uint32_t timeout_iters) {
    if (uart == NULL) {
        return false;
    }

    if (!reg_poll_until(&uart->SR, BIT32(HAL_UART_SR_TXE_BIT), BIT32(HAL_UART_SR_TXE_BIT), timeout_iters)) {
        return false;
    }

    uart->DR = (uint32_t)byte;
    return true;
}

size_t hal_uart_write_buffer(mmio_uart_t *uart,
                             const uint8_t *data,
                             size_t len,
                             uint32_t per_byte_timeout) {
    if ((uart == NULL) || (data == NULL)) {
        return 0U;
    }

    size_t sent = 0U;
    for (size_t i = 0U; i < len; ++i) {
        if (!hal_uart_write_byte(uart, data[i], per_byte_timeout)) {
            break;
        }
        sent++;
    }
    return sent;
}

bool hal_uart_read_byte(const mmio_uart_t *uart, uint8_t *out_byte) {
    if ((uart == NULL) || (out_byte == NULL)) {
        return false;
    }

    if (!REG_TEST_BITS(uart->SR, BIT32(HAL_UART_SR_RXNE_BIT))) {
        return false;
    }

    *out_byte = (uint8_t)(uart->DR & 0xFFU);
    return true;
}
