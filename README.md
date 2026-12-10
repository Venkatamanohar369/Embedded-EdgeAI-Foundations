# Embedded-EdgeAI-Foundations

A structured, bare-metal-to-Edge-AI engineering repository documenting hardware fundamentals, deterministic firmware, industrial communication buses, real-time operating systems, Embedded Linux drivers, local Edge AI inference pipelines, IIoT telemetry, and closed-loop robotics control.

---

## Engineering Philosophy

Every layer in this repository builds directly on the physical and timing guarantees of the layer beneath it:

1. **Physics & Bench Integrity First:** Validate supply rails, ground return paths, impedance, and signal integrity before attributing anomalies to firmware.
2. **Deterministic Firmware:** Zero dynamic memory allocation (`malloc`/`free` prohibited in core embedded modules), bounded execution time, explicit fixed-width types (`stdint.h`), and ISR-safe data structures.
3. **Protocol & Timing Verification:** Inspect bit-level bus transactions (UART, SPI, I2C, CAN) with a logic analyzer and oscilloscope rather than relying solely on software printouts.
4. **Edge-First Autonomy:** Execute perception, filtering, and control loops locally on edge silicon with deterministic fallback behavior when network links degrade.

---

## Full-Stack Hardware-to-Edge-AI Roadmap

| Stage | Directory | Core Focus & Engineering Milestones | Verification Method |
| :--- | :--- | :--- | :--- |
| **00** | [`00_Electronics_And_Troubleshooting/`](./00_Electronics_And_Troubleshooting/) | Passive/active components (R, L, C, diodes, BJTs, MOSFETs), pull-up/pull-down sizing, RC/LC filtering, voltage dividers, power-rail bring-up, DMM & logic analyzer diagnostics | Bench DMM measurements, oscilloscope ripple/rise-time captures |
| **01** | [`01_BareMetal_C_STM32/`](./01_BareMetal_C_STM32/) | Memory-mapped I/O (`volatile`), CMSIS/register-level peripheral bring-up (RCC, GPIO, SysTick, DMA, Timers), lock-free SPSC ring buffers, linker scripts & startup code | Wokwi / STM32 Nucleo bring-up, `gcc -Wall -Wextra -Werror` host unit tests |
| **02** | [`02_Protocols_UART_SPI_I2C_CAN/`](./02_Protocols_UART_SPI_I2C_CAN/) | Deterministic FSM frame parsers, CRC-16/CCITT integrity, SPI DMA transfers, I2C clock stretching & bus recovery, CAN 2.0B / CAN-FD arbitration | Saleae/PulseView logic analyzer protocol decoding |
| **03** | [`03_RTOS_RealTime/`](./03_RTOS_RealTime/) | FreeRTOS / Zephyr task scheduling, priority inversion & mutexes, task notifications, static task/queue allocation, WCET & stack high-water mark profiling | Logic analyzer GPIO task-trace & FreeRTOS trace hooks |
| **04** | [`04_Embedded_Linux_Drivers/`](./04_Embedded_Linux_Drivers/) | Device Tree overlays (`.dts`), character device drivers, `ioctl`, platform/I2C/SPI kernel modules, userspace `epoll` & `mmap` GPIO/DMA interfaces | QEMU ARM / Raspberry Pi / BeagleBone kernel `dmesg` & `ftrace` |
| **05** | [`05_EdgeAI_HardwareAI/`](./05_EdgeAI_HardwareAI/) | Hardware-accelerated inference (ONNX Runtime / TensorRT / NPU), RTSP stream ingestion, ring-buffered pre/post-event video clipping, local edge alert triggers | Frame latency profiling, RTSP reconnect stress tests |
| **06** | [`06_IoT_IIoT_Pipelines/`](./06_IoT_IIoT_Pipelines/) | Structured MQTT/Sparkplug-style JSON telemetry schemas, QoS 1/2 store-and-forward buffering, TLS mutual auth, time-series ingestion | Local Mosquitto broker validation & schema verification |
| **07** | [`07_Robotics_Control/`](./07_Robotics_Control/) | Discrete-time PID controllers with anti-windup and derivative filtering, quadrature encoder velocity estimation, motor driver PWM dead-time & kinematics | Step-response plots & hardware-in-the-loop (HIL) bench runs |

