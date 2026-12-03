
# 🚦 Signals & Event-Driven Programming  

📂 All code for this lecture is in [`11-signals/`](11-signals/) (`make` builds the C examples; the 🦀 Rust examples are in [`11-signals/rust/`](11-signals/rust/), run them with `cargo run --bin <name>`).

---

## 🎮 Event-Driven Programming (EDP)

### Two Programming Paradigms
```mermaid
graph LR
A[Imperative] --> B[Step-by-Step Execution]
C[Event-Driven] --> D[React to Events]
```

- **Traditional Approach**: Code runs top-to-bottom  
- **EDP**: Program sleeps until **events** occur  
- 🔑 Key Concept: *Inversion of Control*

---

## 🖥️ Java Swing Example

### Event Handling Components
```mermaid
flowchart TB
E[Button Click] --> F[Event Object]
F --> G[Event Listener]
G --> H[Handler Code]
```

**Key Terms**:
- 📩 Event Source (e.g., JButton)
- 👂 Event Listener (implements ActionListener)
- 🎚️ Event Loop (Managed by GUI Thread)

---

## 🧑‍💻 Java Code Breakdown

```java
// 🎯 Event Handler 1: Modify Button Text
class TextChanger implements ActionListener {
    @Override
    public void actionPerformed(ActionEvent e) {
        JButton btn = (JButton)e.getSource();
        btn.setText("Clicked!");  // 🖱️ Update UI
    }
}

// 🔔 Event Handler 2: Log to Console
class Logger implements ActionListener {
    @Override
    public void actionPerformed(ActionEvent e) {
        System.out.println("Event detected!");  // 📝 Logging
    }
}
```

---

## 🧩 Event Registration

```java
public static void main(String[] args) {
    JButton button = new JButton("Click Me!");
    button.addActionListener(new TextChanger());  // 🏗️ Add 1st handler
    button.addActionListener(new Logger());       // ➕ Add 2nd handler
    
    // 🖼️ GUI Setup
    JFrame frame = new JFrame();
    frame.add(button);
    frame.setVisible(true);
}
```

💡 **Multiple Handlers**: Both execute on same event!

---

## 🌐 The Same Idea in JavaScript

```javascript
// Browser: register callbacks, the event loop calls them later
button.addEventListener("click", () => button.textContent = "Clicked!");
button.addEventListener("click", () => console.log("Event detected!"));

// Node.js: a UNIX signal is just another event!
process.on("SIGINT", () => {          // Ctrl-C
    console.log("cleaning up...");
    process.exit(0);
});
```

💡 GUI clicks, network data, timers and **signals** are all *events*: the program registers a **callback (handler)** and the system calls it when the event happens.

- Today we see the lowest-level version of this idea: the **kernel** calling a function in your process.

---

## ⚡ Signals: Process-Level Events

### UNIX Signal Basics
```mermaid
flowchart LR
    U["⌨️ User actions: Ctrl-C, Ctrl-Z"] --> K((Kernel))
    S["🧠 System events: bad pointer, child exit, broken pipe"] --> K
    P["📨 Other processes: kill()"] --> K
    K -->|"signal = small integer"| T["🎯 Target process"]
```

- **Signal**: Software interrupt delivered to process  
- 📨 Examples: SIGINT (Ctrl-C), SIGSEGV (Segfault), SIGKILL
- 🔢 A signal carries **only its number** (no data), which is why it is a *notification*, not a message.

---

## 🔄 The Life of a Signal

![w:960](images/w11-signal-lifecycle.svg)

- **Generated** → the kernel marks it **pending** (one bit per signal type).
- If the signal is **blocked** (in the process/thread *signal mask*), it waits.
- Otherwise it is **delivered**: default action, ignored, or your **handler** runs.
- ⚠️ Standard signals **do not queue**: five `SIGCHLD`s while one is pending = one delivery.

---

## 👀 Signals You Already Met

| What you did | Signal | Lecture |
|--------------|--------|---------|
| Pressed Ctrl-C in your shell (lab 4) | `SIGINT` | 4-5 processes |
| Dereferenced a bad pointer | `SIGSEGV` | 2-3 C memory model |
| A child exited and became a zombie | `SIGCHLD` | 4-5 processes |
| `yes \| head -1` (writer outlives reader) | `SIGPIPE` | 9 pipes / IPC |
| `signal(SIGCHLD, SIG_IGN)` in the fork echo server | `SIGCHLD` | 10b sockets |
| `assert()` failed / `abort()` | `SIGABRT` | 1 tools |

```bash
$ yes | head -1          # head exits, yes is killed by SIGPIPE
y
$ ./segv; echo $?        # exit status 128 + signal number
Segmentation fault (core dumped)
139                      # 128 + 11 (SIGSEGV)
```

---

## 📟 Common UNIX Signals

