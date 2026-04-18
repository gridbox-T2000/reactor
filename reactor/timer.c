#include "timer.h"


typedef struct timer_ctx_t {
    list_st                 ready_q;
    const timer_scheme_st   *scheme;    /* cached for debug/introspection */
} timer_ctx_st;


timer_ctx_st timer_ctx;


int timer_init(const char *name, int capacity)
{
    timer_ctx_st    *ctx = &timer_ctx;
    int             err;

    err = timer_scheme_init(name, capacity);
    if (err) {
        goto error;
    }

    list_init(&ctx->ready_q);
    ctx->scheme = scheme;

    return 0;

error:
    return err;
}

int timer_deinit(void)
{
    timer_ctx_st    *ctx = &timer_ctx;
    int             err;

    err = timer_scheme_deinit();

    ctx->scheme = NULL;
    list_init(&ctx->ready_q);

    return err;
}

static inline int timer_id_generate(void)
{
    static int  uid = 0;

    return ++uid;
}

int timer_add(int delay, int repeat, action_cb cb, cb_args_st *cb_args)
{
    timer_handler_st    *tmh = NULL;
    handler_st          *h = NULL;
    int                 timerid = timer_id_generate();
    time_t              now;
    int                 err;

    if (delay < 0) {
        err = -EINVAL;
        goto error;
    }

    tmh = timer_handler_alloc(timerid, delay, repeat);
    if (tmh == NULL) {
        err = -ENOMEM;
        goto error;
    }

    h = handler_alloc(HTYPE_TIMER, timerid, cb, cb_args);
    if (h == NULL) {
        err = -ENOMEM;
        goto error;
    }

    err = current_time_get(&now);
    if (err < 0) {
        goto error;
    }

    tmh->deadline = delay + now;
    tmh->handler = h;

    err = timer_scheme_add(tmh);
    if (err) {
        goto error;
    }

    return timerid;

error:
    if (tmh != NULL) {
        timer_handler_free(tmh);
    }

    if (h != NULL) {
        handler_free(h);
    }

    return err;
}

int timer_remove(int timerid)
{
    timer_handler_st    *tmh;
    int                 err;

    tmh = timer_scheme_find(timerid);
    if (tmh == NULL) {
        err =  -ENOENT;
        goto out;
    }

    err = timer_scheme_remove(tmh);
    if (!err) {
        handler_cancel(tmh->handler);
        handler_put(tmh->handler);
        timer_handler_free(tmh);
    }

out:
    return err;
}

void timer_handler_post(timer_handler_st *tmh)
{
    timer_ctx_st    *ctx = &timer_ctx;
    handler_st      *h = tmh->handler;
    int             err;

    list_add_tail(&h->list, &ctx->ready_q);
    handler_get(h);

    err = timer_scheme_remove(tmh);
    if (err) {
        return;
    }

    if (tmh->repeat) {
        tmh->deadline += tmh->repeat;
        err = timer_scheme_add(tmh);
        if (err) {
            handler_put(h);
            timer_handler_free(tmh);
        }
    } else {
        handler_put(h);
        timer_handler_free(tmh);
    }
}

void timer_event_transfer(list_st *dst)
{
    timer_ctx_st    *ctx = &timer_ctx;
    time_t          now;

    if (current_time_get(&now) < 0) {
        return;
    }

    timer_scheme_gather(&now);

    list_splice_tail(&ctx->ready_q, dst);
}

int timer_running_state_get(char *buf, int bufsz)
{
    int     len = 0;

    len = snprintf(buf, bufsz, "\n[timer]\n");
    len += timer_scheme_running_state_get(buf+len, bufsz-len);

    return len;
}

