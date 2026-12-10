# Cross-compile-ready Makefile for Embedded Linux userspace & Device Tree scaffolds
CROSS_COMPILE ?=
CC := $(CROSS_COMPILE)gcc
DTC ?= dtc

CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

.PHONY: all clean dtbo

all: linux_gpio_events

linux_gpio_events: linux_gpio_events.c
	$(CC) $(CFLAGS) $< -o $@

dtbo: edge_sensor_overlay.dtbo

edge_sensor_overlay.dtbo: edge_sensor_overlay.dts
	$(DTC) -@ -I dts -O dtb -o $@ $<

clean:
	rm -f linux_gpio_events edge_sensor_overlay.dtbo
