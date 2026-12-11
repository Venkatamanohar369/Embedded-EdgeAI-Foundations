/**
 * @file crc32_hw_sw.h
 * @brief Deterministic CRC-32 (IEEE 802.3) and CRC-16-CCITT integrity utilities.
 *
 * Uses zero lookup tables (small flash footprint for Cortex-M0/M4 bootloaders)
 * and supports incremental streaming updates across flash pages or DMA blocks.
 */

#ifndef EMBEDDED_EDGEAI_CRC32_HW_SW_H
#define EMBEDDED_EDGEAI_CRC32_HW_SW_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Update an IEEE 802.3 CRC-32 accumulator (reflected poly 0xEDB88320).
 *
 * Pass `crc_prev = 0xFFFFFFFFU` for the first chunk and finalize with `~crc`.
 */
uint32_t crc32_ieee_update(uint32_t crc_prev, const uint8_t *data, size_t len);

/**
 * @brief Compute complete IEEE 802.3 CRC-32 over a contiguous buffer.
 */
uint32_t crc32_ieee_compute(const uint8_t *data, size_t len);

/**
 * @brief Compute complete CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF).
 */
uint16_t crc16_ccitt_compute(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_CRC32_HW_SW_H */
