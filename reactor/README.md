# Introduction
The libreactor is a simple event loop library that facilitates application
development on embedded Linux system.
An event loop library usually handles the following event types:
 - IO event, such as socket events, filesystem events
 - timer event
 - signal event, like SIGINT, SIGTERM
 - callback which defers a function invocation to the next round of loop
The monitoring and dispatching of those events are application-independent.

## APIs
This library provides simple APIs for those event types, making it easy to understand and use.
**Initialization** and **Destroy**:
~~~c
int reactor_init(const char *io_demuxer, const char *io_container, int io_capacity,
                 const char *signal_event_name,
                 const char *timer_scheme, int timer_capacity)
~~~
`int reactor_init(const char *io_demuxer, const char *io_container, int io_capacity, const char *signal_event_name, const char *timer_scheme, int timer_capacity)`
 - `io_demuxer`: the way of IO multiplexing, choose `IO_DEMUXER_SELECT` (*select*)  or `IO_DEMUXER_EPOLL` (*epoll*)
 - `io_container`: the way how IO handlers are saved, choose `IO_CONTAINER_ARRAY` (*array*) or `IO_CONTAINER_HASHTABLE` (*hashtable*)
 - `io_capacity`: max number of IO handlers to support
 - `signal_event_name`: the way how signals are installed, choose `SIGNAL_EVENT_SIGACTION` (*sigaction*) or `SIGNAL_EVENT_SIGNALFD` (*signalfd*)
 - `timer_scheme`: the way how timers are organized, choose `TIMER_SCHEME_ARRAY` (*array*) or `TIMER_SCHEME_MINHEAP` (*minheap*)
 - `timer_capacity`: max number of timer to support

`int reactor_init_default(int io_capacity, int timer_capacity)`
This API is a simple variant of `reactor_init`, which defaultly uses:
 - `IO_DEMUXER_SELECT` and `IO_CONTAINER_ARRAY` whose capacity can be set to `IO_CAPACITY` (**64**)
 - `SIGNAL_EVENT_SIGNALFD`
 - `TIMER_SCHEME_ARRAY` whose capacity can be set to `TIMER_CAPACITY` (**64**)

`void reactor_stop(void)`
The loop can be stopped in a event handling fuction.

`int reactor_deinit(void)`
The API deinitializes the internal backends and releases their infrastructure.
It is intended to be called after the event loop terminates and after the
application has removed active IO handlers, timers, and signal handlers.

**IO events**:
`int reactor_reader_add(int fd, action_cb cb, cb_args_st *cb_args)`
`int reactor_reader_remove(int fd)`
`int reactor_writer_add(int fd, action_cb cb, cb_args_st *cb_args)`
`int reactor_writer_remove(int fd)`
 - `cb`: IO handling function which is defined as `void (*action_cb)(int fd, void *args)`
 - `cb_args`: parameter of the handling function, it contains one `name` field for debugging
The IO read and write events are separated, even for a same `fd`.

**Timer events**:
`int reactor_timer_add(int timeout, int repeat, action_cb cb, cb_args_st *cb_args)`
`int reactor_timer_remove(int timerid)`
 - `timeout`: timer expiry interval in millisecond
 - `repeat`: repeat interval in millisecond; if greater than zero, the timer is rescheduled after each expiry using this interval, otherwise it is a one-shot timer
 - `cb`: timer handling function
 - `cb_args`: parameter of the handling function

Examples:
 - `reactor_timer_add(5000, 0, cb, args)` creates a one-shot timer that fires once after 5 seconds
 - `reactor_timer_add(5000, 5000, cb, args)` creates a periodic timer that fires every 5 seconds

**Signal events**:
`int reactor_signal_add(int signum, action_cb cb, cb_args_st *cb_args)`
`int reactor_signal_remove(int signum)`
 - `signum`: signal number, such as `SIGTERM`
 - `cb`: signal handling function
 - `cb_args`: parameter of the handling function
`SIGNAL_EVENT_SIGNALFD` is the recommended backend on Linux and is also the
default used by `reactor_init_default()`. `SIGNAL_EVENT_SIGACTION` is available
as an alternative backend.

