#include "callback.h"


list_st cbh_ready_q = LIST_HEAD_INIT(cbh_ready_q);


int callback_add(action_cb cb, cb_args_st *cb_args)
{
    handler_st  *h;

    h = handler_alloc(HTYPE_CALLBACK, -1, cb, cb_args);
    if (h == NULL) {
        return -ENOMEM;
    }

    list_add_tail(&h->list, &cbh_ready_q);

    return 0;
}

