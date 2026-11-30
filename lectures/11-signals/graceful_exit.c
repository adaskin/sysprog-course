/* graceful_exit.c: the "flag only" handler pattern with sigaction().
 * Ctrl-C (SIGINT) or `kill <pid>` (SIGTERM) -> loop ends -> cleanup
 * runs. SIGUSR1 -> "reload config" (done in main, not in the
 * handler).
 */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static volatile sig_atomic_t stop = 0;
static volatile sig_atomic_t reload = 0;

static void handler(int sig) {
    if (sig == SIGUSR1)
        reload = 1;
    else
        stop = 1; /* SIGINT or SIGTERM */
}

int main(void) {
    struct sigaction sa = {0};
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGUSR1, &sa, NULL);
    signal(SIGHUP, SIG_IGN); /* survive terminal close */

    printf("PID %d: try Ctrl-C, kill -USR1 %d, kill %d\n", getpid(),
           getpid(), getpid());
    while (!stop) { /* exit condition: set by SIGINT/SIGTERM handler*/
        if (reload) {   /* work condition: set by SIGUSR1 handler */
            reload = 0; /* ack / clear before doing the work */
            printf("reloading config...\n"); /* safe here: ordinary
                                                context */
        }

        sleep(1); /* "work"; a signal also wakes sleep() early */
    }
    printf("cleanup: closing files, flushing logs. bye!\n");
    return 0;
}