**Callbacks**:
`int reactor_callback_add(action_cb cb, cb_args_st *cb_args)`
 - `cb`: callback handling function
 - `cb_args`: parameter of the callback function

**Debug**:
`int reactor_running_state_get(int flags, char *buf, int bufsz)`
 - `flags`: choose `REACTOR_STATE_IO`, `REACTOR_STATE_SIGNAL`, `REACTOR_STATE_TIMER` or `REACTOR_STATE_ALL` (the former three can be ORed)
 - `buf`: buffer to save the internal running state information
 - `bufsz`: size of `buf`

**Loop**:
`int reactor_event_loop(void)`
This APIs starts the event loop. Before calling it, the initialization must be
done first. And it's better to call `reactor_deinit` after it.
It returns `0` on normal termination. If the underlying IO demultiplexing
backend reports an internal failure, the loop stops and a negative error number
(`-errno`) is returned.

For the APIs returning a value, zero means success, while a negative error number
(`-errno`) mean failure.

# Implementation
The IO, timer and signal event types are implemented in a same pattern in order
to support different low-level APIs. This pattern is object-oriented.

## IO demuxer
IO multiplexing API `select` is widely supported by different operating systems,
while `epoll` has a better performance.
This library supports both of them by abstracting a middle layer which defines
a operation structure. Each of the demuxers implements the functions specified
in the structure.
~~~c
typedef struct demuxer_ops_t {
    const char *name;
    int (*init)(void);
    int (*deinit)(void);
    int (*add)(int fd, int events);
    int (*delete)(int fd);
    int (*modify)(int fd, int events);
    int (*demultiplexing)(int milliseconds);
    int (*running_state_get)(char *buf, int bufsz);
} demuxer_ops_st;
~~~
The related files are:
 - demuxer.h / demuxer.c
 - demuxer_select.c
 - demuxer_epoll.c

## Handler
The cost of the simple APIs is the internal heavy data structures creation.
When an event is added, a `handler_st` structure is created by calling `malloc`.
The structure is defined as below:
~~~c
typedef struct handler_t {
    int         type;       // IO reader/writer, timer, signal, callback
    int         descriptor; // fd or timerid, -1 for callback
    short       cancelled;  // remove is performed
    short       refcnt;     // can't be freed until zero
    action_cb   cb;
    cb_args_st  *cb_args;
    list_st     list;
} handler_st;
~~~
Its organization can be determined by the user when calling `reactor_init`.
However, only IO and timer handler's organization can be set.
Usually, dynamic array is suggested if the number of the corresponding handle
is less than 100. If the actual number of the hanlders addes is greater than
the capacity set, the daynamic array will grow its size by 64 each time.

For IO handler, it can also be organizated by hash table. So, large number of
handlers can be supported with better performace.

For timer handler, min-heap can be choosed for better performace.

Like, **IO demuxer**, supporting different organization implementations is
abstracting a middle layer which defines specified functions in operation
structure.
The definition for IO handler operation is:
~~~c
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
~~~

The definition for timer handler operation is:
~~~c
typedef struct timer_scheme_t {
    const char *name;
    int (*init)(int capacity);
    int (*deinit)(void);
    int (*insert)(timer_handler_st *tmh);
    int (*delete)(timer_handler_st *tmh);
    timer_handler_st* (*find)(int timerid);
    int (*counter_get)(void);
    int (*min_timeout_get)(void);
    void (*iterate)(timer_handler_iterate_fn iterate, void *data);
    int (*gather)(time_t *cur_time);
    int (*running_state_get)(char *buf, int bufs);
} timer_scheme_st;
~~~

The related files are:
 - handler.h / handler.c
 - darray.h / darray.c
 - hashtable.h / hashtable.c
 - io_handler.h / io_handler.c
 - io_handler_array.c
 - io_handler_hashtbl.c
 - timer_scheme.h / timer_scheme.c
 - timer_scheme_array.c
 - timer_scheme_minheap.c

