// harness.c: a tiny agent harness.
//
//   ./harness plans/ok.txt            run the "model's" plan in ./workspace
//   HARNESS_HOOK=hooks/deny_rm.sh ./harness plans/rm.txt
//
// The "model" here is a text file: one action per line. A real harness would
// send the transcript to an LLM over HTTPS (a socket, week 10) and get the
// next action back. Everything AFTER that is the same: parse, check, run,
// observe, log, repeat. That "everything after" is the harness.
//
// Plan line format:
//   tool arg1 "arg two" ...     run a tool (no shell!)
//   DONE some final answer      stop
//   # comment
#define _GNU_SOURCE
#include "run_tool.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_STEPS 10          // agents loop forever if you let them: budget!
#define MAX_ARGS  32

static volatile sig_atomic_t stop_requested = 0;
static void on_sigint(int sig) { (void)sig; stop_requested = 1; }

// ---------- 1. the "model" ---------------------------------------------------
static char *model_next_action(FILE *plan, char *line, size_t n) {
    while (fgets(line, (int)n, plan)) {
        line[strcspn(line, "\n")] = '\0';
        if (line[0] && line[0] != '#') return line;
    }
    return NULL;   // model has nothing more to say
}

// ---------- 2. parse: text -> argv, WITHOUT a shell ---------------------------
// Supports "double quoted args". No $, no ;, no |, no globs: those are shell
// features, and the whole point is that there is no shell to interpret them.
static int parse_argv(char *s, char *argv[], int max) {
    int argc = 0;
    while (*s && argc < max - 1) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s) break;
        if (*s == '"') {
            argv[argc++] = ++s;
            while (*s && *s != '"') s++;
        } else {
            argv[argc++] = s;
            while (*s && *s != ' ' && *s != '\t') s++;
        }
        if (*s) *s++ = '\0';
    }
    argv[argc] = NULL;
    return argc;
}

// ---------- 3. policy: may the model run this? --------------------------------
static const char *ALLOWED[] = { "ls", "cat", "head", "wc", "grep", "echo",
                                 "sleep", "yes", "sh", "rm", "../hog", "../spin",
                                 NULL };   // ../hog: tools run INSIDE workspace/

static int is_allowed(const char *prog) {
    for (int i = 0; ALLOWED[i]; i++)
        if (strcmp(prog, ALLOWED[i]) == 0) return 1;
    return 0;
}

// Paths must stay inside the workspace. A purely lexical check (no '/' at the
// start, no ".." part) is the first line of defence; realpath() then catches
// symlinks that point outside. (Still racy! See safe_open.c and the notes.)
static int path_escapes(const char *arg, const char *root) {
    if (arg[0] == '/') return 1;
    if (strcmp(arg, "..") == 0 || strncmp(arg, "../", 3) == 0 ||
        strstr(arg, "/../") || (strlen(arg) >= 3 && strcmp(arg + strlen(arg) - 3, "/..") == 0))
        return 1;
    char full[PATH_MAX], real[PATH_MAX];
    snprintf(full, sizeof full, "%s/%s", root, arg);
    if (!realpath(full, real)) return 0;          // does not exist (yet): lexical check passed
    size_t len = strlen(root);
    return !(strncmp(real, root, len) == 0 && (real[len] == '/' || real[len] == '\0'));
}

static const char *check_policy(char *const argv[], const char *root) {
    if (!is_allowed(argv[0])) return "tool not in allowlist";
    for (int i = 1; argv[i]; i++)
        if (argv[i][0] != '-' && path_escapes(argv[i], root))
            return "path escapes the workspace";
    return NULL;
}

// ---------- 4. hook: an external program gets a veto --------------------------
// Convention: exit 0 = allow, exit 2 = block (stderr says why), anything else
// (crash, timeout, missing) = block. Hooks FAIL CLOSED.
static const char *run_hook(const char *hook, char *const argv[], char *why, size_t n) {
    char *hargv[MAX_ARGS + 1];
    int i = 0;
    hargv[i++] = (char *)hook;
    for (int j = 0; argv[j] && i < MAX_ARGS; j++) hargv[i++] = argv[j];
    hargv[i] = NULL;
    limits_t lim = { .timeout_ms = 2000, .max_output = 200 };  // hooks are tools too
    tool_result_t r;
    if (run_tool(hargv, &lim, &r) == -1) return "hook could not start";
    int ok = r.exited && r.code == 0;
    snprintf(why, n, "blocked by hook: %s", r.out[0] ? r.out : "(no reason)");
    why[strcspn(why, "\n")] = '\0';
    free(r.out);
    return ok ? NULL : why;
}

