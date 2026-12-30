/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Змейка — по мотивам SNAKE из KolibriOS. Стрелки, пробел — пауза, R — заново. */
#include "zclient.h"

#define W 24
#define H 18
#define SZ 14

static int body[W * H], len, dir, turn, food, dead, pause_;
static unsigned long seed;
static int rnd(int n) { seed = seed * 1103515245 + 12345; return (seed >> 16) % n; }

static void cell(int c, unsigned color) {
    z_fill(8 + c % W * SZ, 30 + c / W * SZ, SZ - 1, SZ - 1, color);
}

static int on_snake(int c, int n) {
    for (int i = 0; i < n; i++) if (body[i] == c) return 1;
    return 0;
}

static void new_food(void) {
    do food = rnd(W * H); while (on_snake(food, len));
    cell(food, 0xE04040);
}

static void status(void) {
    char s[] = "Score: 000";
    int v = len - 3;
    s[7] += v / 100; s[8] += v / 10 % 10; s[9] += v % 10;
    z_fill(8, 6, W * SZ, 18, 0xD8D8D8);
    z_text(8, 8, s, 0x000000, 0xD8D8D8);
    if (dead) z_text(120, 8, "Game over, R", 0xB00000, 0xD8D8D8);
    else if (pause_) z_text(120, 8, "Press an arrow", 0x000080, 0xD8D8D8);
}

static void restart(void) {
    z_fill(8, 30, W * SZ, H * SZ, 0x202830);
    len = 3; dir = turn = AC_KEY_RIGHT; dead = 0;
    pause_ = 1;                      /* ждём первую стрелку */
    for (int i = 0; i < len; i++) { body[i] = H / 2 * W + 6 - i; cell(body[i], 0x60D060); }
    new_food();
    status();
}

static void step(void) {
    dir = turn;
    int x = body[0] % W + (dir == AC_KEY_RIGHT) - (dir == AC_KEY_LEFT);
    int y = body[0] / W + (dir == AC_KEY_DOWN) - (dir == AC_KEY_UP);
    int c = y * W + x, grow = c == food;
    if (x < 0 || y < 0 || x >= W || y >= H || on_snake(c, grow ? len : len - 1)) {
        dead = 1;
        status();
        return;
    }
    if (!grow) cell(body[len - 1], 0x202830);
    else len++;
    for (int i = len - 1; i; i--) body[i] = body[i - 1];
    body[0] = c;
    cell(c, 0x60D060);
    if (grow) { if (len < W * H) new_food(); else dead = 1; status(); }
}

ENTRY {
    seed = ac_time_ms();
    z_window("Snake", W * SZ + 16, H * SZ + 38);
    restart();
    long next = ac_time_ms();
    for (;;) {
        struct ac_msg m;
        while (z_poll(&m)) {
            if (m.type == ZP_CLOSE) ac_exit();
            if (m.type != ZP_KEY) continue;
            int k = m.arg[0];
            if (k == 'r' || k == 'R') restart();
            if (k == ' ') { pause_ = !pause_; status(); }
            if ((k == AC_KEY_UP && dir != AC_KEY_DOWN) || (k == AC_KEY_DOWN && dir != AC_KEY_UP) ||
                (k == AC_KEY_LEFT && dir != AC_KEY_RIGHT) || (k == AC_KEY_RIGHT && dir != AC_KEY_LEFT))
                { turn = k; if (pause_) { pause_ = 0; status(); } }
        }
        if (!dead && !pause_ && ac_time_ms() >= next) {
            step();
            next = ac_time_ms() + 130;
        }
        ac_sleep(10);
    }
}
