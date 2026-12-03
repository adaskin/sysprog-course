// run_tool.c: see run_tool.h. Every line here is something from an earlier
// week: fork/exec/wait (week 4), dup2 + pipes (weeks 5, 9), poll (week 10),
// kill + process groups (week 11), and setrlimit (new today).
// Builds on Linux and macOS (🍎 notes mark the differences).
#define _GNU_SOURCE
#include "run_tool.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);          // never jumps back, unlike wall time
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static void set_limit(int resource, rlim_t value) {
    if (value == 0) return;
    // soft limit = value: the kernel warns (SIGXCPU) or refuses (ENOMEM, EFBIG)
    // hard limit = value + 1 for CPU, so we SEE SIGXCPU before the SIGKILL
    rlim_t hard = resource == RLIMIT_CPU ? value + 1 : value;
    struct rlimit rl = { .rlim_cur = value, .rlim_max = hard };
    if (setrlimit(resource, &rl) == -1) _exit(126);   // fail closed
}

// Runs in the CHILD, between fork and exec: the last moment we control it.
static void child_setup(char *const argv[], const limits_t *lim, int out_fd) {
    setpgid(0, 0);                       // 1. own process group: kill(-pgid) gets ALL
    if (lim->workdir && chdir(lim->workdir) == -1) _exit(126);   // 2. workspace
    int devnull = open("/dev/null", O_RDONLY);
    dup2(devnull, STDIN_FILENO);         // 3. tools must never wait for keyboard input
    dup2(out_fd, STDOUT_FILENO);         // 4. stdout + stderr -> our pipe
    dup2(out_fd, STDERR_FILENO);
    close(devnull);
    close(out_fd);
    set_limit(RLIMIT_CPU, lim->cpu_sec); // 5. resource limits, inherited across exec
#ifndef __APPLE__
    set_limit(RLIMIT_AS, lim->mem_bytes);  // 🍎 macOS accepts RLIMIT_AS but does not enforce it
#endif
    set_limit(RLIMIT_FSIZE, lim->file_bytes);
    set_limit(RLIMIT_NOFILE, lim->max_fds);
    signal(SIGINT, SIG_DFL);             // 6. undo the harness's own handlers
    signal(SIGPIPE, SIG_DFL);
    execvp(argv[0], argv);               // 7. NO shell: argv goes straight to exec
    dprintf(STDERR_FILENO, "exec %s: %s\n", argv[0], strerror(errno));
    _exit(127);                          // same code the shell uses: "not found"
}

int run_tool(char *const argv[], const limits_t *lim, tool_result_t *res) {
    memset(res, 0, sizeof *res);
    res->out = calloc(lim->max_output + 1, 1);
    if (!res->out) return -1;

    int p[2];
    // Linux has pipe2(p, O_CLOEXEC) to do this in one step; 🍎 macOS does not.
    // CLOEXEC: the NEXT tool we start must not inherit this tool's pipe.
    if (pipe(p) == -1) return -1;
    fcntl(p[0], F_SETFD, FD_CLOEXEC);
    fcntl(p[1], F_SETFD, FD_CLOEXEC);
    long start = now_ms();
    pid_t pid = fork();
    if (pid == -1) { close(p[0]); close(p[1]); return -1; }
    if (pid == 0) {
        close(p[0]);
        child_setup(argv, lim, p[1]);
    }
    setpgid(pid, pid);       // also in the parent: whoever runs first, it is done
    close(p[1]);             // !!! or we never see EOF (week 5 bug)

    size_t kept = 0;
    char chunk[4096];
    int killed = 0;
    for (;;) {
        long left = lim->timeout_ms - (now_ms() - start);
        if (left <= 0) { res->timed_out = 1; break; }
        struct pollfd pfd = { .fd = p[0], .events = POLLIN };
        int r = poll(&pfd, 1, (int)left);
        if (r == -1 && errno == EINTR) {
            if (lim->cancel && *lim->cancel) { res->cancelled = 1; break; }
            continue;
        }
        if (r == 0) { res->timed_out = 1; break; }
        ssize_t n = read(p[0], chunk, sizeof chunk);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) break;                       // EOF: every writer closed the pipe
        res->total_bytes += (size_t)n;
        size_t room = lim->max_output - kept;
        size_t take = (size_t)n < room ? (size_t)n : room;
        memcpy(res->out + kept, chunk, take);    // keep the head, drop the rest
        kept += take;
        if (lim->kill_after && res->total_bytes > lim->kill_after) {
            res->flooded = 1;
            break;
        }
    }
    if (res->timed_out || res->flooded || res->cancelled) {
        kill(-pid, SIGKILL);                     // the WHOLE group, grandchildren too
        killed = 1;
    }
    close(p[0]);   // a tool still writing now gets SIGPIPE

    // EOF does not mean "exited": the tool may have closed stdout and kept
    // running. Wait, but only until the deadline.
    int status;
    for (;;) {
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) break;
        if (w == -1 && errno != EINTR) { status = 0; break; }
        if (!killed && now_ms() - start >= lim->timeout_ms) {
            res->timed_out = 1;
            kill(-pid, SIGKILL);
            killed = 1;
        }
        struct timespec ten_ms = { 0, 10 * 1000 * 1000 };
        nanosleep(&ten_ms, NULL);
    }
    kill(-pid, SIGKILL);   // sweep: background children that outlived the leader

    res->ms = now_ms() - start;
    if (WIFEXITED(status))   { res->exited = 1;   res->code = WEXITSTATUS(status); }
    if (WIFSIGNALED(status)) { res->signaled = 1; res->sig = WTERMSIG(status); }
    return 0;
}

// strsignal() gives "Killed"; we want the name. (glibc has sigabbrev_np, macOS
// has sys_signame[]; this small table works everywhere.)
static const char *signame(int sig) {
    switch (sig) {
    case SIGKILL: return "SIGKILL";  case SIGTERM: return "SIGTERM";
    case SIGINT:  return "SIGINT";   case SIGPIPE: return "SIGPIPE";
    case SIGXCPU: return "SIGXCPU";  case SIGXFSZ: return "SIGXFSZ";
    case SIGSEGV: return "SIGSEGV";  case SIGABRT: return "SIGABRT";
    case SIGBUS:  return "SIGBUS";   default:      return "SIG?";
    }
}

const char *describe_result(const tool_result_t *r, char *buf, size_t n) {
    const char *why = r->timed_out ? " (timeout)" : r->flooded ? " (output flood)"
                    : r->cancelled ? " (cancelled)" : "";
    if (r->exited)
        snprintf(buf, n, "exit %d%s", r->code, why);
    else if (r->signaled)
        snprintf(buf, n, "killed by %s%s", signame(r->sig), why);
    else
        snprintf(buf, n, "unknown%s", why);
    return buf;
}
