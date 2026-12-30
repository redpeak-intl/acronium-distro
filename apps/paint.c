/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Рисовалка: палитра сверху, кнопка CLR очищает холст. */
#include "zclient.h"

static const unsigned colors[] =
    { 0x000000, 0xD03030, 0x30A030, 0x3060D0, 0xE0B020, 0x9030A0, 0xFFFFFF };

static void dot(int x, int y, unsigned c) {
    if (x >= 0 && x < 317 && y >= 28 && y < 237) z_fill(x, y, 3, 3, c);
}

ENTRY {
    z_window("Paint", 320, 240);
    z_fill(0, 0, 320, 240, 0xFFFFFF);
    z_fill(0, 0, 320, 28, 0xD8D8D8);
    for (int i = 0; i < 7; i++) {
        z_fill(3 + i * 30, 3, 24, 22, 0x505050);
        z_fill(4 + i * 30, 4, 22, 20, colors[i]);
    }
    z_button(266, 3, 50, 22, "CLR");
    unsigned color = colors[0];
    int lx = -1, ly = -1;
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        int x = m.arg[0], y = m.arg[1];
        if (m.type == ZP_CLICK) {
            lx = x; ly = y;
            if (y >= 28) dot(x, y, color);
            else if (x >= 266) z_fill(0, 28, 320, 212, 0xFFFFFF);
            else if (x < 210) color = colors[x / 30];
        } else if (m.type == ZP_RCLICK) {          /* ластик */
            lx = x; ly = y;
            dot(x, y, 0xFFFFFF);
        } else if (m.type == ZP_DRAG && lx >= 0) {
            unsigned c = m.arg[2] & 2 ? 0xFFFFFF : color;
            int dx = x - lx, dy = y - ly;
            int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            int n = (ax > ay ? ax : ay) / 3 + 1;
            for (int i = 1; i <= n; i++) dot(lx + dx * i / n, ly + dy * i / n, c);
            lx = x; ly = y;
        }
    }
}
