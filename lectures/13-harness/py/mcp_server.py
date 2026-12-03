"""mcp_server.py: the same notes server, written with the official MCP Python SDK.

  pip install mcp        (version 2 or newer)

The SDK writes the JSON-RPC, the schemas and both protocol eras for us.
It shows all three things an MCP server can offer:

  tools      the MODEL decides to call them        (notes_add, notes_list)
  resources  the HARNESS/user picks data to read   (notes://all)
  prompts    the USER picks a template, like a /command   (review_notes)

Run it from a harness:   python3 agent.py --server "python3 mcp_server.py" ...
Look at it by hand:      python3 mcp_client.py python3 mcp_server.py
"""
from mcp.server.mcpserver import MCPServer

mcp = MCPServer("notes")
NOTES = []


@mcp.tool()
def notes_add(text: str) -> str:
    """Remember a short note."""
    NOTES.append(text)
    return "saved note #%d" % len(NOTES)


@mcp.tool()
def notes_list() -> str:
    """List all notes."""
    return "\n".join("%d. %s" % (i + 1, n) for i, n in enumerate(NOTES)) or "(no notes)"


@mcp.resource("notes://all")
def all_notes() -> str:
    """Every note, one per line."""
    return "\n".join(NOTES)


@mcp.prompt()
def review_notes(topic: str) -> str:
    """Ask the model to review the notes about a topic."""
    return "Read notes://all and list what is still unclear about %s." % topic


if __name__ == "__main__":
    mcp.run()                         # stdio by default; also "streamable-http"