---

## Repository Structure

```text
Embedded-EdgeAI-Foundations/
├── 00_Electronics_And_Troubleshooting/   # Component physics, sizing math, and bench debug checklists
├── 01_BareMetal_C_STM32/
│   ├── inc/                              # Register helpers, deterministic ring buffer API
│   └── src/                              # Bare-metal C implementations (zero heap allocation)
├── 02_Protocols_UART_SPI_I2C_CAN/        # Deterministic protocol state machines and bus drivers
├── 03_RTOS_RealTime/                     # Static RTOS tasks, IPC, and timing analysis
├── 04_Embedded_Linux_Drivers/            # Out-of-tree Linux kernel modules and Device Tree sources
├── 05_EdgeAI_HardwareAI/                 # RTSP capture, event clipping, and local inference scaffolds
├── 06_IoT_IIoT_Pipelines/                # Telemetry JSON schemas and edge-to-broker pipelines
├── 07_Robotics_Control/                  # Discrete control loops, filters, and actuator drivers
├── tests/                                # Host C11 and Python unit test suites
├── Makefile                              # Cross-module build and host test entrypoint
└── docs/                                 # Simulation workflows, lab logs, and reference notes
```

---

## Key Modules Implemented

- **Electronics & Bench Diagnostics:** [`00_Electronics_And_Troubleshooting/COMPONENTS_AND_DEBUGGING.md`](./00_Electronics_And_Troubleshooting/COMPONENTS_AND_DEBUGGING.md) — Component selection formulas, I2C pull-up sizing, MOSFET gate-drive checks, power-rail sequencing, and logic analyzer checklists.
- **Bare-Metal Register Utilities:** [`01_BareMetal_C_STM32/inc/reg_utils.h`](./01_BareMetal_C_STM32/inc/reg_utils.h) — Type-safe `volatile` MMIO access macros and atomic-friendly bitfield manipulation helpers.
- **Deterministic Ring Buffer:** [`01_BareMetal_C_STM32/inc/ring_buffer.h`](./01_BareMetal_C_STM32/inc/ring_buffer.h) & [`01_BareMetal_C_STM32/src/ring_buffer.c`](./01_BareMetal_C_STM32/src/ring_buffer.c) — Power-of-two caller-allocated FIFO with single-producer/single-consumer ISR safety.
- **Protocol Frame Parser:** [`02_Protocols_UART_SPI_I2C_CAN/frame_parser.h`](./02_Protocols_UART_SPI_I2C_CAN/frame_parser.h) & [`frame_parser.c`](./02_Protocols_UART_SPI_I2C_CAN/frame_parser.c) — Finite-state machine decoder with SOF synchronization, idle-line reset, length bounds checking, and CRC-16-CCITT verification.
- **RTOS Task Monitor:** [`03_RTOS_RealTime/rtos_task_monitor.h`](./03_RTOS_RealTime/rtos_task_monitor.h) & [`rtos_task_monitor.c`](./03_RTOS_RealTime/rtos_task_monitor.c) — Static WCET/BCET, deadline-miss, RMA CPU utilization, and stack headroom tracker.
- **Embedded Linux Drivers:** [`04_Embedded_Linux_Drivers/edge_sensor_overlay.dts`](./04_Embedded_Linux_Drivers/edge_sensor_overlay.dts) & [`linux_gpio_events.c`](./04_Embedded_Linux_Drivers/linux_gpio_events.c) — Device Tree overlay for SPI/IRQ binding and modern Linux GPIO v2 chardev `poll()` monitor.
- **Edge AI RTSP Pipeline:** [`05_EdgeAI_HardwareAI/rtsp_edge_pipeline.py`](./05_EdgeAI_HardwareAI/rtsp_edge_pipeline.py) — Resilient RTSP ingestion, ROI cropping, rolling pre-event frame buffer, timestamped MP4 clipping, and local alert dispatch.
- **IIoT & Robotics Foundations:** [`06_IoT_IIoT_Pipelines/telemetry_schema.json`](./06_IoT_IIoT_Pipelines/telemetry_schema.json) + [`telemetry_validator.py`](./06_IoT_IIoT_Pipelines/telemetry_validator.py), and [`07_Robotics_Control/pid_controller.h`](./07_Robotics_Control/pid_controller.h) + [`pid_controller.c`](./07_Robotics_Control/pid_controller.c) (discrete PID with derivative-on-measurement, conditional-integration anti-windup, and low-pass derivative filter).
- **Simulation & Lab Log:** [`docs/LAB_LOG.md`](./docs/LAB_LOG.md) — Wokwi simulation workflow and structured build/troubleshooting log.

