---
title: "Lecture 13: Harness Engineering"
author: "Ammar Daskin"
marp: true
paginate: true
size: 16:10
theme: default
class: invert
---

# 🧰 Lecture 13: Harness Engineering

## How AI agents actually run: loops, tools, sandboxes and swarms

📂 Code: [`13-harness/`](13-harness/)

- 🐍 [`py/`](13-harness/py/): a small agent harness in Python, plus a **fake LLM server** so that everything runs offline and for free (`pip install anthropic`, then `py/test.sh`)
- ⚙️ The C sandbox runner (`make && make workspace && ./test.sh`), and 🦀 Rust in [`rust/`](13-harness/rust/)

---

# 🗺️ Today's Plan

| | Question |
|---|----------|
| 1️⃣ | 🤖 What is an **agent**? How is it different from a chat? |
| 2️⃣ | 🎯 How and **why** are agents used? What is **harness engineering**? |
| 3️⃣ | 🏠 **Where** can an agent run? Your laptop, a sandbox, a container, a VM? |
| 4️⃣ | 📏 How do we **measure** agents? Success, speed, tokens, cost |
| 5️⃣ | 🐝 **Agent swarms**: many agents at once |
| 6️⃣ | 🔌 How do agents use **tools** and **talk** to the LLM and to each other? |
| 7️⃣ | 🧰 **Known tools** in 2026 |
| 8️⃣ | 🛠️ **Build one**, with plugins |

This is a final-weeks topic: it puts the whole course together. No homework on it.
🔐 **Security** of agents (prompt injection, sandbox escapes, secrets) is the topic of a later lecture; today we only build the walls.

---

# 1️⃣ What Is an Agent?

---

# 🤔 Two Experiments

**Experiment A:** open a chatbot in the browser and type

```text
My C program segfaults. Here is main.c. Fix it.
```

You get **text**: an explanation and maybe a code block. You copy, paste, compile, try again. 🔁

**Experiment B:** in a terminal, run a *coding agent* in the same folder and type the same sentence.

```text
● Bash(gcc -g -Wall main.c -o main && ./main)   → Segmentation fault
● Bash(valgrind ./main)                          → Invalid read of size 4 at main.c:42
● Edit(main.c)                                   → fix off-by-one in the loop
● Bash(gcc -g -Wall main.c -o main && ./main)   → OK
```

😮 It compiled, ran `valgrind`, edited the file and checked the fix. **Same model.** What is different?

---

# 🧠 What a Model Is (and Is Not)

A large language model (LLM) is a **function**: text in → text out.

- 🚫 It cannot open a file, run `gcc`, or use the network. It has no PID.
- 🚫 It does **not remember** anything between calls. Every call is new.
- ✅ It can **write text that describes an action**: "please run `gcc -Wall main.c`".

Every call is one HTTPS request ([lecture 10](10b-socket-programming.md) sockets!):

```json
POST /v1/messages
{ "model": "claude-opus-5-5",
  "system": "You are a coding agent. ...",
  "tools": [ {"name": "bash", ...} ],
  "messages": [ {"role": "user", "content": "My C program segfaults..."},
                {"role": "assistant", "content": [<tool call: bash "gcc ...">]},
                {"role": "user", "content": [<tool result: "Segmentation fault">]} ] }
```

🔑 The **whole conversation is sent again every time**. Someone must store it, run the tools, and build the next request.

---

# 💬 Chat vs 🤖 Agent

| | 💬 Chat | 🤖 Agent |
|---|---|---|
| model calls per task | **1** | **many** (a loop) |
| output | text for a human | **actions**: run, read, edit, search |
| who runs things | you (copy, paste, compile) | the **harness**, automatically |
| knows the result? | no: you tell it | yes: it **sees** tool output and reacts |
| typical duration | seconds | minutes to hours |
| tokens | few | **~4× a chat** (Anthropic, 2025), more for big tasks |

```console
$ python3 py/chat.py --base-url http://127.0.0.1:8765
Hello! I am a fake model. I can only talk; I cannot run anything.
📊 1 call | tokens: 31 in + 23 out

$ python3 py/agent.py --base-url http://127.0.0.1:8765
...
📊 6 model calls | tokens: 3706 in + 309 out | time: 2.59 s (model 2.47 s, tools 0.10 s)
```

(`fake_llm_server.py` is a fake model on port 8765: it speaks the real API, so the real SDK talks to it.)

---

# 🔁 The Agent Loop

![w:960](images/w13-agent-loop.svg)

> **An agent is a model running tools in a loop, inside an environment, until a goal is reached** (or a budget runs out).

---

# 🐴 Agent = Model + Harness

A **harness** is the equipment that lets you use the power of a horse safely:
it connects the horse to the cart and lets the driver steer and stop it.

> **Agent = Model + Harness**
>
> "If you're not the model, you're the harness."
> "A harness is every piece of code, configuration, and execution logic that isn't the model itself."
> (V. Trivedy, LangChain blog, March 2026)

The harness:

- 🔁 runs the **loop**: ask the model → do what it asks → show it the result → ask again
- 🛠️ owns the **tools** (run a command, read/edit a file, search, fetch a web page)
- 🧠 manages **memory**: what goes into the next request, what is saved to disk
- 🛡️ enforces **limits**: what may run, where, for how long, on which files

---

# 🪜 Levels of Autonomy

```mermaid
flowchart LR
    A["💬 Chat<br/>answers questions"] --> B["🧩 Assistant + tools<br/>one tool call, you approve"]
    B --> C["🤖 Agent<br/>loops until done"]
    C --> D["☁️ Background agent<br/>runs for hours in the cloud"]
    D --> E["🐝 Swarm<br/>many agents in parallel"]
```

Every step to the right means **less human checking** and **more harness**: more tools, more limits, more isolation, more logging.

---

# 2️⃣ How and Why Agents Are Used

---

# 🎯 What Do People Use Agents For? (2026)

| Area | The agent... | Tools it needs |
|------|--------------|----------------|
| 💻 **coding** | fixes bugs, writes tests, reviews pull requests | shell, compiler, git, file edit |
| 🔎 **research** | searches many sources, writes a report | web search, web fetch, notes |
| 📊 **data analysis** | loads files, runs Python, makes plots | code execution, files |
| 🚨 **operations** | reads logs and metrics, restarts a service | logs, dashboards, deploy scripts |
| 🧪 **testing / CI** | runs the test suite, explains failures | build system, test runner |
| 🖱️ **computer use** | clicks through a GUI or a web page | screenshots, mouse, keyboard |

