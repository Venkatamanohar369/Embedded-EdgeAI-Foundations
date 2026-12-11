# Architecture, Firmware Discipline & Real-Time SLA Standards

This document defines the engineering invariants enforced across every layer of `Embedded-EdgeAI-Foundations`.

---

## 1. Memory & Determinism Policy (Bare-Metal & RTOS)

- **Zero Heap Allocation (`_Min_Heap_Size = 0`):** Dynamic allocation (`malloc`, `calloc`, `realloc`, `free`) is prohibited in firmware modules (`01_BareMetal_C_STM32/`, `02_Protocols_UART_SPI_I2C_CAN/`, `03_RTOS_RealTime/`, `07_Robotics_Control/`).
- **Caller-Owned Static Buffers:** Containers (`ring_buffer_t`, `rtos_monitor_t`, `fixed_block_pool_t`) operate strictly on caller-supplied static RAM with explicit capacity bounds.
- **O(1) Critical Sections:** ISR-shared producers/consumers use lock-free SPSC monotonic indices (`ring_buffer.c`) or $O(1)$ free-list slabs (`fixed_block_pool.c`).

---

## 2. MISRA-C:2012-Conscious Coding Subset

Every C module compiles cleanly under `-std=c11 -Wall -Wextra -Wpedantic -Werror` and is checked with `cppcheck` and ASan/UBSan in CI:

1. **Fixed-Width Integer Types:** Use `uint8_t`, `uint16_t`, `uint32_t`, `int32_t`, `int64_t` for wire formats and MMIO registers.
2. **Shift & Overflow Safety:** Unsigned masks and bitfield helpers (`reg_utils.h`) guard against shifts $\ge 32$ bits.
3. **Bounded Hardware Polling:** Peripheral ready waits (`reg_poll_until`) require explicit `max_iters` timeouts so crystal or bus failures degrade safely rather than deadlocking.
4. **Input & Pointer Validation:** Public API functions validate pointers, power-of-two invariants, finite floats (`isfinite()`), and buffer lengths before dereferencing.

---

## 3. Edge AI & IIoT Reliability Targets

| Subsystem | Design Invariant | Verification Metric |
| :--- | :--- | :--- |
| **UART / CAN Framing** | Bounded `FRAME_MAX_PAYLOAD = 64` bytes + CRC-16-CCITT | Automatic `0xAA 0xAA 0x55` resync & `idle_resets` counter |
| **I2C Bus Recovery** | 9-clock `SCL` pulse + `STOP` sequence on stuck-`SDA` | `i2c_recover_bus()` returns deterministic status |
| **Edge AI Inference** | Bounded pre-event deque + cooldown-gated local alerts | Tail latency (`p95`, `p99`, `deadline_miss_rate_pct`) |
| **IIoT Telemetry** | Strict Draft 2020-12 JSON Schema + SQLite WAL outbox | Bounded `max_rows` disk eviction protects edge flash |
| **Robotics Control** | Derivative-on-measurement + conditional anti-windup | Zero `ki == 0` integrator jump; wrap-safe encoder counts |
