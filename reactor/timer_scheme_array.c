#include <limits.h>

#include "timer_scheme.h"
#include "darray.h"


#define TIMER_DEFAULT_SIZE     64


static darray_st *timer_array = NULL;


int timer_array_init(int capacity)
{
    darray_st   *da;
    int         growth = TIMER_DEFAULT_SIZE;
    int         err = 0;

    da = darray_create(capacity, growth);
    if (da == NULL) {
        err = -ENOMEM;
        goto out;
    }

    timer_array = da;

out:
    return err;
}

int timer_array_deinit(void)
{
    darray_st   *da = timer_array;

    if (da != NULL) {
        darray_destroy(da);
        timer_array = NULL;
    }

    return 0;
}

static int timer_array_insert(timer_handler_st *tmh)
{
    darray_st   *da = timer_array;

    return darray_elem_add(da, (void*)tmh);
}

static int timer_array_delete(timer_handler_st *tmh)
{
    darray_st   *da = timer_array;

    return darray_elem_remove(da, (void*)tmh);
}

static int cmp(void *elem, void *data)
{
    timer_handler_st    *tmh = (timer_handler_st*)elem;
    int                 tid = *(int*)data;

    return (tmh->tid == tid) ? 0 : 1;
}

static timer_handler_st* timer_array_find(int tid)
{
    darray_st   *da = timer_array;

    return (timer_handler_st*)darray_elem_find(da, cmp, &tid);
}

static int timer_array_counter_get(void)
{
    darray_st   *da = timer_array;

    return darray_elem_number_get(da);
}

static int min_timeout_get(void *elem, void *data)
{
    timer_handler_st    *tmh = (timer_handler_st*)elem;
    time_t              *min_timeout = (time_t*)data;

    if ((*min_timeout > tmh->deadline) || (*min_timeout == -1)) {
        *min_timeout = tmh->deadline;
    }

    return 0;
}

static int timer_array_min_timeout_get(void)
{
    darray_st       *da = timer_array;
    time_t          min_timeout = -1;

    if (darray_elem_number_get(da) <= 0) {
        goto out;
    }

    darray_elem_iterate(da, min_timeout_get, &min_timeout);

out:
    return min_timeout;
}

typedef struct iterate_args_t {
    timer_handler_iterate_fn    iterate;
    void                        *data;
} iterate_args_st;

static int iterator(void *elem, void *data)
{
    timer_handler_st    *tmh = (timer_handler_st*)elem;
    iterate_args_st     *args = (iterate_args_st*)data;

    return args->iterate(tmh, args->data);
}

static void timer_array_iterate(timer_handler_iterate_fn iterate, void *data)
{
    darray_st       *da = timer_array;
    iterate_args_st args = { .iterate = iterate, .data = data };

    darray_elem_iterate(da, iterator, &args);
}

typedef struct gather_args_t {
    time_t      now;
    int         count;
} gather_args_st;

static int gather(void *elem, void *data)
{
    timer_handler_st    *tmh = (timer_handler_st*)elem;
    gather_args_st      *args = (gather_args_st*)data;

    if (args->now >= tmh->deadline) {
        timer_handler_post(tmh);
        args->count++;
    }

    return 0;
}

static int timer_array_gather(time_t *cur_time)
{
    darray_st       *da = timer_array;
    gather_args_st  args = { .now = *cur_time, .count = 0 };

    darray_elem_iterate(da, gather, &args);

    return args.count;
}

static int timer_array_running_state_get(char *buf, int bufsz)
{
    darray_st   *da = timer_array;
    int         len = 0;

    len += snprintf(buf+len, bufsz-len, "[timer_scheme_array]\n");
    len += snprintf(buf+len, bufsz-len,
                    "capacity = %d\ngrowth = %d\nlen = %d\nelems = %p\n",
                    da->capacity, da->growth, da->len, da->elems);

    return len;
}

const timer_scheme_st timer_scheme_array = {
    .name               = "array",
    .init               = timer_array_init,
    .deinit             = timer_array_deinit,
    .insert             = timer_array_insert,
    .delete             = timer_array_delete,
    .find               = timer_array_find,
    .counter_get        = timer_array_counter_get,
    .min_timeout_get    = timer_array_min_timeout_get,
    .iterate            = timer_array_iterate,
    .gather             = timer_array_gather,
    .running_state_get  = timer_array_running_state_get,
};