---

## Host Verification & Build

Run all C11 (`-std=c11 -Wall -Wextra -Wpedantic -Werror`) and Python unit tests locally:

```bash
make test
```

Or run directly without `make`:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 \
  -I01_BareMetal_C_STM32/inc -I02_Protocols_UART_SPI_I2C_CAN -I03_RTOS_RealTime -I07_Robotics_Control \
  01_BareMetal_C_STM32/src/ring_buffer.c 02_Protocols_UART_SPI_I2C_CAN/frame_parser.c \
  03_RTOS_RealTime/rtos_task_monitor.c 07_Robotics_Control/pid_controller.c tests/test_embedded_c.c \
  -lm -o build/test_embedded_c && ./build/test_embedded_c

python -B -m unittest discover -s tests -p "test_*.py" -v
```

---

## YouTube Demo Videos & Waveform Captures

Each hardware bring-up, protocol decode, and control loop test is documented with reproducible code, logic analyzer/oscilloscope traces, and video walkthroughs. Detailed daily notes live in [`docs/LAB_LOG.md`](./docs/LAB_LOG.md).

| Module / Build | Hardware / Simulator | Signal / Waveform Captured | Key Finding / Verification | YouTube Demo |
| :--- | :--- | :--- | :--- | :--- |
| Power Rail & Pull-Up Bring-Up | Bench PSU + Breadboard / DMM | 3.3V LDO step load & I2C SDA rise time ($t_r$) | Verified $R_{pu} = 4.7\,\text{k}\Omega$ meets $t_r < 300\,\text{ns}$ Fast-Mode spec | *Pending Lab #01* |
| Bare-Metal GPIO & Ring Buffer | STM32 / Wokwi Simulator | UART TX byte stream at 115200 baud | Zero dropped bytes under burst ISR-to-main-loop load | *Pending Lab #02* |
| UART/CAN FSM Frame Parser | Logic Analyzer (24 MHz) | SOF + Payload + CRC-16 frame boundary timing | Deterministic resync after injected framing/CRC corruption | *Pending Lab #03* |
| RTSP Edge AI Event Clipper | Edge Linux Host + IP Camera | Pre/post-trigger clip latency & frame interval | Bounded ring buffer memory with local alert trigger | *Pending Lab #04* |
| Discrete PID Motor Control | MCU + Encoder + H-Bridge | Step response overshoot & PWM duty cycle | Anti-windup clamping eliminated integral saturation lag | *Pending Lab #05* |

---

## Coding & Verification Standards

- **C Standard:** C11 (`-std=c11 -Wall -Wextra -Wpedantic -Werror`), explicit integer widths (`uint8_t`, `uint16_t`, `uint32_t`), `const`-correct pointers, and zero heap usage in firmware modules.
- **Python Standard:** Python 3.10+ with `typing` annotations, `dataclasses`, `pathlib`, and structured `logging`.
- **Documentation:** Every module includes hardware assumptions, failure modes, and reproducible verification steps.
