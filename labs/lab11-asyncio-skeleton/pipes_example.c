/* pipes_example.c
 * A pipe whose read end is non-blocking: the parent's read() returns
 * immediately (-1, errno = EAGAIN) instead of waiting for the child.
 *
 * Build: make pipes_example    Run: ./pipes_example
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int fd[2];
    if (pipe(fd) == -1) {
        perror("pipe");
        return 1;
    }
    /* make the read end non-blocking */
    fcntl(fd[0], F_SETFL, O_NONBLOCK);

    printf("started\n");
    fflush(stdout); /* flush before fork, or "started" may be printed twice */
    pid_t p = fork();
    if (p > 0) { /* parent */
        char buf[1024] = {0};
        ssize_t n = read(fd[0], buf, sizeof(buf) - 1);
        printf("read did not wait, because of O_NONBLOCK\n");
        if (n == -1 && errno == EAGAIN)
            printf("nothing to read yet (EAGAIN): the child is still sleeping\n");
        else
            printf("The child says: %s\n", buf);
        /* (In Task 1 you will be told by SIGIO when the data arrives.) */
    } else { /* child */
        sleep(1); /* sleep to finish after parent */
        char msg[1024] = {0};
        snprintf(msg, sizeof(msg), "Score is %d", 10 + 10);
        write(fd[1], msg, sizeof(msg));
        printf("child done\n");
    }

    close(fd[0]);
    close(fd[1]);
    return 0;
}
