/**
 * @file rtos_task_monitor.h
 * @brief Deterministic, zero-allocation RTOS task WCET, stack, and deadline monitor.
 *
 * Portable across FreeRTOS trace hooks, Zephyr thread runtime stats, and
 * bare-metal DWT cycle-counter schedulers.
 */

#ifndef EMBEDDED_EDGEAI_RTOS_TASK_MONITOR_H
#define EMBEDDED_EDGEAI_RTOS_TASK_MONITOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RTOS_TASK_NAME_MAX 16U

typedef enum {
    RTOS_MON_OK = 0,
    RTOS_MON_ERR_INVALID_ARG = -1,
    RTOS_MON_ERR_FULL = -2
} rtos_mon_status_t;

typedef struct {
    char name[RTOS_TASK_NAME_MAX];
    uint32_t period_us;
    uint32_t deadline_us;
    uint32_t stack_size_words;
    uint32_t exec_count;
    uint32_t deadline_misses;
    uint32_t wcet_us;
    uint32_t bcet_us;
    uint32_t last_exec_us;
    uint64_t total_exec_us;
    uint32_t min_stack_free_words;
    bool active;
} rtos_task_record_t;

typedef struct {
    rtos_task_record_t *tasks;
    size_t max_tasks;
    size_t task_count;
} rtos_monitor_t;

/**
 * @brief Initialize task monitor with caller-owned static task array.
 */
rtos_mon_status_t rtos_monitor_init(rtos_monitor_t *mon,
                                    rtos_task_record_t *storage,
                                    size_t max_tasks);

/**
 * @brief Register a periodic RTOS task and return its handle index in `*out_id`.
 */
rtos_mon_status_t rtos_monitor_register(rtos_monitor_t *mon,
                                        const char *name,
                                        uint32_t period_us,
                                        uint32_t deadline_us,
                                        uint32_t stack_size_words,
                                        size_t *out_id);

/**
 * @brief Record one completed task invocation's execution duration and stack headroom.
 */
rtos_mon_status_t rtos_monitor_record_run(rtos_monitor_t *mon,
                                          size_t task_id,
                                          uint32_t exec_us,
                                          uint32_t stack_free_words);

/**
 * @brief Compute worst-case CPU utilization (%) across all registered tasks:
 *        sum(WCET_i / period_i) * 100.
 */
float rtos_monitor_wcet_utilization_pct(const rtos_monitor_t *mon);

/**
 * @brief Return peak stack usage percentage (0..100) for a registered task.
 */
float rtos_monitor_stack_peak_pct(const rtos_monitor_t *mon, size_t task_id);

/**
 * @brief Return total deadline misses accumulated across all monitored tasks.
 */
uint32_t rtos_monitor_total_misses(const rtos_monitor_t *mon);

#ifdef __cplusplus
}
#endif

#endif /* EMBEDDED_EDGEAI_RTOS_TASK_MONITOR_H */
