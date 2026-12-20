---
title: "Lecture 15: Final Review"
author: "Ammar Daskin"
marp: true
paginate: true
size: 16:10
theme: default
class: invert
---

# 🎓 Lecture 15: Final Review

## C-focused review of Unix systems, concurrency, and networking

⏱️ 3 × 45 minutes

- 🧠 Virtual memory · processes · synchronization
- 🌐 TCP / UDP sockets · filesystems · security

```text
PROCESS  (virtual address space) ──ABI──► KERNEL (mediates resources) ──fd──► SOCKET
```

---

# 🗺️ How to Use the 3 × 45 Minutes

| Session | 0–15 min | 15–35 min | 35–45 min |
| --- | --- | --- | --- |
| 1️⃣ Foundations | VM, syscalls, fd I/O | C model; processes, shell | Quick check |
| 2️⃣ Concurrency | Allocator, IPC, threads | Mutex / CV / semaphore | Deadlock, signals |
| 3️⃣ Network | TCP/UDP API, framing | Concurrent servers | FS, security, trends |

- 🎯 All C. Most time goes to **synchronization** and **sockets**.
- 🙈 On check slides: predict first, then uncover the answers.

---

# 1️⃣ From Virtual Memory to a Shell

Foundations, compressed: understand the mechanism, then trace the C calls.

- 🧠 Explain isolation, translation, page faults, and copy-on-write (COW).
- 👉 Use pointers, function pointers, and struct layouts correctly.
- 🐚 Trace `fork` → `dup2` → `exec` → `wait` and pipe EOF.

---

# 🧠 Virtual Memory: A Private Machine

```text
PROCESS A  VA 0x4000 ──┐                        ┌──► FRAME 17
                       ├──►  KERNEL + MMU  ─────┤
PROCESS B  VA 0x4000 ──┘   map·protect·fault    └──► FRAME 42

           same virtual address, different physical bytes
```

- 🔒 **Isolation:** a process cannot directly dereference another process's mappings.
- 🎭 **Virtualization:** the kernel gives each process private memory, CPU time, fds, and network endpoints.

📖 Source: [9-vm-ipc.md](9-vm-ipc.md)

---

# 🧭 Address Translation

Translate the page once; keep the offset unchanged.

```text
VIRTUAL ADDRESS [ VPN | offset ]
          │
          ├── TLB hit ──────────────────►  PHYSICAL ADDRESS [ frame | offset ]
          └── miss ─► PAGE TABLE walk ──►      PA = frame_base + offset
```

- 📏 For 4 KiB pages, the low **12 bits** are the page offset.
- ⚡ The **TLB** caches translations; the page table also holds **permissions**.
- 🌳 Multi-level tables allocate metadata only for populated regions.

📖 Source: [9-vm-ipc.md](9-vm-ipc.md)

---

# 📄 Demand Paging + `mmap`

Page faults turn a virtual mapping into real memory.

| Access | Kernel response | Visible result |
| --- | --- | --- |
| Valid, not resident | Zero page or load file page | Resume the instruction |
| Swapped out | Read the page back | Slow path; thrashing |
| Invalid / forbidden | Deliver `SIGSEGV` | Access fails |

💡 Demand allocation, file-backed `mmap`, shared memory (`MAP_SHARED`: same frames, different VAs), and COW all use page mappings. A page fault is an *exception*; a system call is an *intentional trap*.

---

# 🚪 A System Call Crosses the Privilege Boundary

```c
#include <unistd.h>
#include <stdio.h>

int main(void) {
    const char msg[] = "Hello World\n";
    ssize_t n = write(1, msg, sizeof msg - 1);
    if (n < 0) {
        perror("write");
        _exit(1);
    }
    _exit(0);
}
/* strace ./a.out     (🍎 macOS: sudo dtruss ./a.out) */
```

---

# 🚪 Syscalls vs Library Calls

User mode asks; kernel mode performs.

- 🔧 **Syscalls:** `open`, `read`, `write`, `fork`, `execve`, `mmap`, `socket`.
- 📚 **Library calls:** `printf`, `malloc`, `fopen`; they may issue syscalls inside.
- ❌ Return values report errors; syscall wrappers normally set **`errno`**.
- 📦 Buffered stdio batches writes; raw fd I/O gives direct control.
- 🔍 Observe the real interface with **`strace`**.

📖 Source: [2-3cmemory-model.md](2-3cmemory-model.md)

---

# 📂 File Descriptors

One I/O model for files, pipes, and sockets.

```c
int fd = open("logs/task_001.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
if (fd < 0) { perror("open"); return 1; }

const char msg[] = "worker started\n";
ssize_t n = write(fd, msg, sizeof msg - 1);
if (n < 0) perror("write");
close(fd);
```

🔢 0 = stdin, 1 = stdout, 2 = stderr; `open()` usually returns 3 next. After `fork`, fds share an open file description **and its offset**.

---

# 📂 What `read()` Returns

| `read()` returns | Meaning | Action |
| --- | --- | --- |
| `> 0` | That many bytes arrived | May be short: loop |
| `0` | EOF / orderly peer close | Stop reading |
| `-1` | Error; inspect `errno` | Retry on `EINTR` |

- `close()` releases the descriptor number.
- The same rules hold for files, pipes, and sockets.

📖 Source: [4-5processes-management.md](4-5processes-management.md)

---

# 🛠️ GCC · Make · Git

```text
main.c ─preprocess─► main.i ─compile─► main.s ─assemble─► main.o ─link─► main
```

```make
CC = gcc
CFLAGS = -Wall -Wextra -g
program: main.c aux.c
	$(CC) $(CFLAGS) -o $@ main.c aux.c
```

```bash
git add main.c && git commit -m "fix parser" && git push
```

---

# 🛠️ API, ABI, and Inspecting Artifacts

The build pipeline explains symbols, linking, and loading.

- 📜 **API vs ABI:** POSIX is a source-level API. The ABI also fixes calling conventions, object format, and the syscall interface.
- 🔍 `nm` lists symbols; `size` / `objdump` inspect sections.
- 🔗 `ldd` lists shared-library dependencies (🍎 `otool -L`).

📖 Source: [1intro.md](1intro.md)

---

# 🔢 Binary Data: Widths, Byte Order, Masks

```c
#include <stdint.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))

uint32_t value = 0x12345678;
uint8_t *p = (uint8_t *)&value;   /* little endian bytes: 78 56 34 12 */

uint8_t set_lsb(uint8_t byte, uint8_t bit) {
    return (byte & 0xFE) | (bit & 1);
}

/* MIN(x++, 5) may increment x twice. */
```

---

# 🔢 Portable Binary Formats

- 📏 Use `uint8_t` / `uint16_t` / `uint32_t` / `uint64_t`. `int` and `long` have no universal size.
- 🧩 **Macros are text:** parenthesize the parameters and the whole expression. Prefer `static inline` functions when arguments have side effects.
- ⚠️ **Bitfields are not wire formats:** order and padding depend on the compiler. For files and packets, use shifts, masks, fixed widths, and explicit endianness.

