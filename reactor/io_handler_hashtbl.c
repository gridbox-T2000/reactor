#include "io_handler.h"
#include "hashtable.h"


static hashtbl_st *io_hashtbl = NULL;


static int io_hashtbl_init(int capacity)
{
    hashtbl_st  *ht;
    int         err = 0;

    ht = hashtbl_create(capacity);
    if (ht == NULL) {
        err = -ENOMEM;
        goto out;
    }

    io_hashtbl = ht;

out:
    return err;
}

static int io_hashtbl_deinit(void)
{
    hashtbl_st  *ht = io_hashtbl;

    if (ht != NULL) {
        hashtbl_destroy(ht);
        io_hashtbl = NULL;
    }

    return 0;
}

static int io_hashtbl_add(io_handler_st *ioh)
{
    hashtbl_st  *ht = io_hashtbl;

    return hashtbl_item_insert(ht, ioh->fd, ioh);
}

static int io_hashtbl_remove(io_handler_st *ioh)
{
    hashtbl_st  *ht = io_hashtbl;

    return hashtbl_item_delete(ht, ioh->fd);
}

static io_handler_st* io_hashtbl_find(int fd)
{
    hashtbl_st  *ht = io_hashtbl;

    return (io_handler_st*)hashtbl_item_find(ht, fd);
}

typedef struct iterate_args_t {
    io_handler_iterate_fn   iterate;
    void                    *data;
} iterate_args_st;

static int hashtbl_iterate(void *item, void *data)
{
    io_handler_st       *ioh = (io_handler_st*)item;
    iterate_args_st     *args = (iterate_args_st*)data;

    return args->iterate(ioh, args->data);
}

void io_hashtbl_iterate(io_handler_iterate_fn iterate, void *data)
{
    hashtbl_st          *ht = io_hashtbl;
    iterate_args_st     args = { .iterate = iterate, .data = data };

    hashtbl_item_iterate(ht, hashtbl_iterate, &args);
}

int io_hashtbl_running_state_get(char *buf, int bufsz)
{
    hashtbl_st  *ht = io_hashtbl;
    int         len = 0;

    len += snprintf(buf+len, bufsz-len, "[io_handler_hashtable]\n");
    len += snprintf(buf+len, bufsz-len,
                    "bucket size = %d\nbucket mask = %d\nbuckets = %p\n",
                    ht->bucket_size, ht->bucket_mask, ht->buckets);

    return len;
}

const io_handler_container_st io_container_hashtbl = {
    .name               = "hashtable",
    .init               = io_hashtbl_init,
    .deinit             = io_hashtbl_deinit,
    .add                = io_hashtbl_add,
    .remove             = io_hashtbl_remove,
    .find               = io_hashtbl_find,
    .iterate            = io_hashtbl_iterate,
    .running_state_get  = io_hashtbl_running_state_get,
};

