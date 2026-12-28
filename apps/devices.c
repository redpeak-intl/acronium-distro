/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Диспетчер устройств: PCI-устройства, дисплей, накопители и ввод. */
#include "libc.h"

#define W 620
#define H 390
#define MAX_PCI 32
#define MAX_ITEMS 48
#define MAX_LINES 10
#define LINE_LEN 120

#define LIST_X 6
#define LIST_Y 32
#define LIST_W 290
#define LIST_H 330
#define LIST_HEAD 20
#define ROW_TOP (LIST_Y + LIST_HEAD + 2)
#define ROW_H 17
#define LIST_ROWS 18

#define DET_X 302
#define DET_Y 32
#define DET_W 312
#define DET_H 330
#define DET_TXT_X 308
#define DET_TXT_W 37

struct dev_item {
    char title[96];
    char lines[MAX_LINES][LINE_LEN];
    int nlines;
};

static struct ac_sysinfo si;
static struct ac_pci_dev pci[MAX_PCI];
static int pci_total;
static struct dev_item items[MAX_ITEMS];
static int item_count, selected, top;

static int begins(const char *s, const char *p) {
    while (*p) {
        if (*s != *p) return 0;
        s++, p++;
    }
    return 1;
}

static void append_hex(char *b, unsigned v, int digits, int max) {
    static const char hex[] = "0123456789abcdef";
    char t[12];
    int n = 0;
    for (int i = digits - 1; i >= 0; i--)
        t[n++] = hex[(v >> (i * 4)) & 15];
    t[n] = 0;
    sadd(b, t, max);
}

static void append_mac(char *b, const unsigned char *mac, int max) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 6; i++) {
        char t[4] = { i ? ':' : ' ', hex[mac[i] >> 4], hex[mac[i] & 15], 0 };
        sadd(b, t, max);
    }
}

static void append_mib(char *b, unsigned long long bytes, int max) {
    char t[24];
    t[0] = 0;
    snum(t, (unsigned long)((bytes + 512 * 1024) / (1024 * 1024)), sizeof(t));
    sadd(b, t, max);
    sadd(b, " MiB", max);
}

static const char *vendor_name(unsigned short vid) {
    switch (vid) {
    case 0x8086: return "Intel";
    case 0x1002: return "AMD/ATI";
    case 0x10DE: return "NVIDIA";
    case 0x10EC: return "Realtek";
    case 0x14E4: return "Broadcom";
    case 0x168C: return "Atheros";
    case 0x1814: return "Ralink";
    case 0x0BDA: return "Realtek";
    case 0x1022: return "AMD";
    case 0x104C: return "Texas Instruments";
    case 0x1106: return "VIA";
    case 0x1039: return "SiS";
    case 0x1AF4: return "Red Hat (virtio)";
    case 0x1B36: return "Red Hat (QEMU)";
    case 0x1234: return "QEMU (Bochs)";
    case 0x15AD: return "VMware";
    case 0x80EE: return "VirtualBox";
    default:     return 0;
    }
}

static const char *class_name(unsigned cls, unsigned sub) {
    switch (cls) {
    case 0x01:
        if (sub == 0x01) return "IDE controller";
        if (sub == 0x06) return "SATA/AHCI controller";
        if (sub == 0x00) return "SCSI controller";
        return "Storage controller";
    case 0x02:
        if (sub == 0x00) return "Ethernet controller";
        return "Network controller";
    case 0x03:
        if (sub == 0x00) return "VGA video controller";
        if (sub == 0x80) return "Display controller";
        return "Video controller";
    case 0x04: return "Multimedia device";
    case 0x06:
        if (sub == 0x00) return "PCI host bridge";
        if (sub == 0x01) return "ISA bridge";
        return "PCI bridge";
    case 0x07: return "Communication port";
    case 0x08: return "System controller";
    case 0x0C:
        if (sub == 0x03) return "USB controller";
        return "Bus controller";
    case 0x0D: return "Wireless controller";
    default:   return "PCI device";
    }
}

static int is_gm965(const struct ac_pci_dev *d) {
    if (d->vendor_id != 0x8086) return 0;
    unsigned short id = d->device_id;
    return id == 0x2A02 || id == 0x2A03 || id == 0x2A12 || id == 0x2A13;
}

static int is_e1000(const struct ac_pci_dev *d) {
    return d->vendor_id == 0x8086 && d->device_id == 0x100E;
}