| Signal   | Value (x86/ARM) | Default action | Description           |
|----------|-----------|-----------|-----------------------|
| SIGHUP   | 1         | Terminate | Terminal closed (hangup) |
| SIGINT   | 2         | Terminate | Keyboard interrupt (Ctrl-C) |
| SIGQUIT  | 3         | Core dump | Keyboard quit (Ctrl-\\) |
| SIGABRT  | 6         | Core dump | `abort()`, failed `assert()` |
| SIGKILL  | 9         | Terminate | Forceful kill         |
| SIGUSR1/2 | 10 / 12  | Terminate | Free for your program to use |
| SIGSEGV  | 11        | Core dump | Invalid memory access |
| SIGPIPE  | 13        | Terminate | Write to pipe/socket with no reader |
| SIGALRM  | 14        | Terminate | Timer from `alarm()`  |
| SIGTERM  | 15        | Terminate | Polite "please exit" (default of `kill`) |
| SIGCHLD  | 17        | Ignore    | Child stopped or exited |
| SIGCONT  | 18        | Continue  | Resume stopped process|
| SIGSTOP  | 19        | Stop      | Pause process (cannot be caught) |
| SIGTSTP  | 20        | Stop      | Keyboard stop (Ctrl-Z) |
| SIGIO    | 29        | Terminate | I/O is possible on an fd (lab 11) |

🔔 **Important**: SIGKILL (and SIGSTOP) cannot be caught, blocked or ignored!

📌 Numbers differ between CPU architectures (e.g., SIGSTOP is 17 on Alpha/SPARC and 23 on MIPS; SIGCONT is 19 and 25), so always use the **names** in code. See `man 7 signal` and `kill -l`.

---

## 🖥️ Signal Generation Demo

**Terminal Session**:
```bash
$ ./myprogram &  # 🏃 Run in background
[1] 1234

$ kill -SIGSTOP 1234  # ⏸️ Freeze process
$ kill -SIGCONT 1234  # ▶️ Resume process
$ kill -9 1234        # ☠️ Force kill
$ kill -l             # 📜 List all signal names/numbers
```

**C Program**:
```c
printf("My PID: %d\n", getpid());  // 📟 Display process ID
while(1) { /*...*/ }  // ♾️ Infinite loop for testing
```

---

## 📨 Sending Signals From Code: `kill()`

```c
// fork_sigint.c: start N children, then stop them with SIGINT
if ((pid[i] = fork()) == 0)
    while (1) ;                      // 👶 child: infinite loop
...
kill(pid[i], SIGINT);                // 📨 parent: send the signal
...
pid_t wpid = wait(&child_status);    // 🧹 reap (lecture 4-5)
if (WIFSIGNALED(child_status))       // how did it end?
    printf("Child %d terminated with signal %d\n", wpid, WTERMSIG(child_status));
```

- `kill(pid, sig)` = "send", not necessarily "kill" 😄. `raise(sig)` sends to yourself.
- The shell's `kill` command and Ctrl-C use the same mechanism.

---

# 🦀 Rust Callout: sending a signal

```rust
// rust/src/bin/kill_child.rs  (crate: nix, a thin wrapper of the C calls)
use nix::sys::signal::{kill, Signal};
use nix::unistd::Pid;
use std::os::unix::process::ExitStatusExt;

let mut child = Command::new("sleep").arg("100").spawn()?;    // fork + exec
kill(Pid::from_raw(child.id() as i32), Signal::SIGINT).expect("kill"); // kill(pid, SIGINT)
let status = child.wait()?;                                   // waitpid
println!("signal = {:?}", status.signal());                   // Some(2) = WTERMSIG
```

- Rust's standard library has **no** signal API: crates such as `nix`, `signal-hook` and `tokio` wrap the C calls.
- 🌐 JavaScript (Node.js): `process.kill(pid, "SIGINT")`, and `child.on("exit", (code, signal) => ...)`.

