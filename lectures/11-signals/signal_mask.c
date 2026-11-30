/* signal_mask.c: block SIGINT, then press Ctrl-C: nothing happens
 * (the signal stays pending). Stop it from another terminal: kill -9 <pid>
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void) {
    sigset_t set, oset;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);

    sigprocmask(SIG_BLOCK, &set, &oset);
    printf("Old set had SIGINT blocked? %d\n", sigismember(&oset, SIGINT));
    printf("id: %d\n", getpid());

    while (1)
        ;
    // kill(getpid(), SIGINT);
    printf("bye bye\n");
    sigprocmask(SIG_UNBLOCK, &set, &oset);
    /* The program terminates with a SIGINT */
    return 0;
}
