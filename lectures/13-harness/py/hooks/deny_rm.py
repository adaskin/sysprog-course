#!/usr/bin/env python3
"""deny_rm.py: a pre-tool hook. The harness runs it before EVERY tool call.

stdin:  {"tool": "bash", "input": {"command": "rm -rf build"}}
exit 0: allow     exit 2: block, and stderr is shown to the model as the reason
"""
import json
import sys

call = json.load(sys.stdin)
command = call["input"].get("command", "")
if call["tool"] == "bash" and ("rm " in command or command.startswith("rm")):
    print("rm is not allowed here: move files to trash/ instead", file=sys.stderr)
    sys.exit(2)
if call["tool"] == "write_file" and call["input"]["path"].endswith(".c"):
    print("policy: C files are read-only for agents in this project", file=sys.stderr)
    sys.exit(2)
sys.exit(0)
