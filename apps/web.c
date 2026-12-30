/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Текстовый браузер: HTTP без TLS, ссылки, история, прокрутка. */
#include "libc.h"

#define COLS   79
#define ROWS   23
#define LINES  2000
#define LINKS  600
#define POOL   32768
#define URLMAX 640

static char page[AC_HTTP_MAX];
static char text[LINES][COLS];
static unsigned short link[LINES][COLS];     /* 0 — обычный текст */
static int nlines, col, top;
static char pool[POOL];
static int links[LINKS], nlinks, used;
static char url[URLMAX] = "about:home", field[URLMAX], history[16][URLMAX];
static int depth, editing;
static const char *status = "";

/* ---- разбор страницы ---- */
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int starts(const char *s, const char *p) {
    while (*p) if (lower(*s++) != *p++) return 0;
    return 1;
}

static void newline(void) {
    if (nlines < LINES - 1) nlines++;
    col = 0;
}
static void brk(void) { if (col) newline(); }
static void blank(void) {
    brk();
    if (nlines > 0 && text[nlines - 1][0]) newline();
}
static void put(int c, int l) {
    if (col >= COLS) {                          /* перенос по словам */
        int cut = COLS - 1;
        while (cut > COLS / 2 && text[nlines][cut] != ' ') cut--;
        int from = text[nlines][cut] == ' ' ? cut + 1 : COLS, old = nlines;
        newline();
        if (nlines != old)
            for (int i = from; i < COLS; i++, col++) {
                text[nlines][col] = text[old][i];
                link[nlines][col] = link[old][i];
                text[old][i] = 0;
                link[old][i] = 0;
            }
    }
    text[nlines][col] = c;
    link[nlines][col++] = l;
}

/* Юникод -> CP866 (или похожий ASCII). */
static int cp866(unsigned u) {
    if (u < 128) return u;
    if (u >= 0x410 && u <= 0x43F) return u - 0x410 + 0x80;
    if (u >= 0x440 && u <= 0x44F) return u - 0x440 + 0xE0;
    if (u == 0x401) return 0xF0;
    if (u == 0x451) return 0xF1;
    if (u == 0xA0) return ' ';
    if (u == 0xAB || u == 0xBB || (u >= 0x201C && u <= 0x201E)) return '"';
    if (u == 0x2018 || u == 0x2019) return '\'';
    if (u >= 0x2010 && u <= 0x2015) return '-';
    if (u == 0x2022 || u == 0xB7) return '*';
    if (u == 0xA9) return 'c';
    return '?';
}

static int cp1251;
/* Следующий символ страницы в CP866; продвигает *s. */
static int decode(const char **s, const char *end) {
    const unsigned char *p = (const unsigned char *)*s;
    unsigned c = *p++;
    if (cp1251) {
        *s = (const char *)p;
        if (c >= 0xC0) return cp866(c - 0xC0 + 0x410);
        if (c == 0xA8) return 0xF0;
        if (c == 0xB8) return 0xF1;
        if (c >= 0x91 && c <= 0x97) return "''\"\"*--"[c - 0x91];
        return c < 128 ? (int)c : cp866(c == 0xAB || c == 0xBB || c == 0xA0 ? c : 0xFFFD);
    }
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (more) c &= 0x3F >> more;
    else if (c >= 128) c = 0xFFFD;
    while (more-- && (const char *)p < end && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 0x3F);
    *s = (const char *)p;
    return cp866(c);
}

static int entity(const char **s) {
    static const struct { const char *name; unsigned u; } named[] = {
        { "amp;", '&' }, { "lt;", '<' }, { "gt;", '>' }, { "quot;", '"' }, { "apos;", '\'' },
        { "nbsp;", ' ' }, { "mdash;", 0x2014 }, { "ndash;", 0x2013 }, { "laquo;", 0xAB },
        { "raquo;", 0xBB }, { "copy;", 0xA9 }, { "middot;", 0xB7 } };
    const char *p = *s + 1;
    if (*p == '#') {
        unsigned v = 0;
        int hex = lower(p[1]) == 'x';
        for (p += 1 + hex; v < 0x110000; p++) {
            int c = lower(*p), d = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (d < 0) break;
            v = v * (hex ? 16 : 10) + d;
        }
        if (*p == ';') { *s = p + 1; return cp866(v); }
    }
    for (unsigned i = 0; i < sizeof(named) / sizeof(*named); i++)
        if (starts(p, named[i].name)) { *s = p + slen(named[i].name); return cp866(named[i].u); }
    (*s)++;
    return '&';
}