📖 Source: [2-3cmemory-model.md](2-3cmemory-model.md)

---

# 👉 Arrays Decay to Pointers

```c
int arr[] = {10, 20, 30};
int *p = arr;

printf("%d\n", *p);   /* 10 */
p++;
printf("%d\n", *p);   /* 20 */
printf("%d\n", p[1]); /* 30 */

char *literal = "abc"; /* do not modify */
char mutable[] = "abc";
mutable[0] = 'A';

double dot(const double *a, const double *b, size_t n); /* ptr + length */
```

---

# 👉 Pointer Rules

The address and the object are different things.

- `arr[i] == *(arr + i)`; `p++` advances by `sizeof(*p)`.
- A parameter `int a[]` is really `int *a`: pass the length separately.
- `char *s = "abc"` is read-only storage; `char s[] = "abc"` is a mutable copy.
- The pointer may live on the stack while its target is on the heap.
- ⛔ Never dereference one-past-the-end; no arithmetic on `void *`.

🗺️ `.text` = code · `.data`/`.bss` = globals · `.rodata` = literals · heap = `malloc` · stack = locals

---

# 🎛️ Function Pointers

```c
typedef double (*activation_fn)(double x);

double relu(double x) { return x > 0 ? x : 0; }

activation_fn f = relu;
double y = f(-2.0);  /* 0 */

int intcmp(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    return (x > y) - (x < y);
}
/* qsort(base, n, size, intcmp); */
```

---

# 🎛️ Passing Behavior as Data

- 📖 Read from the identifier outward: `int (*op)(int, int)` is a pointer to a function taking two `int`s and returning `int`.
- 🔁 Callbacks, `qsort` comparators, operation tables, and thread start routines all use this idea.
- 🏷️ A `typedef` makes complex signatures readable.
- ✅ The pointed-to function must have exactly the compatible signature.
- 🧵 Later: `pthread_create` takes `void *(*start_routine)(void *)`; a thread pool queue stores function pointers.

📖 Source: [2-3cmemory-model.md](2-3cmemory-model.md)

---

# 📐 Struct Padding

```c
struct foo1 {
    char *p;  /* offset 0, size 8 on LP64 */
    char c;   /* offset 8, size 1 */
              /* 7 bytes padding */
    long x;   /* offset 16, size 8 */
};            /* sizeof == 24 on LP64 */

struct unoptimized { char c1; int x; char c2; }; /* usually 12 */
struct optimized   { int x; char c1; char c2; }; /* usually 8  */

printf("%zu\n", sizeof(struct foo1));
```

```text
foo1: [ p · 8 ][ c · 1 | pad · 7 ][ x · 8 ]
```

---

# 📐 Alignment Rules

Padding makes a struct larger than the sum of its fields.

- 📏 Each member starts at a suitable alignment; the total size is rounded up so arrays stay aligned.
- 🔃 Ordering members by decreasing alignment often removes padding.
- ⚠️ **Wire-format warning:** do not send or `mmap` a raw C struct as a portable protocol. Padding, endianness, and type sizes vary. Serialize fields explicitly.

📖 Source: [2-3cmemory-model.md](2-3cmemory-model.md)

---

# 🐛 C Bug Clinic

```c
#define N 10
int array[N];
for (int i = N; i >= 0; i--)
    array[i] = i;       /* array[N] is out of bounds */

int *p = malloc(sizeof *p);
free(p);
*p = 123;               /* use-after-free */
```

```bash
gcc -Wall -Wextra -g -fsanitize=address,undefined p.c
valgrind --leak-check=full ./a.out    # Linux; 🍎 use ASan or `leaks`
gdb ./a.out                           # 🍎 lldb ./a.out
```

---

# 🐛 UB Needs Tools, Not Guesses

- 🔢 Off-by-one writes: valid indices are 0 … N−1.
- 🧟 Use-after-free and double free: ownership ends at `free`.
- ❓ Uninitialized locals and missing `'\0'` terminators.
- 📭 Unchecked `fread` / `fwrite` / `read` / `write` results.
- 💥 Integer overflow in allocation-size calculations.

🧰 **GDB:** control flow, crashes · **Valgrind/ASan:** memory · **UBSan:** UB · **TSan:** data races

---

# 🍴 `fork` + Copy-on-Write

![w:560](images/w6-cow-fork.svg)

One call, **two returns**: the child sees `0`, the parent sees the child's PID, `-1` means failure. Both continue after `fork`, in **unspecified** order.

---

# 🍴 Same Address, Different Value

```c
int x = 10;
pid_t pid = fork();

if (pid == 0) {
    x = 42;
    printf("child %d %p\n", x, (void *)&x);
    _exit(0);
}
wait(NULL);
printf("parent %d %p\n", x, (void *)&x);

/* x differs; &x may be identical */
```

📖 Source: [6memory-management.md](6memory-management.md)

---

# 🐚 `exec` + `wait`

```c
pid_t pid = fork();
if (pid == 0) {
    execvp(args[0], args);
    perror("exec failed");
    _exit(127);
} else if (pid > 0) {
    int status;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status))
        printf("exit %d\n", WEXITSTATUS(status));
    else if (WIFSIGNALED(status))
        printf("signal %d\n", WTERMSIG(status));
} else {
    perror("fork");
}
```

---

# 🐚 Why a Shell Survives

`fork` and `exec` are separate calls: the parent stays, the child **becomes** the program.

- ✅ On success, `exec` never returns: same PID, new code, stack, and heap.
- 🚪 After a failed `exec`, the child calls `_exit(127)` so it does not flush inherited stdio buffers.
- 🧟 `wait` / `waitpid` reaps zombies and returns the status.
- 🔎 Decode with `WIFEXITED`, `WEXITSTATUS`, `WIFSIGNALED`, `WTERMSIG`.
- ⏱️ `WNOHANG` polls; nonzero exit is not always an error (`grep` = 1: no match).

📖 Source: [4-5processes-management.md](4-5processes-management.md)

---

# 🔀 Redirection with `dup2`

This is `> log 2>&1` in C, between `fork` and `exec`:

```c
int logfd = open("logs/task_001.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
if (logfd < 0) _exit(126);

if (dup2(logfd, STDOUT_FILENO) < 0) _exit(126);
if (dup2(logfd, STDERR_FILENO) < 0) _exit(126);
close(logfd);

execvp(program, argv);
perror("exec failed");
_exit(127);
/* fd table -> open file description -> inode */
```

---

# 🔀 The fd Table Survives `exec`

- 🔁 `dup2(logfd, STDOUT_FILENO)` makes fd 1 refer to the same open file description.
- 🔁 `dup2(logfd, STDERR_FILENO)` sends fd 2 there too.
- 🧹 Close the original descriptor after duplicating it.
- 📍 An fd inherited across `fork` shares its file offset; separate `open` calls get independent offsets.
- 📝 `O_APPEND` moves to the end before each write: useful for shared logs.

