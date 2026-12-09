/**
 * @file frame_parser.c
 * @brief Deterministic FSM frame encoder/decoder for UART and CAN-bridge links.
 *
 * Wire Frame Format (little-endian multi-byte fields):
 *   [0]      SOF0     (0xAA)
 *   [1]      SOF1     (0x55)
 *   [2..5]   FRAME_ID (uint32_t LE: CAN 11/29-bit ID or UART message ID)
 *   [6]      LEN      (uint8_t: 0..FRAME_MAX_PAYLOAD, supports CAN-FD 64B)
 *   [7..N]   PAYLOAD  (LEN bytes)
 *   [N+1..2] CRC16    (uint16_t LE: CRC-16/CCITT-FALSE over FRAME_ID..PAYLOAD)
 *
 * Zero dynamic allocation; O(1) per-byte execution suitable for ISR or DMA
 * ring-buffer drain loops.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FRAME_SOF0        ((uint8_t)0xAAU)
#define FRAME_SOF1        ((uint8_t)0x55U)
#define FRAME_MAX_PAYLOAD ((uint8_t)64U)
#define FRAME_HEADER_LEN  (2U + 4U + 1U) /* SOF0 + SOF1 + ID(4) + LEN(1) */
#define FRAME_CRC_LEN     (2U)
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

static uint16_t crc16_ccitt_update(uint16_t crc, uint8_t byte) {
    crc ^= (uint16_t)((uint16_t)byte << 8U);
    for (uint8_t bit = 0U; bit < 8U; ++bit) {
        if ((crc & 0x8000U) != 0U) {
            crc = (uint16_t)((crc << 1U) ^ 0x1021U);
        } else {
            crc = (uint16_t)(crc << 1U);
        }
    }
    return crc;
}

static void parser_reset_fsm(frame_parser_t *parser) {
    parser->state = FP_STATE_WAIT_SOF0;
    parser->id_idx = 0U;
    parser->payload_idx = 0U;
    parser->rx_crc = 0U;
    parser->running_crc = 0xFFFFU;
    parser->frame.frame_id = 0U;
    parser->frame.length = 0U;
}

void frame_parser_init(frame_parser_t *parser) {
    if (parser == NULL) {
        return;
    }

    parser_reset_fsm(parser);
    parser->stats.frames_ok = 0U;
    parser->stats.crc_errors = 0U;
    parser->stats.length_errors = 0U;
    parser->stats.framing_errors = 0U;
}

fp_status_t frame_parser_feed_byte(frame_parser_t *parser,
                                   uint8_t byte,
                                   parsed_frame_t *out_frame) {
    if (parser == NULL) {
        return FP_ERR_INVALID_ARG;
    }

    switch (parser->state) {
        case FP_STATE_WAIT_SOF0:
            if (byte == FRAME_SOF0) {
                parser->state = FP_STATE_WAIT_SOF1;
            }
            return FP_INCOMPLETE;

        case FP_STATE_WAIT_SOF1:
            if (byte == FRAME_SOF1) {
                parser->id_idx = 0U;
                parser->payload_idx = 0U;
                parser->running_crc = 0xFFFFU;
                parser->state = FP_STATE_READ_ID;
            } else if (byte == FRAME_SOF0) {
                /* Handle repeated 0xAA sync bytes without missing 0xAA 0x55. */
                parser->stats.framing_errors++;
            } else {
                parser->stats.framing_errors++;
                parser->state = FP_STATE_WAIT_SOF0;
            }
            return FP_INCOMPLETE;

        case FP_STATE_READ_ID:
            parser->id_bytes[parser->id_idx++] = byte;
            parser->running_crc = crc16_ccitt_update(parser->running_crc, byte);
            if (parser->id_idx >= 4U) {
                parser->frame.frame_id =
                    ((uint32_t)parser->id_bytes[0]) |
                    ((uint32_t)parser->id_bytes[1] << 8U) |
                    ((uint32_t)parser->id_bytes[2] << 16U) |
                    ((uint32_t)parser->id_bytes[3] << 24U);
                parser->state = FP_STATE_READ_LEN;
            }
            return FP_INCOMPLETE;

        case FP_STATE_READ_LEN:
            if (byte > FRAME_MAX_PAYLOAD) {
                parser->stats.length_errors++;
                parser_reset_fsm(parser);
                return FP_ERR_BAD_LENGTH;
            }
            parser->frame.length = byte;
            parser->running_crc = crc16_ccitt_update(parser->running_crc, byte);
            parser->payload_idx = 0U;
            parser->state = (byte == 0U) ? FP_STATE_READ_CRC_LO : FP_STATE_READ_PAYLOAD;
            return FP_INCOMPLETE;

        case FP_STATE_READ_PAYLOAD:
            parser->frame.payload[parser->payload_idx++] = byte;
            parser->running_crc = crc16_ccitt_update(parser->running_crc, byte);
            if (parser->payload_idx >= parser->frame.length) {
                parser->state = FP_STATE_READ_CRC_LO;
            }
            return FP_INCOMPLETE;

        case FP_STATE_READ_CRC_LO:
            parser->rx_crc = (uint16_t)byte;
            parser->state = FP_STATE_READ_CRC_HI;
            return FP_INCOMPLETE;

        case FP_STATE_READ_CRC_HI: {
            parser->rx_crc |= (uint16_t)((uint16_t)byte << 8U);
            const bool crc_valid = (parser->rx_crc == parser->running_crc);

            if (!crc_valid) {
                parser->stats.crc_errors++;
                parser_reset_fsm(parser);
                return FP_ERR_BAD_CRC;
            }

            parser->stats.frames_ok++;
            if (out_frame != NULL) {
                out_frame->frame_id = parser->frame.frame_id;
                out_frame->length = parser->frame.length;
                for (uint8_t i = 0U; i < parser->frame.length; ++i) {
                    out_frame->payload[i] = parser->frame.payload[i];
                }
            }
            parser_reset_fsm(parser);
            return FP_FRAME_READY;
        }

        default:
            parser_reset_fsm(parser);
            return FP_INCOMPLETE;
    }
}

size_t frame_encode(uint32_t frame_id,
                    const uint8_t *payload,
                    uint8_t length,
                    uint8_t *out_wire,
                    size_t out_capacity) {
    if ((out_wire == NULL) || (length > FRAME_MAX_PAYLOAD)) {
        return 0U;
    }
    if ((length > 0U) && (payload == NULL)) {
        return 0U;
    }

    const size_t total_len = (size_t)FRAME_HEADER_LEN + (size_t)length + (size_t)FRAME_CRC_LEN;
    if (out_capacity < total_len) {
        return 0U;
    }

    size_t idx = 0U;
    uint16_t crc = 0xFFFFU;

    out_wire[idx++] = FRAME_SOF0;
    out_wire[idx++] = FRAME_SOF1;

    for (uint8_t b = 0U; b < 4U; ++b) {
        const uint8_t id_byte = (uint8_t)((frame_id >> (8U * b)) & 0xFFU);
        out_wire[idx++] = id_byte;
        crc = crc16_ccitt_update(crc, id_byte);
    }

    out_wire[idx++] = length;
    crc = crc16_ccitt_update(crc, length);

    for (uint8_t i = 0U; i < length; ++i) {
        out_wire[idx++] = payload[i];
        crc = crc16_ccitt_update(crc, payload[i]);
    }

    out_wire[idx++] = (uint8_t)(crc & 0xFFU);
    out_wire[idx++] = (uint8_t)((crc >> 8U) & 0xFFU);

    return idx;
}
