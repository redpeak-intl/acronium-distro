/* SPDX-License-Identifier: GPL-2.0-or-later */
/* 2048 — по мотивам игры из KolibriOS (programs/games/2048). Стрелки, R — заново. */
#include "zclient.h"

static int b[4][4], score, over;
static unsigned long seed;
static int rnd(int n) { seed = seed * 1103515245 + 12345; return (seed >> 16) % n; }

static void num(char *s, int v) {
    char d[12];
    int k = 0, n = 0;
    do { d[k++] = '0' + v % 10; v /= 10; } while (v);
    while (k) s[n++] = d[--k];
    s[n] = 0;
}

static void spawn(void) {
    int free[16], n = 0;
    for (int i = 0; i < 16; i++) if (!b[i / 4][i % 4]) free[n++] = i;
    if (!n) return;
    int i = free[rnd(n)];
    b[i / 4][i % 4] = rnd(10) ? 2 : 4;
}

/* Клетка k-я от стенки в линии i для направления d (0 влево, 1 вправо, 2 вверх, 3 вниз). */
static int *cell(int d, int i, int k) {
    int j = (d & 1) ? 3 - k : k;
    return d < 2 ? &b[i][j] : &b[j][i];
}

static int move(int d) {
    int moved = 0;
    for (int i = 0; i < 4; i++) {
        int out[4] = { 0 }, n = 0, merged = 0;
        for (int k = 0; k < 4; k++) {
            int v = *cell(d, i, k);
            if (!v) continue;
            if (n && out[n - 1] == v && !merged) { out[n - 1] *= 2; score += out[n - 1]; merged = 1; }
            else { out[n++] = v; merged = 0; }
        }
        for (int k = 0; k < 4; k++) {
            if (*cell(d, i, k) != out[k]) moved = 1;
            *cell(d, i, k) = out[k];
        }
    }
    return moved;
}

static int stuck(void) {
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++)
            if (!b[y][x] || (x < 3 && b[y][x] == b[y][x + 1]) || (y < 3 && b[y][x] == b[y + 1][x]))
                return 0;
    return 1;
}

static void draw(void) {
    static const unsigned col[] = { 0xCDC1B4, 0xEEE4DA, 0xEDE0C8, 0xF2B179, 0xF59563, 0xF67C5F,
                                    0xF65E3B, 0xEDCF72, 0xEDCC61, 0xEDC850, 0xEDC53F, 0xEDC22E };
    char s[24];
    for (int i = 0; i < 16; i++) {
        int v = b[i / 4][i % 4], p = 0, x = 8 + i % 4 * 62, y = 34 + i / 4 * 62;
        while (v >> (p + 1)) p++;
        unsigned c = col[p > 11 ? 11 : p];
        z_fill(x, y, 58, 58, c);
        if (v) {
            num(s, v);
            int n = 0;
            while (s[n]) n++;
            z_text(x + 29 - n * 4, y + 21, s, 0x000000, c);
        }
    }
    z_fill(8, 8, 244, 20, 0xD8D8D8);
    num(s, score);
    z_text(8, 10, "Score:", 0x000000, 0xD8D8D8);
    z_text(64, 10, s, 0x000000, 0xD8D8D8);
    if (over) z_text(150, 10, "Game over, R", 0xB00000, 0xD8D8D8);
}

static void restart(void) {
    for (int i = 0; i < 16; i++) b[i / 4][i % 4] = 0;
    score = over = 0;
    spawn(); spawn();
    draw();
}

ENTRY {
    seed = ac_time_ms();
    z_window("2048", 260, 284);
    restart();
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type != ZP_KEY) continue;
        int k = m.arg[0], d = k == AC_KEY_LEFT ? 0 : k == AC_KEY_RIGHT ? 1
                            : k == AC_KEY_UP ? 2 : k == AC_KEY_DOWN ? 3 : -1;
        if (k == 'r' || k == 'R') restart();
        else if (d >= 0 && !over && move(d)) {
            spawn();
            over = stuck();
            draw();
        }
    }
}
