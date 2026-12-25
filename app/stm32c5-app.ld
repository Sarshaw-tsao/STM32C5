/* STM32C5 AM32 app layout (64K-equivalent, matches
 * bootloader v0.2): app at 0x08004000, ~40 KB max,
 * file name 0x0800DFE0 / EEPROM 0x0800E000 reserved
 * (not part of this image). SRAM capped 64 KB. */
ENTRY(reset_handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08004000, LENGTH = 40K - 32
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    .text :
    {
        *(.text*)
        *(.rodata*)
    } > FLASH

    /* version string pinned at app+0x400 = 0x08004400 */
    .app_version 0x08004400 :
    {
        KEEP(*(.app_version))
    } > FLASH

    .data :
    {
        _sdata = .;
        *(.data*)
        _edata = .;
    } > RAM AT > FLASH
    _sidata = LOADADDR(.data);

    .bss :
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        _ebss = .;
    } > RAM

    /DISCARD/ :
    {
        *(.note*)
        *(.eh_frame*)
        *(.ARM.exidx*)
    }
}
