#ifndef __TIMER_SCHEME_H__
#define __TIMER_SCHEME_H__

#include <time.h>

#include "handler.h"

typedef struct timer_handler_t {
    int         tid;
    int         repeat;
    time_t      deadline;
    handler_st  *handler;
} timer_handler_st;

typedef int (*timer_handler_iterate_fn)(timer_handler_st *handler, void *data);

typedef struct timer_scheme_t {
    const char *name;
    int (*init)(int capacity);
    int (*deinit)(void);
    int (*insert)(timer_handler_st *tmh);
    int (*delete)(timer_handler_st *tmh);
    timer_handler_st* (*find)(int timerid);
    int (*counter_get)(void);
    int (*min_timeout_get)(void);
    void (*iterate)(timer_handler_iterate_fn iterate, void *data);
    int (*gather)(time_t *cur_time);
    int (*running_state_get)(char *buf, int bufs);
} timer_scheme_st;


extern const timer_scheme_st timer_scheme_array;
extern const timer_scheme_st timer_scheme_minheap;
extern const timer_scheme_st *scheme;


int timer_scheme_init(const char *name, int capacity);
int timer_scheme_deinit(void);

int timer_scheme_running_state_get(char *buf, int bufsz);

timer_handler_st* timer_handler_alloc(int timerid, int delay, int repeat);
void timer_handler_free(timer_handler_st *tmh);

void timer_handler_post(timer_handler_st *tmh);

static inline timer_handler_st* timer_scheme_find(int timerid)
{
    return scheme->find(timerid);
}

static inline int timer_scheme_add(timer_handler_st *tmh)
{
    return scheme->insert(tmh);
}

static inline int timer_scheme_remove(timer_handler_st *tmh)
{
    return scheme->delete(tmh);
}

static inline int timer_scheme_counter_get(void)
{
    return scheme->counter_get();
}

static inline int timer_scheme_min_timeout_get(void)
{
    return scheme->min_timeout_get();
}

static inline void timer_scheme_iterate(timer_handler_iterate_fn iterate, void *data)
{
    scheme->iterate(iterate, data);
}

static inline int timer_scheme_gather(time_t *cur_time)
{
    return scheme->gather(cur_time);
}

#endif  /* __TIMER_HANDERL_H__ */
