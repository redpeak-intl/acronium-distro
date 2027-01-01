/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Проводник: дерево каталогов, список со значками, «чем открыть». */
#include "libc.h"

#define W 620
#define H 440
#define TREE_W 180
#define TOP 58
#define ROW 24
#define ROWS 15
#define NODES 96
#define VIS 14                  /* узлов дерева на экране */
#define OPEN_MAX 12

static char cwd[AC_PATH_MAX] = "/home", name[40], status[48], ask[AC_PATH_MAX];
static struct ac_dirent list[ROWS];
static int count, page, selected = -1, mode, confirm;
static struct { char path[96]; int depth; } node[NODES];
static int nodes, top;
static char opened[OPEN_MAX][96] = { "/" };

static int is_open(const char *p) {
    for (int i = 0; i < OPEN_MAX; i++) if (opened[i][0] && seq(opened[i], p)) return i + 1;
    return 0;
}
static void toggle(const char *p) {
    int i = is_open(p);
    if (i) { opened[i - 1][0] = 0; return; }
    for (i = 0; i < OPEN_MAX; i++)
        if (!opened[i][0]) { scopy(opened[i], p, sizeof(opened[i])); return; }
}
static void tree(const char *p, int depth) {
    if (nodes == NODES) return;
    scopy(node[nodes].path, p, sizeof(node[0].path));
    node[nodes++].depth = depth;
    if (depth > 4 || !is_open(p)) return;
    struct ac_dirent d;
    for (int i = 0; nodes < NODES && fs_readdir(p, i, &d) == 1; i++) {
        if (!d.is_dir || d.name[0] == '.') continue;
        char child[AC_PATH_MAX];
        path_join(child, p, d.name);
        tree(child, depth + 1);
    }
}
static int ends(const char *s, const char *suffix) {
    int n = slen(s), k = slen(suffix);
    return n >= k && seq(s + n - k, suffix);
}
static int is_text(const char *n) {
    return ends(n, ".txt") || ends(n, ".md") || ends(n, ".c") || ends(n, ".h") || ends(n, ".cfg");
}
static int is_program(const char *n) { return ends(n, ".elf") || ends(n, ".kex"); }

static void draw(void) {
    char line[64] = "";
    z_fill(0, 0, W, H, 0xFCFCFC);
    z_fill(0, 0, W, TOP - 2, 0xEFF0F1);
    static const char *const b[] = { "Up", "Refresh", "New file", "New dir", "Delete" };
    for (int i = 0; i < 5; i++) z_button(4 + i * 84, 4, 80, 24, i == 4 && confirm ? "Sure?" : b[i]);
    if (mode) {
        sadd(line, mode == 'f' ? "New file: " : "New dir: ", 60);
        sadd(line, name, 60);
        sadd(line, "_", 60);
    } else scopy(line, cwd, 60);
    z_text(8, 36, line, 0x232629, 0xEFF0F1);
    z_fill(0, TOP - 2, TREE_W, H - TOP + 2, 0xEFF0F1);
    for (int i = top; i < nodes && i < top + VIS; i++) {
        unsigned bg = seq(node[i].path, cwd) ? 0xCFE9F7 : 0xEFF0F1;
        int x = 4 + node[i].depth * 12, y = TOP + (i - top) * ROW;
        const char *base = node[i].path;
        for (const char *p = base; *p; p++) if (*p == '/' && p[1]) base = p + 1;
        z_fill(0, y, TREE_W, ROW, bg);
        z_text(x, y + 4, is_open(node[i].path) ? "-" : "+", 0x4D5257, bg);
        z_icon(x + 12, y, "Folder");
        scopy(line, base, (TREE_W - x - 40) / 8 + 1);
        z_text(x + 40, y + 4, line, 0x232629, bg);
    }
    if (nodes > VIS) {
        z_button(8, H - 36, 78, 28, "Scroll up");
        z_button(94, H - 36, 78, 28, "Down");
    }
    for (int i = 0; i < count; i++) {
        unsigned bg = i == selected ? 0xCFE9F7 : 0xFCFCFC;
        int y = TOP + i * ROW;
        z_fill(TREE_W, y, W - TREE_W, ROW, bg);
        z_icon(TREE_W + 6, y, list[i].is_dir ? "Folder" : is_text(list[i].name) ? "Text"
               : is_program(list[i].name) ? "Program" : "Unknown");
        scopy(line, list[i].name, 40);
        z_text(TREE_W + 38, y + 4, line, 0x232629, bg);
        if (!list[i].is_dir) {
            line[0] = 0;
            snum(line, list[i].size, 12);
            z_text(W - 8 - slen(line) * 8, y + 4, line, 0x606060, bg);
        }
    }
    z_text(TREE_W + 6, H - 18, status, 0xA02020, 0xFCFCFC);
    if (ask[0]) {
        z_fill(150, 150, 320, 110, 0x3DAEE9);
        z_fill(152, 152, 316, 106, 0xEFF0F1);
        z_text(166, 166, "Unknown file type. Open with:", 0x232629, 0xEFF0F1);
        z_button(166, 210, 90, 28, "Editor");
        if (is_program(ask)) z_button(266, 210, 90, 28, "Run");
        z_button(366, 210, 90, 28, "Cancel");
    }
}

