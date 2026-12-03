/* stat_info.c - what the kernel knows about a file (its inode).
 * usage: ./stat_info <path>...
 * Try it on a regular file, a directory, a symlink, /dev/null.
 *
 * Compare with the shell: `stat file` on Linux, `stat -x file` on macOS
 * (the BSD stat prints one cryptic line by default).
 * macOS note: st_mtime is a macro there too (st_mtimespec.tv_sec), so the
 * code below works on both. */
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>

static const char *type_of(mode_t m)
{
    if (S_ISREG(m))  return "regular file";
    if (S_ISDIR(m))  return "directory";
    if (S_ISLNK(m))  return "symbolic link";
    if (S_ISCHR(m))  return "character device";
    if (S_ISBLK(m))  return "block device";
    if (S_ISFIFO(m)) return "FIFO (named pipe)";
    if (S_ISSOCK(m)) return "socket";
    return "unknown";
}

int main(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++) {
        struct stat st;
        /* lstat does NOT follow a symlink; stat would describe its target */
        if (lstat(argv[i], &st) == -1) {
            perror(argv[i]);
            continue;
        }
        printf("%s\n", argv[i]);
        printf("  type   : %s\n", type_of(st.st_mode));
        printf("  inode  : %lu\n", (unsigned long)st.st_ino);
        printf("  links  : %lu\n", (unsigned long)st.st_nlink);
        printf("  mode   : %04o\n", (unsigned)(st.st_mode & 07777));
        printf("  owner  : uid=%u gid=%u\n", (unsigned)st.st_uid, (unsigned)st.st_gid);
        printf("  size   : %lld bytes\n", (long long)st.st_size);
        printf("  blocks : %lld (512-byte units)\n", (long long)st.st_blocks);
        printf("  mtime  : %s", ctime(&st.st_mtime));
    }
    return 0;
}
