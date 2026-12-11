/**
 * @file test_embedded_c.c
 * @brief Host unit tests for bare-metal, protocol, RTOS, and robotics C modules.
 */

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "reg_utils.h"
#include "ring_buffer.h"
#include "hal_gpio_uart.h"
#include "crc32_hw_sw.h"
#include "frame_parser.h"
#include "i2c_bus_recovery.h"
#include "rtos_task_monitor.h"
#include "fixed_block_pool.h"
#include "pid_controller.h"
#include "quad_encoder_estimator.h"

static void test_reg_utils(void) {
    uint32_t fake_reg = 0x12345678U;

    assert(BIT32(0) == 0x00000001U);
    assert(BIT32(31) == 0x80000000U);
    assert(BIT32(32) == 0U);
    assert(BIT_MASK32(4) == 0x0FU);
    assert(BIT_MASK32(32) == 0xFFFFFFFFU);
    assert(FIELD_MASK32(8, 4) == 0x00000F00U);
    assert(FIELD_MASK32(32, 4) == 0U);
    assert(FIELD_PREP32(8, 4, 0xFFU) == 0x00000F00U);
    assert(FIELD_GET32(fake_reg, 8, 8) == 0x56U);

    REG_WRITE_FIELD(fake_reg, 8, 8, 0xABU);
    assert(fake_reg == 0x1234AB78U);
    assert(REG_TEST_BITS(fake_reg, BIT32(15)));
    assert(REG_TEST_ALL_BITS(fake_reg, 0x0000AB00U));

    volatile uint32_t status_reg = 0x00000004U;
    assert(reg_poll_until(&status_reg, 0x00000004U, 0x00000004U, 10U));
    assert(!reg_poll_until(&status_reg, 0x00000008U, 0x00000008U, 10U));
    assert(!reg_poll_until(NULL, 1U, 1U, 10U));
}

static void test_ring_buffer(void) {
    uint8_t storage[8];
    uint8_t bad_storage[6];
    ring_buffer_t rb;

    assert(ring_buffer_init(&rb, bad_storage, 6U) == RB_ERR_INVALID_ARG);
    assert(ring_buffer_init(&rb, storage, 1U) == RB_ERR_INVALID_ARG);
    assert(ring_buffer_init(NULL, storage, 8U) == RB_ERR_INVALID_ARG);
    assert(ring_buffer_init(&rb, storage, 8U) == RB_OK);

    assert(ring_buffer_capacity(&rb) == 8U);
    assert(ring_buffer_is_empty(&rb));
    assert(ring_buffer_free_space(&rb) == 8U);

    for (uint8_t i = 0U; i < 8U; ++i) {
        assert(ring_buffer_push(&rb, (uint8_t)(i + 10U)) == RB_OK);
    }
    assert(ring_buffer_is_full(&rb));
    assert(ring_buffer_push(&rb, 99U) == RB_ERR_FULL);

    uint8_t byte = 0U;
    assert(ring_buffer_peek(&rb, &byte) == RB_OK);
    assert(byte == 10U);
    assert(ring_buffer_count(&rb) == 8U);

    assert(ring_buffer_discard(&rb, 3U) == 3U);
    assert(ring_buffer_count(&rb) == 5U);
    assert(ring_buffer_pop(&rb, &byte) == RB_OK);
    assert(byte == 13U);

    const uint8_t tx[4] = {0xA1U, 0xB2U, 0xC3U, 0xD4U};
    assert(ring_buffer_write(&rb, tx, 4U) == 4U);
    assert(ring_buffer_is_full(&rb));

    uint8_t rx[8] = {0};
    assert(ring_buffer_read(&rb, rx, 8U) == 8U);
    assert(rx[0] == 14U && rx[3] == 17U && rx[4] == 0xA1U && rx[7] == 0xD4U);
    assert(ring_buffer_is_empty(&rb));
    assert(ring_buffer_pop(&rb, &byte) == RB_ERR_EMPTY);
}

