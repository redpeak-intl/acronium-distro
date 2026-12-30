/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Сапёр — по мотивам MINE из KolibriOS. ЛКМ открыть, ПКМ флажок, R заново. */
#include "zclient.h"

#define W 16
#define H 12
#define N (W * H)
#define MINES 30
#define SZ 22

static char mine[N], open[N], flag[N];
static int state, opened, placed;   /* state: 0 игра, 1 победа, 2 взрыв */
static unsigned long seed;
static int rnd(int n) { seed = seed * 1103515245 + 12345; return (seed >> 16) % n; }

static int near(int a, int b) {
    int dx = a % W - b % W, dy = a / W - b / W;
    return dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
}

static int around(int c) {
    int n = 0;
    for (int i = 0; i < N; i++) n += mine[i] && near(i, c);
    return n;
}

static void cell(int i) {
    static const unsigned col[] = { 0, 0x0000C0, 0x007000, 0xC00000, 0x000070, 0x700000,
                                    0x007070, 0x000000, 0x505050 };
    int x = 8 + i % W * SZ, y = 30 + i / W * SZ;
    unsigned bg = open[i] ? (mine[i] ? 0xE04040 : 0xE8E8E8) : 0x9AA6B4;
    z_fill(x, y, SZ - 2, SZ - 2, bg);
    char s[2] = { 0, 0 };
    unsigned fg = 0x000000;
    if (open[i] && mine[i]) s[0] = '*';
    else if (open[i]) { int n = around(i); if (n) { s[0] = '0' + n; fg = col[n]; } }
    else if (flag[i]) { s[0] = 'F'; fg = 0xC00000; }
    if (s[0]) z_text(x + 6, y + 2, s, fg, bg);
}

static void status(void) {
    z_fill(8, 6, W * SZ, 18, 0xD8D8D8);
    z_text(8, 8, state == 1 ? "You win!  R - again" : state == 2 ? "Boom!  R - again"
                 : "30 mines. Right click - flag", 0x000000, 0xD8D8D8);
}

static void reveal(int first) {
    static int stack[N];
    int n = 0;
    if (!placed) {                   /* первый ход всегда безопасен */
        for (int k = 0; k < MINES;) {
            int i = rnd(N);
            if (!mine[i] && !near(i, first)) { mine[i] = 1; k++; }
        }
        placed = 1;
    }
    stack[n++] = first;
    open[first] = 1;
    while (n) {
        int c = stack[--n];
        cell(c);
        if (mine[c]) { state = 2; continue; }
        opened++;
        if (around(c)) continue;
        for (int i = 0; i < N; i++)
            if (!open[i] && !flag[i] && near(i, c)) { open[i] = 1; stack[n++] = i; }
    }
    if (state == 2)
        for (int i = 0; i < N; i++) if (mine[i] && !open[i]) { open[i] = 1; cell(i); }
    if (!state && opened == N - MINES) state = 1;
    status();
}

static void restart(void) {
    state = opened = placed = 0;
    for (int i = 0; i < N; i++) { mine[i] = open[i] = flag[i] = 0; cell(i); }
    status();
}

ENTRY {
    seed = ac_time_ms();
    z_window("Minesweeper", W * SZ + 14, H * SZ + 36);
    restart();
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type == ZP_KEY && (m.arg[0] == 'r' || m.arg[0] == 'R')) restart();
        if ((m.type != ZP_CLICK && m.type != ZP_RCLICK) || state) continue;
        int x = m.arg[0] - 8, y = m.arg[1] - 30;
        if (x < 0 || y < 0 || x / SZ >= W || y / SZ >= H) continue;
        int i = y / SZ * W + x / SZ;
        if (open[i]) continue;
        if (m.type == ZP_RCLICK) { flag[i] = !flag[i]; cell(i); }
        else if (!flag[i]) reveal(i);
    }
}
