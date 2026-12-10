/**
 * @file linux_gpio_events.c
 * @brief Modern Linux GPIO v2 chardev (/dev/gpiochipN) edge-event monitor.
 *
 * Uses the Linux kernel GPIO v2 UAPI (`<linux/gpio.h>` + `poll()`) rather than
 * the deprecated `/sys/class/gpio` interface.
 *
 * Build on Linux / ARM64 target:
 *   gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 linux_gpio_events.c -o linux_gpio_events
 */

#ifndef __linux__
#error "linux_gpio_events.c targets Linux userspace (<linux/gpio.h>, <poll.h>)."
#endif

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static volatile sig_atomic_t g_keep_running = 1;

static void handle_sigint(int sig) {
    (void)sig;
    g_keep_running = 0;
}

static int parse_u32(const char *arg, uint32_t *out) {
    char *end = NULL;
    errno = 0;
    const unsigned long val = strtoul(arg, &end, 10);
    if ((errno != 0) || (end == arg) || (*end != '\0') || (val > UINT32_MAX)) {
        return -1;
    }
    *out = (uint32_t)val;
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <gpiochip_path> <line_offset> [debounce_us]\n", argv[0]);
        fprintf(stderr, "Example: %s /dev/gpiochip0 17 5000\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *chip_path = argv[1];
    uint32_t line_offset = 0U;
    uint32_t debounce_us = 5000U;

    if (parse_u32(argv[2], &line_offset) != 0) {
        fprintf(stderr, "Invalid GPIO line offset: %s\n", argv[2]);
        return EXIT_FAILURE;
    }
    if ((argc >= 4) && (parse_u32(argv[3], &debounce_us) != 0)) {
        fprintf(stderr, "Invalid debounce_us: %s\n", argv[3]);
        return EXIT_FAILURE;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    const int chip_fd = open(chip_path, O_RDONLY | O_CLOEXEC);
    if (chip_fd < 0) {
        perror("open gpiochip");
        return EXIT_FAILURE;
    }

    struct gpio_v2_line_request req;
    memset(&req, 0, sizeof(req));
    req.offsets[0] = line_offset;
    req.num_lines = 1U;
    snprintf(req.consumer, sizeof(req.consumer), "edgeai-irq-mon");
    req.config.flags = GPIO_V2_LINE_FLAG_INPUT |
                       GPIO_V2_LINE_FLAG_EDGE_RISING |
                       GPIO_V2_LINE_FLAG_EDGE_FALLING;

    if (debounce_us > 0U) {
        req.config.num_attrs = 1U;
        req.config.attrs[0].mask = 1ULL;
        req.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_DEBOUNCE;
        req.config.attrs[0].attr.debounce_period_us = debounce_us;
    }

    if (ioctl(chip_fd, GPIO_V2_GET_LINE_IOCTL, &req) < 0) {
        perror("GPIO_V2_GET_LINE_IOCTL");
        close(chip_fd);
        return EXIT_FAILURE;
    }
    close(chip_fd);

    struct pollfd pfd;
    pfd.fd = req.fd;
    pfd.events = POLLIN;

    printf("Monitoring %s line %u (debounce=%u us). Press Ctrl+C to exit.\n",
           chip_path, line_offset, debounce_us);

    while (g_keep_running) {
        const int ready = poll(&pfd, 1U, 1000);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            break;
        }
        if (ready == 0) {
            continue;
        }

        struct gpio_v2_line_event ev;
        const ssize_t nbytes = read(req.fd, &ev, sizeof(ev));
        if (nbytes != (ssize_t)sizeof(ev)) {
            if ((nbytes < 0) && (errno == EAGAIN)) {
                continue;
            }
            perror("read gpio event");
            break;
        }

        const char *edge_str =
            (ev.id == GPIO_V2_LINE_EVENT_RISING_EDGE) ? "RISING" : "FALLING";
        printf("[line=%u] edge=%-7s seq=%u timestamp_ns=%llu\n",
               ev.offset,
               edge_str,
               ev.line_seqno,
               (unsigned long long)ev.timestamp_ns);
        fflush(stdout);
    }

    close(req.fd);
    return EXIT_SUCCESS;
}