*(🦀 boxes are pattern-recognition only. You don't need to write Rust.)*

---

## 🚨 Signal Handling Challenges

### The Reentrancy Problem
```mermaid
graph TD
A[Main Program] --> B[printf]
C[Signal Handler] --> D[printf]
```

⚠️ **Danger**: Both contexts using same non-reentrant function!

- `main` is inside `printf` (or `malloc`), halfway through updating the stdio buffer / heap free list, maybe **holding its internal lock**.
- The signal arrives, the handler calls `printf` again: it sees a half-updated buffer 💥, or waits forever for the lock that `main` holds 🔒 (deadlock in a **single** thread!).
- The handler is like a second thread that starts at the worst moment, but you **cannot** use a mutex to protect against it.

---

## 🛡️ Safe Signal Handling

### Golden Rules:
1. 🚫 Never use complex I/O in handlers (`printf`, `malloc`, ...)
2. 🔌 Keep handlers simple (flag setting only)
3. 🔄 Use **`volatile sig_atomic_t`** variables for flags
4. 💾 If you call a function that may change `errno`, save and restore it

```c
volatile sig_atomic_t emergency_flag = 0;

void handler(int sig) {
    emergency_flag = 1;  // 🚩 Safe!
}
```

- `volatile`: the compiler must re-read the variable every time (it may change "behind its back").
- `sig_atomic_t`: an integer type that is read/written in **one** step, so `main` never sees half of a write.

---

## 🔄 Signal Handling Flow

```mermaid
sequenceDiagram
    participant Kernel
    participant Process
    participant Handler
    
    Kernel->>Process: Deliver Signal (on return from kernel mode)
    Process->>Handler: Jump to Handler (main code is paused)
    Handler->>Handler: Set Flag
    Handler->>Kernel: return (sigreturn)
    Kernel->>Process: Resume main code where it stopped
```

💡 **Key Insight**: Handler execution pauses normal program flow!

---

## 🛠️ Signal Management Tools

### Comparison: signal() vs sigaction()
| Feature        | signal() | sigaction() |
|----------------|----------|-------------|
| Portability    | ❌ (behavior differs between systems)      | ✅ (POSIX)  |
| Restart Support| ❌ (you cannot choose) | ✅ (`SA_RESTART`) |
| Signal Masking | ❌       | ✅ (`sa_mask`) |
| Extra info (sender PID, payload) | ❌ | ✅ (`SA_SIGINFO`) |

📌 `signal()` is fine for quick demos and for `SIG_IGN` / `SIG_DFL`; on old System V systems the handler was even reset to default after each delivery.

🔧 **Best Practice**: Always use `sigaction()` for production code!

---

## 🧰 sigaction() in Action

```c
struct sigaction sa;
sa.sa_handler = graceful_exit;  // 🎯 Set handler
sigemptyset(&sa.sa_mask);       // 🚫 Block no EXTRA signals during handler
sa.sa_flags = SA_RESTART;       // 🔄 Restart interrupted syscalls

sigaction(SIGTERM, &sa, NULL);  // 💾 Register handler
```

⚙️ **Flags**:  
- SA_RESTART: Auto-restart system calls (`read`, `accept`, ...) instead of failing with `EINTR`  
- SA_NOCLDSTOP: No `SIGCHLD` when a child only *stops* (only when it exits)  
- SA_SIGINFO: Use the 3-argument handler `void h(int, siginfo_t *, void *)` (sender PID, payload)  

💡 The signal being handled is **automatically blocked** while its handler runs (unless `SA_NODEFER`); `sa_mask` adds more.

📂 Full example: [`graceful_exit.c`](11-signals/graceful_exit.c) (Ctrl-C / `kill` → clean exit, `kill -USR1` → "reload").

---

# 🦀 Rust Callout: the flag pattern

```rust
// rust/src/bin/flag.rs  (crate: signal-hook)
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;

let stop = Arc::new(AtomicBool::new(false));               // ≈ volatile sig_atomic_t
signal_hook::flag::register(SIGINT, Arc::clone(&stop))?;   // ≈ sigaction + tiny handler
signal_hook::flag::register(SIGTERM, Arc::clone(&stop))?;

while !stop.load(Ordering::Relaxed) {
    do_work();
}
println!("cleanup, bye!");     // normal code, not a handler: println! is OK
```

- Rust does not let you write an arbitrary handler easily (it would be `unsafe`): the crate gives you the **safe** pattern only.
- 🌐 JavaScript: `process.on("SIGINT", cb)` never runs `cb` inside the real handler; Node's event loop calls it later as a normal callback (the same flag idea, done for you).

---

## 🛑 Blocking Signals

### Why Block?
- 🚧 Critical sections
- 🛡️ Prevent signal storms

```c
sigset_t block_set;
sigemptyset(&block_set);
sigaddset(&block_set, SIGINT);  // 🚫 Block Ctrl-C

// 🔒 Apply to the process (single-threaded programs; use pthread_sigmask with threads)
sigprocmask(SIG_BLOCK, &block_set, NULL); 
```

- A blocked signal is **not lost**: it stays **pending** and is delivered when you unblock it.
- 📂 [`block_unblock_siprocmask.c`](11-signals/block_unblock_siprocmask.c): block SIGINT, `kill` yourself, check `sigpending()`, unblock → the process dies only now.
- 📂 [`signal_mask.c`](11-signals/signal_mask.c): block SIGINT and try Ctrl-C (nothing happens; use `kill -9`).

---

## ⏳ Waiting for a Signal: `pause()` vs `sigsuspend()`

```c
while (!flag)      // ❌ race: the signal may arrive HERE,
    pause();       //    then pause() sleeps forever
```

```
main:      test flag────┐           pause().............sleeping forever
                        │
signal:                 └──▶ handler sets flag=1, returns
```
---

```c
sigprocmask(SIG_BLOCK, &mask, &prev);   // block SIGCHLD first
...                                     // fork(), etc.
while (!pid)
    sigsuspend(&prev);  // ✅ atomically: unblock + sleep, then re-block
```
`sigsuspend(&prev)` is a single system call that does three things atomically:
- Set the mask to prev (i.e. unblock whatever prev had unblocked — here SIGCHLD),
- Sleep until a signal that is not blocked arrives,
- On return, restore the previous mask (re-block SIGCHLD).   
  
Same idea as `pthread_cond_wait()` (lecture 8): *unlock + sleep* must be one atomic step.  
> 📂 [`wait_sigsuspend.c`](11-signals/wait_sigsuspend.c), [`pause_sig.c`](11-signals/pause_sig.c)

---

## 🔄 Signal Mask Lifecycle

```mermaid
stateDiagram-v2
    [*] --> Blocked: sigprocmask(SIG_BLOCK)
    Blocked --> Unblocked: sigprocmask(SIG_UNBLOCK)
    Unblocked --> Blocked: Another SIG_BLOCK
    Unblocked --> [*]: Process Exit
```

📌 **Remember**: Masks are inherited across fork() (and kept across exec())! The child starts with **no pending** signals.

---

## 📚 Part 1 Summary

1. 🎮 EDP: React to events rather than sequential execution  
2. ⚡ Signals: Process-level interrupts with predefined meanings  
3. 🛡️ Safety: Avoid async-unsafe functions in handlers  
4. 🔧 Management: Prefer sigaction() over signal()  
5. 🚧 Blocking: Control when signals are processed  

➡️ **Next**: Signal Handling in Multithreaded Programs!

---

# 🧵 Signals in Threads & Advanced Patterns  

---

## 🧶 Multithreaded Signal Handling

### Key Challenges
```mermaid
flowchart TB
    A[Main Thread] --> B[Thread 1]
    A --> C[Thread 2]
    D[SIGINT] -->|Who handles?| B
    D -->|Who handles?| C
```

- 🌐 **Shared Disposition**: Signal handlers are *process-wide*
- 🎭 **Per-Thread Masks**: Each thread can filter signals independently
- ☠️ **SIGKILL/SIGSTOP**: Always affect entire process
- 🎯 A signal sent to the **process** (`kill`) is delivered to **one** thread that does not block it (any one!)

![w:960](images/w11-signals-threads.svg)

---

## 🛡️ Thread Signal Protection

### pthread_sigmask Pattern
```c
sigset_t mask;
sigemptyset(&mask);
sigaddset(&mask, SIGINT);  // 🚫 Block Ctrl-C

// 🔒 Applies to the CALLING thread; threads created after this inherit it
pthread_sigmask(SIG_BLOCK, &mask, NULL); 

pthread_create(&tid, NULL, worker_thread, NULL);  // 🧵 New thread
```

💡 **Pro Tip**: Set masks in main() before spawning threads!

---

## 📨 Sending Signals to Threads

### Targeted Delivery with pthread_kill
```c
void* worker(void* arg) {
    // 🔕 Looks per-thread, but dispositions are PROCESS-wide:
    //    now the WHOLE process ignores SIGUSR1
    signal(SIGUSR1, SIG_IGN);
    /* ... */
}

int main() {
    pthread_t tid;
    pthread_create(&tid, NULL, worker, NULL);
    
    // 💌 Send signal to specific thread
    pthread_kill(tid, SIGUSR1);  // ❗ Still ignored! (if worker already ran signal())
}
```

⚠️ **Warning**: `pthread_kill(tid, SIGKILL)` terminates entire process!

💡 To make only *one* thread deaf to a signal, **block** it with `pthread_sigmask` in that thread (masks are per thread, handlers are not).

---

## 👶 Child Process Signal Inheritance

### fork() Behavior
```mermaid
flowchart LR
    P["👨 Parent"] -->|"fork()"| C["👶 Child"]
    PM["Parent signal mask"] -->|copied| CM["Child signal mask"]
    PH["Parent signal handlers"] -->|copied| CH["Child signal handlers"]
    PP["Parent pending signals"] -.->|"NOT copied"| CP["Child: none pending"]
```

**exec() Reset**:
- Caught signals (with a handler) are reset to default: the handler code is gone with the old program!
- Ignored signals (`SIG_IGN`) stay ignored (this is how `nohup` works)
- Mask preserved, pending signals preserved

---

## 🚦 Signal Handling in fork()/exec()

### Common Pattern for Daemons
```c
if (fork() == 0) {  // 👶 Child
    setsid();  // 🔄 New session
    signal(SIGHUP, SIG_IGN);  // 🛡️ Immune to hangup
    
    execvp("./daemon", args);  // 🆕 New program
    // Handlers reset to default, but SIGHUP stays IGNORED and the mask is kept!
}
```

---

## 🧹 SIGCHLD: Reaping Children Without Blocking

Lecture 4-5: a child that exits becomes a **zombie** until the parent calls `wait`. With `SIGCHLD` the parent is *notified* instead of blocking:

```c
// sigchld_reap.c
void on_sigchld(int sig) {
    int saved = errno;                        // waitpid may change errno
    while (waitpid(-1, NULL, WNOHANG) > 0)    // 🔁 loop: signals don't queue!
        reaped++;
    errno = saved;
}
...
sa.sa_handler = on_sigchld;
sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
sigaction(SIGCHLD, &sa, NULL);
```

- `waitpid` is async-signal-safe ✅; `WNOHANG` makes it return immediately when no child is done.
- If you never need the exit status: `signal(SIGCHLD, SIG_IGN)` (the fork echo server in 10b) and the kernel reaps them for you.
- Your lab 4 shell can use this for background jobs (`sleep 10 &`).

---

## 🔐 Signal Safety Deep Dive

### Async-Safe Functions (Partial List)

| ✅ Safe in a handler | ❌ Never Use |
|----------------------|--------------|
| writes to `volatile sig_atomic_t` | `malloc()` / `free()` |
| `read()` / `write()` | `printf()` and other `stdio` |
| `_exit()` | `exit()` (runs `atexit` handlers, flushes stdio) |
| `signal()`, `sigaction()`, `kill()` | `pthread_mutex_lock()` |
| `waitpid()`, `close()` | C++ STL containers (they allocate) |

📜 Full list: `man 7 signal-safety`.

---

## 🛠️ Advanced Signal Blocking

### Critical Section Protection
```c
void bank_transfer() {
    sigset_t old, block;
    sigfillset(&block);  // 🚧 Block everything
    
    // 🔒 Enter critical section
    pthread_sigmask(SIG_BLOCK, &block, &old);
    
    /* 💰 Modify shared account balance */
    
    // 🔓 Restore original mask
    pthread_sigmask(SIG_SETMASK, &old, NULL);
}
```

- `sigfillset` cannot block SIGKILL/SIGSTOP (they are silently skipped).
- ⚠️ This protects against **handlers** in *this* thread only; other threads still need a **mutex** (lecture 8).

---

## 🌐 Process-Wide Signal Strategies

### Three Architectural Approaches
```mermaid
graph TD
    A[Design 1: Dedicated Signal Thread] --> B[Handles all signals]
    C[Design 2: Main Thread Polling] --> D[Checks flag periodically]
    E[Design 3: Per-Thread Handling] --> F[Custom masks per thread]
```

---

## 📡 Design 1 in Code: a Dedicated Signal Thread

```c
// sigwait_thread.c
sigemptyset(&set);
sigaddset(&set, SIGINT);
sigaddset(&set, SIGTERM);
pthread_sigmask(SIG_BLOCK, &set, NULL);   // 1. block in main, BEFORE threads

pthread_create(&st, NULL, signal_thread, NULL);   // 2. all threads inherit the mask
...
void *signal_thread(void *arg) {
    int sig;
    sigwait(&set, &sig);       // 3. sleep until SIGINT/SIGTERM is pending 
    // ⚠️ only ONE signal is consumed, you need a loop

    printf("got %d\n", sig);   // 🎉 normal thread code: printf, mutex... all OK
    running = 0;               // tell the workers to stop (should be atomic)
    return NULL;
}
```

✅ No handler at all, so no async-signal-safety rules: the signal becomes a normal **event** for one thread.

---

# 🦀 Rust Callout: a signal thread

```rust
// rust/src/bin/sigthread.rs  (crate: signal-hook)
use signal_hook::{consts::*, iterator::Signals};

let mut signals = Signals::new([SIGINT, SIGTERM, SIGUSR1])?;
std::thread::spawn(move || {
    for sig in signals.forever() {          // ≈ sigwait() in a loop
        match sig {
            SIGUSR1 => println!("reload config"),
            _ => { println!("got {sig}, stopping"); break; }
        }
    }
});
```

*(Inside, `signal-hook` uses a tiny handler + the self-pipe trick, which we see in Part 3.)*

---

## 🧪 Real-World Example: Daemon Process

### Requirements
- 🛡️ Ignore terminal hangups (SIGHUP)
- 🔄 Reconfigure on SIGUSR1
- 📤 Graceful shutdown on SIGTERM

```c
volatile sig_atomic_t stop = 0, reload = 0;

void handler(int sig) {          // ✅ only set flags (no cleanup/IO here!)
    if (sig == SIGTERM) stop = 1;
    if (sig == SIGUSR1) reload = 1;
}

int main() {
    signal(SIGHUP, SIG_IGN);  // 😎 Survive terminal close
    struct sigaction sa = {.sa_handler = handler};
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGUSR1, &sa, NULL);
    
    while (!stop) {
        if (reload) { reload = 0; reload_config(); }  // 🔄 in normal code
        /* ... work ... */
    }
    cleanup();                // 📤 graceful shutdown, in normal code
}
```

📂 Runnable version: [`graceful_exit.c`](11-signals/graceful_exit.c)

---

## 🚀 Signal Performance Tips

### Optimization Guide
| Scenario | Recommendation |
|----------|----------------|
| 💨 High-speed processing | 🛑 Block signals during bursts |
| 🔔 Frequent signals | ⏳ Use real-time signals: sigqueue() + SA_SIGINFO (they queue, standard ones merge) |
| 🔁 Event loop (poll/epoll server) | 📡 Use signalfd() (Linux) or the self-pipe trick |
| 🕵️ Debugging | 👀 `strace`, `/proc/<pid>/status` (see the toolkit below) |

---

## ⚠️ Common Pitfalls

### "Gotcha!" List
1. 🔄 Forgetting SA_RESTART for slow syscalls
2. 📦 Using non-volatile (or non-`sig_atomic_t`) flags in handlers
3. 🧵 Assuming thread-safe = async-signal-safe (a mutex-protected function is thread-safe but **not** safe in a handler)
4. ⏱️ Relying on signal delivery timing
5. 🔢 Counting signals (standard signals do not queue)
6. 🔌 Forgetting `SIGPIPE` in servers (one closed client kills the whole server)

---

### 🧩 `EINTR` With Sockets and Pipes

Without `SA_RESTART`, a blocking call fails when a handler runs:

```c
int c = accept(lfd, NULL, NULL);
if (c == -1 && errno == EINTR) {
    if (stop) break;      // 🛑 Ctrl-C: leave the accept loop, then clean up
    continue;             // some other signal: just try again
}
```

💡 Sometimes this is **useful**: no `SA_RESTART` on SIGINT lets the server wake up from `accept()` and shut down. (`poll`/`epoll_wait`/`select` always fail with `EINTR`, even with `SA_RESTART`.)

---

## 📚 Part 2 Summary

1. 🧵 Threads share handlers but have individual masks  
2. 👶 Child processes inherit masks but reset handlers on exec()  
3. 🛡️ Use pthread_sigmask for thread-level protection  
4. 🚧 Block signals during critical operations  
5. 🧪 Design signal handling early in architecture  

---

# 🤝 IPC Alternatives & Signal Best Practices  


---

## 🚫 Why Signals Are Limited

### IPC Requirement Spectrum
**"Communication Complexity"**

```
simple ───────────────────────────────────────────▶ rich
⚡ Signals    🚰 Pipes    🔌 Sockets    🧠 Shared Memory
(a number)   (a byte stream) (across machines) (shared data + sync)
```

📌 Signals are at the low end - great for notifications, bad for data!

> note socketpair() in AF_UNIX
```C
int sv[2];
socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
```
---

## 📡 Better IPC Alternatives

### Modern Options
```mermaid
flowchart LR
    A[Cooperative] --> B[Unix Pipes]
    A --> C[POSIX Message Queues]
    D[Network-Aware] --> E[TCP Sockets]
    D --> F[gRPC]
    G[Shared State] --> H[Shared Memory]
    G --> I[Memory-Mapped Files]
```


---

## 🔄 Signal vs Pipe Example

### Signal Approach (Fragile)
```c
// parent.c
kill(child_pid, SIGUSR1);  // 📨 "data ready", but no payload!

// child.c
void handler(int sig) {
    // 🤷‍♀️ What data? Need to implement polling
}
```

### Pipe Approach (Robust)
```c
// parent.c
write(pipe_fd, &data, sizeof(data));  // 📦 Send payload

// child.c
read(pipe_fd, &data, sizeof(data));  // 🎯 Get exact data
```

💡 Best of both: a **pipe for the data** and a signal (or `poll`) only to say "look now". That is exactly lab 11, Task 1 (`SIGIO` on a pipe).

---

## 🔌 SIGPIPE: When Pipes and Sockets Talk Back

Writing to a pipe or a TCP socket whose reader has gone → the kernel sends **SIGPIPE** (default: terminate).

```c
// sigpipe_demo.c
int fd[2];
pipe(fd);
close(fd[0]);                        // no reader any more
write(fd[1], "hi", 2);               // 💀 killed by SIGPIPE (exit status 141 = 128+13)
```

```c
signal(SIGPIPE, SIG_IGN);            // ✅ servers do this at startup
if (write(fd[1], "hi", 2) == -1 && errno == EPIPE)
    /* the reader is gone: close this client, keep serving others */ ;

send(sock, buf, n, MSG_NOSIGNAL);    // ✅ or per call, for sockets (Linux)
```

- In a pipeline (`yes | head -1`), the default is what you want: `yes` stops when nobody reads.
- In a **server** (lecture 10), one client closing early must not kill the server.
- 🦀 Rust ignores SIGPIPE before `main` runs: `write` returns `Err(BrokenPipe)` ([`sigpipe.rs`](11-signals/rust/src/bin/sigpipe.rs): `cargo run --bin sigpipe | head -1`).
- 🌐 Node.js also ignores it: you get an `EPIPE` error event on the stream.

---

## 📣 Signal-Driven I/O: SIGIO

Instead of asking "is there data?", ask the kernel to **send a signal** when there is:

```c
// aio_example.c (lab 11)
fcntl(fd, F_SETOWN, getpid());                         // 📬 send SIGIO to me
int flags = fcntl(fd, F_GETFL);
fcntl(fd, F_SETFL, flags | O_ASYNC | O_NONBLOCK);      // ⚡ enable SIGIO (one call!)

void sigio_handler(int sig) { canread = 1; }           // 🚩 flag only

for (;;) {
    while (!canread) { /* do other work */ }
    canread = 0;
    while ((n = read(fd, buf, sizeof buf)) > 0) { /* use data */ }   // until EAGAIN
}
```

- Works for terminals, pipes and sockets (see 10b "Signal-Driven I/O").
- ⚠️ `SIGIO` only says "*something* is ready on *some* fd": with many clients, `poll`/`epoll` (10b) is simpler and is used in practice.
- 🧪 Lab 11: SIGIO with a **pipe**, then an `epoll` echo server.

---

## 🔁 Signals Inside an Event Loop

A server waits in `poll`/`epoll_wait` (10b). How should Ctrl-C reach that loop?

![w:960](images/w11-signals-event-loop.svg)

---

`poll()`: Are any of these file descriptors ready for I/O right now?

```C
#include <poll.h>

struct pollfd {
    int   fd;         /* file descriptor */
    short events;     /* requested events (input) */
    short revents;    /* returned events (output) */
};   
```
```
POLLIN	Data available to read
POLLOUT	Can write without blocking
```

---

The main idea: combine signals into poll-fds

```C
#include <poll.h>
#include <unistd.h>
#include <stdio.h>

int main(void) {
    struct pollfd fds[2];

    // stdin: wait for data
    fds[0].fd      = STDIN_FILENO;
    fds[0].events  = POLLIN;
    fds[0].revents = 0;

    // pipe read-end: todo: signal wake-up (self-pipe trick)
    int selfpipe[2];
    pipe(pipefd);
    fds[1].fd      = selfpipe[0];
    fds[1].events  = POLLIN;
    fds[1].revents = 0;
```
---

```C
    for (;;) {
        int n = poll(fds, 2, -1);  // -1 = block forever
        if (n < 0) { perror("poll"); break; }

        if (fds[0].revents & POLLIN) {
            char line[256];
            if (read(STDIN_FILENO, line, sizeof line) <= 0) break;
        }

        if (fds[1].revents & POLLIN) {
            /* TODO: no-one writes to the pipe,
            so this branch never executes.*/
            
            char buf;
            read(selfpipe[0], &buf, 1);
            printf("woke up from signal\n");
        }

    }
    return 0;
}   
```
---

`poll()` returns `EINTR` when interrupted by a signal, but that's unreliable
- you lose the timeout, and the signal may arrive between the check and the next poll. 

---


### 🔁 Robust pattern: Self-Pipe Trick (portable)

```c
// self_pipe.c
void handler(int sig) {
    int saved = errno;
    write(selfpipe[1], "x", 1);       // ✅ write() is async-signal-safe
    errno = saved;
}
...
struct pollfd fds[2] = {{.fd = 0,           .events = POLLIN},   // stdin / sockets
                        {.fd = selfpipe[0], .events = POLLIN}};  // signals!
poll(fds, 2, -1);
if (fds[1].revents & POLLIN) { /* a signal arrived: shut down cleanly */ }
```

- A **pipe** (lecture 9) turns an asynchronous signal into ordinary readable **data**.
- Make both ends `O_NONBLOCK`, so the handler can never block.

---


### 📬 `signalfd` + `epoll` (Linux)
`epoll()`: similar to `poll()` but the kernel tracks readiness for you, so you never re-scan the full list

In Linux, you can use signalfd with epoll.

```c
// signalfd_epoll.c: echo server that stops cleanly on Ctrl-C
#include <signalfd.h>
int signalfd(int fd, const sigset_t *mask, int flags);
//          ^^^^
//          -1 = create new fd
//          >0 = update an existing signalfd's mask
```
---

```C
sigprocmask(SIG_BLOCK, &mask, NULL);        // 1. block SIGINT/SIGTERM
int sfd = signalfd(-1, &mask, 0);           // 2. pending signals become readable
epoll_ctl(ep, EPOLL_CTL_ADD, sfd, &ev);     // 3. watch it like a socket

for (int running = 1; running;) {
    int n = epoll_wait(ep, events, 16, -1);
    for (int i = 0; i < n; i++) {
        if (events[i].data.fd == sfd) {     // ⚡ a signal is an event now
            struct signalfd_siginfo si;
            read(sfd, &si, sizeof(si));     // who sent it: si.ssi_pid
            running = 0;
        } else if (events[i].data.fd == lfd) { /* accept */ }
        else { /* read + echo */ }
    }
}
close(lfd); /* ... clean exit */
```

✅ No handler, no flags, no `EINTR`: signals are just another file descriptor ("everything is a file").

---

# 🦀 Rust Callout: graceful shutdown with `tokio`

```rust
// rust/src/bin/tokio_shutdown.rs
let listener = TcpListener::bind("127.0.0.1:8080").await?;
let mut term = signal(SignalKind::terminate())?;        // SIGTERM as a stream
loop {
    tokio::select! {                                     // wait for ANY event
        res = listener.accept()   => { /* spawn an echo task */ }
        _ = tokio::signal::ctrl_c() => { println!("SIGINT: bye"); break; }
        _ = term.recv()           => { println!("SIGTERM: bye"); break; }
    }
}
```

- `tokio::select!` ≈ one `epoll_wait` over the socket **and** the signals.
- Inside, `tokio` uses the self-pipe idea: the same design as the C version, with safety checks from the compiler.
- 🌐 Node.js: `server.listen(8080); process.on("SIGTERM", () => server.close());` (libuv does the self-pipe for you).

---

## 🛠️ When to Use Signals

### Appropriate Use Cases
1. 🚨 Emergency shutdown (SIGTERM)
2. ⏸️ Process control (SIGSTOP/SIGCONT)
3. 📡 Simple notifications (SIGUSR1)
4. 🕵️ Debugging (SIGTRAP)

---

## 🏆 Signal Best Practices

### Golden Rules
1. 🎯 Keep handlers under 10 lines
2. 🚫 No mutexes/locks in handlers
3. 📡 Use signals as notifications only
4. 🔄 Combine with robust IPC for data
5. 🧪 Test under heavy load

---

## 🚀 Advanced: Real-Time Signals
Standard signals (1–31) are "best-effort": 
- duplicates merge, 
- delivery order is unspecified, 
- and you can't attach data. 

Real-time signals fix all three. E.g. Send SIGUSR1 5× while blocked	
- in standard signals 1 delivered (rest merged)	
- in real time; 5 delivered (FIFO)
```
kill(pid, SIGUSR1) × 5 while blocked   → ONE pending bit → 1 delivery
sigqueue(pid, SIGRTMIN, v) × 5 while blocked → 5 pending entries → 5 deliveries, in order
```

---

### SIGRTMIN to SIGRTMAX Features
- 📚 **Queueable**: 3 sends = 3 deliveries (standard signals merge)
- 📦 **Payload Data**: one `int` or pointer (`union sigval`)
- 🔢 **Priority Levels**: lower-numbered real-time signals are delivered first


---

**Sending: `sigqueue` is the `kill` that carries data**
```c
union sigval value;
value.sival_int = 42;       // or value.sival_ptr = ...;
sigqueue(pid, SIGRTMIN+5, value);  // 📨 Send with data
```

---

**Receiving — needs `SA_SIGINFO`, which gives you the three-argument handler**
```c
// receiver (rt_sigqueue.c): SA_SIGINFO handler reads the payload
void rt_handler(int sig, siginfo_t *info, void *ctx) {
    got_value = info->si_value.sival_int;          // 42
    int sender = info->si_pid;                     // who sent it
}
sa.sa_sigaction = rt_handler;                      // note the field name
sa.sa_flags = SA_SIGINFO;                          // ⚠️ required
sigaction(SIGRTMIN + 5, &sa, NULL);
```

📌 Still tiny data: for real messages use pipes, sockets or message queues (lecture 9).

---
```C
/* Each client gets its own real-time signal number */
int client_signal(int client_id) {
    return SIGRTMIN + client_id;   // client 0 → SIGRTMIN, client 1 → SIGRTMIN+1, ...
}

/* When client 5 does something urgent: */
sigqueue(server_pid, client_signal(5), (union sigval){.sival_int = 0xdead});

/* Server handler: */
void rt_handler(int sig, siginfo_t *info, void *uc) {
    int client = sig - SIGRTMIN;   // which client
    int data   = info->si_value.sival_int;
    handle_event(client, data);
}   
```
> This replaces a pipe + poll + message protocol with a single sigqueue call — at the cost of being limited to 32 concurrent "channels" on Linux.

---

## 🔍 Signal Debugging Toolkit

### Essential Commands
```bash
strace -e trace=signal ./program  # 👀 Trace signal syscalls + deliveries
kill -l                          # 📜 List all signals
gdb -ex "handle SIGUSR1 nostop noprint pass" ./program  # 🐛 Debug without stopping on SIGUSR1
grep Sig /proc/<pid>/status      # 🔍 SigPnd/SigBlk/SigIgn/SigCgt bitmasks
kill -0 <pid>                    # ❓ Is the process alive? (sends nothing)
```

💡 gdb uses Ctrl-C (SIGINT) itself to pause the program, so test your SIGINT handler with `kill -INT <pid>` from another terminal, or `signal SIGINT` inside gdb.

---

## 🌐 Cross-Platform Considerations

### Portability Challenges
| Platform | Quirks |
|----------|--------|
| Linux | Supports signalfd(), real-time signals |
| Windows | No real UNIX signals: the C runtime emulates a few (SIGINT, SIGTERM, SIGSEGV, SIGABRT...); Ctrl-C uses `SetConsoleCtrlHandler`, crashes use SEH |
| macOS | No real-time signals (`sigqueue`) and no signalfd(): use the self-pipe trick or `kqueue` (EVFILT_SIGNAL) |

---

## 📚 Historical Perspective

### Evolution Timeline
```mermaid
timeline
    1973 : UNIX V4 has signals (signal())
    1983 : 4.2BSD reliable signals (masks, restart)
    1988 : POSIX.1 sigaction() and sigprocmask()
    1993 : POSIX.1b real-time signals (sigqueue)
    2007 : Linux 2.6.22 signalfd()
```

---

## 🧑‍🏫 Interactive Exercise

### Signal Simulation Lab
1. Write program that:
   - 🛑 Handles SIGINT to pause work
   - 🔄 Uses SIGCONT to resume
   - 📊 Tracks signal counts per type
2. Test with:
   ```bash
   kill -SIGINT PID  # ⏸️ Pause
   kill -SIGCONT PID # ▶️ Resume
   kill -SIGTERM PID # 🛑 Print the counts and exit
   ```
3. Rules: handlers only set flags/counters (`volatile sig_atomic_t`); `main` does the printing.
4. 🔁 Bonus: replace the flags with `signalfd` (or the self-pipe trick) and a `poll` loop.

---

## 📚 Complete Summary

1. ⚡ Signals = process-level interrupts  
2. 🧵 Thread handling requires careful masking  
3. 📡 Combine with IPC for robust systems  
4. 🛠️ Prefer modern APIs (sigaction, sigqueue)  
5. 🚀 Real-time signals enable queued payloads  
6. 🔁 In event-driven servers, turn signals into events: self-pipe, `signalfd` + `epoll`, or `tokio::select!` in 🦀 Rust  

🎉 **Congratulations!** You've mastered UNIX signals!