static void product_name(const struct ac_pci_dev *d, char *out, int max) {
    if (is_gm965(d)) { scopy(out, "Intel GMA X3100 (GM965)", max); return; }
    if (is_e1000(d)) { scopy(out, "Intel 82540EM (e1000)", max); return; }
    if (d->vendor_id == 0x14E4 && d->device_id == 0x4315) {
        scopy(out, "Broadcom BCM4312 802.11b/g", max); return;
    }
    if (d->vendor_id == 0x10EC && d->device_id == 0x8139) {
        scopy(out, "Realtek RTL8139 Ethernet", max); return;
    }
    if (d->vendor_id == 0x1234 && d->device_id == 0x1111) {
        scopy(out, "QEMU stdvga", max); return;
    }
    const char *vn = vendor_name(d->vendor_id);
    if (vn) {
        scopy(out, vn, max);
        sadd(out, " ", max);
        sadd(out, class_name(d->class_code, d->subclass), max);
    } else {
        scopy(out, "PCI ", max);
        append_hex(out, d->vendor_id, 4, max);
        sadd(out, ":", max);
        append_hex(out, d->device_id, 4, max);
    }
}

static const char *pci_driver(const struct ac_pci_dev *d) {
    if (is_gm965(d) || d->class_code == 0x03) {
        if (seq(si.display, "i915")) return "i915 (native)";
        if (si.width > 0) return "VBE / Multiboot";
        return "VGA (text mode)";
    }
    if (d->class_code == 0x0C && d->subclass == 0x03) {
        if (d->prog_if == 0x20) return "EHCI disabled (ports on UHCI)";
        return "uhci (USB 1.1, HID + Mass Storage)";
    }
    if (is_e1000(d))
        return si.nic_present ? "e1000" : 0;
    if (d->class_code == 0x01) {
        if (d->subclass == 0x06) return "ahci";
        if (d->subclass == 0x01) return "ata";
    }
    return 0;
}

static struct dev_item *new_item(void) {
    if (item_count >= MAX_ITEMS) return 0;
    struct dev_item *it = &items[item_count++];
    it->title[0] = 0;
    it->nlines = 0;
    return it;
}

static void add_line(struct dev_item *it, const char *s) {
    if (it->nlines < MAX_LINES)
        scopy(it->lines[it->nlines++], s, LINE_LEN);
}

static void add_pci_item(const struct ac_pci_dev *d) {
    struct dev_item *it = new_item();
    if (!it) return;
    char b[LINE_LEN];

    product_name(d, it->title, sizeof(it->title));

    scopy(b, "Category: ", sizeof(b));
    sadd(b, class_name(d->class_code, d->subclass), sizeof(b));
    add_line(it, b);

    scopy(b, "Vendor: ", sizeof(b));
    const char *vn = vendor_name(d->vendor_id);
    if (vn) sadd(b, vn, sizeof(b));
    else { sadd(b, "0x", sizeof(b)); append_hex(b, d->vendor_id, 4, sizeof(b)); }
    add_line(it, b);

    scopy(b, "ID: ", sizeof(b));
    append_hex(b, d->vendor_id, 4, sizeof(b));
    sadd(b, ":", sizeof(b));
    append_hex(b, d->device_id, 4, sizeof(b));
    sadd(b, ", revision ", sizeof(b));
    append_hex(b, d->revision, 2, sizeof(b));
    add_line(it, b);

    scopy(b, "PCI address: ", sizeof(b));
    append_hex(b, d->bus, 2, sizeof(b));
    sadd(b, ":", sizeof(b));
    append_hex(b, d->slot, 2, sizeof(b));
    sadd(b, ".", sizeof(b));
    char fn[2] = { (char)('0' + (d->func & 7)), 0 };
    sadd(b, fn, sizeof(b));
    if (d->irq_line == 0xFF) {
        sadd(b, ", no IRQ", sizeof(b));
    } else {
        sadd(b, ", IRQ ", sizeof(b));
        snum(b, d->irq_line, sizeof(b));
    }
    add_line(it, b);

    for (int i = 0; i < 6; i++) {
        unsigned bar = d->bar[i];
        if (!bar) continue;
        char bn[2] = { (char)('0' + i), 0 };
        scopy(b, "BAR", sizeof(b));
        sadd(b, bn, sizeof(b));
        if (bar & 1u) {
            sadd(b, ": I/O 0x", sizeof(b));
            append_hex(b, bar & ~3u, 4, sizeof(b));
        } else {
            sadd(b, ": 0x", sizeof(b));
            append_hex(b, bar & ~0xFu, 8, sizeof(b));
        }
        add_line(it, b);
        break;
    }

    const char *drv = pci_driver(d);
    if (drv) {
        scopy(b, "Driver: ", sizeof(b));
        sadd(b, drv, sizeof(b));
    } else {
        scopy(b, "Driver: not assigned", sizeof(b));
    }
    add_line(it, b);

    if (d->class_code == 0x03 && si.width > 0 && si.height > 0) {
        b[0] = 0;
        sadd(b, "Mode: ", sizeof(b));
        snum(b, (unsigned long)si.width, sizeof(b));
        sadd(b, "x", sizeof(b));
        snum(b, (unsigned long)si.height, sizeof(b));
        sadd(b, ", 32 bpp", sizeof(b));
        add_line(it, b);
    }
    if (d->class_code == 0x02 && is_e1000(d) && si.nic_present) {
        b[0] = 0;
        sadd(b, "MAC:", sizeof(b));
        append_mac(b, si.nic_mac, sizeof(b));
        add_line(it, b);
        add_line(it, si.nic_link ? "Link: UP" : "Link: DOWN");
    }
    if (d->class_code == 0x01 && si.disk[0]) {
        b[0] = 0;
        sadd(b, "Storage: ", sizeof(b));
        sadd(b, si.disk, sizeof(b));
        sadd(b, " (", sizeof(b));
        append_mib(b, si.disk_bytes, sizeof(b));
        sadd(b, ")", sizeof(b));
        add_line(it, b);
    }
}

