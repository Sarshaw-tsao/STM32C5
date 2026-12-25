/* AM32 app firmware, STM32C5 v0.1 bench bring-up
 * (register-direct, no HAL, no patch -- copy-over folder).
 *
 * Target: NUCLEO-C562RE now, STM32C532EB product later,
 * same image by design (shared pins, see
 * docs/COMMON-PINS-C562RE-C532EB.md):
 *   - signal PA15 (AF11 USART1_TX / AF1 TIM2_CH1 on both;
 *     this version polls it as GPIO input for DShot decode)
 *   - LED PA5, PA4 forced analog (C532EB multibond)
 *   - HSI only, reset SYSCLK = HSIDIV3 = 48 MHz
 *     (verified: minimal-led ~1 Hz, 2026-12-26)
 *   - 64K-equivalent layout, matching bootloader v0.2
 *     (5dd0f3e1, search/read/write verified on bench):
 *     app 0x08004000..0x0800DFFF (~40 KB),
 *     file name 0x0800DFE0, EEPROM/settings 0x0800E000.
 *   - SRAM capped 64 KB (C532EB limit).
 *
 * SAFETY / SCOPE OF v0.1:
 *   Gate-driver and comparator pins are NOT decided yet.
 *   This image configures NO motor outputs at all and
 *   cannot spin a motor. Do not connect motor power.
 *   It proves: app jump from bootloader (CMD_RUN / direct
 *   flash at +0x4000), VTOR relocation, PA15 DShot frame
 *   decode (CRC-checked), LED state reporting, and
 *   settings-page presence check. Bidirectional DShot
 *   telemetry TX, commutation, comparator zero-cross and
 *   settings write are later stages, after gate/comparator
 *   pinout is fixed and verified pin by pin.
 *
 * DShot decode: idle-low pulses, 16-bit frame
 * (11-bit throttle, 1 telemetry-request bit, 4-bit CRC).
 * Pulse widths measured with DWT CYCCNT at 48 MHz.
 * DShot150/300 are the reliable rates for GPIO polling;
 * DShot600 (1.67 us/bit = 80 cycles) is attempted but
 * polling jitter may drop frames -- use TIM2_CH1 capture
 * (PA15 AF1) in the next stage for 600 + bidirectional.
 */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define FLASH_BASE    0x08000000UL
#define APP_OFFSET    0x4000UL
#define EEPROM_OFFSET 0xE000UL

#define RCC_AHB2ENR  (*(volatile uint32_t *)0x44020C8CUL)
#define GPIOA_BASE   0x42020000UL
#define GPIO_MODER   (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIO_OTYPER  (*(volatile uint32_t *)(GPIOA_BASE + 0x04UL))
#define GPIO_PUPDR   (*(volatile uint32_t *)(GPIOA_BASE + 0x0CUL))
#define GPIO_IDR     (*(volatile uint32_t *)(GPIOA_BASE + 0x10UL))
#define GPIO_BSRR    (*(volatile uint32_t *)(GPIOA_BASE + 0x18UL))

#define SIG_PIN 15UL
#define LED_PIN 5UL

#define DEMCR      (*(volatile uint32_t *)0xE000EDFCUL)
#define DWT_CTRL   (*(volatile uint32_t *)0xE0001000UL)
#define DWT_CYCCNT (*(volatile uint32_t *)0xE0001004UL)
#define SCB_VTOR   (*(volatile uint32_t *)0xE000ED08UL)

#define SYSCLK_HZ 48000000UL
#define CYCLES_PER_US (SYSCLK_HZ / 1000000UL)

void *memset(void *dst, int c, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    while (n--) *d++ = (uint8_t)c;
    return dst;
}
void *memcpy(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
    return dst;
}

static uint32_t now_cycles(void) { return DWT_CYCCNT; }
static uint32_t elapsed_us(uint32_t since)
{
    return (uint32_t)(now_cycles() - since) / CYCLES_PER_US;
}
static void delay_us(uint32_t us)
{
    uint32_t t0 = now_cycles();
    while (elapsed_us(t0) < us) { }
}
static bool sig_read(void)
{
    return (GPIO_IDR & (1UL << SIG_PIN)) != 0UL;
}
static void led_set(bool on)
{
    GPIO_BSRR = on ? (1UL << LED_PIN)
                   : (1UL << (LED_PIN + 16UL));
}
static void fault_blink(void)
{
    RCC_AHB2ENR |= (1UL << 0);
    GPIO_MODER = (GPIO_MODER & ~(3UL << (LED_PIN * 2UL)))
               | (1UL << (LED_PIN * 2UL));
    DEMCR |= (1UL << 24);
    DWT_CTRL |= 1UL;
    for (;;) {
        led_set(true);  delay_us(100000UL);
        led_set(false); delay_us(100000UL);
    }
}
void HardFault_Handler(void)  { fault_blink(); }
void BusFault_Handler(void)   { fault_blink(); }
void MemManage_Handler(void)  { fault_blink(); }
void UsageFault_Handler(void) { fault_blink(); }
void NMI_Handler(void)        { fault_blink(); }

/* Version marker at app+0x400 (0x08004400), same idea as
 * APESCN FLASH_VERSION: configurator/tooling can find it
 * without running the app. */
__attribute__((section(".app_version"), used))
static const char app_version[] = "AM32_STM32C5_APP_V0.1";

/* ---- settings page: presence check only in v0.1 -------- */
static bool settings_present(void)
{
    const volatile uint8_t *p =
        (const volatile uint8_t *)(FLASH_BASE + EEPROM_OFFSET);
    for (int i = 0; i < 16; i++) {
        if (p[i] != 0xFFU) return true;
    }
    return false;
}

