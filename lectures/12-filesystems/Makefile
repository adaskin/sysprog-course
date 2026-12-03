CC     = gcc
CFLAGS = -std=gnu11 -g -Wall

# Examples for the lecture notes (12filesystems.md) and the older
# classroom examples. All build with gcc on Linux and clang on macOS
# (on a Mac `gcc` is clang; macOS/BSD differences are noted in comments).
PROGS = stat_info list_dir links_demo atomic_save \
        dir_search directory_search stack_smashing

all: $(PROGS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(PROGS)

.PHONY: all clean
