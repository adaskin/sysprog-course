/* rt_sigqueue.c: a real-time signal carries a small payload (an int).
 * The receiver uses SA_SIGINFO to read it from info->si_value.
 */
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t got_value = -1;

static void rt_handler(int sig, siginfo_t *info, void *ctx) {
    (void)sig; (void)ctx;
    got_value = info->si_value.sival_int;      /* the payload */
}

int main(void) {
    struct sigaction sa = {0};
    sa.sa_sigaction = rt_handler;              /* 3-argument handler ...   */
    sa.sa_flags = SA_SIGINFO;                  /* ... enabled by this flag */
    sigemptyset(&sa.sa_mask);
    sigaction(SIGRTMIN + 5, &sa, NULL);

    pid_t parent = getpid();
    if (fork() == 0) {                         /* child sends 42 to parent */
        union sigval value = {.sival_int = 42};
        sigqueue(parent, SIGRTMIN + 5, value);
        _exit(0);
    }
    while (got_value == -1) pause();
    printf("parent received payload %d\n", (int)got_value);
    wait(NULL);
    return 0;
}
