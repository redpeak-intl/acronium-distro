/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Текстовый редактор: стрелки, щелчок мышью, кнопка Save. */
#include "libc.h"

#define COLS 76
#define ROWS 21
#define MAX  32768
static char buf[MAX], path[AC_PATH_MAX], status[40];
static int len, cur, top, changed, readonly;

static int line_start(int p) { while (p > 0 && buf[p - 1] != '\n') p--; return p; }
/* Начало следующей экранной строки (перенос по COLS). */
static int next_row(int p) {
    for (int i = 0; i < COLS && p < len; i++)
        if (buf[p++] == '\n') return p;
    if (p < len && buf[p] == '\n') p++;
    return p;
}
static int row_of(int pos) {
    int p = line_start(pos);
    while (p + COLS < pos) p += COLS;
    return p;
}

static void header(void) {
    z_fill(0, 0, 624, 26, 0xD8D8D8);
    z_button(4, 2, 60, 22, "Save");
    char t[64] = "";
    scopy(t, path, 40);
    if (changed) sadd(t, " *", 44);
    sadd(t, "  ", 48);
    sadd(t, status, 64);
    z_text(74, 5, t, 0x000000, 0xD8D8D8);
}

static void draw(void) {
    int c = row_of(cur);
    if (c < top) top = c;
    for (;;) {                              /* прокрутить до курсора */
        int p = top, i = 0;
        while (i < ROWS && p != c && p < len) p = next_row(p), i++;
        if (i < ROWS) break;
        top = next_row(top);
    }
    header();
    int p = top, done = 0;
    for (int r = 0; r < ROWS; r++) {
        char line[COLS + 1];
        int n = 0, end = done ? p : next_row(p);
        for (int k = p; k < end && n < COLS && buf[k] != '\n'; k++)
            line[n++] = (unsigned char)buf[k] < 32 ? ' ' : buf[k];
        while (n < COLS) line[n++] = ' ';
        line[COLS] = 0;
        z_text(8, 30 + r * 16, line, 0x000000, 0xFFFFFF);
        if (!done && cur >= p && (cur < end || (end == len && !(len && buf[len - 1] == '\n' && cur == len))))
            if (cur - p <= COLS) z_fill(8 + (cur - p) * 8, 30 + r * 16 + 14, 8, 2, 0x2F6FD0);
        if (end == len) done = 1;
        p = end;
    }
}

static void insert(char c) {
    if (len >= MAX) return;
    for (int i = len; i > cur; i--) buf[i] = buf[i - 1];
    buf[cur++] = c;
    len++;
    changed = 1;
}

static void key(int c) {
    if (c == AC_KEY_LEFT)  { if (cur) cur--; }
    else if (c == AC_KEY_RIGHT) { if (cur < len) cur++; }
    else if (c == AC_KEY_UP || c == AC_KEY_DOWN) {
        int s = row_of(cur), col = cur - s;
        int to = c == AC_KEY_UP ? (s ? row_of(s - 1) : s) : next_row(s);
        cur = to;
        while (col-- && cur < len && buf[cur] != '\n') cur++;
    } else if (readonly) return;
    else if (c == '\b') {
        if (!cur) return;
        for (int i = --cur; i < len - 1; i++) buf[i] = buf[i + 1];
        len--;
        changed = 1;
    } else if (c == '\t') { for (int i = 0; i < 4; i++) insert(' '); }
    else if (c == '\n' || (unsigned char)c >= 32) insert(c);
    status[0] = 0;
}

ENTRY {
    get_arg(path);
    if (!path[0]) scopy(path, "/home/untitled.txt", sizeof(path));
    long r = fs_read(path, buf, MAX);
    if (r >= 0) len = r;
    else if (r == AC_ENOENT) scopy(status, "new file", sizeof(status));
    else {                       /* не прочитали — не даём затереть */
        readonly = 1;
        scopy(status, fs_error(r), sizeof(status));
    }
    z_window("Editor", 624, 372);
    z_fill(0, 26, 624, 346, 0xFFFFFF);
    draw();
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type == ZP_KEY) key(m.arg[0]);
        else if (m.type == ZP_SCROLL)
            for (int i = 0; i < 3; i++) key(m.arg[0] > 0 ? AC_KEY_DOWN : AC_KEY_UP);
        else if (m.type == ZP_CLICK && m.arg[1] < 26 && m.arg[0] < 68) {
            if (!readonly) {
                r = fs_write(path, buf, len);
                if (!r) changed = 0;
                scopy(status, r ? fs_error(r) : "saved", sizeof(status));
            }
        } else if (m.type == ZP_CLICK && m.arg[1] >= 30) {
            int p = top;
            for (int i = 0; i < (m.arg[1] - 30) / 16 && next_row(p) < len; i++) p = next_row(p);
            int col = (m.arg[0] - 8) / 8;
            for (cur = p; col-- > 0 && cur < len && buf[cur] != '\n';) cur++;
        } else continue;
        draw();
    }
}
