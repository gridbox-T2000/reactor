#include <unistd.h>
#include <sys/eventfd.h>

#include "signal.h"
#include "io.h"


typedef struct saction_ctx_t {
    int         notify_iofd;
    cb_args_st  cb_args;
} saction_ctx_st;


static saction_ctx_st saction_ctx = {
    .notify_iofd = -1,
    .cb_args = { .name = "sigaction" },
};


static void signal_notification_event_cb(int fd, cb_args_st *unused)
{
    (void)unused;

    handler_st  *h;
    uint64_t    event_val;
    ssize_t     nbytes;
    int         signum;

    while (1) {
        nbytes = read(fd, &event_val, sizeof(uint64_t));
        if (nbytes != sizeof(uint64_t)) {
            break;
        }

        signum = (int)event_val;
        h = signal_handler_get(signum);
        if (h != NULL) {
            signal_handler_post(h);
        }
    }
}

static int saction_init(void)
{
    saction_ctx_st  *ctx = &saction_ctx;
    int             evtfd;
    int             err;

    evtfd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (evtfd == -1) {
        err = -errno;
        goto error;
    }

    err = io_reader_add(evtfd, signal_notification_event_cb, &ctx->cb_args);
    if (err) {
        goto error;
    }

    ctx->notify_iofd = evtfd;

    return 0;

error:
    if (evtfd != -1) {
        close(evtfd);
    }

    return err;
}

static int saction_deinit(void)
{
    saction_ctx_st  *ctx = &saction_ctx;
    int             err = 0;

    if (ctx->notify_iofd != -1) {
        err = io_reader_remove(ctx->notify_iofd);
        close(ctx->notify_iofd);
        ctx->notify_iofd = -1;
    }

    return err;
}

static void signal_bookkeeping(int signum)
{
    saction_ctx_st  *ctx = &saction_ctx;
    uint64_t        event_val = signum;
    ssize_t         nbytes;

    nbytes = write(ctx->notify_iofd, &event_val, sizeof(uint64_t));
    if (nbytes != sizeof(uint64_t)) {
        ;
    }
}

static int saction_add(int signum)
{
    struct sigaction    sa;
    int                 err;

    sa.sa_handler = signal_bookkeeping;
    sa.sa_flags = SA_RESTART;

    if (sigfillset(&sa.sa_mask) == -1) {
        err = -errno;
        goto error;
    }

    if (sigaction(signum, &sa, NULL) == -1) {
        err = -errno;
        goto error;
    }

    return 0;

error:
    return err;
}

static int saction_remove(int signum)
{
    struct sigaction    sa;
    int                 err;

    sa.sa_handler = SIG_DFL;
    sa.sa_flags = SA_RESTART;

    if (sigemptyset(&sa.sa_mask) == -1) {
        err = -errno;
        goto error;
    }

    if (sigaction(signum, &sa, NULL) == -1) {
        err = -errno;
        goto error;
    }

    return 0;

error:
    return err;
}

static int saction_fd_get(void)
{
    saction_ctx_st  *ctx = &saction_ctx;

    return ctx->notify_iofd;
}

static int saction_running_state_get(char *buf, int bufsz)
{
    saction_ctx_st  *ctx = &saction_ctx;
    int             len = 0;

    len = snprintf(buf, bufsz, "[sigaction_context]\n");
    len += snprintf(buf+len, bufsz-len, "notify_io_fd = %d\n", ctx->notify_iofd);

    return len;
}

const signal_impl_st sigaction_impl = {
    .name       = "sigaction",
    .init       = saction_init,
    .deinit     = saction_deinit,
    .add        = saction_add,
    .remove     = saction_remove,
    .fd_get     = saction_fd_get,
    .running_state_get = saction_running_state_get,
};

