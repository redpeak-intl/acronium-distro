#include <stdio.h>
#include <stdlib.h>
#include <sys/utsname.h>

int main(int argc, char **argv) {
    struct utsname u;
    uname(&u);
    char *p = malloc(100000);
    printf("Hello from musl on %s %s!\n", u.sysname, u.release);
    printf("argc=%d, malloc=%s, pi=%.5f\n", argc, p ? "ok" : "fail", 355.0 / 113.0);
    for (int i = 1; i < argc; i++) printf("  arg %d: %s\n", i, argv[i]);
    free(p);
    return 0;
}
