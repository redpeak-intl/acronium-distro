/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Секундомер. */
#include "zclient.h"

static void show(long ms) {
    char t[] = "00:00.0";
    long s = ms / 1000;
    t[0] += s / 600 % 10; t[1] += s / 60 % 10;
    t[3] += s % 60 / 10;  t[4] += s % 10;
    t[6] += ms / 100 % 10;
    z_text(52, 16, t, 0x000000, 0xD8D8D8);
}

ENTRY {
    z_window("Clock", 160, 80);
    z_button(8, 44, 68, 28, "Start");
    z_button(84, 44, 68, 28, "Reset");
    long total = 0, since = 0, last = -1;
    int running = 0;
    for (;;) {
        struct ac_msg m;
        while (z_poll(&m)) {
            if (m.type == ZP_CLOSE) ac_exit();
            if (m.type != ZP_CLICK || m.arg[1] < 44) continue;
            if (m.arg[0] < 80) {
                if (running) total += ac_time_ms() - since;
                else since = ac_time_ms();
                running = !running;
                z_button(8, 44, 68, 28, running ? "Stop" : "Start");
            } else {
                total = 0;
                since = ac_time_ms();
            }
        }
        long now = total + (running ? ac_time_ms() - since : 0);
        if (now / 100 != last) { last = now / 100; show(now); }
        ac_sleep(20);
    }
}
