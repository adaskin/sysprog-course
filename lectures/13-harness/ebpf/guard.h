/* guard.h: shared by guard.bpf.c (runs in the kernel) and guard.c (user space). */
#ifndef GUARD_H
#define GUARD_H

/* procs map: pid -> flags */
#define WATCHED 1u          /* the agent or one of its children */
#define TAINTED 2u          /* this process has read a secret */

/* files map: (device, inode) -> rule */
#define RULE_DENY   1u      /* a watched process may never open it */
#define RULE_SECRET 2u      /* may open it, but then no more network */

enum { EV_DENY_OPEN = 1, EV_TAINT = 2, EV_DENY_CONNECT = 3 };

struct file_id {            /* a file is (device, inode), not a name */
    __u64 dev;
    __u64 ino;
};

struct event {              /* kernel -> user space, through the ring buffer */
    __u32 pid;
    __u32 kind;
    char comm[16];
};

#endif