📖 Source: [4-5processes-management.md](4-5processes-management.md)

---

# 🚰 Pipes + EOF

```text
grep  stdout → p[1]  ──►  KERNEL PIPE  ──►  p[0] → stdin  awk
```

```c
/* left child:  close(p[0]); dup2(p[1], 1); close(p[1]); exec grep */
/* right child: close(p[1]); dup2(p[0], 0); close(p[0]); exec awk  */

/* parent: essential before waiting */
close(p[0]);
close(p[1]);
waitpid(left,  &s1, 0);
waitpid(right, &s2, 0);
```

🔑 A reader sees EOF only after **every** write end, in **every** process, is closed.

---

# ✅ Quick Check 1

1. Why can parent and child print the same `&x` but different `x`?
2. Why does a successful `exec` never print the next statement?
3. What two jobs does `waitpid` perform?
4. After `dup2(logfd, 1)`, where does `printf` write?
5. Why can a parent's open `p[1]` keep `awk` from exiting?
6. Why is `sizeof(struct { char c; int x; })` not necessarily 5?

---

# ✅ Quick Check 1: Answers

1. Separate mappings + COW.
2. The process image is replaced.
3. Reap the child + deliver its status.
4. To the log, through fd 1.
5. A writer is still open, so no EOF.
6. Alignment inserts padding.

---

# 2️⃣ Memory, IPC, Threads, Synchronization

Post-midterm core: shared state needs an **invariant**, a **locking protocol**, and a **shutdown plan**.

- 📨 Choose an IPC mechanism by boundaries, lifetime, and synchronization needs.
- 🔒 Repair races with mutexes, condition variables, and semaphores.
- 💀 Recognize deadlock, livelock, starvation, and signal-safety bugs.

---

# 🧱 Memory Allocator: Free Lists

![w:900](images/w6-free-list.svg)

`malloc` manages free blocks before asking the kernel for more.

---

# 🧱 Implicit Free List, First Fit

```c
static block *find_fit(size_t size) {
    for (block *b = heap_start; b < heap_end; b = next_block(b))
        if (!IS_ALLOC(b) && SIZE(b) >= size) return b;   /* first fit */
    return NULL;                                         /* grow the heap */
}
```

- 🏷️ A header stores the size and the allocated bit.
- ✂️ Split big free blocks; 🧲 coalesce neighbors; 🔗 explicit lists link only free blocks.
- 🗑️ `free()` marks a block reusable; it does not erase it or always return it to the OS.

📖 Source: [6memory-management.md](6memory-management.md)

---

# 🧩 Fragmentation

![w:720](images/w6-fragmentation.svg)

- 🕳️ **External:** `[free 8K][used 4K][free 8K]` has 16K free, but no contiguous 12K block.
- 📦 **Internal:** size classes and alignment round requests up. Buddy allocators, slabs, and arenas trade this waste for faster reuse.

---

# 🧩 Failure-Safe `realloc`

```c
void *tmp = realloc(array, 3 * sizeof *array);
if (tmp == NULL) {
    /* array is still valid: handle the failure */
} else {
    array = tmp;
    array[2] = 30;
}

/* Never: array = realloc(array, ...);   (leaks the block on failure) */
```

A failed `realloc` returns `NULL` and **keeps** the old block.

📖 Source: [6memory-management.md](6memory-management.md)

---

# 📨 IPC Map

| Mechanism | Data model | Best fit | Main caution |
| --- | --- | --- | --- |
| pipe / FIFO | Byte stream | Shell stages | Close ends |
| `mmap` / shm | Shared bytes | Large, frequent data | Synchronize |
| POSIX mqueue | Messages + priority | Unrelated processes | `mq_unlink` |
| Signals | Small integer | Stop, reload, child | No payload |
| Sockets | Stream / datagram | Network or local | Framing |

❓ Shared state, a byte stream, or a discrete message? Who blocks, and who cleans up?

📖 Source: [9-vm-ipc.md](9-vm-ipc.md)

---

# 🤝 Shared Memory with `mmap`

```c
size_t size = 100 * sizeof(int);
int *shared = mmap(NULL, size, PROT_READ | PROT_WRITE,
                   MAP_SHARED | MAP_ANONYMOUS, -1, 0);
if (shared == MAP_FAILED) { perror("mmap"); return 1; }

pid_t child = fork();
if (child > 0) {
    shared[0] = 10;       /* parent writes */
    wait(NULL);
} else if (child == 0) {
    /* synchronize before assuming the value is ready */
    printf("%d\n", shared[0]);
    _exit(0);
}
munmap(shared, size);
```

---

# 🤝 Shared Memory Breaks Isolation

- 🔁 `MAP_SHARED` publishes writes to the shared object; `MAP_PRIVATE` gives process-local COW.
- 🍴 Anonymous mappings are created **before** `fork`; `shm_open` + `mmap` connects unrelated processes.
- 📍 The mapping is shared; its address may differ between processes.
- 🧹 Check for `MAP_FAILED`; call `munmap`, `close`, `shm_unlink` as needed.
- 🏁 Shared data races are still races: use process-shared mutexes or semaphores.

📖 Source: [9-vm-ipc.md](9-vm-ipc.md)

---

# 📬 POSIX Message Queues

```c
/* sender */
mqd_t mq = mq_open("/my_queue", O_CREAT | O_WRONLY, 0644, NULL);
const char msg[] = "Hello from sender!";
if (mq_send(mq, msg, sizeof msg, 0) < 0) perror("mq_send");
mq_close(mq);

/* receiver: the buffer must hold mq_msgsize bytes (Linux default 8192) */
mqd_t in = mq_open("/my_queue", O_RDONLY);
struct mq_attr attr;
mq_getattr(in, &attr);
char *buf = malloc(attr.mq_msgsize);
ssize_t n = mq_receive(in, buf, attr.mq_msgsize, NULL);
if (n >= 0) { /* process exactly n bytes */ }
free(buf); mq_close(in); mq_unlink("/my_queue");
```

---

# 📬 Message Queue Rules

Kernel-managed messages: boundaries are kept, and each has a priority.

- 🏷️ `mq_open` creates or opens a named queue; unrelated processes share the `/name`.
- ⭐ `mq_send` gives a priority; `mq_receive` returns **one** message.
- 📏 `struct mq_attr` sets `mq_maxmsg` and `mq_msgsize`. A smaller receive buffer fails with `EMSGSIZE`.
- 🧹 `mq_close` releases a handle; `mq_unlink` removes the name.
- 🐧 Link with `-lrt` on older glibc. 🍎 macOS has no POSIX mqueues.

📖 Source: [9-vm-ipc.md](9-vm-ipc.md)

---

# 🧵 Pthreads: One Argument per Thread

```c
struct thread_data { int id; int start; int end; };

void *worker(void *arg) {
    struct thread_data *d = arg;   /* use d->start .. d->end */
    return NULL;
}

pthread_t threads[N];
struct thread_data args[N];
for (int i = 0; i < N; i++) {
    args[i] = (struct thread_data){i, i * 100, (i + 1) * 100};
    int rc = pthread_create(&threads[i], NULL, worker, &args[i]);
    if (rc != 0) { /* rc is the error code */ }
}
for (int i = 0; i < N; i++) pthread_join(threads[i], NULL);
```