static void add_display_item(void) {
    struct dev_item *it = new_item();
    if (!it) return;
    char b[LINE_LEN];

    scopy(it->title, "Display (framebuffer)", sizeof(it->title));
    add_line(it, "Category: Display");
    if (seq(si.display, "i915")) {
        add_line(it, "Driver: i915 (native, GM965)");
        add_line(it, "Device: Intel GMA X3100");
    } else if (seq(si.display, "VBE")) {
        add_line(it, "Driver: VBE (Multiboot)");
    } else {
        add_line(it, "Driver: VGA (text mode)");
    }
    if (si.width > 0 && si.height > 0) {
        b[0] = 0;
        sadd(b, "Mode: ", sizeof(b));
        snum(b, (unsigned long)si.width, sizeof(b));
        sadd(b, "x", sizeof(b));
        snum(b, (unsigned long)si.height, sizeof(b));
        sadd(b, ", 32 bpp", sizeof(b));
        add_line(it, b);
    }
}

static void add_disk_item(void) {
    if (!si.disk[0]) return;
    struct dev_item *it = new_item();
    if (!it) return;
    char b[LINE_LEN];

    scopy(it->title, "Storage ", sizeof(it->title));
    sadd(it->title, si.disk, sizeof(it->title));
    add_line(it, "Category: Storage");
    scopy(b, "Device: ", sizeof(b));
    sadd(b, si.disk, sizeof(b));
    add_line(it, b);
    b[0] = 0;
    sadd(b, "Capacity: ", sizeof(b));
    append_mib(b, si.disk_bytes, sizeof(b));
    add_line(it, b);
    b[0] = 0;
    sadd(b, "Sectors: ", sizeof(b));
    snum(b, (unsigned long)(si.disk_bytes / 512), sizeof(b));
    add_line(it, b);
    if (begins(si.disk, "sd")) scopy(b, "Driver: ahci", sizeof(b));
    else if (begins(si.disk, "hd")) scopy(b, "Driver: ata", sizeof(b));
    else if (begins(si.disk, "usb")) scopy(b, "Driver: usb-msc (Bulk-Only)", sizeof(b));
    else scopy(b, "Driver: block", sizeof(b));
    add_line(it, b);
}

static void add_input_item(void) {
    struct dev_item *it = new_item();
    if (!it) return;
    scopy(it->title, "PS/2 keyboard and mouse", sizeof(it->title));
    add_line(it, "Category: Input devices");
    add_line(it, "Driver: keyboard (PS/2)");
    add_line(it, "Driver: PS/2 mouse");
}

