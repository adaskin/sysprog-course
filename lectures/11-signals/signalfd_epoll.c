/* signalfd_epoll.c (Linux): an epoll echo server that also "reads" signals.
 * SIGINT/SIGTERM become readable events on a file descriptor, so the event
 * loop handles them like any other fd: no handler, no flags, no EINTR.
 *   ./signalfd_epoll      then:  nc 127.0.0.1 8080   ... and Ctrl-C the server
 */
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    sigprocmask(SIG_BLOCK, &mask, NULL);       /* 1. block: no default action */
    int sfd = signalfd(-1, &mask, 0);          /* 2. pending signals -> fd   */

    int lfd = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons(8080),
                               .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) == -1 || listen(lfd, 16) == -1) {
        perror("bind/listen");
        return 1;
    }

    int ep = epoll_create1(0);
    struct epoll_event ev = {.events = EPOLLIN}, events[16];
    ev.data.fd = lfd; epoll_ctl(ep, EPOLL_CTL_ADD, lfd, &ev);
    ev.data.fd = sfd; epoll_ctl(ep, EPOLL_CTL_ADD, sfd, &ev);   /* 3. watch it */

    printf("echo server on 127.0.0.1:8080, PID %d (Ctrl-C to stop)\n", getpid());
    for (int running = 1; running;) {
        int n = epoll_wait(ep, events, 16, -1);
        for (int i = 0; i < n; i++) {
            int fd = events[i].data.fd;
            if (fd == sfd) {                                  /* a signal! */
                struct signalfd_siginfo si;
                read(sfd, &si, sizeof(si));
                printf("\ngot signal %u from PID %u: shutting down\n",
                       si.ssi_signo, si.ssi_pid);
                running = 0;
            } else if (fd == lfd) {                           /* new client */
                int c = accept(lfd, NULL, NULL);
                ev.data.fd = c;
                epoll_ctl(ep, EPOLL_CTL_ADD, c, &ev);
            } else {                                          /* client data */
                char buf[512];
                ssize_t k = read(fd, buf, sizeof(buf));
                if (k <= 0) close(fd);
                else write(fd, buf, k);
            }
        }
    }
    close(lfd); close(sfd); close(ep);
    printf("clean exit\n");
    return 0;
}
