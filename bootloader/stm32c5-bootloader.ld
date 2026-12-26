/* STM32C5 AM32 bootloader layout (64K-equivalent).
 * Bootloader 16 KB at 0x08000000, app at +0x4000,
 * EEPROM/settings page at +0xE000. SRAM capped 64 KB
 * (STM32C532EB limit; EVB has more, unused). */
ENTRY(reset_handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 16K
    FILE_NAME (rx) : ORIGIN = 0x0800DFE0, LENGTH = 32
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    .devinfo :
    {
        KEEP(*(.devinfo))
    } > FLASH

    .text :
    {
        *(.text*)
        *(.rodata*)
    } > FLASH

    /* version string pinned at end of bootloader region */
    .bootloader_version 0x08003F00 :
    {
        KEEP(*(.bootloader_version))
    } > FLASH

    /* file name record below EEPROM (official AM32
     * position); hex-only seed, excluded from .bin so
     * the binary does not pad/overwrite the app region */
    .file_name :
    {
        KEEP(*(.file_name))
    } > FILE_NAME
    ASSERT(SIZEOF(.file_name) == 32, ".file_name must be 32 B")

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
