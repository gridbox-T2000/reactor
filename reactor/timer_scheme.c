#include "timer_scheme.h"


const timer_scheme_st *schemes[] = {
    &timer_scheme_array,
    &timer_scheme_minheap,
    NULL,
};

const timer_scheme_st *scheme = NULL;


int timer_scheme_init(const char *name, int capacity)
{
    const timer_scheme_st   **s;

    for (s = schemes; *s != NULL; s++) {
        if (strcmp((*s)->name, name) == 0) {
            scheme = *s;
            break;
        }
    }

    if (scheme == NULL) {
        return -EINVAL;
    }

    return scheme->init(capacity);
}

int timer_scheme_deinit(void)
{
    return scheme->deinit();
}

typedef struct state_args_t {
    char    *buf;
    int     bufsz;
    int     len;
} state_args_st;

static int running_state_get(timer_handler_st *tmh, void *data)
{
    handler_st          *h = tmh->handler;
    state_args_st       *args = (state_args_st*)data;
    char                *buf = args->buf;
    int                 bufsz = args->bufsz;
    int                 len = args->len;

    len = snprintf(buf+len, bufsz-len, "%d = (%s, %d, %ld, %d, %p, %p)\n",
                   tmh->tid, handler_name(h), h->descriptor, tmh->deadline,
                   tmh->repeat, h->cb, h->cb_args);

    args->len += len;

    return 0;
}

int timer_scheme_running_state_get(char *buf, int bufsz)
{
    int             len = 0;
    state_args_st   args;

    len = scheme->running_state_get(buf, bufsz);
    len += snprintf(buf+len, bufsz-len,
            "# timer id = (name, id, deadline, repeat, callback, args)\n");

    args = (state_args_st){ .buf = buf, .bufsz = bufsz, .len = len };
    timer_scheme_iterate(running_state_get, &args);

    return args.len;
}

timer_handler_st* timer_handler_alloc(int timerid, int delay, int repeat)
{
    timer_handler_st   *tmh;

    tmh = malloc(sizeof(timer_handler_st));
    if (tmh == NULL) {
        return NULL;
    }

    tmh->tid = timerid;
    tmh->repeat = (repeat >= 0) ? repeat : 0;
    tmh->deadline = delay;
    tmh->handler = NULL;

    return tmh;
}

void timer_handler_free(timer_handler_st *tmh)
{
    tmh->handler = NULL;
    free(tmh);
}

