# AM32 main firmware -- STM32C5 overlay (v0.1)

Copy-over, no patch (same form as APESCN): clone upstream
AM32, copy `Makefile`, `Inc/targets.h`, `c5makefile.mk`
and `Mcu/c5/` over the tree, then:

    make NUCLEO_C562

Base: Makefile/targets.h are the APESCN copy-over files
(upstream e4c5c23c era) with C5 added; if your upstream
tree is newer, re-check Makefile/targets.h drift first.

Target: NUCLEO-C562RE now, STM32C532EB product later,
same image (PA15 signal AF11 USART1_TX/AF1 TIM2_CH1,
PA5 LED, PA4 analog multibond, PC13 Nucleo button --
build product with -DSTM32C532EB to remove it,
HSI 48 MHz, 64K layout app 0x08004000 / file name
0x0800DFE0 "STM32C5" / EEPROM 0x0800E000, SRAM 64K).

SAFETY: gate/comparator pins are NOT decided.
phaseouts/comparator/ADC/DMA/telemetry are safe stubs;
this image cannot spin a motor. Do NOT connect motor
power. Next stages: TIM2 DMA DShot capture, bidir
telemetry TX, comparator/gate pinout, ADC sensing.

Verification: Mcu/c5 sources clang cortex-m33
-Wall -Wextra -Werror + lld link checked locally;
full upstream build and bench test NOT yet done.