static void test_hal_gpio_uart(void) {
    mmio_gpio_t gpio = {0};
    assert(!hal_gpio_config_pin(&gpio, 16U, GPIO_MODE_OUTPUT, GPIO_PULL_NONE));
    assert(hal_gpio_config_pin(&gpio, 5U, GPIO_MODE_OUTPUT, GPIO_PULL_UP));
    assert(FIELD_GET32(gpio.MODER, 10U, 2U) == GPIO_MODE_OUTPUT);
    assert(FIELD_GET32(gpio.PUPDR, 10U, 2U) == GPIO_PULL_UP);

    hal_gpio_write_pin(&gpio, 5U, true);
    assert(gpio.BSRR == BIT32(5U));
    hal_gpio_write_pin(&gpio, 5U, false);
    assert(gpio.BSRR == BIT32(21U));

    gpio.IDR = BIT32(13U);
    assert(hal_gpio_read_pin(&gpio, 13U));
    assert(!hal_gpio_read_pin(&gpio, 12U));

    mmio_uart_t uart = {0};
    assert(hal_uart_init(&uart, 16000000U, 115200U));
    assert(uart.BRR == 139U);
    assert(REG_TEST_ALL_BITS(uart.CR1, BIT32(HAL_UART_CR1_UE_BIT) | BIT32(HAL_UART_CR1_TE_BIT) | BIT32(HAL_UART_CR1_RE_BIT)));

    /* TXE=0 times out deterministically */
    assert(!hal_uart_write_byte(&uart, 0x55U, 5U));

    /* TXE=1 sends byte */
    uart.SR = BIT32(HAL_UART_SR_TXE_BIT);
    assert(hal_uart_write_byte(&uart, 0xA5U, 5U));
    assert(uart.DR == 0xA5U);

    /* RXNE=1 reads byte */
    uint8_t rx_byte = 0U;
    assert(!hal_uart_read_byte(&uart, &rx_byte));
    uart.SR |= BIT32(HAL_UART_SR_RXNE_BIT);
    uart.DR = 0x3CU;
    assert(hal_uart_read_byte(&uart, &rx_byte));
    assert(rx_byte == 0x3CU);
}

