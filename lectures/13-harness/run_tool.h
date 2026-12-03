// run_tool.h: run ONE tool call under control.
// This is the heart of every agent harness (and every autograder):
//   fork -> (new process group, limits, cwd, fds) -> exec -> capture -> wait
#ifndef RUN_TOOL_H
#define RUN_TOOL_H
#include <signal.h>
#include <stddef.h>
#include <sys/resource.h>

typedef struct {
    int    timeout_ms;      // wall-clock budget for the whole tool call
    size_t max_output;      // bytes we KEEP for the model (context budget)
    size_t kill_after;      // bytes after which we give up and kill (0 = never)
    rlim_t cpu_sec;         // RLIMIT_CPU   (0 = no limit)
    rlim_t mem_bytes;       // RLIMIT_AS    (0 = no limit)
    rlim_t file_bytes;      // RLIMIT_FSIZE (0 = no limit)
    rlim_t max_fds;         // RLIMIT_NOFILE(0 = no limit)
    const char *workdir;    // chdir() here before exec (NULL = stay)
    volatile sig_atomic_t *cancel; // set by a signal handler -> stop the tool
} limits_t;

typedef struct {
    int    exited, code;     // WIFEXITED / WEXITSTATUS
    int    signaled, sig;    // WIFSIGNALED / WTERMSIG
    int    timed_out;        // we killed it: wall clock
    int    flooded;          // we killed it: too much output
    int    cancelled;        // we killed it: user pressed Ctrl-C
    size_t total_bytes;      // bytes the tool produced
    char  *out;              // first max_output bytes, NUL-terminated (malloc)
    long   ms;               // how long it ran
} tool_result_t;

// Returns 0 if the tool was started (look at res for HOW it ended), -1 on
// harness errors (pipe/fork failed). Caller frees res->out.
int run_tool(char *const argv[], const limits_t *lim, tool_result_t *res);

// One-line human summary: "exit 0", "killed by SIGKILL (timeout)", ...
const char *describe_result(const tool_result_t *res, char *buf, size_t n);

#endif
