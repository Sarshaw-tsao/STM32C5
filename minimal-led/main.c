/* STM32C562RE Nucleo minimal LED image (register-direct, no HAL).
 *
 * Purpose: prove exactly three things, nothing else:
 *   1. the board accepts and runs a flashed image,
 *   2. PA5 LED polarity,
 *   3. the SysTick 1 ms tick at the reset clock.
 *
 * Pattern: PA5 high for 200 ms, low for 800 ms, repeat.
 *   - Short flash / long dark  => LED is active-high.
 *   - Long lit / short dark    => LED is active-low.
 *   - Period ~1 s              => tick assumption below is right.
 *   - Period ~3 s              => SYSCLK is 16 MHz-class, not 48 MHz.
 *   - No light at all          => image not running or PA5 is not the LED.
 *
 * Register facts verified against RM0522 Rev 1 (STM32C5 reference manual):
 *   - GPIOA base 0x42020000 (Table 3), RCC base 0x44020C00 (Table 3)
 *   - RCC_AHB2ENR offset 0x08C, bit 0 = GPIOAEN (section 9.8.16)
 *   - GPIOx_MODER offset 0x00, 01 = general-purpose output (11.4.1)
 *   - GPIOx_BSRR offset 0x18, BSy sets / BRy resets (11.4.7)
 *   - Reset SYSCLK = HSIDIV3 = 144 MHz HSI / 3 = 48 MHz (9.4)
 *     NOTE: not 144 MHz. Earlier notes saying "reset HSI 144 MHz"
 *     describe the oscillator, not SYSCLK.
 *   - Flash base 0x08000000, SRAM1 0x20000000 (Figure 3)
 * SysTick registers are the standard Cortex-M33 ones (0xE000E010 block).
 */

#include <stdint.h>

#define RCC_BASE        0x44020C00UL
#define RCC_AHB2ENR     (*(volatile uint32_t *)(RCC_BASE + 0x08CUL))
#define GPIOAEN         (1UL << 0)

#define GPIOA_BASE      0x42020000UL
#define GPIOA_MODER     (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIOA_BSRR      (*(volatile uint32_t *)(GPIOA_BASE + 0x18UL))
#define LED_PIN         5UL

#define SYSTICK_CTRL    (*(volatile uint32_t *)0xE000E010UL)
#define SYSTICK_LOAD    (*(volatile uint32_t *)0xE000E014UL)
#define SYSTICK_VAL     (*(volatile uint32_t *)0xE000E018UL)
#define SYSTICK_ENABLE  (1UL << 0)
#define SYSTICK_CLKSRC  (1UL << 2)   /* processor clock */
#define SYSTICK_COUNTFLAG (1UL << 16)

#define SYSCLK_HZ       48000000UL   /* HSIDIV3 after reset */

static void delay_ms(uint32_t ms)
{
    while (ms--) {
        while ((SYSTICK_CTRL & SYSTICK_COUNTFLAG) == 0UL) {
        }
    }
}

int main(void)
{
    /* GPIOA clock on; read back so the enable is in effect before use. */
    RCC_AHB2ENR |= GPIOAEN;
    (void)RCC_AHB2ENR;

    /* PA5: general-purpose output, push-pull (OTYPER reset state). */
    GPIOA_MODER = (GPIOA_MODER & ~(3UL << (LED_PIN * 2UL)))
                | (1UL << (LED_PIN * 2UL));

    /* SysTick 1 ms, polled (no interrupt, no vector dependency). */
    SYSTICK_LOAD = (SYSCLK_HZ / 1000UL) - 1UL;
    SYSTICK_VAL = 0UL;
    SYSTICK_CTRL = SYSTICK_CLKSRC | SYSTICK_ENABLE;

    for (;;) {
        GPIOA_BSRR = (1UL << LED_PIN);          /* PA5 high */
        delay_ms(200UL);
        GPIOA_BSRR = (1UL << (LED_PIN + 16UL)); /* PA5 low */
        delay_ms(800UL);
    }
}

/* Minimal vector table: initial SP + reset entry only.
 * No .data/.bss use in this image, so no copy/zero step is needed;
 * keep it that way or add startup initialisation before relying on it. */
extern uint32_t _estack;

__attribute__((section(".isr_vector"), used))
const uint32_t vector_table[] = {
    (uint32_t)&_estack,
    (uint32_t)main,   /* Thumb bit comes from the function address */
};
