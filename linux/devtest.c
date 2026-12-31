/* Проверка /dev и ввода из tty. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int bad;
static void check(const char *what, int ok) {
    if (!ok) { printf("FAIL %s\n", what); bad++; }
}
static int rd(const char *path, char *buf, int n) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    int r = read(fd, buf, n);
    close(fd);
    return r;
}

int main(void) {
    char b[64];
    check("null", rd("/dev/null", b, 8) == 0);
    memset(b, 1, sizeof(b));
    check("zero", rd("/dev/zero", b, 8) == 8 && !b[0] && !b[7]);
    check("yes", rd("/dev/yes", b, 4) == 4 && !memcmp(b, "y\ny\n", 4));
    check("no", rd("/dev/no", b, 2) == 2 && b[0] == 'n');
    check("random", rd("/dev/urandom", b, 16) == 16);
    int fd = open("/dev/full", O_WRONLY);
    check("full", fd >= 0 && write(fd, "x", 1) == -1 && errno == ENOSPC);
    close(fd);
    struct stat st;
    check("chardev", !stat("/dev/null", &st) && S_ISCHR(st.st_mode));
    int count = 0;
    DIR *d = opendir("/dev");
    while (d && readdir(d)) count++;
    check("readdir", count >= 21);
    const char *dirs[] = { "/tmp", "/usr/bin", "/var/log", "/proc", "/sys" };
    for (int i = 0; i < 5; i++)
        check(dirs[i], !stat(dirs[i], &st) && S_ISDIR(st.st_mode));
    printf(bad ? "devtest: %d FAILED\n" : "devtest ALL OK\n", bad);
    int l = rd("/dev/loop0", b, 63);
    if (l > 0) printf("loop0: %.*s\n", l, b);
    else puts("loop0: empty");
    printf("type a line: ");
    fflush(stdout);
    if (fgets(b, sizeof(b), stdin)) printf("got: %s", b);
    return bad;
}
