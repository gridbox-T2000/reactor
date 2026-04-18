#include <fcntl.h>
#include <sys/select.h>

#include "demuxer.h"


typedef struct select_ctx_t {
    int             max_fd;
    fd_set          readers;
    fd_set          writers;
} select_ctx_st;

#define FDSET_BIT_TO_BYTE_NR(fd)    ((fd) + 7 / 8)


static select_ctx_st select_ctx = { .max_fd = -1 };


static inline int select_fd_valid(int fd)
{
    return (fd >= 0 && fd < FD_SETSIZE) ? 1 : 0;
}

static inline int fdset_is_set(fd_set *fdset, int fd)
{
    return FD_ISSET(fd, fdset);
}

static inline void fdset_set(fd_set *fdset, int fd)
{
    FD_SET(fd, fdset);
}

static inline void fdset_clear(fd_set *fdset, int fd)
{
    FD_CLR(fd, fdset);
}

static inline void fdset_reset(fd_set *fdset)
{
    FD_ZERO(fdset);
}

static int select_init(void)
{
    select_ctx_st   *ctx = &select_ctx;

    ctx->max_fd = -1;
    fdset_reset(&ctx->readers);
    fdset_reset(&ctx->writers);

    return 0;
}

static int select_deinit(void)
{
    select_ctx_st   *ctx = &select_ctx;

    ctx->max_fd = -1;
    fdset_reset(&ctx->readers);
    fdset_reset(&ctx->writers);

    return 0;
}

static int select_add(int fd, int events)
{
    select_ctx_st   *ctx = &select_ctx;

    if (!select_fd_valid(fd)) {
        return -ERANGE;
    }

    if (events & EVENT_READ) {
        fdset_set(&ctx->readers, fd);
    }

    if (events & EVENT_WRITE) {
        fdset_set(&ctx->writers, fd);
    }

    if (events & (EVENT_READ | EVENT_WRITE)) {
        if (ctx->max_fd < fd) {
            ctx->max_fd = fd;
        }
    }

    return 0;
}

static inline int event_get(int fd)
{
    select_ctx_st   *ctx = &select_ctx;
    int             events = 0;

    if (fdset_is_set(&ctx->readers, fd)) {
        events |= EVENT_READ;
    }

    if (fdset_is_set(&ctx->writers, fd)) {
        events |= EVENT_WRITE;
    }

    return events;
}

static int select_delete(int fd)
{
    select_ctx_st   *ctx = &select_ctx;

    if (!select_fd_valid(fd)) {
        return -ERANGE;
    }

    fdset_clear(&ctx->readers, fd);
    fdset_clear(&ctx->writers, fd);

    if (ctx->max_fd == fd) {
        do {
            fd--;
        } while ((fd >= 0) && (event_get(fd) != 0));

        ctx->max_fd = fd;
    }

    return 0;
}

static int select_modify(int fd, int events)
{
    select_ctx_st   *ctx = &select_ctx;

    if (!select_fd_valid(fd)) {
        return -ERANGE;
    }

    if (events & EVENT_READ) {
        if (!fdset_is_set(&ctx->readers, fd)) {
            fdset_set(&ctx->readers, fd);
        }
    } else {
        if (fdset_is_set(&ctx->readers, fd)) {
            fdset_clear(&ctx->readers, fd);
        }
    }

    if (events & EVENT_WRITE) {
        if (!fdset_is_set(&ctx->writers, fd)) {
            fdset_set(&ctx->writers, fd);
        }
    } else {
        if (fdset_is_set(&ctx->writers, fd)) {
            fdset_clear(&ctx->writers, fd);
        }
    }

    return 0;
}

static inline void msecond_to_timeval(int msec, struct timeval *tv)
{
    if (msec == 0) {
        tv->tv_sec = 0;
        tv->tv_usec = 0;
    } else {
        tv->tv_sec = msec / 1000;
        tv->tv_usec = (msec % 1000) * 1000;
    }
}

static int available_fd_post(int nfds, fd_set *readfds, fd_set *writefds, int *event_detected)
{
    int             nready = 0;
    int             processed = 0;
    int             events;

    for (int fd = 0; fd < nfds; fd++) {
        events = 0;

        if (fdset_is_set(readfds, fd)) {
            events |= EVENT_READ;
            processed++;
        }

        if (fdset_is_set(writefds, fd)) {
            events |= EVENT_WRITE;
            processed++;
        }

        if (events == 0) {
            continue;
        }

        nready++;
        io_event_save(fd, events);
    }

    *event_detected = processed;

    return nready;
}

static void fdset_repair(void)
{
    select_ctx_st   *ctx = &select_ctx;
    int             max_fd = ctx->max_fd;

    for (int fd = max_fd; fd >= 0; fd--) {
        if (event_get(fd) == 0) {
            continue;
        }

        /* Invalid fd checking */
        if (fcntl(fd, F_GETFD) == -1) {
            select_delete(fd);
        }
    }
}

static int select_demultiplexing(int milliseconds)
{
    select_ctx_st   *ctx = &select_ctx;
    struct timeval  timeout;
    struct timeval  *ptv = &timeout;
    fd_set          readfds;
    fd_set          writefds;
    size_t          nbytes = 0;
    int             nfds = ctx->max_fd + 1;
    int             n_available = 0;
    int             event_detected = 0;
    int             nready = 0;

    nbytes = FDSET_BIT_TO_BYTE_NR(nfds);
    memcpy(&readfds, &ctx->readers, nbytes);
    memcpy(&writefds, &ctx->writers, nbytes);

    if (milliseconds < 0) {
        ptv = NULL;
    } else {
        msecond_to_timeval(milliseconds, ptv);
    }

    do {
        n_available = select(nfds, &readfds, &writefds, NULL, ptv);
    } while (n_available == -1 && errno == EINTR);

    if (n_available < 0) {
        return -1;
    } else if (n_available == 0) {
        return 0;
    }
    /* Below implies else:  n_available > 0 */

    nready = available_fd_post(nfds, &readfds, &writefds, &event_detected);
    if (event_detected != n_available) {
        fdset_repair();
    }

    return nready;
}

static int select_running_state_get(char *buf, int bufsz)
{
    select_ctx_st   *ctx = &select_ctx;
    int             nfds = ctx->max_fd + 1;
    int             len;

    len = snprintf(buf, bufsz, "[select_demuxer]\n");
    len += snprintf(buf+len, bufsz-len, "max fd = %d\n", ctx->max_fd);
    len += snprintf(buf+len, bufsz-len, "#fd = (read, write)\n");

    for (int fd = 0; fd < nfds; fd++) {
        if (!fdset_is_set(&ctx->readers, fd) &&
            !fdset_is_set(&ctx->writers, fd)) {
            continue;
        }

        len += snprintf(buf+len, bufsz-len, "%d = (%d, %d)\n",
                        fd, fdset_is_set(&ctx->readers, fd),
                        fdset_is_set(&ctx->writers, fd));
    }

    return len;
}

const demuxer_ops_st select_demuxer = {
    .name           = "select",
    .init           = select_init,
    .deinit         = select_deinit,
    .add            = select_add,
    .delete         = select_delete,
    .modify         = select_modify,
    .demultiplexing = select_demultiplexing,
    .running_state_get  = select_running_state_get,
};

