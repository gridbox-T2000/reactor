#include "io_handler.h"


const io_handler_container_st *containers[] = {
    &io_container_array,
    &io_container_hashtbl,
    NULL,
};

const io_handler_container_st *container = NULL;


int io_handler_container_init(const char *name, int capacity)
{
    const io_handler_container_st   **c;

    container = NULL;
    for (c = containers; *c != NULL; c++) {
        if (strcmp((*c)->name, name) == 0) {
            container = *c;
            break;
        }
    }

    if (container == NULL) {
        return -EINVAL;
    }

    return container->init(capacity);
}

int io_handler_container_deinit(void)
{
    return container->deinit();
}

typedef struct state_args_t {
    char    *buf;
    int     bufsz;
    int     len;
} state_args_st;

static int running_state_get(io_handler_st *ioh, void *data)
{
    state_args_st       *args = (state_args_st*)data;
    int                 len = args->len;
    char                *buf = args->buf + len;
    int                 bufsz = args->bufsz - len;
    handler_st          *h;
    char                *r_name, *w_name;
    int                 r_fd, w_fd;
    action_cb           r_cb, w_cb;
    void                *r_cb_args, *w_cb_args;

    h = ioh->reader;
    r_name = (h != NULL) ? handler_name(h) : NULL;
    r_fd = (h != NULL) ? h->descriptor : -1;
    r_cb = (h != NULL) ? h->cb : NULL;
    r_cb_args = (h != NULL) ? h->cb_args : NULL;

    h = ioh->writer;
    w_name = (h != NULL) ? handler_name(h) : NULL;
    w_fd = (h != NULL) ? h->descriptor : -1;
    w_cb = (h != NULL) ? h->cb : NULL;
    w_cb_args = (h != NULL) ? h->cb_args : NULL;

    len = snprintf(buf, bufsz, "%d = [(%s, %d, %p, %p), (%s, %d, %p, %p)]\n",
                   ioh->fd, r_name, r_fd, (void*)r_cb, r_cb_args,
                   w_name, w_fd, (void*)w_cb, w_cb_args);

    args->len += len;

    return 0;
}

int io_handler_running_state_get(char *buf, int bufsz)
{
    int             len = 0;
    state_args_st   args;

    len = container->running_state_get(buf+len, bufsz-len);
    len += snprintf(buf+len, bufsz-len,
                    "# fd = [(reader_name, fd, callback, args), "
                    "(writer_name, fd, callback, args)]\n");

    args = (state_args_st){ .buf = buf, .bufsz = bufsz, .len = len };
    io_handler_iterate(running_state_get, &args);

    return args.len;
}

io_handler_st* io_handler_alloc(int fd)
{
    io_handler_st   *ioh;

    ioh = malloc(sizeof(io_handler_st));
    if (ioh == NULL) {
        return NULL;
    }

    ioh->fd = fd;
    ioh->reader = NULL;
    ioh->writer = NULL;

    return ioh;
}

void io_handler_free(io_handler_st *ioh)
{
    free(ioh);
}

