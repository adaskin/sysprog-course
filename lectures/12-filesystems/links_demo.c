/* links_demo.c - hard links, symlinks, and "deleting" a file that is open.
 * usage: ./links_demo   (works in a fresh scratch dir "links_tmp")
 * Same output on Linux and macOS (inode numbers differ).
 * Find "deleted but still open" files: `lsof +L1` (Linux and macOS). */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static void show(const char *p)
{
    struct stat st;
    if (lstat(p, &st) == -1) { printf("  %-10s (gone)\n", p); return; }
    printf("  %-10s inode=%lu links=%lu size=%lld%s\n", p,
           (unsigned long)st.st_ino, (unsigned long)st.st_nlink,
           (long long)st.st_size, S_ISLNK(st.st_mode) ? "  <- symlink" : "");
}

int main(void)
{
    mkdir("links_tmp", 0755);              /* EEXIST is fine */
    if (chdir("links_tmp") == -1) { perror("chdir"); return 1; }
    unlink("a"); unlink("b"); unlink("s");

    int fd = open("a", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    write(fd, "hello\n", 6);

    link("a", "b");                        /* 2nd name, SAME inode */
    symlink("a", "s");                     /* new inode holding the text "a" */
    puts("after link + symlink:");
    show("a"); show("b"); show("s");

    char target[64];
    ssize_t n = readlink("s", target, sizeof target - 1);
    if (n >= 0) { target[n] = '\0'; printf("  s -> \"%s\"\n", target); }

    unlink("a");                           /* remove ONE name */
    puts("after unlink(\"a\"):");
    show("a"); show("b"); show("s");
    printf("  open(\"s\") -> %s\n", open("s", O_RDONLY) == -1 ? "fails: dangling" : "ok");

    unlink("b");                           /* last name gone, but fd is open */
    write(fd, "still writable\n", 15);
    struct stat st;
    fstat(fd, &st);
    printf("after unlink(\"b\"): fd still works, links=%lu size=%lld\n",
           (unsigned long)st.st_nlink, (long long)st.st_size);
    close(fd);                             /* NOW the inode and data are freed */

    unlink("s");
    chdir("..");
    rmdir("links_tmp");                    /* only works on an empty dir */
    return 0;
}
