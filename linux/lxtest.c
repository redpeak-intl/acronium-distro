/* Самопроверка системных вызовов. */
#include "ipc.h"
#include <fcntl.h>
#include <stdlib.h>
#include <time.h>

static int bad;
static void check(const char *what, int ok) {
    printf("  %-12s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) bad++;
}

int main(void) {
    char buf[64] = { 0 };
    char *big = malloc(300000);
    if (big) memset(big, 7, 300000);
    check("malloc", big && big[299999] == 7);
    free(big);

    FILE *f = fopen("/lxtest.txt", "w");
    if (f) { fputs("disk", f); fclose(f); }
    f = fopen("/lxtest.txt", "r");
    check("file", f && fgets(buf, sizeof buf, f) && !strcmp(buf, "disk"));
    if (f) fclose(f);
    unlink("/lxtest.txt");

    int p[2];
    memset(buf, 0, sizeof buf);
    check("pipe", !pipe(p) && write(p[1], "pipe", 4) == 4 && read(p[0], buf, 4) == 4 && !strcmp(buf, "pipe"));

    struct pollfd pf = { p[0], POLLIN, 0 };
    check("poll empty", poll(&pf, 1, 50) == 0);
    write(p[1], "x", 1);
    check("poll data", poll(&pf, 1, 50) == 1 && (pf.revents & POLLIN));

    int s[2], fd = memfd_create("shm", 0);
    char *a = MAP_FAILED, *b = MAP_FAILED;
    if (fd >= 0 && !ftruncate(fd, 8192)) a = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    check("memfd+mmap", a != MAP_FAILED);
    if (!socketpair(AF_UNIX, SOCK_STREAM, 0, s) && a != MAP_FAILED && !send_fd(s[0], fd)) {
        int got = recv_fd(s[1]);
        if (got >= 0) b = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, got, 0);
    }
    if (b != MAP_FAILED) strcpy(a + 5000, "shared");
    check("SCM_RIGHTS", b != MAP_FAILED && b != a && !strcmp(b + 5000, "shared"));

    struct timespec t0, t1, d = { 0, 100000000 };
    clock_gettime(CLOCK_MONOTONIC, &t0);
    nanosleep(&d, 0);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    check("clock/sleep", (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000 >= 80);

    printf("lxtest: %s\n", bad ? "FAILED" : "ALL OK");
    return bad;
}
