#!/bin/sh
# test.sh: the harness lecture examples, checked by a (very small) test harness.
# Each check runs a plan and greps the output for what MUST happen.
cd "$(dirname "$0")" || exit 1
make -s all workspace >/dev/null || exit 1
rm -f transcript.jsonl
pass=0 fail=0
# 🍎 macOS has no `timeout` command (unless coreutils is installed as gtimeout)
if command -v timeout >/dev/null; then T="timeout 30"
elif command -v gtimeout >/dev/null; then T="gtimeout 30"
else T=""; fi

check() {   # check "name" "expected text" command...
    name=$1 want=$2; shift 2
    out=$($T "$@" 2>&1)
    if printf '%s' "$out" | grep -qF -- "$want"; then
        pass=$((pass + 1)); echo "  ✅ $name"
    else
        fail=$((fail + 1)); echo "  ❌ $name (wanted: $want)"; printf '%s\n' "$out" | sed 's/^/     | /'
    fi
}

check "normal tool call"         "exit 0"                     ./harness plans/ok.txt
check "final answer"             "final answer"               ./harness plans/ok.txt
check "timeout kills the tool"   "SIGKILL (timeout)"          ./harness plans/hang.txt
check "grandchild holds pipe"    "exit 0 (timeout)"           ./harness plans/hang.txt
check "output truncated"         "9000 bytes (kept 512)"      ./harness plans/flood.txt
check "output flood killed"      "(output flood)"             ./harness plans/flood.txt
check "CPU limit"                "SIGXCPU"                    ./harness plans/limits.txt
if [ "$(uname)" = Darwin ]; then   # 🍎 RLIMIT_AS is not enforced: hog stops itself
check "memory hog stopped"       "NOT enforced"               ./harness plans/limits.txt
else
check "memory limit"             "malloc failed"              ./harness plans/limits.txt
fi
check "absolute path denied"     "path escapes"               ./harness plans/escape.txt
check "symlink escape denied"    "link_to_etc/hostname
   ⛔ path escapes"                                           ./harness plans/escape.txt
check "no shell, no python"      "tool not in allowlist"      ./harness plans/escape.txt
check "hook blocks rm"           "rm is not allowed"          env HARNESS_HOOK=hooks/deny_rm.sh ./harness plans/rm.txt
check "hanging hook fails closed" "blocked by hook"           env HARNESS_HOOK=hooks/broken.sh ./harness plans/ok.txt
check "openat2 stops symlinks"   "refused ✅"                 ./safe_open

# Ctrl-C while a tool runs: the tool's whole group must die with it.
./harness plans/hang.txt > /tmp/harness_int.$$ 2>&1 &
h=$!; sleep 0.5; kill -INT $h; wait $h
check "Ctrl-C cancels the tool"  "(cancelled)"                cat /tmp/harness_int.$$
rm -f /tmp/harness_int.$$
sleep 0.2
check "no orphaned sleeps"       "none"                       sh -c 'pgrep -f "^sleep 100" || echo none'

# Every transcript line must be one complete JSON object.
if command -v python3 >/dev/null; then
    check "transcript is valid JSONL" "ok" python3 -c '
import json,sys
for line in open("transcript.jsonl"): json.loads(line)
print("ok")'
fi

echo "passed $pass, failed $fail"
[ "$fail" -eq 0 ]
