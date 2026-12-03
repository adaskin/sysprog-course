# Lecture 13 code: harness engineering

Everything runs **offline**: `py/fake_llm_server.py` is a fake model that speaks the
real Claude Messages API, so the real `anthropic` SDK talks to it.

## 🐍 Python: a small agent harness (`py/`)

```bash
pip install anthropic          # optional: pip install mcp   (for mcp_server.py)
cd py
python3 fake_llm_server.py &                                  # the fake model on :8765
python3 chat.py   --base-url http://127.0.0.1:8765            # chat: 1 call, no tools
python3 agent.py  --base-url http://127.0.0.1:8765            # agent: fixes demo_project/mean.c
python3 agent.py  --base-url http://127.0.0.1:8765 --sandbox bwrap    # or unshare, docker, seatbelt
python3 agent.py  --base-url http://127.0.0.1:8765 --hook hooks/deny_rm.py
python3 agent.py  --base-url http://127.0.0.1:8765 --system "plugin demo" \
                  --plugins plugins --server "python3 tool_server.py"
python3 mcp_client.py python3 mcp_server.py                   # MCP on the wire: → sent, ← received
python3 swarm.py  --base-url http://127.0.0.1:8765 --workers 8      # or --workers 1, --single
python3 bench_sandboxes.py                                    # start-up cost of each sandbox
./test.sh                                                     # all of the above, checked
```

With credentials (`ant auth login` or `ANTHROPIC_API_KEY`), drop `--base-url` to use a real model.
Real runs cost money.

| File | What it shows |
|------|---------------|
| `chat.py` | one request, one answer |
| `agent.py` | the loop, tools, sandbox prefixes, limits, timeouts, hooks, plugins, metrics, transcript |
| `fake_llm_server.py` | an LLM API is just HTTP + JSON; the model is stateless |
| `mcp_client.py` | an MCP client written by hand: a child process, two pipes, JSON lines, a deadline, the 2026-07-28 protocol with a fallback for old servers (`MCP_TRACE=1` shows the traffic) |
| `tool_server.py` | an MCP server written by hand (tools only) |
| `mcp_server.py` | the same server with the official SDK: tools, a resource and a prompt |
| `plugins/word_count.py` | an in-process plugin (with a deliberate bug) |
| `hooks/deny_rm.py` | a pre-tool hook: exit 2 blocks the call |
| `swarm.py` | orchestrator-worker with a thread pool; compare with `--single` |
| `bench_sandboxes.py` | fork+exec vs namespaces vs bubblewrap vs Seatbelt vs Docker |

## ⚙️ C: one tool call, the safe way

```bash
make && make workspace && ./test.sh
./harness plans/hang.txt          # timeouts, the grandchild that holds the pipe
./harness plans/limits.txt        # setrlimit
./harness plans/escape.txt        # workspace checks
./safe_open                       # openat2(RESOLVE_BENEATH) vs a symlink
```

`run_tool.c` is the core: process group, workspace, `/dev/null` stdin, pipe, rlimits,
`execvp`, `poll` with a deadline, `kill(-pgid)`, `waitpid`.
🦀 The same runner in Rust: `cd rust && cargo run --bin run_tool -- sleep 100`.

🍎 Builds and runs on macOS too (clang). Linux-only parts are marked in the code.
