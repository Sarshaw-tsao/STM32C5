# STM32C5 AM32 app v0.3. Needs arm-none-eabi-gcc on PATH.
# Copy-over: copy this whole app/ folder anywhere, make,
# flash app.bin at 0x08004000 (or via configurator
# passthrough). No patch, no upstream tree needed.
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
CFLAGS  = -mcpu=cortex-m33 -mthumb -Os -Wall -Wextra -Werror \
          -ffreestanding -nostdlib -fno-common
LDFLAGS = -T stm32c5-app.ld -nostdlib -Wl,--gc-sections

all: app.bin app.hex

app.elf: main.c stm32c5-app.ld
	$(CC) $(CFLAGS) $(LDFLAGS) main.c -o $@

app.bin: app.elf
	$(OBJCOPY) -O binary $< $@

app.hex: app.elf
	$(OBJCOPY) -O ihex $< $@

hex: app.hex

clean:
	rm -f app.elf app.bin app.hex

.PHONY: all hex clean