---

# 🧵 Threads Share an Address Space

- 🤝 Shared: code, globals, heap, open fds. Private: **stack, registers, scheduling state**.
- 🔢 `pthread_create` returns 0 or an **error number** (it does not set `errno`).
- 🧹 `pthread_join` waits and collects a return value; `pthread_detach` cleans up automatically.
- 💥 `exit()` from any thread ends the whole process; so does returning from `main`.
- ⚠️ Do not pass `&i` of one changing loop variable to every thread.

📖 Source: [7a-threads-intro.md](7a-threads-intro.md)

---

# ⚡ Concurrency vs Parallelism

| Data parallelism | Task parallelism | User-level concurrency |
| --- | --- | --- |
| same operation, different chunks | different operations | coroutines / green threads |

📈 **Amdahl:** `S = 1 / ((1 − p) + p/s)`, `p` = parallel fraction, `s` = processors. The serial part and synchronization cap the speedup.

⚠️ OS threads can run in parallel. Coroutines are cooperative concurrency, not parallelism; green-thread runtimes map many tasks onto OS threads. Check-then-act races are still possible.

📖 Source: [7b-threads-ii.md](7b-threads-ii.md)

---

# 🏁 Race: `count++` Is Load, Modify, Store

```c
Result results[MAX];
int n_done = 0;

void *agent(void *task) {
    Result r = run_tool_call(task);
    results[n_done] = r;  /* both may read the same index */
    n_done++;             /* load / add / store */
    return NULL;
}
/* One result can be overwritten and lost. */
```

---

# 🏁 The Lost Update

| Step | Agent A | Agent B |
| --- | --- | --- |
| 1 | read `n_done = 3` | |
| 2 | | read `n_done = 3` |
| 3 | write `results[3]` | write `results[3]` |
| 4 | `n_done = 4` | `n_done = 4` |

🕵️ Hidden shared state races too: `strtok` and functions returning static buffers. Use reentrant versions and caller-owned buffers. In C, an unsynchronized read/write pair is a **data race: undefined behavior**.

📖 Source: [7b-threads-ii.md](7b-threads-ii.md)

---

# 🔒 Mutex: Local Work, One Locked Merge

```c
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
long sum = 0;

void *countgold(void *arg) {
    long local = 0;
    for (int i = 0; i < 10000000; i++)
        local += 1;             /* private work */

    pthread_mutex_lock(&m);
    sum += local;               /* shared invariant */
    pthread_mutex_unlock(&m);
    return NULL;
}
/* Wrong: thread 1 locks m1, thread 2 locks m2, same variable. */
```

---

# 🔒 A Mutex Protects an Invariant

Correct first; then shorten the critical section.

- 🤝 Every thread that touches the shared state must use the **same** mutex.
- ❌ Different mutexes do not protect one variable from each other.
- 📦 Accumulate locally, then lock once to merge.
- 🚪 Unlock on every return and error path; never relock a non-recursive mutex.
- 🐢 Keep blocking calls and heavy work outside the critical section.

📖 Source: [8a-synchronization.md](8a-synchronization.md)

---

# 🔔 Condition Variables

```c
pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cv  = PTHREAD_COND_INITIALIZER;
int avail = 0;

void *producer(void *p) {                void *consumer(void *p) {
    pthread_mutex_lock(&mtx);                pthread_mutex_lock(&mtx);
    avail++;                                 while (avail == 0)
    pthread_cond_signal(&cv);                    pthread_cond_wait(&cv, &mtx);
    pthread_mutex_unlock(&mtx);              avail--;
    return NULL;                             pthread_mutex_unlock(&mtx);
}                                            return NULL;
                                         }
```

Mutex + condition variable = one **monitor**.

---

# 🔔 Wait with `while`, Not `if`

- 🔒 The mutex protects the predicate; the CV lets threads sleep until it **may** have changed.
- ⚛️ `pthread_cond_wait` atomically releases the mutex while waiting and relocks it before returning.
- 🔁 `while` re-checks after spurious wakeups or when another thread took the item.
- 📣 Signal after changing the predicate; `broadcast` when several waiters may proceed.
- 📌 A CV is **not** a stored Boolean: the shared state is the truth.

📖 Source: [8a-synchronization.md](8a-synchronization.md)

---

# 🔄 Bounded Buffer: Producer

```c
void enqueue(buffer_t *b, char item) {
    pthread_mutex_lock(&b->mutex);
    while (b->occupied >= BSIZE)              /* wait for space */
        pthread_cond_wait(&b->less, &b->mutex);

    b->buf[b->in++] = item;
    b->in %= BSIZE;
    b->occupied++;

    pthread_cond_signal(&b->more);
    pthread_mutex_unlock(&b->mutex);
}
```

Two predicates: **not full** (`less`) and **not empty** (`more`).

---

# 🔄 Bounded Buffer: Consumer

```c
char dequeue(buffer_t *b) {
    pthread_mutex_lock(&b->mutex);
    while (b->occupied <= 0)                  /* wait for an item */
        pthread_cond_wait(&b->more, &b->mutex);

    char item = b->buf[b->out++];
    b->out %= BSIZE;
    b->occupied--;

    pthread_cond_signal(&b->less);
    pthread_mutex_unlock(&b->mutex);
    return item;
}
```

📌 `occupied` counts items; `in`/`out` wrap modulo `BSIZE`; `more` = "perhaps an item", `less` = "perhaps space".

---

# 🚦 Semaphores Count Resources

```c
sem_init(&countsem, 0, 0); /* items  */
sem_init(&spacesem, 0, N); /* spaces */

void enqueue(void *value) {               void *dequeue(void) {
    sem_wait(&spacesem);  /* reserve */       sem_wait(&countsem);  /* reserve */
    pthread_mutex_lock(&lock);                pthread_mutex_lock(&lock);
    b[(in++) & (N - 1)] = value;              void *r = b[(out++) & (N - 1)];
    pthread_mutex_unlock(&lock);              pthread_mutex_unlock(&lock);
    sem_post(&countsem);  /* publish */       sem_post(&spacesem);  /* publish */
}                                             return r;
                                          }
/* N is a power of two in this example. */
```

---

# 🚦 Order Matters

The semaphores count resources; the mutex only protects the indices.

- ⏳ Wait for the resource **before** taking the mutex.
- 💀 A thread that holds the mutex while blocked on a full/empty queue stops the other side from ever changing that condition.
- 🔢 `spacesem` = free slots, `countsem` = available items.
- 🍎 macOS does not support unnamed `sem_init`: use `sem_open` or `dispatch_semaphore_t`.

📖 Source: [8b-synchronization-examples.md](8b-synchronization-examples.md)

---

# 🏊 Thread Pools

