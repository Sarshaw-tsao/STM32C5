# STM32C5 AM32 bootloader v0.4. Needs arm-none-eabi-gcc on PATH.
# Build: make        -> bootloader.bin (flash at 0x08000000)
#        make hex    -> bootloader.hex
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
CFLAGS  = -mcpu=cortex-m33 -mthumb -Os -Wall -Wextra -Werror \
          -ffreestanding -nostdlib -fno-common
LDFLAGS = -T stm32c5-bootloader.ld -nostdlib -Wl,--gc-sections

all: bootloader.bin bootloader.hex

bootloader.elf: main.c stm32c5-bootloader.ld
	$(CC) $(CFLAGS) $(LDFLAGS) main.c -o $@

# .bin = bootloader region only (exclude .file_name seed
# at +0xDFE0, else binary pads with 0xFF over the app)
bootloader.bin: bootloader.elf
	$(OBJCOPY) -O binary -R .file_name $< $@

bootloader.hex: bootloader.elf
	$(OBJCOPY) -O ihex $< $@

hex: bootloader.hex

clean:
	rm -f bootloader.elf bootloader.bin bootloader.hex

.PHONY: all hex clean
