#include "demuxer.h"


#define IO_DEFAULT_SIZE     16


const demuxer_ops_st *demuxers[] = {
    &select_demuxer,
    &epoll_demuxer,
    NULL,
};

demuxer_ctx_st demuxer_ctx = {
    .demuxer = NULL,
    .ready = { .len = 0, .array = NULL }
};


static int io_event_init(int capacity)
{
    io_event_ready_st   *ready = &demuxer_ctx.ready;
    io_event_st         *array;
    int                 size;
    int                 err = 0;

    size = capacity > 0 ? capacity : IO_DEFAULT_SIZE;
    array = (io_event_st*)malloc(sizeof(io_event_st) * size);
    if (array == NULL) {
        err = -ENOMEM;
        goto out;
    }

    ready->capacity = size;
    ready->growth = IO_DEFAULT_SIZE;
    ready->len = 0;
    ready->array = array;

out:
    return err;
}

static int io_event_deinit(void)
{
    io_event_ready_st   *ready = &demuxer_ctx.ready;

    ready->len = 0;

    if (ready->array != NULL) {
        free(ready->array);
        ready->array = NULL;
    }

    return 0;
}

static int io_event_expand(void)
{
    io_event_ready_st   *ready = &demuxer_ctx.ready;
    io_event_st         *array;
    int                 new_size;
    int                 err = 0;

    new_size = ready->capacity + ready->growth;
    array = realloc(ready->array, sizeof(io_event_st) * new_size);
    if (array == NULL) {
        err = -ENOMEM;
        goto out;
    }

    ready->array = array;
    ready->capacity = new_size;

out:
    return err;
}

int io_event_save(int fd, int events)
{
    io_event_ready_st   *ready = &demuxer_ctx.ready;
    io_event_st         io_ev = fd | (events << 30);
    int                 err  = 0;

    if (ready->len == ready->capacity) {
        err = io_event_expand();
        if (err) {
            goto out;
        }
    }

    ready->array[ready->len] = io_ev;
    ready->len++;

out:
    return err;
}

int demuxer_init(const char *name, int capacity)
{
    const demuxer_ops_st    *demuxer = NULL;
    const demuxer_ops_st    **d;
    int                     err;

    for (d = demuxers; *d != NULL; d++) {
        if (strcmp((*d)->name, name) == 0) {
            demuxer = *d;
            break;
        }
    }

    if (demuxer == NULL) {
        err = -EINVAL;
        goto error1;
    }

    err = io_event_init(capacity);
    if (err) {
        goto error1;
    }

    err = demuxer->init();
    if (err) {
        goto error2;
    }

    demuxer_ctx.demuxer = demuxer;

    return 0;

error2:
    io_event_deinit();
error1:
    return err;
}

int demuxer_deinit(void)
{
    const demuxer_ops_st    *demuxer = demuxer_ctx.demuxer;
    int                     err = 0;

    io_event_deinit();

    if (demuxer != NULL) {
        err = demuxer->deinit();
        demuxer_ctx.demuxer = NULL;
    }

    return err;
}

int demuxer_running_state_get(char *buf, int bufsz)
{
    io_event_ready_st   *ready = &demuxer_ctx.ready;
    int                 len = 0;
    int                 fd;
    int                 events;

    len = demuxer_ctx.demuxer->running_state_get(buf, bufsz);

    len += snprintf(buf+len, bufsz-len, "[ready io event]\n");
    len += snprintf(buf+len, bufsz-len, "capacity = %d\ngrowth = %d\nlen = %d\n",
                    ready->capacity, ready->growth, ready->len);

    if (ready->len == 0) {
        goto out;
    }

    len += snprintf(buf+len, bufsz-len, "# index = (fd, events)\n");
    for (int i = 0; i < ready->len; i++) {
        io_event_get(&ready->array[i], &fd, &events);

        len += snprintf(buf+len, bufsz-len, " %d = (%d, 0x%x)\n", i, fd, events);
    }

out:
    return len;
}

