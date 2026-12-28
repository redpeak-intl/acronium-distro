# Дистрибутив: ядро + zserver + программы -> загрузочный ISO и диск FAT32.
KERNEL   ?= ../libreacronium
ZSERVER  ?= ../zserver
GRUB_DIR ?= /usr/lib/grub/i386-pc

CFLAGS := -m64 -ffreestanding -nostdlib -fno-pie -mcmodel=large -O2 -Wall -Wextra \
          -mno-red-zone -mno-sse -mno-mmx -fno-stack-protector -fno-asynchronous-unwind-tables \
          -I$(KERNEL)/include -I$(ZSERVER)/lib -Ilib
APPS := $(patsubst apps/%.c,build/bin/%.elf,$(wildcard apps/*.c))
ISO  := build/acronium.iso
DISK := disk.img

all: iso disk

apps: $(APPS)

build/bin/%.elf: apps/%.c lib/libc.h $(ZSERVER)/lib/*.h $(KERNEL)/include/acronium.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -static -no-pie -Wl,-T,$(ZSERVER)/user.ld -Wl,--build-id=none -o $@ $<

zserver:
	$(MAKE) -C $(ZSERVER) KERNEL=$(abspath $(KERNEL))

iso:
	$(MAKE) -C $(KERNEL) ARCH=x86_64 clean
	$(MAKE) -C $(KERNEL) ARCH=x86_64 GFX=1 GRUB_DIR=$(GRUB_DIR) iso
	@mkdir -p build && cp $(KERNEL)/acronium-x86_64.iso $(ISO)

# Диск создаётся один раз: файлы пользователя переживают пересборку.
# Обновляются только программы и меню.
disk: apps zserver
	@if [ ! -f $(DISK) ]; then \
	    truncate -s 64M $(DISK) && mkfs.fat -F 32 -n ACRONIUM $(DISK) >/dev/null && \
	    mmd -i $(DISK) ::/bin ::/etc && mcopy -s -i $(DISK) rootfs/home ::/ ; fi
	mcopy -o -i $(DISK) $(APPS) $(ZSERVER)/build/zserver.elf $(ZSERVER)/build/demo.elf ::/bin/
	mcopy -o -i $(DISK) rootfs/etc/menu.txt ::/etc/

run: all
	qemu-system-x86_64 -boot d -cdrom $(ISO) -drive file=$(DISK),format=raw -m 256

clean:
	rm -rf build

.PHONY: all apps zserver iso disk run clean
