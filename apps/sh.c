/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Терминал с оболочкой в userspace. */
#include "libc.h"

#define COLS 76
#define ROWS 22
#define MAX  65536
static char screen[ROWS][COLS + 1], cwd[AC_PATH_MAX] = "/home", input[120];
static char data[MAX];
static int row, col, dirty_from;

static void newline(void) {
    col = 0;
    if (row < ROWS - 1) row++;
    else {
        for (int i = 0; i < ROWS - 1; i++) scopy(screen[i], screen[i + 1], COLS + 1);
        dirty_from = 0;
    }
    screen[row][0] = 0;
}
static void put(char c) {
    if (c == '\n') { newline(); return; }
    if (col == COLS) newline();
    screen[row][col++] = (unsigned char)c < 32 ? ' ' : c;
    screen[row][col] = 0;
}
static void print(const char *s) { while (*s) put(*s++); }

static void draw(void) {
    for (int i = dirty_from; i < ROWS; i++) {
        char line[COLS + 1];
        int n = 0;
        for (; screen[i][n]; n++) line[n] = screen[i][n];
        if (i == row && n < COLS) line[n++] = '_';
        while (n < COLS) line[n++] = ' ';
        line[COLS] = 0;
        z_text(8, 8 + i * 16, line, 0xE0E0E0, 0x101418);
    }
    dirty_from = row;
}

static void prompt(void) { if (col) newline(); print(cwd); print(" $ "); }

static void fail(const char *what, long e) {
    print(what); print(": "); print(fs_error(e)); put('\n');
}

/* Копирование с отказом от перезаписи. */
static long copy(const char *from, const char *to) {
    long n = fs_read(from, data, MAX);
    if (n < 0) return n;
    char probe;
    if (fs_read(to, &probe, 0) != AC_ENOENT) return AC_EEXIST;
    return fs_write(to, data, n);
}

static void run(char *line) {
    char *argv[3] = { "", "", "" };
    char *p = line;
    for (int i = 0; i < 3; i++) {
        while (*p == ' ') p++;
        char end = ' ';
        if (*p == '"') { end = '"'; p++; }   /* имена с пробелами — в кавычках */
        argv[i] = p;
        if (i == 2 && end == ' ') break;     /* остаток строки — одним куском */
        while (*p && *p != end) p++;
        if (*p) *p++ = 0;
    }
    const char *cmd = argv[0];
    char a[AC_PATH_MAX], b[AC_PATH_MAX];
    path_join(a, cwd, argv[1]);
    path_join(b, cwd, argv[2]);
    long r = 0;
    if (!*cmd) return;
    if (seq(cmd, "poweroff")) {
        __asm__ volatile("int $0x80" : : "a"((long)SYS_POWEROFF) : "memory");
        print("poweroff failed\n");
        return;
    }
    if (seq(cmd, "help"))
        print("ls [dir]  cd dir  pwd  cat file  mkdir dir  rm path  cp a b  mv a b\n"
              "write file text  echo text  edit file  run program  clear  poweroff  exit\n");
    else if (seq(cmd, "pwd")) { print(cwd); put('\n'); }
    else if (seq(cmd, "clear")) { for (int i = 0; i < ROWS; i++) screen[i][0] = 0; row = col = dirty_from = 0; }
    else if (seq(cmd, "exit")) ac_exit();
    else if (seq(cmd, "echo")) {
        print(argv[1]);
        if (*argv[2]) { put(' '); print(argv[2]); }
        put('\n');
    } else if (seq(cmd, "ls")) {
        struct ac_dirent d;
        if (!*argv[1]) scopy(a, cwd, sizeof(a));
        for (int i = 0; (r = fs_readdir(a, i, &d)) == 1; i++) {
            print(d.name);
            if (d.is_dir) put('/');
            else if (d.size == 0xFFFFFFFFu) print("  4G+");
            else { char s[16] = "  "; snum(s, d.size, sizeof(s)); print(s); }
            put('\n');
        }
    } else if (seq(cmd, "run") && *argv[1]) {
        if (ac_spawn(argv[1], *argv[2] ? b : "")) print("run: cannot start\n");
    } else if (!*argv[1]) print("unknown command or missing argument, try help\n");
    else if (seq(cmd, "cd")) {
        struct ac_dirent d;
        r = fs_readdir(a, 0, &d);
        if (r >= 0) scopy(cwd, a, sizeof(cwd));
    } else if (seq(cmd, "cat")) {
        r = fs_read(a, data, MAX);
        for (long i = 0; i < r; i++) if (data[i] != '\r') put(data[i]);
    } else if (seq(cmd, "mkdir")) r = fs_mkdir(a);
    else if (seq(cmd, "rm")) r = fs_unlink(a);
    else if (seq(cmd, "edit")) { if (ac_spawn("edit", a)) print("edit: cannot start\n"); }
    else if (seq(cmd, "write")) {
        data[0] = 0;
        sadd(data, argv[2], MAX);
        sadd(data, "\n", MAX);
        r = fs_write(a, data, slen(data));
    } else if (seq(cmd, "cp") && *argv[2]) r = copy(a, b);
    else if (seq(cmd, "mv") && *argv[2]) { r = copy(a, b); if (!r) r = fs_unlink(a); }
    else print("unknown command, try help\n");
    if (r < 0) fail(cmd, r);
}

ENTRY {
    z_window("Terminal", 624, 368);
    z_fill(0, 0, 624, 368, 0x101418);
    print("LibreAcronium shell. Type help.\n");
    prompt();
    draw();
    int n = 0;
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type != ZP_KEY) continue;
        int c = m.arg[0];
        if (c == '\n') {
            z_fill(8 + col * 8, 8 + row * 16, 8, 16, 0x101418);
            input[n] = 0;
            newline();
            run(input);
            prompt();
            n = 0;
        } else if (c == '\b') {
            if (!n || !col) continue;
            n--;
            screen[row][--col] = 0;
        } else if ((unsigned char)c >= 32 && n < (int)sizeof(input) - 1) {
            input[n++] = c;
            put(c);
        } else continue;
        draw();
    }
}
