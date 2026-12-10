/**
 * @file rtos_task_monitor.c
 * @brief Implementation of zero-allocation RTOS WCET, deadline, and stack monitor.
 */

#include "rtos_task_monitor.h"

static void copy_task_name(char dst[RTOS_TASK_NAME_MAX], const char *src) {
    size_t i = 0U;
    if (src != NULL) {
        while ((i < (RTOS_TASK_NAME_MAX - 1U)) && (src[i] != '\0')) {
            dst[i] = src[i];
            ++i;
        }
    }
    while (i < RTOS_TASK_NAME_MAX) {
        dst[i] = '\0';
        ++i;
    }
}

static bool is_valid_monitor(const rtos_monitor_t *mon) {
    return (mon != NULL) && (mon->tasks != NULL) && (mon->max_tasks > 0U);
}

rtos_mon_status_t rtos_monitor_init(rtos_monitor_t *mon,
                                    rtos_task_record_t *storage,
                                    size_t max_tasks) {
    if ((mon == NULL) || (storage == NULL) || (max_tasks == 0U)) {
        return RTOS_MON_ERR_INVALID_ARG;
    }

    mon->tasks = storage;
    mon->max_tasks = max_tasks;
    mon->task_count = 0U;

    for (size_t i = 0U; i < max_tasks; ++i) {
        copy_task_name(mon->tasks[i].name, NULL);
        mon->tasks[i].period_us = 0U;
        mon->tasks[i].deadline_us = 0U;
        mon->tasks[i].stack_size_words = 0U;
        mon->tasks[i].exec_count = 0U;
        mon->tasks[i].deadline_misses = 0U;
        mon->tasks[i].wcet_us = 0U;
        mon->tasks[i].bcet_us = UINT32_MAX;
        mon->tasks[i].last_exec_us = 0U;
        mon->tasks[i].total_exec_us = 0U;
        mon->tasks[i].min_stack_free_words = 0U;
        mon->tasks[i].active = false;
    }

    return RTOS_MON_OK;
}

rtos_mon_status_t rtos_monitor_register(rtos_monitor_t *mon,
                                        const char *name,
                                        uint32_t period_us,
                                        uint32_t deadline_us,
                                        uint32_t stack_size_words,
                                        size_t *out_id) {
    if (!is_valid_monitor(mon) || (name == NULL) || (period_us == 0U) ||
        (deadline_us == 0U) || (stack_size_words == 0U) || (out_id == NULL)) {
        return RTOS_MON_ERR_INVALID_ARG;
    }

    if (mon->task_count >= mon->max_tasks) {
        return RTOS_MON_ERR_FULL;
    }

    const size_t id = mon->task_count;
    rtos_task_record_t *rec = &mon->tasks[id];

    copy_task_name(rec->name, name);
    rec->period_us = period_us;
    rec->deadline_us = deadline_us;
    rec->stack_size_words = stack_size_words;
    rec->exec_count = 0U;
    rec->deadline_misses = 0U;
    rec->wcet_us = 0U;
    rec->bcet_us = UINT32_MAX;
    rec->last_exec_us = 0U;
    rec->total_exec_us = 0U;
    rec->min_stack_free_words = stack_size_words;
    rec->active = true;

    mon->task_count++;
    *out_id = id;
    return RTOS_MON_OK;
}

rtos_mon_status_t rtos_monitor_record_run(rtos_monitor_t *mon,
                                          size_t task_id,
                                          uint32_t exec_us,
                                          uint32_t stack_free_words) {
    if (!is_valid_monitor(mon) || (task_id >= mon->task_count)) {
        return RTOS_MON_ERR_INVALID_ARG;
    }

    rtos_task_record_t *rec = &mon->tasks[task_id];
    if (!rec->active) {
        return RTOS_MON_ERR_INVALID_ARG;
    }

    rec->exec_count++;
    rec->last_exec_us = exec_us;
    rec->total_exec_us += (uint64_t)exec_us;

    if (exec_us > rec->wcet_us) {
        rec->wcet_us = exec_us;
    }
    if (exec_us < rec->bcet_us) {
        rec->bcet_us = exec_us;
    }
    if (exec_us > rec->deadline_us) {
        rec->deadline_misses++;
    }

    const uint32_t clamped_free =
        (stack_free_words > rec->stack_size_words) ? rec->stack_size_words : stack_free_words;
    if (clamped_free < rec->min_stack_free_words) {
        rec->min_stack_free_words = clamped_free;
    }

    return RTOS_MON_OK;
}

float rtos_monitor_wcet_utilization_pct(const rtos_monitor_t *mon) {
    if (!is_valid_monitor(mon)) {
        return 0.0f;
    }

    float util = 0.0f;
    for (size_t i = 0U; i < mon->task_count; ++i) {
        const rtos_task_record_t *rec = &mon->tasks[i];
        if (rec->active && (rec->period_us > 0U)) {
            util += ((float)rec->wcet_us / (float)rec->period_us) * 100.0f;
        }
    }
    return util;
}

float rtos_monitor_stack_peak_pct(const rtos_monitor_t *mon, size_t task_id) {
    if (!is_valid_monitor(mon) || (task_id >= mon->task_count)) {
        return 0.0f;
    }

    const rtos_task_record_t *rec = &mon->tasks[task_id];
    if (!rec->active || (rec->stack_size_words == 0U)) {
        return 0.0f;
    }

    const uint32_t used_words = rec->stack_size_words - rec->min_stack_free_words;
    return ((float)used_words / (float)rec->stack_size_words) * 100.0f;
}

uint32_t rtos_monitor_total_misses(const rtos_monitor_t *mon) {
    if (!is_valid_monitor(mon)) {
        return 0U;
    }

    uint32_t total = 0U;
    for (size_t i = 0U; i < mon->task_count; ++i) {
        if (mon->tasks[i].active) {
            total += mon->tasks[i].deadline_misses;
        }
    }
    return total;
}
