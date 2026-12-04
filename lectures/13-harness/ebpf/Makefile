# Linux only. Needs: clang, libbpf-dev, bpftool, bpftrace, and a kernel with BPF LSM on
# (check: cat /sys/kernel/security/lsm should list "bpf").
#   sudo apt install clang libbpf-dev bpftrace linux-tools-common linux-tools-$(uname -r)
# If the "bpftool" wrapper complains about your kernel, point to the binary itself:
#   make BPFTOOL=/usr/lib/linux-tools/*/bpftool
BPFTOOL ?= bpftool
ARCH := $(shell uname -m | sed 's/x86_64/x86/; s/aarch64/arm64/')

all: guard guard.bpf.o

# every type in YOUR running kernel, as one C header (from BTF, the kernel's type info)
vmlinux.h:
	$(BPFTOOL) btf dump file /sys/kernel/btf/vmlinux format c > $@

guard.bpf.o: guard.bpf.c guard.h vmlinux.h
	clang -g -O2 -target bpf -D__TARGET_ARCH_$(ARCH) -c $< -o $@

guard: guard.c guard.h
	$(CC) -g -O2 -Wall -Wextra -o $@ $< -lbpf

test: all
	./test.sh

clean:
	rm -f guard guard.bpf.o vmlinux.h events.jsonl secret.txt denied.txt

.PHONY: all test clean