static void test_crc32_and_crc16(void) {
    /* Standard IEEE 802.3 CRC-32 and CRC-16/CCITT-FALSE check vector: "123456789" */
    const uint8_t vec[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    assert(crc32_ieee_compute(vec, 9U) == 0xCBF43926U);
    assert(crc16_ccitt_compute(vec, 9U) == 0x29B1U);

    /* Incremental update across two chunks matches one-shot computation */
    uint32_t acc = crc32_ieee_update(0xFFFFFFFFU, vec, 4U);
    acc = crc32_ieee_update(acc, &vec[4], 5U);
    assert((~acc) == 0xCBF43926U);
}

static void test_frame_parser(void) {
    frame_parser_t parser;
    frame_parser_init(&parser);

    uint8_t wire[FRAME_MAX_WIRE_LEN];
    uint8_t payload[64];
    for (uint8_t i = 0U; i < 64U; ++i) {
        payload[i] = (uint8_t)(i ^ 0x5AU);
    }

    const size_t n = frame_encode(0x18DAF110U, payload, 64U, wire, sizeof(wire));
    assert(n == FRAME_MAX_WIRE_LEN);

    parsed_frame_t out;
    assert(frame_parser_feed_byte(&parser, 0x00U, &out) == FP_INCOMPLETE);
    assert(frame_parser_feed_byte(&parser, FRAME_SOF0, &out) == FP_INCOMPLETE);

    fp_status_t st = FP_INCOMPLETE;
    for (size_t i = 0U; i < n; ++i) {
        st = frame_parser_feed_byte(&parser, wire[i], &out);
        if (i + 1U < n) {
            assert(st == FP_INCOMPLETE);
        }
    }
    assert(st == FP_FRAME_READY);
    assert(out.frame_id == 0x18DAF110U);
    assert(out.length == 64U);
    assert(memcmp(out.payload, payload, 64U) == 0);
    assert(parser.stats.frames_ok == 1U);
    assert(parser.stats.framing_errors == 1U);

    const size_t n0 = frame_encode(0x123U, NULL, 0U, wire, sizeof(wire));
    assert(n0 == (size_t)FRAME_HEADER_LEN + (size_t)FRAME_CRC_LEN);
    for (size_t i = 0U; i < n0; ++i) {
        st = frame_parser_feed_byte(&parser, wire[i], &out);
    }
    assert(st == FP_FRAME_READY);
    assert(out.frame_id == 0x123U);
    assert(out.length == 0U);

    wire[n0 - 1U] ^= 0xFFU;
    for (size_t i = 0U; i < n0; ++i) {
        st = frame_parser_feed_byte(&parser, wire[i], &out);
    }
    assert(st == FP_ERR_BAD_CRC);
    assert(parser.stats.crc_errors == 1U);

    assert(frame_parser_feed_byte(&parser, FRAME_SOF0, &out) == FP_INCOMPLETE);
    assert(frame_parser_feed_byte(&parser, FRAME_SOF1, &out) == FP_INCOMPLETE);
    frame_parser_reset(&parser);
    assert(parser.state == FP_STATE_WAIT_SOF0);
    assert(parser.stats.idle_resets == 1U);
}

typedef struct {
    bool scl_high;
    bool sda_driven_high;
    uint8_t stuck_cycles_remaining;
    bool stop_seen;
} fake_i2c_bus_t;

static void mock_set_scl(bool high, void *ctx) {
    fake_i2c_bus_t *bus = (fake_i2c_bus_t *)ctx;
    if (!bus->scl_high && high && (bus->stuck_cycles_remaining > 0U)) {
        bus->stuck_cycles_remaining--;
    }
    bus->scl_high = high;
}

static void mock_set_sda(bool high, void *ctx) {
    fake_i2c_bus_t *bus = (fake_i2c_bus_t *)ctx;
    if (bus->scl_high && !bus->sda_driven_high && high && (bus->stuck_cycles_remaining == 0U)) {
        bus->stop_seen = true;
    }
    bus->sda_driven_high = high;
}

static bool mock_read_sda(void *ctx) {
    const fake_i2c_bus_t *bus = (const fake_i2c_bus_t *)ctx;
    return bus->sda_driven_high && (bus->stuck_cycles_remaining == 0U);
}

static void mock_delay(void *ctx) {
    (void)ctx;
}

static void test_i2c_bus_recovery(void) {
    /* SCL starts idle-HIGH while a slave holds SDA LOW for 4 rising SCL edges. */
    fake_i2c_bus_t bus = {true, false, 4U, false};
    const i2c_gpio_ops_t ops = {
        mock_set_scl,
        mock_set_sda,
        mock_read_sda,
        mock_delay,
        &bus
    };

    uint8_t clocks = 0U;
    assert(i2c_recover_bus(&ops, &clocks) == I2C_REC_OK_RECOVERED);
    assert(clocks == 4U);
    assert(bus.stop_seen);

    /* Already idle returns immediately with 0 clocks */
    assert(i2c_recover_bus(&ops, &clocks) == I2C_REC_OK_ALREADY_IDLE);
    assert(clocks == 0U);

    /* Permanently shorted SDA fails after 9 clocks */
    bus.stuck_cycles_remaining = 99U;
    assert(i2c_recover_bus(&ops, &clocks) == I2C_REC_ERR_STUCK_LOW);
    assert(clocks == 9U);
}

static void test_rtos_task_monitor(void) {
    rtos_task_record_t records[2];
    rtos_monitor_t mon;
    size_t ctrl_id = 0U;
    size_t comm_id = 0U;
    size_t extra_id = 0U;

    assert(rtos_monitor_init(&mon, records, 2U) == RTOS_MON_OK);
    assert(rtos_monitor_register(&mon, "control", 1000U, 500U, 256U, &ctrl_id) == RTOS_MON_OK);
    assert(rtos_monitor_register(&mon, "comms", 10000U, 5000U, 512U, &comm_id) == RTOS_MON_OK);
    assert(rtos_monitor_register(&mon, "extra", 1000U, 500U, 128U, &extra_id) == RTOS_MON_ERR_FULL);

    assert(rtos_monitor_record_run(&mon, ctrl_id, 200U, 192U) == RTOS_MON_OK);
    assert(rtos_monitor_record_run(&mon, ctrl_id, 600U, 128U) == RTOS_MON_OK);
    assert(rtos_monitor_record_run(&mon, comm_id, 1000U, 256U) == RTOS_MON_OK);

    assert(records[ctrl_id].wcet_us == 600U);
    assert(records[ctrl_id].bcet_us == 200U);
    assert(records[ctrl_id].deadline_misses == 1U);
    assert(rtos_monitor_total_misses(&mon) == 1U);
    assert(fabsf(rtos_monitor_stack_peak_pct(&mon, ctrl_id) - 50.0f) < 0.01f);
    assert(fabsf(rtos_monitor_wcet_utilization_pct(&mon) - 70.0f) < 0.01f);
}

static void test_fixed_block_pool(void) {
    static uint8_t backing[256] __attribute__((aligned(16)));
    fixed_block_pool_t pool;

    assert(fbp_init(&pool, backing, sizeof(backing), 24U, 4U) == FBP_OK);
    assert(fbp_free_count(&pool) == 4U);

    void *b0 = fbp_alloc(&pool);
    void *b1 = fbp_alloc(&pool);
    void *b2 = fbp_alloc(&pool);
    void *b3 = fbp_alloc(&pool);
    assert((b0 != NULL) && (b1 != NULL) && (b2 != NULL) && (b3 != NULL));
    assert(fbp_alloc(&pool) == NULL);
    assert(fbp_min_free_watermark(&pool) == 0U);

    /* Unaligned or out-of-range pointer rejected */
    assert(fbp_free(&pool, (uint8_t *)b0 + 1U) == FBP_ERR_INVALID_ARG);
    assert(fbp_free(&pool, &pool) == FBP_ERR_INVALID_ARG);

    assert(fbp_free(&pool, b1) == FBP_OK);
    assert(fbp_free(&pool, b3) == FBP_OK);
    assert(fbp_free_count(&pool) == 2U);
    assert(fbp_alloc(&pool) == b3);
}

static void test_pid_controller(void) {
    pid_controller_t pid;
    const pid_config_t bad_cfg = {1.0f, 0.0f, 0.0f, 0.0f, 0.01f, -10.0f, 10.0f};
    assert(pid_init(&pid, &bad_cfg) == PID_ERR_INVALID_ARG);

    const pid_config_t pd_esc_cfg = {2.0f, 0.0f, 0.1f, 0.01f, 0.02f, 10.0f, 100.0f};
    assert(pid_init(&pid, &pd_esc_cfg) == PID_OK);
    float cmd = 0.0f;
    assert(pid_update(&pid, 50.0f, 50.0f, &cmd) == PID_OK);
    assert(fabsf(pid.integrator) < 1e-6f);
    assert(fabsf(cmd - 10.0f) < 1e-5f);

    const pid_config_t loop_cfg = {2.5f, 4.0f, 0.05f, 0.01f, 0.02f, -100.0f, 100.0f};
    assert(pid_init(&pid, &loop_cfg) == PID_OK);
    float plant = 0.0f;
    const float setpoint = 40.0f;
    for (int step = 0; step < 500; ++step) {
        assert(pid_update(&pid, setpoint, plant, &cmd) == PID_OK);
        assert((cmd >= -100.0f) && (cmd <= 100.0f));
        plant += 0.01f * (-plant + cmd);
    }
    assert(fabsf(setpoint - plant) < 0.5f);
}

static void test_quad_encoder_estimator(void) {
    quad_enc_t enc;
    const quad_enc_config_t cfg = {
        .counts_per_rev = 4000U,
        .counter_mask = 0xFFFFU,
        .dt_s = 0.01f,
        .vel_lpf_tau_s = 0.0f
    };

    /* Forward wrap across 16-bit timer boundary: 65500 -> 64 (+100 counts in 10ms = 150 RPM) */
    assert(quad_enc_init(&enc, &cfg, 65500U));
    assert(quad_enc_update(&enc, 64U));
    assert(enc.total_counts == 100);
    assert(fabsf(enc.velocity_rpm - 150.0f) < 0.01f);

    /* Reverse wrap across 16-bit boundary: 64 -> 65400 (-200 counts = -300 RPM) */
    assert(quad_enc_update(&enc, 65400U));
    assert(enc.total_counts == -100);
    assert(fabsf(enc.velocity_rpm - (-300.0f)) < 0.01f);
    assert(fabs(quad_enc_revolutions(&enc) - (-0.025)) < 1e-6);
}

int main(void) {
    test_reg_utils();
    test_ring_buffer();
    test_hal_gpio_uart();
    test_crc32_and_crc16();
    test_frame_parser();
    test_i2c_bus_recovery();
    test_rtos_task_monitor();
    test_fixed_block_pool();
    test_pid_controller();
    test_quad_encoder_estimator();
    printf("ALL C UNIT TESTS PASSED (10/10 suites)\n");
    return 0;
}
