CC     = gcc
CFLAGS = -std=gnu11 -g -Wall -pthread

PROGS = aio_example block_unblock_siprocmask fork_sigint main pause_sig \
        signal_mask wait_sigsuspend graceful_exit sigchld_reap sigpipe_demo \
        sigwait_thread signalfd_epoll self_pipe rt_sigqueue

all: $(PROGS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(PROGS)

.PHONY: all clean
