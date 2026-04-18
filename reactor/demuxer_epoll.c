#include <unistd.h>
#include <fcntl.h>
#include <sys/epoll.h>

#include "demuxer.h"


typedef struct epoll_ctx_t {
    int     epfd;
    int     nfds;
} epoll_ctx_st;


static epoll_ctx_st epoll_ctx = { .epfd = -1, .nfds = 0 };


static int epoll_init(void)
{
    epoll_ctx_st    *ctx = &epoll_ctx;
    int             epfd;
    int             err = 0;

    epfd = epoll_create1(0);
    if (epfd != -1) {
        ctx->epfd = epfd;
        ctx->nfds = 0;
    } else {
        err = -errno;
    }

    return err;
}

static int epoll_deinit(void)
{
    epoll_ctx_st    *ctx = &epoll_ctx;

    if (ctx->epfd > -1) {
        close(ctx->epfd);
        ctx->epfd = -1;
    }

    ctx->nfds = 0;

    return 0;
}

static int epoll_add(int fd, int events)
{
    epoll_ctx_st        *ctx = &epoll_ctx;
    int                 epfd = ctx->epfd;
    struct epoll_event  ev = {.events = 0, .data.fd = fd };
    int                 err = 0;

    if (events & EVENT_READ) {
        ev.events |= EPOLLIN;
    }

    if (events & EVENT_WRITE) {
        ev.events |= EPOLLOUT;
    }

    if (epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev) != -1) {
        ctx->nfds++;
    } else {
        err = -errno;
    }

    return err;
}

static int epoll_delete(int fd)
{
    epoll_ctx_st    *ctx = &epoll_ctx;
    int             epfd = ctx->epfd;
    int             err = 0;

    if (epoll_ctl(epfd, EPOLL_CTL_DEL, fd, NULL) != -1) {
        ctx->nfds--;
    } else {
        err = -errno;
    }

    return err;
}

static int epoll_modify(int fd, int events)
{
    epoll_ctx_st        *ctx = &epoll_ctx;
    int                 epfd = ctx->epfd;
    struct epoll_event  ev = {.events = 0, .data.fd = fd };
    int                 err = 0;

    if (events & EVENT_READ) {
        ev.events |= EPOLLIN;
    }

    if (events & EVENT_WRITE) {
        ev.events |= EPOLLOUT;
    }

    if (epoll_ctl(epfd, EPOLL_CTL_MOD, fd, &ev) == -1) {
        err = -errno;
    }

    return err;
}

static int available_fd_post(struct epoll_event *ep_events, int num, int *event_detected)
{
    int                 processed = 0;
    int                 events;
    struct epoll_event  *ev;
    int                 fd;

    for (int i = 0; i < num; i++) {
        events = 0;

        ev = ep_events + i;
        fd = ev->data.fd;

        if (ev->events & (EPOLLIN | EPOLLERR | EPOLLHUP)) {
            events |= EVENT_READ;
        }

        if (ev->events & (EPOLLOUT | EPOLLERR | EPOLLHUP)) {
            events |= EVENT_WRITE;
        }

        if (events == 0) {
            continue;
        }

        processed++;
        io_event_save(fd, events);
    }

    *event_detected = processed;

    return processed;
}

static void fdset_repair(struct epoll_event *ee_array, int num)
{
    int     fd;

    for (int i = 0; i < num; i++) {
        fd = ee_array[i].data.fd;

        /* Invalid fd checking */
        if (fcntl(fd, F_GETFD) == -1) {
            epoll_delete(fd);
        }
    }
}

static int epoll_demultiplexing(int milliseconds)
{
    epoll_ctx_st        *ctx = &epoll_ctx;
    int                 epfd = ctx->epfd;
    int                 ep_size = ctx->nfds + 1;
    struct epoll_event  ep_events[ep_size];
    int                 n_available = 0;
    int                 event_detected = 0;
    int                 nready = 0;
    int                 timeout;
    int                 retry = 3;

    timeout = milliseconds >= 0 ? milliseconds : -1;

    do {
        n_available = epoll_wait(epfd, ep_events, ep_size, timeout);
    } while (n_available == -1 && errno == EINTR && (retry-- > 0));

    if (n_available < 0) {
        return -1;
    } else if (n_available == 0) {
        return 0;
    }
    /* Below implies else:  n_available > 0 */

    nready = available_fd_post(ep_events, n_available, &event_detected);
    if (event_detected != n_available) {
        fdset_repair(ep_events, n_available);
    }

    return nready;
}

static int epoll_running_state_get(char *buf, int bufsz)
{
    epoll_ctx_st    *ctx = &epoll_ctx;
    int             len;

    len = snprintf(buf, bufsz, "[epoll_demuxer]\n");
    len += snprintf(buf+len, bufsz-len, "epoll fd = %d\n", ctx->epfd);
    len += snprintf(buf+len, bufsz-len, "amount of fd = %d\n", ctx->epfd);

    return len;
}

const demuxer_ops_st epoll_demuxer = {
    .name           = "epoll",
    .init           = epoll_init,
    .deinit         = epoll_deinit,
    .add            = epoll_add,
    .delete         = epoll_delete,
    .modify         = epoll_modify,
    .demultiplexing = epoll_demultiplexing,
    .running_state_get  = epoll_running_state_get,
};

