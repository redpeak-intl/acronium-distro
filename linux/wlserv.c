/* Два процесса: сервер получает от клиента общий буфер, как в wl_shm. */
#include "ipc.h"

int main(void) {
    struct sockaddr_un sa = { .sun_family = AF_UNIX, .sun_path = "/run/demo-0" };
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (bind(s, (void *)&sa, sizeof sa) || listen(s, 1)) return puts("wlserv: bind failed");
    puts("wlserv: waiting, now run wlcli");
    int c = accept(s, 0, 0), fd = recv_fd(c);
    char *p = fd < 0 ? MAP_FAILED : mmap(0, 4096, PROT_READ, MAP_SHARED, fd, 0);
    printf("wlserv: client says \"%s\"\n", p == MAP_FAILED ? "(nothing)" : p);
    return 0;
}
