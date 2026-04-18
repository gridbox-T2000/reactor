#include <unistd.h>
#include <sys/signalfd.h>

#include "signal.h"
#include "io.h"


typedef struct sfd_ctx_t {
    sigset_t    signal_set;
    int         signal_iofd;
    cb_args_st  cb_args;
} sfd_ctx_st;


static sfd_ctx_st sfd_ctx = {
    .signal_iofd = -1,
    .cb_args = { .name = "signalfd" },
};


static void signal_io_event_cb(int fd, cb_args_st *unused)
{
    (void)unused;

    struct signalfd_siginfo fdsi;
    handler_st              *h;
    ssize_t                 nbytes;
    int                     signum;

    while (1) {
        nbytes = read(fd, &fdsi, sizeof(struct signalfd_siginfo));
        if (nbytes != sizeof(struct signalfd_siginfo)) {
            break;
        }

        signum = fdsi.ssi_signo;
        h = signal_handler_get(signum);
        if (h != NULL) {
            signal_handler_post(h);
        }
    }
}

static int sfd_init(void)
{
    sfd_ctx_st  *ctx = &sfd_ctx;
    int         sigfd = -1;
    int         err;

    sigemptyset(&ctx->signal_set);

    sigfd = signalfd(-1, &ctx->signal_set, SFD_NONBLOCK | SFD_CLOEXEC);
    if (sigfd == -1) {
        err = -errno;
        goto error;
    }

    err = io_reader_add(sigfd, signal_io_event_cb, &ctx->cb_args);
    if (err) {
        goto error;
    }

    ctx->signal_iofd = sigfd;

    return 0;

error:
    if (sigfd != -1) {
        close(sigfd);
    }

    return err;
}

static int sfd_deinit(void)
{
    sfd_ctx_st  *ctx = &sfd_ctx;
    int         err = 0;

    if (ctx->signal_iofd != -1) {
        err = io_reader_remove(ctx->signal_iofd);
        close(ctx->signal_iofd);
        ctx->signal_iofd = -1;
    }

    return err;
}

static int sfd_add(int signum)
{
    sfd_ctx_st  *ctx = &sfd_ctx;
    sigset_t    *sigset = &ctx->signal_set;
    int         sigfd = ctx->signal_iofd;
    sigset_t    newset;
    int         added = 0;
    int         blocked = 0;
    int         err;

    if (sigemptyset(&newset) == -1) {
        err = -errno;
        goto error;
    }

    if (sigaddset(&newset, signum) == -1) {
        err = -errno;
        goto error;
    }

    if (sigaddset(sigset, signum) == -1) {
        err = -errno;
        goto error;
    }

    added = 1;

    /* Block signals so that they aren't handled
       according to their default dispositions */
    if (sigprocmask(SIG_BLOCK, &newset, NULL) == -1) {
        err = -errno;
        goto error;
    }
    blocked = 1;

    if (signalfd(sigfd, sigset, 0) == -1) {
        err = -errno;
        goto error;
    }

    return 0;

error:
    if (added) {
        sigdelset(sigset, signum);
    }

    if (blocked) {
        sigprocmask(SIG_UNBLOCK, &newset, NULL);
    }


    return err;
}

static int sfd_remove(int signum)
{
    sfd_ctx_st  *ctx = &sfd_ctx;
    sigset_t    *sigset = &ctx->signal_set;
    int         sigfd = ctx->signal_iofd;
    sigset_t    newset;
    sigset_t    oldset;
    int         rc;
    int         err;

    rc = sigismember(sigset, signum);
    if (rc <= 0) {
        err = (rc == 0) ? -ENOENT : -errno;
        goto error1;
    }

    if (sigemptyset(&newset) == -1) {
        err = -errno;
        goto error1;
    }

    if (sigaddset(&newset, signum) == -1) {
        err = -errno;
        goto error1;
    }

    /* Unblock signals */
    if (sigprocmask(SIG_UNBLOCK, &newset, &oldset) == -1) {
        err = -errno;
        goto error1;
    }

    if (sigdelset(sigset, signum) == -1) {
        err = -errno;
        goto error2;
    }

    if (signalfd(sigfd, sigset, 0) == -1) {
        err = -errno;
        goto error3;
    }

    return 0;

error3:
    sigaddset(sigset, signum);
error2:
    sigprocmask(SIG_BLOCK, &oldset, NULL);
error1:

    return err;
}

static int sfd_fd_get(void)
{
    sfd_ctx_st  *ctx = &sfd_ctx;

    return ctx->signal_iofd;
}

static int sfd_running_state_get(char *buf, int bufsz)
{
    sfd_ctx_st  *ctx = &sfd_ctx;
    int         len = 0;

    len = snprintf(buf, bufsz, "[sfd_context]\n");
    len += snprintf(buf+len, bufsz-len, "signal_io_fd = %d\n", ctx->signal_iofd);

    for (int i = 1; i < NSIG; i++) {
        if (!sigismember(&ctx->signal_set, i)) {
            continue;
        }

        len += snprintf(buf+len, bufsz-len, "segnal_set[%d] = 1\n", i);
    }

    return len;
}

const signal_impl_st signalfd_impl = {
    .name       = "signalfd",
    .init       = sfd_init,
    .deinit     = sfd_deinit,
    .add        = sfd_add,
    .remove     = sfd_remove,
    .fd_get     = sfd_fd_get,
    .running_state_get = sfd_running_state_get,
};

