/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Калькулятор целых чисел: мышь или клавиатура. */
#include "zclient.h"

static const char keys[] = "789/456*123-C0=+";
static long acc, cur;
static char op;
static int typed, error;

static void show(void) {
    char s[24], out[24];
    long v = typed || !op ? cur : acc;
    unsigned long u = v < 0 ? -(unsigned long)v : (unsigned long)v;
    int n = 0, k = 0;
    do { s[n++] = '0' + u % 10; u /= 10; } while (u);
    if (v < 0) s[n++] = '-';
    while (k < 22 - n) out[k++] = ' ';
    while (n) out[k++] = s[--n];
    out[k] = 0;
    z_fill(8, 8, 184, 28, 0xFFFFFF);
    z_text(12, 14, error ? "Error" : out, 0x000000, 0xFFFFFF);
}

static void press(int c) {
    if (c == '\n') c = '=';
    if (c == 'c') c = 'C';
    if (c == 'C') { acc = cur = 0; op = 0; typed = error = 0; }
    else if (error) return;
    else if (c >= '0' && c <= '9') {
        if (!typed) cur = 0;
        if (cur < 100000000000L) cur = cur * 10 + (c - '0');
        typed = 1;
    } else if (c == '+' || c == '-' || c == '*' || c == '/' || c == '=') {
        if (op && typed) {
            if (op == '+') error = __builtin_add_overflow(acc, cur, &cur);
            if (op == '-') error = __builtin_sub_overflow(acc, cur, &cur);
            if (op == '*') error = __builtin_mul_overflow(acc, cur, &cur);
            if (op == '/') {
                if (!cur) error = 1;
                else cur = acc / cur;
            }
        } else if (op) cur = acc;
        acc = cur;
        op = c == '=' ? 0 : c;
        typed = 0;
    } else return;
    show();
}

ENTRY {
    z_window("Calculator", 200, 200);
    for (int i = 0; i < 16; i++) {
        char label[2] = { keys[i], 0 };
        z_button(8 + i % 4 * 47, 44 + i / 4 * 38, 43, 34, label);
    }
    show();
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type == ZP_KEY) press(m.arg[0]);
        if (m.type == ZP_CLICK) {
            int x = m.arg[0] - 8, y = m.arg[1] - 44;
            if (x >= 0 && y >= 0 && x < 188 && y < 152) press(keys[y / 38 * 4 + x / 47]);
        }
    }
}
