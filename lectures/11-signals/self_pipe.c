/* self_pipe.c: the portable "self-pipe trick" (works on macOS too).
 * The handler writes 1 byte into a pipe; poll() wakes up on the read end,
 * so signals join the same event loop as sockets and pipes.
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static int selfpipe[2];

static void handler(int sig) {
    int saved = errno;
    unsigned char s = (unsigned char)sig;
    write(selfpipe[1], &s, 1);                 /* async-signal-safe */
    errno = saved;
}

int main(void) {
    pipe(selfpipe);
    fcntl(selfpipe[0], F_SETFL, O_NONBLOCK);
    fcntl(selfpipe[1], F_SETFL, O_NONBLOCK);   /* handler must never block */

    struct sigaction sa = {0};
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);

    struct pollfd fds[2] = {{.fd = 0, .events = POLLIN},           /* stdin */
                            {.fd = selfpipe[0], .events = POLLIN}};
    printf("type lines, Ctrl-C to quit\n");
    for (;;) {
        if (poll(fds, 2, -1) == -1) continue;  /* EINTR: just poll again */
        if (fds[0].revents & POLLIN) {
            char buf[256];
            ssize_t n = read(0, buf, sizeof(buf));
            if (n <= 0) break;
            printf("you typed: %.*s", (int)n, buf);
        }
        if (fds[1].revents & POLLIN) {
            unsigned char s;
            read(selfpipe[0], &s, 1);
            printf("\nsignal %d arrived via the pipe: bye\n", s);
            break;
        }
    }
    return 0;
}