static void add_cpu_item(void) {
    struct dev_item *it = new_item();
    if (!it) return;
    char b[LINE_LEN];
    scopy(it->title, "Processor", sizeof(it->title));
    add_line(it, "Category: Processor");
    scopy(b, "Model: ", sizeof(b));
    sadd(b, si.cpu_brand[0] ? si.cpu_brand : "unknown", sizeof(b));
    add_line(it, b);
    scopy(b, "Vendor: ", sizeof(b));
    sadd(b, si.cpu_vendor[0] ? si.cpu_vendor : "unknown", sizeof(b));
    add_line(it, b);
    scopy(b, "Architecture: ", sizeof(b));
    sadd(b, si.arch[0] ? si.arch : "x86_64", sizeof(b));
    add_line(it, b);
}

static void build_items(void) {
    item_count = 0;
    for (int i = 0; i < pci_total && i < MAX_PCI; i++)
        add_pci_item(&pci[i]);
    add_display_item();
    add_disk_item();
    add_input_item();
    add_cpu_item();
}

static void fix_scroll(void) {
    if (selected < 0) selected = 0;
    if (selected >= item_count) selected = item_count ? item_count - 1 : 0;
    if (selected < top) top = selected;
    if (selected >= top + LIST_ROWS) top = selected - LIST_ROWS + 1;
    int maxtop = item_count > LIST_ROWS ? item_count - LIST_ROWS : 0;
    if (top > maxtop) top = maxtop;
    if (top < 0) top = 0;
}

static void refresh(void) {
    memset(&si, 0, sizeof(si));
    if (sys_sysinfo(&si) != 0) memset(&si, 0, sizeof(si));
    memset(pci, 0, sizeof(pci));
    long n = sys_pci_list(pci, MAX_PCI);
    pci_total = n > 0 ? (int)n : 0;
    build_items();
    fix_scroll();
}

static void draw_clipped(int x, int y, const char *utf8, int maxchars,
                         unsigned fg, unsigned bg) {
    const char *s = tr(utf8);
    char line[42];
    int i = 0;
    while (s[i] && i < maxchars && i < 41) { line[i] = s[i]; i++; }
    if (s[i] && maxchars >= 2 && maxchars <= 41) {
        line[maxchars - 2] = '.';
        line[maxchars - 1] = '.';
        i = maxchars;
    }
    line[i] = 0;
    z_text(x, y, line, fg, bg);
}

static int draw_wrapped(int x, int y, const char *utf8, unsigned fg,
                        unsigned bg, int width) {
    const char *s = tr(utf8);
    while (*s) {
        char chunk[42];
        int n = 0;
        while (*s && n < width) chunk[n++] = *s++;
        chunk[n] = 0;
        if (y > 342) break;
        z_text(x, y, chunk, fg, bg);
        y += 16;
    }
    return y;
}

static void draw_toolbar(void) {
    z_fill(0, 0, W, 28, 0xE4E8EC);
    z_text(10, 6, tr("Device Manager"), 0x101820, 0xE4E8EC);
    z_button(W - 106, 3, 100, 22, tr("Refresh"));
}

static void draw_list(void) {
    z_fill(LIST_X, LIST_Y, LIST_W, LIST_H, 0xFFFFFF);
    z_fill(LIST_X, LIST_Y, LIST_W, LIST_HEAD, 0xCFD8E0);
    z_text(LIST_X + 6, LIST_Y + 2, tr("Devices"), 0x202830, 0xCFD8E0);

    /* Кнопки прокрутки/перехода по списку. */
    unsigned abg = item_count > LIST_ROWS ? 0xB8C4D0 : 0xDDE2E8;
    z_fill(LIST_X + 238, LIST_Y + 1, 20, 18, abg);
    z_text(LIST_X + 244, LIST_Y + 2, "^", 0x101820, abg);
    z_fill(LIST_X + 262, LIST_Y + 1, 20, 18, abg);
    z_text(LIST_X + 268, LIST_Y + 2, "v", 0x101820, abg);

    for (int i = 0; i < LIST_ROWS; i++) {
        int idx = top + i;
        if (idx >= item_count) break;
        int y = ROW_TOP + i * ROW_H;
        unsigned bg = idx == selected ? 0xB8D0F0 : 0xFFFFFF;
        z_fill(LIST_X, y, LIST_W, ROW_H, bg);
        draw_clipped(LIST_X + 6, y, items[idx].title, 33,
                     0x101820, bg);
    }

    if (item_count > LIST_ROWS) {
        /* Индикатор прокрутки справа. */
        int track = LIST_ROWS * ROW_H;
        int thumb = track * LIST_ROWS / item_count;
        if (thumb < 16) thumb = 16;
        int maxtop = item_count - LIST_ROWS;
        int ty = ROW_TOP + (track - thumb) * top / maxtop;
        z_fill(LIST_X + LIST_W - 5, ROW_TOP, 3, track, 0xE8ECF0);
        z_fill(LIST_X + LIST_W - 5, ty, 3, thumb, 0x7A8A9C);
    }
}

