#include "handler.h"


handler_st* handler_alloc(htype_en htype, int desc, action_cb cb, cb_args_st *cb_args)
{
    handler_st  *h;

    h = malloc(sizeof(handler_st));
    if (h == NULL) {
        return NULL;
    }

    h->type = htype;
    h->descriptor = desc;
    h->cancelled = 0;
    h->refcnt = 1;
    h->cb = cb;
    h->cb_args = cb_args;
    list_init(&h->list);

    return h;
}

void handler_free(handler_st *h)
{
    free(h);
}

