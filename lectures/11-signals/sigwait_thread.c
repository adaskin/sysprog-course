/* sigwait_thread.c: a dedicated signal thread (design 1).
 * main blocks SIGINT/SIGTERM BEFORE creating threads, so every thread
 * inherits the mask; only the signal thread receives them, via sigwait().
 * No handler -> no async-signal-safety restrictions: printf is fine here.
 */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static sigset_t set;
static volatile int running = 1;  /* a real program would use atomic/mutex */

static void *signal_thread(void *arg) {
    (void)arg;
    int sig;
    sigwait(&set, &sig);          /* sleeps until SIGINT or SIGTERM is pending */
    printf("\nsignal thread: got %s, asking workers to stop\n",
           sig == SIGINT ? "SIGINT" : "SIGTERM");
    running = 0;
    return NULL;
}

static void *worker(void *arg) {
    long id = (long)arg;
    while (running) { usleep(300000); }
    printf("worker %ld: finished cleanly\n", id);
    return NULL;
}

int main(void) {
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &set, NULL);   /* inherited by new threads */

    pthread_t st, w[3];
    pthread_create(&st, NULL, signal_thread, NULL);
    for (long i = 0; i < 3; i++) pthread_create(&w[i], NULL, worker, (void *)i);

    printf("PID %d: press Ctrl-C\n", getpid());
    pthread_join(st, NULL);
    for (int i = 0; i < 3; i++) pthread_join(w[i], NULL);
    return 0;
}
