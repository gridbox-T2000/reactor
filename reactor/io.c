#include "io.h"
#include "signal.h"


typedef struct io_ctx_t {
    list_st         ready_q;
    demuxer_ctx_st  *demuxer_ctx;   /* cached for debug/introspection */
} io_ctx_st;


io_ctx_st io_ctx;


int io_init(const char *container_name, int container_capacity, const char *demuxer_name, int demuxer_capacity)
{
    io_ctx_st   *ctx = &io_ctx;
    int         err;

    err = io_handler_container_init(container_name, container_capacity);
    if (err) {
        goto error1;
    }

    err = demuxer_init(demuxer_name, demuxer_capacity);
    if (err) {
        goto error2;
    }

    list_init(&ctx->ready_q);
    ctx->demuxer_ctx = &demuxer_ctx;

    return 0;

error2:
    io_handler_container_deinit();
error1:
    return err;
}

int io_deinit(void)
{
    io_ctx_st   *ctx = &io_ctx;
    int         err;

    err = demuxer_deinit();
    if (err) {
        goto error;
    }

    err = io_handler_container_deinit();
    if (err) {
        goto error;
    }

    ctx->demuxer_ctx = NULL;
    list_init(&ctx->ready_q);

error:
    return err;
}

static int read_handler_modify(io_handler_st *ioh, int fd, action_cb cb, cb_args_st *cb_args)
{
    handler_st  *cur_reader = ioh->reader;
    handler_st  *new_reader;
    int         err;

    new_reader = handler_alloc(HTYPE_IO_READER, fd, cb, cb_args);
    if (new_reader == NULL) {
        err = -ENOMEM;
        goto error;
    }

    ioh->reader = new_reader;

    if (!io_handler_is_writer_set(ioh)) {
        err = io_handler_add(ioh);
        if (err) {
            goto error;
        }
    }

    if (cur_reader != NULL) {
        handler_cancel(cur_reader);
        handler_put(cur_reader);
    }

    return 0;

error:
    if (new_reader != NULL) {
        handler_free(new_reader);
        ioh->reader = cur_reader;
    }

    return err;
}

static int read_handler_remove(io_handler_st *ioh)
{
    handler_st  *cur_reader = ioh->reader;
    int         err;

    if (!io_handler_is_writer_set(ioh)) {
        err = io_handler_remove(ioh);
        if (err) {
            goto error;
        }

        ioh->fd = -1;
    }

    if (cur_reader != NULL) {
        handler_cancel(cur_reader);
        handler_put(cur_reader);
        ioh->reader = NULL;
    }

    return 0;

error:
    return err;
}

static inline int io_handler_event_get(io_handler_st *ioh)
{
    int     events = 0;

    if (io_handler_is_reader_set(ioh)) {
        events |= EVENT_READ;
    }

    if (io_handler_is_writer_set(ioh)) {
        events |= EVENT_WRITE;
    }

    return events;
}

int io_reader_add(int fd, action_cb cb, cb_args_st *cb_args)
{
    io_handler_st   *ioh;
    io_handler_st   *new_ioh = NULL;
    int             events = 0;
    int             err;

    ioh = io_handler_find(fd);
    if (ioh == NULL) {
        ioh = new_ioh = io_handler_alloc(fd);
        if (ioh == NULL) {
            err = -ENOMEM;
            goto error1;
        }
    } else {
        events = io_handler_event_get(ioh);
    }

    err = read_handler_modify(ioh, fd, cb, cb_args);
    if (err) {
        goto error2;
    }

    if (new_ioh != NULL) {
        err = demuxer_add(fd, EVENT_READ);
    } else {
        err = demuxer_modify(fd, events | EVENT_READ);
    }
    if (err) {
        goto error3;
    }

    return 0;

error3:
    read_handler_remove(ioh);
error2:
    if (new_ioh != NULL) {
        io_handler_free(new_ioh);
    }
error1:
    return err;
}

int io_reader_remove(int fd)
{
    io_handler_st   *ioh;
    int             events = 0;
    int             err;

    ioh = io_handler_find(fd);
    if (ioh == NULL) {
        err = -ENOENT;
        goto error1;
    }

    if (!io_handler_is_reader_set(ioh)) {
        return -EINVAL;
    }

    events = io_handler_event_get(ioh);
    events &= ~EVENT_READ;

    if (events == 0) {
        err = demuxer_delete(fd);
    } else {
        err = demuxer_modify(fd, events);
    }
    if (err) {
        goto error1;
    }

    err = read_handler_remove(ioh);
    if (err) {
        goto error2;
    }

    if (!io_handler_is_set(ioh)) {
        io_handler_free(ioh);
    }

    return 0;

error2:
    if (events == 0) {
        demuxer_add(fd, EVENT_READ);
    } else {
        demuxer_modify(fd, events | EVENT_READ);
    }
error1:
    return err;
}

