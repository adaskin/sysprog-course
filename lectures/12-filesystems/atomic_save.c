/* atomic_save.c - update a cache file so readers never see half of it.
 * usage: ./atomic_save <file> <text>
 * Pattern: write a temp file -> fsync -> rename over the old name.
 *
 * macOS note: fsync() there only pushes data to the drive, which may still
 * keep it in its own cache. For a real "on the platter" guarantee macOS has
 * fcntl(fd, F_FULLFSYNC) (used below when available). Linux fsync() already
 * asks the drive to flush. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int atomic_save(const char *path, const char *data, size_t len)
{
    char tmp[4096];
    snprintf(tmp, sizeof tmp, "%s.tmp.%d", path, (int)getpid());

    int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd == -1) { perror("open tmp"); return -1; }

    size_t off = 0;
    while (off < len) {                    /* write() may be partial */
        ssize_t n = write(fd, data + off, len - off);
        if (n == -1) { perror("write"); goto fail; }
        off += (size_t)n;
    }
#ifdef F_FULLFSYNC                         /* macOS */
    if (fcntl(fd, F_FULLFSYNC) == -1 && fsync(fd) == -1) { perror("fsync"); goto fail; }
#else
    if (fsync(fd) == -1) { perror("fsync"); goto fail; }  /* data on disk */
#endif
    if (close(fd) == -1) { perror("close"); unlink(tmp); return -1; }

    if (rename(tmp, path) == -1) {         /* atomic swap of the NAME */
        perror("rename");
        unlink(tmp);
        return -1;
    }
    return 0;

fail:
    close(fd);
    unlink(tmp);
    return -1;
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <file> <text>\n", argv[0]);
        return 1;
    }
    if (atomic_save(argv[1], argv[2], strlen(argv[2])) == -1)
        return 1;
    printf("saved %zu bytes to %s\n", strlen(argv[2]), argv[1]);
    return 0;
}
