/**
 * @file crc32_hw_sw.c
 * @brief Implementation of deterministic CRC-32 (IEEE 802.3) and CRC-16-CCITT.
 */

#include "crc32_hw_sw.h"

#define CRC32_IEEE_REFLECTED_POLY 0xEDB88320U
#define CRC16_CCITT_POLY          0x1021U

uint32_t crc32_ieee_update(uint32_t crc_prev, const uint8_t *data, size_t len) {
    if ((data == NULL) || (len == 0U)) {
        return crc_prev;
    }

    uint32_t crc = crc_prev;
    for (size_t i = 0U; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (uint8_t bit = 0U; bit < 8U; ++bit) {
            const uint32_t mask = 0U - (crc & 1U);
            crc = (crc >> 1U) ^ (CRC32_IEEE_REFLECTED_POLY & mask);
        }
    }
    return crc;
}

uint32_t crc32_ieee_compute(const uint8_t *data, size_t len) {
    const uint32_t raw = crc32_ieee_update(0xFFFFFFFFU, data, len);
    return ~raw;
}

uint16_t crc16_ccitt_compute(const uint8_t *data, size_t len) {
    uint16_t crc = 0xFFFFU;
    if ((data == NULL) || (len == 0U)) {
        return crc;
    }

    for (size_t i = 0U; i < len; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8U);
        for (uint8_t bit = 0U; bit < 8U; ++bit) {
            if ((crc & 0x8000U) != 0U) {
                crc = (uint16_t)((crc << 1U) ^ CRC16_CCITT_POLY);
            } else {
                crc = (uint16_t)(crc << 1U);
            }
        }
    }
    return crc;
}
