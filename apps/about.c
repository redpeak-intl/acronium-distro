/* SPDX-License-Identifier: GPL-2.0-or-later */
/* «О системе»: версия, процессор, память, дисплей, накопитель и сеть. */
#include "libc.h"

#define W 600
#define H 344
#define ROW_Y 60
#define ROW_H 22
#define VAL_X 140
#define UPTIME_Y (ROW_Y + 9 * ROW_H)

static struct ac_sysinfo si;
static unsigned long pci_count;

static void append2(char *b, unsigned v, int max) {
    char t[3] = { (char)('0' + (v / 10) % 10), (char)('0' + v % 10), 0 };
    sadd(b, t, max);
}

static void append_mac(char *b, const unsigned char *mac, int max) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 6; i++) {
        char t[4] = { i ? ':' : ' ', hex[mac[i] >> 4], hex[mac[i] & 15], 0 };
        if (!i) t[0] = ' ';
        sadd(b, t, max);
    }
}

static void kv(int y, const char *label, const char *value) {
    z_text(16, y, tr(label), 0x606060, 0xFFFFFF);
    z_text(VAL_X, y, tr(value), 0x000000, 0xFFFFFF);
}

static void draw_uptime(void) {
    unsigned long sec = (unsigned long)(ac_time_ms() / 1000);
    char t[24] = "";
    append2(t, (unsigned)(sec / 3600), sizeof(t));
    sadd(t, ":", sizeof(t));
    append2(t, (unsigned)(sec / 60 % 60), sizeof(t));
    sadd(t, ":", sizeof(t));
    append2(t, (unsigned)(sec % 60), sizeof(t));
    z_fill(VAL_X, UPTIME_Y, W - VAL_X - 16, 16, 0xFFFFFF);
    z_text(VAL_X, UPTIME_Y, t, 0x000000, 0xFFFFFF);
}

static void draw_all(void) {
    char buf[160];

    z_fill(0, 0, W, H, 0xFFFFFF);
    z_fill(0, 0, W, 50, 0x2F6FD0);
    z_text(16, 9, "LibreAcronium", 0xFFFFFF, 0x2F6FD0);
    scopy(buf, "version ", sizeof(buf));
    sadd(buf, si.version, sizeof(buf));
    sadd(buf, " | ", sizeof(buf));
    sadd(buf, si.arch, sizeof(buf));
    sadd(buf, " | GPL-2.0-or-later", sizeof(buf));
    z_text(16, 27, tr(buf), 0xDCE8FF, 0x2F6FD0);

    /* 1. Версия ядра */
    scopy(buf, si.version, sizeof(buf));
    sadd(buf, " (", sizeof(buf));
    sadd(buf, si.arch, sizeof(buf));
    sadd(buf, ")", sizeof(buf));
    kv(ROW_Y + 0 * ROW_H, "Version:", buf);

    /* 2. Процессор */
    kv(ROW_Y + 1 * ROW_H, "Processor:",
       si.cpu_brand[0] ? si.cpu_brand : "unknown");

    /* 3. Производитель CPU */
    kv(ROW_Y + 2 * ROW_H, "Vendor:",
       si.cpu_vendor[0] ? si.cpu_vendor : "unknown");

    /* 4. Память */
    buf[0] = 0;
    snum(buf, (unsigned long)((si.mem_total_kb + 512) / 1024), 24);
    sadd(buf, " MiB total, free ", sizeof(buf));
    snum(buf, (unsigned long)((si.mem_free_kb + 512) / 1024), sizeof(buf));
    sadd(buf, " MiB", sizeof(buf));
    kv(ROW_Y + 3 * ROW_H, "Memory:", buf);

    /* 5. Куча ядра */
    buf[0] = 0;
    snum(buf, (unsigned long)(si.heap_used / 1024), 24);
    sadd(buf, " / ", sizeof(buf));
    snum(buf, (unsigned long)(si.heap_total / 1024), sizeof(buf));
    sadd(buf, " KiB", sizeof(buf));
    kv(ROW_Y + 4 * ROW_H, "Kernel heap:", buf);

    /* 6. Дисплей */
    if (si.width > 0 && si.height > 0) {
        buf[0] = 0;
        snum(buf, (unsigned long)si.width, 24);
        sadd(buf, "x", sizeof(buf));
        snum(buf, (unsigned long)si.height, sizeof(buf));
        sadd(buf, ", ", sizeof(buf));
        if (seq(si.display, "i915")) sadd(buf, "i915 (native)", sizeof(buf));
        else if (seq(si.display, "VBE")) sadd(buf, "VBE (Multiboot)", sizeof(buf));
        else sadd(buf, si.display[0] ? si.display : "framebuffer", sizeof(buf));
    } else {
        scopy(buf, "none (VGA text mode)", sizeof(buf));
    }
    kv(ROW_Y + 5 * ROW_H, "Display:", buf);

    /* 7. Накопитель */
    if (si.disk[0]) {
        buf[0] = 0;
        scopy(buf, si.disk, sizeof(buf));
        sadd(buf, ", ", sizeof(buf));
        snum(buf, (unsigned long)((si.disk_bytes + 512 * 1024) / (1024 * 1024)),
             sizeof(buf));
        sadd(buf, " MiB", sizeof(buf));
    } else {
        scopy(buf, "not found", sizeof(buf));
    }
    kv(ROW_Y + 6 * ROW_H, "Storage:", buf);

    /* 8. Сеть */
    if (si.nic_present) {
        buf[0] = 0;
        scopy(buf, si.nic[0] ? si.nic : "network", sizeof(buf));
        sadd(buf, ",", sizeof(buf));
        append_mac(buf, si.nic_mac, sizeof(buf));
        sadd(buf, si.nic_link ? ", link UP" : ", link DOWN", sizeof(buf));
    } else {
        scopy(buf, "not found", sizeof(buf));
    }
    kv(ROW_Y + 7 * ROW_H, "Network:", buf);

    /* 9. Число PCI-устройств */
    buf[0] = 0;
    snum(buf, pci_count, sizeof(buf));
    kv(ROW_Y + 8 * ROW_H, "PCI devices:", buf);

    /* 10. Время работы (обновляется отдельно) */
    z_text(16, UPTIME_Y, tr("Uptime:"), 0x606060, 0xFFFFFF);

    z_fill(16, 292, W - 32, 1, 0xC8D0D8);
    z_text(16, 302, tr("License: GPL-2.0-or-later | (c) 2026 REDPEAK Software"),
           0x505860, 0xFFFFFF);
    z_text(16, 320, tr("LibreAcronium kernel | Z11 " ZSERVER_VERSION),
           0x808890, 0xFFFFFF);

    draw_uptime();
}

ENTRY {
    z_window(tr("About System"), W, H);
    memset(&si, 0, sizeof(si));
    if (sys_sysinfo(&si) != 0) memset(&si, 0, sizeof(si));
    long n = sys_pci_list(0, 0);
    pci_count = n > 0 ? (unsigned long)n : 0;
    draw_all();
    unsigned long last = (unsigned long)(ac_time_ms() / 1000) + 1;
    for (;;) {
        struct ac_msg m;
        while (z_poll(&m))
            if (m.type == ZP_CLOSE) ac_exit();
        unsigned long sec = (unsigned long)(ac_time_ms() / 1000);
        if (sec != last) {
            last = sec;
            draw_uptime();
        }
        ac_sleep(100);
    }
}
