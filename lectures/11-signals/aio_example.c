/* aio_example.c
 * Signal-driven (asynchronous) input on stdin (fd 0).
 * The kernel sends SIGIO when there is something to read on fd 0;
 * the handler only sets a flag, and main() does the actual read().
 *
 * Build: make aio_example      Run: ./aio_example   (type lines,
 * Ctrl-C to quit)
 */
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/* See the notes on why "volatile sig_atomic_t" is used */
volatile sig_atomic_t canread = 0;

void sigio_handler(int signo) {
    (void)signo;
    canread = 1; /* only set a flag: no printf/read/write here */
}

void spin_for_io(void) {
    while (!canread) {
        /* busy-wait for the demo; a real program would do useful work
         * here */
        // sleep(1);
    }
}

int main(void) {
    /* set owner for fd: this process receives SIGIO for fd 0 */
    fcntl(0, F_SETOWN, getpid());

    /* enable SIGIO on fd.
     * NOTE: F_SETFL REPLACES all status flags. To also make read()
     * non-blocking (Task 1), set both in ONE call:  fcntl(fd,
     * F_SETFL, flags | O_ASYNC | O_NONBLOCK); Two separate F_SETFL
     * calls would undo each other. */
    int flags = fcntl(0, F_GETFL);
    fcntl(0, F_SETFL, flags | O_ASYNC);

    /* set signal handler */
    struct sigaction action = {0};
    action.sa_handler = &sigio_handler;
    sigemptyset(&action.sa_mask);

    /* you can also use sa_sigaction:
     * action.sa_sigaction = &sigio_handler; // needs the 3-argument
     * prototype action.sa_flags = SA_SIGINFO;
     */
    if (sigaction(SIGIO, &action, NULL) == -1) {
        perror("signal action");
        exit(EXIT_FAILURE);
    }

    char buf[256];
    ssize_t n;

    for (;;) {
        spin_for_io(); /* you may be doing something else */
        canread =
            0; /* reset BEFORE reading, so a new SIGIO is not lost */
        while ((n = read(0, buf, sizeof(buf))) > 0) {
            printf("your msg: %.*s", (int)n, buf);
            fflush(stdout);
        }
        /* stdin is still BLOCKING here, so read() waits for the next
         * line; it returns 0 at EOF (Ctrl-D) */
        if (n == 0) {
            printf("bye\n");
            return 0;
        }
    }
}
