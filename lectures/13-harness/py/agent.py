"""agent.py: a small but complete agent harness.

    python3 fake_llm_server.py &                     # offline, free
    python3 agent.py --base-url http://127.0.0.1:8765 "make the tests pass"
    python3 agent.py --sandbox bwrap ...             # or unshare, docker, seatbelt
    python3 agent.py "make the tests pass"           # a real model (needs credentials)

The seven parts of a harness, all in one file:
  1. loop         run_agent()           4. context   AGENTS.md, output truncation
  2. LLM client   anthropic SDK         5. safety    sandbox, limits, timeouts, hooks
  3. tools        @tool registry        6. sub-agents  see swarm.py
                                        7. plugins   plugins/*.py, --server (MCP-style)
"""
import argparse
import importlib.util
import json
import os
import pathlib
import resource
import shutil
import signal
import subprocess
import sys
import time

import anthropic

MODEL = "claude-opus-5-5"
TOOL_TIMEOUT = 10          # seconds per tool call
MAX_OUTPUT = 2000          # bytes of tool output the model gets to see
MAX_STEPS = 20             # agents can loop forever: budget everything

HERE = pathlib.Path(__file__).resolve().parent
WORKSPACE = None           # set in main(): the only folder tools may touch
SANDBOX = "none"
HOOK = None

# ---------------------------------------------------------------- 3. tools
TOOLS = {}                 # name -> {"schema": {...}, "fn": callable}


def register(name, description, properties, required, fn):
    TOOLS[name] = {"fn": fn, "schema": {
        "name": name, "description": description,
        "input_schema": {"type": "object", "properties": properties,
                         "required": required, "additionalProperties": False}}}


def tool(name, description, properties, required):
    """Decorator: @tool(...) above a function makes it a tool the model can call."""
    def wrap(fn):
        register(name, description, properties, required, fn)
        return fn
    return wrap


def inside_workspace(path):
    """Resolve symlinks and '..', then refuse anything outside the workspace."""
    p = (WORKSPACE / path).resolve()
    if p != WORKSPACE and WORKSPACE not in p.parents:
        raise PermissionError("path escapes the workspace: " + path)
    return p


@tool("read_file", "Read a text file from the project folder.",
      {"path": {"type": "string", "description": "path relative to the project"}}, ["path"])
def read_file(path):
    return inside_workspace(path).read_text()


@tool("write_file", "Create or overwrite a text file in the project folder.",
      {"path": {"type": "string"}, "content": {"type": "string"}}, ["path", "content"])
def write_file(path, content):
    inside_workspace(path).write_text(content)
    return "wrote %d bytes to %s" % (len(content), path)


@tool("bash", "Run a shell command in the project folder. No network. "
      "Times out after %d s; output is cut after %d bytes." % (TOOL_TIMEOUT, MAX_OUTPUT),
      {"command": {"type": "string"}}, ["command"])
def bash(command):
    return run_sandboxed(["sh", "-c", command])


# ------------------------------------------------------ 5. sandbox + limits
def sandbox_prefix(kind, ws):
    """The command we put IN FRONT of the tool's command. Same tool, different walls."""
    if kind == "none":       # just a child process: fast, no isolation at all
        return []
    if kind == "unshare":    # Linux: new user + network namespace, no network
        return ["unshare", "-rn"]
    if kind == "bwrap":      # Linux: read-only system, writable workspace, no network
        return ["bwrap", "--ro-bind", "/", "/", "--bind", ws, ws, "--dev", "/dev",
                "--proc", "/proc", "--tmpfs", "/tmp", "--unshare-all",
                "--die-with-parent", "--chdir", ws]
    if kind == "docker":     # a container: own filesystem image, no network, cgroup limits
        return ["docker", "run", "--rm", "-i", "--name", "agent-tool-%d" % os.getpid(),
                "--network", "none", "--memory", "256m", "--pids-limit", "64",
                "-v", "%s:/work" % ws, "-w", "/work", os.environ.get("AGENT_IMAGE", "gcc:14")]
    if kind == "seatbelt":   # macOS: kernel sandbox profile, writes only in the workspace
        profile = ('(version 1)(allow default)(deny network*)(deny file-write*)'
                   '(allow file-write* (subpath "%s") (subpath "/private/tmp") '
                   '(subpath "/private/var/folders") (literal "/dev/null"))' % ws)
        return ["sandbox-exec", "-p", profile]
    raise ValueError("unknown sandbox " + kind)


def child_limits():
    """Runs in the child between fork and exec, like child_setup() in run_tool.c.
    (preexec_fn is not safe if the parent has other threads: fine for this demo.)"""
    resource.setrlimit(resource.RLIMIT_CPU, (5, 6))
    if sys.platform != "darwin" and SANDBOX != "docker":   # macOS ignores RLIMIT_AS;
        resource.setrlimit(resource.RLIMIT_AS, (1 << 30, 1 << 30))  # Go (docker CLI) needs more


