# Cross-compile-ready Makefile for Embedded Linux userspace, kmod & Device Tree scaffolds
CROSS_COMPILE ?=
CC := $(CROSS_COMPILE)gcc
DTC ?= dtc
KDIR ?= /lib/modules/$(shell uname -r)/build

obj-m += edge_kthread_chardev.o

CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

.PHONY: all clean dtbo kmod kmod-clean

all: linux_gpio_events

linux_gpio_events: linux_gpio_events.c
	$(CC) $(CFLAGS) $< -o $@

dtbo: edge_sensor_overlay.dtbo

edge_sensor_overlay.dtbo: edge_sensor_overlay.dts
	$(DTC) -@ -I dts -O dtb -o $@ $<

kmod:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

kmod-clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

clean:
	rm -f linux_gpio_events edge_sensor_overlay.dtbo
