// guard.c: the USER half of the agent guard. Linux only, run as root.
//
//   sudo ./guard [-o events.jsonl] [--deny FILE]... [--secret FILE]... -- command [args...]
//
// 1. load guard.bpf.o into the kernel (the verifier checks it first)
// 2. put the files into the "files" map, attach the programs to their hooks
// 3. fork the command, mark it WATCHED, and only then let it exec
// 4. print every event the kernel sends, as one JSON line, until the command exits
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#include <linux/types.h>
#include <mntent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <unistd.h>
#include <bpf/bpf.h>
#include <bpf/libbpf.h>
#include "guard.h"

static FILE *out;

static const char *what[] = {
    [EV_DENY_OPEN] = "killed: opening this file is denied by policy",
    [EV_TAINT] = "read a secret file: from now on this process may not use the network",
    [EV_DENY_CONNECT] = "blocked: network connection after reading a secret file",
};

static int on_event(void *ctx, void *data, size_t len)
{
    (void)ctx, (void)len;
    const struct event *e = data;
    fprintf(out, "{\"pid\": %u, \"comm\": \"%s\", \"event\": %u, \"why\": \"%s (%s, pid %u)\"}\n",
            e->pid, e->comm, e->kind, what[e->kind], e->comm, e->pid);
    fflush(out);                    // the harness reads this file while we run
    return 0;
}

static void die(const char *msg)
{
    fprintf(stderr, "guard: %s: %s\n", msg, strerror(errno));
    exit(1);
}

static void add_file(int map, const char *path, __u32 rule)
{
    struct stat st;
    if (stat(path, &st) < 0)
        die(path);
    struct file_id id = {
        // the kernel keeps dev_t as major << 20 | minor; stat() packs it differently
        .dev = ((__u64)major(st.st_dev) << 20) | minor(st.st_dev),
        .ino = st.st_ino,
    };
    if (bpf_map_update_elem(map, &id, &rule, BPF_ANY) < 0)
        die("bpf_map_update_elem");
}

static int cgroup_root(void)        // where cgroup v2 is mounted (/sys/fs/cgroup on most systems)
{
    FILE *m = setmntent("/proc/self/mounts", "r");
    struct mntent *e;
    int fd = -1;
    while (m && fd < 0 && (e = getmntent(m)))
        if (strcmp(e->mnt_type, "cgroup2") == 0)
            fd = open(e->mnt_dir, O_RDONLY | O_DIRECTORY);
    if (m)
        endmntent(m);
    return fd;
}

int main(int argc, char **argv)
{
    out = stdout;
    char obj_path[PATH_MAX];        // guard.bpf.o lives next to this program
    snprintf(obj_path, sizeof obj_path, "%s/guard.bpf.o", dirname(strdup(argv[0])));

    struct bpf_object *obj = bpf_object__open_file(obj_path, NULL);
    if (!obj || bpf_object__load(obj) < 0)       // the verifier runs here
        die("loading guard.bpf.o (are you root?)");
    int procs = bpf_object__find_map_fd_by_name(obj, "procs");
    int files = bpf_object__find_map_fd_by_name(obj, "files");
    int events = bpf_object__find_map_fd_by_name(obj, "events");

    int i = 1;
    for (; i < argc && strcmp(argv[i], "--") != 0; i++) {
        if (i + 1 >= argc)
            break;
        if (strcmp(argv[i], "--deny") == 0)
            add_file(files, argv[++i], RULE_DENY);
        else if (strcmp(argv[i], "--secret") == 0)
            add_file(files, argv[++i], RULE_SECRET);
        else if (strcmp(argv[i], "-o") == 0 && !(out = fopen(argv[++i], "a")))
            die(argv[i]);
    }
    if (i + 1 >= argc) {
        fprintf(stderr, "usage: %s [-o FILE] [--deny FILE]... [--secret FILE]... -- command...\n",
                argv[0]);
        return 2;
    }
    char **cmd = &argv[i + 1];

    int cg = cgroup_root();             // connect() hooks hang on a cgroup: the root covers all
    if (cg < 0)
        die("no cgroup v2 mount");
    struct bpf_program *prog;
    bpf_object__for_each_program(prog, obj) {
        struct bpf_link *link = bpf_program__type(prog) == BPF_PROG_TYPE_CGROUP_SOCK_ADDR
            ? bpf_program__attach_cgroup(prog, cg) : bpf_program__attach(prog);
        if (!link)
            die(bpf_program__name(prog));
    }
    struct ring_buffer *rb = ring_buffer__new(events, on_event, NULL, NULL);
    if (!rb)
        die("ring_buffer__new");

    int go[2];                      // the child waits here until it is WATCHED
    if (pipe(go) < 0)
        die("pipe");
    pid_t child = fork();
    if (child < 0)
        die("fork");
    if (child == 0) {
        char c;
        close(go[1]);
        if (read(go[0], &c, 1) != 1)
            _exit(127);
        const char *uid = getenv("SUDO_UID"), *gid = getenv("SUDO_GID");
        if (uid && gid && (setgid(atoi(gid)) < 0 || setuid(atoi(uid)) < 0))
            _exit(127);             // under sudo: run the agent as the real user, not root
        execvp(cmd[0], cmd);
        perror(cmd[0]);
        _exit(127);
    }
    __u32 pid = child, flags = WATCHED;
    if (bpf_map_update_elem(procs, &pid, &flags, BPF_ANY) < 0)
        die("bpf_map_update_elem");
    close(go[0]);
    if (write(go[1], "g", 1) != 1)  // now it may exec: no race, nothing escapes
        die("write");
    close(go[1]);

    int status;
    while (waitpid(child, &status, WNOHANG) == 0)
        ring_buffer__poll(rb, 20);  // wait up to 20 ms for events
    ring_buffer__poll(rb, 0);       // the last few
    ring_buffer__free(rb);
    bpf_object__close(obj);         // detaches everything: the rules are gone
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}
