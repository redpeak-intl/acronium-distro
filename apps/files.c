/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Проводник: каталоги открываются щелчком, файлы — в редакторе. */
#include "libc.h"

#define W 400
#define H 320
#define ROWS 14
static char cwd[AC_PATH_MAX] = "/home", name[40], status[48];
static struct ac_dirent list[ROWS];
static int count, page, selected = -1;
static int mode;                    /* 0, 'f' — новый файл, 'd' — новый каталог */
static int confirm;

static void draw(void) {
    z_fill(0, 0, W, H, 0xFFFFFF);
    z_fill(0, 0, W, 52, 0xD8D8D8);
    static const char *const b[] = { "Up", "New file", "New dir", "Delete", "More" };
    for (int i = 0; i < 5; i++) z_button(4 + i * 79, 4, 75, 22, i == 3 && confirm ? "Sure?" : b[i]);
    char line[64] = "";
    if (mode) {
        sadd(line, mode == 'f' ? "New file: " : "New dir: ", 49);
        sadd(line, name, 49);
        sadd(line, "_", 49);
    } else scopy(line, cwd, 49);
    z_text(6, 32, line, 0x000000, 0xD8D8D8);
    for (int i = 0; i < count; i++) {
        unsigned bg = i == selected ? 0xB8D0F0 : 0xFFFFFF;
        z_fill(0, 56 + i * 17, W, 17, bg);
        scopy(line, list[i].name, 36);
        if (list[i].is_dir) sadd(line, "/", 40);
        z_text(8, 56 + i * 17, line, list[i].is_dir ? 0x1040A0 : 0x000000, bg);
        if (!list[i].is_dir) {
            line[0] = 0;
            snum(line, list[i].size, 12);
            z_text(W - 8 - slen(line) * 8, 56 + i * 17, line, 0x606060, bg);
        }
    }
    z_text(6, H - 18, status, 0xA02020, 0xFFFFFF);
}

static void load(void) {
    long r = 0;
    selected = -1;
    confirm = 0;
    for (count = 0; count < ROWS; count++)
        if ((r = fs_readdir(cwd, page * ROWS + count, &list[count])) != 1) break;
    if (!count && page) { page = 0; load(); return; }
    scopy(status, r < 0 ? fs_error(r) : "", sizeof(status));
}

static void create(void) {
    char path[AC_PATH_MAX];
    int kind = mode;
    mode = 0;
    if (!name[0]) return;
    path_join(path, cwd, name);
    struct ac_dirent d;
    long r;
    if (kind == 'd') r = fs_mkdir(path);
    else {                                      /* не затирать существующий файл */
        r = fs_read(path, &d, 0);
        r = r == AC_ENOENT ? fs_write(path, "", 0) : AC_EEXIST;
    }
    load();
    if (r < 0) scopy(status, fs_error(r), sizeof(status));
}

static void click(int x, int y) {
    char path[AC_PATH_MAX];
    int button = y < 28 ? x / 79 : -1;
    if (button != 3) confirm = 0;
    if (button == 0) { path_join(path, cwd, ".."); scopy(cwd, path, sizeof(cwd)); page = 0; load(); }
    else if (button == 1 || button == 2) { mode = button == 1 ? 'f' : 'd'; name[0] = 0; }
    else if (button == 3 && selected >= 0) {
        if (!confirm) confirm = 1;
        else {
            path_join(path, cwd, list[selected].name);
            long r = fs_unlink(path);
            load();
            if (r < 0) scopy(status, fs_error(r), sizeof(status));
        }
    } else if (button == 4) { page++; load(); }
    else if (y >= 56 && (y - 56) / 17 < count) {
        int i = (y - 56) / 17;
        path_join(path, cwd, list[i].name);
        if (list[i].is_dir) {
            if (i == selected) { scopy(cwd, path, sizeof(cwd)); page = 0; load(); }
            else selected = i;
        } else if (i == selected) ac_spawn("edit", path);
        else selected = i;
    }
}

ENTRY {
    z_window("Files", W, H);
    load();
    draw();
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type == ZP_CLICK) click(m.arg[0], m.arg[1]);
        else if (m.type == ZP_RCLICK) click(0, 0);          /* вверх */
        else if (m.type == ZP_SCROLL) {
            if (m.arg[0] > 0 && count == ROWS) page++;
            else if (m.arg[0] < 0 && page) page--;
            else continue;
            load();
        } else if (m.type == ZP_KEY && mode) {
            int c = m.arg[0], n = slen(name);
            if (c == '\n') create();
            else if (c == '\b') { if (n) name[n - 1] = 0; }
            else if (c > 32 && c < 127 && c != '/' && n < 30) { name[n] = c; name[n + 1] = 0; }
        } else continue;
        draw();
    }
}
