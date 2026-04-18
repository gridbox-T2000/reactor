#ifndef __IO_HANDLER_H__
#define __IO_HANDLER_H__

#include "handler.h"


typedef struct io_handler_t {
    int             fd;
    handler_st      *reader;
    handler_st      *writer;
} io_handler_st;

typedef int (*io_handler_iterate_fn)(io_handler_st *ioh, void *data);

typedef struct io_handler_container_t {
    const char *name;
    int (*init)(int capacity);
    int (*deinit)(void);
    int (*add)(io_handler_st *ioh);
    int (*remove)(io_handler_st *ioh);
    io_handler_st*  (*find)(int fd);
    void (*iterate)(io_handler_iterate_fn iterate, void *data);
    int (*running_state_get)(char *buf, int bufsz);
} io_handler_container_st;


extern const io_handler_container_st io_container_array;
extern const io_handler_container_st io_container_hashtbl;
extern const io_handler_container_st *container;


int io_handler_container_init(const char *name, int capacity);
int io_handler_container_deinit(void);

int io_handler_running_state_get(char *buf, int bufsz);

io_handler_st* io_handler_alloc(int fd);
void io_handler_free(io_handler_st *ioh);

static inline int io_handler_is_reader_set(io_handler_st *ioh)
{
    return (ioh->reader != NULL) ? 1 : 0;
}

static inline int io_handler_is_writer_set(io_handler_st *ioh)
{
    return (ioh->writer != NULL) ? 1 : 0;
}

static inline int io_handler_is_set(io_handler_st *ioh)
{
    return io_handler_is_reader_set(ioh) || io_handler_is_writer_set(ioh);
}

static inline io_handler_st* io_handler_find(int fd)
{
    return container->find(fd);
}

static inline int io_handler_add(io_handler_st *ioh)
{
    return container->add(ioh);
}

static inline int io_handler_remove(io_handler_st *ioh)
{
    return container->remove(ioh);
}

static inline void io_handler_iterate(io_handler_iterate_fn iterate, void *data)
{
    container->iterate(iterate, data);
}

#endif  /* __IO_HANDLER_H__ */