static int new_link(const char *href, int n) {
    if (nlinks >= LINKS - 1 || used + n + 1 > POOL || !n) return 0;
    links[++nlinks] = used;
    for (int i = 0; i < n; i++) {
        if (starts(href + i, "&amp;")) { pool[used++] = '&'; i += 4; }
        else pool[used++] = href[i];
    }
    pool[used++] = 0;
    return nlinks;
}

/* Значение атрибута name внутри тега; длина или 0. */
static int attr(const char *t, const char *end, const char *name, const char **val) {
    for (const char *p = t; p < end; p++) {
        if (p[-1] != ' ' && p[-1] != '\n' && p[-1] != '\t' && p[-1] != '\r') continue;
        if (!starts(p, name) || p[slen(name)] != '=') continue;
        p += slen(name) + 1;
        char q = *p == '"' || *p == '\'' ? *p++ : 0;
        *val = p;
        while (p < end && (q ? *p != q : *p != ' ')) p++;
        return p - *val;
    }
    return 0;
}

static void render(const char *s, const char *end, int html) {
    memset(text, 0, sizeof(text));
    memset(link, 0, sizeof(link));
    nlines = col = top = nlinks = used = 0;
    int l = 0, space = 0, pre = 0;
    while (s < end && nlines < LINES - 1) {
        char c = *s;
        if (html && c == '<') {
            if (starts(s, "<!--")) {
                for (s += 4; s < end && !starts(s, "-->"); s++);
                s += 3;
                continue;
            }
            const char *t = s + 1, *e = t;
            for (char q = 0; e < end && (q || *e != '>'); e++)
                if (q) { if (*e == q) q = 0; }
                else if ((*e == '"' || *e == '\'') && e[-1] == '=') q = *e;
            s = e + 1;
            int close = *t == '/';
            t += close;
            char name[12];
            int n = 0;
            while (n < 11 && t + n < e && ((lower(t[n]) >= 'a' && lower(t[n]) <= 'z') || (t[n] >= '0' && t[n] <= '9')))
                name[n] = lower(t[n]), n++;
            name[n] = 0;
            if (!close && (seq(name, "script") || seq(name, "style"))) {
                char stop[12] = "</";
                sadd(stop, name, sizeof(stop));
                while (s < end && !starts(s, stop)) s++;
            } else if (seq(name, "a")) {
                const char *v;
                int len = close ? 0 : attr(t, e, "href", &v);
                l = len && *v != '#' ? new_link(v, len) : 0;
            } else if (seq(name, "br")) newline();
            else if (seq(name, "li") && !close) { brk(); put('*', 0); put(' ', 0); space = 0; }
            else if (seq(name, "p") || (name[0] == 'h' && name[1] >= '1' && name[1] <= '6') ||
                     seq(name, "ul") || seq(name, "ol") || seq(name, "table")) blank();
            else if (seq(name, "div") || seq(name, "tr") || seq(name, "title")) brk();
            else if (seq(name, "td") || seq(name, "th")) space = 1;
            else if (seq(name, "pre")) { pre = !close; blank(); }
            if (seq(name, "title") && close) blank();
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            s++;
            if (!pre && html) { space = 1; continue; }
            if (c == '\n') newline();
            else if (c != '\r') put(' ', l);
            continue;
        }
        int ch = html && c == '&' ? entity(&s) : decode(&s, end);
        if (space && col) put(' ', col && link[nlines][col - 1] == l ? l : 0);
        space = 0;
        put(ch < 32 ? ' ' : ch, l);
    }
    if (col) newline();
}

