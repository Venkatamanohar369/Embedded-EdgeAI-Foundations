/**
 * @file ring_buffer.h
 * @brief Deterministic, zero-allocation byte ring buffer for bare-metal C.
 *
 * Uses caller-provided static storage whose capacity must be a power of two
 * (>= 2). Monotonic unsigned `head` and `tail` counters enable full-capacity
 * utilization and O(1) bitmask indexing without division instructions.
 *
 * Concurrency model:
 *   Single-Producer / Single-Consumer (SPSC) safe across one ISR and the
 *   main loop on single-core Cortex-M MCUs when `head` is updated only by the
 *   producer and `tail` is updated only by the consumer.
 */

#ifndef EMBEDDED_EDGEAI_RING_BUFFER_H
#define EMBEDDED_EDGEAI_RING_BUFFER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    RB_OK = 0,
    RB_ERR_INVALID_ARG = -1,
    RB_ERR_FULL = -2,
    RB_ERR_EMPTY = -3
} rb_status_t;

typedef struct {
    uint8_t *buffer;      /**< Caller-owned backing array. */
    size_t capacity;      /**< Total capacity in bytes (power of 2, >= 2). */
    size_t mask;          /**< Precomputed capacity - 1 for O(1) wrap. */
    volatile size_t head; /**< Monotonic write index (owned by producer). */
    volatile size_t tail; /**< Monotonic read index (owned by consumer). */
} ring_buffer_t;

/**
 * @brief Initialize a ring buffer with caller-allocated static memory.
 *
 * @param rb        Pointer to the ring buffer control structure.
 * @param storage   Backing byte array of length `capacity`.
 * @param capacity  Buffer size in bytes; must be a power of 2 and >= 2.
 * @return RB_OK on success, RB_ERR_INVALID_ARG if parameters are invalid.
 */
rb_status_t ring_buffer_init(ring_buffer_t *rb, uint8_t *storage, size_t capacity);

/**
 * @brief Reset read and write indices to empty state (not ISR-concurrent).
 */
rb_status_t ring_buffer_reset(ring_buffer_t *rb);

/**
 * @brief Return total configured capacity in bytes (0 if uninitialized/NULL).
 */
size_t ring_buffer_capacity(const ring_buffer_t *rb);

/**
 * @brief Return number of bytes currently stored in the ring buffer.
 */
size_t ring_buffer_count(const ring_buffer_t *rb);

/**
 * @brief Return number of free bytes available for writing.
 */
size_t ring_buffer_free_space(const ring_buffer_t *rb);

/**
 * @brief Return true if the ring buffer contains zero bytes (or rb is NULL).
 */
bool ring_buffer_is_empty(const ring_buffer_t *rb);

/**
 * @brief Return true if the ring buffer has reached full capacity.
 */
bool ring_buffer_is_full(const ring_buffer_t *rb);

/**
 * @brief Push a single byte into the ring buffer.
 *
 * @return RB_OK on success, RB_ERR_FULL if no space remains,
 *         RB_ERR_INVALID_ARG if rb is uninitialized/NULL.
 */
rb_status_t ring_buffer_push(ring_buffer_t *rb, uint8_t byte);

/**
 * @brief Pop the oldest byte from the ring buffer.
 *
 * @return RB_OK on success, RB_ERR_EMPTY if empty,
 *         RB_ERR_INVALID_ARG if pointers are NULL/uninitialized.
 */
rb_status_t ring_buffer_pop(ring_buffer_t *rb, uint8_t *out_byte);

/**
 * @brief Inspect the oldest byte without advancing the tail index.
 */
rb_status_t ring_buffer_peek(const ring_buffer_t *rb, uint8_t *out_byte);

/**
 * @brief Write up to `len` bytes into the ring buffer without overflowing.
 *
 * @return Number of bytes actually written (0..len).
 */
size_t ring_buffer_write(ring_buffer_t *rb, const uint8_t *data, size_t len);

/**
 * @brief Read up to `len` bytes from the ring buffer.
 *
 * @return Number of bytes actually read (0..len).
 */
size_t ring_buffer_read(ring_buffer_t *rb, uint8_t *out_data, size_t len);

/**
 * @brief Discard up to `len` oldest bytes without copying out.
 *
 * @return Number of bytes discarded (0..len).
 */
size_t ring_buffer_discard(ring_buffer_t *rb, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_RING_BUFFER_H */
