#!/bin/sh
# test.sh: check the eBPF guard and tracer. Linux only, run as root:  sudo ./test.sh
cd "$(dirname "$0")" || exit 1
skip() { echo "skipped: $1"; exit 0; }
[ "$(uname)" = Linux ] || skip "eBPF needs Linux (on a Mac: use a Linux VM)"
[ "$(id -u)" = 0 ] || skip "run as root: sudo ./test.sh"
[ -r /sys/kernel/btf/vmlinux ] || skip "the kernel has no BTF (/sys/kernel/btf/vmlinux)"
command -v clang >/dev/null || skip "sudo apt install clang libbpf-dev bpftrace linux-tools-common"
if [ -z "$BPFTOOL" ]; then      # the Ubuntu wrapper refuses other kernels: use any real binary
    BPFTOOL=bpftool
    bpftool version >/dev/null 2>&1 || BPFTOOL=$(ls /usr/lib/linux-tools*/bpftool /usr/lib/linux-tools/*/bpftool 2>/dev/null | head -1)
fi
make -s BPFTOOL="$BPFTOOL" || skip "build failed (need clang, libbpf-dev, bpftool)"

PORT=8797
python3 -m http.server $PORT --bind 127.0.0.1 >/dev/null 2>&1 &
SERVER=$!
trap 'kill $SERVER 2>/dev/null; rm -f secret.txt denied.txt sym.txt hard.txt' EXIT
sleep 1
echo "TOKEN=not-a-real-secret" > secret.txt
echo "you should never see this" > denied.txt
URL=http://127.0.0.1:$PORT/
SEND="import urllib.request as u; print(u.urlopen('$URL').status)"
pass=0 fail=0

check() {   # check "name" "expected text" command...
    name=$1 want=$2; shift 2
    out=$("$@" 2>&1)
    if printf '%s' "$out" | grep -qF -- "$want"; then
        pass=$((pass + 1)); echo "  ✅ $name"
    else
        fail=$((fail + 1)); echo "  ❌ $name (wanted: $want)"; printf '%s\n' "$out" | tail -5 | sed 's/^/     | /'
    fi
}

check "deny: open kills the process"  "killed: opening this file"  ./guard --deny denied.txt -- cat denied.txt
check "deny: it read nothing"         "bytes read: 0"              ./guard --deny denied.txt -- sh -c 'echo "bytes read: $(cat denied.txt | wc -c)"'
check "clean process may connect"     "200"                        ./guard --secret secret.txt -- python3 -c "$SEND"
check "secret read, then no network"  "Operation not permitted"    ./guard --secret secret.txt -- python3 -c "open('secret.txt').read(); $SEND"
check "a tainted parent's child"      "Operation not permitted"    ./guard --secret secret.txt -- python3 -c "import subprocess; open('secret.txt').read(); subprocess.run(['python3', '-c', \"$SEND\"])"
check "a pipe is NOT tracked"         "501"                        ./guard --secret secret.txt -- sh -c "cat secret.txt | python3 -c \"import sys, urllib.request as u; u.urlopen('$URL', sys.stdin.buffer.read())\""
ln -sf secret.txt sym.txt; ln -f secret.txt hard.txt
check "symlink: same inode"           "killed: opening"            ./guard --deny secret.txt -- cat sym.txt
check "hard link: same inode"         "killed: opening"            ./guard --deny secret.txt -- cat hard.txt
./guard --secret secret.txt -- sleep 2 &
GUARD=$!
sleep 0.5
check "other processes are not watched" "200"                      python3 -c "open('secret.txt').read(); $SEND"
wait $GUARD
if command -v bpftrace >/dev/null; then
    sh -c 'sleep 2; cat secret.txt >/dev/null' &
    check "bpftrace sees what tools do" "open    secret.txt"       timeout -s INT 5 bpftrace trace_agent.bt $!
fi
echo "passed $pass, failed $fail"
[ "$fail" -eq 0 ]