/* ---- DShot decode -------------------------------------- */
static uint16_t last_throttle;      /* 0..2047 */
static bool     last_telemetry_req __attribute__((used));
/* reserved: bidirectional telemetry TX is next stage */
static uint32_t last_frame_cycles;
static bool     have_frame;

/* Wait for a rising edge; false on timeout. */
static bool wait_rising(uint32_t timeout_us)
{
    uint32_t t0 = now_cycles();
    while (sig_read()) {
        if (elapsed_us(t0) > timeout_us) return false;
    }
    while (!sig_read()) {
        if (elapsed_us(t0) > timeout_us) return false;
    }
    return true;
}

/* Capture one 16-bit DShot frame. Returns true only on
 * CRC-valid frame. Bit value from high-pulse width vs
 * bit period (1 = 75% high, 0 = 37.5% high). */
static bool dshot_capture(void)
{
    uint32_t high[16];
    uint32_t rise[16];

    if (!wait_rising(2000UL)) return false;
    for (int i = 0; i < 16; i++) {
        if (i > 0) {
            /* wait next rising edge, frame-internal gap
             * is < 1 bit period (<= 6.7 us at DShot150) */
            uint32_t t0 = now_cycles();
            while (!sig_read()) {
                if (elapsed_us(t0) > 20UL) return false;
            }
        }
        rise[i] = now_cycles();
        uint32_t t0 = now_cycles();
        while (sig_read()) {
            if (elapsed_us(t0) > 20UL) return false;
        }
        high[i] = now_cycles() - rise[i];
    }
    uint32_t period = (rise[15] - rise[0]) / 15UL;
    if (period < 60UL || period > 400UL) return false;

    uint16_t frame = 0;
    for (int i = 0; i < 16; i++) {
        frame = (uint16_t)(frame << 1);
        if (high[i] * 100UL > period * 56UL) frame |= 1U;
    }
    uint16_t value = (uint16_t)(frame >> 4);
    uint16_t crc = (uint16_t)(frame & 0xFU);
    uint16_t calc = (uint16_t)((value ^ (value >> 4) ^
                                (value >> 8)) & 0xFU);
    if (crc != calc) return false;

    last_throttle = (uint16_t)(value >> 1);
    last_telemetry_req = (value & 1U) != 0U;
    last_frame_cycles = now_cycles();
    have_frame = true;
    return true;
}

/* ---- LED state reporting (one meaning per pattern) ----- */
/* no valid DShot (>500 ms): 500/500 blink
 * valid, throttle 0:        solid on (armed-idle state;
 *                           motor outputs do not exist
 *                           in v0.1, nothing can spin)
 * valid, throttle > 0:      100/100 fast blink
 * fault:                    100/100 forever (same rate;
 *                           distinguished by no response
 *                           to signal change / reset)
 * settings page blank:      three blinks at startup
 *                           before entering the loop     */
static void led_update(void)
{
    bool fresh = have_frame &&
        elapsed_us(last_frame_cycles) < 500000UL;
    uint32_t ms = elapsed_us(0UL) / 1000UL;
    if (!fresh) {
        led_set((ms / 500UL) % 2UL == 0UL);
    } else if (last_throttle == 0U) {
        /* telemetry-request bit decoded but TX not yet
         * implemented: brief off-blip marks the request */
        led_set(!(last_telemetry_req &&
                  (ms / 100UL) % 10UL == 9UL));
    } else {
        led_set((ms / 100UL) % 2UL == 0UL);
    }
}

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);
void reset_handler(void)
{
    SCB_VTOR = FLASH_BASE + APP_OFFSET;
    uint32_t *src = &_sidata;
    for (uint32_t *d = &_sdata; d < &_edata; d++) *d = *src++;
    for (uint32_t *d = &_sbss; d < &_ebss; d++) *d = 0UL;
    main();
    fault_blink();
}

__attribute__((section(".isr_vector"), used))
static const uint32_t vector_table[] = {
    (uint32_t)&_estack,
    (uint32_t)reset_handler,
    (uint32_t)NMI_Handler,
    (uint32_t)HardFault_Handler,
    (uint32_t)MemManage_Handler,
    (uint32_t)BusFault_Handler,
    (uint32_t)UsageFault_Handler,
};

int main(void)
{
    RCC_AHB2ENR |= (1UL << 0);          /* GPIOA clock */
    (void)RCC_AHB2ENR;
    DEMCR |= (1UL << 24);
    DWT_CYCCNT = 0UL;
    DWT_CTRL |= 1UL;

    /* PA4 analog (C532EB multibond partner of PA5) */
    GPIO_MODER |= (3UL << (4UL * 2UL));
    /* PA5 LED output push-pull */
    GPIO_OTYPER &= ~(1UL << LED_PIN);
    GPIO_MODER = (GPIO_MODER & ~(3UL << (LED_PIN * 2UL)))
               | (1UL << (LED_PIN * 2UL));
    /* PA15 input, pull-down (DShot idle-low; FC drives
     * the line, pull-down only defines the no-signal
     * state). NOTE: bootloader uses pull-up idle-high
     * for passthrough; app stage is DShot idle-low. */
    GPIO_MODER &= ~(3UL << (SIG_PIN * 2UL));
    GPIO_PUPDR = (GPIO_PUPDR & ~(3UL << (SIG_PIN * 2UL)))
               | (2UL << (SIG_PIN * 2UL));

    if (!settings_present()) {
        for (int i = 0; i < 3; i++) {
            led_set(true);  delay_us(150000UL);
            led_set(false); delay_us(150000UL);
        }
    }

    for (;;) {
        (void)dshot_capture();
        led_update();
    }
}