/* ---- адреса и загрузка ---- */
/* Абсолютный адрес ссылки href относительно base. */
static void resolve(char *out, const char *base, const char *href) {
    char r[URLMAX] = "";
    int scheme = 0;
    while (href[scheme] && href[scheme] != ':' && href[scheme] != '/' && href[scheme] != '?') scheme++;
    if (href[scheme] == ':') scopy(r, href, URLMAX);
    else if (href[0] == '/' && href[1] == '/') { sadd(r, "http:", URLMAX); sadd(r, href, URLMAX); }
    else {
        int host = starts(base, "http://") ? 7 : 0;
        while (base[host] && base[host] != '/' && base[host] != '?') host++;
        int cut = host;
        for (int i = host; base[i] && base[i] != '?'; i++)
            if (base[i] == '/') cut = i + 1;
        if (href[0] == '/') cut = host;
        if (href[0] == '?')
            for (cut = 0; base[cut] && base[cut] != '?'; cut++);
        scopy(r, base, cut + 1 < URLMAX ? cut + 1 : URLMAX);
        if (href[0] != '/' && href[0] != '?' && cut == host) sadd(r, "/", URLMAX);
        sadd(r, href, URLMAX);
    }
    scopy(out, r, URLMAX);
}

static const char home[] =
    "<h1>Acronium Web</h1><p>Type an address above and press Enter.</p>"
    "<p>Only plain HTTP works: there is no TLS yet, so https:// sites do not open.</p><ul>"
    "<li><a href=http://frogfind.com/>frogfind.com</a> - search, simplified pages"
    "<li><a href=http://example.com/>example.com</a>"
    "<li><a href=http://info.cern.ch/>info.cern.ch</a></ul>"
    "<p>Wheel, arrows, Space: scroll. Backspace: back.</p>";

static void message(const char *m) {
    cp1251 = 0;
    render(m, m + slen(m), 1);
}

static void draw(void);

static void load(void) {
    for (int redirects = 0; redirects < 5; redirects++) {
        if (seq(url, "about:home")) { message(home); status = ""; return; }
        if (!starts(url, "http://")) {
            status = "";
            message(starts(url, "https://") ? "<p>This page needs HTTPS (TLS), which is not supported yet."
                                             : "<p>Unsupported address.");
            return;
        }
        static struct ac_url u;
        const char *p = url + 7;
        int n = 0;
        while (*p && *p != '/' && *p != ':' && *p != '?' && n < 127) u.host[n++] = *p++;
        u.host[n] = 0;
        u.port = 80;
        if (*p == ':') for (u.port = 0, p++; *p >= '0' && *p <= '9' && u.port < 65536; p++) u.port = u.port * 10 + *p - '0';
        u.path[0] = 0;
        if (*p != '/') sadd(u.path, "/", sizeof(u.path));
        for (n = slen(u.path); *p && *p != '#' && n < 511; p++)
            u.path[n++] = *p == ' ' ? '+' : *p;
        u.path[n] = 0;

        status = "loading...";
        draw();
        long len = http_get(&u, page, sizeof(page) - 1);
        status = "";
        if (len < 0) {
            status = "error";
            message(len == AC_ENONET ? "<p>No network. The kernel has a driver for Intel e1000 only (plus the RTL8139 module)." :
                    len == AC_EHOST ? "<p>Host name not found." :
                    len == AC_EBUSY ? "<p>Another page is still loading. Try again." : "<p>Could not load the page.");
            return;
        }
        page[len] = 0;
        char *body = page, *end = page + len;
        while (body < end && !starts(body, "\r\n\r\n")) body++;
        if (body == end) { message("<p>Bad response."); return; }
        char *headers_end = body;
        body += 4;

        int code = 0, html = 0;
        for (char *h = page; h < headers_end && *h != ' '; h++)
            if (h[1] == ' ') code = (h[2] - '0') * 100 + (h[3] - '0') * 10 + h[4] - '0';
        char *location = 0;
        cp1251 = 0;
        for (char *h = page; h < headers_end; h++) {
            if (*h != '\n') continue;
            if (starts(h + 1, "location:")) for (location = h + 10; *location == ' '; location++);
            if (starts(h + 1, "content-type:"))
                for (char *t = h + 14; t < headers_end && *t != '\r'; t++) {
                    if (starts(t, "html")) html = 1;
                    if (starts(t, "windows-1251")) cp1251 = 1;
                }
        }
        if (code >= 300 && code < 400 && location) {
            char to[URLMAX];
            int k = 0;
            while (location[k] && location[k] != '\r' && k < URLMAX - 1) to[k] = location[k], k++;
            to[k] = 0;
            resolve(url, url, to);
            continue;
        }
        for (char *m = body; html && m < end && m < body + 2048; m++)
            if (starts(m, "windows-1251")) cp1251 = 1;
        render(body, end, html);
        return;
    }
    message("<p>Too many redirects.");
}

