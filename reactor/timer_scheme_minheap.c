#include <limits.h>

#include "timer_scheme.h"


typedef struct minheap_t {
    int                 capacity;
    int                 growth;
    int                 len;
    timer_handler_st    **array;

} minheap_st;

#define TIMER_DEFAULT_SIZE     64


static minheap_st timer_minheap = { .len = 0, .array = NULL };


int timer_minheap_init(int capacity)
{
    minheap_st  *mhp = &timer_minheap;
    int         err = 0;

    if (capacity > 0) {
        mhp->capacity = capacity;
        mhp->growth = 0;
    } else {
        mhp->capacity = TIMER_DEFAULT_SIZE;
        mhp->growth = TIMER_DEFAULT_SIZE;
    }

    mhp->len = 0;

    mhp->array = malloc(sizeof(timer_handler_st*) * mhp->capacity);
    if (mhp->array == NULL) {
        err = -ENOMEM;
    }

    return err;
}

int timer_minheap_deinit(void)
{
    minheap_st  *mhp = &timer_minheap;

    mhp->len = 0;

    if (mhp->array != NULL) {
        free(mhp->array);
        mhp->array = NULL;
    }

    return 0;
}

static inline void swap_nodes(timer_handler_st **t1, timer_handler_st **t2)
{
    timer_handler_st    *tmp;

    tmp = *t1;
    *t1 = *t2;
    *t2 = tmp;
}

static void shiftup(int idx)
{
    minheap_st  *mhp = &timer_minheap;
    int         parent;

    while (idx > 0) {
        parent = (idx - 1) / 2;
        if (mhp->array[idx]->deadline >= mhp->array[parent]->deadline) {
            break;
        }

        swap_nodes(&mhp->array[idx], &mhp->array[parent]);
        idx = parent;
    }
}

static void shiftdown(int idx)
{
    minheap_st  *mhp = &timer_minheap;
    int         left, right, smallest;
    for (;;) {
        left = 2 * idx  + 1;
        right = 2 * idx + 2;
        smallest = idx;

        if (left < mhp->len &&
            mhp->array[left]->deadline < mhp->array[smallest]->deadline) {
            smallest = left;
        }

        if (right < mhp->len &&
            mhp->array[right]->deadline < mhp->array[smallest]->deadline) {
            smallest = right;
        }

        if (smallest == idx) {
            break;
        }

        swap_nodes(&mhp->array[idx], &mhp->array[smallest]);
        idx = smallest;
    }
}

static int expand(void)
{
    minheap_st          *mhp = &timer_minheap;
    int                 new_size;
    timer_handler_st    **array;
    int                 err = 0;

    if (mhp->growth <= 0) {
        err = -ERANGE;
        goto out;
    }

    new_size = mhp->capacity + mhp->growth;
    array = realloc(mhp->array, sizeof(timer_handler_st*) * new_size);
    if (array == NULL) {
        err = -ENOMEM;
        goto out;
    }

    mhp->capacity = new_size;
    mhp->array = array;

out:
    return err;
}

static int timer_minheap_push(timer_handler_st *tmh)
{
    minheap_st  *mhp = &timer_minheap;
    int         err = 0;

    if (mhp->len == mhp->capacity) {
        err = expand();
        if (err) {
            goto out;
        }
    }

    mhp->array[mhp->len] = tmh;
    mhp->len++;
    shiftup(mhp->len - 1);

out:
    return err;
}

static int timer_minheap_delete(timer_handler_st *tmh)
{
    minheap_st  *mhp = &timer_minheap;
    int         idx = -1;
    int         err = 0;

    for (int i = 0; i < mhp->len; i++) {
        if (mhp->array[i]->tid == tmh->tid) {
            idx = i;
            break;
        }
    }

    if (idx == -1) {
        err = -EINVAL;
        goto out;
    }

    mhp->len--;

    if (idx != mhp->len) {
        mhp->array[idx] = mhp->array[mhp->len];
        shiftup(idx);
        shiftdown(idx);
    }

out:
    return err;
}

static timer_handler_st* timer_minheap_find(int tid)
{
    minheap_st  *mhp = &timer_minheap;

    for (int i = 0; i < mhp->len; i++) {
        if (mhp->array[i]->tid == tid) {
            return mhp->array[i];
        }
    }

    return NULL;
}

static int timer_minheap_counter_get(void)
{
    minheap_st  *mhp = &timer_minheap;

    return mhp->len;
}

static int timer_minheap_min_timeout_get(void)
{
    minheap_st  *mhp = &timer_minheap;
    time_t      min_timeout = -1;

    if (mhp->len > 0) {
        min_timeout = mhp->array[0]->deadline;
    }

    return min_timeout;
}

static void timer_minheap_iterate(timer_handler_iterate_fn iterate, void *data)
{
    minheap_st  *mhp = &timer_minheap;

    for (int i = 0; i < mhp->len; i++) {
        if (iterate(mhp->array[i], data) != 0) {
            return;
        }
    }
}

static int timer_minheap_gather(time_t *cur_time)
{
    minheap_st  *mhp = &timer_minheap;
    time_t      now = *cur_time;
    int         count = 0;

    while (mhp->len > 0) {
        if (now < mhp->array[0]->deadline) {
            break;
        }

        timer_handler_post(mhp->array[0]);
        count++;
    }

    return count;
}

static int timer_minheap_running_state_get(char *buf, int bufsz)
{
    minheap_st  *mhp = &timer_minheap;
    int         len = 0;

    len += snprintf(buf+len, bufsz-len, "[timer_scheme_minheap]\n");
    len += snprintf(buf+len, bufsz-len,
                    "capacity = %d\ngrowth = %d\nlen = %d\narray = %p\n",
                    mhp->capacity, mhp->growth, mhp->len, mhp->array);

    return len;
}

const timer_scheme_st timer_scheme_minheap = {
    .name               = "minheap",
    .init               = timer_minheap_init,
    .deinit             = timer_minheap_deinit,
    .insert             = timer_minheap_push,
    .delete             = timer_minheap_delete,
    .find               = timer_minheap_find,
    .counter_get        = timer_minheap_counter_get,
    .min_timeout_get    = timer_minheap_min_timeout_get,
    .iterate            = timer_minheap_iterate,
    .gather             = timer_minheap_gather,
    .running_state_get  = timer_minheap_running_state_get,
};

