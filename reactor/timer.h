#ifndef __TIMER_H__
#define __TIMER_H__

#include "timer_scheme.h"


#define MIN(a, b)   ((a) < (b) ? (a) : (b))
#define MAX(a, b)   ((a) > (b) ? (a) : (b))


int timer_init(const char *name, int capacity);
int timer_deinit(void);

int timer_add(int delay, int repeat, action_cb cb, cb_args_st *cb_args);
int timer_remove(int timerid);

void timer_event_transfer(list_st *dst);

static inline int timer_number_get(void)
{
    return timer_scheme_counter_get();
}

static inline int timer_latest_get(void)
{
    return timer_scheme_min_timeout_get();
}

static inline int current_time_get(time_t *now)
{
    struct timespec     ts;
    time_t              _now;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) {
        return -errno;
    }

    _now = ts.tv_sec * 1000 + ts.tv_nsec / 1e6;
    if (now != NULL) {
        *now = _now;
    }

    return _now;
}

int timer_running_state_get(char *buf, int bufsz);

#endif  /* __TIMER_H__ */
