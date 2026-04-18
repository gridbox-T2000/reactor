#ifndef __REACTOR_H__
#define __REACTOR_H__

#include <signal.h>


#define IO_DEMUXER_SELECT       "select"
#define IO_DEMUXER_EPOLL        "epoll"

#define IO_CONTAINER_ARRAY      "array"
#define IO_CONTAINER_HASHTABLE  "hashtable"

#define IO_CAPACITY             64

#define SIGNAL_EVENT_SIGACTION  "sigaction"
#define SIGNAL_EVENT_SIGNALFD   "signalfd"

#define TIMER_SCHEME_ARRAY      "array"
#define TIMER_SCHEME_MINHEAP    "minheap"

#define TIMER_CAPACITY          64

#define REACTOR_STATE_IO        0x01
#define REACTOR_STATE_SIGNAL    0x02
#define REACTOR_STATE_TIMER     0x04
#define REACTOR_STATE_ALL       (REACTOR_STATE_IO       | \
                                 REACTOR_STATE_SIGNAL   | \
                                 REACTOR_STATE_TIMER)


typedef struct cb_args_t {
    char    *name;
} cb_args_st;

typedef void (*action_cb)(int hdesc, cb_args_st *args);

int reactor_init(const char *io_demuxer, const char *io_container, int io_capacity,
                 const char *signal_event_name,
                 const char *timer_scheme, int timer_capacity);
static inline int reactor_init_default(void)
{
    return reactor_init(IO_DEMUXER_SELECT, IO_CONTAINER_ARRAY, IO_CAPACITY,
                        SIGNAL_EVENT_SIGNALFD,
                        TIMER_SCHEME_ARRAY, TIMER_CAPACITY);
}

int reactor_deinit(void);

void reactor_stop(void);

int reactor_reader_add(int fd, action_cb cb, cb_args_st *cb_args);
int reactor_reader_remove(int fd);

int reactor_writer_add(int fd, action_cb cb, cb_args_st *cb_args);
int reactor_writer_remove(int fd);

int reactor_timer_add(int timeout, int repeat, action_cb cb, cb_args_st *cb_args);
int reactor_timer_remove(int timerid);

int reactor_signal_add(int signum, action_cb cb, cb_args_st *cb_args);
int reactor_signal_remove(int signum);

int reactor_callback_add(action_cb cb, cb_args_st *cb_args);

int reactor_event_loop(void);

int reactor_running_state_get(int flags, char *buf, int bufsz);

#endif /* __REACTOR_H__ */

