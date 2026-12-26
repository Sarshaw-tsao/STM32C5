/* STM32C5 AM32 app layout (64K-equivalent, matches
 * bootloader v0.2): app at 0x08004000, ~40 KB max,
 * file name 0x0800DFE0 / EEPROM 0x0800E000 reserved
 * (not part of this image). SRAM capped 64 KB. */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08004000, LENGTH = 40K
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

    /* version string pinned at app+0x1000 = 0x08005000
     * (moved +0x400 v0.2, +0x800 v0.7: .text outgrew
     * each; v0.8 .text ends past +0x800) */
    .app_version 0x08005000 :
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

    /* file name record at 0x0800DFE0, 32 B: configurator
     * requires it in the hex (AM32 FILE_NAME region).
     * No ". = 0x0800E000" padding line: GNU ld adds the
     * section VMA to a dot assignment inside a section
     * (0x0800DFE0+0x0800E000=0x1001BFE0, outside FLASH);
     * lld does not, so it linked locally but failed with
     * arm-none-eabi-ld. file_name[32] already fills it. */
    .file_name 0x0800DFE0 :
    {
        KEEP(*(.file_name))
    } > FLASH
    ASSERT(SIZEOF(.file_name) == 32, ".file_name must be 32 B")

    /DISCARD/ :
    {
        *(.note*)
        *(.eh_frame*)
        *(.ARM.exidx*)
    }
}
