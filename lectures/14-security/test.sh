#!/bin/sh
# test.sh - builds every lecture 14 demo and checks that each one shows
# the bug (or the protection) it is supposed to show.
# usage: ./test.sh            (Linux or macOS; skips what is not available)
cd "$(dirname "$0")"
pass=0; fail=0; skip=0
ok()   { pass=$((pass+1)); echo "✅ $1"; }
bad()  { fail=$((fail+1)); echo "❌ $1"; }
skip() { skip=$((skip+1)); echo "⏭️  $1"; }
check() { # name, expected-substring, command...
    name=$1; want=$2; shift 2
    out=$("$@" 2>&1)
    case $out in *"$want"*) ok "$name" ;; *) bad "$name (wanted: $want)"; echo "$out" | head -5 ;; esac
}

export RUST_BACKTRACE=0
make -s >/dev/null 2>&1 || make -k -s >/dev/null 2>&1

# --- C -------------------------------------------------------------------
check "overflow_flag: normal name"        "is_admin = 0"   ./overflow_flag alice
check "overflow_flag: overflow sets flag" "welcome, admin" ./overflow_flag AAAAAAAAAAAA
check "fortify aborts the overflow"       "overflow detected" ./overflow_flag_fortify AAAAAAAAAAAA
if [ -x overflow_flag_asan ]; then
    check "asan: stack-buffer-overflow"   "stack-buffer-overflow" ./overflow_flag_asan AAAAAAAAAAAA
    check "asan: heap-use-after-free"     "heap-use-after-free"   ./use_after_free_asan
else skip "asan (no sanitizer runtime)"; fi
check "format string leaks"   "good: %p"   ./format_string '%p'
check "int overflow wraps"    "(wrapped!)" ./int_overflow
check "calloc refuses"        "overflow detected" ./int_overflow
check "safe_input truncates"  "(truncated)" sh -c "printf 'a-very-long-user-name\n42\n' | ./safe_input"
check "safe_input rejects 4x2" "not a valid int" sh -c "printf 'bob\n4x2\n' | ./safe_input"
if [ -x hijack ]; then
    check "hijack: return address" "never_called() is running" sh -c "./hijack_payload.sh | ./hijack"
else skip "hijack (Linux x86-64 only)"; fi

# --- C++ -----------------------------------------------------------------
if (cd cpp && make -s >/dev/null 2>&1); then
    check "c++ modern"                  "out_of_range caught" cpp/modern
    out=$(cpp/pitfalls_hardened 1 2>&1); [ $? -ne 0 ] && ok "c++ hardened aborts on v[10]" || bad "c++ hardened v[10]"
    if [ -x cpp/pitfalls_asan ]; then
        check "c++ asan: dangling string_view" "use-after-free" cpp/pitfalls_asan 2
        check "c++ asan: iterator invalidation" "use-after-free" cpp/pitfalls_asan 3
    fi
else skip "c++ (no compiler)"; fi

# --- Rust ----------------------------------------------------------------
if command -v cargo >/dev/null; then
    (cd rust && cargo build -q 2>/dev/null)
    check "rust bounds: panic, no overflow" "out of range for slice" sh -c "cd rust && cargo run -q --bin bounds -- AAAAAAAAAAAA"
    check "rust checked_mul"     "overflow detected" sh -c "cd rust && cargo run -q --bin checked_math"
    check "rust ownership runs"  "counter = 4"       sh -c "cd rust && cargo run -q --bin ownership"
    for f in rust/compile_fail/*.rs; do
        if rustc --edition 2021 --crate-type bin -o /dev/null "$f" >/dev/null 2>&1; then
            bad "rustc accepted $f"
        else ok "rustc rejects $(basename "$f")"; fi
    done
else skip "rust (no cargo)"; fi

echo "passed $pass, failed $fail, skipped $skip"
[ $fail -eq 0 ]
