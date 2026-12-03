"""mcp_client.py: a small MCP client over stdio, written by hand (no SDK).

An MCP server on stdio is a CHILD PROCESS with two pipes (lecture 9):
we write one JSON-RPC request per line to its stdin and read one reply per
line from its stdout. Its stderr is free for logs.

The client speaks the current protocol (2026-07-28, stateless: every request
carries its version in "_meta") and falls back to the older "initialize"
handshake for legacy servers, as the stdio transport spec recommends.

Demo (prints every message on the wire):
  python3 mcp_client.py python3 tool_server.py      # hand-written server
  python3 mcp_client.py python3 mcp_server.py       # official SDK (pip install mcp)

agent.py uses McpClient for --server. Set MCP_TRACE=1 to see its traffic too.
"""
import json
import os
import select
import shlex
import subprocess
import sys
import time

VERSION = "2026-07-28"                  # the protocol revision we prefer
LEGACY_VERSION = "2025-11-25"           # the last revision with an initialize handshake
P = "io.modelcontextprotocol/"          # prefix of the standard _meta keys
CLIENT = {"name": "agent.py", "version": "0.1"}
TRACE = os.environ.get("MCP_TRACE") == "1"


class McpError(Exception):
    def __init__(self, error):
        super().__init__("MCP error %s: %s" % (error.get("code"), error.get("message")))
        self.code = error.get("code")


class McpClient:
    def __init__(self, command, trace=TRACE):
        self.trace = trace
        self.p = subprocess.Popen(shlex.split(command), stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, bufsize=0)   # no shell, no buffering
        self.buf = b""
        self.next_id = 0
        self.modern = True
        try:                                                  # probe: are you a modern server?
            self.info = self.request("server/discover", timeout=10)
        except McpError as e:
            if e.code == -32022:          # modern, but no common version: do NOT fall back
                raise
            self.legacy_handshake()       # any other error: a legacy server
        except TimeoutError:
            self.legacy_handshake()       # no answer at all: also a legacy server

    def legacy_handshake(self):
        self.modern = False
        self.info = self.request("initialize", {"protocolVersion": LEGACY_VERSION,
                                                "capabilities": {}, "clientInfo": CLIENT})
        self.send({"jsonrpc": "2.0", "method": "notifications/initialized"})

    # ---- the wire: one JSON object per line ----------------------------------
    def send(self, msg):
        line = json.dumps(msg)
        self.show("→", line)
        self.p.stdin.write(line.encode() + b"\n")    # bufsize=0: goes out now

    def recv(self, deadline):
        while b"\n" not in self.buf:                 # same idea as poll() in run_tool.c
            left = deadline - time.monotonic()
            ready, _, _ = select.select([self.p.stdout], [], [], max(left, 0))
            if not ready:
                raise TimeoutError("the MCP server did not answer in time")
            chunk = os.read(self.p.stdout.fileno(), 65536)
            if not chunk:
                raise EOFError("the MCP server closed its stdout (did it crash?)")
            self.buf += chunk
        line, _, self.buf = self.buf.partition(b"\n")
        self.show("←", line.decode())
        return json.loads(line)

    def show(self, arrow, line):
        if self.trace:
            print(arrow, line if len(line) <= 150 else line[:150] + " ...", file=sys.stderr)

    # ---- requests -------------------------------------------------------------
    def request(self, method, params=None, timeout=30):
        params = dict(params or {})
        if self.modern:                              # stateless: say who we are, every time
            params["_meta"] = {P + "protocolVersion": VERSION,
                               P + "clientCapabilities": {}, P + "clientInfo": CLIENT}
        self.next_id += 1
        self.send({"jsonrpc": "2.0", "id": self.next_id, "method": method, "params": params})
        deadline = time.monotonic() + timeout
        while True:                                  # skip notifications and late replies
            msg = self.recv(deadline)
            if msg.get("id") == self.next_id and "method" not in msg:
                break
        if "error" in msg:
            raise McpError(msg["error"])
        if msg["result"].get("resultType", "complete") != "complete":
            raise McpError({"message": "the server needs more input (MRTR); not supported here"})
        return msg["result"]

    def list_tools(self):
        return self.request("tools/list")["tools"]

    def call_tool(self, name, arguments):
        result = self.request("tools/call", {"name": name, "arguments": arguments})
        text = "\n".join(c["text"] for c in result["content"] if c["type"] == "text")
        if result.get("isError"):        # the tool failed: the harness sends is_error=true
            raise RuntimeError(text)
        return text

    def close(self):
        """Shutdown as the stdio spec says: close stdin, wait, SIGTERM, SIGKILL."""
        self.p.stdin.close()                         # 1. the server reads EOF
        for stop in (None, self.p.terminate, self.p.kill):
            if stop:
                stop()                               # 2. SIGTERM, 3. SIGKILL
            try:
                return self.p.wait(timeout=2)
            except subprocess.TimeoutExpired:
                pass


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: python3 mcp_client.py <server command...>")
    c = McpClient(shlex.join(sys.argv[1:]), trace=True)
    era = "modern (%s)" % VERSION if c.modern else "legacy (initialize handshake)"
    caps = sorted(k for k in c.info.get("capabilities", {}) if k != "extensions")
    print("🔌 server is %s, offers: %s" % (era, ", ".join(caps)))
    tools = c.list_tools()
    print("🛠️  tools:", ", ".join(t["name"] for t in tools))
    if any(t["name"] == "notes_add" for t in tools):
        print("📝", c.call_tool("notes_add", {"text": "MCP is JSON-RPC over pipes"}))
    if "resources" in caps:                          # data the HARNESS chooses to show
        resources = c.request("resources/list")["resources"]
        print("📚 resources:", ", ".join(r["uri"] for r in resources) or "(none)")
        if resources:
            contents = c.request("resources/read", {"uri": resources[0]["uri"]})["contents"]
            print("📖 %s -> %r" % (resources[0]["uri"], contents[0].get("text")))
    if "prompts" in caps:                            # templates the USER picks (like /commands)
        prompts = c.request("prompts/list")["prompts"]
        print("💬 prompts:", ", ".join(p["name"] for p in prompts) or "(none)")
    print("👋 server exit code:", c.close())
