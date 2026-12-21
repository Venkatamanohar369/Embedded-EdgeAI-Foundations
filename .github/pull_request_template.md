## Summary

<!-- Describe what this PR changes and why. Link any related issue (`Fixes #123`). -->

## Stage / Area Affected

- [ ] `00_Electronics_And_Troubleshooting`
- [ ] `01_BareMetal_C_STM32`
- [ ] `02_Protocols_UART_SPI_I2C_CAN`
- [ ] `03_RTOS_RealTime`
- [ ] `04_Embedded_Linux_Drivers`
- [ ] `05_EdgeAI_HardwareAI`
- [ ] `06_IoT_IIoT_Pipelines`
- [ ] `07_Robotics_Control`
- [ ] `08_PCB_Design_Fundamentals`
- [ ] Tests / CI / Documentation

## Verification Checklist

- [ ] All C11 unit tests pass locally (`gcc -std=c11 -Wall -Wextra -Wpedantic -Werror` / `make test-c`).
- [ ] All Python unit tests pass locally (`python -B -m unittest discover -s tests -p "test_*.py" -v`).
- [ ] Zero dynamic heap allocation (`malloc`/`free`) introduced in core firmware modules.
- [ ] `const`-correct pointers and fixed-width integer types (`stdint.h`) used for `cppcheck` & MISRA-C hygiene.
- [ ] Documentation (`README.md`, module docs, or `docs/LAB_LOG.md`) updated if behavior or structure changed.
