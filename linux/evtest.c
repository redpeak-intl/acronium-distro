/* Проверка того, на чём стоит цикл событий libwayland. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <unistd.h>

static int bad;
static void check(const char *what, int ok) {
    printf("  %-14s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

int main(void) {
    struct epoll_event ev = { .events = EPOLLIN }, out[4];
    uint64_t v = 5;
    int ep = epoll_create1(EPOLL_CLOEXEC);
    int e = eventfd(0, EFD_NONBLOCK), t = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK);
    ev.data.fd = e;
    check("epoll add", ep >= 0 && !epoll_ctl(ep, EPOLL_CTL_ADD, e, &ev));
    check("add twice", epoll_ctl(ep, EPOLL_CTL_ADD, e, &ev) == -1 && errno == EEXIST);
    check("idle", epoll_wait(ep, out, 4, 0) == 0);
    check("eventfd write", write(e, &v, 8) == 8);
    check("eventfd wake", epoll_wait(ep, out, 4, 100) == 1 && out[0].data.fd == e);
    check("eventfd read", read(e, &v, 8) == 8 && v == 5);
    check("eventfd empty", read(e, &v, 8) == -1 && errno == EAGAIN);
    ev.data.fd = t;
    struct itimerspec it = { .it_value = { 0, 50000000 } };
    check("timer set", !epoll_ctl(ep, EPOLL_CTL_ADD, t, &ev) && !timerfd_settime(t, 0, &it, 0));
    check("timer wake", epoll_wait(ep, out, 4, 1000) == 1 && out[0].data.fd == t);
    check("timer read", read(t, &v, 8) == 8 && v == 1);
    close(t);
    check("closed fd", epoll_wait(ep, out, 4, 0) == 0);
    int sv[2];
    char c;
    check("socketpair", !socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv));
    check("MSG_DONTWAIT", recv(sv[0], &c, 1, MSG_DONTWAIT) == -1 && errno == EAGAIN);
    struct ucred cred;
    socklen_t len = sizeof cred;
    check("peercred", !getsockopt(sv[0], SOL_SOCKET, SO_PEERCRED, &cred, &len));
    check("dup cloexec", fcntl(sv[0], F_DUPFD_CLOEXEC, 0) >= 0);
    puts(bad ? "evtest: FAILED" : "evtest: ALL OK");
    return bad;
}
