#include "ipc.h"

int main(void) {
    struct sockaddr_un sa = { .sun_family = AF_UNIX, .sun_path = "/run/demo-0" };
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (connect(s, (void *)&sa, sizeof sa)) return puts("wlcli: no server");
    int fd = memfd_create("buf", 0);
    ftruncate(fd, 4096);
    char *p = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    strcpy(p, "hello through shared memory");
    send_fd(s, fd);
    puts("wlcli: buffer sent");
    return 0;
}
