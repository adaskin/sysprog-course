/* list_dir.c - list a directory like a tiny `ls -l`.
 * usage: ./list_dir [dir]
 * A directory is just a table of (name -> inode number) entries.
 *
 * macOS / BSD note: struct dirent also has d_namlen and d_type there;
 * Linux has d_type but not d_namlen. d_ino and d_name are POSIX: use those
 * (and strlen(d_name)) for portable code. fstatat() exists on macOS 10.10+. */
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

int main(int argc, char *argv[])
{
    const char *path = argc > 1 ? argv[1] : ".";
    DIR *d = opendir(path);
    if (!d) {
        perror(path);
        return 1;
    }

    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;

        /* d_name is relative to the directory, not to our cwd!
         * fstatat(dirfd(d), name, ...) resolves it in the right place.
         * (stat(e->d_name) only works when path == ".") */
        struct stat st;
        if (fstatat(dirfd(d), e->d_name, &st, AT_SYMLINK_NOFOLLOW) == -1) {
            perror(e->d_name);
            continue;
        }
        char kind = S_ISDIR(st.st_mode) ? 'd' : S_ISLNK(st.st_mode) ? 'l' : '-';
        printf("%c %04o %8lu %10lld  %s\n", kind,
               (unsigned)(st.st_mode & 07777), (unsigned long)e->d_ino,
               (long long)st.st_size, e->d_name);
    }
    closedir(d);
    return 0;
}
