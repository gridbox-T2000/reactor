#include "io.h"
#include "signal.h"
#include "callback.h"
#include "timer.h"
#include "reactor.h"


enum {
    EVENT_CALLBACK  = 0,
    EVENT_SIGNAL    = 1,
    EVENT_IO        = 2,
    EVENT_TIMER     = 3,
    EVENT_MAX,
};

typedef struct reactor_ctx_t {
    int             done;
    list_st         ready_q[EVENT_MAX];
} reactor_ctx_st;


reactor_ctx_st reactor_ctx;


int reactor_init(const char *io_demuxer, const char *io_container, int io_capacity,
                 const char *signal_event_name,
                 const char *timer_scheme, int timer_capacity)
{
    list_st     *ready_q = reactor_ctx.ready_q;
    int         err;

    err = io_init(io_container, io_capacity, io_demuxer, io_capacity);
    if (err) {
        goto error1;
    }

    err = signal_init(signal_event_name);
    if (err) {
        goto error2;
    }

    err = timer_init(timer_scheme, timer_capacity);
    if (err) {
        goto error3;
    }

    for (int i = 0; i < EVENT_MAX; i++) {
        list_init(&ready_q[i]);
    }

    reactor_ctx.done = 0;

    return 0;

error3:
    signal_deinit();
error2:
    io_deinit();
error1:
    return err;
}

int reactor_deinit(void)
{
    int     err;

    err = timer_deinit();
    if (err) {
        goto out;
    }

    err = signal_deinit();
    if (err) {
        goto out;
    }

    err = io_deinit();
    if (err) {
        goto out;
    }

out:
    return err;
}


void reactor_stop(void)
{
    reactor_ctx.done = 1;
}

int reactor_reader_add(int fd, action_cb cb, cb_args_st *cb_args)
{
    return io_reader_add(fd, cb, cb_args);
}

int reactor_reader_remove(int fd)
{
    return io_reader_remove(fd);
}

int reactor_writer_add(int fd, action_cb cb, cb_args_st *cb_args)
{
    return io_writer_add(fd, cb, cb_args);
}

int reactor_writer_remove(int fd)
{
    return io_writer_remove(fd);
}

int reactor_timer_add(int timeout, int repeat, action_cb cb, cb_args_st *cb_args)
{
    return timer_add(timeout, repeat, cb, cb_args);
}

int reactor_timer_remove(int timerid)
{
    return timer_remove(timerid);
}

int reactor_signal_add(int signum, action_cb cb, cb_args_st *cb_args)
{
    return signal_add(signum, cb, cb_args);
}

int reactor_signal_remove(int signum)
{
    return signal_remove(signum);
}

int reactor_callback_add(action_cb cb, cb_args_st *cb_args)
{
    return callback_add(cb, cb_args);
}

static inline int timeout_calculate(int timer_num)
{
    int     timeout = 3000;
    time_t  now;
    int     min_timeout;

    if (!callback_empty()) {
        timeout = 0;
    } else if (timer_num > 0) {
        if (current_time_get(&now) < 0) {
            goto out;
        }
        min_timeout = timer_latest_get();
        timeout = MIN(MAX(0, min_timeout - now), MAX_DEMULTIPLEXING_TIMEOUT);
    } else {
        timeout = -1;
    }

out:
    return timeout;
}

static inline void event_dispatch(list_st *head)
{
    handler_st  *h, *tmp;

    list_for_each_entry_safe(h, tmp, head, list) {
        list_del(&h->list);

        if (handler_is_cancelled(h)) {
            handler_put(h);
            continue;
        }

        handler_dispatch(h);
    }
}

int reactor_event_loop(void)
{
    list_st     *ready_q = reactor_ctx.ready_q;
    int         timeout;
    int         timer_num;
    int         io_num;
    int         err = 0;

    do {
        timer_num = timer_number_get();
        timeout = timeout_calculate(timer_num);

        io_num = io_demultiplexing(timeout);
        if (io_num < 0) {
            err = io_num;
            reactor_stop();
            continue;
        }

        callback_event_transfer(&ready_q[EVENT_CALLBACK]);
        signal_event_transfer(&ready_q[EVENT_SIGNAL]);

        if (io_num > 0) {
            io_event_transfer(&ready_q[EVENT_IO]);
        }

        if (timer_num > 0) {
            timer_event_transfer(&ready_q[EVENT_TIMER]);
        }

        for (int i = 0; i < EVENT_MAX; i++) {
            event_dispatch(&ready_q[i]);
        }
    } while (!reactor_ctx.done);

    return err;
}

int reactor_running_state_get(int flags, char *buf, int bufsz)
{
    int     len = 0;

    if (flags & REACTOR_STATE_IO) {
        len += io_running_state_get(buf, bufsz);
    }

    if (flags & REACTOR_STATE_SIGNAL) {
        len += signal_running_state_get(buf+len, bufsz-len);
    }

    if (flags & REACTOR_STATE_TIMER) {
        len += timer_running_state_get(buf+len, bufsz-len);
    }

    return len;
}

