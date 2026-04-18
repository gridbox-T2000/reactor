
SRCS := \
		demuxer.c \
		demuxer_epoll.c \
        demuxer_select.c \
        handler.c \
        darray.c \
        hashtable.c \
        io.c \
        io_handler.c \
        io_handler_array.c \
        io_handler_hashtbl.c \
        signal.c \
        signal_impl_signalfd.c \
        signal_impl_sigaction.c \
        callback.c \
        timer.c \
        timer_scheme.c \
        timer_scheme_array.c \
        timer_scheme_minheap.c \
        reactor.c

TARGET := libreactor.so

OBJDIR := _obj

OBJS := $(SRCS:%.c=$(OBJDIR)/%.o)
DEPS := $(SRCS:%.c=$(OBJDIR)/%.d)

CC := gcc

WARN_FLAGS := -Wall -Wextra -Werror
DEBUG_FLAGS := -g
PIC_FLAGS := -fPIC
STD_FLAGS := -std=gnu11
DEP_FLAGS := -MMD -MP

CFLAGS := $(DEBUG_FLAGS) $(PIC_FLAGS) $(WARN_FLAGS) $(STD_FLAGS) $(DEP_FLAGS)
LDFLAGS := -shared

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

$(OBJDIR)/%.o: %.c
	@mkdir -p $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJDIR) $(TARGET)
	$(MAKE) -C tests clean

test: $(TARGET)
	$(MAKE) -C tests
	./tests/test_reactor

.PHONY: all clean test

-include $(DEPS)
