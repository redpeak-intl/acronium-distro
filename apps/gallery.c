/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Витрина виджетов zui. */
#include "libc.h"
#include "zui.h"

static int percent = 30, dark_wall;

ENTRY {
    z_window("Gallery", 300, 220);
    for (;;) {
        int clicked = ui_cx >= 0;
        ui_frame(300, 220);
        ui_title("zui widgets");
        if (ui_button("Add 10%")) percent = percent >= 100 ? 0 : percent + 10;
        ui_check("A switch", &dark_wall);
        ui_progress(percent);
        ui_label("Small, native, no Qt or GTK.");
        if (clicked) { ui_cx = ui_cy = -1; continue; }   /* перерисовать с новым значением */
        struct ac_msg m;
        while (ui_wait(&m) != ZP_CLICK) {}
    }
}