def run_sandboxed(argv):
    cmd = sandbox_prefix(SANDBOX, str(WORKSPACE)) + argv
    p = subprocess.Popen(cmd, cwd=WORKSPACE, stdin=subprocess.DEVNULL,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         start_new_session=True,           # setsid(): own process group
                         preexec_fn=child_limits)
    try:
        out, _ = p.communicate(timeout=TOOL_TIMEOUT)
        status = "exit %d" % p.returncode if p.returncode >= 0 else "killed by signal %d" % -p.returncode
    except subprocess.TimeoutExpired:
        os.killpg(p.pid, signal.SIGKILL)                   # kill(-pgid, SIGKILL)
        if SANDBOX == "docker":   # the docker CLI is not the container! stop that too
            subprocess.run(["docker", "kill", "agent-tool-%d" % os.getpid()],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        out, _ = p.communicate()
        status = "killed: timeout after %d s" % TOOL_TIMEOUT
    text = out.decode(errors="replace")
    if len(text) > MAX_OUTPUT:                            # 4. protect the context window
        text = text[:MAX_OUTPUT // 2] + "\n[... %d bytes cut ...]\n" % (len(text) - MAX_OUTPUT) \
            + text[-MAX_OUTPUT // 2:]
    return "%s\n[%s]" % (text, status)


def run_hook(name, args):
    """A pre-tool hook: JSON on stdin, exit 0 = allow, exit 2 = block (stderr = reason)."""
    if not HOOK:
        return None
    try:
        r = subprocess.run([HOOK], input=json.dumps({"tool": name, "input": args}),
                           capture_output=True, text=True, timeout=5)
    except Exception as e:                                  # missing, hangs, crashes...
        return "hook failed (%s): blocked" % e.__class__.__name__   # ...fail closed
    if r.returncode == 0:
        return None
    return r.stderr.strip() or "blocked by hook (exit %d)" % r.returncode


def call_tool(name, args):
    """Returns (text for the model, is_error)."""
    if name not in TOOLS:
        return "unknown tool " + name, True
    blocked = run_hook(name, args)
    if blocked:
        return blocked, True             # the model sees WHY and can try something else
    try:
        return str(TOOLS[name]["fn"](**args)), False
    except Exception as e:               # a tool error is an observation, not a crash
        return "%s: %s" % (e.__class__.__name__, e), True


# ------------------------------------------------------------ 7. plugins
def load_plugins(folder):
    """In-process plugins: every plugins/*.py with a setup(register) function."""
    for path in sorted(pathlib.Path(folder).glob("*.py")):
        spec = importlib.util.spec_from_file_location("plugin_" + path.stem, path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)          # runs the plugin's code IN our process
        module.setup(register)


class ToolServer:
    """Out-of-process plugins: a child process speaking JSON-RPC over stdin/stdout,
    like an MCP server over stdio (lecture 9: two pipes + line framing)."""

    def __init__(self, command):
        self.p = subprocess.Popen(command, shell=True, stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, text=True, bufsize=1)
        self.next_id = 0
        self.request("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                                    "clientInfo": {"name": "agent.py", "version": "0.1"}})
        self.notify("notifications/initialized")
        for t in self.request("tools/list")["tools"]:
            register(t["name"], t["description"], t["inputSchema"].get("properties", {}),
                     t["inputSchema"].get("required", []), self.caller(t["name"]))

    def notify(self, method, params=None):
        self.p.stdin.write(json.dumps({"jsonrpc": "2.0", "method": method,
                                       "params": params or {}}) + "\n")

    def request(self, method, params=None):
        self.next_id += 1
        self.p.stdin.write(json.dumps({"jsonrpc": "2.0", "id": self.next_id,
                                       "method": method, "params": params or {}}) + "\n")
        reply = json.loads(self.p.stdout.readline())     # one JSON object per line
        if "error" in reply:
            raise RuntimeError(reply["error"]["message"])
        return reply["result"]

    def caller(self, name):
        def fn(**args):
            result = self.request("tools/call", {"name": name, "arguments": args})
            return "\n".join(c["text"] for c in result["content"] if c["type"] == "text")
        return fn


# ------------------------------------------------------------- 1. the loop
class Metrics:
    def __init__(self):
        self.steps = self.input_tokens = self.output_tokens = 0
        self.model_s = self.tool_s = 0.0

    def cost(self, in_price=4.0, out_price=20.0):     # $ per million tokens (Opus 5.5)
        return (self.input_tokens * in_price + self.output_tokens * out_price) / 1e6


def run_agent(client, system, task, metrics, log=None, verbose=True):
    """The agent loop: ask the model, run the tools it asks for, repeat."""
    messages = [{"role": "user", "content": task}]
    tools = [t["schema"] for t in TOOLS.values()]
    for _ in range(MAX_STEPS):
        t0 = time.time()
        # We write the loop by hand to SEE every step. In production the SDK's
        # tool runner (client.beta.messages.tool_runner) can drive it for you.
        response = client.beta.messages.create(
            model=MODEL, max_tokens=16000, system=system, tools=tools, messages=messages,
            betas=["server-side-fallback-2026-07-01"], fallbacks="default")  # retry on refusal
        metrics.model_s += time.time() - t0
        metrics.steps += 1
        metrics.input_tokens += response.usage.input_tokens       # the WHOLE history, again
        metrics.output_tokens += response.usage.output_tokens
        if verbose:
            print("🧠 step %d: %d tokens in, %d out, %.2f s" % (
                metrics.steps, response.usage.input_tokens, response.usage.output_tokens,
                time.time() - t0))
        messages.append({"role": "assistant", "content": response.content})
        if log:
            log.write(json.dumps({"role": "assistant",
                                  "content": [b.model_dump() for b in response.content]}) + "\n")
        for block in response.content:
            if block.type == "text" and block.text and verbose:
                print("   💬", block.text)
        if response.stop_reason == "refusal":
            return "(the model refused)"
        if response.stop_reason != "tool_use":
            return "".join(b.text for b in response.content if b.type == "text")

        results = []
        for block in response.content:
            if block.type != "tool_use":
                continue
            t0 = time.time()
            output, is_error = call_tool(block.name, block.input)
            metrics.tool_s += time.time() - t0
            if verbose:
                shown = json.dumps(block.input)
                print("   🛠️  %s(%s)" % (block.name, shown[:70] + ("..." if len(shown) > 70 else "")))
                print("      %s %s" % ("⛔" if is_error else "👀", output.strip().replace("\n", " | ")[:100]))
            results.append({"type": "tool_result", "tool_use_id": block.id,
                            "content": output, "is_error": is_error})
            if log:
                log.write(json.dumps({"role": "tool", "name": block.name, "input": block.input,
                                      "output": output, "is_error": is_error}) + "\n")
        messages.append({"role": "user", "content": results})    # ALL results in one message
    return "(stopped: step budget used up)"


def make_client(base_url):
    if base_url:     # the fake server needs no key, but the SDK wants one
        return anthropic.Anthropic(base_url=base_url,
                                   api_key=os.environ.get("ANTHROPIC_API_KEY", "fake-key"))
    return anthropic.Anthropic()   # credentials from `ant auth login` or ANTHROPIC_API_KEY


def main():
    global WORKSPACE, SANDBOX, HOOK
    ap = argparse.ArgumentParser(description="A small agent harness.")
    ap.add_argument("task", nargs="?", default="The tests fail. Make them pass.")
    ap.add_argument("--base-url", help="e.g. http://127.0.0.1:8765 for fake_llm_server.py")
    ap.add_argument("--sandbox", default="none",
                    choices=["none", "unshare", "bwrap", "docker", "seatbelt"])
    ap.add_argument("--hook", help="pre-tool hook program (JSON on stdin, exit 2 = block)")
    ap.add_argument("--plugins", help="folder with in-process plugins, e.g. plugins")
    ap.add_argument("--server", action="append", default=[],
                    help="command that starts an MCP-style tool server")
    ap.add_argument("--system", default="You are a coding agent working in a C project.")
    args = ap.parse_args()

    # a fresh copy of the demo project, so every run starts from the bug
    WORKSPACE = pathlib.Path("workspace").resolve()
    shutil.rmtree(WORKSPACE, ignore_errors=True)
    shutil.copytree(HERE / "demo_project", WORKSPACE)
    SANDBOX, HOOK = args.sandbox, args.hook
    if args.plugins:
        load_plugins(args.plugins)
    for command in args.server:
        ToolServer(command)

    # 4. context: project instructions go into the system prompt (a "guide")
    system = args.system
    agents_md = WORKSPACE / "AGENTS.md"
    if agents_md.exists():
        system += "\n\nProject instructions (AGENTS.md):\n" + agents_md.read_text()

    print("🧰 tools: %s | sandbox: %s" % (", ".join(TOOLS), SANDBOX))
    metrics = Metrics()
    t0 = time.time()
    with open("transcript.jsonl", "a") as log:                   # O_APPEND
        answer = run_agent(make_client(args.base_url), system, args.task, metrics, log)
    total = time.time() - t0
    print("✅", answer)
    print("📊 %d model calls | tokens: %d in + %d out | ~$%.4f | time: %.2f s "
          "(model %.2f s, tools %.2f s)" % (metrics.steps, metrics.input_tokens,
                                            metrics.output_tokens, metrics.cost(), total,
                                            metrics.model_s, metrics.tool_s))


if __name__ == "__main__":
    main()
