/* Фрактал Мандельброта через /dev/fb0. Запуск из tty: run fbdemo */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ioctl.h>

/* из <linux/fb.h>: у musl-gcc заголовков ядра нет */
#define FBIOGET_VSCREENINFO 0x4600
struct fb_var_screeninfo { uint32_t xres, yres, xv, yv, xo, yo, bits_per_pixel, rest[33]; };

int main(void) {
    struct fb_var_screeninfo v;
    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0 || ioctl(fd, FBIOGET_VSCREENINFO, &v) || v.bits_per_pixel != 32)
        return puts("fbdemo: no framebuffer"), 1;
    int w = v.xres, h = v.yres;
    uint32_t *line = malloc(w * 4);
    if (!line) return 1;
    sleep(1);                              /* пусть shell допечатает приглашение */
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double cr = (x - w * 0.7) * 3.0 / w, ci = (y - h / 2.0) * 3.0 / w;
            double a = 0, b = 0;
            int i = 0;
            for (; i < 96 && a * a + b * b < 4; i++) {
                double t = a * a - b * b + cr;
                b = 2 * a * b + ci;
                a = t;
            }
            line[x] = i == 96 ? 0 : (i * 8 & 255) << 16 | (i * 5 & 255) << 8 | (64 + i * 2);
        }
        if (write(fd, line, w * 4) != w * 4) return puts("fbdemo: screen is busy, use tty"), 1;
    }
    return 0;
}
