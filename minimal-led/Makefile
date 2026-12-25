# STM32C562RE minimal LED image. Needs arm-none-eabi-gcc on PATH.
# Build: make        -> minimal-led.bin (flash at 0x08000000)
#        make hex    -> minimal-led.hex
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
CFLAGS  = -mcpu=cortex-m33 -mthumb -Os -Wall -Wextra -Werror \
          -ffreestanding -nostdlib -fno-common
LDFLAGS = -T stm32c562re.ld -nostdlib -Wl,--gc-sections

all: minimal-led.bin

minimal-led.elf: main.c stm32c562re.ld
	$(CC) $(CFLAGS) $(LDFLAGS) main.c -o $@

minimal-led.bin: minimal-led.elf
	$(OBJCOPY) -O binary $< $@

hex: minimal-led.elf
	$(OBJCOPY) -O ihex $< minimal-led.hex

clean:
	rm -f minimal-led.elf minimal-led.bin minimal-led.hex

.PHONY: all hex clean
