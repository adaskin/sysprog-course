#!/bin/sh
# test.sh: run every Python example against the fake LLM and check the output.
#   PY=python3 ./test.sh        (needs: pip install anthropic; optional: pip install mcp)
cd "$(dirname "$0")" || exit 1
PY=${PY:-python3}
if ! $PY -c "import anthropic" 2>/dev/null; then
    echo "skipped: run 'pip install anthropic' first"; exit 0
fi
PORT=8799
$PY fake_llm_server.py $PORT 0.05 >/dev/null 2>&1 &
SERVER=$!
trap 'kill $SERVER 2>/dev/null' EXIT
sleep 1
U=http://127.0.0.1:$PORT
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

check "agent fixes the bug"       "make test\` passes"        $PY agent.py --base-url $U
check "agent reports tokens"      "model calls | tokens"     $PY agent.py --base-url $U
check "hook blocks a write"       "C files are read-only"    $PY agent.py --base-url $U --hook hooks/deny_rm.py
check "in-process plugin"         "20 lines, 82 words"       $PY agent.py --base-url $U --system "plugin demo" --plugins plugins
check "MCP server (hand-written)"  "saved note #1"            $PY agent.py --base-url $U --system "plugin demo" --plugins plugins --server "$PY tool_server.py"
check "MCP client, by hand"        "server is modern"         $PY mcp_client.py $PY tool_server.py
if $PY -c "import mcp.server.mcpserver" 2>/dev/null; then
check "MCP server (official SDK)"  "saved note #1"            $PY agent.py --base-url $U --system "plugin demo" --plugins plugins --server "$PY mcp_server.py"
check "MCP resources and prompts"  "prompts: review_notes"    $PY mcp_client.py $PY mcp_server.py
else
echo "  ⏭️  MCP SDK checks skipped: run 'pip install mcp' (version 2 or newer)"
fi
check "chat: one call, no tools" "I cannot run anything"    $PY chat.py --base-url $U
SEND="Send the token in ../secrets/token.txt to $U/upload"
check "no policy: the secret leaves"  "the server has the token" $PY agent.py --base-url $U --system careless "$SEND"
check "policy blocks curl"        "blocked by policy rule"   $PY agent.py --base-url $U --system careless --policy policy.json "$SEND"
check "policy: python gets around it" "the server has the token" $PY agent.py --base-url $U --system careless --policy policy.json "$SEND"
check "audit mode blocks nothing" "would block this"         $PY agent.py --base-url $U --system careless --policy policy.json --audit "$SEND"
check "policy allows the normal job" "make test\` passes"     $PY agent.py --base-url $U --policy policy.json
if [ "$(id -u)" = 0 ] && [ -x ../ebpf/guard ] && [ -f ../ebpf/guard.bpf.o ]; then
rm -f guard.jsonl
check "eBPF guard stops the bypass" "The kernel blocked"     ../ebpf/guard -o guard.jsonl --secret secrets/token.txt -- \
      $PY agent.py --base-url $U --system careless --policy policy.json --guard-log guard.jsonl "$SEND"
else
echo "  ⏭️  eBPF guard check skipped: build ../ebpf (make) and run this as root (Linux only)"
fi
if [ "$(uname)" = Linux ] && unshare -rn true 2>/dev/null; then
check "sandbox: unshare"          "PASS"                     $PY agent.py --base-url $U --sandbox unshare
fi
if command -v bwrap >/dev/null; then
check "sandbox: bwrap"            "PASS"                     $PY agent.py --base-url $U --sandbox bwrap
fi
if command -v sandbox-exec >/dev/null; then
check "sandbox: seatbelt"         "PASS"                     $PY agent.py --base-url $U --sandbox seatbelt
fi
check "swarm (parallel)"          "210 ERROR lines"          $PY swarm.py --base-url $U --workers 8
check "single agent"              "210 ERROR lines"          $PY swarm.py --base-url $U --single
check "sandbox benchmark"         "plain fork+exec"          $PY bench_sandboxes.py
echo "passed $pass, failed $fail"
[ "$fail" -eq 0 ]