Why now? Models got good at **tool use** and at following long plans, context windows got big (up to ~1M tokens), and tokens got cheaper. The missing piece was the program **around** the model.

---

# 🧰 So What Is Harness Engineering?

> **Harness engineering** = designing, building and improving the runtime around the model: the loop, the tools, the context, the limits, the sandbox.

The term became popular in **early 2026**. Before it came:

- 2023: **prompt engineering**: choose the right words
- 2025: **context engineering**: choose what goes into the context window
- 2026: **harness engineering**: build the whole program around the model

Why engineers care:

- 📈 The **same model** can do much better or worse in a different harness. LangChain moved their coding agent from **top 30 to top 5** on the Terminal-Bench 2.0 benchmark by changing **only the harness**.
- 💥 Real failures are harness failures: an agent deletes the wrong folder, runs a command it read on a web page, loops for hours and burns money, or waits forever for a test that never ends.

👉 None of these are machine-learning problems. They are **process, file and resource** problems: our course.

---

# 🧭 Guides and Sensors

Birgitta Böckeler (Thoughtworks, *martinfowler.com*, April 2026) splits what a harness gives the agent into two kinds:

| | 🧭 **Guides** (feedforward) | 📡 **Sensors** (feedback) |
|---|---|---|
| When | **before** the agent acts | **after** the agent acts |
| Goal | steer it, so it gets it right the first time | observe, so it can correct itself |
| Examples | instruction files (`AGENTS.md`), coding rules, tool descriptions, skills | compiler errors, tests, linters, hooks, a review agent |

- ⚙️ **Computational** checks: deterministic, fast, cheap: `gcc -Wall`, `make test`, `valgrind`.
- 🧠 **Inferential** checks: another model judges the result ("LLM as judge"): slower, costs money, not deterministic.

💡 Every tool from lectures 1-3 (**gcc warnings, GDB, Valgrind, sanitizers**) is a great **sensor** for an agent. A clear error message is a gift to an agent.

---

# 🖥️ A System Programmer's View: the Harness Is an OS for the Model

Andrej Karpathy's "LLM OS" analogy, extended with what we learned:

| Operating system | Agent harness |
|------------------|---------------|
| 🧮 CPU executes instructions | 🧠 model "executes" the next step |
| 🧾 RAM: small, fast, lost on power off | 📜 **context window**: limited tokens, lost after the session |
| 💾 disk: big, slow, persistent | 📂 files: `AGENTS.md`, memory files, transcripts |
| ☎️ system call | 🛠️ **tool call** |
| 🛡️ kernel checks permissions | ✋ harness checks policy, asks the user |
| 👪 processes, `fork` | 👥 **sub-agents** with their own context |
| 🔌 device drivers | 🔌 tool servers (MCP) |
| 🧱 user/kernel mode, `rlimit`, namespaces | 🧱 sandbox, limits, permission modes |

The model is the **new** part. Almost everything around it is **old, well-understood system programming**.

---

# 3️⃣ Where Can an Agent Run?

---

# 🏠 Two Questions

1. **Where does the loop run?** (the harness program that calls the model)
   - on your laptop (a CLI or an editor plugin)
   - in the cloud (a "background agent" that works while you sleep)
2. **Where do the tools run?** (the commands the model asks for)
   - as plain child processes on the same machine
   - behind a wall: an OS sandbox, a container, a micro virtual machine, a remote VM

The model itself almost always runs **somewhere else**, behind an HTTPS API. (Or on your own GPU with a local model server: then it is one more process on your machine.)

---

# 🧱 Options for Running the Tools

![w:960](images/w13-run-options.svg)

---

# ⚖️ Options Compared

| Option | Isolation | Start-up | Pros 👍 | Cons 👎 |
|--------|-----------|----------|---------|---------|
| 💻 child process + approvals | none | ~1 ms | fastest, sees your tools and logins | one wrong command = your machine; **approval fatigue** |
| 🧱 OS sandbox (bubblewrap, Seatbelt, Landlock, seccomp) | kernel rules, **shared kernel** | ~1-5 ms | almost free, still local | rules are tricky; a kernel bug breaks it |
| 📦 container (Docker, Podman) | namespaces + cgroups, **shared kernel** | ~0.1-1 s | reproducible image, resource limits | needs a daemon/image; not a security boundary on its own |
| 🛡️ gVisor | a user-space kernel in between | ~0.1-1 s | far fewer host syscalls reachable | slower syscalls, not everything works |
| 🔥 microVM (Firecracker, Kata) | **own kernel** (KVM) | ~0.1-0.2 s | strong isolation, still fast | needs virtualization, more setup |
| ☁️ cloud VM / hosted sandbox | own machine | seconds-minutes | scales to many agents, nothing on your laptop | network round trips, cost, your code leaves your machine |

