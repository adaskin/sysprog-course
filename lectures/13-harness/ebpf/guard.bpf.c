// guard.bpf.c: the KERNEL half of the agent guard (eBPF). Linux only.
//
// Three rules for the agent and every process it starts:
//   1. opening a DENY file kills the process before it can read a byte
//   2. opening a SECRET file marks the process TAINTED (the flag is copied on fork)
//   3. a TAINTED process may not connect() to the network: EPERM
// Hooks: tracepoints (fork, exit, openat) and a cgroup hook (connect). They work on
// stock kernels. With BPF LSM on, rules 1 and 3 can be lsm/ hooks (see the slides).
// guard.c loads this file, fills the maps and starts the agent.
#include "vmlinux.h"
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_tracing.h>
#include <bpf/bpf_core_read.h>
#include "guard.h"

#define SIGKILL 9

char LICENSE[] SEC("license") = "GPL";      // needed for bpf_send_signal and others

struct {                                    // pid -> WATCHED | TAINTED
    __uint(type, BPF_MAP_TYPE_HASH);
    __uint(max_entries, 8192);
    __type(key, __u32);
    __type(value, __u32);
} procs SEC(".maps");

struct {                                    // (dev, inode) -> RULE_DENY or RULE_SECRET
    __uint(type, BPF_MAP_TYPE_HASH);
    __uint(max_entries, 64);
    __type(key, struct file_id);
    __type(value, __u32);
} files SEC(".maps");

struct {                                    // events for guard.c to print
    __uint(type, BPF_MAP_TYPE_RINGBUF);
    __uint(max_entries, 1 << 16);
} events SEC(".maps");

static void report(__u32 pid, __u32 kind)
{
    struct event *e = bpf_ringbuf_reserve(&events, sizeof(*e), 0);
    if (!e)
        return;                             // buffer full: drop the event, never block
    e->pid = pid;
    e->kind = kind;
    bpf_get_current_comm(e->comm, sizeof(e->comm));
    bpf_ringbuf_submit(e, 0);
}

// fork(): the child gets a copy of its parent's flags (WATCHED, and TAINTED too)
SEC("tp_btf/sched_process_fork")
int BPF_PROG(on_fork, struct task_struct *parent, struct task_struct *child)
{
    __u32 ppid = parent->tgid, cpid = child->tgid;
    __u32 *flags = bpf_map_lookup_elem(&procs, &ppid);
    if (flags) {
        __u32 copy = *flags;
        bpf_map_update_elem(&procs, &cpid, &copy, BPF_ANY);
    }
    return 0;
}

SEC("tp_btf/sched_process_exit")
int BPF_PROG(on_exit, struct task_struct *task)
{
    __u32 pid = task->tgid;
    if (task->pid == task->tgid)            // the whole process, not just one thread
        bpf_map_delete_elem(&procs, &pid);
    return 0;
}

// After open returns a new fd: look at the file the kernel REALLY opened.
// No path strings: symlinks, "..", hard links all lead to the same (dev, inode).
static int check_fd(long fd)
{
    if (fd < 0)
        return 0;                           // the open failed anyway
    __u32 pid = bpf_get_current_pid_tgid() >> 32;
    __u32 *flags = bpf_map_lookup_elem(&procs, &pid);
    if (!flags)
        return 0;                           // not the agent: not our business

    struct task_struct *task = (void *)bpf_get_current_task();
    struct file **fds = BPF_CORE_READ(task, files, fdt, fd);    // the fd table (lecture 4)
    struct file *file;
    bpf_probe_read_kernel(&file, sizeof(file), &fds[fd]);
    struct file_id id = {
        .dev = BPF_CORE_READ(file, f_inode, i_sb, s_dev),
        .ino = BPF_CORE_READ(file, f_inode, i_ino),
    };
    __u32 *rule = bpf_map_lookup_elem(&files, &id);
    if (!rule)
        return 0;
    if (*rule == RULE_DENY) {
        report(pid, EV_DENY_OPEN);
        bpf_send_signal(SIGKILL);           // delivered before we return to user space
    } else if (!(*flags & TAINTED)) {       // RULE_SECRET: allow it, but remember
        *flags |= TAINTED;
        report(pid, EV_TAINT);
    }
    return 0;
}

SEC("tracepoint/syscalls/sys_exit_openat")
int on_openat(struct trace_event_raw_sys_exit *ctx) { return check_fd(ctx->ret); }

SEC("tracepoint/syscalls/sys_exit_openat2")
int on_openat2(struct trace_event_raw_sys_exit *ctx) { return check_fd(ctx->ret); }

// connect() on an IPv4/IPv6 socket. Return 1 = go ahead, 0 = refuse (EPERM).
static int check_connect(void)
{
    __u32 pid = bpf_get_current_pid_tgid() >> 32;
    __u32 *flags = bpf_map_lookup_elem(&procs, &pid);
    if (!flags || !(*flags & TAINTED))
        return 1;
    report(pid, EV_DENY_CONNECT);
    return 0;
}

SEC("cgroup/connect4")
int on_connect4(struct bpf_sock_addr *ctx) { return check_connect(); }

SEC("cgroup/connect6")
int on_connect6(struct bpf_sock_addr *ctx) { return check_connect(); }
