/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Проверка защиты: запись в память ядра должна убить только эту программу. */
#include "sys.h"

ENTRY {
    ac_log("crash: writing to kernel memory...\n");
    *(volatile int *)0x100000 = 0;
    ac_log("crash: PROTECTION FAILED\n");
    ac_exit();
}