```text
PRODUCERS ──enqueue──► BOUNDED TASK QUEUE            ──► WORKER 1
                       function pointer + arg        ──► WORKER 2
                       mutex + not_empty + not_full  ──► WORKER N
```

```c
while (queue_empty(&q) && !stop)
    pthread_cond_wait(&q.not_empty, &q.mutex);
if (stop && queue_empty(&q)) break;
Task t = pop(&q);       /* run it after unlocking */
```

✅ Bound the queue; define backpressure; `broadcast` on shutdown; join the workers. CPU-bound pools ≈ core count; I/O-bound pools can be larger, with limits and timeouts.

---

# 📖 Reader–Writer: Reader Side

```c
lock(&m);                                  /* entry */
while (writer_active || (writers_waiting > 0 && writer_priority))
    cond_wait(&readers_ok, &m);
readers_active++;
unlock(&m);

/* ... read shared data ... */

lock(&m);                                  /* exit */
if (--readers_active == 0)
    cond_signal(&writer_ok);
unlock(&m);

/* Writer waits for: !writer_active && readers_active == 0 */
```

---

# 📖 Throughput vs Starvation

Allowed: **many readers OR one writer**.

- 👀 Readers must exclude writers, not other readers.
- ✍️ A writer excludes both readers and other writers.
- 🔢 The reader count is shared state too: protect it.
- ⚖️ Reader preference can starve writers; writer preference can starve readers.
- 📋 Track waiting readers/writers and state the admission policy explicitly.

📖 Source: [8b-synchronization-examples.md](8b-synchronization-examples.md)

---

# 💀 Deadlock

```text
THREAD 1 holds A ──wants──► LOCK B
      ▲                       │
      │     circular wait     │
   LOCK A ◄──wants── THREAD 2 holds B
```

**Coffman conditions:** 1 mutual exclusion · 2 hold and wait · 3 no preemption · 4 circular wait. Prevention breaks at least one.

- 🔨 Lock in a **global order** (philosophers: lower-numbered chopstick first); use `trylock` / bounded waits.
- 🔁 **Livelock:** randomized backoff. 🐌 **Starvation:** fairness.

📖 Source: [8b-synchronization-examples.md](8b-synchronization-examples.md)

---

# 📡 Signals: Set a Flag, Do the Work Later

```c
static volatile sig_atomic_t stop = 0;
static void on_term(int sig) { (void)sig; stop = 1; }

struct sigaction sa = {0};
sa.sa_handler = on_term;
sigemptyset(&sa.sa_mask);
sa.sa_flags = 0;        /* no SA_RESTART: accept/read return EINTR */
sigaction(SIGTERM, &sa, NULL);

while (!stop) {
    int cfd = accept(lfd, NULL, NULL);
    if (cfd < 0 && errno == EINTR) continue;
    /* ... */
}
```

---

# 📡 Signal Rules

![w:620](images/w11-signal-lifecycle.svg)

- 📭 Standard signals do not queue; use `sigaction`. Handlers call only async-signal-safe functions (no `printf`, no `malloc`).
- 🧟 `SIGCHLD` handlers reap in a loop; `SIGPIPE` kills a writer unless ignored. `SIGKILL` and `SIGSTOP` cannot be caught.

---

# ✅ Quick Check 2

1. A consumer uses `if (avail == 0) cond_wait(...)`. Why is that not enough?
2. Two threads update `x` holding **different** mutexes. Is `x` protected?
3. `enqueue` holds the queue mutex, then waits for space. What happens?
4. `spacesem = N`, `countsem = 0`: what does each count?
5. Thread 1 locks A→B; thread 2 locks B→A. Name the cycle and a fix.
6. Why should a `SIGTERM` handler set a flag, not call `printf`/`fclose`?

---

# ✅ Quick Check 2: Answers

1. A wakeup ≠ predicate true: re-check in `while`.
2. No: one shared locking protocol is required.
3. The consumer cannot lock to free space: deadlock.
4. Free slots / available items.
5. Circular wait; use a global lock order.
6. They are not async-signal-safe: deadlock or corrupted state.

---

# 3️⃣ Sockets, Filesystems, Security

Network emphasis: build the protocol on top of the socket API, then make it robust.

- 🔌 Trace TCP and UDP call sequences and fd ownership.
- 🧱 Handle partial I/O, framing, byte order, timeouts, failures.
- 🗂️ Connect filesystem and security rules to modern harness design.

---

# 🌐 Network Layers

```text
APPLICATION   HTTP · WebSocket · your protocol
TRANSPORT     TCP stream · UDP datagram · QUIC
INTERNET      IPv4 / IPv6 · best-effort routing
LINK          local delivery · frames
```

IP delivers packets; ports identify transport endpoints.

---

# 🌐 Addresses, Ports, Byte Order

- 🏷️ IPv4 = 32-bit, IPv6 = 128-bit addresses. DNS maps names to addresses; `getaddrinfo` returns both families. Loopback: `127.0.0.1`, `::1`.
- 🚪 A port is a 16-bit number. A TCP connection = protocol + source IP/port + destination IP/port. `bind` to port 0 lets the kernel choose.
- 🔄 `htons`/`htonl` before sending multi-byte fields, `ntohs`/`ntohl` after receiving. A raw C struct is not a protocol.

📖 Source: [10a-intro-to-network.md](10a-intro-to-network.md)

---

# 🚚 Transport vs Application Protocol

| Protocol | Delivery | The application still… |
| --- | --- | --- |
| TCP | Reliable, ordered byte stream | frames messages, handles partial I/O |
| UDP | Best-effort datagrams | handles loss, duplicates, reordering |
| QUIC | Reliable streams over UDP + TLS | uses e.g. HTTP/3 on top |

```http
GET / HTTP/1.1\r\n
Host: example.com\r\n
\r\n
```

---

# 🚚 HTTP Is Bytes + Framing Rules

- 📝 Header lines end with CRLF; a blank line ends the headers; `Content-Length` frames the body.
- 🔌 WebSocket starts with an HTTP upgrade.
- 📦 JSON/XML are text; Protocol Buffers and binary formats are compact.
- ✅ Either way: define message boundaries and **validate every field**.

📖 Source: [10a-intro-to-network.md](10a-intro-to-network.md)

---

# 🔌 Socket API Call Sequences

```text
        SERVER                                  CLIENT
      socket()                                socket()
        bind()
      listen()  ◄────── TCP handshake ──────  connect()
      accept()  → new client fd
   recv / send  ◄─────────────────────────►  send / recv
 close(client)                                close()
```

```c
socket(domain, type, protocol);
/* AF_INET / AF_INET6 / AF_UNIX   ·   SOCK_STREAM / SOCK_DGRAM */
```

🔑 `accept` returns a **new** client fd; the listening fd stays open.

---

# 🖥️ TCP Echo Server

