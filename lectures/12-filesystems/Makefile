CC     = gcc
CFLAGS = -std=gnu11 -g -Wall

# New examples for the lecture notes (12filesystems.md).
# Older classroom examples (dir_search.c, directory_search.c,
# stack_smashing.c) are kept as they are.
PROGS = stat_info list_dir links_demo atomic_save

all: $(PROGS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(PROGS)

.PHONY: all clean
