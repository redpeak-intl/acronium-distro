/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Минимальная libc дистрибутива: строки, пути и файлы. */
#ifndef LIBC_H
#define LIBC_H
#include "zclient.h"

static inline int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static inline int seq(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}
/* Копия и склейка с ограничением; max — размер буфера d. */
static inline void scopy(char *d, const char *s, int max) {
    int i = 0;
    for (; i < max - 1 && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}
static inline void sadd(char *d, const char *s, int max) {
    int n = slen(d);
    scopy(d + n, s, max - n);
}
static inline void snum(char *d, unsigned long v, int max) {
    char t[24];
    int n = 23;
    t[n] = 0;
    do { t[--n] = '0' + v % 10; v /= 10; } while (v);
    sadd(d, t + n, max);
}

/* Абсолютный нормализованный путь из каталога и имени (., .. и //). */
static inline void path_join(char *out, const char *cwd, const char *name) {
    char full[2 * AC_PATH_MAX];
    full[0] = 0;
    if (name[0] != '/') { sadd(full, cwd, sizeof(full)); sadd(full, "/", sizeof(full)); }
    sadd(full, name, sizeof(full));
    int n = 0;
    for (const char *p = full; *p;) {
        while (*p == '/') p++;
        int len = 0;
        while (p[len] && p[len] != '/') len++;
        if (len == 2 && p[0] == '.' && p[1] == '.') {
            while (n && out[--n] != '/');
        } else if (len && !(len == 1 && p[0] == '.') && n + len + 1 < AC_PATH_MAX) {
            out[n++] = '/';
            for (int i = 0; i < len; i++) out[n++] = p[i];
        }
        p += len;
    }
    if (!n) out[n++] = '/';
    out[n] = 0;
}

static inline long fs_readdir(const char *p, int i, struct ac_dirent *d) { return sys3(SYS_FS_READDIR, (long)p, i, (long)d); }
static inline long fs_read(const char *p, void *b, long max)  { return sys3(SYS_FS_READ, (long)p, (long)b, max); }
static inline long fs_write(const char *p, const void *b, long n) { return sys3(SYS_FS_WRITE, (long)p, (long)b, n); }
static inline long fs_mkdir(const char *p)  { return sys2(SYS_FS_MKDIR, (long)p, 0); }
static inline long fs_unlink(const char *p) { return sys2(SYS_FS_UNLINK, (long)p, 0); }
static inline void get_arg(char *a)         { sys2(SYS_GETARG, (long)a, 0); }
static inline long sys_sysinfo(struct ac_sysinfo *si) { return sys2(SYS_SYSINFO, (long)si, 0); }
static inline long sys_pci_list(struct ac_pci_dev *buf, int max) {
    return sys2(SYS_PCI_LIST, (long)buf, max);
}

/* Перевод UTF-8 (кириллица) в CP866 для экранного шрифта Z11.
 * Результат живёт в одном из четырёх статических буферов до следующего
 * вызова; строки длиннее 511 байт обрезаются. */
static inline const char *tr(const char *s) {
    static char pool[4][512];
    static int slot;
    char *out = pool[slot];
    slot = (slot + 1) & 3;
    int n = 0;
    while (*s && n < 510) {
        unsigned char c = (unsigned char)*s++;
        if (c < 0x80) { out[n++] = (char)c; continue; }
        unsigned int u;
        if ((c & 0xE0) == 0xC0 && *s)
            u = ((unsigned int)(c & 0x1F) << 6) | ((unsigned char)*s++ & 0x3F);
        else { out[n++] = '?'; continue; }
        if (u == 0x401) out[n++] = (char)0xF0;                 /* Ё */
        else if (u == 0x451) out[n++] = (char)0xF1;            /* ё */
        else if (u >= 0x410 && u <= 0x42F)                     /* А..Я */
            out[n++] = (char)(0x80 + (u - 0x410));
        else if (u >= 0x430 && u <= 0x44F) {                   /* а..я */
            unsigned int k = u - 0x430;
            out[n++] = (char)(k < 16 ? 0xA0 + k : 0xE0 + (k - 16));
        } else out[n++] = '?';
    }
    out[n] = 0;
    return out;
}

static inline long http_get(const struct ac_url *u, char *b, long cap) { return sys3(SYS_HTTP_GET, (long)u, (long)b, cap); }
static inline const char *fs_error(long e) {
    static const char *const names[] = { "not found", "already exists", "no space",
        "I/O error", "not a directory", "is a directory", "directory not empty",
        "invalid argument", "file too big", "read-only disk" };
    return e < 0 && e >= -10 ? names[-e - 1] : "error";
}
#endif