static void draw_details(void) {
    z_fill(DET_X, DET_Y, DET_W, DET_H, 0xFFFFFF);
    z_fill(DET_X, DET_Y, DET_W, LIST_HEAD, 0xCFD8E0);
    z_text(DET_X + 6, DET_Y + 2, tr("Properties"), 0x202830, 0xCFD8E0);

    if (selected < 0 || selected >= item_count) {
        z_text(DET_TXT_X, 64, tr("No device selected"), 0x707880, 0xFFFFFF);
        return;
    }
    struct dev_item *it = &items[selected];
    int y = draw_wrapped(DET_TXT_X, 60, it->title, 0x1040A0, 0xFFFFFF,
                         DET_TXT_W);
    y += 6;
    z_fill(DET_TXT_X, y, DET_W - 12, 1, 0xD0D8E0);
    y += 8;
    for (int i = 0; i < it->nlines; i++) {
        if (y > 342) break;
        y = draw_wrapped(DET_TXT_X, y, it->lines[i], 0x202830, 0xFFFFFF,
                         DET_TXT_W);
    }
}

static void draw_status(void) {
    int y = H - 24;
    z_fill(0, y, W, 24, 0xD8DCE0);
    char b[LINE_LEN];
    scopy(b, "Devices: ", sizeof(b));
    snum(b, (unsigned long)item_count, sizeof(b));
    sadd(b, " (PCI: ", sizeof(b));
    snum(b, (unsigned long)pci_total, sizeof(b));
    sadd(b, ")", sizeof(b));
    if (item_count) {
        sadd(b, " | Selected ", sizeof(b));
        snum(b, (unsigned long)(selected + 1), sizeof(b));
        sadd(b, " of ", sizeof(b));
        snum(b, (unsigned long)item_count, sizeof(b));
    }
    z_text(10, y + 4, tr(b), 0x303840, 0xD8DCE0);
}

static void draw_all(void) {
    z_fill(0, 0, W, H, 0xE4E8EC);
    draw_toolbar();
    draw_list();
    draw_details();
    draw_status();
}

static void select_step(int delta) {
    if (!item_count) return;
    selected += delta;
    fix_scroll();
}

static void click(int x, int y) {
    if (y < 28) {
        if (x >= W - 108 && x < W - 4) { refresh(); draw_all(); }
        return;
    }
    if (x >= LIST_X && x < LIST_X + LIST_W && y >= LIST_Y && y < LIST_Y + LIST_HEAD) {
        int ax = x - LIST_X;
        if (ax >= 238 && ax < 258) { select_step(-1); draw_all(); }
        else if (ax >= 262 && ax < 282) { select_step(1); draw_all(); }
        return;
    }
    if (x >= LIST_X && x < LIST_X + LIST_W &&
        y >= ROW_TOP && y < ROW_TOP + LIST_ROWS * ROW_H) {
        int idx = top + (y - ROW_TOP) / ROW_H;
        if (idx >= 0 && idx < item_count) {
            selected = idx;
            fix_scroll();
            draw_all();
        }
    }
}

ENTRY {
    z_window(tr("Device Manager"), W, H);
    refresh();
    draw_all();
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type == ZP_CLICK) {
            click(m.arg[0], m.arg[1]);
        } else if (m.type == ZP_SCROLL) {
            select_step(m.arg[0] > 0 ? 1 : -1);
            draw_all();
        } else if (m.type == ZP_KEY) {
            int c = m.arg[0];
            if (c == AC_KEY_UP || c == 'k' || c == 'K') {
                select_step(-1);
                draw_all();
            } else if (c == AC_KEY_DOWN || c == 'j' || c == 'J') {
                select_step(1);
                draw_all();
            }
        }
    }
}
