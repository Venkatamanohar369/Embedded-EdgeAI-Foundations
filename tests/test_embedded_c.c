/**
 * @file test_embedded_c.c
 * @brief Host unit tests for bare-metal, protocol, RTOS, and PID C modules.
 */

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "reg_utils.h"
#include "ring_buffer.h"
#include "frame_parser.h"
#include "rtos_task_monitor.h"
#include "pid_controller.h"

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

static void test_frame_parser(void) {
    frame_parser_t parser;
    frame_parser_init(&parser);

    uint8_t wire[FRAME_MAX_WIRE_LEN];
    uint8_t payload[64];
    for (uint8_t i = 0U; i < 64U; ++i) {
        payload[i] = (uint8_t)(i ^ 0x5AU);
    }

    /* Full 64-byte CAN-FD sized payload encode & decode with 0xAA sync glitch prefix */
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

    /* Zero-length payload frame */
    const size_t n0 = frame_encode(0x123U, NULL, 0U, wire, sizeof(wire));
    assert(n0 == (size_t)FRAME_HEADER_LEN + (size_t)FRAME_CRC_LEN);
    for (size_t i = 0U; i < n0; ++i) {
        st = frame_parser_feed_byte(&parser, wire[i], &out);
    }
    assert(st == FP_FRAME_READY);
    assert(out.frame_id == 0x123U);
    assert(out.length == 0U);

    /* Corrupted CRC detection */
    wire[n0 - 1U] ^= 0xFFU;
    for (size_t i = 0U; i < n0; ++i) {
        st = frame_parser_feed_byte(&parser, wire[i], &out);
    }
    assert(st == FP_ERR_BAD_CRC);
    assert(parser.stats.crc_errors == 1U);

    /* Idle-line reset mid-frame */
    assert(frame_parser_feed_byte(&parser, FRAME_SOF0, &out) == FP_INCOMPLETE);
    assert(frame_parser_feed_byte(&parser, FRAME_SOF1, &out) == FP_INCOMPLETE);
    frame_parser_reset(&parser);
    assert(parser.state == FP_STATE_WAIT_SOF0);
    assert(parser.stats.idle_resets == 1U);
}

static void test_pid_controller(void) {
    pid_controller_t pid;
    const pid_config_t bad_cfg = {1.0f, 0.0f, 0.0f, 0.0f, 0.01f, -10.0f, 10.0f};
    assert(pid_init(&pid, &bad_cfg) == PID_ERR_INVALID_ARG);

    /* Test ki == 0 with positive out_min (unidirectional ESC) does not jump integrator */
    const pid_config_t pd_esc_cfg = {2.0f, 0.0f, 0.1f, 0.01f, 0.02f, 10.0f, 100.0f};
    assert(pid_init(&pid, &pd_esc_cfg) == PID_OK);
    float cmd = 0.0f;
    assert(pid_update(&pid, 50.0f, 50.0f, &cmd) == PID_OK);
    assert(fabsf(pid.integrator) < 1e-6f);
    assert(fabsf(cmd - 10.0f) < 1e-5f);

    /* Closed-loop 1st-order plant convergence + anti-windup */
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
    /* (600 / 1000 + 1000 / 10000) * 100 = 70% */
    assert(fabsf(rtos_monitor_wcet_utilization_pct(&mon) - 70.0f) < 0.01f);
}

int main(void) {
    test_reg_utils();
    test_ring_buffer();
    test_frame_parser();
    test_pid_controller();
    test_rtos_task_monitor();
    printf("ALL C UNIT TESTS PASSED (5/5 suites)\n");
    return 0;
}