static int write_handler_modify(io_handler_st *ioh, int fd, action_cb cb, cb_args_st *cb_args)
{
    handler_st  *cur_writer = ioh->writer;
    handler_st  *new_writer;
    int         err;

    new_writer = handler_alloc(HTYPE_IO_WRITER, fd, cb, cb_args);
    if (new_writer == NULL) {
        err = -ENOMEM;
        goto error;
    }

    ioh->writer = new_writer;

    if (ioh->reader == NULL) {
        err = io_handler_add(ioh);
        if (err) {
            goto error;
        }
    }

    if (cur_writer != NULL) {
        handler_cancel(cur_writer);
        handler_put(cur_writer);
    }

    return 0;

error:
    if (new_writer != NULL) {
        handler_free(new_writer);
        ioh->writer = cur_writer;
    }

    return err;
}

static int write_handler_remove(io_handler_st *ioh)
{
    handler_st  *cur_writer = ioh->writer;
    int         err;

    if (ioh->reader == NULL) {
        err = io_handler_remove(ioh);
        if (err) {
            goto error;
        }

        ioh->fd = -1;
    }

    if (cur_writer != NULL) {
        handler_cancel(cur_writer);
        handler_put(cur_writer);
        ioh->writer = NULL;
    }

    return 0;

error:
    return err;
}

int io_writer_add(int fd, action_cb cb, cb_args_st *cb_args)
{
    io_handler_st   *ioh;
    io_handler_st   *new_ioh = NULL;
    int             events = 0;
    int             err;

    ioh = io_handler_find(fd);
    if (ioh == NULL) {
        ioh = new_ioh = io_handler_alloc(fd);
        if (ioh == NULL) {
            err = -ENOMEM;
            goto error1;
        }
    } else {
        events = io_handler_event_get(ioh);
    }

    err = write_handler_modify(ioh, fd, cb, cb_args);
    if (err) {
        goto error2;
    }

    if (new_ioh != NULL) {
        err = demuxer_add(fd, EVENT_WRITE);
    } else {
        err = demuxer_modify(fd, events | EVENT_WRITE);
    }
    if (err) {
        goto error3;
    }

    return 0;

error3:
    write_handler_remove(ioh);
error2:
    if (new_ioh != NULL) {
        io_handler_free(ioh);
    }
error1:
    return err;
}

int io_writer_remove(int fd)
{
    io_handler_st   *ioh;
    int             events = 0;
    int             err;

    ioh = io_handler_find(fd);
    if (ioh == NULL) {
        err = -ENOENT;
        goto error1;
    }

    if (!io_handler_is_writer_set(ioh)) {
        return -EINVAL;
    }

    events = io_handler_event_get(ioh);
    events &= ~EVENT_WRITE;

    if (events == 0) {
        err = demuxer_delete(fd);
    } else {
        err = demuxer_modify(fd, events);
    }
    if (err) {
        goto error1;
    }

    err = write_handler_remove(ioh);
    if (err) {
        goto error2;
    }

    if (!io_handler_is_set(ioh)) {
        io_handler_free(ioh);
    }

    return 0;

error2:
    if (events == 0) {
        demuxer_add(fd, EVENT_WRITE);
    } else {
        demuxer_modify(fd, events | EVENT_WRITE);
    }
error1:
    return err;
}

static inline void io_handler_post(handler_st *h)
{
    io_ctx_st   *ctx = &io_ctx;

    list_add_tail(&h->list, &ctx->ready_q);
    handler_get(h);
}

static void event_resort(io_event_st *io_events, int num)
{
    io_handler_st   *ioh;
    handler_st      *signal_h = NULL;
    int             signal_fd = signal_handler_fd_get();
    int             fd;
    int             events;

    for (int i = 0; i < num; i++) {
        io_event_get(&io_events[i], &fd, &events);
        ioh = io_handler_find(fd);
        if (ioh == NULL) {
            continue;
        }

        if ((events & EVENT_READ) && io_handler_is_reader_set(ioh)) {
            if (fd == signal_fd) {
                signal_h = ioh->reader;
                if (signal_h != NULL) {
                    handler_get(signal_h);
                }
                continue;
            }
            io_handler_post(ioh->reader);
        }

        if ((events & EVENT_WRITE) && (ioh->writer != NULL)) {
            io_handler_post(ioh->writer);
        }
    }

    if ((signal_h != NULL) && !handler_is_cancelled(signal_h)) {
        handler_dispatch(signal_h);
    }
}

int io_demultiplexing(int timeout)
{
    io_event_st     *io_events = NULL;
    int             num;

    num = demuxer_demultiplexing(timeout, &io_events);
    if ((num > 0) && (io_events != NULL)) {
        event_resort(io_events, num);
    }

    return num;
}

void io_event_transfer(list_st *dst)
{
    io_ctx_st   *ctx = &io_ctx;

    list_splice_tail(&ctx->ready_q, dst);
}

int io_running_state_get(char *buf, int bufsz)
{
    int     len = 0;

    len = snprintf(buf, bufsz, "\n[io]\n");
    len += io_handler_running_state_get(buf+len, bufsz-len);
    len += demuxer_running_state_get(buf+len, bufsz-len);

    return len;
}