// ---------- 5. transcript: append-only JSON lines -----------------------------
static void json_str(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') fprintf(f, "\\%c", c);
        else if (c == '\n') fputs("\\n", f);
        else if (c < 0x20) fprintf(f, "\\u%04x", c);
        else fputc(c, f);
    }
    fputc('"', f);
}

// Build the whole line in memory, then ONE write() on an O_APPEND fd: records
// from concurrent harnesses never interleave (week 4-5, "two agents, one log").
static void log_step(int fd, int step, const char *action, const char *status,
                     const char *output) {
    char *buf = NULL;
    size_t len = 0;
    FILE *m = open_memstream(&buf, &len);
    fprintf(m, "{\"step\":%d,\"action\":", step);
    json_str(m, action);
    fputs(",\"status\":", m);
    json_str(m, status);
    fputs(",\"output\":", m);
    json_str(m, output);
    fputs("}\n", m);
    fclose(m);
    if (write(fd, buf, len) != (ssize_t)len) perror("transcript");
    free(buf);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s plan.txt [workspace]\n", argv[0]);
        return 2;
    }
    FILE *plan = fopen(argv[1], "r");
    if (!plan) { perror(argv[1]); return 1; }
    const char *ws = argc > 2 ? argv[2] : "workspace";
    mkdir(ws, 0755);
    char root[PATH_MAX];
    if (!realpath(ws, root)) { perror(ws); return 1; }
    const char *hook = getenv("HARNESS_HOOK");

    // Tools live in their own process groups, so Ctrl-C from the terminal hits
    // only US. We must stop the running tool ourselves. No SA_RESTART: we want
    // poll() to return EINTR so run_tool() notices quickly.
    struct sigaction sa = { .sa_handler = on_sigint };
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    int tlog = open("transcript.jsonl", O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (tlog == -1) { perror("transcript.jsonl"); return 1; }

    limits_t lim = {
        .timeout_ms = 2000, .max_output = 512, .kill_after = 1 << 20,
        .cpu_sec = 1, .mem_bytes = 256u << 20, .file_bytes = 1 << 20,
        .max_fds = 64, .workdir = root, .cancel = &stop_requested,
    };

    char line[1024], action[1024], status[128];
    for (int step = 1; step <= MAX_STEPS && !stop_requested; step++) {
        if (!model_next_action(plan, line, sizeof line)) break;
        strcpy(action, line);                       // parse_argv cuts `line` up
        printf("🤖 step %d: %s\n", step, action);

        if (strncmp(line, "DONE", 4) == 0) {
            printf("✅ final answer:%s\n", line + 4);
            log_step(tlog, step, action, "done", "");
            break;
        }
        char *targv[MAX_ARGS];
        if (parse_argv(line, targv, MAX_ARGS) == 0) continue;

        char why[256];
        const char *deny = check_policy(targv, root);
        if (!deny && hook) deny = run_hook(hook, targv, why, sizeof why);
        if (deny) {
            // The refusal is an OBSERVATION: the model sees it and can adapt.
            printf("   ⛔ %s\n", deny);
            log_step(tlog, step, action, "denied", deny);
            continue;
        }

        tool_result_t r;
        if (run_tool(targv, &lim, &r) == -1) { perror("run_tool"); break; }
        describe_result(&r, status, sizeof status);
        size_t kept = strlen(r.out);
        printf("   ⚙️  %s, %ld ms, %zu bytes", status, r.ms, r.total_bytes);
        if (r.total_bytes > kept) printf(" (kept %zu)", kept);
        printf("\n");
        char obs[700];
        snprintf(obs, sizeof obs, "%s%s", r.out,
                 r.total_bytes > kept ? "\n[... output truncated ...]" : "");
        printf("   👀 %.*s\n", 120, obs[0] ? obs : "(no output)");
        log_step(tlog, step, action, status, obs);
        free(r.out);
    }
    if (stop_requested) printf("🛑 interrupted: tools killed, transcript saved\n");
    close(tlog);
    fclose(plan);
    return 0;
}
