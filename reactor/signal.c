#include <string.h>

#include "signal.h"


typedef struct signal_ctx_t {
    list_st                 ready_q;
    handler_st              *handlers[NSIG];
    const signal_impl_st    *impl;
} signal_ctx_st;


const signal_impl_st *signal_impls[] = {
    &sigaction_impl,
    &signalfd_impl,
    NULL,
};

signal_ctx_st signal_ctx;


int signal_init(const char *name)
{
    signal_ctx_st           *ctx = &signal_ctx;
    const signal_impl_st    **impl;

    list_init(&ctx->ready_q);
    memset(ctx->handlers, 0, sizeof(ctx->handlers));

    for (impl = signal_impls; *impl != NULL; impl++) {
        if (strcmp((*impl)->name, name) == 0) {
            ctx->impl = *impl;
            break;
        }
    }

    if (ctx->impl == NULL) {
        return -EINVAL;
    }

    return ctx->impl->init();
}

int signal_deinit(void)
{
    signal_ctx_st   *ctx = &signal_ctx;
    int             err = 0;

    if (ctx->impl != NULL) {
        for (int signum = 1; signum < NSIG; signum++) {
            if (ctx->handlers[signum] != NULL) {
                signal_remove(signum);
            }
        }

        err = ctx->impl->deinit();
        ctx->impl = NULL;
    }

    memset(ctx->handlers, 0, sizeof(ctx->handlers));
    list_init(&ctx->ready_q);

    return err;
}

static inline int is_signum_valid(int signum)
{
    return (signum > 0 && signum < NSIG) ? 1 : 0;
}

int signal_add(int signum, action_cb cb, cb_args_st *cb_args)
{
    signal_ctx_st   *ctx = &signal_ctx;
    handler_st      *h = NULL;
    int             err;

    if (!is_signum_valid(signum)) {
        return -EINVAL;
    }

    if (ctx->handlers[signum] != NULL) {
        err = -EEXIST;
        goto error;
    }

    h = handler_alloc(HTYPE_SIGNAL, signum, cb, cb_args);
    if (h == NULL) {
        err = -ENOMEM;
        goto error;
    }

    err = ctx->impl->add(signum);
    if (err) {
        goto error;
    }

    ctx->handlers[signum] = h;

    return 0;

error:
    if (h != NULL) {
        handler_free(h);
    }

    return err;
}

int signal_remove(int signum)
{
    signal_ctx_st   *ctx = &signal_ctx;
    handler_st      *h = NULL;
    int             err;

    if (!is_signum_valid(signum)) {
        return -EINVAL;
    }

    h = ctx->handlers[signum];
    if (h == NULL) {
        err = -ENOENT;
        goto error;
    }

    err = ctx->impl->remove(signum);
    if (err) {
        goto error;
    }

    ctx->handlers[signum] = NULL;

    handler_cancel(h);
    handler_put(h);

    return 0;

error:
    return err;
}

handler_st* signal_handler_get(int signum)
{
    signal_ctx_st   *ctx = &signal_ctx;

    if (!is_signum_valid(signum)) {
        return NULL;
    }

    return ctx->handlers[signum];
}

void signal_handler_post(handler_st *h)
{
    signal_ctx_st   *ctx = &signal_ctx;

    list_add_tail(&h->list, &ctx->ready_q);
    handler_get(h);
}

int signal_handler_fd_get(void)
{
    signal_ctx_st   *ctx = &signal_ctx;

    return ctx->impl->fd_get();
}

void signal_event_transfer(list_st *dst)
{
    signal_ctx_st   *ctx = &signal_ctx;

    list_splice_tail(&ctx->ready_q, dst);
}

int signal_running_state_get(char *buf, int bufsz)
{
    signal_ctx_st   *ctx = &signal_ctx;
    handler_st      *h;
    int             len = 0;

    len = snprintf(buf, bufsz, "\n[signal]\n");
    len += snprintf(buf+len, bufsz-len, "# index = (name, signum, callback, args)\n");

    for (int i = 1; i < NSIG; i++) {
        if ((h = ctx->handlers[i]) == NULL) {
            continue;
        }

        len += snprintf(buf+len, bufsz-len, "%d = (%s, %d, %p, %p)\n",
                        i, handler_name(h), h->descriptor, h->cb, h->cb_args);
    }

    len += ctx->impl->running_state_get(buf+len, bufsz-len);

    return len;
}