```c
int lfd = socket(AF_INET, SOCK_STREAM, 0);
int opt = 1;
setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof opt);

struct sockaddr_in addr = {0};
addr.sin_family = AF_INET;
addr.sin_port = htons(5100);
addr.sin_addr.s_addr = htonl(INADDR_ANY);
if (bind(lfd, (struct sockaddr *)&addr, sizeof addr) < 0) { perror("bind"); exit(1); }
if (listen(lfd, 10) < 0) { perror("listen"); exit(1); }

int cfd = accept(lfd, NULL, NULL);
char buf[256];
ssize_t n = recv(cfd, buf, sizeof buf, 0);
if (n > 0) send_all(cfd, buf, n);   /* defined later */
close(cfd); close(lfd);
```

---

# 🖥️ Two Kinds of Descriptors

- 👂 **Listening fd:** `bind` attaches a local address; `listen` makes it passive. The backlog queues connections waiting for `accept`; it is **not** the client limit.
- 🔗 **Connected fd:** `accept` returns `cfd` for one client. `recv > 0`: bytes; `0`: peer closed; `-1`: error.
- 🚧 **Production gaps:** one client, few error paths. Add `EINTR` handling, framing, timeouts, concurrency, and a `SIGPIPE` policy.

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# 💻 TCP Client

```c
int fd = socket(AF_INET, SOCK_STREAM, 0);
struct sockaddr_in srv = {0};
srv.sin_family = AF_INET;
srv.sin_port = htons(5100);
inet_pton(AF_INET, "127.0.0.1", &srv.sin_addr);
if (connect(fd, (struct sockaddr *)&srv, sizeof srv) < 0) {
    perror("connect"); return 1;
}
const char msg[] = "Hello from client";
if (send_all(fd, msg, sizeof msg - 1) < 0) perror("send");

char buf[256];
ssize_t n = recv(fd, buf, sizeof buf, 0);
if (n > 0) { /* consume n bytes according to the protocol */ }
else if (n == 0) { /* server closed */ }
close(fd);
```

---

# 💻 Same Stream Rules on the Client

- 🔌 `socket` creates an active endpoint; `connect` performs the TCP setup.
- 🔢 `inet_pton` converts numeric IPv4 text to binary; the port is in network byte order.
- ✂️ `send` may be partial; `recv` does not preserve request boundaries.
- 👋 A clean close eventually shows up as `recv == 0` at the peer.
- 🌍 Use `getaddrinfo` instead of hard-coding IPv4 in real clients.

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# 🔄 TCP Lifecycle

![w:900](images/w10-tcp-lifecycle.svg)

---

# 🔄 `close` and `shutdown` Are Protocol Events

- 🤝 **Handshake:** SYN / SYN-ACK / ACK; `connect` and `accept` complete at the two ends.
- 👋 **Orderly close:** `close` sends FIN after pending data; the peer's `recv` returns 0. Both directions must close.
- ✋ **Half-close:** `shutdown(fd, SHUT_WR)` says "no more bytes from me" and still lets you read the reply.

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# ✂️ Partial I/O: `send_all`

```c
int send_all(int fd, const void *buf, size_t len) {
    const char *p = buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        p += n;
        len -= (size_t)n;
    }
    return 0;
}
```

---

# ✂️ Why Loop?

- 🔁 A stream socket may accept fewer bytes than asked; the return value says where to resume.
- ⏸️ **`EINTR`:** a signal interrupted the call before it did anything. Retry when appropriate.
- 🔇 **`SIGPIPE`:** `MSG_NOSIGNAL` returns `EPIPE` instead of a fatal `SIGPIPE` (Linux).
- 🍎 macOS has no `MSG_NOSIGNAL`: use `setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, ...)` or `signal(SIGPIPE, SIG_IGN)`.

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# 📦 Stream vs Datagram

![w:900](images/w10-stream-vs-datagram.svg)

One `send` of 100 bytes can arrive as 40 + 60, or merged with the next message.

---

# 📦 Length-Prefixed Framing

```c
uint32_t netlen;
if (recv_exact(fd, &netlen, 4) < 0) return -1;

uint32_t len = ntohl(netlen);
if (len > MAX_MSG) return -1;          /* validate before reading */

if (recv_exact(fd, buf, len) < 0) return -1;

/* recv_exact loops for exactly len bytes and tells EOF apart from errors */
```

- 📏 **Delimiter framing:** scan for a marker such as `\n`.
- 🔢 **Length prefix:** read a fixed-size length, convert byte order, check a maximum, read the body.

---

# 🌍 `getaddrinfo`: Try Each Address

```c
struct addrinfo hints = {0}, *res, *p;
hints.ai_family = AF_UNSPEC;
hints.ai_socktype = SOCK_STREAM;

int rc = getaddrinfo("example.com", "80", &hints, &res);
if (rc != 0) { fprintf(stderr, "%s\n", gai_strerror(rc)); return 1; }

int fd = -1;
for (p = res; p; p = p->ai_next) {
    fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
    if (fd < 0) continue;
    if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) break;
    close(fd);
    fd = -1;
}
freeaddrinfo(res);
```

---

# 🌍 Names, IPv4, and IPv6

- 🖥️ **Server variant:** `NULL` host + `hints.ai_flags = AI_PASSIVE` gives bindable local addresses.
- ⚠️ `getaddrinfo` returns `EAI_*` codes for `gai_strerror`, not `errno`.
- 🔚 After the loop, `fd < 0` means no candidate connected.
- 🖨️ Print addresses with `inet_ntop`: IPv4 and IPv6, caller-provided buffer.

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# 📮 UDP Echo Server

```c
int fd = socket(AF_INET, SOCK_DGRAM, 0);
/* fill server_addr; bind(fd, ...) */

char buf[1024];
struct sockaddr_in client_addr;

while (1) {
    socklen_t len = sizeof client_addr;   /* reset on every call */
    ssize_t n = recvfrom(fd, buf, sizeof buf, 0,
                         (struct sockaddr *)&client_addr, &len);
    if (n < 0) continue;
    sendto(fd, buf, n, 0, (struct sockaddr *)&client_addr, len);
}
```

---

# 📮 UDP Keeps Boundaries, Not Delivery

- 📐 No `listen` or `accept`. `recvfrom` returns one datagram and the sender's address; `sendto` replies.
- 🎲 Datagrams may be lost, duplicated, or reordered: add sequence numbers, ACKs, and retransmission timers if you need reliability.
- 🔗 `connect` on UDP records a default peer and filters incoming datagrams; there is no handshake.

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# 🏗️ Concurrent Server Models

![w:1000](images/w10-server-models.svg)

---

# 🏗️ Isolation, Sharing, or Readiness

| Model | Strength | Cost / risk |
| --- | --- | --- |
| Iterative | Simple | One slow client blocks all |
| Process per client | Isolation | Creation + shared-fd cleanup |
| Thread per client | Shared state | Races; unbounded threads |
| Thread pool | Bounded resources | Queue + shutdown protocol |
| `poll` / `epoll` | Many idle connections | State machines + `EAGAIN` |

🧭 Untrusted handlers → processes; many idle connections → event loop; bounded blocking work → pool.

---

# 🧵 Thread per Client

