#ifndef __DEMUXER_H__
#define __DEMUXER_H__

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>


typedef struct demuxer_ops_t {
    const char *name;
    int (*init)(void);
    int (*deinit)(void);
    int (*add)(int fd, int events);
    int (*delete)(int fd);
    int (*modify)(int fd, int events);
    int (*demultiplexing)(int milliseconds);
    int (*running_state_get)(char *buf, int bufsz);
} demuxer_ops_st;

typedef unsigned int io_event_st;

typedef struct io_event_ready_t {
    int             capacity;
    int             growth;
    int             len;
    io_event_st     *array;
} io_event_ready_st;

typedef struct demuxer_ctx_t {
    const demuxer_ops_st    *demuxer;
    io_event_ready_st       ready;
} demuxer_ctx_st;

#define EVENT_READ                  0x1
#define EVENT_WRITE                 0x2

#define MAX_DEMULTIPLEXING_TIMEOUT  (24 * 3600)


extern const demuxer_ops_st select_demuxer;
extern const demuxer_ops_st epoll_demuxer;
extern demuxer_ctx_st demuxer_ctx;


int io_event_save(int fd, int events);

static inline void io_event_clear(void)
{
    io_event_ready_st   *ready = &demuxer_ctx.ready;

    ready->len = 0;
}

static inline void io_event_ready_get(io_event_st **readies, int *num)
{
    io_event_ready_st   *ready = &demuxer_ctx.ready;

    *readies = ready->array;
    *num = ready->len;
}


int demuxer_init(const char *name, int capacity);
int demuxer_deinit(void);

int demuxer_running_state_get(char *buf, int bufsz);

static inline int demuxer_add(int fd, int events)
{
    return demuxer_ctx.demuxer->add(fd, events);
}

static inline int demuxer_delete(int fd)
{
    return demuxer_ctx.demuxer->delete(fd);
}

static inline int demuxer_modify(int fd, int events)
{
    return demuxer_ctx.demuxer->modify(fd, events);
}

static inline int demuxer_demultiplexing(int timeout, io_event_st **ready)
{
    int     rc;
    int     num = 0;

    io_event_clear();
    rc = demuxer_ctx.demuxer->demultiplexing(timeout);
    if (rc < 0) {
        *ready = NULL;
        return rc;
    }

    io_event_ready_get(ready, &num);

    return num;
}

static inline void io_event_get(io_event_st *io_ev, int *fd, int *events)
{
    *fd = (*io_ev) & 0x3FFFFFFF;
    *events = ((*io_ev) >> 30);//& 0xC0000000;
}

#endif  /* __DEMUXER_H__ */
