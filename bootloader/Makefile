# STM32C5 AM32 bootloader v0.2. Needs arm-none-eabi-gcc on PATH.
# Build: make        -> bootloader.bin (flash at 0x08000000)
#        make hex    -> bootloader.hex
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
CFLAGS  = -mcpu=cortex-m33 -mthumb -Os -Wall -Wextra -Werror \
          -ffreestanding -nostdlib -fno-common
LDFLAGS = -T stm32c5-bootloader.ld -nostdlib -Wl,--gc-sections

all: bootloader.bin

bootloader.elf: main.c stm32c5-bootloader.ld
	$(CC) $(CFLAGS) $(LDFLAGS) main.c -o $@

bootloader.bin: bootloader.elf
	$(OBJCOPY) -O binary $< $@

hex: bootloader.elf
	$(OBJCOPY) -O ihex $< bootloader.hex

clean:
	rm -f bootloader.elf bootloader.bin bootloader.hex

.PHONY: all hex clean
