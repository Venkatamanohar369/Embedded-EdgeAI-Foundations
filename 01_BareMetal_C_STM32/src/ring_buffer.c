/**
 * @file ring_buffer.c
 * @brief Implementation of deterministic, zero-allocation byte ring buffer.
 */

#include "ring_buffer.h"

#if defined(__GNUC__) || defined(__clang__)
#define RB_COMPILER_BARRIER() __asm__ volatile("" ::: "memory")
#else
#define RB_COMPILER_BARRIER() ((void)0)
#endif

static bool is_power_of_two(size_t value) {
    return (value >= 2U) && ((value & (value - 1U)) == 0U);
}

static bool is_valid_rb(const ring_buffer_t *rb) {
    return (rb != NULL) && (rb->buffer != NULL) && is_power_of_two(rb->capacity);
}

rb_status_t ring_buffer_init(ring_buffer_t *rb, uint8_t *storage, size_t capacity) {
    if ((rb == NULL) || (storage == NULL) || !is_power_of_two(capacity)) {
        return RB_ERR_INVALID_ARG;
    }

    rb->buffer = storage;
    rb->capacity = capacity;
    rb->mask = capacity - 1U;
    rb->head = 0U;
    rb->tail = 0U;
    RB_COMPILER_BARRIER();

    return RB_OK;
}

rb_status_t ring_buffer_reset(ring_buffer_t *rb) {
    if (!is_valid_rb(rb)) {
        return RB_ERR_INVALID_ARG;
    }

    rb->head = 0U;
    rb->tail = 0U;
    RB_COMPILER_BARRIER();

    return RB_OK;
}

size_t ring_buffer_capacity(const ring_buffer_t *rb) {
    if (!is_valid_rb(rb)) {
        return 0U;
    }
    return rb->capacity;
}

size_t ring_buffer_count(const ring_buffer_t *rb) {
    if (!is_valid_rb(rb)) {
        return 0U;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    return head - tail;
}

size_t ring_buffer_free_space(const ring_buffer_t *rb) {
    if (!is_valid_rb(rb)) {
        return 0U;
    }

    const size_t used = ring_buffer_count(rb);
    return (used <= rb->capacity) ? (rb->capacity - used) : 0U;
}

bool ring_buffer_is_empty(const ring_buffer_t *rb) {
    if (!is_valid_rb(rb)) {
        return true;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    return head == tail;
}

bool ring_buffer_is_full(const ring_buffer_t *rb) {
    if (!is_valid_rb(rb)) {
        return false;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    return (head - tail) >= rb->capacity;
}

rb_status_t ring_buffer_push(ring_buffer_t *rb, uint8_t byte) {
    if (!is_valid_rb(rb)) {
        return RB_ERR_INVALID_ARG;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    if ((head - tail) >= rb->capacity) {
        return RB_ERR_FULL;
    }

    rb->buffer[head & rb->mask] = byte;
    /* Ensure payload write completes before publishing the updated head index. */
    RB_COMPILER_BARRIER();
    rb->head = head + 1U;

    return RB_OK;
}

rb_status_t ring_buffer_pop(ring_buffer_t *rb, uint8_t *out_byte) {
    if (!is_valid_rb(rb) || (out_byte == NULL)) {
        return RB_ERR_INVALID_ARG;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    if (head == tail) {
        return RB_ERR_EMPTY;
    }

    *out_byte = rb->buffer[tail & rb->mask];
    /* Ensure byte read completes before freeing the slot via tail advance. */
    RB_COMPILER_BARRIER();
    rb->tail = tail + 1U;

    return RB_OK;
}

rb_status_t ring_buffer_peek(const ring_buffer_t *rb, uint8_t *out_byte) {
    if (!is_valid_rb(rb) || (out_byte == NULL)) {
        return RB_ERR_INVALID_ARG;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    if (head == tail) {
        return RB_ERR_EMPTY;
    }

    *out_byte = rb->buffer[tail & rb->mask];
    return RB_OK;
}

size_t ring_buffer_write(ring_buffer_t *rb, const uint8_t *data, size_t len) {
    if (!is_valid_rb(rb) || (data == NULL) || (len == 0U)) {
        return 0U;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    const size_t used = head - tail;
    if (used >= rb->capacity) {
        return 0U;
    }

    const size_t available = rb->capacity - used;
    const size_t to_write = (len < available) ? len : available;

    for (size_t i = 0U; i < to_write; ++i) {
        rb->buffer[(head + i) & rb->mask] = data[i];
    }

    RB_COMPILER_BARRIER();
    rb->head = head + to_write;

    return to_write;
}

size_t ring_buffer_read(ring_buffer_t *rb, uint8_t *out_data, size_t len) {
    if (!is_valid_rb(rb) || (out_data == NULL) || (len == 0U)) {
        return 0U;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    const size_t available = head - tail;
    const size_t to_read = (len < available) ? len : available;

    for (size_t i = 0U; i < to_read; ++i) {
        out_data[i] = rb->buffer[(tail + i) & rb->mask];
    }

    RB_COMPILER_BARRIER();
    rb->tail = tail + to_read;

    return to_read;
}

size_t ring_buffer_discard(ring_buffer_t *rb, size_t len) {
    if (!is_valid_rb(rb) || (len == 0U)) {
        return 0U;
    }

    const size_t head = rb->head;
    const size_t tail = rb->tail;
    const size_t available = head - tail;
    const size_t to_drop = (len < available) ? len : available;

    RB_COMPILER_BARRIER();
    rb->tail = tail + to_drop;

    return to_drop;
}
