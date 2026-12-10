/**
 * @file reg_utils.h
 * @brief Memory-mapped I/O (MMIO) volatile register access and bitwise helpers.
 *
 * Designed for bare-metal Cortex-M / STM32 firmware and host-based unit tests.
 * All multi-bit operations evaluate cleanly under C11 (-Wall -Wextra -Werror)
 * without undefined signed shifts or unbounded polling loops.
 */

#ifndef EMBEDDED_EDGEAI_REG_UTILS_H
#define EMBEDDED_EDGEAI_REG_UTILS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Volatile Memory-Mapped Register Access Macros                              */
/* -------------------------------------------------------------------------- */

/** Dereference a 32-bit memory-mapped hardware register. */
#define REG32(addr) (*(volatile uint32_t *)(uintptr_t)(addr))

/** Dereference a 16-bit memory-mapped hardware register. */
#define REG16(addr) (*(volatile uint16_t *)(uintptr_t)(addr))

/** Dereference an 8-bit memory-mapped hardware register. */
#define REG8(addr) (*(volatile uint8_t *)(uintptr_t)(addr))

/** Explicit read/write helpers for readability in peripheral drivers. */
#define REG_READ32(addr)       (REG32(addr))
#define REG_WRITE32(addr, val) (REG32(addr) = (uint32_t)(val))

/* -------------------------------------------------------------------------- */
/* Bit and Bitfield Helpers (Unsigned-Safe)                                   */
/* -------------------------------------------------------------------------- */

/** Single-bit mask at bit position n (0..31); evaluates to 0 if n >= 32. */
#define BIT32(n) (((uint32_t)(n) < 32U) ? ((uint32_t)1U << (uint32_t)(n)) : 0U)

/** Contiguous bitmask of `width` bits (1..32) starting at bit 0. */
#define BIT_MASK32(width) \
    (((uint32_t)(width) >= 32U) ? 0xFFFFFFFFU : (((uint32_t)1U << (uint32_t)(width)) - 1U))

/** Bitfield mask of `width` bits shifted to bit position `pos` (0 if pos >= 32). */
#define FIELD_MASK32(pos, width) \
    (((uint32_t)(pos) >= 32U) ? 0U : ((uint32_t)(BIT_MASK32(width) << (uint32_t)(pos))))

/** Encode `val` into a bitfield at `(pos, width)`, masked to prevent overflow. */
#define FIELD_PREP32(pos, width, val) \
    (((uint32_t)(pos) >= 32U) ? 0U : ((((uint32_t)(val)) & BIT_MASK32(width)) << (uint32_t)(pos)))

/** Extract and right-align a bitfield at `(pos, width)` from `reg_val`. */
#define FIELD_GET32(reg_val, pos, width) \
    (((uint32_t)(pos) >= 32U) ? 0U : ((((uint32_t)(reg_val)) >> (uint32_t)(pos)) & BIT_MASK32(width)))

/* -------------------------------------------------------------------------- */
/* Read-Modify-Write Register Helpers                                         */
/* -------------------------------------------------------------------------- */

/** Set all bits specified by `mask` in `reg` (non-atomic read-modify-write). */
#define REG_SET_BITS(reg, mask) \
    do {                        \
        (reg) |= (uint32_t)(mask); \
    } while (0)

/** Clear all bits specified by `mask` in `reg` (non-atomic read-modify-write). */
#define REG_CLR_BITS(reg, mask) \
    do {                        \
        (reg) &= ~((uint32_t)(mask)); \
    } while (0)

/** Atomically-ordered single-assignment clear-then-set on a 32-bit register. */
#define REG_MODIFY(reg, clear_mask, set_mask)                                  \
    do {                                                                       \
        uint32_t tmp_reg__ = (reg);                                            \
        tmp_reg__ &= ~((uint32_t)(clear_mask));                                \
        tmp_reg__ |= ((uint32_t)(set_mask));                                   \
        (reg) = tmp_reg__;                                                     \
    } while (0)

/** Read masked bits from `reg`. */
#define REG_READ_BITS(reg, mask) ((uint32_t)((reg) & (uint32_t)(mask)))

/** Return true if any bit in `mask` is set in `reg`. */
#define REG_TEST_BITS(reg, mask) (((reg) & (uint32_t)(mask)) != 0U)

/** Return true if all bits in `mask` are set in `reg`. */
#define REG_TEST_ALL_BITS(reg, mask) (((reg) & (uint32_t)(mask)) == (uint32_t)(mask))

/** Write a specific bitfield `(pos, width)` inside `reg` preserving other bits. */
#define REG_WRITE_FIELD(reg, pos, width, val) \
    REG_MODIFY((reg), FIELD_MASK32((pos), (width)), FIELD_PREP32((pos), (width), (val)))

/* -------------------------------------------------------------------------- */
/* Bounded Polling & Compiler Barrier Helpers                                 */
/* -------------------------------------------------------------------------- */

#if defined(__GNUC__) || defined(__clang__)
#define COMPILER_BARRIER() __asm__ volatile("" ::: "memory")
#else
#define COMPILER_BARRIER() ((void)0)
#endif

/**
 * @brief Poll a 32-bit register until `(reg & mask) == expected` or timeout.
 *
 * Prevents infinite hangs when hardware clocks, crystals, or external buses
 * fail to assert ready flags.
 *
 * @param reg       Pointer to the volatile hardware register.
 * @param mask      Bitmask of interest.
 * @param expected  Expected masked value (`( *reg & mask ) == expected`).
 * @param max_iters Maximum polling iterations before returning false.
 * @return true if the condition was met within `max_iters`, false on timeout.
 */
static inline bool reg_poll_until(volatile const uint32_t *reg,
                                  uint32_t mask,
                                  uint32_t expected,
                                  uint32_t max_iters) {
    if (reg == NULL) {
        return false;
    }

    for (uint32_t i = 0U; i < max_iters; ++i) {
        if ((*reg & mask) == expected) {
            return true;
        }
    }
    return false;
}

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_REG_UTILS_H */
