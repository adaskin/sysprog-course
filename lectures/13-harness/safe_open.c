// safe_open.c: why "check the path, then open it" is not enough.
//
//   ./safe_open            builds a workspace with an evil symlink and
//                          compares three ways of opening "inside" it.
// Linux: the 3rd way is openat2(RESOLVE_BENEATH) (Linux >= 5.6).
// 🍎 macOS has no openat2; the 3rd way there is O_NOFOLLOW_ANY (macOS 11+),
//    which refuses symlinks in ANY part of the path, but still allows "..".
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __linux__
#include <linux/openat2.h>   // struct open_how, RESOLVE_*
#include <sys/syscall.h>
#endif

static void report(const char *how, int fd, int bad) {
    if (fd >= 0) {
        char buf[40] = {0};
        ssize_t n = read(fd, buf, sizeof buf - 1);
        if (n > 0) buf[strcspn(buf, "\n")] = '\0';
        printf("  %-26s -> opened %s  \"%s\"\n", how, bad ? "😱" : "✅", buf);
        close(fd);
    } else {
        printf("  %-26s -> refused %s (%s)\n", how, bad ? "✅" : "😱", strerror(errno));
    }
}

#ifdef __linux__
#define SAFE_NAME "openat2(RESOLVE_BENEATH)"
// glibc has no wrapper for openat2 on older systems: call it directly.
static int safe_openat(int dirfd, const char *path) {
    struct open_how how = {
        .flags   = O_RDONLY,
        .resolve = RESOLVE_BENEATH        // every step must stay under dirfd
                 | RESOLVE_NO_MAGICLINKS, // no /proc/self/fd/... tricks
    };
    return (int)syscall(SYS_openat2, dirfd, path, &how, sizeof how);
}
#elif defined(O_NOFOLLOW_ANY)
#define SAFE_NAME "openat(O_NOFOLLOW_ANY)"
static int safe_openat(int dirfd, const char *path) {
    return openat(dirfd, path, O_RDONLY | O_NOFOLLOW_ANY);
}
#else
#define SAFE_NAME "(no safe open here)"
static int safe_openat(int dirfd, const char *path) {
    (void)dirfd; (void)path;
    errno = ENOSYS;
    return -1;
}
#endif

int main(void) {
    mkdir("ws", 0755);
    FILE *f = fopen("ws/notes.txt", "w");
    fputs("hello from inside the workspace\n", f);
    fclose(f);
    unlink("ws/evil");
    symlink("/etc", "ws/evil");           // the model (or a cloned repo!) made this

    int ws = open("ws", O_RDONLY | O_DIRECTORY);
    const char *paths[] = { "notes.txt", "../safe_open.c", "evil/hostname" };

    for (int i = 0; i < 3; i++) {
        printf("📄 %s\n", paths[i]);
        // 1. naive: just open it relative to the workspace
        int bad = i > 0;   // only notes.txt is really inside
        report("openat()", openat(ws, paths[i], O_RDONLY), bad);
        // 2. O_NOFOLLOW: only refuses a symlink in the LAST component
        report("openat(O_NOFOLLOW)", openat(ws, paths[i], O_RDONLY | O_NOFOLLOW), bad);
        // 3. the kernel checks every step, atomically: no check/use race
        report(SAFE_NAME, safe_openat(ws, paths[i]), bad);
    }
    close(ws);
    return 0;
}
