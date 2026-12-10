/**
 * @file frame_parser.h
 * @brief Public API for deterministic FSM frame encoder/decoder (UART/CAN bridge).
 */

#ifndef EMBEDDED_EDGEAI_FRAME_PARSER_H
#define EMBEDDED_EDGEAI_FRAME_PARSER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FRAME_SOF0         ((uint8_t)0xAAU)
#define FRAME_SOF1         ((uint8_t)0x55U)
#define FRAME_MAX_PAYLOAD  ((uint8_t)64U)
#define FRAME_HEADER_LEN   (2U + 4U + 1U) /* SOF0 + SOF1 + ID(4) + LEN(1) */
#define FRAME_CRC_LEN      (2U)
#define FRAME_MAX_WIRE_LEN ((size_t)FRAME_HEADER_LEN + (size_t)FRAME_MAX_PAYLOAD + (size_t)FRAME_CRC_LEN)

typedef enum {
    FP_STATE_WAIT_SOF0 = 0,
    FP_STATE_WAIT_SOF1,
    FP_STATE_READ_ID,
    FP_STATE_READ_LEN,
    FP_STATE_READ_PAYLOAD,
    FP_STATE_READ_CRC_LO,
    FP_STATE_READ_CRC_HI
} fp_state_t;

typedef enum {
    FP_INCOMPLETE = 0,
    FP_FRAME_READY = 1,
    FP_ERR_INVALID_ARG = -1,
    FP_ERR_BAD_LENGTH = -2,
    FP_ERR_BAD_CRC = -3
} fp_status_t;

typedef struct {
    uint32_t frame_id;
    uint8_t length;
    uint8_t payload[FRAME_MAX_PAYLOAD];
} parsed_frame_t;

typedef struct {
    uint32_t frames_ok;
    uint32_t crc_errors;
    uint32_t length_errors;
    uint32_t framing_errors;
    uint32_t idle_resets;
} fp_stats_t;

typedef struct {
    fp_state_t state;
    uint8_t id_idx;
    uint8_t id_bytes[4];
    uint8_t payload_idx;
    uint16_t rx_crc;
    uint16_t running_crc;
    parsed_frame_t frame;
    fp_stats_t stats;
} frame_parser_t;

/**
 * @brief Initialize parser state and clear diagnostic counters.
 */
void frame_parser_init(frame_parser_t *parser);

/**
 * @brief Reset an in-progress partial frame (e.g., on UART IDLE-line timeout)
 *        while preserving cumulative diagnostic counters.
 */
void frame_parser_reset(frame_parser_t *parser);

/**
 * @brief Feed one incoming byte into the deterministic frame state machine.
 *
 * @param parser     Parser state instance.
 * @param byte       Next received byte from UART/CAN ring buffer.
 * @param out_frame  Optional destination populated when FP_FRAME_READY is returned.
 * @return FP_FRAME_READY when a CRC-verified packet completes, FP_INCOMPLETE
 *         while decoding, or negative fp_status_t on error.
 */
fp_status_t frame_parser_feed_byte(frame_parser_t *parser,
                                   uint8_t byte,
                                   parsed_frame_t *out_frame);

/**
 * @brief Encode a frame_id and payload into wire format with CRC-16-CCITT.
 *
 * @return Total encoded wire length in bytes, or 0 on invalid arguments/capacity.
 */
size_t frame_encode(uint32_t frame_id,
                    const uint8_t *payload,
                    uint8_t length,
                    uint8_t *out_wire,
                    size_t out_capacity);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_FRAME_PARSER_H */
