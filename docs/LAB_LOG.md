# Engineering Lab Log & Wokwi Simulation Guide

Central logbook for hardware bench builds, Wokwi firmware simulations, logic analyzer waveform captures, troubleshooting postmortems, and YouTube demo walkthroughs.

---

## 1. Wokwi Simulation Workflow (Virtual Bench Before Physical Silicon)

Use [Wokwi](https://wokwi.com/) (web or VS Code Wokwi extension) to validate bare-metal C logic, peripheral state machines, and protocol timing before soldering or powering physical hardware:

1. **Project Structure (`wokwi.toml` + `diagram.json`):**
   - Point `wokwi.toml` (`firmware` and `elf` keys) to the compiled `.elf` / `.hex` binary built with `-Wall -Wextra -Werror -g`.
   - Maintain explicit net colors and resistor values inside `diagram.json` (e.g., $330\,\Omega$ LED current limiters, $4.7\,\text{k}\Omega$ I2C pull-ups, common `GND` rails) so the simulated schematic mirrors the physical breadboard.
2. **Virtual Logic Analyzer & `.vcd` Waveform Export:**
   - Attach Wokwi's `wokwi-logic-analyzer` part (`D0`–`D7` + `GND`) to UART `TX`/`RX`, SPI `SCK`/`MOSI`/`MISO`/`CS`, or I2C `SDA`/`SCL`.
   - Stop the simulation to export the `.vcd` (Value Change Dump) capture, then inspect bit timing and protocol decoding in **PulseView (sigrok)** or **GTKWave**.
3. **Simulation-to-Bench Handoff Rules:**
   - Wokwi idealizes power rails, trace capacitance, and switch bounce unless explicitly modeled. Before migrating a verified firmware build to physical hardware, execute the **Cold Resistance**, **Current-Limited Power-Up**, and **DMM/Scope** checks documented in [`../00_Electronics_And_Troubleshooting/COMPONENTS_AND_DEBUGGING.md`](../00_Electronics_And_Troubleshooting/COMPONENTS_AND_DEBUGGING.md).

---

## 2. Standard Lab Entry Checklist

Before marking a lab entry complete, record:
- **Exact BOM / Circuit Parameters:** Rail voltages, resistor/capacitor values, pull-up sizing, and MCU clock frequency.
- **Faults & Root Causes:** Any wiring mistakes, baud mismatch, clock drift, or bus lockup observed and how it was isolated.
- **Measurement Evidence:** DMM readings, oscilloscope $t_r$ / $V_{\text{pp}}$ ripple, or decoded logic analyzer capture.

---

## 3. Daily Component Build, Troubleshooting & Demo Log

| Date (YYYY-MM-DD) | Lab # | Stage | Build / Experiment | Hardware / Simulator | Troubleshooting & Key Observations | Waveform / Capture | YouTube Demo |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| 2026-12-09 | #00 | Foundation | Repository architecture, MMIO utils, SPSC ring buffer, UART/CAN FSM, RTSP clipper, MQTT schema, PID loop | Host GCC (`-std=c11 -Werror`) + Python 3 | Verified zero-malloc C11 modules compile with zero warnings and Python/JSON schemas validate cleanly | N/A (Host build baseline) | *Baseline setup* |
| 2026-12-10 | #00b | Foundation + Tests | Added RTOS task monitor, Linux GPIO v2/DT overlay, telemetry validator, `Makefile`, and C/Python unit tests | Host GCC 11+ & Python `unittest` | Fixed PID `ki=0` integrator clamping jump, extracted `.h` headers, hardened RTSP reconnect & flush; 5/5 C suites and 6/6 Python tests pass | N/A (Automated host CI baseline) | *Test suite verified* |
| 2026-12-11 | #00c | Full-Stack Expansion | Added GitHub Actions CI (ASan/UBSan + Cortex-M4), sizing calc, STM32 linker/HAL/CRC, I2C recovery, CAN DBC decoder, RTOS slab pool, Linux kmod, Edge AI profiler, SQLite WAL outbox, quad encoder, HIL step sim, Wokwi starter | Host GCC + Python `unittest` | Verified all 10/10 C suites and all Python unit tests pass cleanly with zero warnings | N/A (Host + CI baseline) | *CI & tests verified* |
| 2026-12-13 | #00d | 08 – PCB Design | Added `08_PCB_Design_Fundamentals/` (`pcb_fundamentals_beginners.txt`, `README.md`, `pcb_design_calc.py`, `pcb_drc_audit.py`, `fab_design_rules.json`, starter BOM/spec, pre-fab & soldering checklists) + unit tests | Python `unittest` (`18/18`) + Host GCC (`10/10`) | Verified IPC-2221/2152 trace, via, clearance, microstrip impedance, and fab DRC audit pass cleanly | N/A (Automated unit tests) | *Stage 08 verified* |
| — | #01 | 00 – Electronics | 3.3V LDO bring-up, voltage divider ADC scaling & I2C pull-up rise-time test | Bench PSU + DMM + Scope | *Planned: measure $t_r$ at $R_{pu} = 10\,\text{k}\Omega$ vs $4.7\,\text{k}\Omega$ vs $2.2\,\text{k}\Omega$* | *Pending scope trace* | *Pending* |
| — | #02 | 01 – Bare-Metal | STM32/ESP32 UART TX/RX backed by `ring_buffer.c` ISR FIFO | Wokwi Simulator + Logic Analyzer | *Planned: stress-test burst RX bytes against main-loop drain* | *Pending `.vcd` capture* | *Pending* |
| — | #03 | 02 – Protocols | `frame_parser.c` live byte-stream decode with injected CRC & framing faults | Wokwi / STM32 Nucleo + Saleae | *Planned: confirm `0xAA 0xAA 0x55` resync and `crc_errors` counter* | *Pending protocol decode* | *Pending* |
| — | #04 | 05 – Edge AI | `rtsp_edge_pipeline.py` local camera ROI crop + pre/post event MP4 clip | Edge Linux Host + RTSP Camera | *Planned: benchmark clip write latency and cooldown alert log* | *Pending frame timing log* | *Pending* |
| — | #05 | 07 – Robotics | `pid_controller.c` closed-loop DC motor RPM step response | MCU + Quadrature Encoder + H-Bridge | *Planned: compare overshoot with and without anti-windup* | *Pending step plot* | *Pending* |
| — | #06 | 08 – PCB Design | STM32F401 2-layer breakout bare-board check, staged LDO/MCU soldering & SWD bring-up | Bench PSU + DMM + ST-Link | *Planned: cold resistance check, $50\,\text{mA}$ current-limited power-up, SWD IDCODE verification* | *Pending DMM & scope trace* | *Pending* |
