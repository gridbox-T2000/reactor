#ifndef __IO_H__
#define __IO_H__

#include "io_handler.h"
#include "demuxer.h"

int io_init(const char *container, int container_capacity, const char *demuxer, int demuxer_capacity);
int io_deinit(void);

int io_reader_add(int fd, action_cb cb, cb_args_st *cb_args);
int io_reader_remove(int fd);

int io_writer_add(int fd, action_cb cb, cb_args_st *cb_args);
int io_writer_remove(int fd);

int io_demultiplexing(int timeout);
void io_event_transfer(list_st *dst);

int io_running_state_get(char *buf, int bufsz);

#endif  /* __IO_H__ */
