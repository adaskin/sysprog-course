/* self_pipe.c: the portable "self-pipe trick" (works on macOS too).
 *
 * Problem: signals arrive asynchronously and can corrupt state,
 * lose information, or cause EINTR races in poll/epoll.
 *
 * Solution: the handler does the bare minimum — write 1 byte into
 * a pipe. The main event loop sees POLLIN on that pipe and handles
 * the signal at a safe point, just like any other I/O event.
 *
 * Why a pipe (not signalfd/eventfd/kqueue)?
 *   pipe + poll + sigaction are all POSIX → portable everywhere.
 */

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

/* selfpipe[0] = read end (polled by main loop)
 * selfpipe[1] = write end (written to by the handler)
 *
 * `static` keeps it out of the global symbol table; the handler
 * needs to reach it without a parameter. */
static int selfpipe[2];

/* Called by the kernel when SIGINT (Ctrl-C) is delivered. */
static void handler(int sig) {
    int saved_errno = errno; /* preserve caller's errno */

    unsigned char s = (unsigned char)sig; /* encode WHICH signal */

    /* Write exactly 1 byte. POSIX guarantees write() is
     * async-signal-safe.  */
    write(selfpipe[1], &s, 1);

    errno = saved_errno; /* restore for main loop */
}

int main(void) {
    /* --- 1. Create the pipe --- */
    if (pipe(selfpipe) == -1) {
        perror("pipe");
        return 1;
    }

    /* Make BOTH ends non-blocking.
     *
     * Write end (critical): the handler must never block.
     *   If the buffer were full, a blocking write() inside the
     *   handler would deadlock the entire process (the main loop
     *   can't drain the pipe because the handler never returns).
     *   With O_NONBLOCK, write() fails with EAGAIN instead.
     *
     * Read end (defensive): if poll() spuriously reports POLLIN
     *   (rare, but possible) and we call read() on an empty pipe,
     *   we get EAGAIN instead of blocking forever. */
    fcntl(selfpipe[0], F_SETFL, O_NONBLOCK);
    fcntl(selfpipe[1], F_SETFL, O_NONBLOCK);

    /* --- 2. Register the handler with sigaction --- */
    struct sigaction sa = {0};
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    /* --- 3. Build the poll set ---
     *
     * fds[0]: stdin  — normal I/O
     * fds[1]: selfpipe[0] — "signal arrived" indicator
     *
     * Designated initializers leave revents = 0 for each entry,
     * which is what poll() expects as input. */
    struct pollfd fds[2] = {
        {.fd = STDIN_FILENO, .events = POLLIN},
        {.fd = selfpipe[0], .events = POLLIN},
    };

    printf("type lines, Ctrl-C to quit\n");

    /* --- 4. The event loop --- */
    for (;;) {
        /* Block until at least one fd is ready.
         * timeout = -1 → wait forever.
         *
         * Returns:
         *   > 0  : number of fds with revents != 0
         *   == 0 : timeout expired (never here, timeout is -1)
         *   < 0  : error. EINTR means a signal we DIDN'T handle
         *          (e.g. SIGCHLD) interrupted us → just loop.
         *          SIGINT won't cause EINTR here because our
         *          handler writes to the pipe and poll returns
         *          cleanly with POLLIN on fds[1]. */
        if (poll(fds, 2, -1) == -1) {
            if (errno == EINTR)
                continue;   /* unhandled signal; retry */
            perror("poll"); /* real error; bail */
            break;
        }

        /* Check stdin. Both ifs (not else-if) because poll can
         * report BOTH fds ready in the same call. */
        if (fds[0].revents & POLLIN) {
            char buf[256];
            ssize_t n = read(STDIN_FILENO, buf, sizeof buf);
            if (n <= 0) /* EOF or error → exit */
                break;
            printf("you typed: %.*s", (int)n, buf);
            fflush(stdout);
        }

        /* Check the self-pipe. If POLLIN, a signal was delivered
         * and the handler wrote its number into the pipe. */
        if (fds[1].revents & POLLIN) {
            unsigned char s;
            read(selfpipe[0], &s, 1); /* drain the 1 byte */
            printf("\nsignal %d arrived via the pipe: bye\n", s);
            break; /* exit on SIGINT */
        }
    }

    /* --- 5. Cleanup --- */
    close(selfpipe[0]);
    close(selfpipe[1]);
    return 0;
}