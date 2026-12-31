/* SPDX-License-Identifier: GPL-2.0-or-later */
/* librefetch: сведения о системе в консоли, по образцу fastfetch.
 * Запуск из tty: run librefetch */
#include "libc.h"

#define ROWS 10
#define MB(kb) (((kb) + 512) / 1024)

static const char *logo[ROWS] = {
    "       /\\        ",
    "      /  \\       ",
    "     / /\\ \\      ",
    "    / /  \\ \\     ",
    "   / /____\\ \\    ",
    "  / ________ \\   ",
    " / /        \\ \\  ",
    "/_/          \\_\\ ",
    "                 ",
    "  LibreAcronium  ",
};

static struct ac_sysinfo si;
static char line[80];
static int row;

static void put(const char *s) { sadd(line, s, sizeof(line) - 1); }
static void num(unsigned long v) {
    char t[24] = "";
    snum(t, v, sizeof(t));
    put(t);
}
static void start(const char *key) {
    scopy(line, logo[row++], sizeof(line) - 1);
    put(key);
}
static void flush(void) {
    int n = slen(line);
    line[n] = '\n';
    line[n + 1] = 0;
    ac_log(line);
}
static void kv(const char *key, const char *value) {
    start(key);
    put(value[0] ? value : "-");
    flush();
}

ENTRY {
    ac_log("\n");                          /* приглашение shell остаётся строкой выше */
    if (sys_sysinfo(&si)) { ac_log("librefetch: sysinfo failed\n"); ac_exit(); }
    start("OS:      LibreAcronium "); put(si.arch); flush();
    kv("Kernel:  ", si.version);
    start("Uptime:  "); num(si.uptime_ms / 60000); put(" min "); num(si.uptime_ms / 1000 % 60); put(" s"); flush();
    kv("CPU:     ", si.cpu_brand[0] ? si.cpu_brand : si.cpu_vendor);
    start("Memory:  "); num(MB(si.mem_total_kb - si.mem_free_kb)); put(" / "); num(MB(si.mem_total_kb)); put(" MiB"); flush();
    start("Heap:    "); num(si.heap_used / 1024); put(" / "); num(si.heap_total / 1024); put(" KiB"); flush();
    start("Display: "); num(si.width); put("x"); num(si.height); put(" ("); put(si.display); put(")"); flush();
    start("Disk:    "); put(si.disk[0] ? si.disk : "-");
    if (si.disk_bytes) { put(", "); num(si.disk_bytes >> 20); put(" MiB"); }
    flush();
    kv("Network: ", si.nic);
    start("PCI:     "); num(sys_pci_list(0, 0)); put(" devices"); flush();
    ac_exit();
}
