# Lab 11: Asynchronous I/O with Signals, Pipes, and Network Sockets

**BIL 322 System Programming**
**Topic:** `SIGIO`, non-blocking file descriptors, pipes, `epoll`
**Starter:** [`lab11-asyncio-skeleton/`](lab11-asyncio-skeleton/)

- [**Prerequisites**](#prerequisites)
- [Learning Objectives](#learning-objectives)
- [Details](#details)
- [How to build and run](#how-to-build-and-run)
- [**Task 1: Asynchronous I/O with Pipes**](#task-1-asynchronous-io-with-pipes)
- [**Task 2: Understanding Signals**](#task-2-understanding-signals)
- [**Task 3: Network Server with `epoll()`**](#task-3-network-server-with-epoll)
  - [Requirements:](#requirements)
- [**Deliverables**](#deliverables)
- [**Bonus Challenge**](#bonus-challenge)
- [**Submission**](#submission)
- [Provided files](#provided-files)
- [Important notes on signal safety](#important-notes-on-signal-safety)
  - [**1. Why we avoid `read()`/`write()` in signal handlers**](#1-why-we-avoid-readwrite-in-signal-handlers)
  - [**2. Safe Alternatives for Signal Handlers**](#2-safe-alternatives-for-signal-handlers)
  - [**3. When `read()`/`write()` Might Work (But Still Risky)**](#3-when-readwrite-might-work-but-still-risky)
  - [**Key Takeaways**](#key-takeaways)
  - [**Further Reading**](#further-reading)

## **Prerequisites**  
- Understanding of **signals** (e.g., `SIGIO`).  
- Familiarity with **pipes** and **file descriptors**.  
- Basic knowledge of **socket programming** (lecture 10) and `epoll` (lecture 10b).  
- Lecture 11 (signals).

## Learning Objectives
- Asynchronous I/O by using signal programming (`SIGIO`).
- Extend the concept to handle multiple clients using **epoll()** with network sockets.  

## Details
In this lab, you are going to design a SIGIO handler for asynchronous I/O and combine this with pipes to do a kind of asynchronous communication.

Using [`fcntl(2)`](https://man7.org/linux/man-pages/man2/fcntl.2.html), you can change settings on file descriptors: 

 ``fcntl(fd, F_SETOWN, getpid());``
- This changes who gets SIGIO when a change happens on fd (here: this process). Another setting is

``fcntl(fd, F_SETFL, O_ASYNC);``
- This enables generations of SIGIO on fd. 

``fcntl(fd, F_SETFL, O_NONBLOCK);``
- This makes calls like ``read(fd,..)`` nonblocking: if there is no data, `read` returns `-1` with `errno == EAGAIN` instead of waiting.

⚠️ **`F_SETFL` replaces all status flags.** If you call it twice, the second call removes the first flag. Set both flags in one call:

```c
int flags = fcntl(fd, F_GETFL);
fcntl(fd, F_SETFL, flags | O_ASYNC | O_NONBLOCK);
```

Therefore, we can design a program that is informed when an input is given to fd.

## How to build and run

All given files are in [`lab11-asyncio-skeleton/`](lab11-asyncio-skeleton/):

```bash
cd lab11-asyncio-skeleton
make                 # builds aio_example, pipes_example, test_client
./aio_example        # type some lines; Ctrl-D (EOF) or Ctrl-C to quit
./pipes_example
make server          # after you write server.c (Task 3)
./server &           # or in another terminal
./test_client 3      # 3 clients, 5 messages each
```

## **Task 1: Asynchronous I/O with Pipes**  
Modify the provided [`aio_example.c`](lab11-asyncio-skeleton/aio_example.c) to use **pipes** instead of stdin (`fd=0`). The parent process must asynchronously read messages written by a child process via a pipe.  
1. **Parent Process**:  
   - Set up a pipe and configure its read-end (`pipe_fd[0]`) to generate `SIGIO` when data is available.  
   - Use `fcntl` with `F_SETOWN` and `F_SETFL` (flags: `O_ASYNC | O_NONBLOCK`, in one call).  
   - Do this **before** `fork()`, or block `SIGIO` until the handler is installed, so the first message is not missed.
   - Implement a `SIGIO` handler that sets a flag; `main` sees the flag and does the non-blocking reads (until `read` returns `-1`/`EAGAIN`, or `0` when the child closed the pipe).

2. **Child Process**:  
   - Write a message (e.g., `"Score: 20"`) to the pipe after a short delay (use `sleep(1)`).  
   - Close the pipe after writing.  

3. **Output**:  
   The parent must print `"Parent received: [message]"` when it reads data from the pipe.  

**Important note:** do not use `printf` or `read/write` etc. in signal handlers. Instead set flags (see [the notes below](#important-notes-on-signal-safety)).  
```c
volatile sig_atomic_t flag = 0;  // Must be sig_atomic_t!

void handler(int sig) {
    flag = 1;  // Safe: Assignment is atomic
}
```

**Hints:** 
- Use `fork()` to create the child process.  
- Refer to [`pipes_example.c`](lab11-asyncio-skeleton/pipes_example.c) for pipe setup.  
- The child should close the read end, and the parent should close the write end (otherwise the parent never sees EOF).  
- Ensure proper cleanup of pipe file descriptors. 

## **Task 2: Understanding Signals**  
1. Why is `volatile sig_atomic_t` used for the `canread` flag?  
2. What happens if `O_NONBLOCK` is not set on the pipe’s read-end?  
3. Explain the role of `fcntl(fd, F_SETOWN, getpid())`.  

---

## **Task 3: Network Server with `epoll()`**  
Extend the lab to handle **multiple clients** using `epoll()`. Write a server (`server.c`, in the same folder) that:  
1. Listens on port `8080` for incoming TCP connections.  
2. Uses `epoll()` to monitor:  
   - The server socket for new connections.  
   - All client sockets for incoming data.  
3. **Echo Back**: When a client sends data, the server echoes it back to the client.  

### Requirements:  
1. **Server Setup**:  
   - Create a TCP socket, bind it to `127.0.0.1:8080`, and listen (`SO_REUSEADDR` lets you restart it quickly).  
   - Add the server socket to the `epoll` interest list.  

2. **Client Handling**:  
   - Use `epoll_wait()` to detect events.  
   - For new connections, add the client socket to the `epoll` list.  
   - For incoming data, read and echo it back.  

3. **Output**:  
   Print `"New client connected: [fd]"` and `"Client [fd] sent: [message]"` for debugging.  

**Hints**:  
- Use `epoll_create1()`, `epoll_ctl()`, and `epoll_wait()`.  
- Handle edge cases (e.g., client disconnects: `read` returns `0`, then `close` the fd; closing also removes it from epoll).  
- Test it with the provided [`test_client.c`](lab11-asyncio-skeleton/test_client.c): run `./server` in one terminal and `./test_client 3` (3 clients) in another.  

---

## **Deliverables**  
1. Modified `aio_example.c` for Task 1.  
2. `server.c` for Task 3.  
3. Your answers to Task 2 (e.g., in `answers.md`).  

---

## **Bonus Challenge**  
- Use `select()` instead of `epoll()` and compare performance.  
- Handle partial reads/writes in the server.  

---

## **Submission**  
Commit all of your files in your repo.


**Lab Notes**:  
- Test your code thoroughly for file descriptor leaks.  
- Use `strace` or `perf` to debug signal handling.  
- Refer to `man epoll` and `man fcntl` for documentation.

## Provided files

The same files are in [`lab11-asyncio-skeleton/`](lab11-asyncio-skeleton/) with a `Makefile`.

**aio_example.c**
```c
/* aio_example.c
 * Signal-driven (asynchronous) input on stdin (fd 0).
 * The kernel sends SIGIO when there is something to read on fd 0;
 * the handler only sets a flag, and main() does the actual read().
 *
 * Build: make aio_example      Run: ./aio_example   (type lines, Ctrl-C to quit)
 */
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/* See the notes on why "volatile sig_atomic_t" is used */
volatile sig_atomic_t canread = 0;

void sigio_handler(int signo) {
    (void)signo;
    canread = 1; /* only set a flag: no printf/read/write here */
}

void spin_for_io(void) {
    while (!canread) {
        /* busy-wait for the demo; a real program would do useful work here */
        // sleep(1);
    }
}

int main(void) {
    /* set owner for fd: this process receives SIGIO for fd 0 */
    fcntl(0, F_SETOWN, getpid());

    /* enable SIGIO on fd.
     * NOTE: F_SETFL REPLACES all status flags. To also make read() non-blocking
     * (Task 1), set both in ONE call:  fcntl(fd, F_SETFL, flags | O_ASYNC | O_NONBLOCK);
     * Two separate F_SETFL calls would undo each other. */
    int flags = fcntl(0, F_GETFL);
    fcntl(0, F_SETFL, flags | O_ASYNC);

    /* set signal handler */
    struct sigaction action = {0};
    action.sa_handler = &sigio_handler;
    sigemptyset(&action.sa_mask);

    /* you can also use sa_sigaction:
     * action.sa_sigaction = &sigio_handler; // needs the 3-argument prototype
     * action.sa_flags = SA_SIGINFO;
     */
    if (sigaction(SIGIO, &action, NULL) == -1) {
        perror("signal action");
        exit(EXIT_FAILURE);
    }

    char buf[256];
    ssize_t n;

    for (;;) {
        spin_for_io(); /* you may be doing something else */
        canread = 0;   /* reset BEFORE reading, so a new SIGIO is not lost */
        while ((n = read(0, buf, sizeof(buf))) > 0) {
            printf("your msg: %.*s", (int)n, buf);
            fflush(stdout);
        }
        /* stdin is still BLOCKING here, so read() waits for the next line;
         * it returns 0 at EOF (Ctrl-D) */
        if (n == 0) {
            printf("bye\n");
            return 0;
        }
    }
}
```

**pipes_example.c**
```c
/* pipes_example.c
 * A pipe whose read end is non-blocking: the parent's read() returns
 * immediately (-1, errno = EAGAIN) instead of waiting for the child.
 *
 * Build: make pipes_example    Run: ./pipes_example
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int fd[2];
    if (pipe(fd) == -1) {
        perror("pipe");
        return 1;
    }
    /* make the read end non-blocking */
    fcntl(fd[0], F_SETFL, O_NONBLOCK);

    printf("started\n");
    fflush(stdout); /* flush before fork, or "started" may be printed twice */
    pid_t p = fork();
    if (p > 0) { /* parent */
        char buf[1024] = {0};
        ssize_t n = read(fd[0], buf, sizeof(buf) - 1);
        printf("read did not wait, because of O_NONBLOCK\n");
        if (n == -1 && errno == EAGAIN)
            printf("nothing to read yet (EAGAIN): the child is still sleeping\n");
        else
            printf("The child says: %s\n", buf);
        /* (In Task 1 you will be told by SIGIO when the data arrives.) */
    } else { /* child */
        sleep(1); /* sleep to finish after parent */
        char msg[1024] = {0};
        snprintf(msg, sizeof(msg), "Score is %d", 10 + 10);
        write(fd[1], msg, sizeof(msg));
        printf("child done\n");
    }

    close(fd[0]);
    close(fd[1]);
    return 0;
}
```

**test_client.c**: You can use this to test your server.
```c
/* test_client.c: starts N clients (processes); each sends 5 messages to
 * 127.0.0.1:8080 and prints the echo it receives.
 *
 * Build: make test_client     Run: ./test_client 3   (after starting ./server)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/wait.h>

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 8080
#define MSG_INTERVAL 2  // Seconds between messages
#define MAX_MSGS 5      // Messages per client

void client_process(int client_id) {
    int sockfd;
    struct sockaddr_in server_addr;

    // Create socket
    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    // Configure server address
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
        perror("inet_pton");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    // Connect to server
    if (connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    printf("Client %d connected to server\n", client_id);

    // Send/receive loop
    char buf[1024];
    for (int i = 0; i < MAX_MSGS; i++) {
        // Send message
        int len = snprintf(buf, sizeof(buf), "Client %d: Message %d", client_id, i+1);
        write(sockfd, buf, len);
        printf("Client %d sent: %s\n", client_id, buf);

        // Receive echo
        ssize_t bytes = read(sockfd, buf, sizeof(buf) - 1); /* leave room for '\0' */
        if (bytes <= 0) {
            printf("Client %d: Server disconnected\n", client_id);
            break;
        }
        buf[bytes] = '\0';
        printf("Client %d received: %s\n", client_id, buf);

        sleep(MSG_INTERVAL);
    }

    close(sockfd);
    printf("Client %d exiting\n", client_id);
}

int main(int argc, char *argv[]) {
    int num_clients = 1;

    if (argc > 1) {
        num_clients = atoi(argv[1]);
        if (num_clients <= 0) {
            fprintf(stderr, "Invalid client count. Using 1 client.\n");
            num_clients = 1;
        }
    }

    // Spawn client processes
    for (int i = 0; i < num_clients; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            client_process(i + 1);  // Child process
            exit(EXIT_SUCCESS);
        } else if (pid < 0) {
            perror("fork");
            exit(EXIT_FAILURE);
        }
    }

    // Wait for all children to exit
    while (wait(NULL) > 0);
    printf("All clients finished\n");
    return 0;
}
```

---------------------

## Important notes on signal safety

### **1. Why we avoid `read()`/`write()` in signal handlers**  
A signal handler can run at **any** point of the program, even in the middle of another function. So it may only call **async-signal-safe** functions. The POSIX standard lists the [async-signal-safe functions](https://man7.org/linux/man-pages/man7/signal-safety.7.html): **`read()`/`write()` are on that list** (`printf`, `malloc` are not), but doing the real I/O inside the handler still causes problems:  

**Issues with `read()`/`write()` in Handlers**  
| Problem | Explanation |  
|---------|------------|  
| **Interleaving** | If `main` is also reading the same fd, the handler may consume part of the data, or mix its output with `main`'s output. |  
| **Blocking** | If the file descriptor is in a state that would block (e.g., no data available), the handler may hang indefinitely, and the rest of the program stops with it. |  
| **`errno`** | `read()`/`write()` change `errno`; `main` may then see a wrong `errno`. Save and restore it if you must call them. |  
| **Global State Corruption** | This is why `printf` is forbidden: buffered I/O (`stdio` internals) is not atomic. A signal interrupting `printf()` could leave its buffer half-updated or its lock held. |  

---

### **2. Safe Alternatives for Signal Handlers**  

**Option 1: Set a Flag and Defer I/O**  
```c
volatile sig_atomic_t flag = 0;  // Must be sig_atomic_t!

void handler(int sig) {
    flag = 1;  // Safe: Assignment is atomic
}

int main() {
    while (1) {
        if (flag) {
            flag = 0;
            char buf[256];
            ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));  // Safe outside handler
            if (n > 0) write(STDOUT_FILENO, buf, n);           // Safe outside handler
        }
    }
}
```

**Option 2: Use `signalfd()` (Linux-Specific)**  
```c
#include <sys/signalfd.h>
// Block signals and read them via a file descriptor (no handler needed!)
sigset_t mask;
sigemptyset(&mask);
sigaddset(&mask, SIGIO);
sigprocmask(SIG_BLOCK, &mask, NULL);

int sfd = signalfd(-1, &mask, 0);
// Now poll/read sfd like a normal file descriptor
```

**Option 3: Self-Pipe Trick**  
```c
int pipefd[2];
pipe(pipefd);

void handler(int sig) {
    int saved = errno;          // write() may change errno
    write(pipefd[1], "X", 1);  // Safe: write() to pipe is async-signal-safe
    errno = saved;              // (make the write end O_NONBLOCK so it never blocks)
}

// In main() (e.g., pipefd[0] is in your poll/epoll set):
char buf[1];
read(pipefd[0], buf, 1);  // Deferred I/O
```

---

### **3. When `read()`/`write()` Might Work (But Still Risky)**  
- **Pipes/Sockets**: `write()` to a non-blocking pipe/socket is usually safe.  
- **Raw File Descriptors**: Avoid buffered I/O (e.g., `FILE*`, `printf`).  

**Example (Still Not Recommended)**  
```c
void handler(int sig) {
    const char msg[] = "Got signal!\n";
    write(STDERR_FILENO, msg, sizeof(msg) - 1);  // Technically safe, but risky
}
```

---

### **Key Takeaways**  
| Approach | Safety | Recommendation |  
|----------|--------|----------------|  
| **Flag + Deferred I/O** | ✅ Safe | Best for portability |  
| **`signalfd()`** | ✅ Safe (Linux) | Best for event loops |  
| **Self-Pipe** | ✅ Safe | Classic Unix pattern |  
| **Direct `read()`/`write()`** | ⚠️ Risky | Avoid unless absolutely necessary |  

**Rule of Thumb**: **Never** call non-trivial functions in signal handlers. Use the handler only to set flags or notify via async-signal-safe mechanisms.  

---

### **Further Reading**  
- POSIX Async-Signal-Safe Functions: [`man 7 signal-safety`](https://man7.org/linux/man-pages/man7/signal-safety.7.html)  
- `signalfd()`: [`man 2 signalfd`](https://man7.org/linux/man-pages/man2/signalfd.2.html)  
- Self-Pipe Trick: [Wikipedia](https://en.wikipedia.org/wiki/Self-pipe_trick)