static void load(void) {
    long r = 0;
    selected = -1;
    confirm = 0;
    for (count = 0; count < ROWS; count++)
        if ((r = fs_readdir(cwd, page * ROWS + count, &list[count])) != 1) break;
    if (!count && page) { page = 0; load(); return; }
    scopy(status, r < 0 ? fs_error(r) : "", sizeof(status));
    nodes = 0;
    tree("/", 0);
    if (top >= nodes) top = 0;
}
static void go(const char *p) {
    char t[AC_PATH_MAX];
    scopy(t, p, sizeof(t));
    scopy(cwd, t, sizeof(cwd));
    page = 0;
    load();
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
static void run(void) {                         /* программы запускаются по имени из /bin */
    char prog[40];
    const char *base = ask;
    for (const char *p = ask; *p; p++) if (*p == '/') base = p + 1;
    scopy(prog, base, sizeof(prog));
    if (slen(prog) > 4) prog[slen(prog) - 4] = 0;
    char dir[AC_PATH_MAX];
    path_join(dir, "/bin", base);
    if (!seq(dir, ask) || ac_spawn(prog, "")) scopy(status, "Only programs from /bin can run", sizeof(status));
}

static void click(int x, int y) {
    char path[AC_PATH_MAX];
    if (ask[0]) {
        if (y < 210 || y >= 238) return;
        if (x >= 166 && x < 256) ac_spawn("edit", ask);
        else if (x >= 266 && x < 356 && is_program(ask)) run();
        else if (!(x >= 366 && x < 456)) return;
        ask[0] = 0;
        return;
    }
    int button = y < 30 && x < 4 + 5 * 84 ? (x - 4) / 84 : -1;
    if (button != 4) confirm = 0;
    if (button == 0) { path_join(path, cwd, ".."); go(path); }
    else if (button == 1) load();
    else if (button == 2 || button == 3) { mode = button == 2 ? 'f' : 'd'; name[0] = 0; }
    else if (button == 4 && selected >= 0) {
        if (!confirm) confirm = 1;
        else {
            path_join(path, cwd, list[selected].name);
            long r = fs_unlink(path);
            load();
            if (r < 0) scopy(status, fs_error(r), sizeof(status));
        }
    } else if (y >= TOP && x < TREE_W) {
        if (nodes > VIS && y >= H - 36) {
            if (x < 90) top = top > 7 ? top - 7 : 0;
            else if (top + VIS < nodes) top += 7;
            return;
        }
        int i = top + (y - TOP) / ROW;
        if (i >= nodes || i >= top + VIS) return;
        if (x < 20 + node[i].depth * 12) { toggle(node[i].path); load(); }
        else { if (!is_open(node[i].path)) toggle(node[i].path); go(node[i].path); }
    } else if (y >= TOP && (y - TOP) / ROW < count) {
        int i = (y - TOP) / ROW;
        path_join(path, cwd, list[i].name);
        if (i != selected) selected = i;
        else if (list[i].is_dir) go(path);
        else if (is_text(list[i].name)) ac_spawn("edit", path);
        else scopy(ask, path, sizeof(ask));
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
        else if (m.type == ZP_RCLICK) { char up[AC_PATH_MAX]; path_join(up, cwd, ".."); go(up); }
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
