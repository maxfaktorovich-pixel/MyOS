CC = gcc
AS = gcc

CFLAGS = -m32 -ffreestanding -O2 -Wall -Wextra -std=gnu99 -nostdlib -fno-pie -fno-stack-protector
ASFLAGS = -m32 -ffreestanding -fno-pie
LDFLAGS = -m32 -T linker.ld -ffreestanding -O2 -nostdlib -no-pie

OBJS = boot.o kernel.o

all: myos.bin

boot.o: boot.s
	$(AS) $(ASFLAGS) -c boot.s -o boot.o

kernel.o: kernel.c
	$(CC) $(CFLAGS) -c kernel.c -o kernel.o

myos.bin: $(OBJS) linker.ld
	$(CC) $(LDFLAGS) -o myos.bin $(OBJS)

clean:
	rm -f *.o myos.bin

.PHONY: all clean