Firecracker (from AWS Lambda) boots a microVM in **as little as ~125 ms** with **< 5 MiB** memory overhead (AWS's published numbers). Hosted sandbox services such as E2B are built on it.

---

# ⏱️ Measure It Yourself: `bench_sandboxes.py`

It starts `true` (a program that does nothing) many times, so the time is **pure overhead**:

```console
$ python3 py/bench_sandboxes.py          # Linux container, December 2026
how                           median ms       runs
plain fork+exec                     1.0         50
through a shell                     1.0         50
python3 start                       9.4         10
unshare -rn (namespaces)            1.9         50
bwrap (bubblewrap)                  2.8         50
sandbox-exec (Seatbelt)             n/a
docker run (container)            153.3          5
```

- A namespace sandbox costs **~1-2 ms** more than a plain `fork+exec`. A container start costs **~150×** more.
- An agent may run **hundreds** of tool calls per task. 150 ms × 300 calls = 45 s of pure waiting. 🐢
- That is why many harnesses start **one** container per session and run every tool call inside it (`docker exec`), instead of one container per call.
- 🍎 On macOS you get the `sandbox-exec` line instead of `unshare`/`bwrap`.

---

# 🧪 Same Agent, Different Walls

`agent.py --sandbox` puts a different **prefix** in front of every tool command:

```python
def sandbox_prefix(kind, ws):
    if kind == "none":     return []                          # just fork + exec
    if kind == "unshare":  return ["unshare", "-rn"]          # Linux: no network
    if kind == "bwrap":    return ["bwrap", "--ro-bind", "/", "/", "--bind", ws, ws,
                                   "--unshare-all", "--die-with-parent", "--chdir", ws, ...]
    if kind == "docker":   return ["docker", "run", "--rm", "-i", "--network", "none",
                                   "--memory", "256m", "--pids-limit", "64",
                                   "-v", ws + ":/work", "-w", "/work", "gcc:14"]
    if kind == "seatbelt": return ["sandbox-exec", "-p", profile]   # 🍎 macOS
```

```console
$ python3 py/agent.py --base-url http://127.0.0.1:8765 --sandbox bwrap
🧰 tools: read_file, write_file, bash | sandbox: bwrap
...
      👀 cc -Wall -o mean mean.c | ./mean | PASS |  | [exit 0]
✅ Fixed: mean() skipped the first element (the loop started at 1). `make test` passes now.
```

With `bwrap`, the whole system is **read-only** except the workspace, and there is **no network**. The agent does not even notice. ✨

---

# 🔬 Under the Hood: What Does a Sandbox Do?

Let's open the box with C. [`run_tool.c`](13-harness/run_tool.c) runs **one** tool call the safe way, with everything from this course:

| The tool... | Fix | System call(s) | Lecture |
|-------------|-----|----------------|---------|
| is a shell command from the model | parse to argv, **no shell** | `execvp` | [4-5](4-5processes-management.md) |
| waits for keyboard input | stdin = `/dev/null` | `open`, `dup2` | [4-5](4-5processes-management.md) |
| never ends | deadline | `poll`, `CLOCK_MONOTONIC` | [10](10b-socket-programming.md) |
| leaves children behind | **process group** | `setpgid`, `kill(-pgid)` | [11](11signals.md) |
| prints 50 MB | cap, truncate, kill | `read`, `kill` | [9](9vm-ipc.md) |
| eats CPU / RAM / disk | resource limits | `setrlimit`, cgroups | new |
| wanders out of the workspace | kernel-checked paths | `openat2(RESOLVE_BENEATH)` | 12 |
| the user presses Ctrl-C | flag + `EINTR` + kill group | `sigaction` | [11](11signals.md) |

`./harness plans/<scenario>.txt` replays a "model" that misbehaves on purpose. `./test.sh` checks all 17 cases.

---

# 🔬 Anatomy of One Tool Call

![w:960](images/w13-tool-call.svg)

The window between `fork` and `exec` is the **last moment the harness controls the child**. Everything we want to enforce goes there.

---

# ⚙️ The Child Side, Between `fork` and `exec`

```c
static void child_setup(char *const argv[], const limits_t *lim, int out_fd) {
    setpgid(0, 0);                       // 1. own process group
    if (lim->workdir && chdir(lim->workdir) == -1) _exit(126);   // 2. workspace
    int devnull = open("/dev/null", O_RDONLY);
    dup2(devnull, STDIN_FILENO);         // 3. never wait for a keyboard
    dup2(out_fd, STDOUT_FILENO);         // 4. stdout + stderr -> our pipe
    dup2(out_fd, STDERR_FILENO);
    close(devnull);
    close(out_fd);
    set_limit(RLIMIT_CPU, lim->cpu_sec); // 5. resource limits
    set_limit(RLIMIT_AS, lim->mem_bytes);
    signal(SIGINT, SIG_DFL);             // 6. undo the harness's handlers
    execvp(argv[0], argv);               // 7. no shell
    _exit(127);                          // exec failed: "command not found"
}
```

🐍 The Python harness does the same with `subprocess.Popen(..., stdin=DEVNULL, start_new_session=True, preexec_fn=child_limits)`. `preexec_fn` runs exactly here, between `fork` and `exec`.

---

# 🔮 Predict This One

The model asks for:

```text
sh -c "sleep 100 & echo started"
```

`sh` prints `started` and **exits at once**. The harness reads the pipe until EOF. What happens?

- (a) it returns immediately with `exit 0`
- (b) it waits until its 2 s timeout
- (c) it waits 100 s

🤔 Vote, then run `./harness plans/hang.txt`.

---

# 💡 Answer: (b), or (c) Without a Timeout

```console
🤖 step 2: sh -c "sleep 100 & echo started"
   ⚙️  exit 0 (timeout), 2002 ms, 8 bytes
```

- `sleep` **inherited** `sh`'s stdout = the write end of our pipe.
- EOF comes only when **every** write end is closed ([lecture 9](9vm-ipc.md)).
- `kill(pid, SIGKILL)` does not help: `pid` is `sh`, which is already dead.

The fix: put the tool in its **own process group** and kill the **group**:

```c
setpgid(0, 0);          // child: I lead a new group, pgid = my pid
setpgid(pid, pid);      // parent: same call, so there is no race
kill(-pid, SIGKILL);    // negative pid = EVERY process in that group
```

> ⚠️ "The tool exited" and "the pipe hit EOF" are **two different events**. Watch both, and kill the whole group.

🛑 Side effect: Ctrl-C now reaches only the harness (the foreground group). The harness must catch `SIGINT` and kill the tool's group itself ([lecture 11](11signals.md)).

---

# 📏 Resource Limits: `setrlimit`

A timeout limits **wall-clock time**. It does not stop a tool from using all your cores, RAM or disk in those 2 seconds.

| Limit | What happens at the limit | Protects against |
|-------|---------------------------|------------------|
| `RLIMIT_CPU` | `SIGXCPU`, then `SIGKILL` | infinite loops |
| `RLIMIT_AS` | `malloc`/`mmap` fail (`ENOMEM`) | memory hogs |
| `RLIMIT_FSIZE` | `SIGXFSZ`, `write` fails `EFBIG` | filling the disk |
| `RLIMIT_NOFILE` | `open` fails `EMFILE` | fd leaks |
| `RLIMIT_NPROC` | `fork` fails `EAGAIN` | fork bombs ([lecture 4-5](4-5processes-management.md)!) |

```console
$ ./harness plans/limits.txt
🤖 step 1: ../spin
   ⚙️  killed by SIGXCPU, 1006 ms, 0 bytes
🤖 step 2: ../hog
   👀 malloc failed after 252 MB
```

- Limits are **per process**. For a **group** of processes Linux has **cgroups** (`memory.max`, `pids.max`): that is what `docker --memory --pids-limit` uses.
- 🍎 macOS: `RLIMIT_CPU` works, `RLIMIT_AS` is accepted but **not enforced** (so `hog` stops itself at 512 MB).

---

# 📂 Staying in the Workspace

```text
cat /etc/passwd             ⛔ absolute path
cat ../../../etc/passwd     ⛔ ".." escapes
cat link_to_etc/hostname    ⛔ a symlink to /etc inside the workspace! 😈
```

`realpath()` (C) or `Path.resolve()` (Python) follows symlinks, so we can check the real path. But:

```text
harness: realpath("data/file") → /home/u/ws/data/file   ✅ inside
   ...   meanwhile, another process: rm -r data; ln -s /etc data
tool:    open("data/file")      → /etc/file              😱
```

**Time Of Check To Time Of Use (TOCTOU)**: the check and the use are two system calls. The fix is to let the **kernel** check while it opens:

```c
struct open_how how = { .flags = O_RDONLY,
                        .resolve = RESOLVE_BENEATH | RESOLVE_NO_MAGICLINKS };
int fd = syscall(SYS_openat2, workspace_fd, path, &how, sizeof how);   // Linux ≥ 5.6
```

`./safe_open` shows `openat()` opening `evil/hostname` 😱 and `openat2(RESOLVE_BENEATH)` refusing it ✅. (🍎 macOS: `O_NOFOLLOW_ANY` refuses symlinks, but not `../`.)

---

# 🧅 Defense in Depth

![w:960](images/w13-sandbox-layers.svg)

- Inner layers are **our code**: easy to change, easy to get wrong.
- Outer layers are enforced by the **kernel**, for every syscall the tool makes, whatever language it is written in.
- `bwrap` and `docker` from the previous slides **are** the outer layers: namespaces, seccomp, cgroups, set up between `fork` and `exec`.

```console
$ unshare -rn sh -c 'cat /proc/net/dev'     # 🐧 a new, empty network namespace
    lo:       0       0 ...                 # only loopback: no way out 🔒
```

---

# 🦀 Rust Callout: the Same Runner

```rust
let (mut reader, writer) = std::io::pipe()?;          // one pipe for out + err
let mut cmd = Command::new(&args[0]);                 // no shell
cmd.args(&args[1..])
    .stdin(Stdio::null())
    .stdout(writer.try_clone()?).stderr(writer)
    .process_group(0);                                // setpgid(0, 0)
unsafe { cmd.pre_exec(|| {                            // runs between fork and exec
    setrlimit(Resource::RLIMIT_CPU, 1, 2)?; Ok(()) }); }
let mut child = cmd.spawn()?;
drop(cmd);   // !!! cmd still holds copies of the write end: no EOF until dropped
...
killpg(Pid::from_raw(child.id() as i32), Signal::SIGKILL);   // kill(-pgid)
child.wait()?;                                               // no zombie
```

- Same steps, same bug (`drop(cmd)` = `close(p[1])`). Full file: [`rust/src/bin/run_tool.rs`](13-harness/rust/src/bin/run_tool.rs)
- Codex CLI, one of the big harnesses, is written in Rust and does exactly this kind of work.

*(🦀 boxes are pattern-recognition only. You don't need to write Rust.)*

---

# 4️⃣ How Do We Measure Agents?

---

# 📏 The Metrics

| Metric | Question | How to measure |
|--------|----------|----------------|
| ✅ **success rate** | does it finish the task correctly? | benchmarks: SWE-bench Verified (real GitHub issues), Terminal-Bench 2.0 (terminal tasks); your own test tasks |
| ⏱️ **speed** | how long does the user wait? | time to first token, tokens per second, wall time per task, **model time vs tool time** |
| 🪙 **tokens** | how much text goes in and out? | `usage.input_tokens`, `usage.output_tokens` in every API response |
| 💰 **cost** | what does one task cost? | tokens × price; **cost per completed task**, not per request |
| 🎲 **reliability** | same task, 10 runs: how many succeed? | pass rate over many runs (models are not deterministic) |
| 🛡️ **safety** | how often did it try something blocked? | denied tool calls, approvals asked, sandbox violations |

Our harness prints the important ones after every run:

```console
📊 6 model calls | tokens: 3706 in + 309 out | ~$0.0210 | time: 2.59 s (model 2.47 s, tools 0.10 s)
```

Notice: **95% of the time is the model**. Making tools faster rarely matters; making fewer model calls does.

---

# 📈 Why Input Tokens Explode

The model is stateless, so **every** step sends the **whole** history again:

```console
🧠 step 1:  306 tokens in, 37 out
🧠 step 2:  392 tokens in, 23 out
🧠 step 3:  484 tokens in, 40 out
🧠 step 4:  681 tokens in, 157 out      ← the file content is now in the history
🧠 step 5:  884 tokens in, 23 out
🧠 step 6:  959 tokens in, 29 out       total: 3706 in, but only 309 out
```

- Step *n* costs about *n* × (average step size) → the total grows like **n²**. 📐
- A 50 MB log printed by a tool would be resent **every step**: that is why the harness **truncates** tool output.
- **Prompt caching**: the API can reuse the unchanged prefix of the request; cached input tokens cost only a small fraction of the normal price (5-10% on the Claude API). Harnesses keep the prefix **stable** to hit the cache.
- **Compaction**: when the history gets too long, summarize the old part and drop it (like a compacting garbage collector).

---

# 🧪 Experiment: One Agent or Many?

Task: count the `ERROR` lines in 8 log files (200 lines each). `swarm.py`, fake model with 0.3 s latency:

| Setup | model calls | input tokens | wall time |
|-------|------------:|-------------:|----------:|
| 🧍 one agent reads all 8 files (`--single`) | 9 | **101,835** | 3.2 s |
| 🐝 8 worker agents, **one at a time** (`--workers 1`) | 17 | 26,664 | 5.9 s |
| 🐝 8 worker agents **in parallel** (`--workers 8`) | 17 | 26,664 | **1.1 s** |

- One agent: every file it reads stays in its context and is **resent** at every later step.
- Workers: each one has a **fresh, small** context and returns only a **one-line report**.
- Parallel workers: same tokens, **5× faster** (the model calls overlap: it is I/O bound, like the thread pools of [lecture 7-8](7b-threads-ii.md)).
- ⚠️ This task is easy to split. Many tasks are not (next part).

---

# 5️⃣ Agent Swarms

---

# 🐝 What Is a Swarm?

A **multi-agent system** ("swarm") = several agents, each with its **own loop and own context**, working on one job.

Why?

- ⚡ **parallelism**: read 20 sources at once
- 🧠 **small contexts**: each agent sees only its part, so it stays focused and cheap
- 🎭 **specialization**: a planner, a coder, a tester, a reviewer, each with its own instructions and tools

What it costs (Anthropic's multi-agent research system, June 2025):

- agents use **~4×** the tokens of a chat; multi-agent systems use **~15×**
- it beat a single agent by **90.2%** on their research evaluation
- token usage alone explained **80%** of the differences in performance: more agents = more tokens = more work done
- but "most coding tasks involve fewer truly parallelizable tasks than research"

---

# 🧩 Swarm Patterns

![w:960](images/w13-swarm-patterns.svg)

| Pattern | When | System programming twin |
|---------|------|-------------------------|
| 🧭 orchestrator-worker (map-reduce) | many independent parts | thread pool, `fork` + `wait` |
| 🏭 pipeline | each step needs the previous result | `a \| b \| c` shell pipeline |
| 🔍 maker-checker | quality matters more than speed | a test harness |
| 🗣️ debate / voting | hard decisions, no ground truth | redundancy, majority vote |
| 🌳 hierarchical | very large jobs | a process tree |

---

# ⚠️ Swarms Have Concurrency Bugs Too

Everything from lectures 7-8 comes back, with agents instead of threads:

| Problem | Swarm version | Fix |
|---------|---------------|-----|
| 🏁 race condition | two agents edit the same file | give each agent its **own copy** (a `git worktree`), merge at the end |
| 🔒 deadlock | A waits for B's result, B waits for A | a coordinator that owns the plan; timeouts |
| 🔁 livelock | agent A "fixes" what B just changed, forever | one owner per file; step budgets |
| 🚦 overload | 50 agents hit the API rate limit at once | a **semaphore** / worker pool with a size limit |
| 💣 explosion | agents spawn agents that spawn agents | depth and count limits (the fork bomb of [lecture 4-5](4-5processes-management.md)!) |
| 📢 too much talk | workers send the coordinator 10 MB of notes | workers return **short summaries**, details go to files |

---

# 🐍 `swarm.py`: Orchestrator-Worker in 20 Lines

```python
def worker(name):               # map: one agent per file, fresh context each
    report = agent.run_agent(client, "You are a log worker. Read one file and report counts.",
                             "Summarize FILE: %s" % name, metrics, verbose=False)
    return "%s: %s" % (name, report)

with ThreadPoolExecutor(max_workers=args.workers) as pool:   # a worker pool (lecture 8)
    reports = list(pool.map(worker, names))

# reduce: one more agent merges the short reports (not the logs!)
final = agent.run_agent(client, "You are a summarizer.", "\n".join(reports), metrics)
```

```console
$ python3 py/swarm.py --base-url http://127.0.0.1:8765 --workers 8
   👷 service3.log   200 lines, 60 ERROR lines
   👷 service1.log   200 lines, 11 ERROR lines
   ...
🐝 8 workers in parallel -> 8 files, 210 ERROR lines in total. Most errors: service3.log.
📊 17 model calls | tokens: 26664 in + 326 out | ~$0.1132 | wall time 1.11 s
```

Here the orchestrator is **plain code**. In bigger systems the orchestrator is itself an agent that decides how to split the work (a "sub-agent" tool).

---

# 6️⃣ Tools and Communication

---

# 🛠️ How Does the Model "Call" a Tool?

The harness **describes** each tool with a name, a description and a JSON Schema (`agent.py`):

```python
@tool("bash", "Run a shell command in the project folder. No network. "
      "Times out after 10 s; output is cut after 2000 bytes.",
      {"command": {"type": "string"}}, ["command"])
def bash(command):
    return run_sandboxed(["sh", "-c", command])
```

The model answers with a **structured request**, never with an action:

```json
{ "type": "tool_use", "id": "toolu_01", "name": "bash", "input": { "command": "make test" } }
```

The harness runs it and sends back the result, linked by `id`:

```json
{ "type": "tool_result", "tool_use_id": "toolu_01", "content": "FAIL: mean = 3.33333 ...", "is_error": false }
```

- The tool **description is a guide**: "times out after 10 s" steers the model before it acts.
- An error is also a result (`is_error: true`): the model reads it and tries something else.

---

# 🌐 Talking to the LLM: It Is Just HTTP

```console
$ curl https://api.anthropic.com/v1/messages \
    -H "x-api-key: $ANTHROPIC_API_KEY" -H "anthropic-version: 2026-10-21" \
    -H "content-type: application/json" \
    -d '{"model": "claude-opus-5-5", "max_tokens": 16000,
         "messages": [{"role": "user", "content": "Hello"}]}'

{"id": "msg_...", "type": "message", "role": "assistant",
 "content": [{"type": "text", "text": "Hello! ..."}],
 "stop_reason": "end_turn", "usage": {"input_tokens": 8, "output_tokens": 12}}
```

- A request is a TCP connection + TLS + one HTTP POST with JSON ([lecture 10](10b-socket-programming.md)).
- `stop_reason` tells the loop what to do: `"tool_use"` → run tools and continue, `"end_turn"` → done.
- **Streaming**: with `"stream": true` the answer comes back piece by piece as *server-sent events* over the same connection, so the user sees text immediately.
- Other providers (OpenAI, Google, DeepSeek) and local model servers (Ollama, vLLM, llama.cpp) offer very similar JSON-over-HTTP APIs.
- `fake_llm_server.py` is **~150 lines of `http.server`** that speak this format. The real SDK cannot tell the difference. 🎭

---

# 🗺️ Who Talks to Whom?

```mermaid
flowchart LR
    U["👩‍💻 editor / terminal"] -- "ACP (JSON-RPC over pipes)" --> H["🧰 harness"]
    H -- "HTTPS + JSON (Messages API)" --> M["🧠 model"]
    H -- "MCP over stdio pipes" --> T1["🛠️ local tool server"]
    H -- "MCP over HTTP" --> T2["🌍 remote tool server"]
    H -- "A2A over HTTP" --> A["🤖 another company's agent"]
    F["📄 AGENTS.md, skills/"] -. "read at start" .-> H
```

| Protocol | Between | Transport | Format |
|----------|---------|-----------|--------|
| **Messages API** (and similar) | harness ↔ model | HTTPS | JSON, SSE for streaming |
| **MCP** (Model Context Protocol) | harness ↔ tools and data | **stdio pipes** or HTTP | JSON-RPC 2.0 |
| **ACP** (Agent Client Protocol) | editor ↔ agent | stdio pipes | JSON-RPC 2.0 |
| **A2A** (Agent2Agent) | agent ↔ agent, across companies | HTTP(S) | JSON-RPC (more bindings in 1.0), "agent cards" |

---

# 🔌 MCP: a Tool Server Is a Child Process with Two Pipes

`agent.py --server "python3 tool_server.py"` starts the server and talks **JSON lines** over its stdin/stdout ([lecture 9](9vm-ipc.md) pipes + framing):

```text
→ {"jsonrpc":"2.0","id":1,"method":"initialize","params":{...}}
← {"jsonrpc":"2.0","id":1,"result":{"serverInfo":{"name":"notes"},...}}
→ {"jsonrpc":"2.0","method":"notifications/initialized"}            (no id: no reply)
→ {"jsonrpc":"2.0","id":2,"method":"tools/list"}
← {"jsonrpc":"2.0","id":2,"result":{"tools":[{"name":"notes_add",...},{"name":"notes_list",...}]}}
→ {"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"notes_add","arguments":{"text":"..."}}}
← {"jsonrpc":"2.0","id":3,"result":{"content":[{"type":"text","text":"saved note #1"}]}}
```

- MCP was created by Anthropic (2024) and is now used by almost every harness: one tool server works with **all** of them. (A database, a browser, GitHub, Slack...)
- `print(json.dumps(reply), flush=True)`: forget the `flush` and the harness waits forever. (Buffering, [lecture 4-5](4-5processes-management.md)!)
- MCP, `AGENTS.md` and the goose agent were given to the **Linux Foundation's Agentic AI Foundation**; A2A (from Google, 2025) is also a Linux Foundation project, with 150+ supporting organizations and a 1.0 specification (2026).

---

# 🤖↔🤖 How Do Agents Talk to Each Other?

From simple to complex:

1. 📦 **return values**: a sub-agent is a function call; its final text is the result (`swarm.py`)
2. 📂 **files**: agents write plans, notes and results to a shared folder (simple, debuggable, but think about races!)
3. 📬 **queues**: workers take tasks from a queue and put results in another (producer-consumer, [lecture 8](8a-synchronization.md))
4. 🌍 **A2A**: an agent publishes an **agent card** (who am I, what can I do, where to reach me); another agent sends it **tasks** over HTTP and gets results or a stream of updates

Inside one harness, 1-3 are by far the most common. A2A is for agents owned by **different** teams or companies.

---

# 7️⃣ Known Tools (2026)

---

# 🧰 Popular Harnesses (snapshot: December 2026)

| Harness | From | Open source? | Notable design choice |
|---------|------|:---:|-----------------------|
| **Claude Code** | Anthropic | ❌ | terminal, IDE, web; hooks, sub-agents, skills, MCP, plugins; optional OS sandbox |
| **Codex CLI** | OpenAI | ✅ (Rust) | OS sandbox **on by default** (Linux namespaces / Landlock + seccomp, macOS Seatbelt) |
| **DeepSeek Harness** (`dsh`) | DeepSeek | ✅ (MIT) | "everything is a plugin"; CLI + local web UI; developer preview |
| **Gemini CLI** | Google | ✅ (TypeScript) | optional sandbox: containers or macOS Seatbelt |
| **GitHub Copilot**, **Cursor** | GitHub, Cursor | ❌ | agent inside the editor, CLI and cloud |
| **OpenCode** | open-source community | ✅ | client/server design, many model providers, permission rules |
| **Aider** | P. Gauthier | ✅ (Python) | one **git commit per edit**, lint + test feedback |
| **OpenHands** | All Hands AI | ✅ | every conversation in a **Docker** sandbox |
| **goose** | Linux Foundation (AAIF) | ✅ (Rust) | MCP-first: every capability is a tool server |
| **Hermes Agent** | Nous Research | ✅ | persistent memory, many sandbox back-ends |
| **Pi** | M. Zechner | ✅ | minimal: **4 tools** (read, write, edit, bash) |
| **mini-SWE-agent** | research | ✅ | about **100 lines**, a single `bash` tool |

⚠️ This list changes **every month**. The **architecture** changes much more slowly.

---

# ☁️ Hosted Agents and Building Blocks

**Run somewhere else** (the loop *and* the tools run in the provider's cloud):

- cloud coding agents: Codex (cloud), Claude Code on the web, Copilot coding agent: they work on a copy of your repository in a cloud VM/container and open a pull request
- agent platforms: e.g. **Claude Managed Agents** (Anthropic runs the loop and a sandbox container per session)
- sandbox services for your own harness: E2B (Firecracker microVMs), Modal (gVisor), Daytona, ...

**Libraries to build your own** (you host them):

- model SDKs with a tool loop: Anthropic SDK (tool runner), OpenAI Agents SDK, Google ADK
- a whole harness as a library: **Claude Agent SDK** (Claude Code's loop and tools)
- frameworks: LangGraph, Pydantic AI, ...

💡 A 2026 source-code study of 11 harnesses (Barbaste et al.) found that **none** of them import a general agent framework: they are hand-written programs. And **none** use vector databases to search code: they use `ripgrep`, `glob` and Markdown files. `grep` won. 🎉

---

# 🧱 How the Big Harnesses Isolate Tools

From the same study (Barbaste et al., 2026), plus the tools' documentation:

| Harness | Isolation of tool commands |
|---------|-----------------------------|
| Codex CLI | **on by default**: Linux namespaces (bubblewrap) or Landlock + seccomp; Seatbelt on macOS |
| Claude Code | opt-in OS sandbox (bubblewrap / Seatbelt), permission rules, git worktrees for sub-agents |
| Gemini CLI | selectable: containers (Docker/Podman, ...) or Seatbelt |
| OpenHands | Docker containers |
| Aider, OpenCode | no OS sandbox: permission rules and user approval only |

Two lessons:

- Size does not predict safety: some very large harnesses have **no** OS isolation.
- The strongest ones use **exactly** the kernel features from Part 3: namespaces, seccomp, Landlock, Seatbelt.

---

# 8️⃣ Build One

---

# 🏗️ The Seven Subsystems

![w:960](images/w13-harness-architecture.svg)

Barbaste et al. (2026) find the same **seven subsystems** in every harness they studied. Small harnesses have tiny versions; big ones have huge versions. Our `agent.py` has all seven in ~300 lines.

---

# 🐍 `agent.py`: The Map

| # | Subsystem | In `agent.py` | Lines |
|---|-----------|---------------|------:|
| 1 | 🔁 loop | `run_agent()`: call model, run tools, repeat, `MAX_STEPS` | ~40 |
| 2 | 🌐 LLM client | `anthropic` SDK, `make_client()` (real API or the fake server) | ~10 |
| 3 | 🛠️ tools | `@tool` registry: `bash`, `read_file`, `write_file` | ~30 |
| 4 | 🧠 context | `AGENTS.md` in the system prompt, output truncation (head + tail) | ~10 |
| 5 | 🛡️ safety | `sandbox_prefix()`, `child_limits()`, timeouts, process groups, hooks, workspace check | ~70 |
| 6 | 👥 sub-agents | `swarm.py` reuses `run_agent()` with a fresh context per worker | ~20 |
| 7 | 🧩 extensibility | `plugins/*.py` (in-process), `--server` (MCP-style, out-of-process), `--hook` | ~60 |

```console
$ python3 py/fake_llm_server.py &                              # terminal 1 (or &)
$ python3 py/agent.py --base-url http://127.0.0.1:8765          # offline, free
$ python3 py/agent.py                                           # a real model (needs credentials)
```

---

# 🔁 The Loop (the Heart)

```python
def run_agent(client, system, task, metrics, log=None):
    messages = [{"role": "user", "content": task}]
    tools = [t["schema"] for t in TOOLS.values()]
    for _ in range(MAX_STEPS):                               # budget!
        response = client.beta.messages.create(
            model=MODEL, max_tokens=16000, system=system, tools=tools, messages=messages,
            betas=["server-side-fallback-2026-07-01"], fallbacks="default")
        metrics.input_tokens += response.usage.input_tokens  # the WHOLE history, again
        messages.append({"role": "assistant", "content": response.content})
        if response.stop_reason != "tool_use":
            return "".join(b.text for b in response.content if b.type == "text")
        results = []
        for block in response.content:
            if block.type == "tool_use":
                output, is_error = call_tool(block.name, block.input)   # hook + sandbox
                results.append({"type": "tool_result", "tool_use_id": block.id,
                                "content": output, "is_error": is_error})
        messages.append({"role": "user", "content": results})   # ALL results, one message
    return "(stopped: step budget used up)"
```

That's it. Everything else in a harness exists to make **this loop** safe, cheap and useful.

---

# 🛡️ Running a Tool (Python Version of `run_tool.c`)

```python
def child_limits():                    # preexec_fn: runs between fork and exec
    resource.setrlimit(resource.RLIMIT_CPU, (5, 6))

def run_sandboxed(argv):
    cmd = sandbox_prefix(SANDBOX, str(WORKSPACE)) + argv
    p = subprocess.Popen(cmd, cwd=WORKSPACE, stdin=subprocess.DEVNULL,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         start_new_session=True,           # setsid(): own process group
                         preexec_fn=child_limits)
    try:
        out, _ = p.communicate(timeout=TOOL_TIMEOUT)
    except subprocess.TimeoutExpired:
        os.killpg(p.pid, signal.SIGKILL)                   # kill(-pgid, SIGKILL)
        if SANDBOX == "docker":   # the docker CLI is not the container! stop that too
            subprocess.run(["docker", "kill", "agent-tool-%d" % os.getpid()])
        out, _ = p.communicate()
    text = out.decode(errors="replace")
    if len(text) > MAX_OUTPUT:                             # protect the context window
        text = text[:MAX_OUTPUT // 2] + "\n[... cut ...]\n" + text[-MAX_OUTPUT // 2:]
    return text
```

Every line maps to a line of `run_tool.c`. Note the Docker trap: killing the `docker` **client** process does not stop the **container**. 🪤

---

# 🪝 Hooks: Policy as a Separate Program

A **hook** runs **before** every tool call. JSON on stdin, the answer is the **exit status** ([lecture 4-5](4-5processes-management.md)):

```python
#!/usr/bin/env python3          # hooks/deny_rm.py
call = json.load(sys.stdin)     # {"tool": "write_file", "input": {"path": "mean.c", ...}}
if call["tool"] == "write_file" and call["input"]["path"].endswith(".c"):
    print("policy: C files are read-only for agents in this project", file=sys.stderr)
    sys.exit(2)                 # 2 = block, stderr = the reason the model sees
sys.exit(0)                     # 0 = allow
```

```console
$ python3 py/agent.py --base-url http://127.0.0.1:8765 --hook hooks/deny_rm.py
   🛠️  write_file({"path": "mean.c", "content": "..."})
      ⛔ policy: C files are read-only for agents in this project
```

- The same convention as Claude Code's `PreToolUse` hooks: **exit 2 blocks** the call.
- If the hook crashes or hangs, the harness **fails closed**: the call is blocked.

---

# 🧩 Plugins: Three Ways to Add Tools

| Way | How | Speed | Isolation | Real examples |
|-----|-----|-------|-----------|---------------|
| 📥 **in-process** | `import` a Python file, call `setup(register)` | ⚡ a function call | ❌ runs with all of the harness's rights | editor extensions, our `plugins/` |
| 🔌 **tool server** | start a child process, JSON-RPC over pipes or HTTP | 🐢 IPC per call | ✅ own process; can be sandboxed | **MCP servers** |
| 🪝 **hook / script** | `exec` a program at an event, read its exit status | 🐢 `fork`+`exec` per event | ✅ own process | hooks, skills with scripts |
| 📚 **skill** | a folder: `SKILL.md` instructions + scripts, loaded only when needed | free until used | (scripts run as tools) | Agent Skills |

It is the same trade-off as **threads vs processes** ([lecture 7a](7a-threads-intro.md)): sharing an address space is fast, a separate process is safe.

---

# 🧩 Plugins in `agent.py`

```python
def load_plugins(folder):                       # 📥 in-process
    for path in sorted(pathlib.Path(folder).glob("*.py")):
        spec = importlib.util.spec_from_file_location("plugin_" + path.stem, path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)         # runs the plugin's code IN our process
        module.setup(register)

class ToolServer:                               # 🔌 out-of-process (MCP-style)
    def request(self, method, params=None):
        self.next_id += 1
        self.p.stdin.write(json.dumps({"jsonrpc": "2.0", "id": self.next_id,
                                       "method": method, "params": params or {}}) + "\n")
        return json.loads(self.p.stdout.readline())["result"]   # one JSON object per line
```

```console
$ python3 py/agent.py --base-url http://127.0.0.1:8765 --system "plugin demo" \
      --plugins plugins --server "python3 tool_server.py"
🧰 tools: read_file, write_file, bash, word_count, notes_add, notes_list | sandbox: none
   🛠️  word_count({"path": "mean.c"})                       👀 20 lines, 82 words, 443 bytes
   🛠️  notes_add({"text": "mean.c has a loop that starts at 1"})   👀 saved note #1
```

🐛 `plugins/word_count.py` has a deliberate bug: it **forgets the workspace check**. In-process plugins can break every promise the harness makes. Find it!

---

# 🔑 Using a Real Model

```console
$ pip install anthropic
$ ant auth login                 # or: export ANTHROPIC_API_KEY=...
$ python3 py/agent.py --sandbox bwrap "The tests fail. Make them pass."
```

- Drop `--base-url`, and the same code talks to the real API. Nothing else changes: that is the point of a clean harness.
- A real model **decides by itself**: it may run different commands, in a different order, than our fake one. That is why the sandbox matters more with a real model. 🧱
- Real runs cost **real money**: watch the 📊 line. Start with the fake server.

---

# ✅ Design Principles (What the Good Harnesses Agree On)

1. 🔁 **Keep the loop simple.** Complexity goes into tools and checks, not the loop.
2. 💰 **Budget everything:** steps, wall time, CPU, memory, output bytes, tokens, money.
3. 🧱 **Least privilege + defense in depth:** rules *and* a kernel sandbox.
4. 🔒 **Fail closed:** if a check crashes or times out, the answer is "no".
5. 📡 **Fast deterministic sensors first:** compiler, tests, linters.
6. ✂️ **Protect the context:** truncate output, small sub-agent reports, stable prefix for caching.
7. 📜 **Log everything:** transcripts (JSONL, `O_APPEND`) for debugging, resuming and measuring.
8. 🗣️ **Write for the model:** clear tool descriptions and error messages are guides.

---

# 📋 Summary

| Part | Take-away |
|------|-----------|
| 🤖 agent | a model calling tools **in a loop**; the model is stateless, the harness keeps the state |
| 🎯 harness engineering | the program around the model decides cost, speed, quality and **safety** |
| 🏠 where to run | child process → OS sandbox → container → gVisor → microVM → cloud: more isolation, more overhead |
| 📏 metrics | success rate, wall time (mostly model time), tokens (grow ~n²), **cost per completed task** |
| 🐝 swarms | parallel, small contexts, but ~15× tokens and all the concurrency bugs of lectures 7-8 |
| 🔌 communication | HTTPS+JSON to the model, MCP (pipes/HTTP) to tools, ACP to editors, A2A between agents |
| 🛠️ building one | ~300 lines of Python, or `fork`/`exec`/`pipe`/`poll`/`setrlimit`/`kill` in C |

> 🧠 The model is the new part. **The harness is system programming.**

---

# 🧪 Try It Yourself (Optional)

1. ▶️ Run `py/test.sh` and the C `test.sh`. Read one transcript (`transcript.jsonl`) line by line.
2. 📏 Change `LATENCY` in `fake_llm_server.py` and re-run `swarm.py` with 1, 2, 4, 8 workers. Plot wall time.
3. 🐛 Fix the workspace bug in `plugins/word_count.py`.
4. ✂️ Make the harness stop when the same tool call repeats 3 times (loop detection).
5. 🧱 Run `bench_sandboxes.py` on your own machine (🍎 or 🐧). Which option would you pick for 300 tool calls?
6. 🔑 With an API key: give the real model a different bug in `demo_project/` and watch what it does.

---

# 📚 References

**Harness engineering**

- V. Trivedy, [The Anatomy of an Agent Harness](https://www.langchain.com/blog/the-anatomy-of-an-agent-harness), LangChain blog, March 2026
- B. Böckeler, [Harness engineering for coding agent users](https://martinfowler.com/articles/harness-engineering.html), martinfowler.com, April 2026
- P. Barbaste et al., [Harness Engineering: Anatomy, Architecture, and Evolution of Coding Agents. A Source-Code Study of Eleven Systems](https://arxiv.org/abs/2609.00006), arXiv, 2026
- Anthropic, [How we built our multi-agent research system](https://www.anthropic.com/engineering/multi-agent-research-system), June 2025
- A. Osmani, [Agent Harness Engineering](https://addyosmani.com/blog/agent-harness-engineering/)

**Protocols and tools**

- [Model Context Protocol](https://modelcontextprotocol.io/), [AGENTS.md](https://agents.md/), [A2A one year on (Linux Foundation, April 2026)](https://www.linuxfoundation.org/press/a2a-protocol-surpasses-150-organizations-lands-in-major-cloud-platforms-and-sees-enterprise-production-use-in-first-year)
- [DeepSeek Harness](https://github.com/deepseek-ai/deepseek-harness)
- [AI agent sandboxing: process sandboxes vs containers vs gVisor vs microVMs (2026)](https://aiengineerinsights.com/blog/ai-agent-sandboxing/)

**System calls used today**

- `man 2 setrlimit`, `man 2 setpgid`, `man 2 openat2`, `man 2 poll`, `man 7 namespaces`, `man 7 cgroups`, `man 7 landlock`, `man 2 seccomp` (all on [man7.org](https://man7.org/linux/man-pages/))
- Michael Kerrisk, *The Linux Programming Interface*: ch. 34 (process groups), ch. 36 (resource limits)
