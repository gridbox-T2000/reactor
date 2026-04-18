#ifndef __HANDLER_H__
#define __HANDLER_H__

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <assert.h>

#include "list.h"
#include "reactor.h"


typedef enum htype_e {
    HTYPE_IO_READER = 1,
    HTYPE_IO_WRITER = 2,
    HTYPE_TIMER     = 3,
    HTYPE_SIGNAL    = 4,
    HTYPE_CALLBACK  = 5,
} htype_en;

typedef struct handler_t {
    int         type;
    int         descriptor;
    short       cancelled;
    short       refcnt;
    action_cb   cb;
    cb_args_st  *cb_args;
    list_st     list;
} handler_st;


handler_st* handler_alloc(htype_en htype, int desc, action_cb cb, cb_args_st *cb_args);
void handler_free(handler_st *h);

static inline char* handler_name(handler_st *h)
{
    cb_args_st  *arg = h->cb_args;

    return (arg != NULL && arg->name != NULL) ? arg->name : NULL;
}

static inline void handler_get(handler_st *h)
{
    assert(h != NULL);
    assert(h->refcnt > 0);
    h->refcnt += 1;
}

static inline void handler_put(handler_st *h)
{
    assert(h != NULL);
    assert(h->refcnt > 0);
    h->refcnt -= 1;
    if (h->refcnt <= 0) {
        handler_free(h);
    }
}

static inline void handler_cancel(handler_st *h)
{
    h->cancelled = 1;
}

static inline int handler_is_cancelled(handler_st *h)
{
    return h->cancelled ? 1 : 0;
}

static inline void handler_dispatch(handler_st *h)
{
    assert(h != NULL);
    assert(h->cb != NULL);
    h->cb(h->descriptor, h->cb_args);
    handler_put(h);
}

#endif  /* __HANDLER_H__ */