```c
void *client_handler(void *arg) {
    int client_fd = *(int *)arg;
    free(arg);                 /* private heap copy consumed */
    /* framed request/response loop */
    close(client_fd);
    return NULL;
}

for (;;) {
    int *fdp = malloc(sizeof *fdp);
    *fdp = accept(lfd, NULL, NULL);   /* check both in real code */
    pthread_t tid;
    pthread_create(&tid, NULL, client_handler, fdp);
    pthread_detach(tid);
}
```

---

# 🧵 Each Thread Owns Its fd Value

- 🏁 **Classic race:** passing `&client_fd` from the accept loop lets the next iteration overwrite it before the thread reads it. One argument per client.
- 🍴 **Process alternative:** the child closes the listening fd and serves `cfd`; the parent closes its `cfd` copy and reaps children (or sets a `SIGCHLD` policy).
- 🚧 **Bound the service:** unbounded detached threads exhaust memory. A pool + bounded queue gives backpressure and clean shutdown.

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# ⏳ `poll` Readiness Loop

```c
int flags = fcntl(fd, F_GETFL, 0);
fcntl(fd, F_SETFL, flags | O_NONBLOCK);

struct pollfd fds[2] = {
    { .fd = listen_fd, .events = POLLIN },
    { .fd = client_fd, .events = POLLIN }
};
int ready = poll(fds, 2, 1000);
if (ready > 0) {
    if (fds[0].revents & POLLIN) { /* accept */ }
    if (fds[1].revents & (POLLIN | POLLHUP)) { /* recv */ }
}
```

---

# ⏳ `select` · `poll` · `epoll`

Nonblocking I/O turns servers into state machines.

- 🔁 **`EAGAIN` / `EWOULDBLOCK`:** no progress possible now. Save per-connection buffers, resume later.
- 🆚 `select` modifies its `fd_set`s (rebuild each call; `FD_SETSIZE` limit); `poll` uses a `pollfd` array without that limit.
- 🐧 **`epoll`** (🍎 `kqueue`): register with `epoll_ctl`, sleep in `epoll_wait`. Level-triggered is the simple default; edge-triggered needs nonblocking fds and draining to `EAGAIN`.

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# 🛡️ Robust Socket Programming

| Topic | Rule |
| --- | --- |
| Return values | Check every socket call's result |
| Retry policy | Retry `EINTR`; `EAGAIN` ≠ fatal; use timeouts |
| Peer closure | `recv == 0` is EOF; `ECONNRESET`, `EPIPE` differ |
| `SIGPIPE` | Ignore it or use `MSG_NOSIGNAL` |
| Resource limits | Close every fd; cap clients, sizes, threads |
| Protocol safety | Validate lengths first; use a TLS library |

```c
struct timeval tv = { .tv_sec = 5 };
setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
```

---

# 🔍 Socket Debugging

| Symptom | Meaning / fix |
| --- | --- |
| `accept` returns `EINTR` | Find the signal; retry if appropriate |
| `recv` returns 0 | Peer closed: stop, release resources |
| One request in two `recv`s | Normal stream behavior: frame it |
| "Address already in use" | `SO_REUSEADDR`; check listeners |

```bash
nc -l 5100  ·  nc 127.0.0.1 5100
ss -tlnp                          # 🍎 lsof -iTCP -sTCP:LISTEN -n -P
strace -f -e trace=network ./server
tcpdump -i lo port 5100 -A        # 🍎 -i lo0
```

---

# 🔍 Predict the Fix

A client sends two length-prefixed messages in **one** write. The server calls `recv` once and treats the buffer as one message.

- ❌ It may get only part of the first message, or both together.
- ✅ Fix: `recv_exact` the 4-byte header, validate the length, then `recv_exact` the body.

Debug at three levels: **calls** (`strace`), **ports** (`ss`), **bytes** (`tcpdump`).

📖 Source: [10b-socket-programming.md](10b-socket-programming.md)

---

# 🗂️ Filesystems: Names, Inodes, Blocks

![w:1000](images/w12-inode-links.svg)

---

# 🗂️ Metadata, Directories, Links

- 📋 `stat` follows symlinks; `lstat` looks at the link; `fstat` uses an open fd. Test `st_mode` with `S_ISREG` / `S_ISDIR`.
- 📂 `opendir` / `readdir` / `closedir` list names. `d_name` is not a full path: join it with the directory or use `fstatat`.
- 🔗 Hard links add names for one inode; symlinks store path text in a new inode. Space is freed only when the link count is 0 **and** no process has the file open.

📖 Source: [12-filesystems.md](12-filesystems.md)

---

# 💾 Durable File Updates

```c
int fd = open("cache.json.tmp.1234", O_WRONLY | O_CREAT | O_EXCL, 0644);
if (fd < 0) { perror("open"); return 1; }

if (write_all(fd, data, len) < 0) { /* cleanup */ }
if (fsync(fd) < 0)               { /* cleanup */ }
if (close(fd) < 0)               { /* cleanup */ }

if (rename("cache.json.tmp.1234", "cache.json") < 0) perror("rename");

/* For full crash durability, also fsync the directory. */
```

temp + `write_all` + `fsync` + `rename` publishes a complete file atomically.

---

# 💾 What `write` and `rename` Guarantee

- ✍️ A successful `write` puts data in the kernel page cache; it does not prove it is on disk. `fsync` asks for persistence (🍎 full flush: `fcntl(fd, F_FULLFSYNC)`).
- 👀 `rename` atomically replaces the name within one filesystem: readers see the old file or the new one, never a mix.
- 🔐 `chmod` / `chown` / `truncate` change inode metadata; `umask` filters the creation mode.
- ⏱️ `access()` then `open()` is a TOCTOU race: just `open` and check the error.

📖 Source: [12-filesystems.md](12-filesystems.md)

---

# 🔐 Untrusted Bytes Must Never Become Control

```c
struct user { char name[8]; int is_admin; };

/* Bad: strcpy(u.name, argv[1]); */

int n = snprintf(u.name, sizeof u.name, "%s", argv[1]);
if (n < 0 || (size_t)n >= sizeof u.name) {
    /* input was truncated or encoding failed */
}

/* printf("%s", user);   never printf(user); */
```

---

# 🔐 Bug Classes and Defenses

![w:520](images/w14-stack-frame.svg)

- 💥 Stack overflows overwrite variables and return addresses; also watch integer overflow in sizes and use-after-free.
- 🛡️ Canaries, `_FORTIFY_SOURCE`, ASLR/PIE, NX make exploits harder; ASan/UBSan/TSan, warnings, fuzzing find bugs earlier.

---

# 🤖 Harness Engineering, Briefly

![w:820](images/w13-agent-loop.svg)

Harness engineering is systems programming around a model.

---

# 🤖 The Harness Uses This Course's Mechanisms