## Events Dispatching
After an event is added, it's not only added to the corresponding container, but
also added to the demuxer which starts to monitor it.
The processing flow of `reactor_event_loop` is quite simple. It's
 1. calculate the minimal timeout in the following way
    a. set timeout to 0 if a callback added
    b. get the minimal timeout from timers added
    c. set timeout to -1 if no callbacks and timers
 2. start IO multiplexing with the timeout retrieved
 3. append the callbacks to the ready queue `ready_q[EVENT_CALLBACK]`
 4. append the signal events to the ready queue `ready_q[EVENT_SIGNAL]`
 5. append the available IO events to the ready queue `ready_q[EVENT_IO]`
 6. append the expired timer to the ready queue `ready_q[EVENT_TIMER]`
 7. dispatch the events in the ready queues in the following sequence
    a. callbacks
    b. signals
    c. IO
    d. timer

The related files are:
 - reactor.h / reactor.c
 - demuxer.h / demuxer.c
 - io.h / io.c
 - signal.h / signal.c
 - timer.h / timer.c
 - callback.h / callback.c
 - handler.h

## Improvements
Although Its implementaion is simple enough for general use, it can be improved
from the following aspects.
 1. memory managerment for the structure allocated by `malloc`. This can benifit
    from both performance and reducing memory fragment.
 2. priority queue for events as some particular events need to be processed first.
 3. timing wheels algorithm for timer scheme to support large amount of timers
    with better performance.

# Example
A simple TCP echo server is implemented to use the APIs.
It handles:
 1. two signal events
    - `SIGUSR1` to dump the current running state
    - `SIGTERM` to terminate the server gracefully
 2. socket events
    - listening to new connection
    - handling new connection's read and write events
 3. timer events
    - connection idle timeout
 4. callbacks
    - destroying a client's connect at next loop round

## Result
~~~log
Create sockfd(4) to listen to 7f000001:6666
Signal 10 caught, dump debug info.
Sever state:
  client #: 0
  error: 0

[io]
[io_handler_array]
capacity = 64
growth = 64
len = 2
elems = 0xaaab0cfc52c0
# fd = [(reader_name, fd, callback, args), (writer_name, fd, callback, args)]
3 = [(signalfd, 3, 0xffffba4b7794, 0xffffba4d0488), ((null), -1, (nil), (nil))]
4 = [(listen_fd, 4, 0xaaaace781d28, 0xffffe3c82c40), ((null), -1, (nil), (nil))]
[select_demuxer]
max fd = 4
#fd = (read, write)
3 = (1, 0)
4 = (1, 0)
[ready io event]
capacity = 64
growth = 16
len = 1
# index = (fd, events)
 0 = (3, 0x1)

[signal]
# index = (name, signum, callback, args)
10 = (listen_fd, 10, 0xaaaace781380, 0xffffe3c82c40)
15 = ((null), 15, 0xaaaace781380, (nil))
[sfd_context]
signal_io_fd = 3
segnal_set[10] = 1
segnal_set[15] = 1

[timer]
[timer_scheme_array]
capacity = 64
growth = 64
len = 0
elems = 0xaaab0cfc5660
# timer id = (name, id, deadline, repeat, callback, args)


Accept a new client-127.0.0.1:48328, total 1
Accept a new client-127.0.0.1:48342, total 2
...
Received 668 bytes from client-127.0.0.1:48382
Sent 668 bytes to client-127.0.0.1:48382
Received 233 bytes from client-127.0.0.1:48328
Sent 233 bytes to client-127.0.0.1:48328
Received 698 bytes from client-127.0.0.1:48342
...
Sent 698 bytes to client-127.0.0.1:48342
Received 644 bytes from client-127.0.0.1:48368
Received 956 bytes from client-127.0.0.1:48382
Failed to read from handler(9) from client-127.0.0.1:48382
Destroy client-127.0.0.1:48382 for peer shutdown, left: 4
Destroy client-127.0.0.1:48342 for keepalive timeout, left: 1
Destroy client-127.0.0.1:48368 for keepalive timeout, left: 0
...
Signal 15 caught, terminate.
~~~

