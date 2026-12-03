CC     = gcc
CFLAGS = -std=gnu11 -g -Wall -Wextra

PROGS = harness harness0_system safe_open hog spin

all: $(PROGS)

harness: harness.c run_tool.c run_tool.h
	$(CC) $(CFLAGS) -o $@ harness.c run_tool.c

hog: hog.c
	$(CC) $(CFLAGS) -O0 -o $@ $<

%: %.c
	$(CC) $(CFLAGS) -o $@ $<

# a small workspace to play in (one note, one symlink that points OUT)
workspace:
	mkdir -p workspace
	printf 'buy milk\nfix the harness\ngrade lab 12\n' > workspace/notes.txt
	ln -sfn /etc workspace/link_to_etc

test: all
	./test.sh

test-py:
	py/test.sh

clean:
	rm -rf $(PROGS) workspace ws transcript.jsonl

.PHONY: all test test-py clean workspace
