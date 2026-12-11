/**
 * @file fixed_block_pool.h
 * @brief O(1) deterministic fixed-size memory block pool for RTOS firmware.
 *
 * Eliminates heap fragmentation and non-deterministic allocator search times.
 * Caller supplies a static byte buffer aligned to `sizeof(void *)`.
 */

#ifndef EMBEDDED_EDGEAI_FIXED_BLOCK_POOL_H
#define EMBEDDED_EDGEAI_FIXED_BLOCK_POOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FBP_OK = 0,
    FBP_ERR_INVALID_ARG = -1,
    FBP_ERR_OUT_OF_MEMORY = -2
} fbp_status_t;

typedef struct fbp_node {
    struct fbp_node *next;
} fbp_node_t;

typedef struct {
    uint8_t *pool_start;
    uint8_t *pool_end;
    size_t block_size;
    size_t block_count;
    size_t free_count;
    size_t min_free_seen;
    fbp_node_t *free_list;
} fixed_block_pool_t;

/**
 * @brief Initialize a fixed-block pool over caller-owned memory.
 *
 * `block_size` is automatically rounded up to a multiple of `sizeof(void *)`
 * so every returned block is pointer-aligned. `total_bytes` must be at least
 * `aligned_block_size * block_count`.
 */
fbp_status_t fbp_init(fixed_block_pool_t *pool,
                      void *storage,
                      size_t total_bytes,
                      size_t block_size,
                      size_t block_count);

/**
 * @brief Allocate one fixed-size block in O(1) time (NULL if pool exhausted).
 */
void *fbp_alloc(fixed_block_pool_t *pool);

/**
 * @brief Return a previously allocated block to the pool in O(1) time.
 *
 * Validates that `ptr` falls inside `[pool_start, pool_end)` and aligns to a
 * valid block boundary before relinking.
 */
fbp_status_t fbp_free(fixed_block_pool_t *pool, void *ptr);

size_t fbp_free_count(const fixed_block_pool_t *pool);
size_t fbp_min_free_watermark(const fixed_block_pool_t *pool);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_FIXED_BLOCK_POOL_H */
