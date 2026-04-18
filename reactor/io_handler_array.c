#include "io_handler.h"
#include "darray.h"


#define IO_DEFAULT_SIZE     64


static darray_st *io_array = NULL;


static int io_array_init(int capacity)
{
    darray_st   *da;
    int         growth = IO_DEFAULT_SIZE;
    int         err = 0;

    da = darray_create(capacity, growth);
    if (da == NULL) {
        err = -ENOMEM;
        goto out;
    }

    io_array = da;

out:
    return err;
}

static int io_array_deinit(void)
{
    darray_st   *da = io_array;

    if (da != NULL) {
        darray_destroy(da);
        io_array = NULL;
    }

    return 0;
}

static int io_array_add(io_handler_st *ioh)
{
    darray_st   *da = io_array;

    return darray_elem_add(da, (void*)ioh);
}

static int io_array_remove(io_handler_st *ioh)
{
    darray_st   *da = io_array;

    return darray_elem_remove(da, (void*)ioh);
}

static int cmp(void *elem, void *data)
{
    io_handler_st   *ioh = (io_handler_st*)elem;
    int             fd = *(int*)data;

    return (ioh->fd == fd) ? 0 : 1;
}

static io_handler_st* io_array_find(int fd)
{
    darray_st   *da = io_array;

    return (io_handler_st*)darray_elem_find(da, cmp, &fd);
}

typedef struct iterate_args_t {
    io_handler_iterate_fn   iterate;
    void                    *data;
} iterate_args_st;

static int iterator(void *elem, void *data)
{
    io_handler_st       *ioh = (io_handler_st*)elem;
    iterate_args_st     *args = (iterate_args_st*)data;

    return args->iterate(ioh, args->data);
}

static void io_array_iterate(io_handler_iterate_fn iterate, void *data)
{
    darray_st       *da = io_array;
    iterate_args_st args = { .iterate = iterate, .data = data };

    darray_elem_iterate(da, iterator, &args);
}

static int io_array_running_state_get(char *buf, int bufsz)
{
    darray_st   *da = io_array;
    int         len = 0;

    len += snprintf(buf+len, bufsz-len, "[io_handler_array]\n");
    len += snprintf(buf+len, bufsz-len,
                    "capacity = %d\ngrowth = %d\nlen = %d\nelems = %p\n",
                    da->capacity, da->growth, da->len, da->elems);

    return len;
}

const io_handler_container_st io_container_array = {
    .name               = "array",
    .init               = io_array_init,
    .deinit             = io_array_deinit,
    .add                = io_array_add,
    .remove             = io_array_remove,
    .find               = io_array_find,
    .iterate            = io_array_iterate,
    .running_state_get  = io_array_running_state_get,
};

