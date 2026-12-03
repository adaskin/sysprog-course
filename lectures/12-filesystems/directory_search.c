/* directory_search.c - return as soon as <name> is found in <dir>.
 * usage: ./directory_search <dir> <name>
 *
 * Fixes vs. the classroom version:
 *  - main() checked argc > 1 but used argv[2]  -> need argc >= 3.
 *  - opendir() result was not checked (NULL -> crash in readdir).
 *  - stat(dp->d_name) looked the name up in the CURRENT directory, not in
 *    <dir>. fstatat(dirfd(dirp), name, ...) resolves it relative to the
 *    open directory (POSIX 2008: works on Linux and on macOS 10.10+).
 *  - the return value was ignored, so the program printed nothing useful.
 *
 * macOS / BSD note: d_type and DT_DIR also exist there, but they are not in
 * POSIX, and some Linux file systems return DT_UNKNOWN. When you need the
 * type for sure, use the stat() result (S_ISDIR / S_ISREG), as below.
 */
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

int exists(const char *directory, const char *name)
{
    DIR *dirp = opendir(directory);
    if (!dirp) {
        perror(directory);
        return -1;
    }

    struct dirent *dp;
    while ((dp = readdir(dirp)) != NULL) {
        struct stat s;
        if (fstatat(dirfd(dirp), dp->d_name, &s, AT_SYMLINK_NOFOLLOW) == 0) {
            if (S_ISDIR(s.st_mode))
                printf("directory: %s\n", dp->d_name);
            else if (S_ISREG(s.st_mode))
                printf("regular:   %s\n", dp->d_name);
        }
        if (strcmp(dp->d_name, name) == 0) {
            closedir(dirp);
            return 1; /* Found */
        }
    }
    closedir(dirp);
    return 0; /* Not Found */
}

int main(int argc, char *argv[])
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <dir> <name>\n", argv[0]);
        return 2;
    }
    int r = exists(argv[1], argv[2]);
    if (r == -1)
        return 2;
    puts(r ? "found" : "not found");
    return r ? 0 : 1;
}