static void go(const char *to) {
    char next[URLMAX];
    scopy(next, to, URLMAX);                    /* to может лежать в pool */
    if (depth == 16) {
        for (int i = 1; i < 16; i++) scopy(history[i - 1], history[i], URLMAX);
        depth--;
    }
    scopy(history[depth++], url, URLMAX);
    scopy(url, next, URLMAX);
    load();
}
static void back(void) {
    if (!depth) return;
    scopy(url, history[--depth], URLMAX);
    load();
}

/* ---- окно ---- */
static void draw(void) {
    z_fill(0, 0, 640, 28, 0xD8D8D8);
    z_button(4, 3, 48, 22, "Back");
    z_fill(56, 3, 488, 22, editing ? 0xFFFFC0 : 0xFFFFFF);
    const char *a = editing ? field : url;
    int n = slen(a);
    char shown[64];
    scopy(shown, n > 59 ? a + n - 59 : a, 60);
    if (editing) sadd(shown, "_", sizeof(shown));
    z_text(60, 6, shown, 0x000000, editing ? 0xFFFFC0 : 0xFFFFFF);
    z_text(552, 6, status, 0x803000, 0xD8D8D8);
    for (int r = 0; r < ROWS; r++) {
        int y = 30 + r * 16, i = top + r;
        z_fill(0, y, 640, 16, 0xFFFFFF);
        if (i >= nlines) continue;
        for (int c = 0; c < COLS;) {
            if (!text[i][c]) { c++; continue; }
            char run[COLS + 1];
            int k = 0, l = link[i][c], start = c;
            while (c < COLS && text[i][c] && link[i][c] == l) run[k++] = text[i][c++];
            run[k] = 0;
            z_text(4 + start * 8, y, run, l ? 0x1040C0 : 0x000000, 0xFFFFFF);
        }
    }
}

static void scroll(int by) {
    top += by;
    if (top > nlines - ROWS) top = nlines - ROWS;
    if (top < 0) top = 0;
}

static void click(int x, int y) {
    if (y < 28) {
        editing = 0;
        if (x < 54) back();
        else if (x < 546) { editing = 1; field[0] = 0; }
        return;
    }
    editing = 0;
    int r = top + (y - 30) / 16, c = (x - 4) / 8;
    if (y >= 30 && r < nlines && c >= 0 && c < COLS && link[r][c]) {
        char to[URLMAX];
        resolve(to, url, pool + links[link[r][c]]);
        go(to);
    }
}

static void key(int c) {
    if (editing) {
        int n = slen(field);
        if (c == '\n') {
            editing = 0;
            if (!n) return;
            char to[URLMAX] = "";
            if (!starts(field, "http://") && !starts(field, "https://") && !starts(field, "about:"))
                scopy(to, "http://", URLMAX);
            sadd(to, field, URLMAX);
            go(to);
        } else if (c == '\b') { if (n) field[n - 1] = 0; }
        else if (c > 32 && c < 127 && n < URLMAX - 8) { field[n] = c; field[n + 1] = 0; }
    } else if (c == AC_KEY_DOWN) scroll(1);
    else if (c == AC_KEY_UP) scroll(-1);
    else if (c == ' ') scroll(ROWS - 1);
    else if (c == '\b') back();
}

ENTRY {
    get_arg(field);
    if (field[0]) scopy(url, field, URLMAX);
    z_window("Web Browser", 640, 400);
    z_fill(0, 28, 640, 372, 0xFFFFFF);
    load();
    draw();
    for (;;) {
        struct ac_msg m;
        z_wait(&m);
        if (m.type == ZP_CLICK) click(m.arg[0], m.arg[1]);
        else if (m.type == ZP_KEY) key(m.arg[0]);
        else if (m.type == ZP_SCROLL) scroll(m.arg[0] > 0 ? 3 : -3);
        else continue;
        draw();
    }
}
