# STM32C5 AM32 app v0.6. Needs arm-none-eabi-gcc on PATH.
# Copy-over: copy this whole app/ folder anywhere, make,
# flash app.bin at 0x08004000 (or via configurator
# passthrough). No patch, no upstream tree needed.
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
CFLAGS  = -mcpu=cortex-m33 -mthumb -Os -Wall -Wextra -Werror \
          -ffreestanding -nostdlib -fno-common
LDFLAGS = -T stm32c5-app.ld -nostdlib -Wl,--gc-sections

all: app.bin app.hex app-stlink.hex

app.elf: main.c stm32c5-app.ld
	$(CC) $(CFLAGS) $(LDFLAGS) main.c -o $@

app.bin: app.elf
	$(OBJCOPY) -O binary $< $@

# app.hex = configurator hex, rebased to offset 0:
# signature 0x1506 flash_offset is 0 in the official
# configurator, so file name must sit at hex 0xDFE0
# (v0.5 hex at 0x0800DFE0 was rejected as not found).
app.hex: app.elf
	$(OBJCOPY) -O ihex --change-addresses=-0x08000000 $< $@

# app-stlink.hex = absolute addresses for ST-LINK only
app-stlink.hex: app.elf
	$(OBJCOPY) -O ihex $< $@

hex: app.hex

clean:
	rm -f app.elf app.bin app.hex app-stlink.hex

.PHONY: all hex clean
