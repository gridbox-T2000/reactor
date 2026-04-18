#ifndef __CALLBACK_H__
#define __CALLBACK_H__

#include "handler.h"


extern list_st cbh_ready_q;


int callback_add(action_cb cb, cb_args_st *cb_args);

static inline int callback_empty(void)
{
    return list_empty(&cbh_ready_q);
}

static inline void callback_event_transfer(list_st *dst)
{
    list_splice_tail(&cbh_ready_q, dst);
}

#endif  /* __CALLBACK_H__ */