| Harness responsibility | Course mechanism |
| --- | --- |
| Run a requested tool | `fork` + `execvp` with argv; no shell |
| Capture output | pipe + `dup2` + close discipline |
| Stop hangs and descendants | `poll` deadline + process-group kill |
| Limit resources | `setrlimit` / cgroups |
| Handle Ctrl-C cleanly | `sigaction` + flag + `EINTR` |
| Contain untrusted actions | sandbox, policy, network controls |

💡 MCP connects tools over stdio pipes or HTTP. 📖 [13-harness-engineering.md](13-harness-engineering.md)

---

# 🔭 Directions to Watch

| Direction | What it is | Course link |
| --- | --- | --- |
| ⚡ Event I/O | `epoll`; `io_uring` rings | Readiness, ownership |
| 🐝 eBPF | Observe, filter, enforce in-kernel | Syscall/network events |
| 🚀 QUIC, HTTP/3 | Reliable streams over UDP | UDP ≠ unreliable app |
| 🛡️ Memory safety | Safe languages; hardened C | C ABI still matters |
| 🤖 Agent harnesses | Sandbox, MCP, policies | Processes, pipes, limits |

🎯 The exam stays on the **C mechanisms**, not on these APIs.

---

# 4️⃣ Systems Programming in the Age of Agents

AI can write the syntax. **You** still own the system.

- 🤖 What do agents do well, and what is still your job?
- 🧠 Do you need every detail, or the concepts?
- 🔍 How do you check code you did not type?

---

# 🤖 What Changed, What Did Not

| Agents are good at | Still your job |
| --- | --- |
| Boilerplate, flags, exact signatures | Choosing the mechanism (pipe? shm? socket?) |
| First drafts, tests, refactors | Stating the invariant and who owns what |
| Explaining a man page or an error | Knowing the failure modes to look for |
| Translating C ↔ Python ↔ Rust | Reviewing, debugging, and signing off |

💡 An agent that writes a server does not know your load, your threat model, or what "done" means. You do.

---

# 🧠 Every Detail, or the Concepts?

Three levels of knowledge:

1. 🧭 **Concepts:** fd tables, address spaces, blocking, ownership, invariants. **Must know.**
2. ⚠️ **Failure modes:** short reads, `EINTR`, missing `close`, `if` instead of `while`, lock order. **Must recognize on sight.**
3. 📖 **Exact syntax:** argument order, flag names, struct fields. **Look it up** (man pages, notes, AI).

🎯 This course aimed at levels 1 and 2. You cannot judge code if you do not know that the trap exists.

---

# 🔍 Reviewing Code You Did Not Type

Ask these about any AI-written systems code:

- ✅ Is **every** return value checked? What happens on a short read/write?
- 🚪 Who closes each fd and frees each buffer, on **every** path?
- 🔒 Which mutex protects which data? Is there a lock order?
- 📡 Is the signal handler async-signal-safe?
- 🧱 Are sizes from the network or a file validated before use?

🧰 Then **run it**: `-fsanitize=address,undefined`, `-fsanitize=thread`, `valgrind`, `strace`.

---

# ✍️ Use AI to Learn, Not Only to Finish

Intuition comes from small programs you wrote and broke yourself.

- 🖐️ Write the 20-line versions by hand: `fork`+`exec`, a pipe, a mutex counter, an echo server.
- 🔮 **Predict** the output before you run it; explain the difference when you are wrong.
- 🎓 Ask the agent to **quiz** you or to explain a line, not only to write the file.
- 🐞 Break working code on purpose (remove a `close`, use `if` for `while`) and watch what happens.
- 📚 The lecture examples are runnable references: read them, change them, rerun them.

---

# 5️⃣ What This Course Aimed For

A 3rd-year course: we assumed you can program in C and know data structures, so the focus was **how systems work**, not syntax.

- 🧠 Broad knowledge of the OS interface and its trade-offs
- 🛠️ Practice through labs and projects
- 📚 Details live in the lecture notes and examples, ready when you need them

---

# 🎯 What We Expected You to Gain

| You should be able to… | Course topics |
| --- | --- |
| Build and debug C programs | gcc, make, git, gdb, sanitizers, valgrind |
| Reason about memory | layout, pointers, structs, allocators, VM |
| Run and connect processes | `fork`/`exec`/`wait`, pipes, redirection, IPC |
| Write correct concurrent code | threads, mutexes, CVs, semaphores, deadlock |
| Talk over the network | TCP/UDP sockets, framing, concurrent servers |
| React to events | signals, `poll`/`epoll`, nonblocking I/O |

---

# 🧪 What the Labs and Projects Were For

| Area | Labs and projects |
| --- | --- |
| 🛠️ Toolchain, data | Labs 1–3: toolchain, mining robot, watermarking |
| 🐚 Processes, IPC | Labs 4, 5: orchestrator shell, agent pipes · Project 2 |
| 🧱 Memory, threads | Labs 6, 7, 9: KV cache pool, workers, priority queues |
| 🌐 Network, events | Labs 10, 11: exam server, async I/O + signals |
| 🐝 End to end | Drone swarm: processes → threads → IPC → TCP/UDP |

🤖 The AI-infra themes were on purpose: the same mechanisms run today's systems.

---

# 💼 Where This Knowledge Is Used

| Role | What you already know for it |
| --- | --- |
| Backend / infrastructure | servers, worker pools, queues, timeouts |
| AI infrastructure / MLOps | inference servers, batching, shared memory, agent harnesses |
| Cloud, DevOps, SRE | processes, signals, limits, `strace` |
| Embedded, IoT, robotics, drones | C, memory layout, real-time loops, IPC |
| Security | overflows, sanitizers, fuzzing, sandboxing |
| OS, databases, storage | VM, allocators, filesystems, `fsync` |

---

# 🚀 Next Steps

- 🏗️ Build one small system end to end on your own: a shell, an HTTP server, a key-value store.
- 🔬 Learn one tool deeply: `gdb`, `perf`, `strace`, or eBPF.
- 🌍 Read and contribute to open-source systems code.
- 📚 Follow-up courses: operating systems, networks, distributed systems, security.
- 🤖 Use agents as fast colleagues, and stay the engineer who can check their work.

---

# 🏁 Final C Exam Checklist

1. `read` / `write` loops with short counts, EOF, and `EINTR`
2. `fork` → child setup → `execvp` → `_exit(127)`; parent `waitpid`
3. `dup2` redirection; a two-process pipeline with all ends closed
4. `malloc` / `free` ownership and failure-safe `realloc`
5. `pthread_create` with per-thread args; join or detach on purpose
6. Mutex-protected invariant; `cond_wait` inside a `while` loop
7. Bounded ring buffer with CVs or space/item semaphores
8. TCP `socket`/`bind`/`listen`/`accept` and `socket`/`connect`
9. `send_all` + `recv_exact` + delimiter or length-prefix framing
10. UDP `recvfrom`/`sendto` and one `poll` readiness loop

---

# 🍀 Good Luck

Write the pattern, then state its invariant:

- 🔍 **Trace the bytes.**
- 👤 **Track ownership.**
- 📌 **State the predicate.**
- ✅ **Check every return value.**
