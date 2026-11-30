CC     = gcc
CFLAGS = -std=gnu11 -O0 -g -Wall -Wextra

# Given programs (Task 1: you modify aio_example.c; Task 3: you write server.c)
PROGS = aio_example pipes_example test_client

all: $(PROGS)

server: server.c
	$(CC) $(CFLAGS) -o $@ $<

%: %.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(PROGS) server

.PHONY: all clean
