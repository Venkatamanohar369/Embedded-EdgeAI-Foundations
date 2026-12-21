# Engineering Roadmap & Contributor Ideas

`Embedded-EdgeAI-Foundations` grows incrementally from physics and PCB design up to deterministic firmware, industrial buses, Embedded Linux, Edge AI, and robotics control.

Every milestone below is scoped as a self-contained pull request. New contributors should also read [`CONTRIBUTING.md`](../CONTRIBUTING.md) and [`ARCHITECTURE_AND_STANDARDS.md`](./ARCHITECTURE_AND_STANDARDS.md).

---

## Completed Foundation (Stages 00–08)

- [x] **Stage 00 — Electronics & Troubleshooting:** Component sizing reference and E24 pull-up/divider/RC/LED calculator (`hardware_sizing_calc.py`).
- [x] **Stage 01 — Bare-Metal C / STM32:** Zero-heap linker script, MMIO bitfield utils, SPSC ring buffer, GPIO/UART register HAL, and CRC-32/CRC-16.
- [x] **Stage 02 — Protocols:** UART/CAN SOF+CRC-16 FSM frame parser, I2C 9-clock stuck-SDA recovery, and CAN DBC signal decoder.
- [x] **Stage 03 — RTOS Real-Time:** Static WCET/deadline/stack monitor and $O(1)$ fixed-block slab memory pool.
- [x] **Stage 04 — Embedded Linux Drivers:** Device Tree overlay, GPIO v2 chardev `poll()` monitor, and `miscdevice` kernel module scaffold.
- [x] **Stage 05 — Edge AI & Profiling:** RTSP pre/post-event ROI clipper and p50/p95/p99 inference latency profiler.
- [x] **Stage 06 — IIoT Pipelines:** Strict Draft 2020-12 MQTT telemetry JSON schema, validator, and bounded SQLite WAL outbox.
- [x] **Stage 07 — Robotics Control:** Anti-windup discrete PID controller, wrap-safe quadrature RPM estimator, and HIL step simulator.
- [x] **Stage 08 — PCB Design Fundamentals:** Beginner plain-text primer, IPC-2221/2152 & microstrip impedance calculators, fab rule presets, DRC auditor, starter STM32 BOM, and pre-fab/bring-up checklists.
- [x] **CI & Community Health:** GitHub Actions (C11 strict + ASan/UBSan + `cppcheck` + ARM Cortex-M4 cross-compile + Python), MIT License, Issue/PR templates, Code of Conduct, and Security Policy.

---

## Open Milestones (Help Wanted)

### Good First Issues (Great for First-Time Contributors)
- [ ] **Stage 00:** Add a thermal/power dissipation calculator for linear LDOs vs switching buck regulators in `hardware_sizing_calc.py`.
- [ ] **Stage 02:** Add sample `.dbc` fixtures and Motorola big-endian edge-case tests to `tests/test_python_modules.py`.
- [ ] **Stage 08:** Add a Gerber layer-checklist table and KiCad 8/9 keyboard-shortcut cheat sheet under `08_PCB_Design_Fundamentals/`.
- [ ] **Docs:** Add ASCII timing diagrams for SPI Modes 0–3 and I2C `START`/`STOP`/`ACK` in `02_Protocols_UART_SPI_I2C_CAN/`.

### Intermediate Firmware & Tooling
- [ ] **Stage 01:** Add a deterministic software debounce timer state machine (zero `malloc`) with host unit tests.
- [ ] **Stage 02:** Add a Modbus RTU frame encoder/CRC-16 validator or SPI DMA transaction state machine.
- [ ] **Stage 03:** Add a FreeRTOS static-allocation integration example demonstrating `rtos_task_monitor` and `fixed_block_pool` together.
- [ ] **Stage 07:** Add a trapezoidal motion-profile generator (position/velocity/acceleration limits) in C11 with step tests.
- [ ] **Stage 08:** Add a KiCad `.kicad_pcb` / `.kicad_pro` starter template matching `starter_stm32_breakout_bom.csv`.

### Advanced Hardware-in-the-Loop & Edge AI
- [ ] **Stage 04:** Add a QEMU ARM smoke-test workflow compiling the Linux GPIO userspace monitor and verifying Device Tree syntax (`dtc`).
- [ ] **Stage 05:** Add an ONNX Runtime CPU benchmark script feeding synthetic tensors into `model_latency_profiler.py`.
- [ ] **Stage 06:** Add an optional local Mosquitto integration test verifying end-to-end replay from `sqlite_store_forward.py`.
- [ ] **Labs & Waveforms:** Record real bench DMM/oscilloscope traces and Wokwi `.vcd` captures for Labs #01–#06 in [`LAB_LOG.md`](./LAB_LOG.md).

---

## Suggesting a Milestone

Have a practical embedded, Linux, Edge AI, or PCB topic you want to build and document?
Open a [New Module / Lab Proposal](https://github.com/Venkatamanohar369/Embedded-EdgeAI-Foundations/issues/new?template=new_module_proposal.yml).
