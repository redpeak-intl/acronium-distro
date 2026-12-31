/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Настройки дисплея: разрешение, масштаб, цвет рабочего стола. */
#include "zclient.h"

static const int modes[][2] = { { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 800 },
                                { 1440, 900 }, { 1600, 900 }, { 1680, 1050 }, { 1920, 1080 } };
static const unsigned colors[] = { 0x3B6E8F /* обои */, 0x205040, 0x502040, 0x303030, 0x606870, 0x000000 };

static void ask(int op, int a, int b) {
    struct ac_msg m = { .type = ZP_DISPLAY, .arg = { op, a, b } };
    z_send(&m);
}

static void number(char *s, int *n, int v) {
    char d[8];
    int k = 0;
    do { d[k++] = '0' + v % 10; v /= 10; } while (v);
    while (k) s[(*n)++] = d[--k];
}

static void label(char *s, int w, int h) {
    int n = 0;
    number(s, &n, w);
    s[n++] = 'x';
    number(s, &n, h);
    s[n] = 0;
}

static int anim;

static void draw(const int *st) {
    char s[24];
    z_fill(0, 0, 300, 300, 0xD8D8D8);
    label(s, st[0], st[1]);
    z_text(12, 8, "Resolution:", 0x000000, 0xD8D8D8);
    z_text(108, 8, s, 0x000080, 0xD8D8D8);
    if (st[4])
        for (int i = 0; i < 8; i++) {
            label(s, modes[i][0], modes[i][1]);
            z_button(12 + i % 2 * 140, 30 + i / 2 * 30, 136, 26, s);
        }
    else {
        z_text(12, 40, "Set by the boot loader", 0x404040, 0xD8D8D8);
        z_text(12, 58, "from the monitor (EDID).", 0x404040, 0xD8D8D8);
    }
    z_text(12, 162, "Scale:", 0x000000, 0xD8D8D8);
    z_button(80, 156, 68, 26, st[2] == 1 ? "[100%]" : "100%");
    z_button(152, 156, 68, 26, st[2] == 2 ? "[200%]" : "200%");
    z_text(12, 198, "Wallpaper/colour:", 0x000000, 0xD8D8D8);
    for (int i = 0; i < 6; i++) {
        z_fill(12 + i * 46, 220, 40, 30, i == st[3] ? 0xFFD000 : 0x808080);
        z_fill(15 + i * 46, 223, 34, 24, colors[i]);
    }
    z_text(12, 266, "Animations:", 0x000000, 0xD8D8D8);
    z_button(120, 260, 68, 26, anim ? "On" : "Off");
}

ENTRY {
    int st[5] = { 0, 0, 1, 0, 0 };
    z_window("Settings", 300, 298);
    ask(ZPD_QUERY, 0, 0);
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type == ZP_DISPLAY_STATE) {
            for (int i = 0; i < 5; i++) st[i] = m.arg[i];
            anim = m.text[0];
            draw(st);
        } else if (m.type == ZP_CLICK) {
            int x = m.arg[0], y = m.arg[1];
            if (st[4] && y >= 30 && y < 150 && x >= 12 && x < 288) {
                int i = (y - 30) / 30 * 2 + (x >= 150);
                ask(ZPD_MODE, modes[i][0], modes[i][1]);
            } else if (y >= 156 && y < 182 && x >= 80 && x < 220) {
                ask(ZPD_SCALE, x < 150 ? 1 : 2, 0);
            } else if (y >= 260 && y < 286 && x >= 120 && x < 188) {
                ask(ZPD_ANIM, !anim, 0);
            } else if (y >= 220 && y < 250 && x >= 12 && x < 288) {
                ask(ZPD_COLOR, (x - 12) / 46, 0);
            }
        }
    }
}
