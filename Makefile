CC ?= gcc
PYTHON ?= python
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -O2
SAN_FLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
INCLUDES := \
	-I01_BareMetal_C_STM32/inc \
	-I02_Protocols_UART_SPI_I2C_CAN \
	-I03_RTOS_RealTime \
	-I07_Robotics_Control

C_SOURCES := \
	01_BareMetal_C_STM32/src/ring_buffer.c \
	01_BareMetal_C_STM32/src/hal_gpio_uart.c \
	01_BareMetal_C_STM32/src/crc32_hw_sw.c \
	02_Protocols_UART_SPI_I2C_CAN/frame_parser.c \
	02_Protocols_UART_SPI_I2C_CAN/i2c_bus_recovery.c \
	03_RTOS_RealTime/rtos_task_monitor.c \
	03_RTOS_RealTime/fixed_block_pool.c \
	07_Robotics_Control/pid_controller.c \
	07_Robotics_Control/quad_encoder_estimator.c \
	tests/test_embedded_c.c

BUILD_DIR := build
TEST_BIN := $(BUILD_DIR)/test_embedded_c
SAN_BIN := $(BUILD_DIR)/test_embedded_c_san

.PHONY: all test test-c test-sanitizers test-py clean

all: test

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TEST_BIN): $(C_SOURCES) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $(C_SOURCES) -lm -o $@

$(SAN_BIN): $(C_SOURCES) | $(BUILD_DIR)
	$(CC) $(SAN_FLAGS) $(INCLUDES) $(C_SOURCES) -lm -o $@

test-c: $(TEST_BIN)
	./$(TEST_BIN)

test-sanitizers: $(SAN_BIN)
	./$(SAN_BIN)

test-py:
	$(PYTHON) -B -m unittest discover -s tests -p "test_*.py" -v

test: test-c test-py

clean:
	rm -rf $(BUILD_DIR)
