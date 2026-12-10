CC ?= gcc
PYTHON ?= python
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -O2
INCLUDES := \
	-I01_BareMetal_C_STM32/inc \
	-I02_Protocols_UART_SPI_I2C_CAN \
	-I03_RTOS_RealTime \
	-I07_Robotics_Control

C_SOURCES := \
	01_BareMetal_C_STM32/src/ring_buffer.c \
	02_Protocols_UART_SPI_I2C_CAN/frame_parser.c \
	03_RTOS_RealTime/rtos_task_monitor.c \
	07_Robotics_Control/pid_controller.c \
	tests/test_embedded_c.c

BUILD_DIR := build
TEST_BIN := $(BUILD_DIR)/test_embedded_c

.PHONY: all test test-c test-py clean

all: test

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TEST_BIN): $(C_SOURCES) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $(C_SOURCES) -lm -o $@

test-c: $(TEST_BIN)
	./$(TEST_BIN)

test-py:
	$(PYTHON) -B -m unittest discover -s tests -p "test_*.py" -v

test: test-c test-py

clean:
	rm -rf $(BUILD_DIR)
