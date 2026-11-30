/* sigpipe_demo.c: writing to a pipe (or socket) nobody reads -> SIGPIPE.
 * Run:  ./sigpipe_demo        (killed by SIGPIPE, like `yes | head -1`)
 *       ./sigpipe_demo ignore (SIG_IGN: write() fails with EPIPE instead)
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    (void)argv;
    if (argc > 1) signal(SIGPIPE, SIG_IGN);    /* servers usually do this */

    int fd[2];
    pipe(fd);
    close(fd[0]);                              /* no reader any more */

    if (write(fd[1], "hi", 2) == -1)
        printf("write failed: %s (we survived)\n", strerror(errno));
    else
        printf("write ok?\n");
    return 0;
}
