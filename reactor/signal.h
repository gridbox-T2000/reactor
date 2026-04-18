#ifndef __SIGNAL_H__
#define __SIGNAL_H__

#include <signal.h>

#include "handler.h"


typedef struct signal_impl_t {
    const char *name;
    int (*init)(void);
    int (*deinit)(void);
    int (*add)(int signum);
    int (*remove)(int signum);
    int (*fd_get)(void);
    int (*running_state_get)(char *buf, int bufsz);
} signal_impl_st;


extern const char * const sys_siglist[];

extern const signal_impl_st sigaction_impl;
extern const signal_impl_st signalfd_impl;


int signal_init(const char *name);
int signal_deinit(void);

int signal_add(int signum, action_cb cb, cb_args_st *cb_args);
int signal_remove(int signum);

void signal_handler_post(handler_st *h);

handler_st* signal_handler_get(int signum);

int signal_handler_fd_get(void);

void signal_event_transfer(list_st *dst);

int signal_running_state_get(char *buf, int bufsz);

#endif  /* __SIGNAL_H__ */
