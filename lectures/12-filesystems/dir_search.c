/* dir_search.c - list a directory and look for a file name in it.
 * usage: ./dir_search <dir> <name>
 *
 * Fixes vs. the classroom version:
 *  - d_name is only a NAME, relative to <dir>; stat(d_name) looked it up in
 *    the current directory. We build "<dir>/<name>" first.
 *  - use DT_DIR instead of the magic number 4.
 *  - d_type can be DT_UNKNOWN on some file systems (older XFS, NFS, ...),
 *    so we fall back to lstat() when it is not set.
 *  - exists() returns -1 on error; `if (-1)` is TRUE, so the old main()
 *    printed "bulundu" when the directory could not be opened.
 *
 * macOS / BSD note: struct dirent there has `d_namlen` (length of d_name).
 * Linux (glibc) has NO d_namlen, so the old `len == dp->d_namlen` compiled
 * on a Mac but not on Linux. strlen(dp->d_name) works on both.
 */
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

int exists(const char *dir, const char *fname)
{
    DIR *dirp = opendir(dir);
    if (!dirp) {
        perror(dir);
        return -1;
    }

    struct dirent *dp;
    int found = 0;
    while ((dp = readdir(dirp)) != NULL) {
        int is_dir = 0, is_reg = 0;

        if (dp->d_type != DT_UNKNOWN) {      /* cheap: no extra syscall */
            is_dir = dp->d_type == DT_DIR;
            is_reg = dp->d_type == DT_REG;
        } else {                             /* fallback: ask the inode */
            char full[4096];
            struct stat s;
            snprintf(full, sizeof full, "%s/%s", dir, dp->d_name);
            if (lstat(full, &s) == 0) {
                is_dir = S_ISDIR(s.st_mode);
                is_reg = S_ISREG(s.st_mode);
            }
        }

        if (is_dir)
            printf("directory: %s\n", dp->d_name);
        else if (is_reg)
            printf("regular:   %s\n", dp->d_name);
        else
            printf("other:     %s\n", dp->d_name);

        if (strcmp(dp->d_name, fname) == 0)
            found = 1;                       /* keep listing, then report */
    }
    closedir(dirp);
    return found;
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
    puts(r ? "bulundu" : "bulunamadi");     /* found / not found */
    return r ? 0 : 1;
}
