"""tool_server.py: an OUT-OF-PROCESS plugin: a tiny MCP-style tool server.

The harness starts it as a child process and talks JSON-RPC 2.0 over its
stdin/stdout, one JSON object per line. These are the method names MCP uses
(initialize, tools/list, tools/call); a real server would use the `mcp`
package and support more of the protocol.

Try it by hand:
  echo '{"jsonrpc":"2.0","id":1,"method":"tools/list"}' | python3 tool_server.py
"""
import json
import sys

NOTES = []
TOOLS = [
    {"name": "notes_add", "description": "Remember a short note.",
     "inputSchema": {"type": "object", "properties": {"text": {"type": "string"}},
                     "required": ["text"]}},
    {"name": "notes_list", "description": "List all notes.",
     "inputSchema": {"type": "object", "properties": {}}},
]


def handle(method, params):
    if method == "initialize":
        return {"protocolVersion": "2025-06-18", "capabilities": {"tools": {}},
                "serverInfo": {"name": "notes", "version": "0.1"}}
    if method == "tools/list":
        return {"tools": TOOLS}
    if method == "tools/call":
        name, args = params["name"], params.get("arguments", {})
        if name == "notes_add":
            NOTES.append(args["text"])
            out = "saved note #%d" % len(NOTES)
        elif name == "notes_list":
            out = "\n".join("%d. %s" % (i + 1, n) for i, n in enumerate(NOTES)) or "(no notes)"
        else:
            raise KeyError(name)
        return {"content": [{"type": "text", "text": out}], "isError": False}
    raise KeyError(method)


for line in sys.stdin:                    # read requests until the harness closes the pipe
    msg = json.loads(line)
    if "id" not in msg:                   # a notification: no reply
        continue
    try:
        reply = {"jsonrpc": "2.0", "id": msg["id"], "result": handle(msg["method"], msg.get("params", {}))}
    except KeyError as e:
        reply = {"jsonrpc": "2.0", "id": msg["id"], "error": {"code": -32601, "message": "unknown: %s" % e}}
    print(json.dumps(reply), flush=True)  # flush! or the harness waits forever (lecture 4-5)
