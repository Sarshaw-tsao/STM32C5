/* STM32C562RE minimal image layout (RM0522 Figure 3).
 * Flash 0x08000000, SRAM1 0x20000000 (64 KB).
 * Stack top at end of SRAM1; image itself is a few hundred bytes. */
ENTRY(main)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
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

    /DISCARD/ :
    {
        *(.note*)
        *(.eh_frame*)
    }
}
