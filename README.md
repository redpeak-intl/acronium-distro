# acronium-distro

Userspace-дистрибутив LibreAcronium (x86_64). Рядом должны лежать `libreacronium` и `zserver`.

    make          # build/acronium.iso и disk.img
    make run      # запуск в QEMU

Нужны gcc, nasm, grub-pc-bin, xorriso, mtools, dosfstools, qemu.

- `apps/` — программы (окажутся в `/bin`), `lib/` — минимальная libc;
- `rootfs/` — меню и начальные файлы;
- `disk.img` хранит файлы пользователя. `make clean` его не удаляет.
