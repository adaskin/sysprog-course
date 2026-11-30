/* sigchld_reap.c: reap children in a SIGCHLD handler (no zombies).
 * Ties back to fork/wait (lecture 4-5): the parent is notified
 * instead of blocking in wait().
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t reaped = 0;

static void on_sigchld(int sig) {
    (void)sig;
    int saved = errno; /* waitpid may change errno */
    while (waitpid(-1, NULL, WNOHANG) >
           0) /* signals do not queue: loop! */
        reaped++;
    errno = saved;
}

int main(void) {
    struct sigaction sa = {0};
    sa.sa_handler = on_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags =
        SA_RESTART | SA_NOCLDSTOP; /* no SIGCHLD for stopped kids */
    sigaction(SIGCHLD, &sa, NULL);

    for (int i = 0; i < 5; i++)
        if (fork() == 0) {
            usleep(100000 * i);
            _exit(0);
        }

    while (reaped < 5)
        pause(); /* fine for a demo; see sigsuspend() for the
                    race-free way */
    printf("parent: reaped %d children, no zombies\n", (int)reaped);
    return 0;
}
/*
the fix for pause():
sigset_t mask, prev;
sigemptyset(&mask);
sigaddset(&mask, SIGCHLD);
sigprocmask(SIG_BLOCK, &mask, &prev);   // no SIGCHLD can slip through the test

for (int i = 0; i < 5; i++)
    if (fork() == 0) { usleep(100000*i); _exit(0); }

while (reaped < 5)
    sigsuspend(&prev);                   // atomically unblock + sleep, then re-block
sigprocmask(SIG_SETMASK, &prev, NULL);
*/