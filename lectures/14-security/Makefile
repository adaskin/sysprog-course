# Lecture 14 - security demos.  `make` builds everything, `./test.sh` checks it.
# CC=clang works too (🍎 macOS: cc is clang).
CC      ?= cc
CFLAGS  ?= -g -O0 -Wall -Wextra
ASAN     = -g -O0 -U_FORTIFY_SOURCE -fsanitize=address,undefined -fno-omit-frame-pointer
UNAME   := $(shell uname -sm)

BINS = overflow_flag overflow_flag_fortify overflow_flag_asan \
       format_string int_overflow use_after_free use_after_free_asan safe_input
# hijack.c needs Linux x86-64 (see the comment in the file)
ifeq ($(UNAME),Linux x86_64)
BINS += hijack
endif

all: $(BINS)

# -Wno-format-security: we WANT the bug in this demo
format_string: format_string.c
	$(CC) $(CFLAGS) -Wno-format-security -Wno-format-nonliteral -o $@ $<

overflow_flag_fortify: overflow_flag.c
	$(CC) -O2 -D_FORTIFY_SOURCE=2 -Wall -o $@ $<

%_asan: %.c
	$(CC) $(ASAN) -o $@ $<

# all protections off, so the return address can be overwritten
hijack: hijack.c
	$(CC) -g -O0 -fno-stack-protector -no-pie -z execstack -o $@ $<

# the "hardened" flags you would use in real code
hardened: safe_input.c
	$(CC) -O2 -Wall -Wextra -Wformat=2 -fstack-protector-strong \
	      -D_FORTIFY_SOURCE=3 -fPIE -pie -o safe_input_hardened $<

clean:
	rm -f $(BINS) hijack safe_input_hardened
	rm -rf *.dSYM

.PHONY: all clean hardened
