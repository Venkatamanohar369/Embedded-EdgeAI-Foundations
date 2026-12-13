/**
 * @file fixed_block_pool.c
 * @brief Implementation of O(1) fixed-block RTOS memory pool.
 */

#include "fixed_block_pool.h"

static size_t align_up(size_t value, size_t align) {
    return (value + (align - 1U)) & ~(align - 1U);
}

static bool is_valid_pool(const fixed_block_pool_t *pool) {
    return (pool != NULL) &&
           (pool->pool_start != NULL) &&
           (pool->pool_end > pool->pool_start) &&
           (pool->block_size >= sizeof(fbp_node_t)) &&
           (pool->block_count > 0U);
}

fbp_status_t fbp_init(fixed_block_pool_t *pool,
                      void *storage,
                      size_t total_bytes,
                      size_t block_size,
                      size_t block_count) {
    if ((pool == NULL) || (storage == NULL) || (block_size == 0U) || (block_count == 0U)) {
        return FBP_ERR_INVALID_ARG;
    }

    const size_t align = sizeof(void *);
    if (((uintptr_t)storage % align) != 0U) {
        return FBP_ERR_INVALID_ARG;
    }

    const size_t min_block = (block_size < sizeof(fbp_node_t)) ? sizeof(fbp_node_t) : block_size;
    const size_t stride = align_up(min_block, align);

    if (block_count > (SIZE_MAX / stride)) {
        return FBP_ERR_INVALID_ARG;
    }
    const size_t required_bytes = stride * block_count;
    if (total_bytes < required_bytes) {
        return FBP_ERR_INVALID_ARG;
    }

    uint8_t *base = (uint8_t *)storage;
    pool->pool_start = base;
    pool->pool_end = base + required_bytes;
    pool->block_size = stride;
    pool->block_count = block_count;
    pool->free_count = block_count;
    pool->min_free_seen = block_count;
    pool->free_list = NULL;

    /* Link blocks in reverse so pop order starts at pool_start. */
    for (size_t i = block_count; i > 0U; --i) {
        fbp_node_t *node = (fbp_node_t *)(void *)(base + ((i - 1U) * stride));
        node->next = pool->free_list;
        pool->free_list = node;
    }

    return FBP_OK;
}

void *fbp_alloc(fixed_block_pool_t *pool) {
    if (!is_valid_pool(pool) || (pool->free_list == NULL)) {
        return NULL;
    }

    fbp_node_t *node = pool->free_list;
    pool->free_list = node->next;
    node->next = NULL;

    pool->free_count--;
    if (pool->free_count < pool->min_free_seen) {
        pool->min_free_seen = pool->free_count;
    }

    return (void *)node;
}

fbp_status_t fbp_free(fixed_block_pool_t *pool, void *ptr) {
    if (!is_valid_pool(pool) || (ptr == NULL)) {
        return FBP_ERR_INVALID_ARG;
    }

    const uint8_t *raw = (const uint8_t *)ptr;
    if ((raw < pool->pool_start) || (raw >= pool->pool_end)) {
        return FBP_ERR_INVALID_ARG;
    }

    const size_t offset = (size_t)(raw - pool->pool_start);
    if ((offset % pool->block_size) != 0U) {
        return FBP_ERR_INVALID_ARG;
    }

    if (pool->free_count >= pool->block_count) {
        return FBP_ERR_INVALID_ARG;
    }

    fbp_node_t *node = (fbp_node_t *)ptr;
    node->next = pool->free_list;
    pool->free_list = node;
    pool->free_count++;

    return FBP_OK;
}

size_t fbp_free_count(const fixed_block_pool_t *pool) {
    return is_valid_pool(pool) ? pool->free_count : 0U;
}

size_t fbp_min_free_watermark(const fixed_block_pool_t *pool) {
    return is_valid_pool(pool) ? pool->min_free_seen : 0U;
}
