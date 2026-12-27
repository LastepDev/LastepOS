$(shell mkdir -p build)
CC      = gcc
CFLAGS  = -m32 -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-pie -fno-stack-protector \
          -fno-builtin -fno-asynchronous-unwind-tables -fcf-protection=none \
          -fno-tree-loop-distribute-patterns -mno-sse -nostdlib

all: os.img

build/kernel_entry.o: kernel_entry.asm
	nasm -f elf32 $< -o $@

build/kernel.o: kernel.c gui.h
	$(CC) $(CFLAGS) -c $< -o $@

PROGS = $(patsubst programs/%.c,build/prog_%.bin,$(wildcard programs/*.c))
build/prog_%.bin: programs/%.c programs/lexe.h programs/prog.ld
	$(CC) $(CFLAGS) -Os -c $< -o build/prog_$*.o
	ld -m elf_i386 -nostdlib -T programs/prog.ld -o $@ build/prog_$*.o

build/progs.h: $(PROGS) tools/mkprogs.py
	python3 tools/mkprogs.py

build/gui.o: gui.c gui.h font.h i18n.h build/progs.h
	$(CC) $(CFLAGS) -Ibuild -c $< -o $@

build/kernel.bin: build/kernel_entry.o build/kernel.o build/gui.o linker.ld
	ld -m elf_i386 -nostdlib -T linker.ld -o $@ build/kernel_entry.o build/kernel.o build/gui.o

# проверка оболочки на хосте: кадры сохраняются в /tmp/*.ppm
hosttest: tools/host_test.c gui.c gui.h font.h i18n.h build/progs.h
	gcc -O1 -Wall -I. -Ibuild tools/host_test.c gui.c -o build/host_test && build/host_test

build/boot.bin: boot.asm build/kernel.bin
	nasm -f bin -DKERNEL_SECTORS=$$(( ($$(stat -c%s build/kernel.bin) + 511) / 512 )) $< -o $@

# образ 1.44 МБ дискеты: загрузчик + ядро
os.img: build/boot.bin build/kernel.bin
	cat build/boot.bin build/kernel.bin > $@
	truncate -s 1474560 $@

run: os.img
	qemu-system-i386 -fda os.img

clean:
	rm -rf build os.img

iso: os.img
	python3 mkiso.py os.img LastepOS.iso
