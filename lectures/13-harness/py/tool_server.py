"""tool_server.py: an OUT-OF-PROCESS plugin: a tiny MCP server, written by hand.

The harness starts it as a child process and talks JSON-RPC 2.0 over its
stdin/stdout, one JSON object per line. It speaks MCP 2026-07-28, the
stateless revision: there is no handshake, and every request carries the
protocol version in params._meta. Only tools; for resources and prompts,
see mcp_server.py, which uses the official SDK.

Try it by hand (or run: python3 mcp_client.py python3 tool_server.py):
  echo '{"jsonrpc":"2.0","id":1,"method":"tools/list","params":{"_meta":
    {"io.modelcontextprotocol/protocolVersion":"2026-07-28"}}}' | python3 tool_server.py
"""
import json
import sys

VERSION = "2026-07-28"
P = "io.modelcontextprotocol/"
NOTES = []
TOOLS = [
    {"name": "notes_add", "description": "Remember a short note.",
     "inputSchema": {"type": "object", "properties": {"text": {"type": "string"}},
                     "required": ["text"]}},
    {"name": "notes_list", "description": "List all notes.",
     "inputSchema": {"type": "object", "properties": {}}},
]


class RpcError(Exception):
    def __init__(self, code, message, data=None):
        super().__init__(message)
        self.error = {"code": code, "message": message, "data": data}


def handle(method, params):
    version = params.get("_meta", {}).get(P + "protocolVersion")
    if version != VERSION:            # also how an old client's "initialize" ends up
        raise RpcError(-32022, "Unsupported protocol version",
                       {"supported": [VERSION], "requested": version})
    if method == "server/discover":
        return {"supportedVersions": [VERSION], "capabilities": {"tools": {}}}
    if method == "tools/list":        # cacheable: the client may reuse it for 60 s
        return {"tools": TOOLS, "ttlMs": 60000, "cacheScope": "public"}
    if method == "tools/call":
        name, args = params["name"], params.get("arguments", {})
        if name == "notes_add":
            NOTES.append(args["text"])
            out = "saved note #%d" % len(NOTES)
        elif name == "notes_list":
            out = "\n".join("%d. %s" % (i + 1, n) for i, n in enumerate(NOTES)) or "(no notes)"
        else:
            raise RpcError(-32602, "unknown tool: " + name)
        return {"content": [{"type": "text", "text": out}], "isError": False}
    raise RpcError(-32601, "method not found: " + method)


for line in sys.stdin:                # read requests until the harness closes the pipe (EOF)
    msg = json.loads(line)
    if "id" not in msg:               # a notification: never reply
        continue
    try:
        result = handle(msg["method"], msg.get("params", {}))
        result["resultType"] = "complete"
        result["_meta"] = {P + "serverInfo": {"name": "notes", "version": "0.1"}}
        reply = {"jsonrpc": "2.0", "id": msg["id"], "result": result}
    except RpcError as e:
        reply = {"jsonrpc": "2.0", "id": msg["id"], "error": e.error}
    print(json.dumps(reply), flush=True)  # flush! or the harness waits forever (lecture 4-5)
    print("notes server: answered", msg["method"], file=sys.stderr)   # logs go to stderr
